// C# Scripting/ScnVm.Lines.cs: which line of which scenario the game is showing ("MAK00.TXT:28",
// text.tsv's id), for OpenShiina Tools and the sweeps. The scripts do not show a message from the
// scenario in memory: Maki Fes!'s START copies the line into a buffer of its own, with "_r" where it
// breaks it, and makes half-width characters full-width. So the text handed to the text system
// (SetText) is looked for among the message lines of the scenarios read last, compared with their
// widths folded (as NFKC folds them: full-width Latin, half-width kana), a translation's gaiji codes
// as they are, and up to its first control code.
#include "scripting/ScnVm.h"

#include <algorithm>
#include <cstring>

#include "text/Text.h"

namespace openshiina::scripting {

namespace {

constexpr size_t RecentScenarios = 4;
// The shortest text looked for anywhere (a name of two letters could start a message line), and
// how far after the line shown last a shorter one is looked for
constexpr size_t AnywhereChars = 6;
constexpr int NearLines = 40;
constexpr size_t KeyChars = 24;
// A gaiji code's mark (then the code as one character)
constexpr char32_t GaijiMark = 0xE000;

void AppendUtf8(std::u32string& out, const std::string& utf8)
{
    for (size_t i = 0; i < utf8.size();)
    {
        uint8_t b = uint8_t(utf8[i]);
        char32_t c;
        int n;
        if (b < 0x80)
            c = b, n = 1;
        else if ((b & 0xE0) == 0xC0)
            c = b & 0x1F, n = 2;
        else if ((b & 0xF0) == 0xE0)
            c = b & 0x0F, n = 3;
        else
            c = b & 0x07, n = 4;
        for (int k = 1; k < n && i + size_t(k) < utf8.size(); k++)
            c = c << 6 | (uint8_t(utf8[i + size_t(k)]) & 0x3F);
        out.push_back(c);
        i += size_t(n);
    }
}

// Half-width katakana (FF61-FF9F) as their full-width forms; FF9E / FF9F the combining (semi-)voiced marks
constexpr char16_t kHalfKana[] = {
    0x3002, 0x300C, 0x300D, 0x3001, 0x30FB, 0x30F2, 0x30A1, 0x30A3, 0x30A5, 0x30A7, 0x30A9, 0x30E3, 0x30E5, 0x30E7, 0x30C3, 0x30FC,
    0x30A2, 0x30A4, 0x30A6, 0x30A8, 0x30AA, 0x30AB, 0x30AD, 0x30AF, 0x30B1, 0x30B3, 0x30B5, 0x30B7, 0x30B9, 0x30BB, 0x30BD, 0x30BF,
    0x30C1, 0x30C4, 0x30C6, 0x30C8, 0x30CA, 0x30CB, 0x30CC, 0x30CD, 0x30CE, 0x30CF, 0x30D2, 0x30D5, 0x30D8, 0x30DB, 0x30DE, 0x30DF,
    0x30E0, 0x30E1, 0x30E2, 0x30E4, 0x30E6, 0x30E8, 0x30E9, 0x30EA, 0x30EB, 0x30EC, 0x30ED, 0x30EF, 0x30F3, 0x3099, 0x309A};

/// A kana with a voiced (3099) or semi-voiced (309A) mark after it as one character, as NFKC composes it; 0 when none.
char32_t Compose(char32_t base, char32_t mark)
{
    auto voiced = [](char32_t c) {
        return (c >= 0x304B && c <= 0x3062 && (c - 0x304B) % 2 == 0) || (c >= 0x3064 && c <= 0x3068 && (c - 0x3064) % 2 == 0)
               || (c >= 0x30AB && c <= 0x30C2 && (c - 0x30AB) % 2 == 0) || (c >= 0x30C4 && c <= 0x30C8 && (c - 0x30C4) % 2 == 0);
    };
    auto handakuten = [](char32_t c) { return (c >= 0x306F && c <= 0x307B && (c - 0x306F) % 3 == 0) || (c >= 0x30CF && c <= 0x30DB && (c - 0x30CF) % 3 == 0); };
    if (mark == 0x3099)
    {
        if (voiced(base) || handakuten(base))
            return base + 1;
        if (base == 0x30A6)
            return 0x30F4;
        if (base == 0x3046)
            return 0x3094;
        if (base >= 0x30EF && base <= 0x30F2)
            return base + 8;
        if (base == 0x30FD || base == 0x309D)
            return base + 1;
    }
    if (mark == 0x309A && handakuten(base))
        return base + 2;
    return 0;
}

/// The text with its widths folded as NFKC folds them: full-width Latin and spaces, half-width kana.
std::u32string FoldWidths(const std::u32string& text)
{
    std::u32string out;
    out.reserve(text.size());
    for (char32_t c : text)
    {
        if (c >= 0xFF01 && c <= 0xFF5E)
            c -= 0xFF01 - 0x21;
        else if (c == 0x3000 || c == 0x00A0 || (c >= 0x2000 && c <= 0x200A))
            c = 0x20;
        else if (c >= 0xFF61 && c <= 0xFF9F)
            c = kHalfKana[c - 0xFF61];
        else if (c == 0x309B || c == 0x309C)
        {
            // the spacing marks: a space and the combining one
            out.push_back(0x20);
            c = c == 0x309B ? 0x3099 : 0x309A;
        }
        if ((c == 0x3099 || c == 0x309A) && !out.empty())
            if (char32_t composed = Compose(out.back(), c))
            {
                out.back() = composed;
                continue;
            }
        out.push_back(c);
    }
    return out;
}

bool IsSpace(char32_t c)
{
    return (c >= 0x09 && c <= 0x0D) || c == 0x20 || c == 0x85 || c == 0xA0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200A) || c == 0x2028
           || c == 0x2029 || c == 0x202F || c == 0x205F || c == 0x3000;
}

std::u32string Trim(const std::u32string& text)
{
    size_t a = 0, b = text.size();
    while (a < b && IsSpace(text[a]))
        a++;
    while (b > a && IsSpace(text[b - 1]))
        b--;
    return text.substr(a, b - a);
}

/// The start of a text as it is looked for: up to its first control code ("_r"), its first characters.
std::u32string Key(std::u32string text)
{
    size_t control = text.find(U'_');
    if (control != std::u32string::npos)
        text.resize(control);
    text = Trim(text);
    if (text.size() > KeyChars)
        text.resize(KeyChars);
    return text;
}

bool StartsWith(const std::u32string& line, const std::u32string& key) { return line.size() >= key.size() && line.compare(0, key.size(), key) == 0; }

} // namespace

