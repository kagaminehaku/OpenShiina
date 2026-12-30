// scnboot: the C# test runner tests/OpenShiina.ScnBoot on the C++ core - a game's scripts run with
// no screen, the clock 1/60 s a frame, music never decoded but its length known - with the
// switches and the output tests/sweep.ps1 reads (sweep.ps1 -Engine cpp):
//
//   scnboot <game folder> [frames] [picture folder] [every]
//
//   SCNBOOT_LIST=1                 the scenarios with message lines, "name<TAB>lines" each
//   SCNBOOT_PLAYFROM=FILE.TXT:line "Play from here" (ScnVm.Warp.cpp); the lines shown as "[line] id at frame"
//   SCNBOOT_SWEEP=1                that scenario run through: Ctrl held (let go 24 frames of 48),
//                                  Return every 12 frames, a click every 48 (a grid of 3 x 3 places,
//                                  SCNBOOT_SWEEP_CLICKS=safe / center / "x,y;x,y" for others), until a
//                                  line of another scenario shows or every line of this one has, or
//                                  none new for SCNBOOT_SWEEP_STUCK frames (9000; a movie playing is
//                                  not counted); then the "[sweep]" line
//   SCNBOOT_SWEEP_RETURN=0 / SCNBOOT_SWEEP_SHUFFLE=1 / SCNBOOT_SWEEP_FROM / SCNBOOT_SWEEP_UNTIL as ScnBoot's;
//   SCNBOOT_SWEEP_ON=1: on into the scenarios after it (a scene that needs the story before it)
//   SCNBOOT_MODULE="first.scn=module.scn"  a story of SCN modules, one module at a time: the first time
//                                  the scripts read the module their story starts with, the other is
//                                  read in its place; with SCNBOOT_SWEEP=1 the run ends when the module
//                                  after it is read ("done (next module ...)"), or stuck when no file
//                                  is read for the first time for SCNBOOT_SWEEP_STUCK frames
//   SCNBOOT_FILES=1                the files of the archives as the scripts read them
//   SCNBOOT_PRESS="frame:key[:frames],..."   SCNBOOT_MOUSE="frame:x,y[:buttons[:frames]];..."
//   SCNBOOT_SAVES=folder (default: the temporary folder's openshiina-scnboot\<game>)
//   SCNBOOT_CACHE=MB, SCNBOOT_BGLOAD=1, SCNBOOT_AHEAD=0, SCNBOOT_STALL=seconds (60) as ScnBoot's
//   SCNBOOT_DATA=folder of Formats.Json and ScnOps (default: the repository's src/OpenShiina.Core/Data)
//   SCNBOOT_TRANSLATION=none (the original, whatever the game folder's translation\ holds) or a folder
//
// Not here (ScnBoot's alone, the C# engine's tools): the sweep's "auto" clicks (ClickSeeker),
// VERIFY_NATIVE (no x86 interpreter in the core yet), the GPU, pokes and dumps.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <format>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include <miniz.h>

#define STB_VORBIS_HEADER_ONLY
#include "stb_vorbis/stb_vorbis.c"

#include "archives/FormatManager.h"
#include "archives/WarcOpener.h"
#include "audio/AudioDecoder.h"
#include "game/GameData.h"
#include "game/GameSetup.h"
#include "game/SchemeDetector.h"
#include "io/ArcView.h"
#include "platform/Files.h"
#ifdef _WIN32
#include "platform/GdiFonts.h"
#include "platform/GdiShapes.h"
#else
#include "platform/DibShapes.h"
#endif
#ifdef OPENSHIINA_VULKAN
#include "platform/VulkanAccelerator.h"
#endif
#include "scripting/ParallelRows.h"
#include "scripting/ScnVm.h"
#include "scripting/Simd.h"
#include "text/Text.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#undef MessageBox
#endif

using namespace openshiina;
using namespace openshiina::scripting;

namespace {

std::string Env(const char* name)
{
    const char* v = std::getenv(name);
    return v ? v : "";
}

int EnvInt(const char* name, int fallback)
{
    std::string v = Env(name);
    return v.empty() ? fallback : std::atoi(v.c_str());
}

std::vector<std::string> Split(const std::string& text, char separator)
{
    std::vector<std::string> items;
    for (size_t start = 0; start <= text.size();)
    {
        size_t end = text.find(separator, start);
        if (end == std::string::npos)
            end = text.size();
        if (end > start)
            items.push_back(text.substr(start, end - start));
        start = end + 1;
    }
    return items;
}

std::string Utf8(const std::string& sjis) { return Text::Cp932ToUtf8(sjis); }

std::string Slashes(std::string name)
{
    for (char& c : name)
        if (c == '/')
            c = '\\';
    return name;
}

// ---- Scenario text (C# Game/ScenarioText.ReadScenarios, and ScnBoot's count of message lines) ----

/// The text's characters (UTF-8 in, code points out).
std::u32string Codepoints(const std::string& utf8)
{
    std::u32string out;
    for (size_t i = 0; i < utf8.size();)
    {
        uint8_t b = uint8_t(utf8[i]);
        int n = b < 0x80 ? 1 : (b & 0xE0) == 0xC0 ? 2 : (b & 0xF0) == 0xE0 ? 3 : 4;
        char32_t c = n == 1 ? b : n == 2 ? (b & 0x1F) : n == 3 ? (b & 0x0F) : (b & 0x07);
        for (int k = 1; k < n && i + size_t(k) < utf8.size(); k++)
            c = c << 6 | (uint8_t(utf8[i + size_t(k)]) & 0x3F);
        out.push_back(c);
        i += size_t(n);
    }
    return out;
}

bool IsSpace(char32_t c)
{
    return (c >= 0x09 && c <= 0x0D) || c == 0x20 || c == 0x85 || c == 0xA0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200A) || c == 0x2028
           || c == 0x2029 || c == 0x202F || c == 0x205F || c == 0x3000;
}

