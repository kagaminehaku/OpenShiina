// Machine code inside the SCN modules ("op_0276 label"): the engine calls x86 routines with a
// pointer to {b, a, s, f of the slot, the stack top}; they read their arguments from l[0], l[1]...
// and work on picture buffers in script memory. A routine runs, in order of preference:
//   - as a C# version written by hand (ScnVm.NativeKernels.cs, ScnVm.NativeRoutines.cs), found
//     by the signature of the whole routine (X86Routine: every reachable instruction and its
//     offset), or by its bytes with a constant left open (one routine whose builds differ only
//     in it); cases a C# version does not take (blocks that overlap...) run as below (RunX86);
//   - translated to .NET by X86Jit when it is first called (the translation is made in the
//     background; the interpreter runs the routine until it is ready);
//   - on X86Cpu, an interpreter working on the VM's flat memory (routines X86Jit does not take,
//     and every routine where code cannot be generated at run time).
// All three write the same bytes (docs/engine-notes.md, section 10).

using System.Runtime.CompilerServices;

namespace OpenShiina.Scripting;

/// <summary>What an embedded routine receives: the variable areas and the stack top (l[0]).</summary>
public readonly record struct ScnNativeArgs(int B, int A, int S, int F, int Stack);

public sealed partial class ScnVm
{
    public delegate void NativeRoutine(ScnVm vm, ScnContext context, ScnNativeArgs args);

    private readonly Dictionary<string, (string Name, NativeRoutine Run)> m_natives = new(StringComparer.Ordinal);

    // The interpreter's stack and the argument block it gets
    private const int X86StackTop = 0x0A100000, X86Arguments = 0x0A200000;
    private X86Cpu? m_cpu;

    /// <summary>The x86 interpreter of embedded routines (created on first use).</summary>
    public X86Cpu Cpu => m_cpu ??= new X86Cpu(this);

    /// <summary>With OpTimes: time (Stopwatch ticks) and calls per C# routine and per routine run on the interpreter.</summary>
    public Dictionary<string, (long Ticks, int Calls)> NativeTimes { get; } = new();

    /// <summary>Adds a routine by the signature <see cref="NativeSignature"/> gives for its code.</summary>
    public void RegisterNative(string signature, string name, NativeRoutine run) => m_natives[signature] = (name, run);

    /// <summary>Adds a routine whose builds differ only in code the C# version does not depend on (one signature each).</summary>
    public void RegisterNative(string[] signatures, string name, NativeRoutine run)
    {
        foreach (var signature in signatures)
            RegisterNative(signature, name, run);
    }

    /// <summary>The name of the C# version registered for a signature, or null.</summary>
    public string? NativeName(string signature) => m_natives.TryGetValue(signature, out var native) ? native.Name : null;

    /// <summary>The name of the C# version the routine at an address runs as: by its signature or by its bytes (NativeByPattern), or null.</summary>
    public string? NativeNameAt(int address) => RoutineAt(address).Native?.Name;

    /// <summary>
    /// Runs the routine at <paramref name="target"/> with its l[] at <paramref name="stack"/>: its C#
    /// version (false when it has none) or, with <paramref name="x86"/>, its x86 code on the
    /// interpreter. For comparing the two outside a game (ScnTools routinecheck).
    /// </summary>
    public bool RunRoutine(int target, int stack, bool x86)
    {
        var args = new ScnNativeArgs(BAddress(0), AAddress(0), SAddress(0), FAddress(0, 0), stack);
        var context = new ScnContext { Slot = 0 };
        m_nativeTarget = target;
        if (x86)
        {
            Interpret(context, target, args);
            return true;
        }
        if (RoutineAt(target).Native is not { } native)
            return false;
        native.Run(this, context, args);
        return true;
    }

    /// <summary>The signature of the routine at an address (X86Routine.Signature).</summary>
    public string NativeSignature(int address) => RoutineAt(address).Code.Signature;

    /// <summary>
    /// Translate routines to .NET (X86Jit). On by default where code can be generated at run time;
    /// off, every routine without a C# version runs on the interpreter.
    /// </summary>
    public bool JitX86 { get; set; } = RuntimeFeature.IsDynamicCodeCompiled;

    /// <summary>Translate in the background (the interpreter runs a routine until its translation is ready).</summary>
    public bool JitInBackground { get; set; } = true;

