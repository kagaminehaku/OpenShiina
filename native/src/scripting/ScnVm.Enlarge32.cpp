// C# Scripting/ScnVm.Enlarge32.cs: Re: Rem Plus START 866A8 (Maki Fes! 85B38, Oreimo 77108), written
// out: the enlarging case of the scripts' zoom and pan (scale32 is its scaling-down case, subpixel32
// its copy without scaling). Positions are in 1/16 pixels; a destination pixel mixes up to 2 x 2
// source pixels.
//
// The x86 code first makes a table in the scripts' work buffer (l[12]) of the destination columns
// that mix two source columns: across a row an accumulator starts at (16 - sl & 15) dW >> 4 and
// loses sW a destination pixel; while it covers sW the source pixel is used as it is, else the
// pixel mixes the current source pixel and the next, by (acc * 257) / sW and ((sW - acc) * 257) /
// sW (the reciprocal division of scale32), and the accumulator gains dW - sW. A partly covered
// first and last column have entries of their own, their alpha lane scaled by the part covered.
// Rows go the same way down with dH and sH: a partly covered top and bottom row, whole rows from
// one source row, or two mixed. Every formula is the MMX one in 16-bit lanes (pmullw, paddw, >> 8,
// packuswb), quirks kept: after a partly covered first column that used up its source pixel the
// rows from one source row take that pixel again (the next is read only after the pointer moved).
// A pixel is a uint64_t of four 16-bit lanes (X86Ops); the values packed never pass 255, so
// packuswb is a plain narrowing.
#include "scripting/ScnVm.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "scripting/ParallelRows.h"
#include "scripting/Simd.h"
#include "scripting/ScaleDivider.h"
#include "scripting/X86Ops.h"

#if defined(__aarch64__)
#include <arm_neon.h>
#endif

