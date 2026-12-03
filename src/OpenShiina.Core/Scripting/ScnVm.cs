// The engine's SCN interpreter as the executable runs it (docs/engine-notes.md, sections 4 and 10).
//
// 1,000 slots, each both a module and a task: "loadmod" puts a file's code in a slot and starts
// it, "op_000C id, label" makes a slot of a label of the current module (the engine's script
// functions), "gosub" / "callmod" run a slot's code inside the calling task. Every frame the
// scheduler runs each running task until it yields ("op_0034", the per-frame instruction budget,
// or an opcode that returns to the scheduler).
//
// Scripts use real pointers: variables, strings and code live in one flat 32-bit memory (a 4 GB
// block of virtual memory: ScnAddressSpace). Layout:
// g / b / a arrays, s flags, f (1,000 per slot), the stacks (1,000 dwords per slot, "l" variables
// and salloc live on it), named variables, a heap for loaded files, and the module code.
//
// Opcodes outside the core (files, pictures, text, sound, input...) are added with Register.

using System.Runtime.CompilerServices;

namespace OpenShiina.Scripting;

/// <summary>What the interpreter needs from the engine around it.</summary>
public interface IScnHost
{
    /// <summary>A file by the engine's rules (archives of the game, then its folder); null when missing.</summary>
    byte[]? ReadFile(string name);

    /// <summary>The length ReadFile gives for a file of the archives, without reading it; null when it is not in them.</summary>
    long? ArchiveFileSize(string name) => ReadFile(name)?.Length;

    /// <summary>
    /// The length of a file of one archive of the game (its file name, "BITCHES3_PA.WAR"), without
    /// reading it; null when that archive is missing or does not have the file. Without a better
    /// answer: any archive's file, when that archive is in the game folder.
    /// </summary>
    long? ArchiveFileSize(string archive, string name) => LooseFileSize(archive) != null ? ArchiveFileSize(name) : null;

    /// <summary>The names of the archives' files with that extension (".TXT"), each once; none without a list.</summary>
    IReadOnlyList<string> ArchiveFileNames(string extension) => [];

    /// <summary>
    /// The scripts mount (00DD) or unmount (00DF) an archive ("CHIPPANA_T.WAR"): a file in
    /// several archives then comes from a mounted one. True when that changed anything.
    /// </summary>
    bool MountArchive(string archive, bool mounted) => false;

    /// <summary>
    /// The game's executable as it shipped, from a copy the game keeps in its archives under
    /// another name (Miko Dashi's X.WAV, Saimin Seikatsu's OGV.OGV), for START's comparison of its
    /// executable with that copy; null when there is none. <paramref name="name"/> is the
    /// executable in the game folder (its size narrows the search).
    /// </summary>
    byte[]? ExecutableCopy(string name) => null;

    /// <summary>A file of the game folder itself (RIO.INI, movies), or null.</summary>
    byte[]? ReadLooseFile(string name);

    /// <summary>
    /// The length ReadLooseFile gives, without reading the file; null when it is missing. START
    /// asks whether the game's archives exist (010E): reading them for it read Re: Rem Plus's
    /// 790 MB into memory at every start.
    /// </summary>
    long? LooseFileSize(string name) => ReadLooseFile(name)?.Length;

    /// <summary>Milliseconds since some fixed point (timeGetTime).</summary>
    uint Milliseconds { get; }

    /// <summary>The window title (SetWindowText).</summary>
    void SetTitle(string title);

    void SetFullScreen(bool fullScreen);

    /// <summary>Where this game's save data goes (an absolute folder path; the scripts' DataPath).</summary>
    string SaveFolder { get; }

    byte[]? ReadSaveFile(string name);

    void WriteSaveFile(string name, byte[] data);

    void DeleteSaveFile(string name);

    /// <summary>A message box; returns the button as Windows numbers it (1 OK, 2 cancel, 6 yes, 7 no).</summary>
    int MessageBox(string text, string caption, int type);

    /// <summary>The font engine text is drawn with, or null to measure and draw nothing.</summary>
    IScnFonts? Fonts => null;

    /// <summary>The shapes GDI calls of the scripts draw (op_01A4), or null for close approximations.</summary>
    IScnShapes? Shapes => null;

    /// <summary>The sound buffers, or null to keep sounds silent.</summary>
    IScnSound? Sound => null;

    /// <summary>The music streams, or null to keep music silent.</summary>
    IScnMusic? Music => null;

    /// <summary>Every sound (buffers, music, movies) stands still, or goes on where it was (ScnVm.Paused).</summary>
    void PauseSound(bool paused) { }

    /// <summary>GetAsyncKeyState: a virtual key is held down.</summary>
    bool KeyDown(int virtualKey) => false;

    /// <summary>Mouse buttons held in the window: 1 left, 2 right, 4 middle.</summary>
    int MouseButtons => 0;

    /// <summary>The game window is in front (GetForegroundWindow).</summary>
    bool Active => true;

    /// <summary>Where the mouse is, in pixels of the game's picture (GetCursorPos + ScreenToClient).</summary>
    (int X, int Y) MousePosition => (0, 0);

    /// <summary>Moves the mouse to a point of the game's picture (SetCursorPos).</summary>
    void SetMousePosition(int x, int y) { }

    /// <summary>The mouse pointer shown over the game, or hidden (SetCursor(NULL)).</summary>
    void ShowPointer(bool shown) { }

    /// <summary>Joystick 0 as joyGetPosEx gives it, or null when there is none.</summary>
    ScnJoystick? Joystick => null;
}

/// <summary>A joystick's position (X and Y from 0 to 65535, 32767 in the middle) and buttons (bit 0 = button 1).</summary>
public readonly record struct ScnJoystick(int X, int Y, int Buttons);

/// <summary>An opcode the interpreter does not run yet, or a script error.</summary>
public sealed class ScnException(string message, int slot, int address, int op) : Exception(message)
{
    public int Slot { get; } = slot;
    public int Address { get; } = address;
    public int Op { get; } = op;
}

