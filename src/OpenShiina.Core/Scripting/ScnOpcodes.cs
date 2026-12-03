// Operand layouts of the SCN opcodes, from the opcode tables read out of the engine executables
// (tools/ScnTools opscan; Data/ScnOps). Opcode numbers are the same in every engine version; later
// versions only add opcodes (docs/engine-notes.md, section 10).

using System.Reflection;

namespace OpenShiina.Scripting;

public sealed class ScnOpcodes
{
    /// <summary>Operand items: "V" typed operand, "b1" / "b2" / "b4" raw bytes, and the special layouts below.</summary>
    private readonly Dictionary<int, string[]> m_layouts = new();

    // Variable-length instructions. N2V = u16 count, then that many operands; SW = switch table;
    // CASE = case entry; VARGS = operands up to an FF byte; M1V = operands up to a constant -1.
    private static readonly Dictionary<int, string[]> s_overrides = new()
    {
        [0x03CF] = ["N2V"],             // local declarations
        [0x03CE] = ["N2V"],             // global declarations
        [0x0283] = ["V", "V", "N2V"],   // callmod result, slot, arguments
        [0x0281] = ["V", "V", "N2V"],   // call a label with arguments
        [0x0280] = ["N2V"],             // a called slot takes its arguments
        [0x0259] = ["SW"],
        [0x0263] = ["SW"],              // gosub by index, the same table
        [0x0209] = ["CASE"],
        [0x02DB] = ["VARGS"],           // printf-like message
        [0x01A4] = ["V", "V", "V", "VARGS", "V"],   // DLL call: -, dll, function, arguments, result
        [0x05D2] = ["M1V"],             // movies to play, up to -1
        [0x0001] = ["V", "V"],          // loadmod slot, file
        [0x0002] = ["V", "V"],
        [0x0213] = ["b4", "b4"],        // loop: counter, target
        [0x039C] = ["V", "V"],          // rotate right n, v: the handler re-reads v to store it,
        [0x039D] = ["V", "V"],          // which the table took for a third operand
    };

    // Layouts of one engine version only. SPRITE234 = 04BD of v2.34: seven operands, then one more
    // (an alpha ORed into the flags) when the third has bits 0x60000000, three more (the tint's
    // red, green, blue) when it has 0x20000000. GLYPH250 = 009C of v2.50: two operands, then
    // three more unless the second is 0 (FUN_00416E90 stops reading there)
    private static readonly Dictionary<string, Dictionary<int, string[]>> s_versionOverrides = new()
    {
        ["ops_v234"] = new() { [0x04BD] = ["SPRITE234"] },
        ["ops_v235"] = new() { [0x04BD] = ["SPRITE234"] },
        ["ops_v233"] = new() { [0x04BD] = ["SPRITE234"] },
        ["ops_v231"] = new() { [0x04BD] = ["SPRITE234"] },
        ["ops_v230"] = new() { [0x04BD] = ["SPRITE234"] },
        ["ops_v220"] = new() { [0x04BD] = ["SPRITE234"] },
        ["ops_v202"] = new() { [0x04BD] = ["SPRITE234"] },
        ["ops_v211"] = new() { [0x04BD] = ["SPRITE234"] },
        ["ops_v215"] = new() { [0x04BD] = ["SPRITE234"] },
        ["ops_v216"] = new() { [0x04BD] = ["SPRITE234"] },
        ["ops_v218"] = new() { [0x04BD] = ["SPRITE234"] },
        ["ops_v219"] = new() { [0x04BD] = ["SPRITE234"] },
        ["ops_v236a"] = new() { [0x04BD] = ["SPRITE234"] },
        ["ops_v250"] = new() { [0x009C] = ["GLYPH250"] },
    };

    // v2.36 came in two builds that RIO.INI names alike: Wana's (2005) and Hitozuma OL's
    // (2005) 04BD reads its operands as v2.34's (SPRITE234: seven, more by the third's flags), the
    // later games' (Gibo to Oba, CC Hospital, Shinseki no Oba-san, Sabae no Ou) as v2.47's (eight).
    // These games take ops_v236a, v2.47's table with v2.34's 04BD
    private static readonly HashSet<string> s_v236aGames = new(StringComparer.Ordinal)
    {
        "Wana ~Hakudaku Mamire no Houkago~",
        "Hitozuma OL -Chijoku no Gyoumu Meirei-",
    };

    private ScnOpcodes(string table, string name)
    {
        foreach (var line in table.Split('\n').Skip(1))
        {
            var f = line.TrimEnd('\r').Split('\t');
            if (f.Length < 3 || f[0].Length != 4)
                continue;
            var sig = f[2].Split(' ', StringSplitOptions.RemoveEmptyEntries).ToList();
            // Runs of "b8" come from a file loader that walks its own structure, not from the script
            if (sig.Count(x => x == "b8") >= 3)
                sig.RemoveAll(x => x is "b8" or "b");
            m_layouts[Convert.ToInt32(f[0], 16)] = sig.ToArray();
        }
        foreach (var (op, layout) in s_overrides)
            m_layouts[op] = layout;
        foreach (var (op, layout) in s_versionOverrides.GetValueOrDefault(name) ?? [])
            m_layouts[op] = layout;
    }

    public bool TryGetLayout(int op, out string[] layout) => m_layouts.TryGetValue(op, out layout!);

    private static readonly Dictionary<string, ScnOpcodes> s_loaded = new();