/// A message line as ScnBoot counts them: not empty once trimmed, not a comment, command or speaker.
bool MessageLine(const std::u32string& line)
{
    size_t a = 0;
    while (a < line.size() && IsSpace(line[a]))
        a++;
    if (a == line.size())
        return false;
    char32_t first = line[a];
    return first != U';' && first != U'$' && first != U'【';
}

/// The scenario's lines (Shift-JIS decoded), split at '\n' as string.Split does.
std::vector<std::u32string> ScenarioLines(const Bytes& data)
{
    std::vector<std::u32string> lines;
    std::u32string all = Codepoints(Text::Cp932ToUtf8(data.data(), data.size()));
    size_t start = 0;
    for (;;)
    {
        size_t end = all.find(U'\n', start);
        lines.push_back(all.substr(start, end == std::u32string::npos ? std::u32string::npos : end - start));
        if (end == std::u32string::npos)
            break;
        start = end + 1;
    }
    return lines;
}

/// The game's scenarios: every .TXT of its archives (by name, the first archive that has it), in
/// the archives' order (their file names, case ignored).
std::vector<std::pair<std::string, Bytes>> ReadScenarios(const std::string& folder, const std::shared_ptr<archives::EncryptionScheme>& scheme)
{
    std::vector<std::string> paths;
    for (const std::string& name : Files::FileNames(folder))
        if (Text::EqualsIgnoreCase(Files::Extension(name), ".war"))
            paths.push_back(name);
    std::sort(paths.begin(), paths.end(), [](const std::string& a, const std::string& b) { return Text::LessIgnoreCase(a, b); });
    std::vector<std::pair<std::string, Bytes>> scenarios;
    std::set<std::string> seen;
    for (const std::string& name : paths)
    {
        std::unique_ptr<archives::WarcArchive> warc;
        try
        {
            warc = archives::WarcOpener::TryOpen(std::make_unique<ArcView>(Files::Combine(folder, name)), scheme);
        }
        catch (...)
        {
            warc = nullptr;
        }
        if (!warc)
            continue;
        for (const auto& entry : warc->Entries)
        {
            std::string file = entry.Name;
            size_t slash = file.find_last_of("\\/");
            if (slash != std::string::npos)
                file = file.substr(slash + 1);
            if (file.size() < 4 || !Text::EqualsIgnoreCase(file.substr(file.size() - 4), ".TXT"))
                continue;
            std::string folded = Text::FoldCase(file);
            if (!seen.insert(folded).second)
                continue;
            try
            {
                scenarios.emplace_back(file, archives::WarcOpener::OpenEntry(*warc, entry));
            }
            catch (...)
            {
            }
        }
    }
    return scenarios;
}

// ---- Music: only its length known (ScnBoot's TestMusic) ----

class TestMusic : public IScnMusic
{
public:
    explicit TestMusic(const uint32_t& clock) : m_clock(clock) {}

    int Open(const Bytes& file) override
    {
        int stream = m_next++;
        if (auto ms = LengthMs(file))
            m_lengths[stream] = *ms;
        std::printf("  [music] %zu bytes\n", file.size());
        return stream;
    }

    void Close(int stream) override { std::printf("  [music] close %d\n", stream); }

    void Play(int stream, bool loop) override
    {
        std::printf("  [music] play %d%s\n", stream, loop ? " looping" : "");
        if (loop)
            m_playedAt.erase(stream);
        else
            m_playedAt[stream] = m_clock;
    }

    void Stop(int) override {}
    void Pause(int stream) override { std::printf("  [music] pause %d\n", stream); }
    void Resume(int stream) override { std::printf("  [music] resume %d\n", stream); }
    void SetVolume(int stream, int volume) override { std::printf("  [music] volume %d %d\n", stream, volume); }

    // (a stream played without looping plays until its length went by: a staff roll that waits for its music)
    bool IsPlaying(int stream) override
    {
        auto at = m_playedAt.find(stream);
        auto length = m_lengths.find(stream);
        return at == m_playedAt.end() || length == m_lengths.end() || double(m_clock - at->second) < length->second;
    }

private:
    static std::optional<double> LengthMs(const Bytes& file)
    {
        if (file.size() < 4)
            return std::nullopt;
        uint32_t magic;
        std::memcpy(&magic, file.data(), 4);
        std::optional<Bytes> ogg, riff;
        if ((magic & 0xFFFFFF) == 0x56474F)
            ogg = audio::AudioDecoder::DecodeOgv(file);
        else if (magic == 0x5367674F)
            ogg = file;
        else if ((magic & 0xFFFFFF) == 0x444150)
            riff = audio::AudioDecoder::DecodePad(file);
        else if (magic == 0x46464952)
            riff = file;
        if (ogg)
        {
            int error = 0;
            stb_vorbis* v = stb_vorbis_open_memory(ogg->data(), int(ogg->size()), &error, nullptr);
            if (!v)
                return std::nullopt;
            double seconds = stb_vorbis_stream_length_in_seconds(v);
            stb_vorbis_close(v);
            return seconds * 1000;
        }
        if (riff)
        {
            // fmt's byte rate, data's size
            uint32_t byteRate = 0, dataSize = 0;
            for (size_t at = 12; at + 8 <= riff->size();)
            {
                uint32_t size;
                std::memcpy(&size, riff->data() + at + 4, 4);
                if (std::memcmp(riff->data() + at, "fmt ", 4) == 0 && at + 20 <= riff->size())
                    std::memcpy(&byteRate, riff->data() + at + 16, 4);
                if (std::memcmp(riff->data() + at, "data", 4) == 0)
                    dataSize = size;
                at += 8 + size + (size & 1);
            }
            if (byteRate > 0)
                return double(dataSize) * 1000.0 / byteRate;
        }
        return std::nullopt;
    }