/// <summary>One slot: its module, and the task running in it.</summary>
public sealed class ScnContext
{
    public int Slot { get; init; }

    /// <summary>Base of the code being run now (changes with gosub / callmod), for relative addresses.</summary>
    public int Base;
    /// <summary>The slot's own module: code start and size.</summary>
    public int CodeBase, CodeSize;
    public int Entry;
    public int Pc;
    /// <summary>Address of the instruction being run.</summary>
    public int Current;
    /// <summary>1 = running.</summary>
    public int Flags;
    public bool Loaded;
    /// <summary>Slot that registered this one with op_000C, or -1.</summary>
    public int Parent = -1;
    /// <summary>Stack index: 1000 = empty, a push goes below.</summary>
    public int Sp = ScnVm.StackSize;
    /// <summary>Arguments of callmod frames (result address, arguments, count), and its top.</summary>
    public readonly int[] Frames = new int[0x3F0];
    public int FrameTop;
    /// <summary>Sequential data reader (op_02E4 / 02E5).</summary>
    public int DataPointer;
    /// <summary>Value of the "end" that stopped the task.</summary>
    public int ExitCode;
    /// <summary>op_0083: the surface the task's text goes to (ctx+0x28).</summary>
    public int TextSurface;
    /// <summary>op_0096: the task's text record (ctx+0xFF8).</summary>
    public int TextRecord;
}

public readonly record struct ScnOperand(byte Kind, bool Relative, bool AddressOf, int Value, string? Text);

public sealed record ScnInstruction(int Op, int Address, int Length, ScnOperand[] Args, int[] Raw, int[] Targets, int[] CaseValues)
{
    /// <summary>The opcode's handler, looked up once when the instruction is decoded.</summary>
    internal ScnVm.OpHandler? Handler;
}

/// <summary>How often each opcode ran: a counter per opcode number, read like a dictionary of the ones that ran.</summary>
public sealed class ScnOpCounts : IReadOnlyDictionary<int, long>
{
    private readonly long[] m_counts = new long[0x10000];

    internal void Add(int op) => m_counts[op & 0xFFFF]++;

    public void Clear() => Array.Clear(m_counts);

    public long this[int op] => TryGetValue(op, out long n) ? n : throw new KeyNotFoundException($"Opcode {op:X4} did not run");

    public bool TryGetValue(int op, out long count)
    {
        count = (uint)op < (uint)m_counts.Length ? m_counts[op] : 0;
        return count != 0;
    }

    public bool ContainsKey(int op) => TryGetValue(op, out _);

    public IEnumerable<int> Keys => this.Select(p => p.Key);

    public IEnumerable<long> Values => this.Select(p => p.Value);

    public int Count => m_counts.Count(n => n != 0);

    public IEnumerator<KeyValuePair<int, long>> GetEnumerator()
    {
        for (int op = 0; op < m_counts.Length; op++)
            if (m_counts[op] != 0)
                yield return new(op, m_counts[op]);
    }

    System.Collections.IEnumerator System.Collections.IEnumerable.GetEnumerator() => GetEnumerator();
}

public sealed partial class ScnVm : IDisposable, IGameControl
{
    public const int Slots = 1000, StackSize = 1000;

    // Memory regions
    private const int GRegion = 0x01000000, BRegion = 0x02000000, ARegion = 0x03000000, SRegion = 0x04000000;
    private const int FRegion = 0x05000000, StackRegion = 0x06000000, NamedRegion = 0x07000000;
    // The heap has 1.5 GB (Kyuuketsuki no Libra's scripts take over 800 MB), everything stays
    // below 2 GB as in the engine's own process (not large address aware: no address seen as < 0).
    // A game whose .exe is large address aware (Nukitashi 2) had the 4 GB of a 32-bit process on
    // 64-bit Windows: when the heap below the code is full, its blocks go on in the high heap
    // (1.7 GB), which does not cross 0x80000000, so addresses compared as signed numbers keep
    // their order. The modules' code then has 512 MB, up to the high heap.
    private const int HeapRegion = 0x10000000, CodeRegion = 0x70000000;
    private const uint HighHeapRegion = 0x90000000, HighHeapEnd = 0xFF000000;

    // The 32-bit address space (ScnAddressSpace: one block of virtual memory, an address being
    // Base + (uint)address), physical memory only for the pages written
    private readonly ScnAddressSpace m_memory = new();
    private int m_heapTop = HeapRegion, m_codeTop = CodeRegion, m_namedTop = NamedRegion;
    private int m_highTop = unchecked((int)HighHeapRegion);

    private readonly ScnOpcodes m_opcodes;
    private readonly IScnHost m_host;
    private readonly ScnContext[] m_slots = new ScnContext[Slots];
    private readonly Dictionary<int, ScnInstruction> m_decoded = new();

    public delegate int OpHandler(ScnVm vm, ScnContext context, ScnInstruction instruction);
    private readonly Dictionary<int, OpHandler> m_handlers = new();

    /// <summary>Instructions a task may run in one frame before it has to yield (DAT_004880C8).</summary>
    public int Budget { get; set; } = 100_000;

    /// <summary>op_0033 / op_0032: yield after every instruction.</summary>
    public bool YieldEveryInstruction { get; set; }

    /// <summary>The task asked to quit the game ("end" with a value, or a window close).</summary>
    public bool QuitRequested { get; private set; }

    /// <summary>How often each opcode ran, for the boot report.</summary>
    public ScnOpCounts OpCounts { get; } = new();

    /// <summary>When set, the time each opcode took in all (Stopwatch ticks), for profiling.</summary>
    public Dictionary<int, long>? OpTimes { get; set; }

