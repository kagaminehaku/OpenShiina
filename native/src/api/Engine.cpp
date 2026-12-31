// The C API of include/openshiina.h over the core: a game started as the players start it
// (GameSetup), with a host of the library's own behind the interpreter (EngineHost: the game's
// files, its saves in a folder, the input the player's window messages gave, the clock of each
// frame, the core's sound mixer, GDI's text and shapes on Windows), and the player's callbacks for
// what only it can do (the window's title, message boxes, the mouse pointer).
#define OPENSHIINA_BUILDING
#include "openshiina.h"

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <format>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "archives/FormatManager.h"
#include "audio/ScnMixer.h"
#include "audio/ScnMusic.h"
#include "audio/ScnSound.h"
#include "game/GameData.h"
#include "game/GameSetup.h"
#include "game/SchemeDetector.h"
#include "platform/Files.h"
#ifdef OPENSHIINA_VULKAN
#include "platform/VulkanAccelerator.h"
#endif
#include "scripting/ParallelRows.h"
#include "scripting/ScnVm.h"
#include "text/Text.h"

#ifdef _WIN32
#include "platform/GdiFonts.h"
#include "platform/GdiShapes.h"
#else
#include "platform/DibShapes.h"
#endif

using namespace openshiina;
using namespace openshiina::scripting;

namespace {

std::string Utf8(const std::string& sjis) { return Text::Cp932ToUtf8(sjis); }

std::string Slashes(std::string name)
{
    for (char& c : name)
        if (c == '/')
            c = '\\';
    return name;
}

/// Music in test mode, as scnrun's: nothing decoded, every stream playing until it is closed.
class TestMusic final : public IScnMusic
{
public:
    int Open(const Bytes&) override { return m_next++; }
    void Close(int) override {}
    void Play(int, bool) override {}
    void Stop(int) override {}
    void Pause(int) override {}
    void Resume(int) override {}
    void SetVolume(int, int) override {}
    bool IsPlaying(int) override { return true; }

private:
    int m_next = 1;
};

/// The player's fonts behind the font callbacks (os_callbacks.font_*): the scripts' GDI calls passed
/// on as they come, the gaiji of a translation sent again whenever there are more of them.
class CallbackFonts final : public IScnFonts
{
public:
    explicit CallbackFonts(const os_callbacks& callbacks) : m_callbacks(callbacks) {}

    /// The callbacks give every font call this needs.
    static bool Complete(const os_callbacks& c)
    {
        return c.font_create && c.font_delete && c.font_extent && c.font_ascent && c.font_glyph;
    }

    int CreateFont(const ScnFontRequest& r) override
    {
        std::string face = Text::Cp932ToUtf8(r.Face);
        os_font_request request{r.Height, r.Width, r.Escapement, r.Orientation, r.Weight, r.Italic, r.Underline, r.StrikeOut, r.CharSet,
                                r.Quality, r.PitchAndFamily, face.c_str()};
        return m_callbacks.font_create(m_callbacks.user, &request);
    }

    void DeleteFont(int font) override { m_callbacks.font_delete(m_callbacks.user, font); }

    std::pair<int, int> TextExtent(int font, const uint8_t* text, size_t length) override
    {
        SendGaiji();
        int32_t width = 0, height = 0;
        m_callbacks.font_extent(m_callbacks.user, font, text, int32_t(length), &width, &height);
        return {width, height};
    }

    int Ascent(int font) override { return m_callbacks.font_ascent(m_callbacks.user, font); }

    ScnGlyph Glyph(int font, int code) override
    {
        SendGaiji();
        os_glyph metrics{};
        ScnGlyph glyph;
        int32_t size = m_callbacks.font_glyph(m_callbacks.user, font, code, &metrics, glyph.Bits.data(), int32_t(glyph.Bits.size()));
        if (size > int32_t(glyph.Bits.size()))
        {
            glyph.Bits.assign(size_t(size), 0);
            size = m_callbacks.font_glyph(m_callbacks.user, font, code, &metrics, glyph.Bits.data(), size);
        }
        glyph.Bits.resize(size_t(std::max(size, 0)));
        glyph.BlackBoxX = metrics.black_box_x;
        glyph.BlackBoxY = metrics.black_box_y;
        glyph.OriginX = metrics.origin_x;
        glyph.OriginY = metrics.origin_y;
        glyph.CellIncX = int16_t(metrics.cell_inc_x);
        glyph.CellIncY = int16_t(metrics.cell_inc_y);
        glyph.Pitch = metrics.pitch;
        return glyph;
    }

