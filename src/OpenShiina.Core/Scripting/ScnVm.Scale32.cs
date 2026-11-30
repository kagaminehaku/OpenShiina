// Oreimo START 78380, written out: scales a rectangle of a 32-bit picture into another with
// positions in 1/16 pixels by area averaging (the MMX path of the scripts' zoom and pan). Every
// destination pixel is the weighted sum of the source pixels its rectangle covers.
//
// The x86 code first makes a table per destination row and per destination column (24-byte
// entries in the scripts' work buffers): flags (0x80 a partly covered first source pixel, 0x40 a
// partly covered last one; columns may add 0x20, which only picks a copy of the same loop),
// the number of whole source pixels in between, and the weights of the two partial ones. A
// weight is x * K / S with K = 0x5ADC for rows and 0x5ADD for columns, S the source size: the
// division is a multiplication by a rounded reciprocal of the low 32 bits of x * K. Then for
// each destination pixel, with wy and wx the weights of a source row and column:
//   w = pmaddwd([wy, wy], [wx, wx]) >>> 21 (signed 16-bit words, 0-2047)
//   channel = (sum of byte * w, in 16 bits) >> 8; byte 3 = FF when all source pixels have FF.
// One quirk is kept: the loop is picked once per destination row (by its row entry and first
// column); rows other than 0xC0 with up to one whole source row then take the general loop
// (0x79160), which for the partly covered source rows takes the first column's pixel from a
// register (the previous pixel's last column, mm2 / mm4) and leaves it out of the FF test -
// for every destination pixel of the row but the first.
// The tables are made here with the same integer steps; the sums are the same modulo 65536 in
// any order, so the pixels come out byte for byte (SCNBOOT_VERIFY_NATIVE compares them).
//
// Can Fes! START 73A40 is the same code but for three "add dl,dl" the first-column copy of the
// general loop (0x20) lacks: its test of the partly covered last source pixel looks at 0x80,
// which a 0x20 entry always has. So every destination row taking that loop adds the first
// column's last source pixel even when the entry has no 0x40, with the weight its table entry
// does not hold then: whatever the work buffer had there (a pair of dwords, one for channels 0
// and 2, one for 1 and 3). This build writes its tables into the work buffers as the x86 code
// does and reads that pair after (lastAlways).
//
// Oshikake! Entremets START 69420 is Can Fes!'s code without its copy of the general loop for a
// first column of 0x80 (no 0x20; Oreimo 0x78FB0): such rows take the general loop from their
// first pixel, so that pixel's shared first column comes from mm2 (the partly covered first
// source row) and mm4 (the last one) as earlier rows left them (carryShared): at the start the
// whole-row and whole-column weight pairs; after a row of the general loop the last source
// pixel it read there (unpacked to words); after a row of the 0xC0 loops the last pixel of its
// last source row times its weight (mm2) and that weight (mm4).

namespace OpenShiina.Scripting;

public sealed partial class ScnVm
{
    private readonly record struct ScaleEntry(int Flags, int Count, uint First, uint Last);

    /// <summary>The reciprocal division of the x86 code: low32(x * K) / S, rounded as it rounds.</summary>
    private readonly struct ScaleDivider
    {
        private readonly uint m_k, m_multiplier;
        private readonly int m_shift, m_bias;

        public ScaleDivider(uint s, uint k)
        {
            m_k = k;
            m_shift = 31 - System.Numerics.BitOperations.LeadingZeroCount(s);
            if (s == 1u << m_shift)
            {
                m_bias = -1;
                return;
            }
            ulong dividend = (ulong)(1u << m_shift) << 32;
            ulong q = dividend / s, r = dividend % s;
            m_bias = r <= s >> 1 ? 1 : 0;
            m_multiplier = (uint)q + (uint)(m_bias ^ 1);
        }

        public uint Divide(uint x)
        {
            uint t = x * m_k;
            if (m_bias >= 0)
            {
                uint biased = t + (uint)m_bias;
                t = biased < t ? m_multiplier : (uint)((ulong)biased * m_multiplier >> 32);
            }
            return t >> m_shift;
        }
    }

