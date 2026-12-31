// C# Scripting/ScnVm.Scale32.cs: Oreimo START 78380, written out: scales a rectangle of a 32-bit
// picture into another with positions in 1/16 pixels by area averaging (the MMX path of the
// scripts' zoom and pan). Every destination pixel is the weighted sum of the source pixels its
// rectangle covers.
//
// The x86 code first makes a table per destination row and per destination column (24-byte
// entries in the scripts' work buffers): flags (0x80 a partly covered first source pixel, 0x40 a
// partly covered last one; columns may add 0x20, which only picks a copy of the same loop), the
// number of whole source pixels in between, and the weights of the two partial ones. A weight is
// x * K / S with K = 0x5ADC for rows and 0x5ADD for columns, S the source size: the division is a
// multiplication by a rounded reciprocal of the low 32 bits of x * K (ScaleDivider). Then for each
// destination pixel, with wy and wx the weights of a source row and column:
//   w = pmaddwd([wy, wy], [wx, wx]) >>> 21 (signed 16-bit words, 0-2047)
//   channel = (sum of byte * w, in 16 bits) >> 8; byte 3 = FF when all source pixels have FF.
// One quirk is kept: the loop is picked once per destination row (by its row entry and first
// column); rows other than 0xC0 with up to one whole source row then take the general loop
// (0x79160), which for the partly covered source rows takes the first column's pixel from a
// register (the previous pixel's last column, mm2 / mm4) and leaves it out of the FF test - for
// every destination pixel of the row but the first.
// The tables are made here with the same integer steps; the sums are the same modulo 65536 in
// any order, so the pixels come out byte for byte.
//
// Can Fes! START 73A40 is the same code but for three "add dl,dl" the first-column copy of the
// general loop (0x20) lacks: its test of the partly covered last source pixel looks at 0x80,
// which a 0x20 entry always has. So every destination row taking that loop adds the first
// column's last source pixel even when the entry has no 0x40, with the weight its table entry does
// not hold then: whatever the work buffer had there (a pair of dwords, one for channels 0 and 2,
// one for 1 and 3). This build writes its tables into the work buffers as the x86 code does and
// reads that pair after (lastAlways).
//
// Oshikake! Entremets START 69420 is Can Fes!'s code without its copy of the general loop for a
// first column of 0x80 (no 0x20; Oreimo 0x78FB0): such rows take the general loop from their
// first pixel, so that pixel's shared first column comes from mm2 (the partly covered first
// source row) and mm4 (the last one) as earlier rows left them (carryShared): at the start the
// whole-row and whole-column weight pairs; after a row of the general loop the last source pixel
// it read there (unpacked to words); after a row of the 0xC0 loops the last pixel of its last
// source row times its weight (mm2) and that weight (mm4).
#include "scripting/ScnVm.h"
#include "scripting/ParallelRows.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <optional>

#include "scripting/ScaleDivider.h"
#include "scripting/VectorRows.h"