std::u32string ScnVm::Comparable(const uint8_t* text, size_t length)
{
    std::u32string s;
    s.reserve(length);
    for (size_t i = 0; i < length; i++)
    {
        uint8_t b = text[i];
        if (b == 0)
            break;
        if (b == '\r' || b == '\n')
            continue;
        bool lead = (b >= 0x81 && b <= 0x9F) || (b >= 0xE0 && b <= 0xFC);
        if (lead && i + 1 < length)
        {
            int code = b << 8 | text[i + 1];
            if (m_gaiji.KindOf(code) != ScnGaiji::Kind::None)
            {
                s.push_back(GaijiMark);
                s.push_back(char32_t(code));
            }
            else
                AppendUtf8(s, Text::Cp932ToUtf8(text + i, 2));
            i++;
        }
        else if (b < 0x80)
            s.push_back(b);
        else
            AppendUtf8(s, Text::Cp932ToUtf8(text + i, 1));
    }
    return FoldWidths(s);
}

void ScnVm::NoteScenario(const std::string& name, const openshiina::Bytes& data)
{
    // As text.tsv names it: the archive's entry, upper case (the scripts may ask in lower case)
    size_t slash = name.find_last_of("\\/");
    std::string file = Text::Cp932ToUtf8(slash == std::string::npos ? name : name.substr(slash + 1));
    for (char& ch : file)
        if (ch >= 'a' && ch <= 'z')
            ch = char(ch - 'a' + 'A');
    auto at = std::find_if(m_recentScenarios.begin(), m_recentScenarios.end(), [&](const auto& s) { return s->File == file; });
    if (at == m_recentScenarios.begin() && at != m_recentScenarios.end() && (*at)->Data == data)
        return;
    std::shared_ptr<RecentScenario> scenario;
    if (at != m_recentScenarios.end() && (*at)->Data == data)
        scenario = *at;
    else
        scenario = std::make_shared<RecentScenario>(RecentScenario{file, data, std::nullopt});
    if (at != m_recentScenarios.end())
        m_recentScenarios.erase(at);
    m_recentScenarios.insert(m_recentScenarios.begin(), scenario);
    if (m_recentScenarios.size() > RecentScenarios)
        m_recentScenarios.resize(RecentScenarios);
}

void ScnVm::NoteShownText(int text)
{
    if ((!LineShown && !m_playSkip) || text == 0)
        return;
    int length = std::min(StringLength(text), 4096);
    openshiina::Bytes bytes = ReadBytes(text, length);
    std::u32string key = Key(Comparable(bytes.data(), bytes.size()));
    if (key.size() < 2)
        return;
    PlayFromShown();
    if (!LineShown || m_recentScenarios.empty())
        return;
    auto lines = [this](RecentScenario& scenario) -> const std::vector<std::optional<std::u32string>>& {
        if (!scenario.Lines)
        {
            // its message lines, none for the others (comments, commands, speakers, empty)
            std::vector<std::optional<std::u32string>> made;
            const auto& data = scenario.Data;
            for (size_t start = 0; start <= data.size();)
            {
                auto nl = std::find(data.begin() + std::ptrdiff_t(start), data.end(), uint8_t('\n'));
                size_t end = size_t(nl - data.begin());
                std::u32string line = Trim(Comparable(data.data() + start, end - start));
                if (line.empty() || line[0] == U';' || line[0] == U'$' || line[0] == U'【')
                    made.emplace_back(std::nullopt);
                else
                    made.emplace_back(std::move(line));
                start = end + 1;
            }
            scenario.Lines = std::move(made);
        }
        return *scenario.Lines;
    };
    auto find = [&](RecentScenario& scenario, int from, int64_t count) {
        const auto& all = lines(scenario);
        int64_t end = std::min<int64_t>(int64_t(all.size()), int64_t(std::max(from, 0)) + count);
        for (int64_t i = std::max(from, 0); i < end; i++)
            if (all[size_t(i)] && StartsWith(*all[size_t(i)], key))
                return int(i);
        return -1;
    };
    auto shown = [&](const std::shared_ptr<RecentScenario>& scenario, int index) {
        m_shownScenario = scenario;
        m_shownIndex = index;
        std::string id = scenario->File + ":" + std::to_string(index + 1);
        if (id == ShownLine)
            return;
        ShownLine = id;
        LineShown(id);
    };
    // Near after the line shown last first (the story goes on), then anywhere
    if (m_shownScenario)
        if (int near = find(*m_shownScenario, m_shownIndex + 1, NearLines); near >= 0)
        {
            shown(m_shownScenario, near);
            return;
        }
    if (key.size() < AnywhereChars)
        return;
    for (const auto& scenario : m_recentScenarios)
        if (int index = find(*scenario, 0, INT32_MAX); index >= 0)
        {
            auto keep = scenario;
            shown(keep, index);
            return;
        }
}

} // namespace openshiina::scripting