    int AddMemoryFonts(const uint8_t* data, size_t length) override
    {
        return m_callbacks.font_add_memory ? m_callbacks.font_add_memory(m_callbacks.user, data, int32_t(length)) : 0;
    }

    std::vector<std::string> FixedPitchJapaneseFaces() override
    {
        if (!m_callbacks.font_faces)
            return {Text::Utf8ToCp932("ＭＳ ゴシック")};
        int32_t count = m_callbacks.font_faces(m_callbacks.user, nullptr, 0);
        if (count <= 0)
            return {};
        std::vector<uint8_t> buffer(size_t(count) * 32, 0);
        int32_t got = std::min(count, m_callbacks.font_faces(m_callbacks.user, buffer.data(), count));
        std::vector<std::string> faces;
        faces.reserve(size_t(std::max(got, 0)));
        for (int32_t k = 0; k < got; k++)
        {
            const char* name = reinterpret_cast<const char*>(buffer.data() + size_t(k) * 32);
            size_t len = 0;
            while (len < 31 && name[len] != '\0')
                len++;
            if (len > 0)
                faces.emplace_back(name, len);
        }
        return faces;
    }

private:
    // (the map only grows as a translation's scenarios are read)
    void SendGaiji()
    {
        if (!m_callbacks.font_gaiji || Gaiji == nullptr || Gaiji->size() == m_gaijiSent)
            return;
        std::vector<int32_t> codes;
        std::vector<const char*> texts;
        for (const auto& [code, text] : *Gaiji)
        {
            codes.push_back(code);
            texts.push_back(text.c_str());
        }
        m_callbacks.font_gaiji(m_callbacks.user, int32_t(codes.size()), codes.data(), texts.data());
        m_gaijiSent = Gaiji->size();
    }

    os_callbacks m_callbacks;
    size_t m_gaijiSent = 0;
};

class EngineHost final : public IScnHost
{
public:
    EngineHost(game::GameData& data, std::string saves, const os_callbacks& callbacks)
        : m_data(data), m_saves(std::move(saves)), m_callbacks(callbacks), m_sound(m_mixer), m_music(m_mixer)
    {
        if (CallbackFonts::Complete(callbacks))
            m_playerFonts = std::make_unique<CallbackFonts>(callbacks);
    }

    /// The clock of the frame being run (os_frame's).
    uint32_t Clock = 0;
    /// Test mode (os_set "test"): no sound buffers, music never decoded.
    bool Test = false;
    /// The code page of the game's text (GameSetup::CodePage).
    int CodePage = 932;

    // The input as the player's window messages gave it
    bool Keys[256] = {};
    int Buttons = 0;
    // What went down since the last frame, held through the next one also when it was let go before
    // it: the scripts ask for the state once a frame, and a quick click (a trackpad's tap) fits between two
    bool NewKeys[256] = {};
    int NewButtons = 0;
    void ForgetNewInput()
    {
        std::fill(std::begin(NewKeys), std::end(NewKeys), false);
        NewButtons = 0;
    }
    int MouseX = 0, MouseY = 0;
    bool InFront = true;
    // The player's joystick (os_set "joystick"), none when it has none
    std::optional<ScnJoystick> Pad;

    audio::ScnMixer& Mixer() { return m_mixer; }

    void Log(const std::string& line)
    {
        if (m_callbacks.log)
            m_callbacks.log(m_callbacks.user, line.c_str());
    }

    bool ReadFile(const std::string& name, Bytes& data) override { return m_data.Read(Slashes(Utf8(name)), data); }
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

    bool ReadLooseFile(const std::string& name, Bytes& data) override
    {
        if (auto other = Translated(name))
            return !other->empty() && Files::ReadAll(*other, data);
        auto path = m_data.LooseFile(Utf8(name));
        return path && Files::ReadAll(*path, data);
    }

    // The size from the file system: the install checks ask for the archives' (gigabytes)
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

    uint32_t Milliseconds() override { return Clock; }