    const uint32_t& m_clock;
    int m_next = 1;
    std::map<int, double> m_lengths;
    std::map<int, uint32_t> m_playedAt;
};

// ---- The host: files of the game, saves in the test folder, input from the switches ----

class Host : public IScnHost
{
public:
    Host(game::GameData& data, std::string saveFolder) : m_data(data), m_saveFolder(std::move(saveFolder)), m_music(Clock)
    {
        for (const std::string& item : Split(Env("SCNBOOT_PRESS"), ','))
        {
            auto p = Split(item, ':');
            if (p.size() < 2)
                continue;
            int from = std::stoi(p[0]);
            int key = p[1].rfind("0x", 0) == 0 || p[1].rfind("0X", 0) == 0 ? std::stoi(p[1].substr(2), nullptr, 16) : std::stoi(p[1]);
            int frames = p.size() > 2 ? std::stoi(p[2]) : 3;
            m_presses.push_back({from, from + frames - 1, key});
        }
        for (const std::string& item : Split(Env("SCNBOOT_MOUSE"), ';'))
        {
            auto p = Split(item, ':');
            if (p.size() < 2)
                continue;
            auto xy = Split(p[1], ',');
            if (xy.size() < 2)
                continue;
            Click m{};
            m.From = std::stoi(p[0]);
            m.X = std::stoi(xy[0]);
            m.Y = std::stoi(xy[1]);
            m.Buttons = p.size() > 2 ? std::stoi(p[2]) : 0;
            m.To = m.From + (p.size() > 3 ? std::stoi(p[3]) : 3) - 1;
            m_mouse.push_back(m);
        }
        std::stable_sort(m_mouse.begin(), m_mouse.end(), [](const Click& a, const Click& b) { return a.From < b.From; });
    }

    uint32_t Clock = 0;
    int Frame = 0;

    // The sweep (SCNBOOT_SWEEP): its frames, Return, the click places
    bool Sweep = Env("SCNBOOT_SWEEP") == "1";
    int SweepFrom = EnvInt("SCNBOOT_SWEEP_FROM", 0);
    int SweepUntil = Env("SCNBOOT_SWEEP_UNTIL").empty() ? INT32_MAX : EnvInt("SCNBOOT_SWEEP_UNTIL", INT32_MAX);
    bool SweepReturnOn = Env("SCNBOOT_SWEEP_RETURN") != "0";
    bool SweepShuffle = Env("SCNBOOT_SWEEP_SHUFFLE") == "1";
    std::vector<std::pair<int, int>> SweepClicks{{0, 0}};

    bool Sweeping() const { return Sweep && Frame >= SweepFrom && Frame < SweepUntil; }
    bool SweepCtrl() const { return Sweeping() && (Frame % 48 < 12 || Frame % 48 >= 36); }
    bool SweepReturn() const { return Sweeping() && SweepReturnOn; }
    bool SweepClicking() const { return Sweeping() && (Frame % 48 == 24 || Frame % 48 == 25); }

    bool KeyDown(int key) override
    {
        if (((key == 0x11 || key == 0xA2) && SweepCtrl()) || (SweepReturn() && key == 0x0D && Frame % 12 < 2))
            return true;
        for (const auto& p : m_presses)
            if (p.Key == key && Frame >= p.From && Frame <= p.To)
                return true;
        return false;
    }

    std::pair<int, int> MousePosition() override
    {
        if (Sweeping())
        {
            size_t n = SweepClicks.size();
            size_t at = SweepShuffle ? size_t((uint32_t(Frame / 48) * 2654435761u >> 16) % n) : size_t(Frame / 48) % n;
            return SweepClicks[at];
        }
        std::pair<int, int> at{0, 0};
        for (const Click& m : m_mouse)
            if (m.From <= Frame)
                at = {m.X, m.Y};
        return at;
    }

    int MouseButtons() override
    {
        if (SweepClicking())
            return 1;
        for (const Click& m : m_mouse)
            if (m.From <= Frame && Frame <= m.To)
                return m.Buttons;
        return 0;
    }