    public ScnVm(ScnOpcodes opcodes, IScnHost host)
    {
        m_opcodes = opcodes;
        m_host = host;
        // An engine without op_AA82 (before v2.44: Ayakashibito, Ao no Juuai, Kateinai Choukyou,
        // Vanquish, Tekoire...) has no such switch: its file writes always happen
        FileWritesEnabled = !opcodes.TryGetLayout(0xAA82, out _);
        for (int i = 0; i < Slots; i++)
            m_slots[i] = new ScnContext { Slot = i };
        RegisterCore();
        RegisterNativeCall();
        RegisterWindow();
        RegisterFiles();
        RegisterSystem();
        RegisterSurfaces();
        RegisterEvents();
        RegisterDraw();
        RegisterText();
        RegisterPrintf();
        RegisterPictures();
        RegisterSound();
        RegisterSprites();
        RegisterInput();
        RegisterMusic();
        RegisterMovie();
        RegisterGraphMovie();
        RegisterMisc();
        RegisterLayers();
        RegisterNativeKernels();
        RegisterNativeRoutines();
        RegisterEffects();
        RegisterGdi();
        RegisterMenus();
        RegisterEngine250();
        RegisterEngine234();
        RegisterEngine233();
        RegisterOldEngines();
    }

    public ScnContext Slot(int index) => m_slots[index];

    /// <summary>Adds (or replaces) an opcode outside the core.</summary>
    public void Register(int op, OpHandler handler) => m_handlers[op] = handler;

    // Handlers of the old engines (v2.34, v2.33) where theirs differ from the later ones'
    private readonly Dictionary<int, OpHandler> m_handlers234 = new();

    /// <summary>
    /// The old engines, v2.35 to v2.33 (ONE☆BOKU, Ao no Juuai, Ayakashibito, Cleavage): their own handlers
    /// (Register234), names read up to their first '}', and a frame that ends where a task waits.
    /// v2.37 (Yoyogi Hitozuma Senmon Gakuin) is not one: its operands are v2.47's but for three
    /// opcodes, and its scripts read the clock twice in a row expecting the same millisecond,
    /// which 2.34's rule of a clock read again waiting for the next frame never gives.
    /// </summary>
    public bool OldEngine => EngineVersion < 236;

    /// <summary>A handler for the old engines only (<see cref="OldEngine"/>), in place of the later one.</summary>
    public void Register234(int op, OpHandler handler) => m_handlers234[op] = handler;

    // Handlers of the engines before 2.40 only, for opcodes the later ones have handlers of their
    // own for that the player does not have
    private readonly Dictionary<int, OpHandler> m_handlersBefore240 = new();

    public void RegisterBefore240(int op, OpHandler handler) => m_handlersBefore240[op] = handler;

    /// <summary>Whether this engine version (<see cref="EngineVersion"/>) runs the opcode (tools/ScnTools opcheck).</summary>
    public bool HasHandler(int op) => HandlerFor(op) != null;

    /// <summary>The handler of an opcode for this engine version.</summary>
    private OpHandler? HandlerFor(int op) =>
        OldEngine && m_handlers234.TryGetValue(op, out var old) ? old
            : EngineVersion < 240 && m_handlersBefore240.TryGetValue(op, out var before) ? before
            : m_handlers.GetValueOrDefault(op);

    #region Memory

    /// <summary>The script memory's pages go back to the system (the VM is not used any more).</summary>
    public void Dispose() => m_memory.Dispose();

    // A pointer to script memory for an access of up to 8 bytes
    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    private unsafe byte* At(int address) => m_memory.At((uint)address);

    /// <summary>
    /// The bytes [address, address + length) of script memory, for code that works on them in
    /// place: a block of the heap or a part of one. It must not run past the top of the 4 GB
    /// (<see cref="IsContiguous"/>).
    /// </summary>
    public unsafe Span<byte> Bytes(int address, int length)
    {
        if ((ulong)(uint)address + (ulong)length > (ulong)ScnAddressSpace.Size)
            throw new ArgumentOutOfRangeException(nameof(length), $"{length} bytes at {address:X8} run past the top of script memory");
        return new Span<byte>(m_memory.Block((uint)address, length), length);
    }

    /// <summary>[address, address + length) is one piece of memory: it does not run past the top of the 4 GB.</summary>
    public bool IsContiguous(int address, int length) => m_memory.Contiguous((uint)address, length) >= length;

    /// <summary>
    /// The bytes [address, address + length) to read: in place, or copied into
    /// <paramref name="spare"/> (made larger when it is short) when they are not one piece of
    /// memory or share bytes with [avoid, avoid + avoidLength), a block the reader writes.
    /// </summary>
    public ReadOnlySpan<byte> ReadView(int address, int length, ref byte[]? spare, int avoid = 0, int avoidLength = 0)
    {
        bool apart = avoidLength <= 0 || (long)address + length <= avoid || (long)avoid + avoidLength <= address;
        if (apart && IsContiguous(address, length))
            return Bytes(address, length);
        if (spare == null || spare.Length < length)
            spare = new byte[length];
        var copy = spare.AsSpan(0, length);
        ReadBytes(address, copy);
        return copy;
    }

    /// <summary>The bytes from <paramref name="address"/> that are one piece of memory, at most <paramref name="length"/>.</summary>
    private Span<byte> BytesInPiece(int address, int length) =>
        Bytes(address, (int)m_memory.Contiguous((uint)address, length));

    public unsafe byte ReadByte(int address) => *At(address);

    public unsafe void WriteByte(int address, byte value) => *At(address) = value;

    // Accesses of 2 and 4 bytes at the top of the 4 GB read the guard past it (ScnAddressSpace)

    public unsafe ushort Read16(int address) => Unsafe.ReadUnaligned<ushort>(At(address));

    public unsafe void Write16(int address, int value) => Unsafe.WriteUnaligned(At(address), (ushort)value);

    public unsafe int Read32(int address) => Unsafe.ReadUnaligned<int>(At(address));

    public unsafe void Write32(int address, int value) => Unsafe.WriteUnaligned(At(address), value);

    // Blocks go a piece of memory at a time (to the top of the 4 GB); past the top they go on at
    // address 0, as 32-bit addresses do