    void SetTitle(const std::string& title) override
    {
        // (a Chinese translation's title is Big5 or GBK, which this library does not decode: the
        // player keeps the game's name)
        if (m_callbacks.set_title && CodePage == 932)
            m_callbacks.set_title(m_callbacks.user, Utf8(title).c_str());
    }

    void SetFullScreen(bool fullScreen) override
    {
        if (m_callbacks.set_full_screen)
            m_callbacks.set_full_screen(m_callbacks.user, fullScreen ? 1 : 0);
    }

    std::string SaveFolder() override { return m_saves; }
    bool ReadSaveFile(const std::string& name, Bytes& data) override { return Files::ReadAll(SavePath(name), data); }

    void WriteSaveFile(const std::string& name, const Bytes& bytes) override
    {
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

    bool MoveSaveFile(const std::string& from, const std::string& to) override
    {
        std::string source = SavePath(from), target = SavePath(to);
        if (!Files::IsFile(source) || Files::IsFile(target))
            return false;
        std::error_code error;
        std::filesystem::rename(Files::ToPath(source), Files::ToPath(target), error);
        return !error;
    }

    int MessageBox(const std::string& text, const std::string& caption, int type) override
    {
        Log(std::format("[message box {}] {}", type, Utf8(text)));
        if (m_callbacks.message_box)
            return m_callbacks.message_box(m_callbacks.user, Utf8(text).c_str(), Utf8(caption).c_str(), type);
        return (type & 0xF) == 4 || (type & 0xF) == 3 ? 6 : 1;    // yes / OK
    }

    // The player's fonts when it gives them; else GDI's on Windows, none elsewhere
#ifdef _WIN32
    IScnFonts* Fonts() override { return m_playerFonts ? static_cast<IScnFonts*>(m_playerFonts.get()) : &m_fonts; }
#else
    IScnFonts* Fonts() override { return m_playerFonts.get(); }
#endif
    IScnShapes* Shapes() override { return &m_shapes; }
    IScnSound* Sound() override { return Test ? nullptr : &m_sound; }
    IScnMusic* Music() override { return Test ? static_cast<IScnMusic*>(&m_testMusic) : &m_music; }
    void PauseSound(bool paused) override { m_mixer.Paused = paused; }

    bool KeyDown(int key) override { return key >= 0 && key < 256 && (Keys[key] || NewKeys[key]); }
    int MouseButtons() override { return Buttons | NewButtons; }
    bool Active() override { return InFront; }
    std::pair<int, int> MousePosition() override { return {MouseX, MouseY}; }
    std::optional<ScnJoystick> Joystick() override { return Pad; }

    void SetMousePosition(int x, int y) override
    {
        MouseX = x;
        MouseY = y;
        if (m_callbacks.set_mouse)
            m_callbacks.set_mouse(m_callbacks.user, x, y);
    }

    void ShowPointer(bool shown) override
    {
        if (m_callbacks.show_pointer)
            m_callbacks.show_pointer(m_callbacks.user, shown ? 1 : 0);
    }

    /// os_set "translation": empty for the game folder's own translation folder, "none" for the game as
    /// it shipped, or a folder to read the translation from (a shared one the player downloaded).
    std::string Translation;

private:
    std::string SavePath(const std::string& name) { return Files::Combine(m_saves, Files::FileName(Utf8(name))); }

    /// A file of the game folder's translation folder as Translation has it: none when it is not one of
    /// those or Translation is empty, an empty path when there is none to read.
    std::optional<std::string> Translated(const std::string& name) const
    {
        if (Translation.empty())
            return std::nullopt;
        std::string utf8 = Utf8(name);
        constexpr std::string_view prefix = "translation";
        if (utf8.size() <= prefix.size() + 1 || !Text::EqualsIgnoreCase(utf8.substr(0, prefix.size()), prefix)
            || (utf8[prefix.size()] != '\\' && utf8[prefix.size()] != '/'))
            return std::nullopt;
        if (Translation == "none")
            return std::string();
        std::string rest = utf8.substr(prefix.size() + 1);
        for (char& c : rest)
            if (c == '\\')
                c = '/';
        return Files::Combine(Translation, rest);
    }

    game::GameData& m_data;
    std::string m_saves;
    os_callbacks m_callbacks;
    std::unique_ptr<CallbackFonts> m_playerFonts;
#ifdef _WIN32
    platform::GdiFonts m_fonts;
    platform::GdiShapes m_shapes;
#else
    platform::DibShapes m_shapes;
#endif
    audio::ScnMixer m_mixer;
    audio::ScnSound m_sound;
    audio::ScnMusic m_music;
    TestMusic m_testMusic;
};

// The engines alive: the routines' thread pool goes with the last one. The formats' tables
// (Formats.Json) are the process's: read again only when no engine uses them
std::mutex s_engines;
int s_engineCount = 0;
std::string s_formatsFolder;

void CopyText(const std::string& text, char* buffer, int32_t size)
{
    if (!buffer || size <= 0)
        return;
    size_t n = std::min(text.size(), size_t(size - 1));
    std::memcpy(buffer, text.data(), n);
    buffer[n] = 0;
}

} // namespace

struct os_engine
{
    // (destroyed in the reverse order: the interpreter before its host, the host before the files)
    std::unique_ptr<game::GameData> Data;
    game::GameSetup Setup;
    std::unique_ptr<EngineHost> Host;
    // The GPU mode (os_set "gpu"): taken from the interpreter, then let go, before the interpreter
    // and its memory go
    std::unique_ptr<scripting::IScnAccelerator> Gpu;
    std::string GpuName;
    std::unique_ptr<ScnVm> Vm;
    std::string Error;
    // The scenario line shown last (os_set "lines"), UTF-8
    std::string Line;
    // The time of each routine and opcode since os_report "perf" last took it (os_set "perf")
    std::unordered_map<std::string, ScnVm::RoutineTime> RoutineTimes;
    std::unordered_map<int, ScnVm::RoutineTime> OpTimes;
    // The report made by a call that asked for its size, given to the next call
    std::optional<std::string> PerfPending;
    bool Failed = false;
    bool Started = false;