    /// The window messages of this frame: keys and buttons that go down or up.
    std::vector<std::pair<int, int>> Messages() const
    {
        std::vector<std::pair<int, int>> messages;
        if (Sweep && Frame == SweepUntil)
            messages.emplace_back(ScnMessage::KeyUp, 0x11);
        if (Sweeping())
        {
            if (Frame == SweepFrom || Frame % 48 == 36)
                messages.emplace_back(ScnMessage::KeyDown, 0x11);
            if (Frame % 48 == 12)
                messages.emplace_back(ScnMessage::KeyUp, 0x11);
            if (SweepReturnOn && Frame % 12 == 0)
                messages.emplace_back(ScnMessage::KeyDown, 0x0D);
            if (SweepReturnOn && Frame % 12 == 2)
                messages.emplace_back(ScnMessage::KeyUp, 0x0D);
            if (Frame % 48 == 24)
                messages.emplace_back(ScnMessage::LButtonDown, 1);
            if (Frame % 48 == 26)
                messages.emplace_back(ScnMessage::LButtonUp, 0);
        }
        for (const auto& p : m_presses)
        {
            if (p.From == Frame)
                messages.emplace_back(ScnMessage::KeyDown, p.Key);
            if (p.To + 1 == Frame)
                messages.emplace_back(ScnMessage::KeyUp, p.Key);
        }
        const std::tuple<int, int, int> buttons[] = {{1, ScnMessage::LButtonDown, ScnMessage::LButtonUp},
                                                     {2, ScnMessage::RButtonDown, ScnMessage::RButtonUp},
                                                     {4, ScnMessage::MButtonDown, ScnMessage::MButtonUp}};
        for (const Click& m : m_mouse)
            for (const auto& [bit, down, up] : buttons)
            {
                if ((m.Buttons & bit) == 0)
                    continue;
                if (m.From == Frame)
                    messages.emplace_back(down, bit);
                if (m.To + 1 == Frame)
                    messages.emplace_back(up, 0);
            }
        return messages;
    }

    std::string SaveFolder() override { return m_saveFolder; }
    bool ReadSaveFile(const std::string& name, Bytes& data) override { return Files::ReadAll(SavePath(name), data); }

    void WriteSaveFile(const std::string& name, const Bytes& bytes) override
    {
        std::printf("  [write] %s (%zu bytes)\n", Utf8(name).c_str(), bytes.size());
        if (std::FILE* f = Files::Open(SavePath(name), "wb"))
        {
            std::fwrite(bytes.data(), 1, bytes.size(), f);
            std::fclose(f);
        }
    }

    void DeleteSaveFile(const std::string& name) override
    {
        std::error_code error;
        std::filesystem::remove(Files::ToPath(SavePath(name)), error);
    }

    int MessageBox(const std::string& text, const std::string&, int type) override
    {
        std::printf("  [message box %d] %s\n", type, Utf8(text).c_str());
        return (type & 0xF) == 4 || (type & 0xF) == 3 ? 6 : 1;    // yes / OK
    }

    // SCNBOOT_MODULE: whether the module was read in the first one's place, the module read after it,
    // and the frame of the last file read for the first time (the story going on)
    bool ModuleSwapped = false;
    std::string NextModule;
    int LastNewFile = 0;

    bool ReadFile(const std::string& name, Bytes& data) override
    {
        std::string path = Slashes(Utf8(name));
        std::string file = Text::FoldCase(path);
        file = file.substr(file.find_last_of("/\\") + 1);
        if (m_module.size() == 2 && file.ends_with(Text::FoldCase(".scn")))
        {
            if (!ModuleSwapped && file == Text::FoldCase(m_module[0]))
            {
                ModuleSwapped = true;
                path = path.substr(0, path.size() - file.size()) + m_module[1];
                file = Text::FoldCase(m_module[1]);
                std::printf("[module] %s in place of %s at %d\n", m_module[1].c_str(), m_module[0].c_str(), Frame);
            }
            else if (ModuleSwapped && NextModule.empty() && file != Text::FoldCase(m_module[1]))
                NextModule = file;
        }
        bool read = m_data.Read(path, data);
        if (m_filesRead.insert(file).second)
            LastNewFile = Frame;
        if (m_traceFiles)
            std::printf("[file] %s %lld at %d\n", path.c_str(), read ? (long long)data.size() : -1LL, Frame);
        return read;
    }
    std::optional<int64_t> ArchiveFileSize(const std::string& name) override { return m_data.Size(Slashes(Utf8(name))); }
    std::optional<int64_t> ArchiveFileSize(const std::string& archive, const std::string& name) override
    {
        return m_data.Size(Utf8(archive), Slashes(Utf8(name)));
    }
    std::vector<std::string> ArchiveFileNames(const std::string& extension) override
    {
        std::vector<std::string> names;
        for (const auto& name : m_data.Names(extension))
            names.push_back(Text::Utf8ToCp932(name));
        return names;
    }
    bool MountArchive(const std::string& archive, bool mounted) override { return m_data.Mount(Utf8(archive), mounted); }
    bool ExecutableCopy(const std::string& name, Bytes& data) override { return m_data.ExecutableCopy(LooseFileSize(name), data); }

    std::optional<int64_t> LooseFileSize(const std::string& name) override
    {
        if (auto other = Translated(name))
        {
            if (other->empty())
                return std::nullopt;
            std::error_code error;
            auto size = std::filesystem::file_size(Files::ToPath(*other), error);
            return error ? std::nullopt : std::optional<int64_t>(int64_t(size));
        }
        Bytes bytes;
        if (Text::EqualsIgnoreCase(Utf8(name), "RIO.INI"))
            return ReadLooseFile(name, bytes) ? std::optional<int64_t>(int64_t(bytes.size())) : std::nullopt;
        auto path = m_data.LooseFile(Utf8(name));
        if (!path)
            return std::nullopt;
        std::error_code error;
        auto size = std::filesystem::file_size(Files::ToPath(*path), error);
        return error ? std::nullopt : std::optional<int64_t>(int64_t(size));
    }

    bool ReadLooseFile(const std::string& name, Bytes& data) override
    {
        if (auto other = Translated(name))
            return !other->empty() && Files::ReadAll(*other, data);
        auto path = m_data.LooseFile(Utf8(name));
        return path && Files::ReadAll(*path, data);
    }