    public void WriteBytes(int address, ReadOnlySpan<byte> bytes)
    {
        while (bytes.Length > 0)
        {
            var target = BytesInPiece(address, bytes.Length);
            bytes[..target.Length].CopyTo(target);
            bytes = bytes[target.Length..];
            address += target.Length;
        }
    }

    /// <summary>Copies memory into <paramref name="bytes"/>.</summary>
    public void ReadBytes(int address, Span<byte> bytes)
    {
        while (bytes.Length > 0)
        {
            var source = BytesInPiece(address, bytes.Length);
            source.CopyTo(bytes);
            bytes = bytes[source.Length..];
            address += source.Length;
        }
    }

    public byte[] ReadBytes(int address, int count)
    {
        var bytes = new byte[count];
        ReadBytes(address, bytes);
        return bytes;
    }

    /// <summary>memset.</summary>
    public void FillMemory(int dst, int count, byte value)
    {
        while (count > 0)
        {
            var target = BytesInPiece(dst, count);
            target.Fill(value);
            count -= target.Length;
            dst += target.Length;
        }
    }

    /// <summary>
    /// memmove (rep movsd / movsb on blocks that do not overlap). Overlapping blocks of more than
    /// 1 MB are copied 64 KB at a time from the start, as before.
    /// </summary>
    public void CopyMemory(int dst, int src, int count)
    {
        if (count <= 0)
            return;
        bool overlap = (long)dst < (long)src + count && (long)src < (long)dst + count;
        if (!overlap || count <= 1 << 20)
        {
            MoveMemory(dst, src, count);
            return;
        }
        const int Chunk = 1 << 16;
        for (int done = 0; done < count; done += Chunk)
        {
            int n = Math.Min(Chunk, count - done);
            WriteBytes(dst + done, ReadBytes(src + done, n));
        }
    }

    /// <summary>memmove exactly (as if through a buffer).</summary>
    public unsafe void MoveMemory(int dst, int src, int count)
    {
        if (count <= 0 || dst == src)
            return;
        if (IsContiguous(src, count) && IsContiguous(dst, count))
        {
            byte* from = m_memory.Block((uint)src, count);
            byte* to = m_memory.Block((uint)dst, count);
            Buffer.MemoryCopy(from, to, count, count);
            return;
        }
        // across the top of the 4 GB: through a buffer
        WriteBytes(dst, ReadBytes(src, count));
    }

    /// <summary>A zero-terminated Shift-JIS string.</summary>
    public string ReadString(int address)
    {
        var bytes = new List<byte>();
        for (byte c; (c = ReadByte(address)) != 0 && bytes.Count < 0x10000; address++)
            bytes.Add(c);
        return Encodings.cp932.GetString(bytes.ToArray());
    }

    public int StringLength(int address)
    {
        int n = 0;
        while (ReadByte(address + n) != 0 && n < 0x1000000)
            n++;
        return n;
    }

    public void WriteString(int address, string text)
    {
        var bytes = Encodings.cp932.GetBytes(text);
        WriteBytes(address, bytes);
        WriteByte(address + bytes.Length, 0);
    }

    // The heap (GlobalAlloc / VirtualAlloc of the engine): blocks in use by address with their
    // size, and the free ranges below the top, merged with their neighbours. Free memory is kept
    // zero - pages wholly inside a free range are dropped, the rest cleared - so a block is zero
    // when it is handed out, from a free range or from the top.
    private readonly Dictionary<int, int> m_blocks = new();
    private readonly SortedList<int, int> m_freeRanges = new();

    /// <summary>Bytes of heap in use (for reports).</summary>
    public long HeapInUse { get; private set; }

    /// <summary>Bytes of heap not in use: below the code (and the high heap's), less the blocks in use.</summary>
    public long HeapFree => CodeRegion - HeapRegion + (LargeAddressAware ? HighHeapEnd - HighHeapRegion : 0) - HeapInUse;

    /// <summary>
    /// The game's .exe is large address aware (IMAGE_FILE_LARGE_ADDRESS_AWARE in its PE header),
    /// so its heap may go above 2 GB: told by the .exe in the game folder, else by its copy in the
    /// archives, else by the scheme's "LargeAddressAware" in Formats.Json; false when none tells.
    /// Read when first needed (the heap below the code is full).
    /// </summary>
    public bool LargeAddressAware
    {
        get => m_largeAddressAware ??= ReadLargeAddressAware();
        set => m_largeAddressAware = value;
    }

    private bool? m_largeAddressAware;

    private bool ReadLargeAddressAware()
    {
        if (ExeFileName() is { } exe
            && PeCharacteristics(m_host.ReadLooseFile(exe) ?? m_host.ExecutableCopy(exe)) is { } characteristics)
            return (characteristics & 0x20) != 0;
        return Archives.FormatManager.Instance.GetScheme(Game)?.LargeAddressAware == true;
    }

    /// <summary>The Characteristics of a Windows executable's file header, or null when it is not one.</summary>
    public static int? PeCharacteristics(byte[]? exe) =>
        exe is { Length: > 0x40 } && exe[0] == 'M' && exe[1] == 'Z' && BitConverter.ToInt32(exe, 0x3C) is int pe
        && pe > 0 && pe <= exe.Length - 24 && exe.AsSpan(pe, 4).SequenceEqual("PE\0\0"u8)
            ? BitConverter.ToUInt16(exe, pe + 22)
            : null;

    /// <summary>Zeroed memory (GlobalAlloc / VirtualAlloc); <see cref="Free"/> gives it back.</summary>
    public int Allocate(int bytes) =>
        TryAllocate(bytes) is var at and not 0
            ? at
            : throw new ScnException($"Out of script memory: {HeapInUse >> 20} MB in use, {bytes} bytes asked for", -1, 0, 0);