    ~os_engine()
    {
        if (Vm)
            Vm->Accelerator = nullptr;
        Gpu.reset();
    }
};

namespace {

/// os_report "perf": where the time went since the last report (the routines and opcodes that
/// took the most, a line each), and the counts start again.
std::string PerfReport(os_engine& engine)
{
    std::string text;
    std::vector<std::pair<std::string, ScnVm::RoutineTime>> routines(engine.RoutineTimes.begin(), engine.RoutineTimes.end());
    std::sort(routines.begin(), routines.end(), [](const auto& a, const auto& b) { return a.second.Milliseconds > b.second.Milliseconds; });
    for (size_t k = 0; k < routines.size() && k < 12; k++)
        text += std::format("  {}: {:.1f} ms ({} calls)\n", routines[k].first, routines[k].second.Milliseconds, routines[k].second.Calls);
    std::vector<std::pair<int, ScnVm::RoutineTime>> ops(engine.OpTimes.begin(), engine.OpTimes.end());
    std::sort(ops.begin(), ops.end(), [](const auto& a, const auto& b) { return a.second.Milliseconds > b.second.Milliseconds; });
    for (size_t k = 0; k < ops.size() && k < 12; k++)
        text += std::format("  op {:04X}: {:.1f} ms ({} runs)\n", ops[k].first, ops[k].second.Milliseconds, ops[k].second.Calls);
    engine.RoutineTimes.clear();
    engine.OpTimes.clear();
    return text;
}

} // namespace

extern "C" {

int32_t os_version(void) { return OS_VERSION; }

os_engine* os_create(int32_t version, const os_callbacks* callbacks, const char* data_folder, const char* game_folder,
                     const char* saves_root, char* error, int32_t error_size)
{
    try
    {
        if (version != OS_VERSION)
            throw std::runtime_error(std::format("This engine library is version {}, the player was built for {}.", OS_VERSION, version));
        if (!data_folder || !game_folder || !saves_root)
            throw std::runtime_error("The data, game and saves folders are needed.");
        os_callbacks copied{};
        if (callbacks)
            std::memcpy(&copied, callbacks, std::min(sizeof copied, size_t(std::max(0, callbacks->size))));
        copied.size = sizeof copied;

        {
            std::lock_guard lock(s_engines);
            if (!archives::FormatManager::Instance() || (s_engineCount == 0 && s_formatsFolder != data_folder))
            {
                archives::FormatManager::SetInstance(std::make_unique<archives::FormatManager>(Files::Combine(data_folder, "Formats.Json")));
                s_formatsFolder = data_folder;
            }
        }
        auto archive = game::GameData::FindArchive(game_folder);
        auto scheme = archive ? archives::FormatManager::Instance()->SchemeForArchive(*archive) : nullptr;
        // An .exe GameMap does not know (renamed, another version): the scheme that decodes the
        // archives' files, the first when several do (they differ only where those files do not
        // reach). One it knows by its name alone: another release's archives can need other keys
        if (scheme)
            scheme = game::SchemeDetector::Fitting(scheme, game_folder);
        else
            for (const auto& candidate : game::SchemeDetector::Detect(game_folder))
            {
                scheme = archives::FormatManager::Instance()->GetScheme(candidate.Name);
                if (scheme)
                    break;
            }
        if (!scheme)
            throw std::runtime_error("The game was not recognised.");

        auto engine = std::make_unique<os_engine>();
        engine->Data = game::GameData::Open(game_folder, scheme);
        engine->Setup = game::GameSetup::Read(*engine->Data, saves_root);
        engine->Host = std::make_unique<EngineHost>(*engine->Data, engine->Setup.SaveFolder, copied);
        engine->Vm = engine->Setup.CreateVm(*engine->Host, data_folder);
        engine->Host->CodePage = engine->Setup.CodePage;
        if (auto* fonts = engine->Host->Fonts())
            fonts->CodePage = engine->Setup.CodePage;
        EngineHost* host = engine->Host.get();
        engine->Vm->ScriptErrorPassed = [host](const std::string& message) { host->Log("[script error passed] " + message); };
        std::lock_guard lock(s_engines);
        s_engineCount++;
        return engine.release();
    }
    catch (const std::exception& e)
    {
        CopyText(e.what(), error, error_size);
    }
    catch (...)
    {
        CopyText("The game could not start.", error, error_size);
    }
    return nullptr;
}

void os_destroy(os_engine* engine)
{
    if (!engine)
        return;
    try
    {
        delete engine;
    }
    catch (...)
    {
    }
    std::lock_guard lock(s_engines);
    if (--s_engineCount == 0)
        scripting::ParallelRows::Shutdown();
}

int32_t os_frame(os_engine* engine, uint32_t milliseconds)
{
    if (!engine || engine->Failed)
        return OS_ERROR;
    ScnVm& vm = *engine->Vm;
    try
    {
        engine->Host->Clock = milliseconds;
        engine->Started = true;
        bool running = vm.RunFrame();
        engine->Host->ForgetNewInput();
        return running ? OS_RUNNING : OS_ENDED;
    }
    catch (const ScnException& e)
    {
        engine->Error = std::format("{}\n  at {}, opcode {:04X}", e.what(), vm.DescribeAddress(e.Address), e.Op);
    }
    catch (const std::exception& e)
    {
        engine->Error = e.what();
    }
    catch (...)
    {
        engine->Error = "Unknown error.";
    }
    engine->Failed = true;
    return OS_ERROR;
}

int32_t os_message(os_engine* engine, uint32_t message, intptr_t wparam, intptr_t lparam)
{
    if (!engine || engine->Failed)
        return 1;
    EngineHost& host = *engine->Host;
    ScnVm& vm = *engine->Vm;
    int w = int(wparam), l = int(lparam);
    try
    {
        switch (message)
        {
        case ScnMessage::Close:
            return vm.CloseWindow() ? 1 : 0;
        case ScnMessage::ActivateApp:
            host.InFront = w != 0;
            host.ForgetNewInput();
            vm.Notify(w != 0 ? ScnEvent::Activate : ScnEvent::Deactivate);
            return 1;
        case ScnMessage::SysKeyDown:
            // Alt+Enter: the scripts' full screen switch, as the C# players send it (ScnEvent)
            if ((w & 0xFF) == 0x0D && (l & (1 << 29)) != 0)
            {
                vm.Notify(ScnEvent::ToggleFullScreen);
                return 1;
            }
            [[fallthrough]];
        case ScnMessage::KeyDown:
        case ScnMessage::KeyUp:
        case 0x0105:    // WM_SYSKEYUP
            host.Keys[w & 0xFF] = message == ScnMessage::KeyDown || message == ScnMessage::SysKeyDown;
            if (host.Keys[w & 0xFF])
                host.NewKeys[w & 0xFF] = true;
            break;
        case 0x0200:    // WM_MOUSEMOVE
        case ScnMessage::LButtonDown:
        case ScnMessage::LButtonUp:
        case ScnMessage::LButtonDoubleClick:
        case ScnMessage::RButtonDown:
        case ScnMessage::RButtonUp:
        case ScnMessage::MButtonDown:
        case ScnMessage::MButtonUp:
        {
            int before = host.Buttons;
            host.MouseX = int16_t(l & 0xFFFF);
            host.MouseY = int16_t(l >> 16);
            if (message == ScnMessage::LButtonDown || message == ScnMessage::LButtonDoubleClick)
                host.Buttons |= 1;
            else if (message == ScnMessage::RButtonDown)
                host.Buttons |= 2;
            else if (message == ScnMessage::MButtonDown)
                host.Buttons |= 4;
            else if (message == ScnMessage::LButtonUp)
                host.Buttons &= ~1;
            else if (message == ScnMessage::RButtonUp)
                host.Buttons &= ~2;
            else if (message == ScnMessage::MButtonUp)
                host.Buttons &= ~4;
            host.NewButtons |= host.Buttons & ~before;
            break;
        }
        default:
            break;
        }
        // (the mouse's moves only move it: the C# players pass the scripts its buttons and wheel)
        if (message != 0x0200)
            vm.WindowMessage(int(message), w, l);
    }
    catch (const ScnException& e)
    {
        engine->Error = std::format("{}\n  at {}, opcode {:04X}", e.what(), vm.DescribeAddress(e.Address), e.Op);
        engine->Failed = true;
    }
    catch (const std::exception& e)
    {
        engine->Error = e.what();
        engine->Failed = true;
    }
    return 1;
}

const uint8_t* os_picture(os_engine* engine, int32_t* width, int32_t* height, int32_t* stride, os_area* changed)
{
    if (!engine)
        return nullptr;
    try
    {
        ScnVm& vm = *engine->Vm;
        const Bytes& window = vm.Window();
        if (width)
            *width = vm.ScreenWidth;
        if (height)
            *height = vm.ScreenHeight;
        if (stride)
            *stride = vm.ScreenWidth * 3;
        if (changed)
        {
            ScreenArea area = vm.TakeChangedArea();
            *changed = {area.L, area.T, area.R, area.B};
        }
        return window.data();
    }
    catch (...)
    {
        return nullptr;
    }
}

void os_mix(os_engine* engine, float* samples, int32_t frames)
{
    if (!samples || frames <= 0)
        return;
    if (!engine)
    {
        std::fill(samples, samples + size_t(frames) * 2, 0.0f);
        return;
    }
    engine->Host->Mixer().Read(samples, frames);
}

int32_t os_set(os_engine* engine, const char* setting, const char* value)
{
    if (!engine || !setting || !value)
        return 0;
    std::string name = setting;
    bool on = std::strcmp(value, "1") == 0;
    if (name == "test" && !engine->Started)
    {
        engine->Host->Test = on;
        if (on)
            engine->Vm->LoadInBackground = false;
        return 1;
    }
    if (name == "background_load" && !engine->Started)
    {
        engine->Vm->LoadInBackground = on;
        return 1;
    }
    if (name == "translation" && !engine->Started)
    {
        engine->Host->Translation = value;
        return 1;
    }
    if (name == "read_ahead" && !engine->Started)
    {
        engine->Vm->ReadAhead = on;
        return 1;
    }
    if (name == "play_from" && !engine->Started)
    {
        // "FILE.TXT:line", then the game's scenarios, a line each
        std::vector<std::string> lines;
        for (size_t from = 0; from <= std::strlen(value);)
        {
            size_t end = std::string_view(value).find('\n', from);
            if (end == std::string_view::npos)
                end = std::strlen(value);
            if (end > from)
                lines.push_back(Text::Utf8ToCp932(std::string(value + from, end - from)));
            from = end + 1;
        }
        size_t colon = lines.empty() ? std::string::npos : lines[0].rfind(':');
        if (colon == std::string::npos || colon == 0)
            return 0;
        int line = std::atoi(lines[0].c_str() + colon + 1);
        if (line <= 0)
            return 0;
        engine->Vm->PlayFrom(lines[0].substr(0, colon), line, std::vector<std::string>(lines.begin() + 1, lines.end()));
        return 1;
    }
    if (name == "lines")
    {
        if (on)
            engine->Vm->LineShown = [engine](const std::string& id) { engine->Line = id; };
        else
            engine->Vm->LineShown = nullptr;
        return 1;
    }
    if (name == "reload_translation")
    {
        engine->Vm->ReloadTranslation();
        return 1;
    }
    if (name == "fonts_changed")
    {
        engine->Vm->FontsChanged();
        return 1;
    }
    if (name == "code_page" && !engine->Started)
    {
        int page = std::atoi(value);
        if (page != 932 && page != 950 && page != 936)
            return 0;
        engine->Setup.CodePage = page;
        engine->Vm->CodePage = page;
        engine->Host->CodePage = page;
        if (auto* fonts = engine->Host->Fonts())
            fonts->CodePage = page;
        return 1;
    }
    if (name == "file_cache" && !engine->Started)
    {
        long long bytes = std::atoll(value);
        if (bytes <= 0)
            return 0;
        engine->Vm->FileCacheBytes = bytes;
        return 1;
    }
    if (name == "pause_in_background")
    {
        engine->Vm->SetPauseInBackground(on);
        return 1;
    }
    if (name == "joypad" && !engine->Started)
    {
        if (std::strcmp(value, "ini") == 0)
            engine->Vm->Joypad.reset();
        else
            engine->Vm->Joypad = on;
        return 1;
    }
    if (name == "joystick")
    {
        int x = 0, y = 0, buttons = 0;
        if (std::sscanf(value, "%d,%d,%d", &x, &y, &buttons) == 3)
            engine->Host->Pad = ScnJoystick{x, y, buttons};
        else
            engine->Host->Pad.reset();
        return 1;
    }
    if (name == "perf")
    {
        engine->Vm->RoutineTimes = on ? &engine->RoutineTimes : nullptr;
        engine->Vm->OpTimes = on ? &engine->OpTimes : nullptr;
        return 1;
    }
    if (name == "gpu" && !engine->Started)
    {
        // "1": the GPU mode on Vulkan (the routines a PC's GPU does faster: ScnVm.Accelerator.cpp),
        // "0" none; os_report "gpu" says which GPU, or why none
        engine->Vm->Accelerator = nullptr;
        engine->Gpu.reset();
        engine->GpuName.clear();
        if (!on)
            return 1;
#ifdef OPENSHIINA_VULKAN
        std::string error;
        auto gpu = platform::VulkanAccelerator::Create("", -1, true, error);
        if (!gpu)
        {
            engine->GpuName = "none: " + error;
            engine->Host->Log("[gpu] " + engine->GpuName);
            return 0;
        }
        engine->GpuName = gpu->Name();
        engine->Host->Log("[gpu] " + engine->GpuName);
        engine->Vm->Accelerator = gpu.get();
        engine->Gpu = std::move(gpu);
        return 1;
#else
        engine->GpuName = "none: this engine library was built without Vulkan";
        return 0;
#endif
    }
    return 0;
}

int32_t os_report(os_engine* engine, const char* what, char* buffer, int32_t size)
{
    if (!engine || !what)
        return -1;
    std::string name = what, text;
    if (name == "error")
        text = engine->Error;
    else if (name == "game")
        text = engine->Setup.Game;
    else if (name == "engine")
        text = engine->Setup.Version;
    else if (name == "line")
        text = engine->Line;
    else if (name == "gpu")
        text = engine->GpuName;
    else if (name == "code_page")
        text = std::to_string(engine->Setup.CodePage);
    else if (name == "perf")
    {
        // (made once: a call that asks for the size keeps it for the call that takes it)
        if (!engine->PerfPending)
            engine->PerfPending = PerfReport(*engine);
        text = *engine->PerfPending;
        if (buffer && size > 0)
            engine->PerfPending.reset();
    }
    else
        return -1;
    CopyText(text, buffer, size);
    return int32_t(text.size());
}

} // extern "C"
