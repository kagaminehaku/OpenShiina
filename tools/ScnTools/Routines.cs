using System.Text.RegularExpressions;
using Iced.Intel;
using OpenShiina.Archives;
using OpenShiina.Scripting;

// The x86 routines embedded in a game's SCN modules, for giving each its C# version
// (ScnVm.NativeKernels.cs: a C# routine is found by the signature of the code).
//
// ScnTools routines <game folder>... [--like <game folder>...]: every routine the scripts call (the
// targets of 0276), with its signature and the C# routine registered for it (by its signature, or
// found by its bytes: the xor streams). With --like, each
// routine without one is matched against those of other games by its shape (its instructions
// with numbers left out: offsets of a build's data, PIC adjustments): the same shape as a routine
// that has a C# version is most often that routine with its buffers elsewhere, and its signature
// can be added to that C# version (then SCNBOOT_VERIFY_NATIVE=<signature> to check the bytes).
// ScnTools routine <game folder> <module> <hex offset> [--like <game folder> <module> <hex offset>]:
// one routine's code and signature; with --like, the instructions where it differs from another.
static class Routines
{
    sealed record Found(string Game, string Module, int Offset, X86Routine Code, string? Native, string[] Shape);

    public static int RunAll(string[] args)
    {
        int like = Array.IndexOf(args, "--like");
        var games = like < 0 ? args : args[..like];
        if (games.Length < 1)
        {
            Console.WriteLine("usage: ScnTools routines <game folder>... [--like <game folder>...]");
            return 1;
        }
        var known = new List<Found>();
        foreach (var other in like < 0 ? [] : args[(like + 1)..])
            known.AddRange(Collect(other, quiet: true) ?? []);
        var byShape = known.Where(k => k.Native != null).GroupBy(k => string.Join("\n", k.Shape)).ToDictionary(g => g.Key, g => g.First());
        int result = 0;
        foreach (var game in games)
        {
            if (games.Length > 1)
                Console.WriteLine($"== {game}");
            int one = RunGame(game, known, byShape);
            result = Math.Max(result, one);
        }
        return result;
    }

    static int RunGame(string folder, List<Found> known, Dictionary<string, Found> byShape)
    {
        var mine = Collect(folder);
        if (mine == null)
            return 3;
        int without = 0;
        foreach (var r in mine)
        {
            string state = r.Native != null ? $"C# {r.Native}" : r.Code.Open ? "no C# (code not followed everywhere)" : "no C#";
            Console.WriteLine($"  {r.Module} {r.Offset:X5}  {r.Code.Signature}  {r.Code.Code.Count,5} instr{(r.Code.Calls ? " calls" : "")}{(r.Code.Loops ? " loops" : "")}  {state}");
            if (r.Native != null)
                continue;
            without++;
            if (known.Count == 0)
                continue;
            if (byShape.TryGetValue(string.Join("\n", r.Shape), out var same))
            {
                Console.WriteLine($"      same shape as {same.Game} {same.Module} {same.Offset:X5} = C# {same.Native}");
                continue;
            }
            // The nearest of the same length
            var near = known.Where(k => k.Native != null && k.Shape.Length == r.Shape.Length)
                            .Select(k => (k, Differ: k.Shape.Zip(r.Shape).Count(p => p.First != p.Second)))
                            .Where(p => p.Differ <= Math.Max(4, r.Shape.Length / 50)).OrderBy(p => p.Differ).FirstOrDefault();
            if (near.k != null)
                Console.WriteLine($"      {near.Differ} instructions differ from {near.k.Game} {near.k.Module} {near.k.Offset:X5} = C# {near.k.Native} (ScnTools routine ... --like to see them)");
        }
        Console.WriteLine($"{mine.Count} routines, {without} without a C# version.");
        return without == 0 ? 0 : 2;
    }