    /// <summary>
    /// The block (with its size) that <paramref name="address"/> is in, or null (a linear search:
    /// for VirtualQuery and such).
    /// </summary>
    public (int Start, int Size)? BlockAt(int address)
    {
        foreach (var (start, size) in m_blocks)
            if ((uint)(address - start) < (uint)size)
                return (start, size);
        return null;
    }

    /// <summary>The lowest block in use at or above <paramref name="address"/> (a linear search), or null.</summary>
    public int? NextBlock(int address)
    {
        int? next = null;
        foreach (int start in m_blocks.Keys)
            if ((uint)start >= (uint)address && (next == null || (uint)start < (uint)next))
                next = start;
        return next;
    }

    /// <summary>As <see cref="Allocate"/>, but 0 when the heap has no room (VirtualAlloc failing).</summary>
    public int TryAllocate(int bytes)
    {
        if (bytes < 0 || bytes > HighHeapEnd - HighHeapRegion)
            return 0;
        int size = (Math.Max(bytes, 4) + 15) & ~15;
        // The smallest free range it fits in
        int best = -1, bestSize = int.MaxValue;
        for (int i = 0; i < m_freeRanges.Count; i++)
        {
            int length = m_freeRanges.Values[i];
            if (length >= size && length < bestSize)
            {
                best = m_freeRanges.Keys[i];
                bestSize = length;
                if (length == size)
                    break;
            }
        }
        int at;
        if (best >= 0)
        {
            m_freeRanges.Remove(best);
            if (bestSize > size)
                m_freeRanges.Add(best + size, bestSize - size);
            at = best;
        }
        // The heap must not grow into the code of the modules; then the high heap, for a large
        // address aware game
        else if ((long)m_heapTop + size <= CodeRegion)
        {
            at = m_heapTop;
            m_heapTop = at + size;
        }
        else if ((long)(uint)m_highTop + size <= HighHeapEnd && LargeAddressAware)
        {
            at = m_highTop;
            m_highTop = unchecked(at + size);
        }
        else
            return 0;
        m_blocks[at] = size;
        HeapInUse += size;
        return at;
    }

    /// <summary>The address is the start of a block in use.</summary>
    public bool IsBlock(int address) => m_blocks.ContainsKey(address);

    /// <summary>Gives back a block <see cref="Allocate"/> made (GlobalFree); other addresses are ignored.</summary>
    public void Free(int address)
    {
        if (!m_blocks.Remove(address, out int size))
            return;
        HeapInUse -= size;
        int start = address, end = address + size;
        ClearRange(start, end);
        // Merge with the free ranges before and after
        int index = LowerFreeRange(start);
        if (index >= 0 && m_freeRanges.Keys[index] + m_freeRanges.Values[index] == start)
        {
            start = m_freeRanges.Keys[index];
            m_freeRanges.RemoveAt(index);
        }
        if (m_freeRanges.TryGetValue(end, out int after))
        {
            m_freeRanges.Remove(end);
            end += after;
        }
        if (end == m_heapTop)
            m_heapTop = start;      // the top comes down; it stays zero
        else if (end == m_highTop)
            m_highTop = start;
        else
            m_freeRanges.Add(start, end - start);
    }

    /// <summary>The index of the last free range starting before <paramref name="address"/>, or -1.</summary>
    private int LowerFreeRange(int address)
    {
        var keys = m_freeRanges.Keys;
        int lo = 0, hi = keys.Count - 1, found = -1;
        while (lo <= hi)
        {
            int mid = (lo + hi) >> 1;
            if (keys[mid] < address)
            {
                found = mid;
                lo = mid + 1;
            }
            else
                hi = mid - 1;
        }
        return found;
    }

    /// <summary>Zeroes [start, end): whole pages go back to the system, the parts of others are cleared.</summary>
    private void ClearRange(int start, int end) => m_memory.Discard((uint)start, (long)end - start);

    public int AllocateCopy(ReadOnlySpan<byte> data)
    {
        int at = Allocate(data.Length + 1);
        WriteBytes(at, data);
        return at;
    }

    public int GAddress(int index) => GRegion + 4 * index;
    public int BAddress(int index) => BRegion + 4 * index;
    public int AAddress(int index) => ARegion + 4 * index;
    public int SAddress(int index) => SRegion + index;
    public int FAddress(int slot, int index) => FRegion + slot * StackSize * 4 + 4 * index;
    public int StackAddress(int slot, int index) => StackRegion + slot * StackSize * 4 + 4 * index;

    public int GetA(int index) => Read32(AAddress(index));
    public void SetA(int index, int value) => Write32(AAddress(index), value);
    public int GetB(int index) => Read32(BAddress(index));
    public void SetB(int index, int value) => Write32(BAddress(index), value);

    #endregion

    #region Stack

    public void Push(ScnContext c, int value)
    {
        if (c.Sp <= 0)
            throw Error(c, "Not Enough Stack Area");
        c.Sp--;
        Write32(StackAddress(c.Slot, c.Sp), value);
    }

    public int Pop(ScnContext c)
    {
        if (c.Sp >= StackSize)
            throw Error(c, "Not Stack Data");
        return Read32(StackAddress(c.Slot, c.Sp++));
    }

    #endregion

    #region Modules and tasks

    /// <summary>Loads a module file into a slot (op_0001 / 0002); <paramref name="start"/> also runs it as a task.</summary>
    public bool LoadModule(int slot, string file, bool start)
    {
        var code = m_host.ReadFile(file);
        if (code == null)
            return false;
        int at = m_codeTop, size = (code.Length + 0xFFF + 16) & ~0xFFF;
        // A large address aware game's code stops at its high heap (as it ever comes near: 512 MB)
        if ((long)(uint)at + size > HighHeapRegion && LargeAddressAware)
            throw new ScnException($"Out of module memory: {((uint)at - CodeRegion) >> 20} MB of modules loaded, {file} asked for", -1, 0, 0);
        m_codeTop += size;
        WriteBytes(at, code);
        RememberModule(at, file, code);
        var c = m_slots[slot];
        c.CodeBase = c.Base = c.Entry = c.Pc = at;
        c.CodeSize = code.Length;
        c.Loaded = true;
        c.Parent = -1;
        c.Sp = StackSize;
        c.FrameTop = 0;
        c.Flags = start ? 1 : 0;
        TasksChanged();
        // Decoded code of an older module at this address no longer applies
        foreach (var key in m_decoded.Keys.Where(k => k >= at && k < at + code.Length + 16).ToList())
            m_decoded.Remove(key);
        ForgetRoutines();
        return true;
    }