    /// <summary>
    /// The table of one axis (0x78380-0x78748 for rows, 0x78748-0x78AA9 for columns) into
    /// <paramref name="table"/>; false when the x86 code would not end (no destination pixel, or a
    /// destination pixel smaller than a source pixel: the routine only scales down).
    /// </summary>
    private static bool ScaleTable(uint s, uint d, uint sourceStart, uint destinationStart, uint destinationEnd, uint k, bool columns,
                                   List<ScaleEntry> table)
    {
        table.Clear();
        var divider = new ScaleDivider(s, k);
        uint esi = (sourceStart & 15) * d >> 4;
        uint lead = (0 - destinationStart) & 15;
        uint n = ((d - lead) >> 4) + (lead != 0 ? 1u : 0);
        if (n == 0 || n > 0x10000)
            return false;
        table.EnsureCapacity((int)n + 1);
        bool first = lead != 0;
        for (uint i = 0; i < n; i++)
        {
            uint count = 0, flags = 0, eax = 0, ebx, wFirst = 0, wLast = 0;
            if (first)
            {
                first = false;
                ebx = lead * s >> 4;
                eax = (16 - (sourceStart & 15)) * d >> 4;
                if (ebx < eax)
                    goto Last;
                if (ebx == eax)
                {
                    if (esi == 0)
                        goto SubtractOnce;
                    if (columns)
                        flags |= 0x20;
                    ebx = 0;
                    goto First;
                }
                if (esi == 0)
                    goto SubtractOnce;
                if (ebx >= d)
                    goto Generic;
                ebx -= eax;
                eax = d - esi;
                if (columns)
                    flags |= 0x20;
                goto First;
            }
            ebx = s;
        Generic:
            if (esi == 0)
                goto Whole;
            ebx = ebx + esi - d;
            eax = d - esi;
        First:
            wFirst = divider.Divide(eax);
            flags |= 0x80;
            esi = 0;
        Whole:
            while (ebx >= d)
            {
                ebx -= d;
                count++;
            }
            goto AfterWhole;
        SubtractOnce:
            do
            {
                ebx -= d;
                count++;
            }
            while (ebx >= d);
        AfterWhole:
            if (ebx == 0)
                goto Store;
        Last:
            wLast = divider.Divide(ebx);
            flags |= 0x40;
            esi += ebx;
        Store:
            // Upscaling makes the unsigned steps above wrap (the x86 code then runs away)
            if (count > (s >> 4) + 2)
                return false;
            table.Add(new ScaleEntry((int)flags, (int)count, wFirst, wLast));
        }
        uint end = destinationEnd & 15;
        if (end != 0)
        {
            uint count = 0, flags = 0, wFirst = 0, wLast = 0;
            uint ebx = end * s >> 4;
            if (esi != 0)
            {
                uint eax = d - esi;
                if (eax >= ebx)
                {
                    eax = ebx;
                    ebx = 0;
                }
                else
                    ebx -= eax;
                wFirst = divider.Divide(eax);
                flags |= 0x80;
            }
            while (ebx >= d)
            {
                ebx -= d;
                count++;
            }
            if (ebx != 0)
            {
                wLast = divider.Divide(ebx);
                flags |= 0x40;
            }
            if (count > (s >> 4) + 2)
                return false;
            table.Add(new ScaleEntry((int)flags, (int)count, wFirst, wLast));
        }
        return true;
    }