    /// <summary>
    /// The table for an engine version as RIO.INI names it ("2.47"): v2.47 has its own table (a
    /// subset of v2.49's), v2.49 its own, and v2.50 its own (read from Re:Rem Plus's executable:
    /// the numbers below 0C30 are v2.49's but for 0C30's operands and 11 new ones, and the block
    /// v2.49 numbers from 0C31 comes from 1069 on). v2.34 has its own (read from Ao no Juuai's
    /// aoj.EXE: 543 opcodes, 534 of them numbered as in v2.47 and 523 of those with v2.47's
    /// operands; its music has one stream, so 0686-068B take no stream). v2.33 has its own (read
    /// from Cleavage's CLEAVAGE.EXE, Vanquish's VANQ.EXE the same build): v2.34's but for 06EC,
    /// which it lacks. v2.31 has its own (read from Kateinai Choukyou's KATEI.EXE: 481 opcodes, all
    /// of them v2.33's; the jumps' operands are v2.33's, which opscan does not see in this build).
    /// v2.35 has its own (read from ONE☆BOKU's one.EXE: v2.34's operands, 0046-004A, 00AA-00B1,
    /// 045C and others new, 007D-0080 gone).
    /// v2.30 has its own (read from EDEN ~FINAL~'s EDENF.EXE: v2.31's 481 opcodes, but FE11 takes one
    /// operand; Chain Trap's CTRAP.EXE, an earlier v2.30 build, lacks 0014 and 03CF).
    /// v2.37 has its own (read from Yoyogi Hitozuma Senmon Gakuin's YODUMA.EXE,
    /// its code decrypted as its .riox stub does it: 568 opcodes, v2.47's operands but for 04EC,
    /// 055A and 055B, which are v2.34's, and five of v2.34's v2.47 lacks). v2.44 has its own (read
    /// from Yokorenbo's YOKOREN.EXE: 661 opcodes, v2.47's operands but for 04EC, v2.34's, and nine
    /// v2.47 lacks). v2.45 and v2.46 take v2.47's: the 679 opcodes of Chuuchuu Nurse's executable
    /// and the 687 of Hana to Otome ni Shukufuku o's are v2.47's, with the same operands.
    /// </summary>
    public static ScnOpcodes ForVersion(string version, string? game = null)
    {
        string name = TableName(version, game);
        lock (s_loaded)
        {
            if (!s_loaded.TryGetValue(name, out var table))
                s_loaded[name] = table = new ScnOpcodes(TableText(version, game), name);
            return table;
        }
    }

    /// <summary>
    /// The opcode table an engine version uses ("ops_v247" for "2.45"; see <see cref="ForVersion"/>),
    /// for <paramref name="game"/> (its scheme's name) where one version came in two builds.
    /// </summary>
    public static string TableName(string version, string? game = null) =>
        version.StartsWith("2.36") && game != null && s_v236aGames.Contains(game) ? "ops_v236a"
            : version.StartsWith("2.47") || version.StartsWith("2.46") || version.StartsWith("2.45") || version.StartsWith("2.36") ? "ops_v247"
            : version.StartsWith("2.44") ? "ops_v244"
            : version.StartsWith("2.34") ? "ops_v234"
            : version.StartsWith("2.35") ? "ops_v235"
            : version.StartsWith("2.33") ? "ops_v233"
            : version.StartsWith("2.31") ? "ops_v231"
            : version.StartsWith("2.30") ? "ops_v230"
            : version.StartsWith("2.20") ? "ops_v220"
            : version.StartsWith("2.02") ? "ops_v202"
            : version.StartsWith("2.10") ? "ops_v211"
            : version.StartsWith("2.11") ? "ops_v211"
            : version.StartsWith("2.15") ? "ops_v215"
            : version.StartsWith("2.16") ? "ops_v216"
            : version.StartsWith("2.18") ? "ops_v218"
            : version.StartsWith("2.19") ? "ops_v219"
            : version.StartsWith("2.37") ? "ops_v237"
            : version.StartsWith("2.39") ? "ops_v239"
            : version.StartsWith("2.50") ? "ops_v250" : "ops_v249";

    /// <summary>The file (Data/ScnOps) of a table: ops_v236a is v2.47's with v2.34's 04BD.</summary>
    public static string TableFile(string name) => name == "ops_v236a" ? "ops_v247" : name;

    /// <summary>
    /// Every table (Data/ScnOps, kept in this assembly) written into <paramref name="folder"/> as
    /// its .tsv file, for the C++ engine, which reads them from a folder; a file already the same is
    /// left as it is.
    /// </summary>
    public static void WriteTables(string folder)
    {
        Directory.CreateDirectory(folder);
        var assembly = Assembly.GetExecutingAssembly();
        const string prefix = "OpenShiina.ScnOps.";
        foreach (string name in assembly.GetManifestResourceNames().Where(n => n.StartsWith(prefix, StringComparison.Ordinal)))
        {
            using var stream = assembly.GetManifestResourceStream(name)!;
            using var bytes = new MemoryStream();
            stream.CopyTo(bytes);
            string path = Path.Combine(folder, name[prefix.Length..]);
            byte[] data = bytes.ToArray();
            if (!File.Exists(path) || !File.ReadAllBytes(path).AsSpan().SequenceEqual(data))
                File.WriteAllBytes(path, data);
        }
    }

    /// <summary>The text of that table as tools/ScnTools opscan wrote it (Data/ScnOps), for tools.</summary>
    public static string TableText(string version, string? game = null)
    {
        string file = TableFile(TableName(version, game));
        using var stream = Assembly.GetExecutingAssembly().GetManifestResourceStream($"OpenShiina.ScnOps.{file}.tsv")
            ?? throw new InvalidOperationException($"The opcode table {file} is missing.");
        using var reader = new StreamReader(stream);
        return reader.ReadToEnd();
    }
}