    /// <summary>
    /// A drawing opcode showed a picture: the frame is done. The engine's main loop is not tied
    /// to frames - it pumps window messages and runs every task a little, over and over - so a
    /// frame of the host is as many of those rounds as it takes the scripts to show a picture.
    /// </summary>
    public bool FrameShown { get; set; }

    /// <summary>
    /// Runs rounds of the engine's main loop (every running task until it yields) until the
    /// scripts show a picture or <paramref name="maxRounds"/> have run. False once the game quits.
    /// A task's 0083 text goes on a character a round; text that does not wait for time is
    /// finished before the frame ends - the engine's rounds take no time, so the window never
    /// shows it half drawn (the backlog draws its lines again each frame).
    /// </summary>
    public bool RunFrame(int maxRounds = 20000)
    {
        m_frameNumber++;
        MakePages();
        PumpGraphMovies();
        StepMusicFades();
        // The window is shown at start: all of it waits for its first WM_PAINT
        if (m_window == null)
            InvalidateWindow();
        PumpMessages();
        FrameShown = false;
        m_taskWaited = false;
        m_mousePolledAgain = false;
        FrameRounds = 0;
        SleepRequested = 0;
        for (int round = 0; round < maxRounds && !QuitRequested; round++)
        {
            FrameRounds = round + 1;
            m_textWentOn = false;
            RunRound();
            FireTimers();
            PumpMessages();
            // 2.34 shows its pictures as it goes and takes time only where a task waits (0028, 03BE,
            // the mouse read again): a frame ends there, not at the first picture. The later
            // engines' frame ends at a picture, or where a task read the mouse again (MouseRead)
            if ((OldEngine ? m_taskWaited : FrameShown || m_mousePolledAgain) && !m_textWentOn)
                break;
        }
        return !QuitRequested;
    }

    // Where each task read the mouse (0456 / 0458) in this frame, and in which round
    private readonly Dictionary<(int Slot, int Pc), long> m_mouseReads = new();
    private int m_mouseReadsFrame;
    private bool m_mousePolledAgain;

    /// <summary>
    /// A task read the mouse (0456, 0458). From 2.36 on, one that reads it again at the same place in
    /// a later round of this frame is in a loop that waits for the user (Tsukutori's title: the
    /// buttons' states, the mouse and seven 0034 a turn, nothing drawn while the pointer stands): the
    /// frame ends after that round. The engine (REMPLUS.EXE 0x432710) pumps the window's messages and
    /// sleeps its CPUSleepPM (1 ms unless the .INI or 004B says) after every round and at every 0034
    /// (0x425B10), so such a loop goes round about once a millisecond with the CPU mostly asleep;
    /// here the frame would run all its rounds (20,000, 0.1 s a frame on a PC, 1.8 s on the Switch).
    /// </summary>
    private void MouseRead(ScnContext c)
    {
        if (OldEngine)
            return;
        if (m_mouseReadsFrame != m_frameNumber)
        {
            m_mouseReads.Clear();
            m_mouseReadsFrame = m_frameNumber;
        }
        if (m_mouseReads.TryGetValue((c.Slot, c.Current), out long round) && round != m_rounds)
            m_mousePolledAgain = true;
        m_mouseReads[(c.Slot, c.Current)] = m_rounds;
    }

    /// <summary>
    /// The longest sleep (002A, ms) the scripts asked for in this frame: the engine's thread slept
    /// that long (GameThread waits for it at the game's pace).
    /// </summary>
    public int SleepRequested { get; private set; }

    /// <summary>For diagnostics: rounds of the main loop run in the current frame so far.</summary>
    public int FrameRounds { get; private set; }

    /// <summary>For diagnostics: the task being run now.</summary>
    public ScnContext? CurrentTask { get; private set; }

    /// <summary>
    /// For diagnostics (set from another thread while a frame is slow): instructions run per
    /// slot, code base, offset and opcode.
    /// </summary>
    public volatile Dictionary<(int Slot, int Base, int Offset, int Op), int>? HotSpots;

    /// <summary>One round of the main loop: every running task until it yields.</summary>
    public void RunRound()
    {
        m_rounds++;
        int active = ActiveCount();
        for (int i = 0; i < active && !QuitRequested; i++)
        {
            var c = m_slots[i];
            if ((c.Flags & 2) != 0)
                continue;
            if ((c.Flags & 8) != 0)
            {
                // the task's 0083 text: one step a round, the task goes on when it is done
                StepTaskText(c);
                continue;
            }
            if ((c.Flags & 1) == 0)
                continue;
            if (Run(c) == 3)
                m_taskWaited = true;
        }
    }

    // A task waited in this frame (an opcode gave 3): where a frame of 2.34 ends
    private bool m_taskWaited;

    // Slots up to the last running one (DAT_00488084), kept until a task starts or stops
    private int m_activeCount = -1;

    /// <summary>A task started or stopped: the scheduler counts the running slots again.</summary>
    public void TasksChanged() => m_activeCount = -1;

    private int ActiveCount()
    {
        if (m_activeCount >= 0)
            return m_activeCount;
        int last = -1;
        for (int i = 0; i < Slots; i++)
            if ((m_slots[i].Flags & 1) != 0)
                last = i;
        return m_activeCount = last + 1;
    }