    uint32_t Milliseconds() override { return Clock; }
#ifdef _WIN32
    IScnFonts* Fonts() override { return &m_fonts; }
#endif
    IScnShapes* Shapes() override { return &m_shapes; }
    IScnMusic* Music() override { return &m_music; }
    void SetTitle(const std::string& title) override { std::printf("  [title] %s\n", Utf8(title).c_str()); }
    void SetFullScreen(bool full) override { std::printf("  [full screen] %s\n", full ? "True" : "False"); }

private:
    struct Press
    {
        int From, To, Key;
    };
    struct Click
    {
        int From, X, Y, Buttons, To;
    };
    std::vector<Press> m_presses;
    std::vector<Click> m_mouse;

    std::string SavePath(const std::string& name) { return Files::Combine(m_saveFolder, Files::FileName(Utf8(name))); }

    // SCNBOOT_TRANSLATION (as ScnBoot's): "none" plays the original whatever the game folder holds,
    // a folder reads the translation from there (a shared one downloaded); unset: the game folder's own
    std::string m_translation = Env("SCNBOOT_TRANSLATION");

    /// A file of the game folder's translation\ as SCNBOOT_TRANSLATION has it: none when it is not one
    /// of those or the setting is unset, an empty path when there is none to read.
    std::optional<std::string> Translated(const std::string& name) const
    {
        if (m_translation.empty())
            return std::nullopt;
        std::string utf8 = Utf8(name);
        constexpr std::string_view prefix = "translation";
        if (utf8.size() <= prefix.size() + 1 || !Text::EqualsIgnoreCase(utf8.substr(0, prefix.size()), prefix)
            || (utf8[prefix.size()] != '\\' && utf8[prefix.size()] != '/'))
            return std::nullopt;
        if (m_translation == "none")
            return std::string();
        std::string rest = utf8.substr(prefix.size() + 1);
        for (char& c : rest)
            if (c == '\\')
                c = '/';
        return Files::Combine(m_translation, rest);
    }

    game::GameData& m_data;
    std::string m_saveFolder;
    std::vector<std::string> m_module = Split(Env("SCNBOOT_MODULE"), '=');
    std::set<std::string> m_filesRead;
    bool m_traceFiles = Env("SCNBOOT_FILES") == "1";
#ifdef _WIN32
    platform::GdiFonts m_fonts;
    platform::GdiShapes m_shapes;
#else
    platform::DibShapes m_shapes;
#endif
    TestMusic m_music;
};

/// The window's picture (BGR rows) as frame_NNNN.png in folder.
void SaveScreen(ScnVm& vm, const std::string& folder, int frame)
{
    const Bytes& window = vm.Window();
    int w = vm.ScreenWidth, h = vm.ScreenHeight;
    Bytes rgb(size_t(w) * size_t(h) * 3);
    for (size_t i = 0; i + 2 < rgb.size() && i + 2 < window.size(); i += 3)
    {
        rgb[i] = window[i + 2];
        rgb[i + 1] = window[i + 1];
        rgb[i + 2] = window[i];
    }
    size_t length = 0;
    void* png = tdefl_write_image_to_png_file_in_memory_ex(rgb.data(), w, h, 3, &length, 6, MZ_FALSE);
    if (!png)
        return;
    if (std::FILE* f = Files::Open(Files::Combine(folder, std::format("frame_{:04}.png", frame)), "wb"))
    {
        std::fwrite(png, 1, length, f);
        std::fclose(f);
    }
    mz_free(png);
}

std::string Match(const std::string& text, const char* pattern)
{
    std::smatch m;
    std::regex re(pattern, std::regex::icase);
    return std::regex_search(text, m, re) ? m[1].str() : std::string();
}

std::string Trim(const std::string& text)
{
    size_t a = text.find_first_not_of(" \t\r"), b = text.find_last_not_of(" \t\r");
    return a == std::string::npos ? std::string() : text.substr(a, b - a + 1);
}

/// The data folder: SCNBOOT_DATA, else the repository's src/OpenShiina.Core/Data above this program.
std::string DataFolder(const std::string& program)
{
    if (std::string set = Env("SCNBOOT_DATA"); !set.empty())
        return set;
    std::error_code error;
    for (auto d = std::filesystem::absolute(Files::ToPath(program), error).parent_path(); !d.empty(); d = d.parent_path())
    {
        auto data = d / "src" / "OpenShiina.Core" / "Data";
        if (std::filesystem::exists(data / "ScnOps", error))
            return Files::ToUtf8(data);
        if (d == d.root_path())
            break;
    }
    return "";
}

std::atomic<int> s_frame{0};

/// SCNBOOT_STALL: a frame that runs on for that many seconds (60) ends the run (exit code 3).
void StartWatchdog()
{
    int limit = EnvInt("SCNBOOT_STALL", 60);
    std::thread([limit] {
        int last = -1;
        auto since = std::chrono::steady_clock::now();
        bool told = false;
        for (;;)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            int current = s_frame.load();
            if (current != last)
            {
                last = current;
                since = std::chrono::steady_clock::now();
                told = false;
                continue;
            }
            double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - since).count();
            if (seconds >= 5 && !told)
            {
                told = true;
                std::printf("  [stall] frame %d has run %.0f s\n", current, seconds);
                std::fflush(stdout);
            }
            if (seconds >= limit)
            {
                std::printf("  [stall] stopping: frame %d ran over %d s (SCNBOOT_STALL)\n", current, limit);
                std::fflush(stdout);
                std::_Exit(3);
            }
        }
    }).detach();
}

} // namespace