    public static int RunOne(string[] args)
    {
        if (args.Length is not (3 or 7) || args.Length == 7 && args[3] != "--like")
        {
            Console.WriteLine("usage: ScnTools routine <game folder> <module> <hex offset> [--like <game folder> <module> <hex offset>]");
            return 1;
        }
        var one = Load(args[0], args[1], Convert.ToInt32(args[2], 16));
        if (one == null)
            return 3;
        if (args.Length == 3)
        {
            Console.WriteLine($"===== {one.Module} {one.Offset:X5}  sig {one.Code.Signature}  {one.Code.Code.Count} instr{(one.Code.Calls ? " calls" : "")}{(one.Code.Open ? " open" : "")}  {(one.Native != null ? "C# " + one.Native : "no C#")}");
            foreach (var line in Listing(one))
                Console.WriteLine(line);
            return 0;
        }
        var other = Load(args[4], args[5], Convert.ToInt32(args[6], 16));
        if (other == null)
            return 3;
        Console.WriteLine($"{one.Module} {one.Offset:X5} ({one.Code.Code.Count} instr, {one.Native ?? "no C#"}) against {other.Game} {other.Module} {other.Offset:X5} ({other.Code.Code.Count} instr, {other.Native ?? "no C#"})");
        // Lined up by their shapes (a longest common subsequence: a build may have instructions the
        // other has not), then compared with their numbers (a constant of the C# version may be
        // one of them)
        var a = Listing(one, labels: false);
        var b = Listing(other, labels: false);
        int differ = 0, shape = 0;
        foreach (var (x, y) in LineUp(a, b))
        {
            if (x != null && y != null && Relative(x) == Relative(y))
                continue;
            differ++;
            if (x == null || y == null)
                shape++;
            if (differ <= 400)
                Console.WriteLine($"  {x ?? "(none)"}\n    other: {y ?? "(none)"}");
        }
        Console.WriteLine(differ == 0 ? "The same instructions." : $"{differ} instructions differ ({shape} of them in more than their numbers).");
        return 0;
    }

    /// <summary>Two listings lined up by the longest common subsequence of their shapes; null where one has no instruction.</summary>
    static List<(string? A, string? B)> LineUp(List<string> a, List<string> b)
    {
        var sa = a.Select(Strip).ToArray();
        var sb = b.Select(Strip).ToArray();
        var length = new int[sa.Length + 1, sb.Length + 1];
        for (int i = sa.Length - 1; i >= 0; i--)
            for (int j = sb.Length - 1; j >= 0; j--)
                length[i, j] = sa[i] == sb[j] ? length[i + 1, j + 1] + 1 : Math.Max(length[i + 1, j], length[i, j + 1]);
        var pairs = new List<(string?, string?)>();
        int p = 0, q = 0;
        while (p < sa.Length || q < sb.Length)
        {
            if (p < sa.Length && q < sb.Length && sa[p] == sb[q])
                pairs.Add((a[p++], b[q++]));
            else if (q == sb.Length || p < sa.Length && length[p + 1, q] >= length[p, q + 1])
                pairs.Add((a[p++], null));
            else
                pairs.Add((null, b[q++]));
        }
        return pairs;
    }

    /// <summary>An instruction of a listing without its address and branch target (padding moves those).</summary>
    static string Relative(string line) =>
        Regex.Replace(Regex.Replace(line, @"^\s*[0-9A-F]{5,8}\s+", ""), @"L_([0-9A-F]+)", "L");

    /// <summary>
    /// ScnTools routinebench <game folder> <module> <hex offset> <l[] spec> [runs]: the routine's
    /// C# version timed, run so many times (20) on the same input (routinecheck's spec, its ranges
    /// drawn once), after three runs not counted; the fastest and the median run. The machine's
    /// threads as the players have them (OPENSHIINA_THREADS=1: one).
    /// </summary>
    public static int RunBench(string[] args)
    {
        if (args.Length is not (4 or 5))
        {
            Console.WriteLine("usage: ScnTools routinebench <game folder> <module> <hex offset> <l[] spec> [runs]");
            return 1;
        }
        using var game = GameArchives.Open(args[0], out string? why);
        var found = game?.Entries().FirstOrDefault(e => e.Entry.Name.Equals(args[1], StringComparison.OrdinalIgnoreCase));
        if (game == null || found?.Entry == null)
        {
            Console.WriteLine($"{args[0]}: {why ?? "no " + args[1] + " in its archives"}");
            return 3;
        }
        var vm = NewVm(game.EngineVersion.Length > 0 ? game.EngineVersion : "2.49", game.Scheme.Name);
        int target = vm.AllocateCopy(WarcOpener.OpenEntry(found.Value.Warc, found.Value.Entry)) + Convert.ToInt32(args[2], 16);
        if (vm.NativeNameAt(target) is not { } name)
        {
            Console.WriteLine($"{args[1]} {args[2]}: {vm.NativeSignature(target)} has no C# version");
            return 2;
        }
        var spec = args[3].Split(',');
        int runs = args.Length == 5 ? int.Parse(args[4]) : 20;
        var random = new Random(1);
        static int Size(string s) => int.Parse(s[1..].Split(':')[0]);
        int stack = vm.Allocate(64 * 4);
        var l = new int[spec.Length];
        for (int i = 0; i < spec.Length; i++)
        {
            string s = spec[i];
            if (s.StartsWith('b') || s.StartsWith('w'))
            {
                int size = Size(s);
                l[i] = vm.Allocate(size);
                var bytes = new byte[size];
                random.NextBytes(bytes);
                vm.WriteBytes(l[i], bytes);
            }
            else
                l[i] = s == "_" ? 0 : s.IndexOf('-', 1) is > 0 and int dash ? random.Next(int.Parse(s[..dash]), int.Parse(s[(dash + 1)..]) + 1) : int.Parse(s);
        }
        var times = new List<double>();
        for (int n = -3; n < runs; n++)
        {
            for (int i = 0; i < l.Length; i++)
                vm.Write32(stack + 4 * i, l[i]);
            long started = System.Diagnostics.Stopwatch.GetTimestamp();
            vm.RunRoutine(target, stack, x86: false);
            double ms = System.Diagnostics.Stopwatch.GetElapsedTime(started).TotalMilliseconds;
            if (n >= 0)
                times.Add(ms);
        }
        times.Sort();
        Console.WriteLine($"{args[1]} {args[2]} (C# {name}), l[] = {string.Join(", ", l)}: fastest {times[0]:F3} ms, median {times[times.Count / 2]:F3} ms of {runs} runs");
        return 0;
    }

    /// <summary>
    /// ScnTools routinecheck <game folder> <module> <hex offset> <l[] spec> [cases]: the routine's
    /// C# version against its x86 code on random input, for a routine no game run reaches (a
    /// sweep skips menus and saves). The spec gives each l[i], comma-separated: "b65536" a buffer
    /// of so many random bytes ("b4096:8140": of the bytes 81 and 40 only, for a routine that looks
    /// for some; "b65536+32768": the value its address plus 32768), "w8192" a work buffer (random bytes, not compared: a routine's scratch space),
    /// "300" a number, "3840-7680" a random number in that range, "_" 0.
    /// Every other buffer and l[] after the C# version must be byte for byte what the x86 code left.
    /// After a ';', the same for f[] (slot 0), for a routine that takes its arguments from there
    /// (Ao no Juuai's and Ran→Sem's thumbnails: f[0] the picture, f[1] the thumbnail).
    /// </summary>
    public static int RunCheck(string[] args)
    {
        if (args.Length is not (4 or 5))
        {
            Console.WriteLine("usage: ScnTools routinecheck <game folder> <module> <hex offset> <l[] spec> [cases]");
            return 1;
        }
        using var game = GameArchives.Open(args[0], out string? why);
        var found = game?.Entries().FirstOrDefault(e => e.Entry.Name.Equals(args[1], StringComparison.OrdinalIgnoreCase));
        if (game == null || found?.Entry == null)
        {
            Console.WriteLine($"{args[0]}: {why ?? "no " + args[1] + " in its archives"}");
            return 3;
        }
        var vm = NewVm(game.EngineVersion.Length > 0 ? game.EngineVersion : "2.49", game.Scheme.Name);
        int target = vm.AllocateCopy(WarcOpener.OpenEntry(found.Value.Warc, found.Value.Entry)) + Convert.ToInt32(args[2], 16);
        string signature = vm.NativeSignature(target);
        if (vm.NativeNameAt(target) is not { } name)
        {
            Console.WriteLine($"{args[1]} {args[2]}: {signature} has no C# version");
            return 2;
        }
        var lf = args[3].Split(';');
        int fCount = lf.Length > 1 ? lf[1].Split(',').Length : 0;
        var spec = lf.Length > 1 ? [.. lf[0].Split(','), .. lf[1].Split(',')] : lf[0].Split(',');
        int lCount = spec.Length - fCount;
        int cases = args.Length == 5 ? int.Parse(args[4]) : 200;
        var random = new Random(1);
        // The buffers, and l[] (14 dwords, past it what a routine may read beyond)
        static int Size(string s) => int.Parse(s[1..].Split(':')[0].Split('+')[0]);
        // "b65536+32768": the buffer's address plus so many bytes (a routine that also writes before its pointer)
        static int Offset(string s) => s.Split(':')[0].Split('+') is { Length: 2 } parts ? int.Parse(parts[1]) : 0;
        static bool IsBuffer(string s) => s.StartsWith('b') || s.StartsWith('w');
        var buffers = spec.Select(s => IsBuffer(s) ? vm.Allocate(Size(s)) : 0).ToArray();
        var alphabets = spec.Select(s => s.StartsWith('b') && s.Contains(':') ? Convert.FromHexString(s.Split(':')[1]) : null).ToArray();
        int stack = vm.Allocate(64 * 4);
        var regions = buffers.Select((b, i) => (Address: b, Length: b == 0 ? 0 : Size(spec[i]), Alphabet: alphabets[i], Compare: !spec[i].StartsWith('w')))
                             .Where(r => r.Address != 0).Append((Address: stack, Length: 64 * 4, Alphabet: null, Compare: true)).ToArray();
        for (int n = 0; n < cases; n++)
        {
            for (int i = 0; i < spec.Length; i++)
            {
                string s = spec[i];
                int value = s switch
                {
                    "_" => 0,
                    _ when IsBuffer(s) => buffers[i] + Offset(s),
                    _ when s.IndexOf('-', 1) is > 0 and int dash => random.Next(int.Parse(s[..dash]), int.Parse(s[(dash + 1)..]) + 1),
                    _ => int.Parse(s),
                };
                vm.Write32(i < lCount ? stack + 4 * i : vm.FAddress(0, i - lCount), value);
            }
            foreach (var (address, length, alphabet, _) in regions.SkipLast(1))
            {
                var bytes = new byte[length];
                random.NextBytes(bytes);
                if (alphabet != null)
                    for (int k = 0; k < bytes.Length; k++)
                        bytes[k] = alphabet[bytes[k] % alphabet.Length];
                vm.WriteBytes(address, bytes);
            }
            var before = regions.Select(r => vm.ReadBytes(r.Address, r.Length)).ToArray();
            vm.RunRoutine(target, stack, x86: true);
            var expected = regions.Select(r => vm.ReadBytes(r.Address, r.Length)).ToArray();
            for (int r = 0; r < regions.Length; r++)
                vm.WriteBytes(regions[r].Address, before[r]);
            vm.RunRoutine(target, stack, x86: false);
            for (int r = 0; r < regions.Length; r++)
            {
                if (!regions[r].Compare)
                    continue;
                var actual = vm.ReadBytes(regions[r].Address, regions[r].Length);
                int at = actual.AsSpan().CommonPrefixLength(expected[r]);
                if (at < actual.Length)
                {
                    int owner = Array.IndexOf(buffers, regions[r].Address);
                    string where = r == regions.Length - 1 ? $"l[] + {at:X}"
                        : owner < lCount ? $"buffer of l[{owner}] + {at:X}" : $"buffer of f[{owner - lCount}] + {at:X}";
                    Console.WriteLine($"case {n}: C# {name} differs from the x86 code at {where} ({actual[at]:X2} instead of {expected[r][at]:X2})");
                    Console.WriteLine("  l[] = " + string.Join(", ", Enumerable.Range(0, lCount).Select(i =>
                        IsBuffer(spec[i]) ? "buffer" : BitConverter.ToInt32(before[^1], 4 * i).ToString())));
                    return 2;
                }
            }
        }
        Console.WriteLine($"{args[1]} {args[2]} ({signature}, C# {name}): {cases} random cases, the same bytes as the x86 code.");
        return 0;
    }

    /// <summary>Every routine 0276 calls in a game's SCN modules, or null when its archives do not open.</summary>
    static List<Found>? Collect(string folder, bool quiet = false)
    {
        using var game = GameArchives.Open(folder, out string? why);
        if (game == null || game.EngineVersion.Length == 0)
        {
            Console.WriteLine($"{folder}: {why ?? "no engine version in its settings"}");
            return null;
        }
        if (!quiet)
            Console.WriteLine($"{game.Scheme.Name}: engine v{game.EngineVersion}");
        var table = ScnDisasm.LoadTable(ScnOpcodes.TableText(game.EngineVersion, game.Scheme.Name).Split('\n'));
        ScnDisasm.Version = game.EngineVersion;
        ScnDisasm.Sprite234 = ScnOpcodes.TableName(game.EngineVersion, game.Scheme.Name) == "ops_v236a";
        var vm = NewVm(game.EngineVersion, game.Scheme.Name);
        var result = new List<Found>();
        foreach (var (archive, warc, entry) in game.Entries())
        {
            if (!entry.Name.EndsWith(".SCN", StringComparison.OrdinalIgnoreCase))
                continue;
            byte[] bytes = WarcOpener.OpenEntry(warc, entry);
            var targets = new SortedSet<int>();
            foreach (var line in ScnDisasm.Disassemble(bytes, table, out _, out _))
                if (Regex.Match(line, @"^  [0-9A-F]{5}  0276  \S+\s+L_([0-9A-F]+)") is { Success: true } m)
                    targets.Add(Convert.ToInt32(m.Groups[1].Value, 16));
            if (targets.Count == 0)
                continue;
            int module = vm.AllocateCopy(bytes);
            foreach (int offset in targets)
                if (offset < bytes.Length)
                    result.Add(Make(game.Scheme.Name, entry.Name, offset, vm, module));
        }
        return result;
    }

    static Found? Load(string folder, string moduleName, int offset)
    {
        using var game = GameArchives.Open(folder, out string? why);
        if (game == null)
        {
            Console.WriteLine($"{folder}: {why}");
            return null;
        }
        var found = game.Entries().FirstOrDefault(e => e.Entry.Name.Equals(moduleName, StringComparison.OrdinalIgnoreCase));
        if (found.Entry == null)
        {
            Console.WriteLine($"{folder}: no {moduleName} in its archives");
            return null;
        }
        var vm = NewVm(game.EngineVersion.Length > 0 ? game.EngineVersion : "2.49", game.Scheme.Name);
        int module = vm.AllocateCopy(WarcOpener.OpenEntry(found.Warc, found.Entry));
        return Make(game.Scheme.Name, found.Entry.Name, offset, vm, module);
    }

    static Found Make(string game, string module, int offset, ScnVm vm, int moduleAddress)
    {
        var code = new X86Routine(vm, (uint)(moduleAddress + offset));
        var shape = code.Code.Values.Where(i => !Padding(i)).Select(i => Strip(Format(i))).ToArray();
        return new Found(game, module, offset, code, vm.NativeNameAt(moduleAddress + offset), shape);
    }

    static ScnVm NewVm(string version, string? game = null) => new(ScnOpcodes.ForVersion(version, game), new ToolHost()) { JitInBackground = false, JitX86 = false };

    static readonly IntelFormatter s_formatter = new() { Options = { FirstOperandCharIndex = 8, HexPrefix = "0x", HexSuffix = "" } };

    static string Format(Instruction ins)
    {
        var output = new StringOutput();
        s_formatter.Format(ins, output);
        return output.ToStringAndReset();
    }

    /// <summary>An instruction without its numbers (offsets, displacements, immediates, targets).</summary>
    static string Strip(string text) => Regex.Replace(Regex.Replace(text, @"^\s*(L_[0-9A-F]+:)?\s*([0-9A-F]{5,8}\s+)?", ""), @"0x[0-9A-F]+|\b[0-9A-F]{5,8}\b|L_[0-9A-F]+", "#");

    /// <summary>
    /// An instruction that only pads code to a block's alignment (nop, lea esp,[esp], mov edi,edi):
    /// builds of a routine differ in it, so shapes and comparisons leave it out.
    /// </summary>
    static bool Padding(Instruction ins) =>
        ins.Mnemonic == Mnemonic.Nop
        || ins.Mnemonic == Mnemonic.Lea && ins.Op1Kind == OpKind.Memory && ins.MemoryBase == ins.Op0Register
           && ins.MemoryIndex == Register.None && ins.MemoryDisplacement32 == 0
        || ins.Mnemonic == Mnemonic.Mov && ins.Op0Kind == OpKind.Register && ins.Op1Kind == OpKind.Register && ins.Op0Register == ins.Op1Register;

    /// <summary>The routine's instructions, branch targets as module offsets (L_xxxxx); without labels (for comparing), no padding.</summary>
    static List<string> Listing(Found r, bool labels = true)
    {
        uint module = r.Code.Entry - (uint)r.Offset;
        var lines = new List<string>();
        uint previous = 0;
        foreach (var (ip, ins) in r.Code.Code)
        {
            if (!labels && Padding(ins))
                continue;
            if (labels && previous != 0 && ip != previous)
                lines.Add("        ...");
            string text = Format(ins);
            if (ins.FlowControl is FlowControl.ConditionalBranch or FlowControl.UnconditionalBranch or FlowControl.Call && ins.Op0Kind == OpKind.NearBranch32)
                text = $"{ins.Mnemonic.ToString().ToLowerInvariant(),-7} L_{ins.NearBranch32 - module:X5}";
            string label = labels && r.Code.Targets.Contains(ip) ? $"L_{ip - module:X5}:" : "";
            lines.Add($"{label,-9}{ip - module:X5}  {text}");
            previous = ins.NextIP32;
        }
        return lines;
    }
}

/// <summary>A VM host that only lets the tools read code: nothing is shown, played or saved.</summary>
sealed class ToolHost : IScnHost
{
    public byte[]? ReadFile(string name) => null;
    public byte[]? ReadLooseFile(string name) => null;
    public uint Milliseconds => 0;
    public void SetTitle(string title) { }
    public void SetFullScreen(bool fullScreen) { }
    public string SaveFolder => Path.GetTempPath();
    public byte[]? ReadSaveFile(string name) => null;
    public void WriteSaveFile(string name, byte[] data) { }
    public void DeleteSaveFile(string name) { }
    public int MessageBox(string text, string caption, int type) => 1;
}