    /// <summary>Runs a task until it yields; returns the code it yielded with (0 frame end, 1 quit).</summary>
    private int Run(ScnContext c)
    {
        CurrentTask = c;
        for (int count = 1; ; count++)
        {
            int at = c.Pc;
            var ins = Decode(c, at);
            c.Current = at;
            c.Pc = at + ins.Length;
            if (HotSpots is { } hot)
            {
                lock (hot)
                    hot[(c.Slot, c.Base, at - c.Base, ins.Op)] = hot.GetValueOrDefault((c.Slot, c.Base, at - c.Base, ins.Op)) + 1;
            }
            OpCounts.Add(ins.Op);
            long started = OpTimes != null ? System.Diagnostics.Stopwatch.GetTimestamp() : 0;
            int result = Execute(c, ins);
            if (OpTimes != null)
                OpTimes[ins.Op] = OpTimes.GetValueOrDefault(ins.Op) + System.Diagnostics.Stopwatch.GetTimestamp() - started;
            // A script error stops the game only once 078B turned the engine's reports on; else the
            // engine's main loop passes over it: the task yields, and goes on at the next instruction
            // the next frame (Oreimo Plus 0x42D9F0: 2 is told only while 0x483058 is set). Danchi
            // Wife's A0704B-2 loads a background its archives lack (bg25d.S25): 04B0 fails, the
            // picture slot stays empty, the scene goes on.
            if (result == 2)
            {
                string detail = m_errorDetail is { } d ? $": {d}" : "";
                m_errorDetail = null;
                if (ScriptErrorReports != 0)
                    throw Error(c, $"Script error in opcode {ins.Op:X4}{detail}");
                ScriptErrorPassed?.Invoke(Error(c, $"Script error in opcode {ins.Op:X4}{detail}").Message);
                return 0;
            }
            if (result != 0)
            {
                if (result == 1)
                    QuitRequested = true;
                return result;
            }
            if ((c.Flags & 1) == 0)
                return 0;
            // 0083 text: the task waits until the main loop has drawn it, a step a round
            if ((c.Flags & 8) != 0)
                return 0;
            if (ins.Op == 0x0034 || YieldEveryInstruction || count >= Budget)
                return 0;
        }
    }

    // What a handler that returned 2 (a script error) found wrong, for the report
    private string? m_errorDetail;

    public ScnException Error(ScnContext c, string message) =>
        new($"{message} (slot {c.Slot}, {c.Current - c.CodeBase:X5} in its module)", c.Slot, c.Current, Read16(c.Current));

    #endregion

    #region Decoding

    public ScnInstruction Decode(ScnContext c, int at)
    {
        if (m_decoded.TryGetValue(at, out var cached))
            return cached;
        int p = at;
        int op = Read16(p);
        p += 2;
        if (!m_opcodes.TryGetLayout(op, out var layout))
            throw new ScnException($"Unknown opcode {op:X4} (slot {c.Slot}, {at - c.Base:X5})", c.Slot, at, op);
        var args = new List<ScnOperand>();
        var raw = new List<int>();
        var targets = new List<int>();
        var caseValues = new List<int>();
        bool cache = true;
        foreach (var item in layout)
        {
            switch (item)
            {
                case "SPRITE234":
                {
                    // The engine reads the flags first and then as many more as they ask for: a
                    // constant decides once, a variable as it is now (and the instruction is
                    // decoded again next time)
                    for (int k = 0; k < 7; k++)
                        args.Add(ReadOperand(ref p));
                    var f = args[2];
                    bool constant = f.Kind == 4 && !f.Relative && !f.AddressOf;
                    cache = constant;
                    int flags = constant ? f.Value : Value(c, f);
                    bool alpha = (flags & 0x60000000) != 0, tint = (flags & 0x20000000) != 0;
                    raw.Add(alpha ? 1 : 0);
                    raw.Add(tint ? 1 : 0);
                    if (alpha)
                        args.Add(ReadOperand(ref p));
                    if (tint)
                        for (int k = 0; k < 3; k++)
                            args.Add(ReadOperand(ref p));
                    break;
                }
                case "GLYPH250":
                {
                    // index, text, then w, h, pixels only for a text: a constant decides once, a
                    // variable as it is now (decoded again next time)
                    args.Add(ReadOperand(ref p));
                    args.Add(ReadOperand(ref p));
                    var t = args[1];
                    bool constant = t.Kind == 4 && !t.Relative && !t.AddressOf;
                    cache = constant;
                    if ((constant ? t.Value : Value(c, t)) != 0)
                        for (int k = 0; k < 3; k++)
                            args.Add(ReadOperand(ref p));
                    break;
                }
                case "V":
                    args.Add(ReadOperand(ref p));
                    break;
                case "N2V":
                {
                    int count = Read16(p);
                    p += 2;
                    raw.Add(count);
                    for (int i = 0; i < count; i++)
                        args.Add(ReadOperand(ref p, declaration: op is 0x03CE or 0x03CF));
                    break;
                }
                case "SW":
                {
                    // u32 end of the table (relative), index, targets up to the end
                    int end = Read32(p);
                    p += 4;
                    raw.Add(end);
                    args.Add(ReadOperand(ref p));
                    while (p - c.Base < end && targets.Count < 0x10000)
                        targets.Add(ReadOperand(ref p).Value);
                    break;
                }
                case "CASE":
                {
                    // u32 address of the index operand, u32 target, values, FF, u32 next case
                    int target = Read32(p + 4);
                    p += 8;
                    while (ReadByte(p) != 0xFF)
                        caseValues.Add(ReadOperand(ref p).Value);
                    p++;
                    raw.Add(target);
                    raw.Add(Read32(p));
                    p += 4;
                    break;
                }
                case "VARGS":
                    while (ReadByte(p) != 0xFF)
                        args.Add(ReadOperand(ref p));
                    p++;
                    break;
                case "M1V":
                {
                    // Operands up to the first -1 (the handler reads values until it gets -1;
                    // the scripts end the list with a constant)
                    while (true)
                    {
                        var o = ReadOperand(ref p);
                        args.Add(o);
                        if (o.Kind == 4 && !o.Relative && !o.AddressOf && o.Value == -1 || args.Count >= 0x100)
                            break;
                    }
                    break;
                }
                default:
                {
                    int n = int.Parse(item.AsSpan(1));
                    raw.Add(n switch { 1 => ReadByte(p), 2 => Read16(p), 4 => Read32(p), _ => 0 });
                    p += n;
                    break;
                }
            }
        }
        var ins = new ScnInstruction(op, at, p - at, args.ToArray(), raw.ToArray(), targets.ToArray(), caseValues.ToArray())
        {
            Handler = HandlerFor(op),
        };
        if (cache)
            m_decoded[at] = ins;
        return ins;
    }