int Run(int argc, std::string* argv)
{
    if (argc < 2)
    {
        std::printf("scnboot <game folder> [frames] [picture folder] [every]\n");
        return 2;
    }
    std::string folder = argv[1];
    int frames = argc > 2 ? std::stoi(argv[2]) : 600;
    std::string pictures = argc > 3 ? argv[3] : "";
    int every = argc > 4 ? std::max(1, std::stoi(argv[4])) : 10;
    if (!pictures.empty())
        Files::CreateDirectories(pictures);
    std::string dataFolder = DataFolder(argv[0]);
    if (dataFolder.empty())
    {
        std::printf("No data folder (Formats.Json and ScnOps): set SCNBOOT_DATA.\n");
        return 1;
    }
    archives::FormatManager::SetInstance(std::make_unique<archives::FormatManager>(Files::Combine(dataFolder, "Formats.Json")));

    auto archive = game::GameData::FindArchive(folder);
    auto scheme = archive ? archives::FormatManager::Instance()->SchemeForArchive(*archive) : nullptr;
    if (scheme)
        scheme = game::SchemeDetector::Fitting(scheme, folder);
    else
        for (const auto& candidate : game::SchemeDetector::Detect(folder))
            if ((scheme = archives::FormatManager::Instance()->GetScheme(candidate.Name)))
                break;
    if (!scheme)
    {
        std::printf("The game was not recognised.\n");
        return 1;
    }
    // SCNBOOT_LIST=1: the scenarios with message lines, a line each ("name<tab>lines")
    if (Env("SCNBOOT_LIST") == "1")
    {
        for (const auto& [name, data] : ReadScenarios(folder, scheme))
        {
            auto lines = ScenarioLines(data);
            int count = int(std::count_if(lines.begin(), lines.end(), MessageLine));
            if (count > 0)
                std::printf("%s\t%d\n", name.c_str(), count);
        }
        return 0;
    }

    std::string ini;
    if (auto iniPath = game::GameData::EngineIni(folder))
    {
        Bytes bytes;
        if (Files::ReadAll(*iniPath, bytes))
            ini = Text::Cp932ToUtf8(bytes.data(), bytes.size());
    }
    std::string version = Match(ini, R"(v(\d+\.\d+))");
    std::string start = Trim(Match(ini, R"((?:^|\n)Scn=([^\n]+))"));
    auto data = game::GameData::Open(folder, scheme);
    std::printf("%s, engine v%s, first script %s\n", scheme->Name.c_str(), version.c_str(), start.c_str());
    std::printf("  vectors: %s\n", Simd::Name(Simd::Best()));

    std::string saves = Env("SCNBOOT_SAVES");
    if (saves.empty())
        saves = Files::Combine(Files::Combine(Files::ToUtf8(std::filesystem::temp_directory_path()), "openshiina-scnboot"),
                               game::GameSetup::FolderName(scheme->Name));
    Files::CreateDirectories(saves);
    Host host(*data, saves);
    std::string tables = Files::Combine(dataFolder, "ScnOps");
    const auto& opcodes = ScnOpcodes::ForVersion(tables, version, scheme->Name);
#ifdef OPENSHIINA_VULKAN
    // SCNBOOT_GPU=check (every call the GPU can take on both, compared and timed: ScnVm::GpuCheck),
    // on (every such call on the GPU) or auto (the sizes of ScnVm.Accelerator.cpp); the kernels'
    // SPIR-V in SCNBOOT_SHADERS, the device SCNBOOT_GPU_DEVICE (as the "[gpu] device" lines count
    // them; default an integrated one, else a discrete one); SCNBOOT_GPU_INPLACE=0: the scripts' memory copied, never
    // read and written in place
    std::unique_ptr<platform::VulkanAccelerator> gpu;
    std::string gpuMode = Env("SCNBOOT_GPU");
    if (!gpuMode.empty() && gpuMode != "0")
    {
        auto devices = platform::VulkanAccelerator::Devices();
        for (size_t i = 0; i < devices.size(); i++)
            std::printf("[gpu] device %zu: %s\n", i, devices[i].c_str());
        std::string error;
        gpu = platform::VulkanAccelerator::Create(Env("SCNBOOT_SHADERS"), EnvInt("SCNBOOT_GPU_DEVICE", -1), Env("SCNBOOT_GPU_INPLACE") != "0", error);
        if (!gpu)
            std::printf("[gpu] none: %s\n", error.c_str());
        else
            std::printf("[gpu] %s, %s\n", gpu->Name().c_str(), gpuMode.c_str());
    }
#endif
    ScnVm vm(opcodes, host);
#ifdef OPENSHIINA_VULKAN
    if (gpu)
    {
        vm.Accelerator = gpu.get();
        vm.GpuCheck = gpuMode == "check";
        vm.GpuAlways = gpuMode == "on";
    }
#endif
    vm.Game = scheme->Name;
    vm.EngineVersion = int(std::lround(std::stod(version) * 100));
    vm.CodePage = data->TextCodePage();
    if (auto* fonts = host.Fonts())
        fonts->CodePage = vm.CodePage;
    if (vm.CodePage != 932)
        std::printf("  text: code page %d\n", vm.CodePage);
    if (auto w = Match(ini, R"((?:^|\n)WindowWidth=(\d+))"); !w.empty())
        vm.ScreenWidth = std::stoi(w);
    if (auto h = Match(ini, R"((?:^|\n)WindowHeight=(\d+))"); !h.empty())
        vm.ScreenHeight = std::stoi(h);
    vm.LoadInBackground = Env("SCNBOOT_BGLOAD") == "1";
    vm.ReadAhead = Env("SCNBOOT_AHEAD") != "0";
    if (int cache = EnvInt("SCNBOOT_CACHE", 0); cache > 0)
        vm.FileCacheBytes = int64_t(cache) << 20;
    // SCNBOOT_PROFILE=1: the time of each routine and opcode, at the end
    std::unordered_map<std::string, ScnVm::RoutineTime> routineTimes;
    std::unordered_map<int, ScnVm::RoutineTime> opTimes;
    if (Env("SCNBOOT_PROFILE") == "1")
    {
        vm.RoutineTimes = &routineTimes;
        vm.OpTimes = &opTimes;
    }
    vm.ScriptErrorPassed = [&host](const std::string& message) { std::printf("  [script error passed] Frame %d: %s\n", host.Frame, message.c_str()); };

    // The sweep's click places (SCNBOOT_SWEEP_CLICKS)
    std::string clicks = Env("SCNBOOT_SWEEP_CLICKS");
    int sw = vm.ScreenWidth, sh = vm.ScreenHeight;
    host.SweepClicks.clear();
    if (clicks == "center")
        host.SweepClicks = {{sw / 2, sh / 2}};
    else if (clicks == "safe")
    {
        for (int y : {28, 40, 50, 72})
            for (int x : {50, 25, 75})
                if (!(x == 75 && y == 72))
                    host.SweepClicks.emplace_back(sw * x / 100, sh * y / 100);
    }
    else if (!clicks.empty() && clicks != "auto")
    {
        for (const std::string& place : Split(clicks, ';'))
            if (auto xy = Split(place, ','); xy.size() == 2)
                host.SweepClicks.emplace_back(std::stoi(xy[0]), std::stoi(xy[1]));
    }
    if (host.SweepClicks.empty())
        for (int y : {28, 50, 72})
            for (int x : {50, 25, 75})
                host.SweepClicks.emplace_back(sw * x / 100, sh * y / 100);

    // SCNBOOT_PLAYFROM / SCNBOOT_SWEEP
    bool sweep = host.Sweep;
    int sweepStuck = EnvInt("SCNBOOT_SWEEP_STUCK", 9000);
    std::string sweepFile, sweepLast, slowestAt;
    std::optional<std::string> sweepEnd;
    int sweepTotal = 0, sweepLastNew = 0, sweepLastBlock = INT32_MAX;
    bool sweepReachedEnd = false;
    int64_t slowestMs = 0, heapPeak = 0;
    std::set<std::string> sweepSeen;
    std::string sweepPrefix;
    bool sweepOn = Env("SCNBOOT_SWEEP_ON") == "1";
    if (std::string playFrom = Env("SCNBOOT_PLAYFROM"); !playFrom.empty() && playFrom.rfind(':') != std::string::npos && playFrom.rfind(':') > 0)
    {
        size_t colon = playFrom.rfind(':');
        auto scenarios = ReadScenarios(folder, scheme);
        sweepFile = playFrom.substr(0, colon);
        std::vector<std::string> names;
        for (const auto& s : scenarios)
            names.push_back(Text::Utf8ToCp932(s.first));
        vm.PlayFrom(Text::Utf8ToCp932(sweepFile), std::stoi(playFrom.substr(colon + 1)), names);
        // Message lines as text.tsv counts them: not empty, not a comment, command or speaker
        for (const auto& [name, bytes] : scenarios)
            if (Text::EqualsIgnoreCase(name, sweepFile))
            {
                auto text = ScenarioLines(bytes);
                sweepTotal = int(std::count_if(text.begin(), text.end(), MessageLine));
                // The first line (1-based) of the scenario's last message: lines of it shown together are
                // not counted apart, and the game may stand at a screen of its own after it
                int last = -1;
                for (int k = int(text.size()) - 1; k >= 0; k--)
                    if (MessageLine(text[size_t(k)]))
                    {
                        last = k;
                        break;
                    }
                if (last >= 0)
                {
                    int first = last;
                    while (first > 0 && MessageLine(text[size_t(first - 1)]))
                        first--;
                    sweepLastBlock = first + 1;
                }
                break;
            }
        sweepPrefix = Text::FoldCase(sweepFile + ":");
        vm.LineShown = [&](const std::string& id) {
            std::printf("  [line] %s at %d\n", id.c_str(), host.Frame);
            if (!sweep)
                return;
            if (Text::FoldCase(id).rfind(sweepPrefix, 0) != 0)
            {
                // (SCNBOOT_SWEEP_ON=1: the story goes on into the next scenarios, until the frames run out)
                if (!sweepEnd && !sweepOn)
                    sweepEnd = "done (next scenario)";
                sweepLastNew = host.Frame;
                return;
            }
            sweepLast = id;
            // A later line may repeat an earlier one's text, so the block is kept once reached
            if (int line = std::atoi(id.c_str() + id.rfind(':') + 1); line >= sweepLastBlock)
                sweepReachedEnd = true;
            if (sweepSeen.insert(Text::FoldCase(id)).second)
                sweepLastNew = host.Frame;
        };
    }
    if (!vm.LoadModule(0, Text::Utf8ToCp932(start), true))
    {
        std::printf("%s is missing.\n", start.c_str());
        return 1;
    }
    StartWatchdog();

    int frame = 0;
    try
    {
        for (; frame < frames; frame++)
        {
            host.Clock = uint32_t(int64_t(frame) * 1000 / 60);
            host.Frame = frame;
            s_frame = frame;
            auto frameStart = std::chrono::steady_clock::now();
            for (const auto& [message, wParam] : host.Messages())
            {
                bool mouse = message >= ScnMessage::LButtonDown && message <= ScnMessage::MButtonUp;
                auto [mx, my] = host.MousePosition();
                vm.WindowMessage(message, wParam, mouse ? ScnMessage::Point(mx, my) : ScnMessage::Key(0, message == ScnMessage::KeyDown, false));
            }
            if (!vm.RunFrame())
            {
                std::printf("The scripts quit after %d frames.\n", frame);
                break;
            }
            int64_t ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - frameStart).count();
            if (ms >= 1000)
                std::printf("  [slow] frame %d: %lld ms, %d rounds\n", frame, (long long)ms, vm.FrameRounds);
            heapPeak = std::max(heapPeak, vm.HeapInUse);
            if (sweep)
            {
                if (ms > slowestMs)
                {
                    slowestMs = ms;
                    slowestAt = vm.ShownLine.empty() ? std::format("frame {}", frame) : vm.ShownLine;
                }
                if (!sweepEnd && !sweepOn && sweepTotal > 0 && int(sweepSeen.size()) >= sweepTotal)
                    sweepEnd = "done (every line)";
                // SCNBOOT_MODULE: the module's end is the next one read
                if (!sweepEnd && !host.NextModule.empty())
                    sweepEnd = std::format("done (next module {})", host.NextModule);
                if (host.ModuleSwapped)
                    sweepLastNew = std::max(sweepLastNew, host.LastNewFile);
                // A movie playing (an ending of minutes) is not standing still
                if (vm.MoviePlaying())
                    sweepLastNew = frame;
                if (!sweepEnd && frame - sweepLastNew > sweepStuck)
                    // Standing still after the scenario's last message shows is its end
                    sweepEnd = sweepReachedEnd ? "done (end)" : "stuck";
                if (sweepEnd)
                    break;
            }
            if (!pictures.empty() && frame % every == 0)
                SaveScreen(vm, pictures, frame);
        }
        if (frame == frames)
            std::printf("Still running after %d frames.\n", frames);
    }
    catch (const ScnException& e)
    {
        std::printf("Frame %d: %s\n", frame, e.what());
        std::printf("  at %s, opcode %04X\n", vm.DescribeAddress(e.Address).c_str(), e.Op);
    }
    catch (const std::exception& e)
    {
        std::printf("Frame %d: %s\n", frame, e.what());
    }
    if (sweep)
        std::printf("[sweep]\t%s\t%s\t%d\t%d/%d\t%s\t%lld ms at %s\theap peak %lld MB\n", sweepFile.c_str(),
                    sweepEnd ? sweepEnd->c_str() : frame >= frames ? "out of frames" : "stopped", frame, int(sweepSeen.size()), sweepTotal,
                    sweepLast.c_str(), (long long)slowestMs, slowestAt.c_str(), (long long)(heapPeak >> 20));
    if (vm.RoutineTimes)
    {
        std::vector<std::pair<std::string, ScnVm::RoutineTime>> times(routineTimes.begin(), routineTimes.end());
        std::sort(times.begin(), times.end(), [](const auto& x, const auto& y) { return x.second.Milliseconds > y.second.Milliseconds; });
        for (size_t k = 0; k < times.size() && k < 16; k++)
            std::printf("  C++ %s: %.0f ms (%d calls)\n", times[k].first.c_str(), times[k].second.Milliseconds, times[k].second.Calls);
        std::vector<std::pair<int, ScnVm::RoutineTime>> ops(opTimes.begin(), opTimes.end());
        std::sort(ops.begin(), ops.end(), [](const auto& x, const auto& y) { return x.second.Milliseconds > y.second.Milliseconds; });
        for (size_t k = 0; k < ops.size() && k < 12; k++)
            std::printf("  op %04X: %.0f ms (%d runs)\n", ops[k].first, ops[k].second.Milliseconds, ops[k].second.Calls);
    }