    /// <summary>pmaddwd of two [w, w] pairs, >>> 21 (packssdw cannot saturate 0-2047).</summary>
    [System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.AggressiveInlining)]
    private static uint ScaleWeight(uint a, uint b)
    {
        int d = (short)a * (short)b + (short)(a >> 16) * (short)(b >> 16);
        return (uint)d >> 21;
    }

    /// <summary>
    /// START 78380 written out (see the top of the file). Positions are in 1/16 pixels: the
    /// destination rectangle (left, top, right, bottom) and the source one. False when the
    /// x86 code would not end (it only scales down).
    /// </summary>
    public bool Scale32(int dst, int dstPitch, int dl, int dt, int dr, int db, int src, int srcPitch, int sl, int st, int sr, int sb) =>
        Scale32(dst, dstPitch, dl, dt, dr, db, src, srcPitch, sl, st, sr, sb, 0, 0, lastAlways: false);

    /// <summary>
    /// Scale32, with the tables also written to <paramref name="columnTable"/> and
    /// <paramref name="rowTable"/> (the scripts' work buffers) when they are given, and
    /// <paramref name="lastAlways"/> for Can Fes!'s build, with <paramref name="carryShared"/> for
    /// Oshikake! Entremets' (see the top of the file).
    /// </summary>
    public bool Scale32(int dst, int dstPitch, int dl, int dt, int dr, int db, int src, int srcPitch, int sl, int st, int sr, int sb,
                        int columnTable, int rowTable, bool lastAlways, bool carryShared = false)
    {
        uint dw = (uint)(dr - dl), dh = (uint)(db - dt), sw = (uint)(sr - sl), sh = (uint)(sb - st);
        if (dw == 0 || dh == 0 || sw == 0 || sh == 0)
            return true;
        // The tables and work arrays are kept from call to call (only the interpreter's thread
        // calls this; a zoomed scene made new ones every frame)
        var rows = m_scale32Rows;
        var cols = m_scale32Columns;
        if (!ScaleTable(sh, dh, (uint)st, (uint)dt, (uint)db, 0x5ADC, columns: false, rows)
            || !ScaleTable(sw, dw, (uint)sl, (uint)dl, (uint)dr, 0x5ADD, columns: true, cols))
            return false;
        if (columnTable != 0)
            WriteScaleTable(columnTable, cols);
        if (rowTable != 0)
            WriteScaleTable(rowTable, rows);
        // Can Fes!'s build: the first column's last source pixel with the work buffer's weights
        (uint Lo, uint Hi)? firstLast = null;
        if (lastAlways && cols.Count > 0 && (cols[0].Flags & 0x60) == 0x20)
            firstLast = ((uint)Read32(columnTable + 16), (uint)Read32(columnTable + 20));
        var divRows = new ScaleDivider(sh, 0x5ADC);
        var divCols = new ScaleDivider(sw, 0x5ADD);
        uint fullRow = divRows.Divide(dh), fullCol = divCols.Divide(dw);

        // The source pixels of each destination column: from colFrom (the partial first one
        // when 0x80), whole ones in [colA, colB), the partial last one at colB when 0x40
        int nc = cols.Count;
        var colFrom = Scratch(ref m_scale32ColFrom, nc);
        var colA = Scratch(ref m_scale32ColA, nc);
        var colB = Scratch(ref m_scale32ColB, nc);
        int x = 0, width = 0;
        for (int c = 0; c < nc; c++)
        {
            var e = cols[c];
            colFrom[c] = x;
            colA[c] = x + ((e.Flags & 0x80) != 0 ? 1 : 0);
            colB[c] = colA[c] + e.Count;
            width = Math.Max(width, colB[c] + ((e.Flags & 0x40) != 0 ? 1 : 0));
            x += e.Count + ((e.Flags & 0x80) != 0 ? 1 : 0);
        }
        if (firstLast != null)
            width = Math.Max(width, colB[0] + 1);

        int srcX = src + (int)((uint)st >> 4) * srcPitch + (int)((uint)sl >> 4) * 4;
        int dstRow = dst + (int)((uint)dt >> 4) * dstPitch + (int)((uint)dl >> 4) * 4;
        int bytes = width * 4;
        var colWx = Scratch(ref m_scale32ColWx, nc * 2);
        var colShape = Scratch(ref m_scale32ColShape, nc * 4);
        for (int c = 0; c < nc; c++)
        {
            colWx[2 * c] = cols[c].First;
            colWx[2 * c + 1] = cols[c].Last;
            colShape[4 * c] = colFrom[c];
            colShape[4 * c + 1] = colA[c];
            colShape[4 * c + 2] = colB[c];
            colShape[4 * c + 3] = cols[c].Flags & 0xC0;
        }
        // The first source row of every destination row (the rows are shared out between threads)
        int nr = rows.Count;
        var rowY = Scratch(ref m_scale32RowY, nr + 1);
        rowY[0] = 0;
        for (int r = 0; r < nr; r++)
            rowY[r + 1] = rowY[r] + rows[r].Count + ((rows[r].Flags & 0x80) != 0 ? 1 : 0);
        // (the work is the source's pixels as much as the destination's: a save's thumbnail of a
        // whole screen, few pixels made from many, went to the CPU at 23-41 ms on the Switch)
        // Entremets' build: the first column's shared source pixel from the registers (see the top)
        var carried = carryShared && nc > 0 && (cols[0].Flags & 0xA0) == 0x80
            ? CarriedShared(rows, rowY, cols, colFrom, colB, srcX, srcPitch, fullRow, fullCol, lastAlways) : null;
        var timing = ChooseGpu("scale32", Math.Max((long)nr * nc, (long)width * rowY[nr]));
        if (timing.Gpu && firstLast == null && carried == null)
        {
            if (ScaleOnGpu(Accelerator!, 0, rows, rowY, cols, colFrom, width, srcX, srcPitch, dstRow, dstPitch, fullRow, fullCol))
            {
                GpuDone("scale32", timing);
                return true;
            }
            timing = GpuFailed("scale32");
        }
        // (the source's rows and the destination's apart: the rows read where they are as the
        // destination is written, AddRowsDirect; else each row's sums made before it is written)
        bool direct = srcPitch > 0 && dstPitch > 0 && Apart(srcX, (long)rowY[nr] * srcPitch + bytes, dstRow, (long)nr * dstPitch);
        void RunRows(int from, int to)
        {
            // The thread's buffers, kept from call to call while the sizes stay (a zoomed scene
            // scales the same rectangles every frame: new ones were megabytes a call to collect)
            if (t_scaleBuffers is not { } buffers || !buffers.Fits(bytes, width, nc))
                t_scaleBuffers = buffers = new ScaleBuffers(bytes, width, nc);
            // The whole source rows of a destination row: sums per channel (16 bits, as the MMX
            // sums wrap) and the AND of their bytes (byte 3 tells whether every one is opaque)
            var sum = buffers.Sum;
            var and = buffers.And;
            var first = buffers.First;
            var whole = buffers.Whole;
            var last = buffers.Last;
            for (int r = from; r < to; r++)
            {
                var e = rows[r];
                bool hasFirst = (e.Flags & 0x80) != 0, hasLast = (e.Flags & 0x40) != 0;
                int p = rowY[r];
                // (the general loop's register copy of the shared first column: see the top)
                bool ownLoop = e.Flags == 0xC0 && e.Count <= 1;
                (ScaleWords First, ScaleWords Last)? shared = ownLoop || carried == null ? null : carried[r];
                if (direct)
                {
                    // the rows read where they are as the destination row is written (apart)
                    var firstBytes = hasFirst ? Bytes(srcX + p++ * srcPitch, bytes) : default;
                    if (e.Count > 0)
                    {
                        Array.Clear(sum);
                        Array.Fill(and, (byte)0xFF);
                        for (int k = 0; k < e.Count; k++)
                            AddRow(Bytes(srcX + p++ * srcPitch, bytes), sum, and);
                    }
                    var lastBytes = hasLast ? Bytes(srcX + p * srcPitch, bytes) : default;
                    ScaleRow.AddRowsDirect(firstBytes, e.First, e.Count > 0 ? sum : null, and, fullRow, lastBytes, e.Last, fullCol, colWx, colShape,
                                           skipShared: !ownLoop, ownLoop ? null : firstLast, shared?.First, shared?.Last,
                                           Bytes(dstRow + r * dstPitch, nc * 4), nc);
                    continue;
                }
                // the source rows are read in place, then the destination row written
                if (hasFirst)
                    first.Set(Bytes(srcX + p++ * srcPitch, bytes));
                if (e.Count > 0)
                {
                    Array.Clear(sum);
                    Array.Fill(and, (byte)0xFF);
                    for (int k = 0; k < e.Count; k++)
                        AddRow(Bytes(srcX + p++ * srcPitch, bytes), sum, and);
                    whole.Set(sum, and);
                }
                if (hasLast)
                    last.Set(Bytes(srcX + p * srcPitch, bytes));
                ScaleRow.AddRows(hasFirst ? first : null, e.First, e.Count > 0 ? whole : null, fullRow, hasLast ? last : null, e.Last, fullCol,
                                 colWx, colShape, skipShared: !ownLoop, ownLoop ? null : firstLast, shared?.First, shared?.Last,
                                 Bytes(dstRow + r * dstPitch, nc * 4), nc);
            }
        }
        // Rows are independent: they run on several cores (the result does not depend on it)
        ParallelRows.For(nr, (long)nr * nc, RunRows);
        GpuDone("scale32", timing);
        return true;
    }

    /// <summary>Four 16-bit words as the two lane pairs of ScaleRow (words 0 and 2, words 1 and 3).</summary>
    private readonly record struct ScaleWords(ulong Lo, ulong Hi)
    {
        public static ScaleWords Pair(uint dword) =>
            new((dword & 0xFFFF) * 0x100000001UL, (dword >> 16) * 0x100000001UL);

        public static ScaleWords Pixel(ReadOnlySpan<byte> p, uint w = 1) =>
            new((p[0] * w & 0xFFFF) | (ulong)(p[2] * w & 0xFFFF) << 32, (p[1] * w & 0xFFFF) | (ulong)(p[3] * w & 0xFFFF) << 32);
    }

    /// <summary>
    /// mm2 and mm4 as each row of Entremets' build finds them (the registers its general loop takes
    /// the first column's shared source pixel from), worked out row by row (see the top of the file).
    /// </summary>
    private (ScaleWords First, ScaleWords Last)[] CarriedShared(List<ScaleEntry> rows, int[] rowY, List<ScaleEntry> cols, int[] colFrom,
                                                               int[] colB, int srcX, int srcPitch, uint fullRow, uint fullCol, bool lastAlways)
    {
        var carried = new (ScaleWords, ScaleWords)[rows.Count];
        ScaleWords mm2 = ScaleWords.Pair(fullRow), mm4 = ScaleWords.Pair(fullCol);
        ReadOnlySpan<byte> PixelAt(int row, int x) => Bytes(srcX + row * srcPitch + x * 4, 4);
        for (int r = 0; r < rows.Count; r++)
        {
            carried[r] = (mm2, mm4);
            var e = rows[r];
            int p = rowY[r];
            if (e.Flags == 0xC0 && e.Count <= 1)
            {
                // the 0xC0 loops: the last pixel of the last source row times its weight, and that weight
                for (int c = cols.Count - 1; c >= 0; c--)
                {
                    var col = cols[c];
                    int x;
                    uint w;
                    if ((col.Flags & 0x40) != 0)
                        (x, w) = (colB[c], ScaleWeight(col.Last, e.Last));
                    else if (col.Count > 0)
                        (x, w) = (colB[c] - 1, ScaleWeight(fullCol, e.Last));
                    else if ((col.Flags & 0x80) != 0)
                        (x, w) = (colFrom[c], ScaleWeight(col.First, e.Last));
                    else
                        continue;
                    mm2 = ScaleWords.Pixel(PixelAt(p + 1 + e.Count, x), w);
                    mm4 = ScaleWords.Pair(w * 0x10001);
                    break;
                }
                continue;
            }
            // the general loop: the last source pixel it read past a column's whole ones (the
            // first column's copy of 0x20 always reads one)
            for (int c = cols.Count - 1; c >= 0; c--)
            {
                if ((cols[c].Flags & 0x40) == 0 && !(c == 0 && lastAlways && (cols[0].Flags & 0x20) != 0))
                    continue;
                if ((e.Flags & 0x80) != 0)
                    mm2 = ScaleWords.Pixel(PixelAt(p, colB[c]));
                if ((e.Flags & 0x40) != 0)
                    mm4 = ScaleWords.Pixel(PixelAt(p + ((e.Flags & 0x80) != 0 ? 1 : 0) + e.Count, colB[c]));
                break;
            }
        }
        return carried;
    }

    /// <summary>
    /// A table as the x86 code leaves it in a work buffer: 24 bytes an entry, the flags and the
    /// count, then each weight twice when its flag is set (the x86 code leaves the others as
    /// they were).
    /// </summary>
    private void WriteScaleTable(int at, List<ScaleEntry> table)
    {
        foreach (var e in table)
        {
            Write32(at, e.Flags);
            Write32(at + 4, e.Count);
            if ((e.Flags & 0x80) != 0)
            {
                Write32(at + 8, (int)e.First);
                Write32(at + 12, (int)e.First);
            }
            if ((e.Flags & 0x40) != 0)
            {
                Write32(at + 16, (int)e.Last);
                Write32(at + 20, (int)e.Last);
            }
            at += 24;
        }
    }

    /// <summary>The number of table entries of an axis from its destination start and end (1/16 pixels).</summary>
    internal static int ScaleEntryCount(int start, int end)
    {
        uint d = (uint)(end - start), lead = (0 - (uint)start) & 15;
        return (int)Math.Min(((d - lead) >> 4) + (lead != 0 ? 1u : 0) + (((uint)end & 15) != 0 ? 1u : 0), 0x10002);
    }

    [ThreadStatic]
    private static ScaleBuffers? t_scaleBuffers;

    private readonly List<ScaleEntry> m_scale32Rows = new(), m_scale32Columns = new();
    private int[] m_scale32ColFrom = [], m_scale32ColA = [], m_scale32ColB = [], m_scale32ColShape = [], m_scale32RowY = [];
    private uint[] m_scale32ColWx = [];

    /// <summary>An array of at least <paramref name="length"/> kept in <paramref name="array"/> (its content left as it was).</summary>
    private static T[] Scratch<T>(ref T[] array, int length)
    {
        if (array.Length < length)
            array = new T[Math.Max(length, array.Length * 2)];
        return array;
    }

    /// <summary>The buffers of a band of scale32 rows (each row overwrites or clears what it uses).</summary>
    private sealed class ScaleBuffers(int bytes, int width, int columns)
    {
        public readonly byte[] And = new byte[bytes];
        public readonly ushort[] Sum = new ushort[bytes];
        public readonly ScaleRow First = new(width), Whole = new(width), Last = new(width);

        public bool Fits(int b, int w, int c) => b == bytes && w == width && c == columns;
    }

    /// <summary>
    /// One kind of source row of a destination row (the partial first row, the sum of the whole
    /// rows, the partial last row) as prefix sums over x: channels 0 and 2 in one 64-bit word,
    /// 1 and 3 in the other (32-bit lanes, values kept modulo 65536), and a count of the pixels
    /// that are not opaque.
    /// </summary>
    private sealed class ScaleRow(int width)
    {
        private const ulong Lanes = 0x0000FFFF0000FFFF;
        private readonly ulong[] m_lo = new ulong[width + 1], m_hi = new ulong[width + 1];
        private readonly int[] m_clear = new int[width + 1];

        public void Set(ReadOnlySpan<byte> row)
        {
            ulong lo = 0, hi = 0;
            int clear = 0;
            for (int x = 0, i = 0; x < m_lo.Length - 1; x++, i += 4)
            {
                lo += row[i] | (ulong)row[i + 2] << 32;
                hi += row[i + 1] | (ulong)row[i + 3] << 32;
                clear += row[i + 3] == 0xFF ? 0 : 1;
                m_lo[x + 1] = lo;
                m_hi[x + 1] = hi;
                m_clear[x + 1] = clear;
            }
        }

        public void Set(ushort[] sum, byte[] and)
        {
            ulong lo = 0, hi = 0;
            int clear = 0;
            for (int x = 0, i = 0; x < m_lo.Length - 1; x++, i += 4)
            {
                lo += sum[i] | (ulong)sum[i + 2] << 32;
                hi += sum[i + 1] | (ulong)sum[i + 3] << 32;
                clear += and[i + 3] == 0xFF ? 0 : 1;
                m_lo[x + 1] = lo;
                m_hi[x + 1] = hi;
                m_clear[x + 1] = clear;
            }
        }

        /// <summary>
        /// A destination row in one pass over its columns: what AddTo adds for the partial first
        /// source row (wFirst), the whole ones (wWhole) and the partial last one (wLast), the kinds
        /// the row has (null: not), in that order and each kept to 16 bits a lane, then the pixels
        /// written (AddTo three times and the output loop gave the same bytes, going over the
        /// columns four times). skipShared, firstLast and the shared words as AddTo takes them
        /// (the whole rows with skipShared false and no shared words).
        /// </summary>
        public static void AddRows(ScaleRow? first, uint wFirst, ScaleRow? whole, uint wWhole, ScaleRow? last, uint wLast, uint fullCol,
                                   uint[] colWx, int[] shape, bool skipShared, (uint Lo, uint Hi)? firstLast,
                                   ScaleWords? sharedFirst, ScaleWords? sharedLast, Span<byte> output, int columns)
        {
            uint fullFirst = ScaleWeight(fullCol, wFirst), fullWhole = ScaleWeight(fullCol, wWhole), fullLast = ScaleWeight(fullCol, wLast);
            for (int c = 0; c < columns; c++)
            {
                int f = shape[4 * c], a = shape[4 * c + 1], b = shape[4 * c + 2], flags = shape[4 * c + 3];
                uint cFirst = colWx[2 * c], cLast = colWx[2 * c + 1];
                ulong l = 0, h = 0;
                int nonOpaque = 0;
                if (first != null)
                    first.Part(c, f, a, b, flags, cFirst, cLast, wFirst, fullFirst, skipShared, firstLast, sharedFirst, ref l, ref h, ref nonOpaque);
                if (whole != null)
                    whole.Part(c, f, a, b, flags, cFirst, cLast, wWhole, fullWhole, false, firstLast, null, ref l, ref h, ref nonOpaque);
                if (last != null)
                    last.Part(c, f, a, b, flags, cFirst, cLast, wLast, fullLast, skipShared, firstLast, sharedLast, ref l, ref h, ref nonOpaque);
                output[c * 4] = (byte)(l >> 8);
                output[c * 4 + 1] = (byte)(h >> 8);
                output[c * 4 + 2] = (byte)(l >> 40);
                output[c * 4 + 3] = nonOpaque == 0 ? (byte)0xFF : (byte)(h >> 40);
            }
        }

        /// <summary>
        /// AddRows from the rows themselves, no prefix sums: the partial rows' bytes (empty: not),
        /// the whole rows' 16-bit sums and AND (null: none). A column takes a few source pixels at
        /// the scales the scripts use, so adding them is cheaper than making the sums of a whole
        /// row and taking differences; the sums are the same (each kept to 16 bits a lane). Only
        /// when the destination shares no bytes with the source (the rows read as it is written).
        /// </summary>
        public static void AddRowsDirect(ReadOnlySpan<byte> first, uint wFirst, ushort[]? sum, byte[]? and, uint wWhole, ReadOnlySpan<byte> last, uint wLast,
                                         uint fullCol, uint[] colWx, int[] shape, bool skipShared, (uint Lo, uint Hi)? firstLast,
                                         ScaleWords? sharedFirst, ScaleWords? sharedLast, Span<byte> output, int columns)
        {
            uint fullFirst = ScaleWeight(fullCol, wFirst), fullWhole = ScaleWeight(fullCol, wWhole), fullLast = ScaleWeight(fullCol, wLast);
            for (int c = 0; c < columns; c++)
            {
                int f = shape[4 * c], a = shape[4 * c + 1], b = shape[4 * c + 2], flags = shape[4 * c + 3];
                uint cFirst = colWx[2 * c], cLast = colWx[2 * c + 1];
                ulong l = 0, h = 0;
                int nonOpaque = 0;
                if (!first.IsEmpty)
                    PartBytes(first, c, f, a, b, flags, cFirst, cLast, wFirst, fullFirst, skipShared, firstLast, sharedFirst, ref l, ref h, ref nonOpaque);
                if (sum != null)
                    PartSums(sum, and!, c, a, b, flags, cFirst, cLast, wWhole, fullWhole, firstLast, ref l, ref h, ref nonOpaque);
                if (!last.IsEmpty)
                    PartBytes(last, c, f, a, b, flags, cFirst, cLast, wLast, fullLast, skipShared, firstLast, sharedLast, ref l, ref h, ref nonOpaque);
                output[c * 4] = (byte)(l >> 8);
                output[c * 4 + 1] = (byte)(h >> 8);
                output[c * 4 + 2] = (byte)(l >> 40);
                output[c * 4 + 3] = nonOpaque == 0 ? (byte)0xFF : (byte)(h >> 40);
            }
        }

        /// <summary>
        /// Part from a source row's bytes: pixel x's channels 0 and 2, 1 and 3 as lanes, each pixel
        /// read as one dword without a bounds check (x is below the width the prefix sums had, the
        /// row's bytes / 4).
        /// </summary>
        [System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.AggressiveInlining)]
        private static void PartBytes(ReadOnlySpan<byte> row, int c, int f, int a, int b, int flags, uint cFirst, uint cLast, uint wy, uint wWhole,
                                      bool skipShared, (uint Lo, uint Hi)? firstLast, ScaleWords? shared0, ref ulong l, ref ulong h, ref int nonOpaque)
        {
            ref byte at = ref System.Runtime.InteropServices.MemoryMarshal.GetReference(row);
            if ((flags & 0x80) != 0)
            {
                uint w = ScaleWeight(cFirst, wy);
                if (c == 0 && shared0 is { } s)
                {
                    l += s.Lo * w;
                    h += s.Hi * w;
                }
                else
                {
                    uint px = Pixel(ref at, f);
                    l += Low(px) * w;
                    h += High(px) * w;
                    if (!(skipShared && c > 0) && px < 0xFF000000)
                        nonOpaque++;
                }
            }
            if (b > a)
            {
                ulong sl = 0, sh = 0;
                for (int x = a; x < b; x++)
                {
                    uint px = Pixel(ref at, x);
                    sl += Low(px);
                    sh += High(px);
                    if (px < 0xFF000000)
                        nonOpaque++;
                }
                l += (sl & Lanes) * wWhole;
                h += (sh & Lanes) * wWhole;
            }
            if ((flags & 0x40) != 0)
            {
                uint w = ScaleWeight(cLast, wy);
                uint px = Pixel(ref at, b);
                l += Low(px) * w;
                h += High(px) * w;
                if (px < 0xFF000000)
                    nonOpaque++;
            }
            if (c == 0 && firstLast is { } extra)
            {
                uint px = Pixel(ref at, b);
                l += Low(px) * ScaleWeight(extra.Lo, wy);
                h += High(px) * ScaleWeight(extra.Hi, wy);
                if (px < 0xFF000000)
                    nonOpaque++;
            }
            l &= Lanes;
            h &= Lanes;
        }

        [System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.AggressiveInlining)]
        private static uint Pixel(ref byte row, int x) =>
            System.Runtime.CompilerServices.Unsafe.ReadUnaligned<uint>(ref System.Runtime.CompilerServices.Unsafe.Add(ref row, 4 * x));

        /// <summary>A pixel's channels 0 and 2 as 32-bit lanes.</summary>
        [System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.AggressiveInlining)]
        private static ulong Low(uint px) => (px & 0xFF) | (ulong)(px & 0xFF0000) << 16;

        /// <summary>A pixel's channels 1 and 3 as 32-bit lanes.</summary>
        [System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.AggressiveInlining)]
        private static ulong High(uint px) => ((px >> 8) & 0xFF) | (ulong)(px >> 24) << 32;
        /// <summary>Part from the whole rows' 16-bit sums and AND (Set(sum, and)'s values, the first pixel never shared).</summary>
        [System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.AggressiveInlining)]
        private static void PartSums(ushort[] sum, byte[] and, int c, int a, int b, int flags, uint cFirst, uint cLast, uint wy, uint wWhole,
                                     (uint Lo, uint Hi)? firstLast, ref ulong l, ref ulong h, ref int nonOpaque)
        {
            int f = a - ((flags & 0x80) != 0 ? 1 : 0);
            if ((flags & 0x80) != 0)
            {
                uint w = ScaleWeight(cFirst, wy);
                int i = 4 * f;
                l += (sum[i] | (ulong)sum[i + 2] << 32) * w;
                h += (sum[i + 1] | (ulong)sum[i + 3] << 32) * w;
                if (and[i + 3] != 0xFF)
                    nonOpaque++;
            }
            if (b > a)
            {
                ulong sl = 0, sh = 0;
                for (int i = 4 * a, end = 4 * b; i < end; i += 4)
                {
                    sl += sum[i] | (ulong)sum[i + 2] << 32;
                    sh += sum[i + 1] | (ulong)sum[i + 3] << 32;
                    if (and[i + 3] != 0xFF)
                        nonOpaque++;
                }
                l += (sl & Lanes) * wWhole;
                h += (sh & Lanes) * wWhole;
            }
            if ((flags & 0x40) != 0)
            {
                uint w = ScaleWeight(cLast, wy);
                int i = 4 * b;
                l += (sum[i] | (ulong)sum[i + 2] << 32) * w;
                h += (sum[i + 1] | (ulong)sum[i + 3] << 32) * w;
                if (and[i + 3] != 0xFF)
                    nonOpaque++;
            }
            if (c == 0 && firstLast is { } extra)
            {
                int i = 4 * b;
                l += (sum[i] | (ulong)sum[i + 2] << 32) * ScaleWeight(extra.Lo, wy);
                h += (sum[i + 1] | (ulong)sum[i + 3] << 32) * ScaleWeight(extra.Hi, wy);
                if (and[i + 3] != 0xFF)
                    nonOpaque++;
            }
            l &= Lanes;
            h &= Lanes;
        }

        /// <summary>One column's part of this row (AddTo's body for column c).</summary>
        [System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.AggressiveInlining)]
        private void Part(int c, int f, int a, int b, int flags, uint cFirst, uint cLast, uint wy, uint wWhole, bool skipShared,
                          (uint Lo, uint Hi)? firstLast, ScaleWords? shared0, ref ulong l, ref ulong h, ref int nonOpaque)
        {
            ulong[] lo = m_lo, hi = m_hi;
            int[] cl = m_clear;
            if ((flags & 0x80) != 0)
            {
                uint w = ScaleWeight(cFirst, wy);
                if (c == 0 && shared0 is { } s)
                {
                    l += s.Lo * w;
                    h += s.Hi * w;
                }
                else
                {
                    l += (lo[f + 1] - lo[f]) * w;
                    h += (hi[f + 1] - hi[f]) * w;
                    if (!(skipShared && c > 0))
                        nonOpaque += cl[f + 1] - cl[f];
                }
            }
            if (b > a)
            {
                l += ((lo[b] - lo[a]) & Lanes) * wWhole;
                h += ((hi[b] - hi[a]) & Lanes) * wWhole;
                nonOpaque += cl[b] - cl[a];
            }
            if ((flags & 0x40) != 0)
            {
                uint w = ScaleWeight(cLast, wy);
                l += (lo[b + 1] - lo[b]) * w;
                h += (hi[b + 1] - hi[b]) * w;
                nonOpaque += cl[b + 1] - cl[b];
            }
            if (c == 0 && firstLast is { } extra)
            {
                l += (lo[b + 1] - lo[b]) * ScaleWeight(extra.Lo, wy);
                h += (hi[b + 1] - hi[b]) * ScaleWeight(extra.Hi, wy);
                nonOpaque += cl[b + 1] - cl[b];
            }
            l &= Lanes;
            h &= Lanes;
        }
    }

    /// <summary>Adds a row of bytes to 16-bit sums (wrapping) and ANDs it into a mask, with SIMD.</summary>
    private static void AddRow(ReadOnlySpan<byte> row, ushort[] sum, byte[] and)
    {
        int i = 0;
        int n = System.Numerics.Vector<byte>.Count;
        if (System.Numerics.Vector.IsHardwareAccelerated)
        {
            for (; i + n <= row.Length; i += n)
            {
                var v = new System.Numerics.Vector<byte>(row[i..]);
                System.Numerics.Vector.Widen(v, out var lo, out var hi);
                (new System.Numerics.Vector<ushort>(sum, i) + lo).CopyTo(sum, i);
                (new System.Numerics.Vector<ushort>(sum, i + n / 2) + hi).CopyTo(sum, i + n / 2);
                (new System.Numerics.Vector<byte>(and, i) & v).CopyTo(and, i);
            }
        }
        for (; i < row.Length; i++)
        {
            sum[i] += row[i];
            and[i] &= row[i];
        }
    }
}