    /// <param name="declaration">A name of 03CE / 03CF's, read to its 0.</param>
    private ScnOperand ReadOperand(ref int p, bool declaration = false)
    {
        int at = p;
        byte type = ReadByte(p++);
        bool addressOf = (type & 0x40) != 0;
        bool relative = (type & 0x80) != 0;
        byte kind = (byte)(addressOf ? type & 0x3F : type & 0x7F);
        switch (kind)
        {
            case >= 2 and <= 15 when kind is not 4 and not 5:
            {
                int index = Read16(p);
                p += 2;
                return new ScnOperand(kind, relative, addressOf, index, null);
            }
            case 4 or 5:
            {
                int value = Read32(p);
                p += 4;
                return new ScnOperand(kind, relative, addressOf, value, null);
            }
            case 0x10:
            {
                // The value of a string operand is its address
                int start = p;
                while (ReadByte(p) != 0)
                    p++;
                p++;
                return new ScnOperand(kind, relative, addressOf, start, null);
            }
            case 0x11:
            {
                bool integer = ReadByte(p) == 0x2E;
                if (integer)
                    p++;
                int start = p;
                while (ReadByte(p) != 0)
                    p++;
                string text = Encodings.cp932.GetString(ReadBytes(start, p - start));
                p++;
                // Value 1 marks the "." form, whose result is the expression's value
                return new ScnOperand(kind, relative, addressOf, integer ? 1 : 0, text);
            }
            case 0x12 or 0x13:
            {
                // A name up to its 0 or a '}' (Oreimo 0x401610, which GetVar reads names with);
                // 03CE / 03CF read their names to the 0 (Oreimo FUN_0041D0D0, the same in Hitozuma
                // Gui's v2.45, whose START declares the local "{ret_flag}"). 2.34 (aoj.EXE
                // 0x40D635) goes on to the 0 for every name and names it up to the first '}'
                // ("{ret_flag}" is "{ret_flag")
                bool whole = declaration && !OldEngine;
                int start = p;
                while (ReadByte(p) != 0 && (whole || ReadByte(p) != (byte)'}'))
                    p++;
                string name = Encodings.cp932.GetString(ReadBytes(start, p - start));
                if (OldEngine)
                    while (ReadByte(p) != 0)
                        p++;
                p++;
                return new ScnOperand(kind, relative, addressOf, 0, name);
            }
            default:
                throw new ScnException($"Operand type {type:X2} at {at:X} is not supported", -1, at, 0);
        }
    }

    #endregion

    #region Operands (GETV / SETV / GETADR of the executable)

    /// <summary>Address of a variable operand (FUN_00414CA0).</summary>
    public int AddressOf(ScnContext c, in ScnOperand o)
    {
        return (o.Kind & 0x3E) switch
        {
            2 => GAddress(o.Value),
            4 => c.Base + o.Value,
            6 => SAddress(o.Value),
            8 => StackAddress(c.Slot, c.Sp + o.Value),
            10 => AAddress(o.Value),
            12 => FAddress(c.Slot, o.Value),
            14 => BAddress(o.Value),
            0x12 => NamedAddress(c, o.Text!),
            _ => throw Error(c, $"Script Error (GetVarAdr): operand type {o.Kind:X2}"),
        };
    }

    /// <summary>Value of an operand (FUN_00414E30).</summary>
    public int Value(ScnContext c, in ScnOperand o)
    {
        if (o.AddressOf)
            return AddressOf(c, o);
        int rel = o.Relative ? c.Base : 0;
        switch (o.Kind)
        {
            case 4: return o.Value + rel;
            case 5: return Read32(o.Value + rel);
            case 6: return ReadByte(SAddress(o.Value)) + rel;
            case 7: return ReadByte(ReadByte(SAddress(o.Value)) + rel);
            case 0x10: return o.Value;
            case 0x11: return Calculate(c, o.Text!, o.Value == 1);
            case 0x12: return Read32(NamedAddress(c, o.Text!)) + rel;
            case 0x13: return Read32(Read32(NamedAddress(c, o.Text!)) + rel);
        }
        // AddressOf looks at the kind without its dereference bit
        int value = Read32(AddressOf(c, o));
        return (o.Kind & 1) == 0 ? value + rel : Read32(value + rel);
    }

    /// <summary>Stores a value into an operand (FUN_004148E0).</summary>
    public void Store(ScnContext c, in ScnOperand o, int value)
    {
        int rel = o.Relative ? c.Base : 0;
        switch (o.Kind)
        {
            case 4 or 0x10 or 0x11:
                return;     // constants take nothing
            case 5:
                Write32(o.Value + rel, value);
                return;
            case 6:
                WriteByte(SAddress(o.Value), (byte)(value & 1));
                return;
            case 7:
                WriteByte(ReadByte(SAddress(o.Value)) + rel, (byte)(value & 1));
                return;
            case 0x12:
                Write32(NamedAddress(c, o.Text!), value);
                return;
            case 0x13:
                Write32(Read32(NamedAddress(c, o.Text!)) + rel, value);
                return;
        }
        int address = AddressOf(c, o);
        if ((o.Kind & 1) == 0)
            Write32(address, value);
        else
            Write32(Read32(address) + rel, value);
    }

    #endregion
}