#ifdef OPENSHIINA_VULKAN
    for (const auto& check : vm.GpuChecks)
        std::printf("[gpu] %s\n", check.c_str());
    for (const auto& [routine, c] : vm.GpuCheckCounts)
        std::printf("[gpu] %s: %lld calls compared, %lld differed, %.0f pixels a call; %.3f ms on the GPU against %.3f on the CPU a call, %.2f / %.2f a 100,000 pixels\n",
                    routine.c_str(), (long long)c.Calls, (long long)c.Differed, double(c.Pixels) / double(std::max<int64_t>(c.Calls, 1)),
                    c.GpuMs / double(std::max<int64_t>(c.Calls, 1)), c.CpuMs / double(std::max<int64_t>(c.Calls, 1)),
                    c.GpuMs * 100000 / double(std::max<int64_t>(c.Pixels, 1)), c.CpuMs * 100000 / double(std::max<int64_t>(c.Pixels, 1)));
    if (gpu)
        for (const auto& line : gpu->Report())
            std::printf("[gpu] %s\n", line.c_str());
#endif
    if (!pictures.empty())
        SaveScreen(vm, pictures, frame);
    std::fflush(stdout);
    ParallelRows::Shutdown();
    return 0;
}

#ifdef _WIN32
// The arguments as UTF-8 (main's are in the ANSI code page, which has no Japanese on most PCs)
int wmain(int argc, wchar_t** argv)
{
    SetConsoleOutputCP(CP_UTF8);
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
