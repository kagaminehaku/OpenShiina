// readbench <Formats.Json> <game folder> [<name filter>] [<repeat>]: times WarcOpener::OpenEntry
// stage by stage (read, decrypt, unpack, post-decrypt) across a game's archives and summarises by
// compression kind, separating the first pass from later (OS-cached) passes.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "archives/FormatManager.h"
#include "archives/WarcOpener.h"
#include "game/SchemeDetector.h"
#include "platform/Files.h"
#include "text/Text.h"

using namespace openshiina;
using namespace openshiina::archives;

namespace {

struct StageTotals
{
    int Files = 0;
    uint64_t PackedBytes = 0;
    uint64_t UnpackedBytes = 0;
    double ReadMs = 0;
    double DecryptMs = 0;
    double UnpackMs = 0;
    double PostMs = 0;

    void Add(const EntryTimes& t)
    {
        Files++;
        PackedBytes += t.PackedBytes;
        UnpackedBytes += t.UnpackedBytes;
        ReadMs += t.ReadMs;
        DecryptMs += t.DecryptMs;
        UnpackMs += t.UnpackMs;
        PostMs += t.PostDecryptMs;
    }

    double TotalMs() const { return ReadMs + DecryptMs + UnpackMs + PostMs; }
};

void PrintSummary(const char* title, const std::map<std::string, StageTotals>& byComp)
{
    std::printf("\n=== %s ===\n", title);
    std::printf("%-8s %7s %9s %9s %9s %9s %9s %9s  | %7s %7s %7s %7s %7s (ms/MB)\n",
                "comp", "files", "MB", "read", "decrypt", "unpack", "post", "total", "read", "decrypt", "unpack", "post", "total");
    StageTotals all;
    auto printRow = [](const char* label, const StageTotals& s) {
        double mb = double(s.UnpackedBytes) / (1024.0 * 1024.0);
        auto perMb = [mb](double ms) { return mb > 0.0 ? ms / mb : 0.0; };
        std::printf("%-8s %7d %9.2f %9.2f %9.2f %9.2f %9.2f %9.2f  | %7.3f %7.3f %7.3f %7.3f %7.3f\n",
                    label, s.Files, mb, s.ReadMs, s.DecryptMs, s.UnpackMs, s.PostMs, s.TotalMs(),
                    perMb(s.ReadMs), perMb(s.DecryptMs), perMb(s.UnpackMs), perMb(s.PostMs), perMb(s.TotalMs()));
    };
    for (const auto& [comp, s] : byComp)
    {
        printRow(comp.c_str(), s);
        all.Files += s.Files;
        all.PackedBytes += s.PackedBytes;
        all.UnpackedBytes += s.UnpackedBytes;
        all.ReadMs += s.ReadMs;
        all.DecryptMs += s.DecryptMs;
        all.UnpackMs += s.UnpackMs;
        all.PostMs += s.PostMs;
    }
    printRow("TOTAL", all);
}

int Run(int argc, const std::string* argv)
{
    if (argc < 3 || argc > 5)
    {
        std::fprintf(stderr, "usage: readbench <Formats.Json> <game folder> [<name filter>] [<repeat>]\n");
        return 1;
    }
    const std::string& formats = argv[1];
    const std::string& folder = argv[2];
    std::string filter = argc >= 4 ? Text::FoldCase(argv[3]) : std::string();
    int repeat = argc == 5 ? std::atoi(argv[4].c_str()) : 1;
    if (repeat < 1)
    {
        std::fprintf(stderr, "repeat must be >= 1\n");
        return 1;
    }

    auto manager = std::make_unique<FormatManager>(formats);
    for (const auto& error : manager->LoadErrors())
        std::fprintf(stderr, "%s\n", error.c_str());
    FormatManager::SetInstance(std::move(manager));

    std::vector<std::string> wars;
    for (const auto& name : Files::FileNames(folder))
        if (Text::EqualsIgnoreCase(Files::Extension(name), ".war"))
            wars.push_back(name);
    std::sort(wars.begin(), wars.end(), [](const std::string& a, const std::string& b) { return Text::LessIgnoreCase(a, b); });
    if (wars.empty())
    {
        std::fprintf(stderr, "%s: no .WAR archive in the folder\n", folder.c_str());
        return 1;
    }
    auto scheme = game::SchemeDetector::Fitting(FormatManager::Instance()->SchemeForArchive(Files::Combine(folder, wars.front())), folder);
    if (!scheme)
    {
        std::fprintf(stderr, "%s: no scheme in Formats.Json opens its archives\n", folder.c_str());
        return 1;
    }

    struct OpenedWar
    {
        std::string Name;
        std::unique_ptr<WarcArchive> Archive;
        std::vector<size_t> Selected;
    };
    std::vector<OpenedWar> opened;
    size_t matched = 0;
    for (const auto& war : wars)
    {
        std::unique_ptr<WarcArchive> warc;
        try
        {
            warc = WarcOpener::TryOpen(std::make_unique<ArcView>(Files::Combine(folder, war)), scheme);
        }
        catch (const std::exception& ex)
        {
            std::fprintf(stderr, "# %s: %s\n", war.c_str(), ex.what());
        }
        if (!warc)
            continue;
        OpenedWar item{war, std::move(warc), {}};
        for (size_t i = 0; i < item.Archive->Entries.size(); i++)
        {
            const auto& e = item.Archive->Entries[i];
            if (filter.empty() || Text::FoldCase(e.Name).find(filter) != std::string::npos)
                item.Selected.push_back(i);
        }
        matched += item.Selected.size();
        if (!item.Selected.empty())
            opened.push_back(std::move(item));
    }

    std::printf("# scheme %s, matched %zu entries, repeat %d\n", scheme->Name.c_str(), matched, repeat);
    std::map<std::string, StageTotals> firstPass, laterPasses;
    int bad = 0;
    for (int pass = 0; pass < repeat; pass++)
    {
        auto& bucket = pass == 0 ? firstPass : laterPasses;
        for (auto& item : opened)
        {
            for (size_t idx : item.Selected)
            {
                const auto& entry = item.Archive->Entries[idx];
                EntryTimes t{};
                try
                {
                    Bytes data = WarcOpener::OpenEntry(*item.Archive, entry, &t);
                    double total = t.ReadMs + t.DecryptMs + t.UnpackMs + t.PostDecryptMs;
                    std::printf("pass %d\t%s\t%s\t%s\t%u\t%u\tread=%.3f\tdecrypt=%.3f\tunpack=%.3f\tpost=%.3f\ttotal=%.3f\n",
                                pass + 1, item.Name.c_str(), entry.Name.c_str(), t.Compression, t.PackedBytes, t.UnpackedBytes,
                                t.ReadMs, t.DecryptMs, t.UnpackMs, t.PostDecryptMs, total);
                    bucket[t.Compression].Add(t);
                    (void)data;
                }
                catch (const std::exception& ex)
                {
                    std::printf("pass %d\t%s\t%s\tERROR\t%s\n", pass + 1, item.Name.c_str(), entry.Name.c_str(), ex.what());
                    bad++;
                }
            }
        }
    }

    PrintSummary("First pass (run 1)", firstPass);
    if (repeat > 1)
        PrintSummary("Later passes (runs 2..N, cached)", laterPasses);
    return bad == 0 ? 0 : 2;
}

} // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t** argv)
{
    std::vector<std::string> args;
    for (int i = 0; i < argc; i++)
        args.push_back(Files::ToUtf8(std::filesystem::path(argv[i])));
    return Run(argc, args.data());
}
#else
int main(int argc, char** argv)
{
    std::vector<std::string> args(argv, argv + argc);
    return Run(argc, args.data());
}
#endif