namespace openshiina::scripting {

namespace {

/// The table of one axis (0x78380-0x78748 for rows, 0x78748-0x78AA9 for columns) into table;
/// false when the x86 code would not end (no destination pixel, or a destination pixel smaller
/// than a source pixel: the routine only scales down).
bool ScaleTable(uint32_t s, uint32_t d, uint32_t sourceStart, uint32_t destinationStart, uint32_t destinationEnd, uint32_t k, bool columns,
                std::vector<ScaleEntry>& table)
{
    table.clear();
    ScaleDivider divider(s, k);
    uint32_t esi = (sourceStart & 15) * d >> 4;
    uint32_t lead = (0 - destinationStart) & 15;
    uint32_t n = ((d - lead) >> 4) + (lead != 0 ? 1u : 0);
    if (n == 0 || n > 0x10000)
        return false;
    table.reserve(size_t(n) + 1);
    bool first = lead != 0;
    for (uint32_t i = 0; i < n; i++)
    {
        uint32_t count = 0, flags = 0, eax = 0, ebx = 0, wFirst = 0, wLast = 0;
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
        table.push_back({int(flags), int(count), wFirst, wLast});
    }
    uint32_t end = destinationEnd & 15;
    if (end != 0)
    {
        uint32_t count = 0, flags = 0, wFirst = 0, wLast = 0;
        uint32_t ebx = end * s >> 4;
        if (esi != 0)
        {
            uint32_t eax = d - esi;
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
        table.push_back({int(flags), int(count), wFirst, wLast});
    }
    return true;
}

/// pmaddwd of two [w, w] pairs, >>> 21 (packssdw cannot saturate 0-2047).
uint32_t ScaleWeight(uint32_t a, uint32_t b)
{
    int d = int16_t(a) * int16_t(b) + int16_t(a >> 16) * int16_t(b >> 16);
    return uint32_t(d) >> 21;
}

/// One column's part of one kind of source row (the C# player's ScaleRow.PartBytes / PartSums): px(x,
/// lo, hi) gives source pixel x's lanes and whether it is not opaque. Each kind kept to 16 bits a lane.
template <typename Pixel>
inline void ScalePart(Pixel px, size_t c, int f, int a, int b, int flags, uint32_t cFirst, uint32_t cLast, uint32_t wy, uint32_t wWhole, bool skipShared,
                      const std::optional<std::pair<uint32_t, uint32_t>>& firstLast, const std::optional<std::pair<uint64_t, uint64_t>>& shared0,
                      uint64_t& l, uint64_t& h, int& nonOpaque)
{
    constexpr uint64_t Lanes = 0x0000FFFF0000FFFFull;
    uint64_t pl, ph;
    if ((flags & 0x80) != 0)
    {
        uint32_t w = ScaleWeight(cFirst, wy);
        if (c == 0 && shared0)
        {
            l += shared0->first * w;
            h += shared0->second * w;
        }
        else
        {
            int clear = px(f, pl, ph);
            l += pl * w;
            h += ph * w;
            if (!(skipShared && c > 0))
                nonOpaque += clear;
        }
    }
    if (b > a)
    {
        uint64_t sl = 0, sh = 0;
        for (int x = a; x < b; x++)
        {
            nonOpaque += px(x, pl, ph);
            sl += pl;
            sh += ph;
        }
        l += (sl & Lanes) * wWhole;
        h += (sh & Lanes) * wWhole;
    }
    if ((flags & 0x40) != 0)
    {
        uint32_t w = ScaleWeight(cLast, wy);
        nonOpaque += px(b, pl, ph);
        l += pl * w;
        h += ph * w;
    }
    if (c == 0 && firstLast)
    {
        nonOpaque += px(b, pl, ph);
        l += pl * ScaleWeight(firstLast->first, wy);
        h += ph * ScaleWeight(firstLast->second, wy);
    }
    l &= Lanes;
    h &= Lanes;
}

/// A destination row in one pass over its columns, from the source rows themselves (the C# player's
/// ScaleRow.AddRowsDirect): the partial first and last rows' bytes (null: none), the whole rows' 16-bit
/// sums and AND (null: none), in that order, then the pixels written. The same sums as the parts
/// below; only when the destination shares no bytes with the source (the rows read as it is written).
void ScaleRowDirect(const uint8_t* first, uint32_t wFirst, const uint16_t* sum, const uint8_t* and_, uint32_t wWhole, const uint8_t* last, uint32_t wLast,
                    uint32_t fullCol, const std::vector<uint32_t>& colWx, const std::vector<int>& shape, bool skipShared,
                    const std::optional<std::pair<uint32_t, uint32_t>>& firstLast, const std::optional<std::pair<uint64_t, uint64_t>>& sharedFirst,
                    const std::optional<std::pair<uint64_t, uint64_t>>& sharedLast, uint8_t* output, size_t columns)
{
    auto bytesOf = [](const uint8_t* row) {
        return [row](int x, uint64_t& lo, uint64_t& hi) {
            uint32_t p;
            std::memcpy(&p, row + 4 * size_t(x), 4);
            lo = (p & 0xFF) | uint64_t(p & 0xFF0000) << 16;
            hi = ((p >> 8) & 0xFF) | uint64_t(p >> 24) << 32;
            return p < 0xFF000000u ? 1 : 0;
        };
    };
    auto sums = [sum, and_](int x, uint64_t& lo, uint64_t& hi) {
        size_t i = size_t(x) * 4;
        lo = sum[i] | uint64_t(sum[i + 2]) << 32;
        hi = sum[i + 1] | uint64_t(sum[i + 3]) << 32;
        return and_[i + 3] == 0xFF ? 0 : 1;
    };
    uint32_t fullFirst = ScaleWeight(fullCol, wFirst), fullWhole = ScaleWeight(fullCol, wWhole), fullLast = ScaleWeight(fullCol, wLast);
    std::optional<std::pair<uint64_t, uint64_t>> none;
    for (size_t c = 0; c < columns; c++)
    {
        int f = shape[4 * c], a = shape[4 * c + 1], b = shape[4 * c + 2], flags = shape[4 * c + 3];
        uint32_t cFirst = colWx[2 * c], cLast = colWx[2 * c + 1];
        uint64_t l = 0, h = 0;
        int nonOpaque = 0;
        if (first)
            ScalePart(bytesOf(first), c, f, a, b, flags, cFirst, cLast, wFirst, fullFirst, skipShared, firstLast, sharedFirst, l, h, nonOpaque);
        if (sum)
            ScalePart(sums, c, f, a, b, flags, cFirst, cLast, wWhole, fullWhole, false, firstLast, none, l, h, nonOpaque);
        if (last)
            ScalePart(bytesOf(last), c, f, a, b, flags, cFirst, cLast, wLast, fullLast, skipShared, firstLast, sharedLast, l, h, nonOpaque);
        output[c * 4] = uint8_t(l >> 8);
        output[c * 4 + 1] = uint8_t(h >> 8);
        output[c * 4 + 2] = uint8_t(l >> 40);
        output[c * 4 + 3] = nonOpaque == 0 ? uint8_t(0xFF) : uint8_t(h >> 40);
    }
}

/// One kind of source row of a destination row (the partial first row, the sum of the whole rows,
/// the partial last row) as each destination column's parts of it: its first source pixel, the sum
/// of its whole ones and its last one, channels 0 and 2 in one 64-bit word, 1 and 3 in the other
/// (32-bit lanes; the whole sum kept modulo 65536 a lane), with counts of the pixels that are not
/// opaque. The columns' pixels follow each other (a column's last pixel is the next one's first),
/// so a row is read once.
class ScaleRow
{
public:
    static constexpr uint64_t Lanes = 0x0000FFFF0000FFFFull;

    struct Part
    {
        uint64_t FirstLo = 0, FirstHi = 0, WholeLo = 0, WholeHi = 0, LastLo = 0, LastHi = 0;
        int FirstClear = 0, WholeClear = 0, LastClear = 0;
    };

    void Resize(size_t columns, int width)
    {
        m_parts.resize(columns);
        m_width = width;
    }

    /// A source row of bytes.
    void Set(const uint8_t* row, const std::vector<int>& shape)
    {
        Fill(shape, [row](int x, uint64_t& lo, uint64_t& hi) {
            const uint8_t* p = row + 4 * x;
            lo = p[0] | uint64_t(p[2]) << 32;
            hi = p[1] | uint64_t(p[3]) << 32;
            return p[3] == 0xFF ? 0 : 1;
        });
    }

    /// The whole source rows: their 16-bit sums and the AND of their bytes.
    void Set(const std::vector<uint16_t>& sum, const std::vector<uint8_t>& and_, const std::vector<int>& shape)
    {
        Fill(shape, [&sum, &and_](int x, uint64_t& lo, uint64_t& hi) {
            size_t i = size_t(x) * 4;
            lo = sum[i] | uint64_t(sum[i + 2]) << 32;
            hi = sum[i + 1] | uint64_t(sum[i + 3]) << 32;
            return and_[i + 3] == 0xFF ? 0 : 1;
        });
    }

    /// Every destination column's parts of this row, each times its weight with the row weight
    /// wy, into accLo / accHi (mod 65536 a lane); counts the pixels that are not opaque. With
    /// skipShared the shared first column of every column but the first is left out of the count
    /// (the general loop's register copy). With firstLast the first column also gets its last
    /// source pixel with those weights (Can Fes!'s build, without 0x40). With shared0 the first
    /// column's shared first pixel is those lanes instead, left out of the count (Entremets' build:
    /// a register as an earlier row left it).
    void AddTo(uint32_t wy, uint32_t fullCol, const std::vector<uint32_t>& colWx, const std::vector<int>& shape, std::vector<uint64_t>& accLo,
               std::vector<uint64_t>& accHi, std::vector<int>& clear, bool skipShared, const std::optional<std::pair<uint32_t, uint32_t>>& firstLast,
               const std::optional<std::pair<uint64_t, uint64_t>>& shared0 = std::nullopt) const
    {
        uint32_t wWhole = ScaleWeight(fullCol, wy);
        for (size_t c = 0, n = accLo.size(); c < n; c++)
        {
            const Part& p = m_parts[c];
            int a = shape[4 * c + 1], b = shape[4 * c + 2], flags = shape[4 * c + 3];
            uint64_t l = accLo[c], h = accHi[c];
            int nonOpaque = 0;
            if ((flags & 0x80) != 0)
            {
                uint32_t w = ScaleWeight(colWx[2 * c], wy);
                if (c == 0 && shared0)
                {
                    l += shared0->first * w;
                    h += shared0->second * w;
                }
                else
                {
                    l += p.FirstLo * w;
                    h += p.FirstHi * w;
                    if (!(skipShared && c > 0))
                        nonOpaque += p.FirstClear;
                }
            }
            if (b > a)
            {
                l += (p.WholeLo & Lanes) * wWhole;
                h += (p.WholeHi & Lanes) * wWhole;
                nonOpaque += p.WholeClear;
            }
            if ((flags & 0x40) != 0)
            {
                uint32_t w = ScaleWeight(colWx[2 * c + 1], wy);
                l += p.LastLo * w;
                h += p.LastHi * w;
                nonOpaque += p.LastClear;
            }
            if (c == 0 && firstLast)
            {
                l += p.LastLo * ScaleWeight(firstLast->first, wy);
                h += p.LastHi * ScaleWeight(firstLast->second, wy);
                nonOpaque += p.LastClear;
            }
            accLo[c] = l & Lanes;
            accHi[c] = h & Lanes;
            clear[c] += nonOpaque;
        }
    }

private:
    /// pixel(x, lo, hi) gives source pixel x's lanes and whether it is not opaque.
    template <typename Pixel>
    void Fill(const std::vector<int>& shape, Pixel pixel)
    {
        for (size_t c = 0, n = m_parts.size(); c < n; c++)
        {
            int f = shape[4 * c], a = shape[4 * c + 1], b = shape[4 * c + 2];
            Part& p = m_parts[c];
            p.FirstClear = f < m_width ? pixel(f, p.FirstLo, p.FirstHi) : 0;
            uint64_t lo = 0, hi = 0;
            int nonOpaque = 0;
            for (int x = a; x < b; x++)
            {
                uint64_t pl, ph;
                nonOpaque += pixel(x, pl, ph);
                lo += pl;
                hi += ph;
            }
            p.WholeLo = lo;
            p.WholeHi = hi;
            p.WholeClear = nonOpaque;
            if (b < m_width)
                p.LastClear = pixel(b, p.LastLo, p.LastHi);
            else
            {
                p.LastLo = p.LastHi = 0;
                p.LastClear = 0;
            }
        }
    }

    std::vector<Part> m_parts;
    int m_width = 0;
};
/// Adds a row of bytes to 16-bit sums (wrapping) and ANDs it into a mask.
void AddRow(const uint8_t* row, size_t length, std::vector<uint16_t>& sum, std::vector<uint8_t>& and_)
{
    VectorRows::SumRow(Simd::Best(), row, int(length), sum.data(), and_.data());
}

/// The tables, kept from call to call (a zoomed scene scales the same rectangles every frame).
struct Scale32Work
{
    std::vector<ScaleEntry> Rows, Columns;
    std::vector<int> ColShape, RowY;
    std::vector<uint32_t> ColWx;
    // The vectors' column weights (ScaleVectorRow): for each row weight the rows have, every column's
    // first and last weights spread to four words; each row's table for its first and last row, and
    // the whole rows'
    std::vector<std::vector<uint64_t>> Weights;
    std::vector<uint32_t> WeightOf;
    std::vector<int> RowFirstTable, RowLastTable;
    int WholeTable = 0;
};

/// The columns from 1 on of a destination row of ScaleRowDirect as vectors (VectorRows::ScaleColumns):
/// the same sums; the fourth byte 0xFF where every source pixel counted is opaque, as there. Column 0
/// keeps ScaleRowDirect (Can Fes!'s and Entremets' quirks are its alone).
struct ScaleVectorRow
{
    std::vector<uint16_t> FirstLanes, LastLanes, FirstPrefix, SumPrefix, LastPrefix;

    /// first / sum / last: the kinds of source rows there are (null: none), each with its column
    /// weights (Scale32Work::Weights) and whole weight.
    void Run(Simd::Level level, const uint8_t* first, const uint64_t* firstWeights, uint16_t firstWhole, const uint16_t* sum, const uint8_t* and_,
             const uint64_t* sumWeights, uint16_t sumWhole, const uint8_t* last, const uint64_t* lastWeights, uint16_t lastWhole,
             const std::vector<int>& shape, bool skipShared, int width, uint8_t* output, size_t nc)
    {
        int bytes = width * 4;
        VectorRows::ScaleKind kinds[3];
        int count = 0;
        // every kind's pixels opaque, or none (the fourth byte then needs no pixel read)
        bool allOpaque = true, noneOpaque = true;
        auto kindOf = [&](const uint16_t* lanes, std::vector<uint16_t>& prefix, const uint64_t* weights, uint16_t whole) {
            prefix.resize(size_t(bytes) + 4);
            VectorRows::ScalePrefix(lanes, width, prefix.data());
            kinds[count++] = {lanes, prefix.data(), weights, whole};
        };
        auto widen = [&](const uint8_t* row, std::vector<uint16_t>& lanes) {
            lanes.resize(size_t(bytes) + 4);
            int alpha = VectorRows::WidenBytes(level, row, bytes, lanes.data());
            allOpaque &= (alpha & VectorRows::AllOpaque) != 0;
            noneOpaque &= (alpha & VectorRows::NoneOpaque) != 0;
        };
        if (first)
        {
            widen(first, FirstLanes);
            kindOf(FirstLanes.data(), FirstPrefix, firstWeights, firstWhole);
        }
        if (sum)
        {
            bool all = true, any = false;
            for (int i = 3; i < bytes; i += 4)
            {
                all &= and_[i] == 0xFF;
                any |= and_[i] == 0xFF;
            }
            allOpaque &= all;
            noneOpaque &= !any;
            kindOf(sum, SumPrefix, sumWeights, sumWhole);
        }
        if (last)
        {
            widen(last, LastLanes);
            kindOf(LastLanes.data(), LastPrefix, lastWeights, lastWhole);
        }
        VectorRows::ScaleColumns(level, 1, int(nc), shape.data(), kinds, count, output);
        // the fourth byte: 0xFF where no source pixel counted is clear
        if (allOpaque)
        {
            for (size_t c = 1; c < nc; c++)
                output[c * 4 + 3] = 0xFF;
            return;
        }
        if (noneOpaque)
        {
            // every pixel counted is clear: 0xFF only where a column counts none
            bool partly = first || last;
            for (size_t c = 1; c < nc; c++)
            {
                int a = shape[4 * c + 1], b = shape[4 * c + 2], flags = shape[4 * c + 3];
                bool some = b > a || (flags & 0x40) != 0;
                bool counted = (sum && (some || (flags & 0x80) != 0)) || (partly && (some || ((flags & 0x80) != 0 && !skipShared)));
                if (!counted)
                    output[c * 4 + 3] = 0xFF;
            }
            return;
        }
        auto clearBytes = [](const uint8_t* row) { return [row](int x) { return row[4 * x + 3] != 0xFF ? 1 : 0; }; };
        auto clearAnd = [and_](int x) { return and_[4 * x + 3] != 0xFF ? 1 : 0; };
        for (size_t c = 1; c < nc; c++)
        {
            int f = shape[4 * c], a = shape[4 * c + 1], b = shape[4 * c + 2], flags = shape[4 * c + 3];
            int nonOpaque = 0;
            auto add = [&](auto clear, bool skip) {
                if ((flags & 0x80) != 0 && !skip)
                    nonOpaque += clear(f);
                for (int x = a; x < b; x++)
                    nonOpaque += clear(x);
                if ((flags & 0x40) != 0)
                    nonOpaque += clear(b);
            };
            if (first)
                add(clearBytes(first), skipShared);
            if (sum)
                add(clearAnd, false);
            if (last)
                add(clearBytes(last), skipShared);
            if (nonOpaque == 0)
                output[c * 4 + 3] = 0xFF;
        }
    }
};

/// The buffers of one thread's rows.
struct Scale32Rows
{
    ScaleVectorRow Vectors;
    std::vector<uint16_t> Sum;
    std::vector<uint8_t> And;
    ScaleRow First, Whole, Last;
    std::vector<uint64_t> AccLo, AccHi;
    std::vector<int> Clear;
};

thread_local Scale32Work t_scale32;
thread_local Scale32Rows t_scale32Rows;

/// A table as the x86 code leaves it in a work buffer: 24 bytes an entry, the flags and the count,
/// then each weight twice when its flag is set (the x86 code leaves the others as they were).
void WriteScaleTable(ScnVm& vm, int at, const std::vector<ScaleEntry>& table)
{
    for (const auto& e : table)
    {
        vm.Write32(at, e.Flags);
        vm.Write32(at + 4, e.Count);
        if ((e.Flags & 0x80) != 0)
        {
            vm.Write32(at + 8, int(e.First));
            vm.Write32(at + 12, int(e.First));
        }
        if ((e.Flags & 0x40) != 0)
        {
            vm.Write32(at + 16, int(e.Last));
            vm.Write32(at + 20, int(e.Last));
        }
        at += 24;
    }
}

} // namespace

int ScnVm::ScaleEntryCount(int start, int end)
{
    uint32_t d = uint32_t(end - start), lead = (0 - uint32_t(start)) & 15;
    return int(std::min<uint32_t>(((d - lead) >> 4) + (lead != 0 ? 1u : 0) + ((uint32_t(end) & 15) != 0 ? 1u : 0), 0x10002));
}

bool ScnVm::Scale32(int dst, int dstPitch, int dl, int dt, int dr, int db, int src, int srcPitch, int sl, int st, int sr, int sb, int columnTable,
                    int rowTable, bool lastAlways, bool carryShared)
{
    uint32_t dw = uint32_t(dr - dl), dh = uint32_t(db - dt), sw = uint32_t(sr - sl), sh = uint32_t(sb - st);
    if (dw == 0 || dh == 0 || sw == 0 || sh == 0)
        return true;
    auto& work = t_scale32;
    auto& rows = work.Rows;
    auto& cols = work.Columns;
    if (!ScaleTable(sh, dh, uint32_t(st), uint32_t(dt), uint32_t(db), 0x5ADC, false, rows)
        || !ScaleTable(sw, dw, uint32_t(sl), uint32_t(dl), uint32_t(dr), 0x5ADD, true, cols))
        return false;
    if (columnTable != 0)
        WriteScaleTable(*this, columnTable, cols);
    if (rowTable != 0)
        WriteScaleTable(*this, rowTable, rows);
    // Can Fes!'s build: the first column's last source pixel with the work buffer's weights
    std::optional<std::pair<uint32_t, uint32_t>> firstLast;
    if (lastAlways && !cols.empty() && (cols[0].Flags & 0x60) == 0x20)
        firstLast = std::pair(uint32_t(Read32(columnTable + 16)), uint32_t(Read32(columnTable + 20)));
    ScaleDivider divRows(sh, 0x5ADC), divCols(sw, 0x5ADD);
    uint32_t fullRow = divRows.Divide(dh), fullCol = divCols.Divide(dw);

    // The source pixels of each destination column: from colFrom (the partial first one when
    // 0x80), whole ones in [colA, colB), the partial last one at colB when 0x40
    size_t nc = cols.size();
    work.ColShape.resize(nc * 4);
    work.ColWx.resize(nc * 2);
    int x = 0, width = 0;
    for (size_t c = 0; c < nc; c++)
    {
        const auto& e = cols[c];
        int colA = x + ((e.Flags & 0x80) != 0 ? 1 : 0), colB = colA + e.Count;
        work.ColShape[4 * c] = x;
        work.ColShape[4 * c + 1] = colA;
        work.ColShape[4 * c + 2] = colB;
        work.ColShape[4 * c + 3] = e.Flags & 0xC0;
        work.ColWx[2 * c] = e.First;
        work.ColWx[2 * c + 1] = e.Last;
        width = std::max(width, colB + ((e.Flags & 0x40) != 0 ? 1 : 0));
        x += e.Count + ((e.Flags & 0x80) != 0 ? 1 : 0);
    }
    if (firstLast)
        width = std::max(width, work.ColShape[2] + 1);

    int srcX = src + int(uint32_t(st) >> 4) * srcPitch + int(uint32_t(sl) >> 4) * 4;
    int dstRow = dst + int(uint32_t(dt) >> 4) * dstPitch + int(uint32_t(dl) >> 4) * 4;
    int bytes = width * 4;
    // The first source row of every destination row
    size_t nr = rows.size();
    work.RowY.resize(nr + 1);
    work.RowY[0] = 0;
    for (size_t r = 0; r < nr; r++)
        work.RowY[r + 1] = work.RowY[r] + rows[r].Count + ((rows[r].Flags & 0x80) != 0 ? 1 : 0);

    // Entremets' build: the first column's shared source pixel from mm2 / mm4 as each row finds them
    // (see the top), worked out row by row: four 16-bit words as lanes (words 0 and 2, 1 and 3)
    using Words = std::pair<uint64_t, uint64_t>;
    std::vector<std::pair<Words, Words>> carried;
    if (carryShared && nc > 0 && (cols[0].Flags & 0xA0) == 0x80)
    {
        auto pair = [](uint32_t dword) { return Words((dword & 0xFFFF) * 0x100000001ull, (dword >> 16) * 0x100000001ull); };
        auto pixel = [this, srcX, srcPitch](int row, int at, uint32_t w) {
            const uint8_t* p = Bytes(srcX + row * srcPitch + at * 4, 4);
            return Words((p[0] * w & 0xFFFF) | uint64_t(p[2] * w & 0xFFFF) << 32, (p[1] * w & 0xFFFF) | uint64_t(p[3] * w & 0xFFFF) << 32);
        };
        Words mm2 = pair(fullRow), mm4 = pair(fullCol);
        carried.resize(nr);
        for (size_t r = 0; r < nr; r++)
        {
            carried[r] = {mm2, mm4};
            const auto& e = rows[r];
            int p = work.RowY[r];
            if (e.Flags == 0xC0 && e.Count <= 1)
            {
                // the 0xC0 loops: the last pixel of the last source row times its weight, and that weight
                for (size_t c = nc; c-- > 0;)
                {
                    const auto& col = cols[c];
                    int at;
                    uint32_t w;
                    if ((col.Flags & 0x40) != 0)
                        at = work.ColShape[4 * c + 2], w = ScaleWeight(col.Last, e.Last);
                    else if (col.Count > 0)
                        at = work.ColShape[4 * c + 2] - 1, w = ScaleWeight(fullCol, e.Last);
                    else if ((col.Flags & 0x80) != 0)
                        at = work.ColShape[4 * c], w = ScaleWeight(col.First, e.Last);
                    else
                        continue;
                    mm2 = pixel(p + 1 + e.Count, at, w);
                    mm4 = pair(w * 0x10001);
                    break;
                }
                continue;
            }
            // the general loop: the last source pixel it read past a column's whole ones (the first
            // column's copy of 0x20 always reads one)
            for (size_t c = nc; c-- > 0;)
            {
                if ((cols[c].Flags & 0x40) == 0 && !(c == 0 && lastAlways && (cols[0].Flags & 0x20) != 0))
                    continue;
                if ((e.Flags & 0x80) != 0)
                    mm2 = pixel(p, work.ColShape[4 * c + 2], 1);
                if ((e.Flags & 0x40) != 0)
                    mm4 = pixel(p + ((e.Flags & 0x80) != 0 ? 1 : 0) + e.Count, work.ColShape[4 * c + 2], 1);
                break;
            }
        }
    }

    // The same call on the same source pixels as one before: its result. The tables above are written
    // every call (Can Fes! reads them after); the pair Can Fes!'s build reads from its work buffer is
    // part of the key. Not when the destination shares bytes with the source.
    int sourceRows = work.RowY[nr] + ((rows[nr - 1].Flags & 0x40) != 0 ? 1 : 0);
    MemoRows reads{srcX, srcPitch, sourceRows, bytes}, writes{dstRow, dstPitch, int(nr), int(nc) * 4};
    int64_t readEnd = srcX + int64_t(sourceRows - 1) * srcPitch + bytes, writeEnd = dstRow + int64_t(nr - 1) * dstPitch + int64_t(nc) * 4;
    bool memo = srcPitch > 0 && dstPitch > 0 && (readEnd <= dstRow || writeEnd <= srcX);
    RoutineMemo::Key key{dst, dstPitch, dl, dt, dr, db, src, srcPitch, sl, st, sr, sb,
                         (lastAlways ? 1 : 0) | (carryShared ? 2 : 0) | (firstLast ? 4 : 0), firstLast ? int(firstLast->first) : 0,
                         firstLast ? int(firstLast->second) : 0};
    if (memo && m_scale32Memo.Reuse(*this, key, reads, writes))
        return true;

    // (the work is the source's pixels as much as the destination's: a save's thumbnail of a whole
    // screen, few pixels made from many, went to the CPU at 23-41 ms on the Switch)
    if (carried.empty() && UseGpu("scale32", std::max(int64_t(nr) * int64_t(nc), int64_t(width) * int64_t(work.RowY[nr]))))
    {
        std::vector<std::array<int, 4>> rowEntries, columnEntries;
        std::vector<int> rowFrom(work.RowY.begin(), work.RowY.begin() + ptrdiff_t(nr)), columnFrom(nc);
        for (const auto& e : rows)
            rowEntries.push_back({e.Flags, e.Count, int(e.First), int(e.Last)});
        for (size_t c = 0; c < nc; c++)
        {
            columnEntries.push_back({cols[c].Flags, cols[c].Count, int(cols[c].First), int(cols[c].Last)});
            columnFrom[c] = work.ColShape[4 * c];
        }
        if (!ScaleOnGpu(0, rowEntries, rowFrom, columnEntries, columnFrom, width, srcX, srcPitch, dstRow, dstPitch, fullRow, fullCol, firstLast))
            GpuFailed("scale32");
        else if (!GpuCheck)
        {
            if (memo)
                m_scale32Memo.Keep(*this, key, reads, writes);
            return true;
        }
    }
    // (the source's rows and the destination's apart: the rows read where they are as the destination
    // is written, ScaleRowDirect; else each row's parts made before it is written)
    int64_t sourceEnd = int64_t(srcX) + int64_t(work.RowY[nr]) * srcPitch + bytes, targetEnd = int64_t(dstRow) + int64_t(nr) * dstPitch;
    bool direct = srcPitch > 0 && dstPitch > 0 && (sourceEnd <= dstRow || targetEnd <= srcX);
    Simd::Level level = Simd::Best();
    if (direct && level != Simd::Level::Plain && nc > 1)
    {
        work.WeightOf.clear();
        work.RowFirstTable.assign(nr, 0);
        work.RowLastTable.assign(nr, 0);
        auto table = [&](uint32_t wy) {
            for (size_t i = 0; i < work.WeightOf.size(); i++)
                if (work.WeightOf[i] == wy)
                    return int(i);
            size_t i = work.WeightOf.size();
            work.WeightOf.push_back(wy);
            if (work.Weights.size() <= i)
                work.Weights.resize(i + 1);
            auto& w = work.Weights[i];
            w.resize(nc * 2);
            constexpr uint64_t Spread = 0x0001000100010001ull;
            for (size_t c = 0; c < nc; c++)
            {
                int flags = work.ColShape[4 * c + 3];
                w[2 * c] = (flags & 0x80) != 0 ? ScaleWeight(work.ColWx[2 * c], wy) * Spread : 0;
                w[2 * c + 1] = (flags & 0x40) != 0 ? ScaleWeight(work.ColWx[2 * c + 1], wy) * Spread : 0;
            }
            return int(i);
        };
        work.WholeTable = table(fullRow);
        for (size_t r = 0; r < nr; r++)
        {
            if ((rows[r].Flags & 0x80) != 0)
                work.RowFirstTable[r] = table(rows[r].First);
            if ((rows[r].Flags & 0x40) != 0)
                work.RowLastTable[r] = table(rows[r].Last);
        }
    }
    // Rows are independent: they run on several cores (the result does not depend on it). The work is
    // the source's pixels as much as the destination's (a whole screen from one twice its size: 1.9
    // million read for 480,000 written)
    ParallelRows::For(int(nr), std::max(int64_t(nr) * int64_t(nc), int64_t(width) * int64_t(work.RowY[nr])), [&](int from, int to) {
        auto& b = t_scale32Rows;
        // (one pixel of zeros past the row: the vectors' lanes)
        b.Sum.assign(size_t(bytes) + 4, uint16_t(0));
        b.And.resize(size_t(bytes));
        b.First.Resize(nc, width);
        b.Whole.Resize(nc, width);
        b.Last.Resize(nc, width);
        b.AccLo.resize(nc);
        b.AccHi.resize(nc);
        b.Clear.resize(nc);
        for (size_t r = size_t(from); r < size_t(to); r++)
        {
            const auto& e = rows[r];
            bool hasFirst = (e.Flags & 0x80) != 0, hasLast = (e.Flags & 0x40) != 0;
            int p = work.RowY[r];
            if (direct)
            {
                // (the general loop's register copy of the shared first column: see the top)
                bool ownLoop = e.Flags == 0xC0 && e.Count <= 1;
                std::optional<Words> sharedFirst, sharedLast;
                if (!ownLoop && !carried.empty())
                    sharedFirst = carried[r].first, sharedLast = carried[r].second;
                const uint8_t* firstBytes = hasFirst ? Bytes(srcX + p++ * srcPitch, bytes) : nullptr;
                if (e.Count > 0)
                {
                    std::fill(b.Sum.begin(), b.Sum.end(), uint16_t(0));
                    std::fill(b.And.begin(), b.And.end(), uint8_t(0xFF));
                    for (int k = 0; k < e.Count; k++)
                        AddRow(Bytes(srcX + p++ * srcPitch, bytes), size_t(bytes), b.Sum, b.And);
                }
                const uint8_t* lastBytes = hasLast ? Bytes(srcX + p * srcPitch, bytes) : nullptr;
                uint8_t* output = Bytes(dstRow + int(r) * dstPitch, int(nc) * 4);
                const uint16_t* sums = e.Count > 0 ? b.Sum.data() : nullptr;
                // (column 0 by ScaleRowDirect: its quirks; the rest as vectors)
                ScaleRowDirect(firstBytes, e.First, sums, b.And.data(), fullRow, lastBytes, e.Last, fullCol, work.ColWx, work.ColShape, !ownLoop,
                               ownLoop ? std::nullopt : firstLast, sharedFirst, sharedLast, output, level == Simd::Level::Plain ? nc : 1);
                if (level != Simd::Level::Plain && nc > 1)
                {
                    b.Vectors.Run(level, firstBytes, work.Weights[size_t(work.RowFirstTable[r])].data(), uint16_t(ScaleWeight(fullCol, e.First)), sums,
                                  b.And.data(), work.Weights[size_t(work.WholeTable)].data(), uint16_t(ScaleWeight(fullCol, fullRow)), lastBytes,
                                  work.Weights[size_t(work.RowLastTable[r])].data(), uint16_t(ScaleWeight(fullCol, e.Last)), work.ColShape, !ownLoop, width,
                                  output, nc);
                    if (VectorRows::Verifying())
                    {
                        std::vector<uint8_t> plain(nc * 4);
                        ScaleRowDirect(firstBytes, e.First, sums, b.And.data(), fullRow, lastBytes, e.Last, fullCol, work.ColWx, work.ColShape, !ownLoop,
                                       ownLoop ? std::nullopt : firstLast, sharedFirst, sharedLast, plain.data(), nc);
                        if (std::memcmp(plain.data(), output, plain.size()) != 0)
                        {
                            static std::atomic<int> told{0};
                            if (told++ < 5)
                                std::printf("  [vectors] scale32 row (%s) differs from ScaleRowDirect\n", Simd::Name(level));
                            std::memcpy(output, plain.data(), plain.size());
                        }
                    }
                }
                continue;
            }
            // The whole source rows of a destination row: sums per channel (16 bits, as the MMX sums
            // wrap) and the AND of their bytes (byte 3 tells whether every one is opaque); the source
            // rows are read in place, then the destination row written
            if (hasFirst)
                b.First.Set(Bytes(srcX + p++ * srcPitch, bytes), work.ColShape);
            if (e.Count > 0)
            {
                std::fill(b.Sum.begin(), b.Sum.end(), uint16_t(0));
                std::fill(b.And.begin(), b.And.end(), uint8_t(0xFF));
                for (int k = 0; k < e.Count; k++)
                    AddRow(Bytes(srcX + p++ * srcPitch, bytes), size_t(bytes), b.Sum, b.And);
                b.Whole.Set(b.Sum, b.And, work.ColShape);
            }
            if (hasLast)
                b.Last.Set(Bytes(srcX + p * srcPitch, bytes), work.ColShape);

            // the general loop's register copy of the shared first column (see the top)
            bool ownLoop = e.Flags == 0xC0 && e.Count <= 1;
            std::optional<std::pair<uint32_t, uint32_t>> extra;
            if (!ownLoop && firstLast)
                extra.emplace(*firstLast);
            std::optional<Words> sharedFirst, sharedLast;
            if (!ownLoop && !carried.empty())
                sharedFirst = carried[r].first, sharedLast = carried[r].second;
            std::fill(b.AccLo.begin(), b.AccLo.end(), 0);
            std::fill(b.AccHi.begin(), b.AccHi.end(), 0);
            std::fill(b.Clear.begin(), b.Clear.end(), 0);
            if (hasFirst)
                b.First.AddTo(e.First, fullCol, work.ColWx, work.ColShape, b.AccLo, b.AccHi, b.Clear, !ownLoop, extra, sharedFirst);
            if (e.Count > 0)
                b.Whole.AddTo(fullRow, fullCol, work.ColWx, work.ColShape, b.AccLo, b.AccHi, b.Clear, false, extra);
            if (hasLast)
                b.Last.AddTo(e.Last, fullCol, work.ColWx, work.ColShape, b.AccLo, b.AccHi, b.Clear, !ownLoop, extra, sharedLast);
            uint8_t* output = Bytes(dstRow + int(r) * dstPitch, int(nc) * 4);
            for (size_t c = 0; c < nc; c++)
            {
                uint64_t lo = b.AccLo[c], hi = b.AccHi[c];
                output[c * 4] = uint8_t(lo >> 8);
                output[c * 4 + 1] = uint8_t(hi >> 8);
                output[c * 4 + 2] = uint8_t(lo >> 40);
                output[c * 4 + 3] = b.Clear[c] == 0 ? uint8_t(0xFF) : uint8_t(hi >> 40);
            }
        }
    });
    GpuDone("scale32");
    if (memo)
        m_scale32Memo.Keep(*this, key, reads, writes);
    return true;
}

} // namespace openshiina::scripting