    /// <summary>What is known of the routine at an address: its code, its C# version, its translation.</summary>
    private sealed class RoutineInfo(X86Routine code)
    {
        public readonly X86Routine Code = code;
        public (string Name, NativeRoutine Run)? Native;
        public Task<X86Jit.Routine?>? Translation;
        public string? NotTranslated;

        public X86Jit.Routine? Translated => Translation is { IsCompletedSuccessfully: true } t ? t.Result : null;
    }

    private readonly Dictionary<int, RoutineInfo> m_routines = new();

    /// <summary>Routines known so far: their address, signature, C# version and translation (for reports).</summary>
    public IEnumerable<(int Address, string Signature, string? Native, bool Translated, string? NotTranslated)> RoutineReport() =>
        m_routines.Select(p => (p.Key, p.Value.Code.Signature, p.Value.Native?.Name, p.Value.Translated != null,
                                p.Value.NotTranslated ?? (p.Value.Translation is { IsFaulted: true } t ? t.Exception!.InnerException!.Message : null)));

    private RoutineInfo RoutineAt(int address)
    {
        if (m_routines.TryGetValue(address, out var info))
            return info;
        info = new RoutineInfo(new X86Routine(this, (uint)address));
        if (m_natives.TryGetValue(info.Code.Signature, out var native))
            info.Native = native;
        else if (NativeByPattern(address) is { } found)
            info.Native = found;
        else if (JitX86)
        {
            info.Translation = JitInBackground
                ? Task.Run(() => Translate(info))
                : Task.FromResult(Translate(info));
        }
        m_routines[address] = info;
        return info;
    }

    private static X86Jit.Routine? Translate(RoutineInfo info)
    {
        var routine = X86Jit.Compile(info.Code, out string? reason);
        info.NotTranslated = reason;
        return routine;
    }

    /// <summary>
    /// Runs the routine being called as x86 code: translated when X86Jit takes it (translated
    /// now, on its first such call), else on the interpreter. For the cases a C# version leaves
    /// to the x86 code (blocks that overlap, counts the x86 code would wrap around).
    /// </summary>
    private void RunX86(ScnContext c, ScnNativeArgs args)
    {
        int target = m_nativeTarget;
        var info = RoutineAt(target);
        if (JitX86 && info.Translation == null)
            info.Translation = Task.FromResult(Translate(info));
        if (info.Translated is { } translated)
            RunTranslated(c, target, args, translated);
        else
            Interpret(c, target, args);
    }

    /// <summary>Code was loaded again: what was known of routines no longer applies.</summary>
    private void ForgetRoutines()
    {
        m_routines.Clear();
        m_cpu?.Forget();
    }

    /// <summary>The l[index] value a routine sees: the dword at the stack top + index.</summary>
    public int NativeArg(ScnNativeArgs args, int index) => Read32(args.Stack + 4 * index);

    // The routine being called (for VerifyNatives)
    private int m_nativeTarget;

    /// <summary>Runs an embedded routine on the interpreter.</summary>
    private void Interpret(ScnContext c, int target, ScnNativeArgs args)
    {
        Write32(X86Arguments, args.B);
        Write32(X86Arguments + 4, args.A);
        Write32(X86Arguments + 8, args.S);
        Write32(X86Arguments + 12, args.F);
        Write32(X86Arguments + 16, args.Stack);
        try
        {
            Cpu.Call((uint)target, X86Arguments, X86StackTop);
        }
        catch (Exception ex) when (ex is NotSupportedException or InvalidOperationException or ArithmeticException)
        {
            throw Error(c, $"Embedded x86 routine at module offset {target - c.Base:X5} (signature {NativeSignature(target)}): {ex.Message}");
        }
    }

    /// <summary>Runs a routine translated by X86Jit the way the interpreter runs it.</summary>
    private void RunTranslated(ScnContext c, int target, ScnNativeArgs args, X86Jit.Routine routine)
    {
        Write32(X86Arguments, args.B);
        Write32(X86Arguments + 4, args.A);
        Write32(X86Arguments + 8, args.S);
        Write32(X86Arguments + 12, args.F);
        Write32(X86Arguments + 16, args.Stack);
        try
        {
            routine(this, X86Arguments, X86StackTop);
        }
        catch (Exception ex) when (ex is InvalidOperationException or ArithmeticException)
        {
            throw Error(c, $"Embedded x86 routine at module offset {target - c.Base:X5} (signature {NativeSignature(target)}): {ex.Message}");
        }
    }

