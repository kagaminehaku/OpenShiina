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

/// The scheme as a candidate when every file tried came out right, else none.
std::optional<SchemeDetector::Candidate> Try(const std::shared_ptr<archives::EncryptionScheme>& scheme, const std::vector<std::string>& paths)
{
    int right = 0, tried = 0;
    for (const std::string& path : paths)
    {
        if (tried >= FilesInAll)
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
        int here = 0;
        for (const auto& entry : archive->Entries)
        {
            auto start = KnownStart(entry.Name);
            if (!start)
                continue;
            tried++;
            try
            {
                Bytes bytes = archives::WarcOpener::OpenEntry(*archive, entry);
                if (bytes.size() >= start->size() && std::memcmp(bytes.data(), start->data(), start->size()) == 0)
                    right++;
            }
            catch (...)
            {
                // a wrong key: the file does not unpack
            }
            if (++here >= FilesPerArchive)
                break;
        }
        // a file that came out wrong: no need to go on
        if (right < tried)
            return std::nullopt;
    }
    if (tried > 0 && right == tried)
        return SchemeDetector::Candidate{scheme->Name, right, tried};
    return std::nullopt;
}

} // namespace

std::vector<SchemeDetector::Candidate> SchemeDetector::Detect(const std::string& folder)
{
    std::vector<Candidate> results;
    auto* formats = archives::FormatManager::Instance();
    if (!formats || !Files::IsDirectory(folder))
        return results;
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
    std::vector<std::string> paths;
    for (auto& [length, path] : sized)
        paths.push_back(std::move(path));
    if (paths.empty())
        return results;
    for (const auto& scheme : formats->KnownSchemes())
        if (auto candidate = Try(scheme, paths))
            results.push_back(std::move(*candidate));
    std::stable_sort(results.begin(), results.end(), [](const Candidate& a, const Candidate& b) {
        if (a.Tried != b.Tried)
            return a.Tried > b.Tried;
        return Text::LessIgnoreCase(a.Name, b.Name);
    });
    return results;
}

} // namespace openshiina::game