namespace openshiina::scripting {

namespace {

using namespace X86Ops;

/// An entry of the column table: the weights of the current and the next source pixel, and the accumulator after it.
struct Enlarge32Column
{
    uint64_t W0 = 0, W1 = 0;
    int Count = 0;
};

enum class Enlarge32Row { Single, Two, WholeSingle, WholeTwo };

/// A row of the destination: its kind, its first source row (and the next for two), its weights.
struct Enlarge32RowWork
{
    Enlarge32Row Kind;
    int Source;
    uint64_t Weight, Upper, Lower;
    int Target;
};

constexpr uint64_t Lanes0x101 = 0x0000'0101'0101'0101;

uint64_t Broadcast(uint32_t v)
{
    uint64_t w = v & 0xFFFF;
    return w | w << 16 | w << 32 | w << 48;
}

/// punpcklbw with 0: a pixel's four bytes as 16-bit lanes.
uint64_t Unpack(uint32_t pixel) { return Punpcklbw(pixel, 0); }

/// packuswb of lanes that are at most 255: the low bytes (a narrowing, as the C# player's).
uint32_t Pack(uint64_t v)
{
    return uint32_t(v & 0xFF) | uint32_t(v >> 16 & 0xFF) << 8 | uint32_t(v >> 32 & 0xFF) << 16 | uint32_t(v >> 48 & 0xFF) << 24;
}

/// The weights of a partly covered column or row that mixes two pixels: lanes 0-2 part * 257 /
/// whole, lane 3 that times covered (sixteenths) / whole >> 4, as the x86 code divides (64-bit
/// dividends, 32-bit quotients).
uint64_t PartWeight(uint32_t part, uint32_t whole, uint32_t covered)
{
    uint64_t product = uint64_t(part) * 257;
    uint32_t q = uint32_t(product / whole);
    uint32_t alpha = uint32_t(uint64_t(uint32_t(product)) * covered / whole) >> 4;
    return (q & 0xFFFFull) * 0x0000'0001'0001'0001ull | uint64_t(alpha & 0xFFFF) << 48;
}

struct Enlarge32Table
{
    std::optional<Enlarge32Column> Left;
    bool LeftTwo;
    std::vector<Enlarge32Column> Middle;
    std::optional<Enlarge32Column> Right;
    bool RightTwo;
    int Start, DW, SW, WholeColumns;
};

/// A source pixel as the row sees it: one row unpacked, or the two rows mixed (>> 8).
uint64_t Enlarge32Pixel(const uint32_t* upper, const uint32_t* lower, int x, bool two, uint64_t wUpper, uint64_t wLower)
{
    return two ? Psrlw(Paddw(Pmullw(Unpack(upper[x]), wUpper), Pmullw(Unpack(lower[x]), wLower)), 8) : Unpack(upper[x]);
}

/// A mix of weighted pixels (>> 8), then the row's weight for the partly covered rows.
uint32_t Enlarge32Out(uint64_t sum, bool weighted, uint64_t rowWeight)
{
    uint64_t v = Psrlw(sum, 8);
    if (weighted)
        v = Psrlw(Pmullw(v, rowWeight), 8);
    return Pack(v);
}

/// A source pixel used whole (and the row's weight for the partly covered rows).
uint32_t Enlarge32Full(uint64_t p, bool weighted, uint64_t rowWeight) { return Pack(weighted ? Psrlw(Pmullw(p, rowWeight), 8) : p); }

/// A destination row of Enlarge32: the walk across, as each kind of row of the x86 code goes.
void Enlarge32Walk(const Enlarge32Table& t, const Enlarge32RowWork& row, const uint32_t* upper, const uint32_t* lower, uint32_t* output)
{
    bool two = row.Kind == Enlarge32Row::Two || row.Kind == Enlarge32Row::WholeTwo;
    bool weighted = row.Kind == Enlarge32Row::Single;       // the partly covered rows from one source row
    uint64_t rowWeight = row.Weight, wUpper = row.Upper, wLower = row.Lower;

    int x = 0, o = 0, ebp = t.Start, m = 0;
    uint64_t cur = Enlarge32Pixel(upper, lower, 0, two, wUpper, wLower);
    if (t.Left)
    {
        const auto& left = *t.Left;
        if (!t.LeftTwo)
        {
            output[o++] = Enlarge32Out(Pmullw(left.W0, cur), weighted, rowWeight);
            ebp -= left.Count;
            if (ebp == 0)
            {
                // the rows from one source row take the same pixel again, the mixed rows the next
                if (two)
                    cur = Enlarge32Pixel(upper, lower, ++x, two, wUpper, wLower);
                else
                    cur = Enlarge32Pixel(upper, lower, x++, two, wUpper, wLower);
                ebp = t.DW;
            }
        }
        else
        {
            uint64_t next = Enlarge32Pixel(upper, lower, x + 1, two, wUpper, wLower);
            output[o++] = Enlarge32Out(Paddw(Pmullw(left.W0, cur), Pmullw(left.W1, next)), weighted, rowWeight);
            cur = next;
            x++;
            ebp = left.Count;
        }
    }
    bool reload = false;
    int sw = t.SW, dwSw = t.DW - t.SW;
    for (int c = t.WholeColumns;;)
    {
        if (ebp >= sw)
        {
            output[o++] = Enlarge32Full(cur, weighted, rowWeight);
            ebp -= sw;
            if (ebp == 0)
            {
                ebp = t.DW;
                x++;
                if (--c == 0)
                {
                    reload = true;
                    break;
                }
                cur = Enlarge32Pixel(upper, lower, x, two, wUpper, wLower);
                continue;
            }
            if (--c == 0)
                break;
            continue;
        }
        const auto& e = t.Middle[size_t(m++)];
        uint64_t next2 = Enlarge32Pixel(upper, lower, x + 1, two, wUpper, wLower);
        output[o++] = Enlarge32Out(Paddw(Pmullw(e.W0, cur), Pmullw(e.W1, next2)), weighted, rowWeight);
        cur = next2;
        x++;
        ebp += dwSw;
        if (--c == 0)
            break;
    }
    if (t.Right)
    {
        const auto& right = *t.Right;
        if (reload)
            cur = Enlarge32Pixel(upper, lower, x, two, wUpper, wLower);
        if (!t.RightTwo)
            output[o] = Enlarge32Out(Pmullw(cur, right.W0), weighted, rowWeight);
        else
            output[o] = Enlarge32Out(Paddw(Pmullw(cur, right.W0), Pmullw(Enlarge32Pixel(upper, lower, x + 1, two, wUpper, wLower), right.W1)),
                                     weighted, rowWeight);
    }
}

/// What the walk (Enlarge32Walk) makes of each destination column, for the GPU: a source pixel used
/// whole (Full), times a weight (Weighted), or two mixed (Mixed); its source pixel (Cur, CurTwo on
/// the rows from two source rows, which after a partly covered first column that used up its pixel
/// take the next one) and the other of a mix (Next).
struct Enlarge32Step
{
    enum Kind : uint32_t { Full, Weighted, Mixed };
    uint32_t What = Full;
    int Cur = 0, CurTwo = 0, Next = 0;
    uint64_t W0 = 0, W1 = 0;
};

/// The walk of Enlarge32Walk with source pixels as their places: the steps of one kind of row.
void Enlarge32Steps(const Enlarge32Table& t, bool two, std::vector<Enlarge32Step>& steps)
{
    steps.clear();
    int x = 0, ebp = t.Start, m = 0, cur = 0;
    auto add = [&](uint32_t what, int at, int next, uint64_t w0, uint64_t w1) { steps.push_back({what, at, at, next, w0, w1}); };
    if (t.Left)
    {
        const auto& left = *t.Left;
        if (!t.LeftTwo)
        {
            add(Enlarge32Step::Weighted, cur, 0, left.W0, 0);
            ebp -= left.Count;
            if (ebp == 0)
            {
                if (two)
                    cur = ++x;
                else
                    cur = x++;
                ebp = t.DW;
            }
        }
        else
        {
            add(Enlarge32Step::Mixed, cur, x + 1, left.W0, left.W1);
            cur = ++x;
            ebp = left.Count;
        }
    }
    bool reload = false;
    int sw = t.SW, dwSw = t.DW - t.SW;
    for (int c = t.WholeColumns;;)
    {
        if (ebp >= sw)
        {
            add(Enlarge32Step::Full, cur, 0, 0, 0);
            ebp -= sw;
            if (ebp == 0)
            {
                ebp = t.DW;
                x++;
                if (--c == 0)
                {
                    reload = true;
                    break;
                }
                cur = x;
                continue;
            }
            if (--c == 0)
                break;
            continue;
        }
        const auto& e = t.Middle[size_t(m++)];
        add(Enlarge32Step::Mixed, cur, x + 1, e.W0, e.W1);
        cur = ++x;
        ebp += dwSw;
        if (--c == 0)
            break;
    }
    if (t.Right)
    {
        const auto& right = *t.Right;
        if (reload)
            cur = x;
        if (!t.RightTwo)
            add(Enlarge32Step::Weighted, cur, 0, right.W0, 0);
        else
            add(Enlarge32Step::Mixed, cur, x + 1, right.W0, right.W1);
    }
}


// ---- The rows as vectors (Simd.h): no walk, each destination pixel ((W0 P[i0] + W1 P[i1]) >> 8, then
// the row's weight), P the source row (or the two mixed, narrowed to bytes because a 16-bit >> 8 fits
// in 0..255). A whole column is W0 = 256 and W1 = 0 (256 P >> 8 = P in 16 bits), a weighted one
// W1 = 0: the walk's sums, lane for lane ----

/// The columns of one kind of row (Enlarge32Steps) as the vectors take them.
struct Enlarge32Columns
{
    std::vector<uint16_t> First, Second;
    std::vector<uint16_t> W0, W1;
#if defined(__aarch64__)
    // Compact middle columns [CompactStart, CompactEnd) where every pixel's four channels share one
    // weight and Second is First + 1 (or W1 == 0): 4-pixel groups of {w0[0..3], w1[0..3]} (16 bytes
    // instead of 64) and a single 64-bit load per source pair.
    std::vector<uint16_t> W01;
    int CompactStart = 0, CompactEnd = 0;
#endif
    int SourceUsed = 0;
    bool Valid = false;
};

Enlarge32Columns MakeColumns(const Enlarge32Table& t, bool two, int outPixels, int sourcePixels)
{
    std::vector<Enlarge32Step> steps;
    Enlarge32Steps(t, two, steps);
    Enlarge32Columns c;
    if (int(steps.size()) != outPixels)
        return c;
    c.First.resize(size_t(outPixels));
    c.Second.resize(size_t(outPixels));
    c.W0.resize(size_t(outPixels) * 4);
    c.W1.resize(size_t(outPixels) * 4);
    int used = 0;
    for (size_t o = 0; o < steps.size(); o++)
    {
        const auto& s = steps[o];
        int second = s.What == Enlarge32Step::Mixed ? s.Next : s.Cur;
        if (s.Cur < 0 || s.Cur >= sourcePixels || second < 0 || second >= sourcePixels || s.Cur > 0xFFFF || second > 0xFFFF)
            return {};
        used = std::max({used, s.Cur + 1, second + 1});
        c.First[o] = uint16_t(s.Cur);
        c.Second[o] = uint16_t(second);
        uint64_t w0 = s.What == Enlarge32Step::Full ? 0x0100'0100'0100'0100ull : s.W0;
        uint64_t w1 = s.What == Enlarge32Step::Mixed ? s.W1 : 0;
        for (int k = 0; k < 4; k++)
        {
            c.W0[o * 4 + size_t(k)] = uint16_t(w0 >> (16 * k));
            c.W1[o * 4 + size_t(k)] = uint16_t(w1 >> (16 * k));
        }
    }
#if defined(__aarch64__)
    int start = t.Left ? 1 : 0;
    int end = outPixels - (t.Right ? 1 : 0);
    int groups = (end - start) / 4;
    if (groups > 0)
    {
        int compactEnd = start + groups * 4;
        bool ok = true;
        int compactUsed = used;
        for (int o = start; o < compactEnd && ok; o++)
        {
            const auto& s = steps[size_t(o)];
            bool adj = (s.What != Enlarge32Step::Mixed || s.Next == s.Cur + 1) && s.Cur + 1 < sourcePixels;
            const uint16_t* pw0 = c.W0.data() + size_t(o) * 4;
            const uint16_t* pw1 = c.W1.data() + size_t(o) * 4;
            bool uniform = pw0[0] == pw0[1] && pw0[0] == pw0[2] && pw0[0] == pw0[3] && pw1[0] == pw1[1] && pw1[0] == pw1[2] && pw1[0] == pw1[3];
            if (!adj || !uniform)
                ok = false;
            else
                compactUsed = std::max(compactUsed, s.Cur + 2);
        }
        if (ok)
        {
            c.W01.resize(size_t(groups) * 8);
            for (int g = 0; g < groups; g++)
            {
                int o = start + g * 4;
                uint16_t* dst = c.W01.data() + size_t(g) * 8;
                for (int j = 0; j < 4; j++)
                {
                    dst[j] = c.W0[size_t(o + j) * 4];
                    dst[4 + j] = c.W1[size_t(o + j) * 4];
                }
            }
            c.CompactStart = start;
            c.CompactEnd = compactEnd;
            used = compactUsed;
        }
    }
#endif
    c.SourceUsed = used;
    c.Valid = true;
    return c;
}

#ifdef OPENSHIINA_VECTORS
template <int L>
[[gnu::always_inline]] inline void Enlarge32MixRowsVectors(const uint8_t* upper, const uint8_t* lower, uint64_t wUpper, uint64_t wLower,
                                                           uint8_t* mixed, int sourcePixels)
{
    int bytes = sourcePixels * 4;
    int x = 0;
#if defined(__aarch64__)
    if constexpr (L == 16)
    {
        using U8 = typename Simd::Lanes<16>::U8;
        using Wide16 = typename Simd::Lanes<16>::Wide16;
        typedef uint64_t U64x4 __attribute__((vector_size(32)));
        Wide16 wu = (Wide16)U64x4{wUpper, wUpper, wUpper, wUpper};
        Wide16 wl = (Wide16)U64x4{wLower, wLower, wLower, wLower};
        for (; x + 16 <= bytes; x += 16)
        {
            U8 hu, hl;
            std::memcpy(&hu, upper + x, 16);
            std::memcpy(&hl, lower + x, 16);
            Wide16 m = (__builtin_convertvector(hu, Wide16) * wu + __builtin_convertvector(hl, Wide16) * wl) >> 8;
            U8 res = __builtin_convertvector(m, U8);
            std::memcpy(mixed + x, &res, 16);
        }
    }
    else
#endif
    {
        using V = typename Simd::Lanes<L>::U16;
        using H = typename Simd::Lanes<L>::Half;
        using U64 = typename Simd::Lanes<L>::U64;
        constexpr int Step = L / 2;
        V wu, wl;
        if constexpr (L == 16)
        {
            wu = (V)U64{wUpper, wUpper};
            wl = (V)U64{wLower, wLower};
        }
        else
        {
            wu = (V)U64{wUpper, wUpper, wUpper, wUpper};
            wl = (V)U64{wLower, wLower, wLower, wLower};
        }
        for (; x + Step <= bytes; x += Step)
        {
            H hu, hl;
            std::memcpy(&hu, upper + x, Step);
            std::memcpy(&hl, lower + x, Step);
            V m = (__builtin_convertvector(hu, V) * wu + __builtin_convertvector(hl, V) * wl) >> 8;
            H res = __builtin_convertvector(m, H);
            std::memcpy(mixed + x, &res, Step);
        }
    }
    for (; x < bytes; x += 4)
    {
        for (int k = 0; k < 4; k++)
        {
            uint16_t wu = uint16_t(wUpper >> (16 * k));
            uint16_t wl = uint16_t(wLower >> (16 * k));
            uint16_t sum = uint16_t(uint16_t(upper[x + k]) * wu + uint16_t(lower[x + k]) * wl);
            mixed[x + k] = uint8_t(sum >> 8);
        }
    }
}

template <int L, bool Weighted>
[[gnu::always_inline]] inline void Enlarge32ColumnsVectors(const Enlarge32Columns& c, const uint8_t* src, uint64_t rowWeight, uint8_t* output,
                                                           int outPixels)
{
    const uint16_t* first = c.First.data();
    const uint16_t* second = c.Second.data();
    const uint16_t* W0 = c.W0.data();
    const uint16_t* W1 = c.W1.data();
    int o = 0;
#if defined(__aarch64__)
    if constexpr (L == 16)
    {
        if (!c.W01.empty())
        {
            for (; o < c.CompactStart; o++)
            {
                const uint8_t* pa = src + 4 * size_t(first[o]);
                const uint8_t* pb = src + 4 * size_t(second[o]);
                const uint16_t* w0 = W0 + 4 * size_t(o);
                const uint16_t* w1 = W1 + 4 * size_t(o);
                uint8_t* dst = output + 4 * size_t(o);
                for (int k = 0; k < 4; k++)
                {
                    uint16_t v = uint16_t(uint16_t(pa[k]) * w0[k] + uint16_t(pb[k]) * w1[k]) >> 8;
                    if constexpr (Weighted)
                        v = uint16_t(v * uint16_t(rowWeight >> (16 * k))) >> 8;
                    dst[k] = uint8_t(v);
                }
            }
            const uint16_t* w01Ptr = c.W01.data();
            uint16x8_t rw{};
            if constexpr (Weighted)
                rw = vreinterpretq_u16_u64(vdupq_n_u64(rowWeight));
            for (; o < c.CompactEnd; o += 4, w01Ptr += 8)
            {
                uint64_t f4;
                std::memcpy(&f4, first + o, 8);
                uint64_t p0, p1, p2, p3;
                std::memcpy(&p0, src + 4 * size_t(f4 & 0xFFFFu), 8);
                std::memcpy(&p1, src + 4 * size_t((f4 >> 16) & 0xFFFFu), 8);
                std::memcpy(&p2, src + 4 * size_t((f4 >> 32) & 0xFFFFu), 8);
                std::memcpy(&p3, src + 4 * size_t(f4 >> 48), 8);
                uint32x4_t q0 = vreinterpretq_u32_u64(vcombine_u64(vcreate_u64(p0), vcreate_u64(p1)));
                uint32x4_t q1 = vreinterpretq_u32_u64(vcombine_u64(vcreate_u64(p2), vcreate_u64(p3)));
                uint8x16_t ha = vreinterpretq_u8_u32(vuzp1q_u32(q0, q1));
                uint8x16_t hb = vreinterpretq_u8_u32(vuzp2q_u32(q0, q1));
                uint16x8_t w01 = vld1q_u16(w01Ptr);
                uint32x4_t w0d = vreinterpretq_u32_u16(vzip1q_u16(w01, w01));
                uint32x4_t w1d = vreinterpretq_u32_u16(vzip2q_u16(w01, w01));
                uint16x8_t w0Lo = vreinterpretq_u16_u32(vzip1q_u32(w0d, w0d));
                uint16x8_t w0Hi = vreinterpretq_u16_u32(vzip2q_u32(w0d, w0d));
                uint16x8_t w1Lo = vreinterpretq_u16_u32(vzip1q_u32(w1d, w1d));
                uint16x8_t w1Hi = vreinterpretq_u16_u32(vzip2q_u32(w1d, w1d));
                uint16x8_t aLo = vmulq_u16(w0Lo, vmovl_u8(vget_low_u8(ha)));
                uint16x8_t bLo = vmulq_u16(w1Lo, vmovl_u8(vget_low_u8(hb)));
                uint16x8_t aHi = vmulq_u16(w0Hi, vmovl_high_u8(ha));
                uint16x8_t bHi = vmulq_u16(w1Hi, vmovl_high_u8(hb));
                if constexpr (Weighted)
                {
                    uint16x8_t vLo = vshrq_n_u16(vaddq_u16(aLo, bLo), 8);
                    uint16x8_t vHi = vshrq_n_u16(vaddq_u16(aHi, bHi), 8);
                    uint8x8_t rLo = vshrn_n_u16(vmulq_u16(vLo, rw), 8);
                    uint8x16_t res = vshrn_high_n_u16(rLo, vmulq_u16(vHi, rw), 8);
                    vst1q_u8(output + 4 * size_t(o), res);
                }
                else
                {
                    uint8x8_t rLo = vaddhn_u16(aLo, bLo);
                    uint8x16_t res = vaddhn_high_u16(rLo, aHi, bHi);
                    vst1q_u8(output + 4 * size_t(o), res);
                }
            }
        }
        else
        {
            using U8 = typename Simd::Lanes<16>::U8;
            using Wide16 = typename Simd::Lanes<16>::Wide16;
            typedef uint32_t U32x4 __attribute__((vector_size(16)));
            typedef uint64_t U64x4 __attribute__((vector_size(32)));
            Wide16 rw{};
            if constexpr (Weighted)
                rw = (Wide16)U64x4{rowWeight, rowWeight, rowWeight, rowWeight};
            for (; o + 4 <= outPixels; o += 4)
            {
                uint32_t a0, a1, a2, a3, b0, b1, b2, b3;
                std::memcpy(&a0, src + 4 * size_t(first[o]), 4);
                std::memcpy(&a1, src + 4 * size_t(first[o + 1]), 4);
                std::memcpy(&a2, src + 4 * size_t(first[o + 2]), 4);
                std::memcpy(&a3, src + 4 * size_t(first[o + 3]), 4);
                std::memcpy(&b0, src + 4 * size_t(second[o]), 4);
                std::memcpy(&b1, src + 4 * size_t(second[o + 1]), 4);
                std::memcpy(&b2, src + 4 * size_t(second[o + 2]), 4);
                std::memcpy(&b3, src + 4 * size_t(second[o + 3]), 4);
                U8 ha = (U8)U32x4{a0, a1, a2, a3};
                U8 hb = (U8)U32x4{b0, b1, b2, b3};
                Wide16 w0, w1;
                std::memcpy(&w0, W0 + 4 * size_t(o), 32);
                std::memcpy(&w1, W1 + 4 * size_t(o), 32);
                Wide16 v = (w0 * __builtin_convertvector(ha, Wide16) + w1 * __builtin_convertvector(hb, Wide16)) >> 8;
                if constexpr (Weighted)
                    v = (v * rw) >> 8;
                U8 res = __builtin_convertvector(v, U8);
                std::memcpy(output + 4 * size_t(o), &res, 16);
            }
        }
    }
    else
#endif
    {
        using V = typename Simd::Lanes<L>::U16;
        using H = typename Simd::Lanes<L>::Half;
        using U64 = typename Simd::Lanes<L>::U64;
        constexpr int Pixels = L / 8;
        V rw{};
        if constexpr (Weighted)
        {
            if constexpr (L == 16)
                rw = (V)U64{rowWeight, rowWeight};
            else
                rw = (V)U64{rowWeight, rowWeight, rowWeight, rowWeight};
        }
        for (; o + Pixels <= outPixels; o += Pixels)
        {
            H ha, hb;
            if constexpr (Pixels == 2)
            {
                uint32_t a0, a1, b0, b1;
                std::memcpy(&a0, src + 4 * size_t(first[o]), 4);
                std::memcpy(&a1, src + 4 * size_t(first[o + 1]), 4);
                std::memcpy(&b0, src + 4 * size_t(second[o]), 4);
                std::memcpy(&b1, src + 4 * size_t(second[o + 1]), 4);
                uint64_t a64 = uint64_t(a0) | (uint64_t(a1) << 32);
                uint64_t b64 = uint64_t(b0) | (uint64_t(b1) << 32);
                std::memcpy(&ha, &a64, 8);
                std::memcpy(&hb, &b64, 8);
            }
            else
            {
                uint32_t a0, a1, a2, a3, b0, b1, b2, b3;
                std::memcpy(&a0, src + 4 * size_t(first[o]), 4);
                std::memcpy(&a1, src + 4 * size_t(first[o + 1]), 4);
                std::memcpy(&a2, src + 4 * size_t(first[o + 2]), 4);
                std::memcpy(&a3, src + 4 * size_t(first[o + 3]), 4);
                std::memcpy(&b0, src + 4 * size_t(second[o]), 4);
                std::memcpy(&b1, src + 4 * size_t(second[o + 1]), 4);
                std::memcpy(&b2, src + 4 * size_t(second[o + 2]), 4);
                std::memcpy(&b3, src + 4 * size_t(second[o + 3]), 4);
                typedef uint32_t U32x4 __attribute__((vector_size(16)));
                ha = (H)U32x4{a0, a1, a2, a3};
                hb = (H)U32x4{b0, b1, b2, b3};
            }
            V w0, w1;
            std::memcpy(&w0, W0 + 4 * size_t(o), L);
            std::memcpy(&w1, W1 + 4 * size_t(o), L);
            V v = (w0 * __builtin_convertvector(ha, V) + w1 * __builtin_convertvector(hb, V)) >> 8;
            if constexpr (Weighted)
                v = (v * rw) >> 8;
            H bytes = __builtin_convertvector(v, H);
            std::memcpy(output + 4 * size_t(o), &bytes, L / 2);
        }
    }
    for (; o < outPixels; o++)
    {
        const uint8_t* pa = src + 4 * size_t(first[o]);
        const uint8_t* pb = src + 4 * size_t(second[o]);
        const uint16_t* w0 = W0 + 4 * size_t(o);
        const uint16_t* w1 = W1 + 4 * size_t(o);
        uint8_t* dst = output + 4 * size_t(o);
        for (int k = 0; k < 4; k++)
        {
            uint16_t v = uint16_t(uint16_t(pa[k]) * w0[k] + uint16_t(pb[k]) * w1[k]) >> 8;
            if constexpr (Weighted)
                v = uint16_t(v * uint16_t(rowWeight >> (16 * k))) >> 8;
            dst[k] = uint8_t(v);
        }
    }
}

template <int L>
[[gnu::always_inline]] inline void Enlarge32RowVectors(const Enlarge32Columns& c, const uint8_t* upper, const uint8_t* lower, bool two,
                                                       bool weighted, uint64_t wUpper, uint64_t wLower, uint64_t rowWeight, uint8_t* mixed,
                                                       uint8_t* output, int outPixels)
{
    const uint8_t* src = upper;
    if (two)
    {
        Enlarge32MixRowsVectors<L>(upper, lower, wUpper, wLower, mixed, c.SourceUsed);
        src = mixed;
    }
    if (weighted)
        Enlarge32ColumnsVectors<L, true>(c, src, rowWeight, output, outPixels);
    else
        Enlarge32ColumnsVectors<L, false>(c, src, 0, output, outPixels);
}

#ifdef OPENSHIINA_AVX2
[[gnu::target("avx2")]] void Enlarge32RowAvx2(const Enlarge32Columns& c, const uint8_t* upper, const uint8_t* lower, bool two, bool weighted,
                                              uint64_t wUpper, uint64_t wLower, uint64_t rowWeight, uint8_t* mixed, uint8_t* output, int outPixels)
{
    Enlarge32RowVectors<32>(c, upper, lower, two, weighted, wUpper, wLower, rowWeight, mixed, output, outPixels);
}
#endif
#endif

/// A destination row by the vectors; false where they cannot (no vectors, or columns they do not take).
bool Enlarge32RowFast(Simd::Level level, const Enlarge32Columns& c, const Enlarge32RowWork& row, const uint8_t* upper, const uint8_t* lower,
                      uint8_t* mixed, uint8_t* output, int outPixels)
{
    if (!c.Valid || level == Simd::Level::Plain)
        return false;
    bool two = row.Kind == Enlarge32Row::Two || row.Kind == Enlarge32Row::WholeTwo;
    bool weighted = row.Kind == Enlarge32Row::Single;
#ifdef OPENSHIINA_AVX2
    if (level == Simd::Level::Avx2)
    {
        Enlarge32RowAvx2(c, upper, lower, two, weighted, row.Upper, row.Lower, row.Weight, mixed, output, outPixels);
        return true;
    }
#endif
#ifdef OPENSHIINA_VECTORS
    Enlarge32RowVectors<16>(c, upper, lower, two, weighted, row.Upper, row.Lower, row.Weight, mixed, output, outPixels);
    return true;
#else
    return false;
#endif
}

struct Enlarge32ThreadScratch
{
    std::vector<uint8_t> Mixed;
    std::vector<uint32_t> Upper, Lower, Output, Check;
};

thread_local Enlarge32ThreadScratch t_enlarge32Scratch;
} // namespace

bool ScnVm::Enlarge32(int dst, int dstPitch, int dl, int dt, int dr, int db, int src, int srcPitch, int sl, int st, int sr, int sb)
{
    int dW = dr - dl, dH = db - dt, sW = sr - sl, sH = sb - st;
    if (dW == 0 || dH == 0 || sW == 0 || sH == 0)
        return true;
    if (dW < 0 || dH < 0 || sW < 0 || sH < 0 || dl < 0 || dt < 0 || sl < 0 || st < 0)
        return false;
    int wholeColumns = (dr >> 4) - ((dl + 15) >> 4), wholeRows = (db >> 4) - ((dt + 15) >> 4);
    if (wholeColumns <= 0 || wholeRows <= 0 || wholeColumns > 0x10000 || wholeRows > 0x10000)
        return false;
    uint32_t left = uint32_t(16 - (dl & 15)), right = uint32_t(dr & 15), top = uint32_t(16 - (dt & 15)), bottom = uint32_t(db & 15);
    int start = int(uint32_t((16 - (sl & 15)) * dW) >> 4);
    bool hasLeft = (left & 15) != 0, hasRight = (right & 15) != 0;

    // The column table, made as the x86 code makes it
    ScaleDivider columns(uint32_t(sW), 257);
    Enlarge32Table table{};
    table.Start = start;
    table.DW = dW;
    table.SW = sW;
    table.WholeColumns = wholeColumns;
    int ebp = start;
    if (hasLeft)
    {
        uint32_t covered = uint32_t(left * uint32_t(sW)) >> 4;
        if (uint32_t(ebp) >= covered)
        {
            table.Left = Enlarge32Column{Lanes0x101 | uint64_t(((257 * left) >> 4) & 0xFFFF) << 48, 0, int(covered)};
            ebp -= int(covered);
            if (ebp == 0)
                ebp = dW;
        }
        else
        {
            table.LeftTwo = true;
            if (covered == 0)
                return false;
            uint64_t w1 = PartWeight(covered - uint32_t(ebp), covered, left);
            uint64_t w0 = PartWeight(uint32_t(ebp), covered, left);
            ebp = ebp + dW - int(covered);
            table.Left = Enlarge32Column{w0, w1, ebp};
        }
    }
    for (int c = 0; c < wholeColumns; c++)
    {
        if (ebp >= sW)
        {
            ebp -= sW;
            if (ebp == 0)
                ebp = dW;
            continue;
        }
        table.Middle.push_back({Broadcast(columns.Divide(uint32_t(ebp))), Broadcast(columns.Divide(uint32_t(sW - ebp))), 0});
        ebp += dW - sW;
    }
    if (hasRight)
    {
        uint32_t covered = uint32_t(right * uint32_t(sW)) >> 4;
        if (uint32_t(ebp) >= covered)
            table.Right = Enlarge32Column{Lanes0x101 | uint64_t(((257 * right) >> 4) & 0xFFFF) << 48, 0, 0};
        else
        {
            table.RightTwo = true;
            if (covered == 0)
                return false;
            table.Right = Enlarge32Column{PartWeight(uint32_t(ebp), covered, right), PartWeight(covered - uint32_t(ebp), covered, right), 0};
        }
    }

    // The rows, made as the x86 code goes down the picture
    ScaleDivider rowsDivider(uint32_t(sH), 257);
    std::vector<Enlarge32RowWork> rows;
    int srcRow = src + (st >> 4) * srcPitch + (sl >> 4) * 4;
    int dstRow = dst + (dt >> 4) * dstPitch + (dl >> 4) * 4;
    int acc = int(uint32_t((16 - (st & 15)) * dH) >> 4);
    auto partRow = [&](uint32_t part, bool last) {
        uint32_t covered = uint32_t(part * uint32_t(sH)) >> 4;
        if (uint32_t(acc) >= covered)
        {
            rows.push_back({Enlarge32Row::Single, srcRow, Lanes0x101 | uint64_t(((257 * part) >> 4) & 0xFFFF) << 48, 0, 0, dstRow});
            if (!last)
            {
                acc -= int(covered);
                if (acc == 0)
                {
                    acc = dH;
                    srcRow += srcPitch;
                }
            }
        }
        else
        {
            if (covered == 0)
                return false;
            rows.push_back({Enlarge32Row::Two, srcRow, 0, PartWeight(uint32_t(acc), covered, part), PartWeight(covered - uint32_t(acc), covered, part),
                            dstRow});
            if (!last)
            {
                srcRow += srcPitch;
                acc = acc + dH - int(covered);
            }
        }
        dstRow += dstPitch;
        return true;
    };
    if ((top & 15) != 0 && !partRow(top, false))
        return false;
    for (int r = 0; r < wholeRows; r++)
    {
        if (acc >= sH)
        {
            acc -= sH;
            rows.push_back({Enlarge32Row::WholeSingle, srcRow, 0, 0, 0, dstRow});
            if (acc == 0)
            {
                srcRow += srcPitch;
                acc = dH;
            }
        }
        else
        {
            rows.push_back({Enlarge32Row::WholeTwo, srcRow, 0, Broadcast(rowsDivider.Divide(uint32_t(acc))),
                            Broadcast(rowsDivider.Divide(uint32_t(sH - acc))), dstRow});
            srcRow += srcPitch;
            acc += dH - sH;
        }
        dstRow += dstPitch;
    }
    if ((bottom & 15) != 0 && !partRow(bottom, true))
        return false;

    // The source pixels a row reads (and one more, as the walk reads the next of a pair), and the
    // destination pixels it writes
    int sourcePixels = (sW >> 4) + 8;
    int outPixels = (hasLeft ? 1 : 0) + wholeColumns + (hasRight ? 1 : 0);
    // The vectors' columns for each kind of row (else the walk); OPENSHIINA_VERIFY_VECTORS=1 runs the
    // walk too and tells when they differ (the walk's bytes kept)
    auto level = Simd::Best();
    bool sameColumns = !table.Left || table.LeftTwo || table.Start != table.Left->Count;
    Enlarge32Columns columnsOne, columnsTwo;
    if (level != Simd::Level::Plain)
    {
        columnsOne = MakeColumns(table, false, outPixels, sourcePixels);
        if (!sameColumns)
            columnsTwo = MakeColumns(table, true, outPixels, sourcePixels);
    }
    const Enlarge32Columns& colsTwo = sameColumns ? columnsOne : columnsTwo;
    static const bool verify = [] {
        const char* v = std::getenv("OPENSHIINA_VERIFY_VECTORS");
        return v && std::string(v) == "1";
    }();
    // The rows on all cores where no row reads what another writes
    int64_t srcFrom = 0, srcTo = 0, srcReadEnd = 0, dstFrom = 0, dstTo = 0;
    if (!rows.empty())
    {
        auto [minS, maxS] = std::minmax_element(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.Source < b.Source; });
        auto [minT, maxT] = std::minmax_element(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.Target < b.Target; });
        srcFrom = minS->Source;
        srcTo = maxS->Source + int64_t(srcPitch) + sourcePixels * int64_t(4);
        for (const auto& row : rows)
        {
            bool twoRows = row.Kind == Enlarge32Row::Two || row.Kind == Enlarge32Row::WholeTwo;
            srcReadEnd = std::max(srcReadEnd, int64_t(row.Source) + (twoRows ? int64_t(srcPitch) : 0) + int64_t(sourcePixels) * 4);
        }
        dstFrom = minT->Target;
        dstTo = maxT->Target + outPixels * int64_t(4);
    }
    bool apart = srcTo <= dstFrom || dstTo <= srcFrom;
    constexpr const char* Routine = "enlarge32";
    if (apart && srcPitch > 0 && dstPitch > 0 && !rows.empty() && UseGpu(Routine, int64_t(rows.size()) * outPixels))
    {
        // Each destination pixel on its own: the columns' steps (the same for the rows of each kind,
        // but for the source pixel after a partly covered first column), the rows' source rows and weights
        std::vector<Enlarge32Step> one, two;
        Enlarge32Steps(table, false, one);
        Enlarge32Steps(table, true, two);
        bool same = one.size() == size_t(outPixels) && two.size() == one.size();
        auto low = [](uint64_t v) { return uint32_t(v); };
        auto high = [](uint64_t v) { return uint32_t(v >> 32); };
        std::vector<std::array<uint32_t, 8>> columnEntries, rowEntries;
        int width = 0, lines = 0;
        for (size_t o = 0; same && o < one.size(); o++)
        {
            const auto& a = one[o];
            const auto& b = two[o];
            same = a.What == b.What && a.Next == b.Next && a.W0 == b.W0 && a.W1 == b.W1;
            width = std::max({width, a.Cur + 1, b.Cur + 1, a.What == Enlarge32Step::Mixed ? a.Next + 1 : 0});
            columnEntries.push_back({a.What, uint32_t(a.Cur), uint32_t(b.Cur), uint32_t(a.Next), low(a.W0), high(a.W0), low(a.W1), high(a.W1)});
        }
        for (size_t r = 0; same && r < rows.size(); r++)
        {
            const auto& row = rows[r];
            int line = (row.Source - rows[0].Source) / srcPitch;
            bool twoRows = row.Kind == Enlarge32Row::Two || row.Kind == Enlarge32Row::WholeTwo;
            same = line * srcPitch == row.Source - rows[0].Source && row.Target == rows[0].Target + int(r) * dstPitch;
            lines = std::max(lines, line + (twoRows ? 2 : 1));
            uint64_t a = twoRows ? row.Upper : row.Weight;
            rowEntries.push_back({uint32_t(row.Kind), uint32_t(line), low(a), high(a), low(row.Lower), high(row.Lower), 0, 0});
        }
        if (same && width <= sourcePixels)
        {
            if (!Enlarge32OnGpu(rowEntries, columnEntries, width, lines, rows[0].Source, srcPitch, rows[0].Target, dstPitch))
                GpuFailed(Routine);
            else if (!GpuCheck)
                return true;
        }
    }
    bool direct = apart && srcPitch > 0 && dstPitch >= outPixels * 4 && !rows.empty() && srcFrom >= 0 && dstFrom >= 0 && srcReadEnd > srcFrom &&
                  srcReadEnd - srcFrom <= INT32_MAX && dstTo > dstFrom && dstTo - dstFrom <= INT32_MAX &&
                  IsContiguous(int(srcFrom), int(srcReadEnd - srcFrom)) && IsContiguous(int(dstFrom), int(dstTo - dstFrom));
    const uint8_t* srcBase = direct ? Bytes(int(srcFrom), int(srcReadEnd - srcFrom)) : nullptr;
    uint8_t* dstBase = direct ? Bytes(int(dstFrom), int(dstTo - dstFrom)) : nullptr;
    auto runRows = [&](int from, int to) {
        auto& scratch = t_enlarge32Scratch;
        size_t mixedBytes = size_t(sourcePixels) * 4;
        if (scratch.Mixed.size() < mixedBytes)
            scratch.Mixed.resize(mixedBytes);
        if (!direct || level == Simd::Level::Plain || !columnsOne.Valid || !colsTwo.Valid || verify)
        {
            if (scratch.Upper.size() < size_t(sourcePixels))
                scratch.Upper.resize(size_t(sourcePixels));
            if (scratch.Lower.size() < size_t(sourcePixels))
                scratch.Lower.resize(size_t(sourcePixels));
            if (scratch.Output.size() < size_t(outPixels))
                scratch.Output.resize(size_t(outPixels));
        }
        size_t outBytes = size_t(outPixels) * 4;
        for (size_t r = size_t(from); r < size_t(to); r++)
        {
            const auto& row = rows[r];
            bool twoRows = row.Kind == Enlarge32Row::Two || row.Kind == Enlarge32Row::WholeTwo;
            const Enlarge32Columns& cols = twoRows ? colsTwo : columnsOne;
            if (direct)
            {
                const uint8_t* upperPtr = srcBase + (row.Source - srcFrom);
                const uint8_t* lowerPtr = twoRows ? srcBase + (row.Source + srcPitch - srcFrom) : nullptr;
                uint8_t* dstPtr = dstBase + (row.Target - dstFrom);
                bool repeated = r > size_t(from) && row.Kind == Enlarge32Row::WholeSingle && rows[r - 1].Kind == Enlarge32Row::WholeSingle &&
                                row.Source == rows[r - 1].Source;
                bool usedFast = false;
                if (repeated)
                {
                    std::memcpy(dstPtr, dstBase + (rows[r - 1].Target - dstFrom), outBytes);
                    usedFast = cols.Valid && level != Simd::Level::Plain;
                }
                else
                {
                    usedFast = Enlarge32RowFast(level, cols, row, upperPtr, lowerPtr, scratch.Mixed.data(), dstPtr, outPixels);
                    if (!usedFast)
                    {
                        std::memcpy(scratch.Upper.data(), upperPtr, size_t(sourcePixels) * 4);
                        if (twoRows)
                            std::memcpy(scratch.Lower.data(), lowerPtr, size_t(sourcePixels) * 4);
                        Enlarge32Walk(table, row, scratch.Upper.data(), scratch.Lower.data(), scratch.Output.data());
                        std::memcpy(dstPtr, scratch.Output.data(), outBytes);
                    }
                }
                if (usedFast && verify)
                {
                    std::memcpy(scratch.Upper.data(), upperPtr, size_t(sourcePixels) * 4);
                    if (twoRows)
                        std::memcpy(scratch.Lower.data(), lowerPtr, size_t(sourcePixels) * 4);
                    scratch.Check.assign(size_t(outPixels), 0);
                    Enlarge32Walk(table, row, scratch.Upper.data(), scratch.Lower.data(), scratch.Check.data());
                    if (std::memcmp(scratch.Check.data(), dstPtr, outBytes) != 0)
                    {
                        static std::atomic<int> told{0};
                        if (told++ < 5)
                            std::printf("  [vectors] enlarge32 (%s) differs from the walk: row %zu of %zu, %d pixels\n", Simd::Name(level), r,
                                        rows.size(), outPixels);
                        std::memcpy(dstPtr, scratch.Check.data(), outBytes);
                    }
                }
                continue;
            }
            ReadBytes(row.Source, reinterpret_cast<uint8_t*>(scratch.Upper.data()), sourcePixels * 4);
            if (twoRows)
                ReadBytes(row.Source + srcPitch, reinterpret_cast<uint8_t*>(scratch.Lower.data()), sourcePixels * 4);
            if (!Enlarge32RowFast(level, cols, row, reinterpret_cast<const uint8_t*>(scratch.Upper.data()),
                                  reinterpret_cast<const uint8_t*>(scratch.Lower.data()), scratch.Mixed.data(),
                                  reinterpret_cast<uint8_t*>(scratch.Output.data()), outPixels))
                Enlarge32Walk(table, row, scratch.Upper.data(), scratch.Lower.data(), scratch.Output.data());
            else if (verify)
            {
                scratch.Check.assign(size_t(outPixels), 0);
                Enlarge32Walk(table, row, scratch.Upper.data(), scratch.Lower.data(), scratch.Check.data());
                if (std::memcmp(scratch.Check.data(), scratch.Output.data(), outBytes) != 0)
                {
                    static std::atomic<int> told{0};
                    if (told++ < 5)
                        std::printf("  [vectors] enlarge32 (%s) differs from the walk: row %zu of %zu, %d pixels\n", Simd::Name(level), r, rows.size(),
                                    outPixels);
                    scratch.Output.swap(scratch.Check);
                }
            }
            WriteBytes(row.Target, reinterpret_cast<const uint8_t*>(scratch.Output.data()), outPixels * 4);
        }
    };
    if (apart && srcPitch > 0 && dstPitch > 0)
        ParallelRows::For(int(rows.size()), int64_t(rows.size()) * outPixels, runRows);
    else
        runRows(0, int(rows.size()));
    GpuDone(Routine);
    return true;
}

} // namespace openshiina::scripting
