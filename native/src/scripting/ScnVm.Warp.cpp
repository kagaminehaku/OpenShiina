// C# Scripting/ScnVm.Warp.cs: "Play from here" (OpenShiina Tools; the test runners' PLAYFROM and
// sweeps), a game started to show one line of a scenario. Its logos and title are gone past as if
// START were chosen (PlayFromModule). The first scenario the scripts read after it is asked for (a
// new game's first) is that scenario instead, with what comes before the line taken out: its
// message lines, speakers, voices, sounds and waits made comments, its other commands
// (backgrounds, characters, music) left to run, so the scene is set as the story sets it (but for
// what earlier scenarios and choices set). The reads of the scenario asked for give that one for
// the rest of the game, so that a save it makes loads it again; Ctrl (the games' skip) is held
// until the first text is shown (10 seconds at most), so that the scene's transitions go by at
// once. The game's saves stay in memory: its own are left as they are.
#include "scripting/ScnVm.h"

#include <algorithm>
#include <cstring>
#include <map>

#include "text/Text.h"

namespace openshiina::scripting {

namespace {

// Ctrl held for the scripts: from the scenario put in place to the first text shown, or for
// PlaySkipFrames at most (a scenario whose one line is a menu's title, which no text shows)
constexpr int PlaySkipFrames = 600;

enum class LineKind
{
    Empty,
    Comment,
    Message,
    Speaker,
    Voice,
    Waits,
    Command,
};

bool IsCommand(const uint8_t* body, size_t length, const char* command)
{
    size_t n = std::strlen(command);
    if (length <= n)
        return false;
    for (size_t k = 0; k < n; k++)
        if (std::toupper(body[k]) != command[k])
            return false;
    uint8_t next = body[n];
    return next == ',' || next == ' ' || next == '\r' || next == '\n';
}

/// What a line before the one to play from is.
LineKind Before(const uint8_t* text, size_t length)
{
    size_t at = 0;
    while (at < length && (text[at] == ' ' || text[at] == '\t'))
        at++;
    const uint8_t* body = text + at;
    size_t rest = length - at;
    if (rest == 0 || body[0] == '\r' || body[0] == '\n')
        return LineKind::Empty;
    if (body[0] == ';')
        return LineKind::Comment;
    // 【 (81 79)
    if (rest >= 2 && body[0] == 0x81 && body[1] == 0x79)
        return LineKind::Speaker;
    if (body[0] != '$')
        return LineKind::Message;
    if (IsCommand(body, rest, "$VOICE"))
        return LineKind::Voice;
    return IsCommand(body, rest, "$WAIT") || IsCommand(body, rest, "$SE") ? LineKind::Waits : LineKind::Command;
}

/// A scenario (Shift-JIS and gaiji, as the scripts read it) with what comes before line `line`
/// made comments: message and speaker lines, and the commands that wait or sound ($WAIT, $VOICE,
/// $SE); but the line's own speaker and voice just before it. The lines stay where they are.
openshiina::Bytes FromLine(const openshiina::Bytes& data, int line)
{
    std::vector<std::pair<size_t, size_t>> lines;
    for (size_t start = 0; start < data.size();)
    {
        auto nl = std::find(data.begin() + std::ptrdiff_t(start), data.end(), uint8_t('\n'));
        size_t end = nl == data.end() ? data.size() : size_t(nl - data.begin()) + 1;
        lines.emplace_back(start, end);
        start = end;
    }
    auto kind = [&](size_t i) { return Before(data.data() + lines[i].first, lines[i].second - lines[i].first); };
    // The line's speaker and voice: the speaker, voice and empty lines right before it
    size_t keepFrom = std::min(size_t(std::max(line - 1, 0)), lines.size());
    while (keepFrom > 0)
    {
        LineKind k = kind(keepFrom - 1);
        if (k != LineKind::Empty && k != LineKind::Speaker && k != LineKind::Voice)
            break;
        keepFrom--;
    }
    openshiina::Bytes output;
    output.reserve(data.size());
    for (size_t i = 0; i < lines.size(); i++)
    {
        const uint8_t* text = data.data() + lines[i].first;
        size_t length = lines[i].second - lines[i].first;
        LineKind k = i < keepFrom ? kind(i) : LineKind::Command;
        if (i < keepFrom && (k == LineKind::Message || k == LineKind::Speaker || k == LineKind::Voice || k == LineKind::Waits))
        {
            // ";" and the line's end, the line itself gone (its bytes may be gaiji)
            output.push_back(';');
            size_t ending = length;
            while (ending > 0 && (text[ending - 1] == '\r' || text[ending - 1] == '\n'))
                ending--;
            output.insert(output.end(), text + ending, text + length);
        }
        else
            output.insert(output.end(), text, text + length);
    }
    return output;
}

int32_t Int32At(const openshiina::Bytes& code, size_t at)
{
    int32_t v;
    std::memcpy(&v, code.data() + at, 4);
    return v;
}

/// The new game's block in a TOPMENU.SCN and the word it reads the title's choice from (offsets), or none.
std::optional<std::pair<int, int>> NewGameBlock(const openshiina::Bytes& code)
{
    // "load L_S, a[927]" (02 03, 84 = a label, a[927] = 0A 9F 03) just after "mov 1, @Gevnum"
    int choice = -1;
    static const char gevnum[] = "Gevnum";
    for (size_t i = 0; i + 10 <= code.size() && choice < 0; i++)
        if (code[i] == 0x02 && code[i + 1] == 0x03 && code[i + 2] == 0x84 && code[i + 7] == 0x0A && code[i + 8] == 0x9F && code[i + 9] == 0x03)
        {
            size_t from = i >= 32 ? i - 32 : 0;
            auto window = code.begin() + std::ptrdiff_t(from);
            if (std::search(window, window + std::ptrdiff_t(std::min<size_t>(32, i)), gevnum, gevnum + 6) != window + std::ptrdiff_t(std::min<size_t>(32, i)))
                choice = Int32At(code, i + 3);
        }
    if (choice < 0)
        return std::nullopt;
    // "store L_S, choice" (03 03 84 S, then the choice) and "goto block" (58 02 84 block)
    std::map<int, int> blocks;
    for (size_t i = 0; i + 7 <= code.size(); i++)
    {
        if (code[i] != 0x03 || code[i + 1] != 0x03 || code[i + 2] != 0x84 || Int32At(code, i + 3) != choice)
            continue;
        for (size_t k = i + 8; k + 7 <= code.size() && k <= i + 20; k++)
            if (code[k] == 0x58 && code[k + 1] == 0x02 && code[k + 2] == 0x84)
            {
                blocks[Int32At(code, k + 3)]++;
                break;
            }
    }
    if (blocks.empty())
        return std::nullopt;
    // (the most used; the first of those, as MaxBy takes it in the order the blocks were first seen)
    int best = 0, most = -1;
    std::vector<int> order;
    for (size_t i = 0; i + 7 <= code.size(); i++)
    {
        if (code[i] != 0x03 || code[i + 1] != 0x03 || code[i + 2] != 0x84 || Int32At(code, i + 3) != choice)
            continue;
        for (size_t k = i + 8; k + 7 <= code.size() && k <= i + 20; k++)
            if (code[k] == 0x58 && code[k + 1] == 0x02 && code[k + 2] == 0x84)
            {
                int block = Int32At(code, k + 3);
                if (std::find(order.begin(), order.end(), block) == order.end())
                    order.push_back(block);
                break;
            }
    }
    for (int block : order)
        if (blocks[block] > most)
        {
            most = blocks[block];
            best = block;
        }
    if (best > 0 && size_t(best) < code.size() && size_t(choice) < code.size() - 4)
        return std::pair{best, choice};
    return std::nullopt;
}

std::string FileOf(const std::string& name)
{
    size_t slash = name.find_last_of("\\/");
    return slash == std::string::npos ? name : name.substr(slash + 1);
}

} // namespace

void ScnVm::PlayFrom(const std::string& file, int line, const std::vector<std::string>& scenarios)
{
    m_playFrom = std::pair{file, line};
    m_playScenarios.clear();
    for (const auto& s : scenarios)
        m_playScenarios.insert(SjisFold(s));
    m_savesInMemory = true;
}

bool ScnVm::PlayFromScenario(const std::string& name, bool load, std::string& playName, openshiina::Bytes& data)
{
    if (!SjisEndsWithIgnoreCase(name, ".txt"))
        return false;
    std::string file = FileOf(name);
    if (m_playAlias.empty())
    {
        if (!m_playFrom || !m_playScenarios.count(SjisFold(file)))
            return false;
        // Its folder is the one of the scenario asked for (or none)
        std::string folder = name.substr(0, name.size() - file.size());
        openshiina::Bytes probe;
        m_playTarget = (ReadArchiveFile(folder + m_playFrom->first, probe) ? folder : "") + m_playFrom->first;
        m_playLine = m_playFrom->second;
        // Asked for its length (START does before it loads one, and makes room for that much):
        // the length of the one to be put in place, else it was cut short at that
        if (!load)
        {
            const auto* length = PlayFromData();
            if (!length)
                return false;
            playName = m_playTarget;
            data = *length;
            return true;
        }
        m_playAlias = name;
        m_playFrom.reset();
        m_playSkip = true;
        m_playSkipEnd = m_frameNumber + PlaySkipFrames;
    }
    if (SjisFold(name) != SjisFold(m_playAlias))
        return false;
    const auto* scenario = PlayFromData();
    if (!scenario)
        return false;
    playName = m_playTarget;
    data = *scenario;
    return true;
}

const openshiina::Bytes* ScnVm::PlayFromData()
{
    if (!m_playData)
    {
        openshiina::Bytes data;
        if (!ReadArchiveFile(m_playTarget, data))
            return nullptr;
        Translate(m_playTarget, data);
        m_playData = FromLine(data, m_playLine);
    }
    return &*m_playData;
}

void ScnVm::PlayFromShown() { m_playSkip = false; }

void ScnVm::PlayFromModule(ScnContext& c, const std::string& file)
{
    // TOPMENU.SCN while a line waits to be played from: started at its new game instead of its logos
    // and title, as when START is chosen. The title's choices end in one block (it frees the title,
    // sets the new game up, Gevnum = 1, launch.scn), which reads the choice from a word of the module:
    // that word is 0, the first choice (START). Guilty's and Material's TOPMENU call the title and
    // start the game's module by the choice (MainModuleBlock); Ao no Juuai's calls its title (SkipTitleCall)
    if (!m_playFrom || m_titleSkipped || !SjisEndsWithIgnoreCase(file, "topmenu.scn"))
        return;
    m_titleSkipped = true;
    if (auto found = NewGameBlock(ReadBytes(c.CodeBase, c.CodeSize)))
    {
        Write32(c.Base + found->second, 0);
        c.Pc = c.Base + found->first;
        return;
    }
    if (auto main = MainModuleBlock(c))
    {
        SkipTitleCall(c, main);
        return;
    }
    SkipTitleCall(c);
}

std::optional<int> ScnVm::MainModuleBlock(ScnContext& c)
{
    // The block that starts the game's module ("local", then "lea" of "t\..._MAI.SCN")
    int at = c.CodeBase, end = c.CodeBase + c.CodeSize, previous = -1, previousOp = -1;
    while (at < end)
    {
        std::unique_ptr<ScnInstruction> transient;
        const ScnInstruction& instruction = Decode(c, at, transient);
        if (instruction.Length <= 0 || instruction.Op == 0x0000)
            return std::nullopt;
        if (instruction.Op == 0x02D5 && previousOp == 0x03CF)
        {
            openshiina::Bytes bytes = ReadBytes(at, std::min(instruction.Length, end - at));
            std::string text(bytes.begin(), bytes.end());
            for (char& ch : text)
                ch = char(std::toupper(uint8_t(ch)));
            if (text.find("_MAI.SCN") != std::string::npos)
                return previous;
        }
        previous = at;
        previousOp = instruction.Op;
        at += instruction.Length;
    }
    return std::nullopt;
}

void ScnVm::SkipTitleCall(ScnContext& c, std::optional<int> target)
{
    int at = c.CodeBase, end = c.CodeBase + c.CodeSize;
    for (int i = 0; i < 8 && at < end; i++)
    {
        std::unique_ptr<ScnInstruction> transient, next;
        const ScnInstruction& instruction = Decode(c, at, transient);
        // gosub (7 bytes, as a goto: 58 02, 84 = a label, the offset) and an "if" after it
        if (instruction.Op == 0x0267 && instruction.Length == 7 && at + 7 < end && Decode(c, at + 7, next).Op == 0x01F4)
        {
            m_decoded.erase(at);
            int offset = target.value_or(at + 7) - c.Base;
            uint8_t jump[7] = {0x58, 0x02, 0x84};
            std::memcpy(jump + 3, &offset, 4);
            WriteBytes(at, jump, 7);
            return;
        }
        if (instruction.Length <= 0)
            return;
        at += instruction.Length;
    }
}

bool ScnVm::KeyHeld(int virtualKey)
{
    // A key held, as the scripts see it: Ctrl too while a scene is skipped to the line to play from
    return m_host.KeyDown(virtualKey) || (m_playSkip && m_frameNumber < m_playSkipEnd && (virtualKey == 0x11 || virtualKey == 0xA2));
}

bool ScnVm::ReadSave(const std::string& name, openshiina::Bytes& data)
{
    if (m_savesInMemory)
        if (auto kept = m_memorySaves.find(SjisFold(name)); kept != m_memorySaves.end())
        {
            if (!kept->second)
                return false;
            data = *kept->second;
            return true;
        }
    return m_host.ReadSaveFile(name, data);
}

void ScnVm::WriteSave(const std::string& name, const openshiina::Bytes& data)
{
    if (m_savesInMemory)
        m_memorySaves[SjisFold(name)] = data;
    else
        m_host.WriteSaveFile(name, data);
}

void ScnVm::DeleteSave(const std::string& name)
{
    if (m_savesInMemory)
        m_memorySaves[SjisFold(name)] = std::nullopt;
    else
        m_host.DeleteSaveFile(name);
}

bool ScnVm::MoveSave(const std::string& from, const std::string& to)
{
    if (!m_savesInMemory)
        return m_host.MoveSaveFile(from, to);
    openshiina::Bytes data, existing;
    if (!ReadSave(from, data) || ReadSave(to, existing))
        return false;
    WriteSave(to, data);
    DeleteSave(from);
    return true;
}

} // namespace openshiina::scripting
