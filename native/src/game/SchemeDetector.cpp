#include "game/SchemeDetector.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <memory>
#include <optional>
#include <string_view>

#include "archives/FormatManager.h"
#include "archives/WarcOpener.h"
#include "io/ArcView.h"
#include "platform/Files.h"
#include "text/Text.h"

namespace openshiina::game {

namespace {

// Files a scheme is tried on: per archive, the first few with a known start, in the smallest
// archives first (their indexes are the quickest to decode) until FilesInAll were tried
constexpr int FilesPerArchive = 3, FilesInAll = 6;

/// The first bytes a file of that name has once decoded, or none for one without such a start.
std::optional<std::string_view> KnownStart(const std::string& name)
{
    std::string extension = Files::Extension(name);
    if (Text::EqualsIgnoreCase(extension, ".s25"))
        return std::string_view("S25\0", 4);
    if (Text::EqualsIgnoreCase(extension, ".ogg"))
        return std::string_view("OggS", 4);
    if (Text::EqualsIgnoreCase(extension, ".wav"))
        return std::string_view("RIFF", 4);
    return std::nullopt;
}

/// What came of a scheme on the archives: how many of them it opened, the files tried and right.
struct Trial
{
    int Opened = 0, Right = 0, Tried = 0;
    bool Decodes() const { return Tried > 0 && Right == Tried; }
};

/// The scheme on a few files of the archives, up to the first archive with one that came out wrong.
Trial Try(const std::shared_ptr<archives::EncryptionScheme>& scheme, const std::vector<std::string>& paths)
{
    Trial trial;
    for (const std::string& path : paths)
    {
        if (trial.Tried >= FilesInAll)
            break;
        std::unique_ptr<archives::WarcArchive> archive;
        try
        {
            archive = archives::WarcOpener::TryOpen(std::make_unique<ArcView>(path), scheme);
        }
        catch (...)
        {
            archive = nullptr;
        }
        if (!archive)
            continue;
        trial.Opened++;
        int here = 0;
        for (const auto& entry : archive->Entries)
        {
            auto start = KnownStart(entry.Name);
            if (!start)
                continue;
            trial.Tried++;
            try
            {
                Bytes bytes = archives::WarcOpener::OpenEntry(*archive, entry);
                if (bytes.size() >= start->size() && std::memcmp(bytes.data(), start->data(), start->size()) == 0)
                    trial.Right++;
            }
            catch (...)
            {
                // a wrong key: the file does not unpack
            }
            if (++here >= FilesPerArchive)
                break;
        }
        // a file that came out wrong: no need to go on
        if (trial.Right < trial.Tried)
            break;
    }
    return trial;
}

/// The folder's .WAR files, the smallest first.
std::vector<std::string> Archives(const std::string& folder)
{
    std::vector<std::string> paths;
    if (!Files::IsDirectory(folder))
        return paths;
    std::vector<std::pair<int64_t, std::string>> sized;
    for (const std::string& name : Files::FileNames(folder))
    {
        if (!Text::EqualsIgnoreCase(Files::Extension(name), ".war"))
            continue;
        std::string path = Files::Combine(folder, name);
        std::error_code error;
        auto length = std::filesystem::file_size(Files::ToPath(path), error);
        if (!error)
            sized.emplace_back(int64_t(length), path);
    }
    std::stable_sort(sized.begin(), sized.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (auto& [length, path] : sized)
        paths.push_back(std::move(path));
    return paths;
}

} // namespace

std::vector<SchemeDetector::Candidate> SchemeDetector::Detect(const std::string& folder)
{
    std::vector<Candidate> results;
    auto* formats = archives::FormatManager::Instance();
    auto paths = Archives(folder);
    if (!formats || paths.empty())
        return results;
    for (const auto& scheme : formats->KnownSchemes())
        if (Trial trial = Try(scheme, paths); trial.Decodes())
            results.push_back(Candidate{scheme->Name, trial.Right, trial.Tried});
    std::stable_sort(results.begin(), results.end(), [](const Candidate& a, const Candidate& b) {
        if (a.Tried != b.Tried)
            return a.Tried > b.Tried;
        return Text::LessIgnoreCase(a.Name, b.Name);
    });
    return results;
}

std::shared_ptr<archives::EncryptionScheme> SchemeDetector::Fitting(std::shared_ptr<archives::EncryptionScheme> told, const std::string& folder)
{
    auto* formats = archives::FormatManager::Instance();
    auto paths = Archives(folder);
    if (!told || !formats || paths.empty())
        return told;
    // (archives without keys: every scheme opens them; none with a known start: nothing tells)
    if (auto version = archives::WarcOpener::ArchiveVersion(paths.front()); version && archives::WarcOpener::NeedsNoScheme(*version))
        return told;
    Trial trial = Try(told, paths);
    if (trial.Decodes() || (trial.Opened > 0 && trial.Tried == 0))
        return told;
    for (const auto& candidate : Detect(folder))
        if (auto found = formats->GetScheme(candidate.Name))
        {
            auto fitting = std::make_shared<archives::EncryptionScheme>(*found);
            fitting->Name = told->Name;
            fitting->OriginalTitle = told->OriginalTitle;
            fitting->LargeAddressAware = told->LargeAddressAware;
            return fitting;
        }
    return told;
}

} // namespace openshiina::game