    /// <summary>
    /// With VerifyNatives: runs the routine on the interpreter, keeps what it wrote to
    /// [start, start + length), puts the old bytes back for the C# version, and afterwards
    /// compares. Call before the C# version; dispose after it.
    /// </summary>
    private IDisposable? VerifyRegion(ScnContext c, ScnNativeArgs args, int start, int length) =>
        VerifyRegions(c, args, (start, length));

    /// <summary>VerifyRegion for a routine that writes to several places (regions may overlap).</summary>
    private IDisposable? VerifyRegions(ScnContext c, ScnNativeArgs args, params (int Start, int Length)[] regions)
    {
        if (!VerifyNatives)
            return null;
        if (VerifyOnly is { Count: > 0 } only && !only.Any(NativeSignature(m_nativeTarget).StartsWith))
            return null;
        regions = regions.Where(r => r.Length > 0).ToArray();
        if (regions.Length == 0)
            return null;
        var before = regions.Select(r => ReadBytes(r.Start, r.Length)).ToArray();
        Interpret(c, m_nativeTarget, args);
        var expected = regions.Select(r => ReadBytes(r.Start, r.Length)).ToArray();
        for (int k = regions.Length - 1; k >= 0; k--)
            WriteBytes(regions[k].Start, before[k]);
        return new Check(() =>
        {
            for (int k = 0; k < regions.Length; k++)
            {
                byte[] actual = ReadBytes(regions[k].Start, regions[k].Length);
                int at = actual.AsSpan().CommonPrefixLength(expected[k]);
                if (at < actual.Length)
                    throw Error(c, $"Native routine differs from the x86 code at {regions[k].Start:X8}+{at:X} ({actual[at]:X2} instead of {expected[k][at]:X2})");
            }
        });
    }

    private sealed class Check(Action check) : IDisposable
    {
        public void Dispose() => check();
    }

    /// <summary>
    /// Told once for each embedded routine called that has no C# version (its address): every
    /// routine a game runs gets one, and the tests make this an error.
    /// </summary>
    public Action<int>? RoutineWithoutNative { get; set; }

    // The routines told to RoutineWithoutNative
    private readonly HashSet<int> m_withoutNative = [];

    private void RegisterNativeCall()
    {
        Register(0x0276, (vm, c, i) =>
        {
            int target = vm.Value(c, i.Args[0]);
            var args = new ScnNativeArgs(vm.BAddress(0), vm.AAddress(0), vm.SAddress(0), vm.FAddress(c.Slot, 0),
                                         vm.StackAddress(c.Slot, c.Sp));
            vm.m_nativeTarget = target;
            var info = vm.RoutineAt(target);
            if (info.Native == null && vm.RoutineWithoutNative != null && vm.m_withoutNative.Add(target))
                vm.RoutineWithoutNative(target);
            // A routine with loops waits for its translation: on the interpreter its first call
            // can take longer than translating it (Sena's 75FAF: 250 ms there, a few ms translated)
            if (info.Native == null && info.Translation is { IsCompleted: false } pending && info.Code.Loops)
                ((IAsyncResult)pending).AsyncWaitHandle.WaitOne();    // a failed translation leaves it to the interpreter
            long started = vm.OpTimes != null ? System.Diagnostics.Stopwatch.GetTimestamp() : 0;
            vm.RememberCall(c, target, info.Native?.Name ?? (info.Translated != null ? "jit" : "x86"), args);
            if (info.Native is { } native)
            {
                native.Run(vm, c, args);
            }
            else if (info.Translated is { } translated)
            {
                vm.RunTranslated(c, target, args, translated);
            }
            else
            {
                vm.Interpret(c, target, args);
            }
            if (vm.OpTimes != null)
            {
                // C# versions by name, translated and interpreted routines by their module and offset
                string name = info.Native?.Name ?? $"{(info.Translated != null ? "jit" : "x86")} {vm.DescribeAddress(target)}";
                var (ticks, calls) = vm.NativeTimes.GetValueOrDefault(name);
                vm.NativeTimes[name] = (ticks + System.Diagnostics.Stopwatch.GetTimestamp() - started, calls + 1);
            }
            return 0;
        });
        // (CPUID routines run on the interpreter too: it reports an Intel CPU with MMX and no
        // SSE, so the scripts take their MMX paths - Oreimo's START 75A84 gives l[0] = 0x11.)
    }
}
