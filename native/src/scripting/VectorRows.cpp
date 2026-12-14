#include "scripting/VectorRows.h"

#include <algorithm>
#include <atomic>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <cstring>
#include <string_view>

#if defined(__aarch64__)
#include <arm_neon.h>
#endif

namespace openshiina::scripting {

namespace Simd {

Level Best()
{
    static const Level level = [] {
        // OPENSHIINA_SIMD=plain / sse2 (or neon) / avx2: no better than that (tests)
        Level most = Level::Avx2;
        if (const char* text = std::getenv("OPENSHIINA_SIMD"))
        {
            std::string_view v = text;
            most = v == "plain" ? Level::Plain : v == "sse2" || v == "neon" ? Level::V16 : Level::Avx2;
        }
#if defined(OPENSHIINA_AVX2)
        __builtin_cpu_init();
        Level here = __builtin_cpu_supports("avx2") ? Level::Avx2 : Level::V16;
#elif defined(OPENSHIINA_VECTORS)
        Level here = Level::V16;
#else
        Level here = Level::Plain;
#endif
        return std::min(most, here);
    }();
    return level;
}

const char* Name(Level level)
{
    switch (level)
    {
    case Level::Avx2: return "avx2";
#if defined(__aarch64__) || defined(__ARM_NEON)
    case Level::V16: return "neon";
#else
    case Level::V16: return "sse2";
#endif
    default: return "plain";
    }
}

} // namespace Simd

namespace VectorRows {

namespace {

// ---- The plain loops (the bytes the x86 code gives) ----

void Blend32Plain(uint8_t* output, const uint8_t* rowA, const uint8_t* rowB, int bytes, uint32_t w, uint32_t w2)
{
    for (int p = 0; p < bytes; p += 4)
    {
        bool aClear = rowA[p] == 0, bClear = rowB[p] == 0;
        for (int k = 0; k < 4; k++)
        {
            uint32_t va = aClear && k > 0 ? rowB[p + k] : rowA[p + k];
            uint32_t vb = bClear && k > 0 ? rowA[p + k] : rowB[p + k];
            uint32_t sum = (va * w + vb * w2) & 0xFFFF;
            output[p + k] = uint8_t(std::min(255u, sum >> 8));
        }
    }
}

void Shift32Plain(uint8_t* output, const uint8_t* top, const uint8_t* bottom, int bytes, uint32_t w00, uint32_t w01, uint32_t w10, uint32_t w11)
{
    for (int k = 0; k < bytes; k++)
        output[k] = uint8_t(uint16_t(top[k] * w00 + top[k + 4] * w01 + bottom[k] * w10 + bottom[k + 4] * w11) >> 8);
}

void RuleAlphaPlain(uint8_t* output, const uint8_t* rowM, int bytes, bool invert, uint16_t q, uint16_t bias, int16_t max, int16_t min)
{
    for (int p = 0; p < bytes; p += 4)
    {
        int16_t m = int16_t(invert ? 255 - rowM[p + 3] : rowM[p + 3]);
        bool belowMax = max > m, inside = belowMax && m > min;
        int s = output[p];
        uint16_t w = inside ? uint16_t(m - bias) : uint16_t(0);
        int product = int16_t(uint16_t(uint32_t(w) * q)) * s;
        uint32_t v = uint32_t(product) >> 15;
        output[p] = uint8_t(v | (belowMax ? 0u : uint32_t(s)));
    }
}

void MaskByte0Plain(uint8_t* row, const uint8_t* mask, int bytes)
{
    for (int x = 0; x < bytes; x += 4)
        row[x] = uint8_t(row[x] * (mask[x + 1] + 1) >> 8);
}

void OverPixelsPlain(int n, const uint8_t* source, uint8_t* dst)
{
    for (int i = 0; i < n; i++, source += 4, dst += 4)
    {
        uint32_t s, d;
        std::memcpy(&s, source, 4);
        std::memcpy(&d, dst, 4);
        d = Over(d, s);
        std::memcpy(dst, &d, 4);
    }
}

void BlendByte(uint8_t* at, int source, int alpha)
{
    int d = *at;
    *at = uint8_t(((source - d) * alpha >> 8) + d);
}

void AlphaPixelsPlain(int n, const uint8_t* in, uint8_t* out, const uint8_t* table)
{
    for (int i = 0; i < n; i++, in += 4, out += 3)
    {
        int alpha = table ? table[in[0]] : in[0];
        if (alpha == 0xFF)
        {
            out[0] = in[1];
            out[1] = in[2];
            out[2] = in[3];
        }
        else if (alpha != 0)
        {
            BlendByte(out, in[1], alpha);
            BlendByte(out + 1, in[2], alpha);
            BlendByte(out + 2, in[3], alpha);
        }
    }
}

void ColourAlphaPlain(int n, uint8_t* out, uint8_t b, uint8_t g, uint8_t r, int alpha)
{
    for (int i = 0; i < n; i++, out += 3)
    {
        BlendByte(out, b, alpha);
        BlendByte(out + 1, g, alpha);
        BlendByte(out + 2, r, alpha);
    }
}

// ---- The same as vectors of L bytes; each returns how many bytes it did (the rest: the plain loop) ----

#ifdef OPENSHIINA_VECTORS

template <int L>
[[gnu::always_inline]] inline int Blend32Vectors(uint8_t* out, const uint8_t* a, const uint8_t* b, int bytes, uint32_t w, uint32_t w2)
{
    using U8 = typename Simd::Lanes<L>::U8;
    using U32 = typename Simd::Lanes<L>::U32;
    using Wide = typename Simd::Lanes<L>::Wide16;
    int p = 0;
    for (; p + L <= bytes; p += L)
    {
        U8 va, vb;
        std::memcpy(&va, a + p, L);
        std::memcpy(&vb, b + p, L);
        // a pixel whose first byte is 0 takes the other one's other three bytes
        U8 ma = (U8)((U32)(((U32)va & 0xFFu) == 0u) & 0xFFFFFF00u);
        U8 mb = (U8)((U32)(((U32)vb & 0xFFu) == 0u) & 0xFFFFFF00u);
        U8 xa = (va & ~ma) | (vb & ma);
        U8 xb = (vb & ~mb) | (va & mb);
        Wide sum = __builtin_convertvector(xa, Wide) * uint16_t(w) + __builtin_convertvector(xb, Wide) * uint16_t(w2);
        U8 r = __builtin_convertvector(sum >> 8, U8);
        std::memcpy(out + p, &r, L);
    }
    return p;
}

template <int L>
[[gnu::always_inline]] inline int Shift32Vectors(uint8_t* out, const uint8_t* top, const uint8_t* bottom, int bytes, uint32_t w00, uint32_t w01,
                                                 uint32_t w10, uint32_t w11)
{
    using U8 = typename Simd::Lanes<L>::U8;
    using Wide = typename Simd::Lanes<L>::Wide16;
    int p = 0;
    for (; p + L <= bytes; p += L)
    {
        U8 t0, t1, b0, b1;
        std::memcpy(&t0, top + p, L);
        std::memcpy(&t1, top + p + 4, L);
        std::memcpy(&b0, bottom + p, L);
        std::memcpy(&b1, bottom + p + 4, L);
        Wide sum = __builtin_convertvector(t0, Wide) * uint16_t(w00) + __builtin_convertvector(t1, Wide) * uint16_t(w01)
                   + __builtin_convertvector(b0, Wide) * uint16_t(w10) + __builtin_convertvector(b1, Wide) * uint16_t(w11);
        U8 r = __builtin_convertvector(sum >> 8, U8);
        std::memcpy(out + p, &r, L);
    }
    return p;
}

template <int L>
[[gnu::always_inline]] inline int RuleAlphaVectors(uint8_t* out, const uint8_t* mask, int bytes, bool invert, uint16_t q, uint16_t bias,
                                                   int16_t max, int16_t min)
{
    using U32 = typename Simd::Lanes<L>::U32;
    using I32 = typename Simd::Lanes<L>::I32;
    int p = 0;
    for (; p + L <= bytes; p += L)
    {
        U32 o, mk;
        std::memcpy(&o, out + p, L);
        std::memcpy(&mk, mask + p, L);
        I32 m = (I32)(mk >> 24);
        if (invert)
            m = 255 - m;
        I32 belowMax = int32_t(max) > m;
        I32 inside = belowMax & (m > int32_t(min));
        I32 s = (I32)(o & 0xFFu);
        U32 w = (U32)((m - int32_t(bias)) & inside) & 0xFFFFu;
        U32 wq = (w * uint32_t(q)) & 0xFFFFu;
        I32 product = ((I32)(wq ^ 0x8000u) - 0x8000) * s;
        U32 v = ((U32)product >> 15) | (U32)(s & ~belowMax);
        o = (o & 0xFFFFFF00u) | (v & 0xFFu);
        std::memcpy(out + p, &o, L);
    }
    return p;
}

template <int L>
[[gnu::always_inline]] inline int MaskByte0Vectors(uint8_t* row, const uint8_t* mask, int bytes)
{
    using U32 = typename Simd::Lanes<L>::U32;
    int p = 0;
    for (; p + L <= bytes; p += L)
    {
        U32 r, m;
        std::memcpy(&r, row + p, L);
        std::memcpy(&m, mask + p, L);
        U32 n = ((r & 0xFFu) * (((m >> 8) & 0xFFu) + 1u)) >> 8;
        r = (r & 0xFFFFFF00u) | n;
        std::memcpy(row + p, &r, L);
    }
    return p;
}

/// v made the colour bytes of each 16-byte part's four (alpha, b, g, r) pixels, then its last 4
/// bytes of no use; and each pixel's alpha for its three bytes (byte shuffles inside each 16-byte
/// part: SSSE3's pshufb, AVX2's vpshufb, NEON's tbl; in place, no vector returned)
template <int L>
[[gnu::always_inline]] inline void ColourBytes(typename Simd::Lanes<L>::U8& v)
{
#if defined(__clang__)
    if constexpr (L == 16)
        v = __builtin_shufflevector(v, v, 1, 2, 3, 5, 6, 7, 9, 10, 11, 13, 14, 15, 0, 0, 0, 0);
    else
        v = __builtin_shufflevector(v, v, 1, 2, 3, 5, 6, 7, 9, 10, 11, 13, 14, 15, 0, 0, 0, 0, 17, 18, 19, 21, 22, 23, 25, 26, 27, 29, 30, 31, 16,
                                       16, 16, 16);
#else
    using U8 = typename Simd::Lanes<L>::U8;
    if constexpr (L == 16)
    {
        const U8 m = {1, 2, 3, 5, 6, 7, 9, 10, 11, 13, 14, 15, 0, 0, 0, 0};
        v = __builtin_shuffle(v, m);
    }
    else
    {
        const U8 m = {1, 2, 3, 5, 6, 7, 9, 10, 11, 13, 14, 15, 0, 0, 0, 0, 17, 18, 19, 21, 22, 23, 25, 26, 27, 29, 30, 31, 16, 16, 16, 16};
        v = __builtin_shuffle(v, m);
    }
#endif
}

template <int L>
[[gnu::always_inline]] inline void AlphaBytes(typename Simd::Lanes<L>::U8& v)
{
#if defined(__clang__)
    if constexpr (L == 16)
        v = __builtin_shufflevector(v, v, 0, 0, 0, 4, 4, 4, 8, 8, 8, 12, 12, 12, 0, 0, 0, 0);
    else
        v = __builtin_shufflevector(v, v, 0, 0, 0, 4, 4, 4, 8, 8, 8, 12, 12, 12, 0, 0, 0, 0, 16, 16, 16, 20, 20, 20, 24, 24, 24, 28, 28, 28, 16, 16,
                                       16, 16);
#else
    using U8 = typename Simd::Lanes<L>::U8;
    if constexpr (L == 16)
    {
        const U8 m = {0, 0, 0, 4, 4, 4, 8, 8, 8, 12, 12, 12, 0, 0, 0, 0};
        v = __builtin_shuffle(v, m);
    }
    else
    {
        const U8 m = {0, 0, 0, 4, 4, 4, 8, 8, 8, 12, 12, 12, 0, 0, 0, 0, 16, 16, 16, 20, 20, 20, 24, 24, 24, 28, 28, 28, 16, 16, 16, 16};
        v = __builtin_shuffle(v, m);
    }
#endif
}

/// AlphaPixels L / 4 pixels at a time (the C# player's AlphaPixelsVector): all clear, all opaque,
/// or (s a + d (256 - a)) >> 8 in 16-bit lanes (the same number as BlendByte's), the opaque ones
/// copied. Each 16-byte part writes 12 bytes and reads 16 of out: the loop stops while 2 pixels
/// are left past the step. The pixels done
template <int L>
[[gnu::always_inline]] inline int AlphaPixelsVectors(int n, const uint8_t* in, uint8_t* out, const uint8_t* table)
{
    using U8 = typename Simd::Lanes<L>::U8;
    using U32 = typename Simd::Lanes<L>::U32;
    using Wide = typename Simd::Lanes<L>::Wide16;
    constexpr int P = L / 4;
    int i = 0;
    for (; i + P + 2 <= n; i += P, in += L, out += 3 * P)
    {
        U8 v;
        std::memcpy(&v, in, L);
        U32 lanes;
        if (table)
        {
            uint32_t alphas[P];
            for (int k = 0; k < P; k++)
                alphas[k] = table[in[4 * k]];
            std::memcpy(&lanes, alphas, L);
        }
        else
            lanes = (U32)v & 0xFFu;
        uint32_t any = 0, all = 0xFF;
        for (int k = 0; k < P; k++)
        {
            any |= lanes[k];
            all &= lanes[k];
        }
        if (any == 0)
            continue;
        U8 colours = v;
        ColourBytes<L>(colours);
        if (all != 0xFF)
        {
            U8 picture;
            for (int part = 0; part < L; part += 16)
                std::memcpy(reinterpret_cast<uint8_t*>(&picture) + part, out + part / 16 * 12, 16);
            U8 a = (U8)lanes;
            AlphaBytes<L>(a);
            Wide wa = __builtin_convertvector(a, Wide);
            Wide mixed = (__builtin_convertvector(colours, Wide) * wa + __builtin_convertvector(picture, Wide) * (uint16_t(256) - wa)) >> 8;
            U8 opaque = (U8)(a == 0xFF);
            colours = (colours & opaque) | (__builtin_convertvector(mixed, U8) & ~opaque);
        }
        for (int part = 0; part < L; part += 16)
            std::memcpy(out + part / 16 * 12, reinterpret_cast<const uint8_t*>(&colours) + part, 12);
    }
    return i;
}

/// OverPixels L / 4 pixels at a time: a source alpha of 0 keeps the pixel, 255 or a clear pixel
/// takes the source's - nearly all the games' pixels; a step with any pixel to mix is done a pixel
/// at a time (Over). The pixels done
template <int L>
[[gnu::always_inline]] inline int OverPixelsVectors(int n, const uint8_t* source, uint8_t* dst)
{
    using U32 = typename Simd::Lanes<L>::U32;
    constexpr int P = L / 4;
    int i = 0;
    for (; i + P <= n; i += P, source += L, dst += L)
    {
        U32 s, d;
        std::memcpy(&s, source, L);
        std::memcpy(&d, dst, L);
        U32 sa = s & 0xFFu, da = d & 0xFFu;
        U32 keep = (U32)(sa == 0u);
        U32 take = (U32)((sa == 0xFFu) | (da == 0u)) & ~keep;
        uint32_t mix = 0;
        for (int k = 0; k < P; k++)
            mix |= ~(keep[k] | take[k]);
        if (mix != 0)
        {
            for (int k = 0; k < P; k++)
                d[k] = Over(d[k], s[k]);
        }
        else
            d = (s & take) | (d & ~take);
        std::memcpy(dst, &d, L);
    }
    return i;
}

/// ColourAlpha 3 L bytes at a time (L pixels; the colour's bytes come round to the same places):
/// (c a + d (256 - a)) >> 8 on each byte. The pixels done
template <int L>
[[gnu::always_inline]] inline int ColourAlphaVectors(int n, uint8_t* out, uint8_t b, uint8_t g, uint8_t r, int alpha)
{
    using U8 = typename Simd::Lanes<L>::U8;
    using Wide = typename Simd::Lanes<L>::Wide16;
    uint16_t scaled[3 * L];
    const uint8_t colour[3] = {b, g, r};
    for (int q = 0; q < 3 * L; q++)
        scaled[q] = uint16_t(colour[q % 3] * alpha);
    Wide k[3];
    for (int j = 0; j < 3; j++)
        std::memcpy(&k[j], scaled + j * L, 2 * L);
    uint16_t rest = uint16_t(256 - alpha);
    int bytes = n * 3, at = 0;
    for (; at + 3 * L <= bytes; at += 3 * L)
        for (int j = 0; j < 3; j++)
        {
            U8 p;
            std::memcpy(&p, out + at + j * L, L);
            U8 m = __builtin_convertvector((__builtin_convertvector(p, Wide) * rest + k[j]) >> 8, U8);
            std::memcpy(out + at + j * L, &m, L);
        }
    return at / 3;
}

#if defined(OPENSHIINA_AVX2)
// (SSE2 alone has no byte shuffle: the 16-byte AlphaPixels takes SSSE3's)
[[gnu::target("ssse3")]] int AlphaPixelsSsse3(int n, const uint8_t* in, uint8_t* out, const uint8_t* table)
{
    return AlphaPixelsVectors<16>(n, in, out, table);
}
#endif

#ifdef OPENSHIINA_AVX2
[[gnu::target("avx2")]] int AlphaPixelsAvx2(int n, const uint8_t* in, uint8_t* out, const uint8_t* table)
{
    return AlphaPixelsVectors<32>(n, in, out, table);
}
[[gnu::target("avx2")]] int OverPixelsAvx2(int n, const uint8_t* source, uint8_t* dst) { return OverPixelsVectors<32>(n, source, dst); }
[[gnu::target("avx2")]] int ColourAlphaAvx2(int n, uint8_t* out, uint8_t b, uint8_t g, uint8_t r, int alpha)
{
    return ColourAlphaVectors<32>(n, out, b, g, r, alpha);
}
[[gnu::target("avx2")]] int Blend32Avx2(uint8_t* out, const uint8_t* a, const uint8_t* b, int bytes, uint32_t w, uint32_t w2)
{
    return Blend32Vectors<32>(out, a, b, bytes, w, w2);
}
[[gnu::target("avx2")]] int Shift32Avx2(uint8_t* out, const uint8_t* top, const uint8_t* bottom, int bytes, uint32_t w00, uint32_t w01, uint32_t w10,
                                        uint32_t w11)
{
    return Shift32Vectors<32>(out, top, bottom, bytes, w00, w01, w10, w11);
}
[[gnu::target("avx2")]] int RuleAlphaAvx2(uint8_t* out, const uint8_t* mask, int bytes, bool invert, uint16_t q, uint16_t bias, int16_t max,
                                          int16_t min)
{
    return RuleAlphaVectors<32>(out, mask, bytes, invert, q, bias, max, min);
}
[[gnu::target("avx2")]] int MaskByte0Avx2(uint8_t* row, const uint8_t* mask, int bytes) { return MaskByte0Vectors<32>(row, mask, bytes); }
#endif

#endif

/// OPENSHIINA_VERIFY_VECTORS=1: every vector row done again by the plain loop and compared (the plain
/// loop's bytes kept; the first differences told)
bool Verify()
{
    static const bool verify = [] {
        const char* v = std::getenv("OPENSHIINA_VERIFY_VECTORS");
        return v && std::string_view(v) == "1";
    }();
    return verify;
}

void Differs(const char* kernel, Simd::Level level, int bytes)
{
    static std::atomic<int> told{0};
    if (told++ < 5)
        std::printf("  [vectors] %s (%s) differs from the plain loop (%d bytes)\n", kernel, Simd::Name(level), bytes);
}

} // namespace

static void Blend32Run(Simd::Level level, uint8_t* out, const uint8_t* a, const uint8_t* b, int bytes, uint32_t w, uint32_t w2)
{
    int done = 0;
#ifdef OPENSHIINA_AVX2
    if (level == Simd::Level::Avx2)
        done = Blend32Avx2(out, a, b, bytes, w, w2);
    else
#endif
#ifdef OPENSHIINA_VECTORS
        if (level != Simd::Level::Plain)
        done = Blend32Vectors<16>(out, a, b, bytes, w, w2);
#endif
    (void)level;
    Blend32Plain(out + done, a + done, b + done, bytes - done, w, w2);
}

static void Shift32Run(Simd::Level level, uint8_t* out, const uint8_t* top, const uint8_t* bottom, int bytes, uint32_t w00, uint32_t w01, uint32_t w10,
             uint32_t w11)
{
    int done = 0;
#ifdef OPENSHIINA_AVX2
    if (level == Simd::Level::Avx2)
        done = Shift32Avx2(out, top, bottom, bytes, w00, w01, w10, w11);
    else
#endif
#ifdef OPENSHIINA_VECTORS
        if (level != Simd::Level::Plain)
        done = Shift32Vectors<16>(out, top, bottom, bytes, w00, w01, w10, w11);
#endif
    (void)level;
    Shift32Plain(out + done, top + done, bottom + done, bytes - done, w00, w01, w10, w11);
}

static void RuleAlphaRun(Simd::Level level, uint8_t* out, const uint8_t* mask, int bytes, bool invert, uint16_t q, uint16_t bias, int16_t max, int16_t min)
{
    int done = 0;
#ifdef OPENSHIINA_AVX2
    if (level == Simd::Level::Avx2)
        done = RuleAlphaAvx2(out, mask, bytes, invert, q, bias, max, min);
    else
#endif
#ifdef OPENSHIINA_VECTORS
        if (level != Simd::Level::Plain)
        done = RuleAlphaVectors<16>(out, mask, bytes, invert, q, bias, max, min);
#endif
    (void)level;
    RuleAlphaPlain(out + done, mask + done, bytes - done, invert, q, bias, max, min);
}

static void MaskByte0Run(Simd::Level level, uint8_t* row, const uint8_t* mask, int bytes)
{
    int done = 0;
#ifdef OPENSHIINA_AVX2
    if (level == Simd::Level::Avx2)
        done = MaskByte0Avx2(row, mask, bytes);
    else
#endif
#ifdef OPENSHIINA_VECTORS
        if (level != Simd::Level::Plain)
        done = MaskByte0Vectors<16>(row, mask, bytes);
#endif
    (void)level;
    MaskByte0Plain(row + done, mask + done, bytes - done);
}

static void AlphaPixelsRun(Simd::Level level, int n, const uint8_t* in, uint8_t* out, const uint8_t* table)
{
    int done = 0;
#ifdef OPENSHIINA_AVX2
    static const bool ssse3 = [] {
        __builtin_cpu_init();
        return __builtin_cpu_supports("ssse3") != 0;
    }();
    if (level == Simd::Level::Avx2)
        done = AlphaPixelsAvx2(n, in, out, table);
    else if (level == Simd::Level::V16 && ssse3)
        done = AlphaPixelsSsse3(n, in, out, table);
#elif defined(OPENSHIINA_VECTORS)
    if (level != Simd::Level::Plain)
        done = AlphaPixelsVectors<16>(n, in, out, table);
#endif
    (void)level;
    AlphaPixelsPlain(n - done, in + done * 4, out + done * 3, table);
}

namespace {

/// 2^24 / a for each a of Over (its division done once).
struct Inverses
{
    uint32_t Of[256] = {};
    constexpr Inverses()
    {
        for (uint32_t a = 1; a < 256; a++)
            Of[a] = 0x1000000 / a;
    }
};
constexpr Inverses kInverses;

} // namespace

uint32_t Over(uint32_t dst, uint32_t source)
{
    // FUN_004436F0's blend: a = 255 - (255 - sa)(255 - da)/255 as (0xFE01 - (255 - sa)(255 - da))
    // * 0x10203 >> 24, each channel (s sa 255 + (255 - sa) da d) * (2^24 / a) >> 32
    uint32_t sa = source & 0xFF;
    if (sa == 0)
        return dst;
    uint32_t da = dst & 0xFF;
    if (sa == 0xFF || da == 0)
        return source;
    uint32_t a = ((0xFE01 - (0xFF - sa) * (0xFF - da)) * 0x10203) >> 24;
    if (a == 0)
        return dst & 0xFFFFFF00;
    uint32_t inverse = kInverses.Of[a], result = a;
    for (int k = 8; k <= 24; k += 8)
    {
        uint32_t s = (source >> k) & 0xFF, d = (dst >> k) & 0xFF;
        uint32_t sum = s * sa * 0xFF + (0xFF - sa) * da * d;
        result |= uint32_t(uint64_t(sum) * inverse >> 32) << k;
    }
    return result;
}

static void OverPixelsRun(Simd::Level level, int n, const uint8_t* source, uint8_t* dst)
{
    int done = 0;
#ifdef OPENSHIINA_AVX2
    if (level == Simd::Level::Avx2)
        done = OverPixelsAvx2(n, source, dst);
    else
#endif
#ifdef OPENSHIINA_VECTORS
        if (level != Simd::Level::Plain)
        done = OverPixelsVectors<16>(n, source, dst);
#endif
    (void)level;
    OverPixelsPlain(n - done, source + done * 4, dst + done * 4);
}

void OverPixels(Simd::Level level, int n, const uint8_t* source, uint8_t* dst)
{
    std::vector<uint8_t> plain;
    if (Verify() && level != Simd::Level::Plain)
        plain.assign(dst, dst + std::max(n, 0) * 4);
    OverPixelsRun(level, n, source, dst);
    if (!plain.empty())
    {
        OverPixelsRun(Simd::Level::Plain, n, source, plain.data());
        if (std::memcmp(plain.data(), dst, plain.size()) != 0)
        {
            Differs("0562 over", level, n * 4);
            std::memcpy(dst, plain.data(), plain.size());
        }
    }
}

static void ColourAlphaRun(Simd::Level level, int n, uint8_t* out, uint8_t b, uint8_t g, uint8_t r, int alpha)
{
    int done = 0;
#ifdef OPENSHIINA_AVX2
    if (level == Simd::Level::Avx2)
        done = ColourAlphaAvx2(n, out, b, g, r, alpha);
    else
#endif
#ifdef OPENSHIINA_VECTORS
        if (level != Simd::Level::Plain)
        done = ColourAlphaVectors<16>(n, out, b, g, r, alpha);
#endif
    (void)level;
    ColourAlphaPlain(n - done, out + done * 3, b, g, r, alpha);
}

void AlphaPixels(Simd::Level level, int n, const uint8_t* in, uint8_t* out, const uint8_t* table)
{
    std::vector<uint8_t> plain;
    if (Verify() && level != Simd::Level::Plain)
        plain.assign(out, out + std::max(n, 0) * 3);
    AlphaPixelsRun(level, n, in, out, table);
    if (!plain.empty())
    {
        AlphaPixelsRun(Simd::Level::Plain, n, in, plain.data(), table);
        if (std::memcmp(plain.data(), out, plain.size()) != 0)
        {
            Differs("04C4 alpha pixels", level, n * 3);
            std::memcpy(out, plain.data(), plain.size());
        }
    }
}

void ColourAlpha(Simd::Level level, int n, uint8_t* out, uint8_t b, uint8_t g, uint8_t r, int alpha)
{
    std::vector<uint8_t> plain;
    if (Verify() && level != Simd::Level::Plain)
        plain.assign(out, out + std::max(n, 0) * 3);
    ColourAlphaRun(level, n, out, b, g, r, alpha);
    if (!plain.empty())
    {
        ColourAlphaRun(Simd::Level::Plain, n, plain.data(), b, g, r, alpha);
        if (std::memcmp(plain.data(), out, plain.size()) != 0)
        {
            Differs("04C4 colour alpha", level, n * 3);
            std::memcpy(out, plain.data(), plain.size());
        }
    }
}

void Blend32(Simd::Level level, uint8_t* out, const uint8_t* a, const uint8_t* b, int bytes, uint32_t w, uint32_t w2)
{
    Blend32Run(level, out, a, b, bytes, w, w2);
    if (Verify() && level != Simd::Level::Plain)
    {
        std::vector<uint8_t> plain(size_t(std::max(bytes, 0)));
        Blend32Run(Simd::Level::Plain, plain.data(), a, b, bytes, w, w2);
        if (std::memcmp(plain.data(), out, plain.size()) != 0)
        {
            Differs("blend32", level, bytes);
            std::memcpy(out, plain.data(), plain.size());
        }
    }
}

void Shift32(Simd::Level level, uint8_t* out, const uint8_t* top, const uint8_t* bottom, int bytes, uint32_t w00, uint32_t w01, uint32_t w10,
             uint32_t w11)
{
    Shift32Run(level, out, top, bottom, bytes, w00, w01, w10, w11);
    if (Verify() && level != Simd::Level::Plain)
    {
        std::vector<uint8_t> plain(size_t(std::max(bytes, 0)));
        Shift32Run(Simd::Level::Plain, plain.data(), top, bottom, bytes, w00, w01, w10, w11);
        if (std::memcmp(plain.data(), out, plain.size()) != 0)
        {
            Differs("shift32", level, bytes);
            std::memcpy(out, plain.data(), plain.size());
        }
    }
}

void RuleAlpha(Simd::Level level, uint8_t* out, const uint8_t* mask, int bytes, bool invert, uint16_t q, uint16_t bias, int16_t max, int16_t min)
{
    std::vector<uint8_t> plain;
    if (Verify() && level != Simd::Level::Plain)
        plain.assign(out, out + std::max(bytes, 0));
    RuleAlphaRun(level, out, mask, bytes, invert, q, bias, max, min);
    if (!plain.empty())
    {
        RuleAlphaRun(Simd::Level::Plain, plain.data(), mask, bytes, invert, q, bias, max, min);
        if (std::memcmp(plain.data(), out, plain.size()) != 0)
        {
            Differs("rulealpha", level, bytes);
            std::memcpy(out, plain.data(), plain.size());
        }
    }
}

void MaskByte0(Simd::Level level, uint8_t* row, const uint8_t* mask, int bytes)
{
    std::vector<uint8_t> plain;
    if (Verify() && level != Simd::Level::Plain)
        plain.assign(row, row + std::max(bytes, 0));
    MaskByte0Run(level, row, mask, bytes);
    if (!plain.empty())
    {
        MaskByte0Run(Simd::Level::Plain, plain.data(), mask, bytes);
        if (std::memcmp(plain.data(), row, plain.size()) != 0)
        {
            Differs("mask byte 0", level, bytes);
            std::memcpy(row, plain.data(), plain.size());
        }
    }
}

// ---- scale32's columns (ScnVm.Scale32.cpp) ----

namespace {

void ScaleColumnsPlain(int from, int to, const int* shape, const ScaleKind* kinds, int count, uint8_t* out)
{
    for (int c = from; c < to; c++)
    {
        int f = shape[4 * c], a = shape[4 * c + 1], b = shape[4 * c + 2];
        uint16_t acc[4] = {};
        for (int k = 0; k < count; k++)
        {
            const ScaleKind& kind = kinds[k];
            uint32_t first = uint16_t(kind.Weights[2 * c]), last = uint16_t(kind.Weights[2 * c + 1]), full = kind.Whole;
            for (int i = 0; i < 4; i++)
            {
                uint32_t whole = 0;
                for (int x = a; x < b; x++)
                    whole += kind.Lanes[4 * x + i];
                acc[i] = uint16_t(acc[i] + kind.Lanes[4 * f + i] * first + (whole & 0xFFFF) * full + kind.Lanes[4 * b + i] * last);
            }
        }
        for (int i = 0; i < 4; i++)
            out[4 * c + i] = uint8_t(acc[i] >> 8);
    }
}

// (three loops with no branch inside: the compiler makes each of them vectors itself - SSE2 /
// AVX2 / NEON at -O3 - faster here than the same written as vector types, 0.47 against 0.89 ms
// a call on Sorcery Jokers' zoom)
void SubpixelMiddlePlain(SubpixelKind kind, const uint8_t* __restrict p, const uint8_t* __restrict q, uint8_t* __restrict out, int bytes, uint16_t w0,
                         uint16_t w1, uint16_t w2, uint16_t w3)
{
    auto clamp = [](uint32_t x) { return uint8_t(x > 255 ? 255 : x); };
    if (kind == SubpixelKind::Across)
        for (int j = 0; j < bytes; j++)
            out[j] = clamp(uint16_t(p[j] * w0 + p[j + 4] * w1) >> 4);
    else if (kind == SubpixelKind::Vertical)
        for (int j = 0; j < bytes; j++)
            out[j] = clamp(uint16_t(p[j] * w0 + q[j] * w2) >> 4);
    else
        for (int j = 0; j < bytes; j++)
            out[j] = clamp(uint16_t(p[j] * w0 + p[j + 4] * w1 + q[j] * w2 + q[j + 4] * w3) >> 8);
}

void SumRowPlain(const uint8_t* row, int bytes, uint16_t* sum, uint8_t* mask)
{
    for (int i = 0; i < bytes; i++)
    {
        sum[i] = uint16_t(sum[i] + row[i]);
        mask[i] &= row[i];
    }
}

/// The words, and into all / any the AND and the OR of each fourth byte's "is 0xFF".
void WidenBytesPlain(const uint8_t* in, int bytes, uint16_t* out, bool& all, bool& any)
{
    for (int i = 0; i < bytes; i++)
    {
        out[i] = in[i];
        if ((i & 3) == 3)
        {
            all &= in[i] == 0xFF;
            any |= in[i] == 0xFF;
        }
    }
}

#ifdef OPENSHIINA_VECTORS

/// L / 8 columns a step (a column's four words loaded as one 64-bit lane).
template <int L>
[[gnu::always_inline]] inline int ScaleColumnsVectors(int from, int to, const int* shape, const ScaleKind* kinds, int count, uint8_t* out)
{
    using U16 = typename Simd::Lanes<L>::U16;
    using U64 = typename Simd::Lanes<L>::U64;
    using Half = typename Simd::Lanes<L>::Half;
    constexpr int Columns = L / 8;
    // (the lanes are put together here, in the function built for the vectors: a lambda returning a
    // 32-byte vector would be built without AVX)
    int c = from;
    for (; c + Columns <= to; c += Columns)
    {
        const int* s = shape + 4 * c;
        U16 acc = {};
        for (int k = 0; k < count; k++)
        {
            const uint16_t* lanes = kinds[k].Lanes;
            const uint16_t* prefix = kinds[k].Prefix;
            const uint64_t* weights = kinds[k].Weights + 2 * c;
            uint64_t f[Columns], l[Columns], pa[Columns], pb[Columns], fw[Columns], lw[Columns];
            for (int j = 0; j < Columns; j++)
            {
                const int* sj = s + 4 * j;
                std::memcpy(&f[j], lanes + 4 * sj[0], 8);
                std::memcpy(&l[j], lanes + 4 * sj[2], 8);
                std::memcpy(&pa[j], prefix + 4 * sj[1], 8);
                std::memcpy(&pb[j], prefix + 4 * sj[2], 8);
                fw[j] = weights[2 * j];
                lw[j] = weights[2 * j + 1];
            }
            U64 vf, vl, va, vb, wf, wl;
            if constexpr (Columns == 2)
            {
                vf = U64{f[0], f[1]};
                vl = U64{l[0], l[1]};
                va = U64{pa[0], pa[1]};
                vb = U64{pb[0], pb[1]};
                wf = U64{fw[0], fw[1]};
                wl = U64{lw[0], lw[1]};
            }
            else
            {
                vf = U64{f[0], f[1], f[2], f[3]};
                vl = U64{l[0], l[1], l[2], l[3]};
                va = U64{pa[0], pa[1], pa[2], pa[3]};
                vb = U64{pb[0], pb[1], pb[2], pb[3]};
                wf = U64{fw[0], fw[1], fw[2], fw[3]};
                wl = U64{lw[0], lw[1], lw[2], lw[3]};
            }
            acc += (U16)vf * (U16)wf + ((U16)vb - (U16)va) * kinds[k].Whole + (U16)vl * (U16)wl;
        }
        Half r = __builtin_convertvector(acc >> 8, Half);
        std::memcpy(out + 4 * c, &r, L / 2);
    }
    return c;
}

template <int L>
[[gnu::always_inline]] inline int SumRowVectors(const uint8_t* row, int bytes, uint16_t* sum, uint8_t* mask)
{
    using U8 = typename Simd::Lanes<L>::U8;
    using Wide = typename Simd::Lanes<L>::Wide16;
    int i = 0;
    for (; i + L <= bytes; i += L)
    {
        U8 v, m;
        Wide s;
        std::memcpy(&v, row + i, L);
        std::memcpy(&m, mask + i, L);
        std::memcpy(&s, sum + i, 2 * L);
        s += __builtin_convertvector(v, Wide);
        m &= v;
        std::memcpy(sum + i, &s, 2 * L);
        std::memcpy(mask + i, &m, L);
    }
    return i;
}

template <int L>
[[gnu::always_inline]] inline int WidenBytesVectors(const uint8_t* in, int bytes, uint16_t* out, bool& all, bool& any)
{
    using U8 = typename Simd::Lanes<L>::U8;
    using Wide = typename Simd::Lanes<L>::Wide16;
    U8 every, some = {};
    std::memset(&every, 0xFF, L);
    int i = 0;
    for (; i + L <= bytes; i += L)
    {
        U8 v;
        std::memcpy(&v, in + i, L);
        Wide w = __builtin_convertvector(v, Wide);
        std::memcpy(out + i, &w, 2 * L);
        U8 full = (U8)(v == 0xFF);
        every &= full;
        some |= full;
    }
    uint8_t e[L], s[L];
    std::memcpy(e, &every, L);
    std::memcpy(s, &some, L);
    if (i > 0)
        for (int k = 3; k < L; k += 4)
        {
            all &= e[k] != 0;
            any |= s[k] != 0;
        }
    return i;
}

#ifdef OPENSHIINA_AVX2
[[gnu::target("avx2")]] int ScaleColumnsAvx2(int from, int to, const int* shape, const ScaleKind* kinds, int count, uint8_t* out)
{
    return ScaleColumnsVectors<32>(from, to, shape, kinds, count, out);
}
[[gnu::target("avx2")]] int SumRowAvx2(const uint8_t* row, int bytes, uint16_t* sum, uint8_t* mask)
{
    return SumRowVectors<32>(row, bytes, sum, mask);
}
[[gnu::target("avx2")]] int WidenBytesAvx2(const uint8_t* in, int bytes, uint16_t* out, bool& all, bool& any)
{
    return WidenBytesVectors<32>(in, bytes, out, all, any);
}
#endif

#endif

void ScaleColumnsRun(Simd::Level level, int from, int to, const int* shape, const ScaleKind* kinds, int count, uint8_t* out)
{
    int done = from;
#ifdef OPENSHIINA_AVX2
    if (level == Simd::Level::Avx2)
        done = ScaleColumnsAvx2(from, to, shape, kinds, count, out);
    else
#endif
#ifdef OPENSHIINA_VECTORS
        if (level != Simd::Level::Plain)
        done = ScaleColumnsVectors<16>(from, to, shape, kinds, count, out);
#endif
    (void)level;
    ScaleColumnsPlain(done, to, shape, kinds, count, out);
}

void SumRowRun(Simd::Level level, const uint8_t* row, int bytes, uint16_t* sum, uint8_t* mask)
{
    int done = 0;
#ifdef OPENSHIINA_AVX2
    if (level == Simd::Level::Avx2)
        done = SumRowAvx2(row, bytes, sum, mask);
    else
#endif
#ifdef OPENSHIINA_VECTORS
        if (level != Simd::Level::Plain)
        done = SumRowVectors<16>(row, bytes, sum, mask);
#endif
    (void)level;
    SumRowPlain(row + done, bytes - done, sum + done, mask + done);
}

int WidenBytesRun(Simd::Level level, const uint8_t* in, int bytes, uint16_t* out)
{
    bool all = true, any = false;
    int done = 0;
#ifdef OPENSHIINA_AVX2
    if (level == Simd::Level::Avx2)
        done = WidenBytesAvx2(in, bytes, out, all, any);
    else
#endif
#ifdef OPENSHIINA_VECTORS
        if (level != Simd::Level::Plain)
        done = WidenBytesVectors<16>(in, bytes, out, all, any);
#endif
    (void)level;
    WidenBytesPlain(in + done, bytes - done, out + done, all, any);
    std::memset(out + bytes, 0, 4 * sizeof(uint16_t));
    return (all ? AllOpaque : 0) | (any ? 0 : NoneOpaque);
}

} // namespace

bool Verifying() { return Verify(); }

void ScaleColumns(Simd::Level level, int from, int to, const int* shape, const ScaleKind* kinds, int count, uint8_t* out)
{
    if (to <= from)
        return;
    ScaleColumnsRun(level, from, to, shape, kinds, count, out);
    if (Verify() && level != Simd::Level::Plain)
    {
        std::vector<uint8_t> plain(size_t(to) * 4);
        ScaleColumnsPlain(from, to, shape, kinds, count, plain.data());
        if (std::memcmp(plain.data() + 4 * from, out + 4 * from, size_t(to - from) * 4) != 0)
        {
            Differs("scale32 columns", level, (to - from) * 4);
            std::memcpy(out + 4 * from, plain.data() + 4 * from, size_t(to - from) * 4);
        }
    }
}

void ScalePrefix(const uint16_t* lanes, int pixels, uint16_t* prefix)
{
#ifdef OPENSHIINA_VECTORS
    typedef uint16_t Pixel __attribute__((vector_size(8)));
    Pixel sum = {};
    std::memcpy(prefix, &sum, 8);
    for (int x = 0; x < pixels; x++)
    {
        Pixel p;
        std::memcpy(&p, lanes + 4 * x, 8);
        sum += p;
        std::memcpy(prefix + 4 * (x + 1), &sum, 8);
    }
#else
    uint16_t sum[4] = {};
    std::memcpy(prefix, sum, 8);
    for (int x = 0; x < pixels; x++)
        for (int i = 0; i < 4; i++)
            prefix[4 * (x + 1) + i] = sum[i] = uint16_t(sum[i] + lanes[4 * x + i]);
#endif
}

void SubpixelMiddle(SubpixelKind kind, const uint8_t* p, const uint8_t* q, uint8_t* out, int n, uint16_t w0, uint16_t w1, uint16_t w2, uint16_t w3)
{
    SubpixelMiddlePlain(kind, p, q, out, std::max(n, 0) * 4, w0, w1, w2, w3);
}

void SumRow(Simd::Level level, const uint8_t* row, int bytes, uint16_t* sum, uint8_t* mask)
{
    std::vector<uint16_t> plainSum;
    std::vector<uint8_t> plainMask;
    if (Verify() && level != Simd::Level::Plain)
    {
        plainSum.assign(sum, sum + std::max(bytes, 0));
        plainMask.assign(mask, mask + std::max(bytes, 0));
    }
    SumRowRun(level, row, bytes, sum, mask);
    if (!plainSum.empty())
    {
        SumRowRun(Simd::Level::Plain, row, bytes, plainSum.data(), plainMask.data());
        if (std::memcmp(plainSum.data(), sum, plainSum.size() * sizeof(uint16_t)) != 0 || std::memcmp(plainMask.data(), mask, plainMask.size()) != 0)
        {
            Differs("scale32 sum", level, bytes);
            std::memcpy(sum, plainSum.data(), plainSum.size() * sizeof(uint16_t));
            std::memcpy(mask, plainMask.data(), plainMask.size());
        }
    }
}

int WidenBytes(Simd::Level level, const uint8_t* in, int bytes, uint16_t* out)
{
    int opaque = WidenBytesRun(level, in, bytes, out);
    if (Verify() && level != Simd::Level::Plain)
    {
        std::vector<uint16_t> plain(size_t(bytes) + 4);
        int plainOpaque = WidenBytesRun(Simd::Level::Plain, in, bytes, plain.data());
        if (plainOpaque != opaque || std::memcmp(plain.data(), out, plain.size() * sizeof(uint16_t)) != 0)
        {
            Differs("scale32 widen", level, bytes);
            std::memcpy(out, plain.data(), plain.size() * sizeof(uint16_t));
            opaque = plainOpaque;
        }
    }
    return opaque;
}

// ---- blur32 (ScnVm.Blur32.cpp) ----

namespace {

uint8_t BlurByte(float f)
{
    int value = f >= -2147483648.0f && f < 2147483648.0f ? int(f) : INT32_MIN;
    return uint8_t(std::clamp(value, 0, 255));
}

inline uint8_t BlurByteInRange(float f)
{
    int value = int(f);
    return uint8_t(value > 255 ? 255 : value);
}

bool BlurSumsInRange(int r) { return r < 2900; }

void Blur32LinePlain(const uint8_t* src, int n, int r, uint8_t* dst, std::vector<int>& line, std::vector<int>& ring)
{
    for (int k = 0; k < n * 4; k++)
        line[size_t(k)] = src[k];
    float scale = 256.0f / float((r + 1) * (r + 1) * 255 + 1);
    int size = 2 * r + 1;
    int s1[4] = {}, s2[4] = {}, s3[4] = {};
    auto at = [](const std::vector<int>& array, int pixel) { return &array[size_t(pixel) * 4]; };
    auto put = [](std::vector<int>& array, int pixel, const int* v) { std::copy(v, v + 4, &array[size_t(pixel) * 4]); };
    const int* first = at(line, 0);
    for (int k = 1; k <= r + 1; k++)
    {
        put(ring, k - 1, first);
        for (int l = 0; l < 4; l++)
        {
            s2[l] += first[l];
            s1[l] += first[l] * k;
        }
    }
    int last = 0;
    for (int j = 1; j <= r; j++)
    {
        if (j <= n - 1)
            last = j;
        const int* v = at(line, last);
        put(ring, r + j, v);
        for (int l = 0; l < 4; l++)
        {
            s3[l] += v[l];
            s1[l] += v[l] * (r + 1 - j);
        }
    }
    last = std::min(r, n - 1);
    int incoming[4];
    std::copy(at(line, last), at(line, last) + 4, incoming);
    int head = r;
    for (int x = 0; x < n; x++)
    {
        int leave = head - r;
        if (leave < 0)
            leave += size;
        head++;
        if (last < n - 1)
        {
            last++;
            std::copy(at(line, last), at(line, last) + 4, incoming);
        }
        if (head >= size)
            head = 0;
        for (int l = 0; l < 4; l++)
            dst[x * 4 + l] = BlurSumsInRange(r) ? BlurByteInRange(float(s1[l]) * scale) : BlurByte(float(s1[l]) * scale);
        int* leaving = &ring[size_t(leave) * 4];
        const int* t = &ring[size_t(head) * 4];
        for (int l = 0; l < 4; l++)
        {
            s1[l] -= s2[l];
            s2[l] -= leaving[l];
            leaving[l] = incoming[l];
            s3[l] += incoming[l];
            s1[l] += s3[l];
        }
        for (int l = 0; l < 4; l++)
        {
            s2[l] += t[l];
            s3[l] -= t[l];
        }
    }
}

void Blur32RowsPlain(const uint8_t* const* srcs, uint8_t* const* dsts, int rows, int n, int r)
{
    std::vector<int> line(size_t(n) * 4), ring(size_t(2 * r + 1) * 4);
    for (int row = 0; row < rows; row++)
        Blur32LinePlain(srcs[row], n, r, dsts[row], line, ring);
}

void Blur32ColumnsPlain(uint8_t* const* rows, int firstLane, int lanes, int h, int r)
{
    int size = 2 * r + 1;
    float scale = 256.0f / float((r + 1) * (r + 1) * 255 + 1);
    std::vector<int> s1(static_cast<size_t>(lanes)), s2(static_cast<size_t>(lanes)), s3(static_cast<size_t>(lanes)),
        incoming(static_cast<size_t>(lanes)), ring(size_t(size) * size_t(lanes));
    auto load = [&](int y) {
        const uint8_t* row = rows[y] + firstLane;
        for (int k = 0; k < lanes; k++)
            incoming[size_t(k)] = row[k];
    };
    load(0);
    for (int k = 1; k <= r + 1; k++)
    {
        std::copy(incoming.begin(), incoming.end(), ring.begin() + ptrdiff_t(k - 1) * lanes);
        for (int i = 0; i < lanes; i++)
        {
            s2[size_t(i)] += incoming[size_t(i)];
            s1[size_t(i)] += incoming[size_t(i)] * k;
        }
    }
    int last = 0;
    for (int j = 1; j <= r; j++)
    {
        if (j <= h - 1)
        {
            last = j;
            load(last);
        }
        std::copy(incoming.begin(), incoming.end(), ring.begin() + ptrdiff_t(r + j) * lanes);
        for (int i = 0; i < lanes; i++)
        {
            s3[size_t(i)] += incoming[size_t(i)];
            s1[size_t(i)] += incoming[size_t(i)] * (r + 1 - j);
        }
    }
    last = std::min(r, h - 1);
    load(last);
    int head = r;
    for (int y = 0; y < h; y++)
    {
        int leave = head - r;
        if (leave < 0)
            leave += size;
        head++;
        if (last < h - 1)
        {
            last++;
            load(last);
        }
        if (head >= size)
            head = 0;
        uint8_t* output = rows[y] + firstLane;
        size_t leaveAt = size_t(leave) * size_t(lanes), headAt = size_t(head) * size_t(lanes);
        if (BlurSumsInRange(r))
            for (size_t i = 0; i < size_t(lanes); i++)
                output[i] = BlurByteInRange(float(s1[i]) * scale);
        else
            for (size_t i = 0; i < size_t(lanes); i++)
                output[i] = BlurByte(float(s1[i]) * scale);
        for (size_t i = 0; i < size_t(lanes); i++)
        {
            s1[i] -= s2[i];
            s2[i] -= ring[leaveAt + i];
            ring[leaveAt + i] = incoming[i];
            s3[i] += incoming[i];
            s1[i] += s3[i];
            int t = ring[headAt + i];
            s2[i] += t;
            s3[i] -= t;
        }
    }
}

#if defined(OPENSHIINA_VECTORS) && !defined(__aarch64__)

[[gnu::always_inline]] inline void Blur32LineVectors16(const uint8_t* src, int n, int r, uint8_t* dst, std::vector<int32_t>& ring)
{
    using I32 = Simd::Lanes<16>::I32;
    typedef float F32 __attribute__((vector_size(16)));
    typedef uint8_t B4 __attribute__((vector_size(4)));
    float scale = 256.0f / float((r + 1) * (r + 1) * 255 + 1);
    int size = 2 * r + 1;
    B4 b;
    std::memcpy(&b, src, 4);
    I32 first = __builtin_convertvector(b, I32);
    I32 s2 = first * (r + 1);
    I32 s1 = first * ((r + 1) * (r + 2) / 2);
    I32 s3 = {};
    int32_t* ringData = ring.data();
    for (int k = 0; k <= r; k++)
        std::memcpy(ringData + size_t(k) * 4, &first, 16);
    int last = 0;
    for (int j = 1; j <= r; j++)
    {
        if (j <= n - 1)
            last = j;
        std::memcpy(&b, src + size_t(last) * 4, 4);
        I32 v = __builtin_convertvector(b, I32);
        std::memcpy(ringData + size_t(r + j) * 4, &v, 16);
        s3 += v;
        s1 += v * (r + 1 - j);
    }
    last = std::min(r, n - 1);
    std::memcpy(&b, src + size_t(last) * 4, 4);
    I32 incoming = __builtin_convertvector(b, I32);
    int head = r;
    for (int x = 0; x < n; x++)
    {
        int leave = head - r;
        if (leave < 0)
            leave += size;
        head++;
        if (last < n - 1)
        {
            last++;
            std::memcpy(&b, src + size_t(last) * 4, 4);
            incoming = __builtin_convertvector(b, I32);
        }
        if (head >= size)
            head = 0;
        F32 f = __builtin_convertvector(s1, F32) * scale;
        I32 q = __builtin_convertvector(f, I32);
        I32 over = q > 255;
        q = (q & ~over) | (255 & over);
        B4 out = __builtin_convertvector(q, B4);
        std::memcpy(dst + size_t(x) * 4, &out, 4);
        I32 leaving, t;
        std::memcpy(&leaving, ringData + size_t(leave) * 4, 16);
        std::memcpy(&t, ringData + size_t(head) * 4, 16);
        std::memcpy(ringData + size_t(leave) * 4, &incoming, 16);
        s1 -= s2;
        s2 -= leaving;
        s3 += incoming;
        s1 += s3;
        s2 += t;
        s3 -= t;
    }
}

/// Two rows at a time in two independent 4-lane int32 vectors (native 128-bit registers on SSE2 and
/// NEON): shares ring indices and loop control without packing bytes across rows.
void Blur32RowsVectors16(const uint8_t* const* srcs, uint8_t* const* dsts, int rows, int n, int r)
{
    using I32 = Simd::Lanes<16>::I32;
    typedef float F32 __attribute__((vector_size(16)));
    typedef uint8_t B4 __attribute__((vector_size(4)));
    float scale = 256.0f / float((r + 1) * (r + 1) * 255 + 1);
    int size = 2 * r + 1;
    std::vector<int32_t> ring(size_t(size) * 8);
    int32_t* ringData = ring.data();
    int row = 0;
    for (; row + 2 <= rows; row += 2)
    {
        const uint8_t* s0 = srcs[row];
        const uint8_t* s1p = srcs[row + 1];
        uint8_t* d0 = dsts[row];
        uint8_t* d1 = dsts[row + 1];
        B4 b0, b1;
        std::memcpy(&b0, s0, 4);
        std::memcpy(&b1, s1p, 4);
        I32 f0 = __builtin_convertvector(b0, I32);
        I32 f1 = __builtin_convertvector(b1, I32);
        I32 s2a = f0 * (r + 1), s2b = f1 * (r + 1);
        int s1Mul = (r + 1) * (r + 2) / 2;
        I32 s1a = f0 * s1Mul, s1b = f1 * s1Mul;
        I32 s3a = {}, s3b = {};
        for (int k = 0; k <= r; k++)
        {
            std::memcpy(ringData + size_t(k) * 8, &f0, 16);
            std::memcpy(ringData + size_t(k) * 8 + 4, &f1, 16);
        }
        int last = 0;
        for (int j = 1; j <= r; j++)
        {
            if (j <= n - 1)
                last = j;
            std::memcpy(&b0, s0 + size_t(last) * 4, 4);
            std::memcpy(&b1, s1p + size_t(last) * 4, 4);
            I32 v0 = __builtin_convertvector(b0, I32);
            I32 v1 = __builtin_convertvector(b1, I32);
            std::memcpy(ringData + size_t(r + j) * 8, &v0, 16);
            std::memcpy(ringData + size_t(r + j) * 8 + 4, &v1, 16);
            int w = r + 1 - j;
            s3a += v0;
            s3b += v1;
            s1a += v0 * w;
            s1b += v1 * w;
        }
        last = std::min(r, n - 1);
        std::memcpy(&b0, s0 + size_t(last) * 4, 4);
        std::memcpy(&b1, s1p + size_t(last) * 4, 4);
        I32 inc0 = __builtin_convertvector(b0, I32);
        I32 inc1 = __builtin_convertvector(b1, I32);
        int head = r;
        for (int x = 0; x < n; x++)
        {
            int leave = head - r;
            if (leave < 0)
                leave += size;
            head++;
            if (last < n - 1)
            {
                last++;
                std::memcpy(&b0, s0 + size_t(last) * 4, 4);
                std::memcpy(&b1, s1p + size_t(last) * 4, 4);
                inc0 = __builtin_convertvector(b0, I32);
                inc1 = __builtin_convertvector(b1, I32);
            }
            if (head >= size)
                head = 0;
            F32 fa = __builtin_convertvector(s1a, F32) * scale;
            F32 fb = __builtin_convertvector(s1b, F32) * scale;
            I32 qa = __builtin_convertvector(fa, I32);
            I32 qb = __builtin_convertvector(fb, I32);
            I32 oa = qa > 255;
            I32 ob = qb > 255;
            qa = (qa & ~oa) | (255 & oa);
            qb = (qb & ~ob) | (255 & ob);
            B4 out0 = __builtin_convertvector(qa, B4);
            B4 out1 = __builtin_convertvector(qb, B4);
            std::memcpy(d0 + size_t(x) * 4, &out0, 4);
            std::memcpy(d1 + size_t(x) * 4, &out1, 4);
            I32 la, lb, ta, tb;
            std::memcpy(&la, ringData + size_t(leave) * 8, 16);
            std::memcpy(&lb, ringData + size_t(leave) * 8 + 4, 16);
            std::memcpy(&ta, ringData + size_t(head) * 8, 16);
            std::memcpy(&tb, ringData + size_t(head) * 8 + 4, 16);
            std::memcpy(ringData + size_t(leave) * 8, &inc0, 16);
            std::memcpy(ringData + size_t(leave) * 8 + 4, &inc1, 16);
            s1a -= s2a;
            s1b -= s2b;
            s2a -= la;
            s2b -= lb;
            s3a += inc0;
            s3b += inc1;
            s1a += s3a;
            s1b += s3b;
            s2a += ta;
            s2b += tb;
            s3a -= ta;
            s3b -= tb;
        }
    }
    if (row < rows)
    {
        std::vector<int32_t> ring16(size_t(size) * 4);
        Blur32LineVectors16(srcs[row], n, r, dsts[row], ring16);
    }
}

/// Vertical pass in 64-byte strips, 16 bytes a step (four 128-bit vectors on SSE2 / NEON, two
/// 256-bit vectors on AVX2), with the ring stored as bytes so sums and ring stay in L1 cache.
template <int L>
[[gnu::always_inline]] inline int Blur32ColumnsVectors(uint8_t* const* rows, int lanes, int h, int r)
{
    constexpr int Step = L / 4; // 4 bytes on L=16, 8 bytes on L=32
    constexpr int Strip = 64;
    using I32 = typename Simd::Lanes<L>::I32;
    typedef float F32 __attribute__((vector_size(L)));
    typedef uint8_t BStep __attribute__((vector_size(Step)));
    int done = (lanes / 16) * 16;
    if (done == 0)
        return 0;
    int size = 2 * r + 1;
    float scale = 256.0f / float((r + 1) * (r + 1) * 255 + 1);
    std::vector<uint8_t> ring(size_t(size) * Strip);
    uint8_t* ringData = ring.data();
    int s1Mul = (r + 1) * (r + 2) / 2;
    I32 zero = {};
    for (int base = 0; base < done; base += Strip)
    {
        int n = std::min(Strip, done - base);
        int32_t s1[Strip], s2[Strip], s3[Strip];
        const uint8_t* row0 = rows[0] + base;
        for (int k = 0; k <= r; k++)
            std::memcpy(ringData + size_t(k) * Strip, row0, size_t(n));
        for (int i = 0; i < n; i += Step)
        {
            BStep b;
            std::memcpy(&b, row0 + i, Step);
            I32 v = __builtin_convertvector(b, I32);
            I32 v2 = v * (r + 1);
            I32 v1 = v * s1Mul;
            std::memcpy(s2 + i, &v2, L);
            std::memcpy(s1 + i, &v1, L);
            std::memcpy(s3 + i, &zero, L);
        }
        int last = 0;
        for (int j = 1; j <= r; j++)
        {
            if (j <= h - 1)
                last = j;
            const uint8_t* row = rows[last] + base;
            std::memcpy(ringData + size_t(r + j) * Strip, row, size_t(n));
            int w = r + 1 - j;
            for (int i = 0; i < n; i += Step)
            {
                BStep b;
                std::memcpy(&b, row + i, Step);
                I32 v = __builtin_convertvector(b, I32);
                I32 v3, v1;
                std::memcpy(&v3, s3 + i, L);
                std::memcpy(&v1, s1 + i, L);
                v3 += v;
                v1 += v * w;
                std::memcpy(s3 + i, &v3, L);
                std::memcpy(s1 + i, &v1, L);
            }
        }
        last = std::min(r, h - 1);
        int head = r;
        for (int y = 0; y < h; y++)
        {
            int leave = head - r;
            if (leave < 0)
                leave += size;
            head++;
            if (last < h - 1)
                last++;
            if (head >= size)
                head = 0;
            const uint8_t* inRow = rows[last] + base;
            uint8_t* output = rows[y] + base;
            uint8_t* ringLeave = ringData + size_t(leave) * Strip;
            const uint8_t* ringHead = ringData + size_t(head) * Strip;
            for (int i = 0; i < n; i += 16)
            {
                for (int j = 0; j < 16; j += Step)
                {
                    int idx = i + j;
                    BStep b, bl, bt;
                    std::memcpy(&b, inRow + idx, Step);
                    std::memcpy(&bl, ringLeave + idx, Step);
                    std::memcpy(&bt, ringHead + idx, Step);
                    std::memcpy(ringLeave + idx, &b, Step);
                    I32 inc = __builtin_convertvector(b, I32);
                    I32 leaving = __builtin_convertvector(bl, I32);
                    I32 t = __builtin_convertvector(bt, I32);
                    I32 v1, v2, v3;
                    std::memcpy(&v1, s1 + idx, L);
                    std::memcpy(&v2, s2 + idx, L);
                    std::memcpy(&v3, s3 + idx, L);
                    F32 f = __builtin_convertvector(v1, F32) * scale;
                    I32 q = __builtin_convertvector(f, I32);
                    I32 over = q > 255;
                    q = (q & ~over) | (255 & over);
                    BStep out = __builtin_convertvector(q, BStep);
                    std::memcpy(output + idx, &out, Step);
                    v1 -= v2;
                    v2 -= leaving;
                    v3 += inc;
                    v1 += v3;
                    v2 += t;
                    v3 -= t;
                    std::memcpy(s1 + idx, &v1, L);
                    std::memcpy(s2 + idx, &v2, L);
                    std::memcpy(s3 + idx, &v3, L);
                }
            }
        }
    }
    return done;
}

#ifdef OPENSHIINA_AVX2
/// Two rows at a time in 8-lane int32 AVX2 vectors (one 256-bit register).
[[gnu::target("avx2")]] void Blur32RowsAvx2(const uint8_t* const* srcs, uint8_t* const* dsts, int rows, int n, int r)
{
    using I32 = Simd::Lanes<32>::I32;
    typedef float F32 __attribute__((vector_size(32)));
    typedef uint8_t B8 __attribute__((vector_size(8)));
    float scale = 256.0f / float((r + 1) * (r + 1) * 255 + 1);
    int size = 2 * r + 1;
    std::vector<int32_t> ring(size_t(size) * 8);
    int32_t* ringData = ring.data();
    int row = 0;
    for (; row + 2 <= rows; row += 2)
    {
        const uint8_t* s0 = srcs[row];
        const uint8_t* s1p = srcs[row + 1];
        uint8_t* d0 = dsts[row];
        uint8_t* d1 = dsts[row + 1];
        uint8_t raw[8];
        B8 b;
        std::memcpy(raw, s0, 4);
        std::memcpy(raw + 4, s1p, 4);
        std::memcpy(&b, raw, 8);
        I32 first = __builtin_convertvector(b, I32);
        I32 s2 = first * (r + 1);
        I32 s1 = first * ((r + 1) * (r + 2) / 2);
        I32 s3 = {};
        for (int k = 0; k <= r; k++)
            std::memcpy(ringData + size_t(k) * 8, &first, 32);
        int last = 0;
        for (int j = 1; j <= r; j++)
        {
            if (j <= n - 1)
                last = j;
            std::memcpy(raw, s0 + size_t(last) * 4, 4);
            std::memcpy(raw + 4, s1p + size_t(last) * 4, 4);
            std::memcpy(&b, raw, 8);
            I32 v = __builtin_convertvector(b, I32);
            std::memcpy(ringData + size_t(r + j) * 8, &v, 32);
            s3 += v;
            s1 += v * (r + 1 - j);
        }
        last = std::min(r, n - 1);
        std::memcpy(raw, s0 + size_t(last) * 4, 4);
        std::memcpy(raw + 4, s1p + size_t(last) * 4, 4);
        std::memcpy(&b, raw, 8);
        I32 incoming = __builtin_convertvector(b, I32);
        int head = r;
        for (int x = 0; x < n; x++)
        {
            int leave = head - r;
            if (leave < 0)
                leave += size;
            head++;
            if (last < n - 1)
            {
                last++;
                std::memcpy(raw, s0 + size_t(last) * 4, 4);
                std::memcpy(raw + 4, s1p + size_t(last) * 4, 4);
                std::memcpy(&b, raw, 8);
                incoming = __builtin_convertvector(b, I32);
            }
            if (head >= size)
                head = 0;
            F32 f = __builtin_convertvector(s1, F32) * scale;
            I32 q = __builtin_convertvector(f, I32);
            I32 over = q > 255;
            q = (q & ~over) | (255 & over);
            B8 out = __builtin_convertvector(q, B8);
            std::memcpy(raw, &out, 8);
            std::memcpy(d0 + size_t(x) * 4, raw, 4);
            std::memcpy(d1 + size_t(x) * 4, raw + 4, 4);
            I32 leaving, t;
            std::memcpy(&leaving, ringData + size_t(leave) * 8, 32);
            std::memcpy(&t, ringData + size_t(head) * 8, 32);
            std::memcpy(ringData + size_t(leave) * 8, &incoming, 32);
            s1 -= s2;
            s2 -= leaving;
            s3 += incoming;
            s1 += s3;
            s2 += t;
            s3 -= t;
        }
    }
    if (row < rows)
    {
        std::vector<int32_t> ring16(size_t(size) * 4);
        Blur32LineVectors16(srcs[row], n, r, dsts[row], ring16);
    }
}

[[gnu::target("avx2")]] int Blur32ColumnsAvx2(uint8_t* const* rows, int lanes, int h, int r)
{
    return Blur32ColumnsVectors<32>(rows, lanes, h, r);
}
#endif

#endif

#if defined(__aarch64__)
/// ARM64 NEON horizontal pass: 4 rows at a time in 12 persistent NEON registers (s1/s2/s3), no ring
/// buffer (copies a source row only when overlapping a destination row), and 16-byte loads/stores
/// across the branchless interior [r, n - r - 1).
void Blur32RowsNeon(const uint8_t* const* srcs, uint8_t* const* dsts, int rows, int n, int r)
{
    float scale = 256.0f / float((r + 1) * (r + 1) * 255 + 1);
    float32x4_t vscale = vdupq_n_f32(scale);
    int32x4_t v255 = vdupq_n_s32(255);
    int32x4_t vs2Mul = vdupq_n_s32(r + 1);
    int32x4_t vs1Mul = vdupq_n_s32((r + 1) * (r + 2) / 2);
    size_t rowBytes = size_t(n) * 4;
    auto overlaps = [rowBytes](const uint8_t* a, const uint8_t* b) {
        uintptr_t ua = reinterpret_cast<uintptr_t>(a);
        uintptr_t ub = reinterpret_cast<uintptr_t>(b);
        return ua < ub + rowBytes && ub < ua + rowBytes;
    };
    auto loadPx = [](const uint8_t* p) -> int32x4_t {
        uint32_t v;
        std::memcpy(&v, p, 4);
        uint8x8_t b = vreinterpret_u8_u32(vdup_n_u32(v));
        return vreinterpretq_s32_u32(vmovl_u16(vget_low_u16(vmovl_u8(b))));
    };
    auto storePx = [vscale, v255](uint8_t* dst, int32x4_t s1) {
        int32x4_t q = vminq_s32(vcvtq_s32_f32(vmulq_f32(vcvtq_f32_s32(s1), vscale)), v255);
        int16x4_t p16 = vmovn_s32(q);
        uint8x8_t p8 = vreinterpret_u8_s8(vmovn_s16(vcombine_s16(p16, p16)));
        uint32_t out = vget_lane_u32(vreinterpret_u32_u8(p8), 0);
        std::memcpy(dst, &out, 4);
    };
    auto stepPx = [](int32x4_t& s1, int32x4_t& s2, int32x4_t& s3, int32x4_t lv, int32x4_t tp, int32x4_t in) {
        s1 = vsubq_s32(s1, s2);
        s2 = vsubq_s32(s2, lv);
        s3 = vaddq_s32(s3, in);
        s1 = vaddq_s32(s1, s3);
        s2 = vaddq_s32(s2, tp);
        s3 = vsubq_s32(s3, tp);
    };
    auto stepHalf = [](int32x4_t& s1, int32x4_t& s2, int32x4_t& s3, int16x4_t lv, int16x4_t tp, int16x4_t in) {
        int16x4_t d = vsub_s16(tp, lv);
        s1 = vsubq_s32(s1, s2);
        s2 = vaddw_s16(s2, d);
        s3 = vaddw_s16(s3, in);
        s1 = vaddq_s32(s1, s3);
        s3 = vsubw_s16(s3, tp);
    };
    auto quant1 = [vscale, v255](int32x4_t s1) -> int32x4_t {
        return vminq_s32(vcvtq_s32_f32(vmulq_f32(vcvtq_f32_s32(s1), vscale)), v255);
    };

    std::vector<uint8_t> copyBuf;
    int midStart = std::min(r, n);
    int midEnd = std::max(midStart, n - r - 1);
    int row = 0;
    for (; row + 4 <= rows; row += 4)
    {
        const uint8_t* s[4];
        uint8_t* d[4];
        for (int k = 0; k < 4; k++)
        {
            s[k] = srcs[row + k];
            d[k] = dsts[row + k];
        }
        bool needCopy[4] = {};
        int copies = 0;
        for (int k = 0; k < 4; k++)
            for (int j = 0; j < 4; j++)
                if (overlaps(s[k], d[j]))
                {
                    needCopy[k] = true;
                    copies++;
                    break;
                }
        if (copies > 0)
        {
            if (copyBuf.size() < size_t(copies) * rowBytes)
                copyBuf.resize(size_t(copies) * rowBytes);
            int slot = 0;
            for (int k = 0; k < 4; k++)
                if (needCopy[k])
                {
                    uint8_t* buf = copyBuf.data() + size_t(slot++) * rowBytes;
                    std::memcpy(buf, s[k], rowBytes);
                    s[k] = buf;
                }
        }

        int32x4_t s1_0, s1_1, s1_2, s1_3;
        int32x4_t s2_0, s2_1, s2_2, s2_3;
        int32x4_t s3_0 = vdupq_n_s32(0), s3_1 = vdupq_n_s32(0), s3_2 = vdupq_n_s32(0), s3_3 = vdupq_n_s32(0);
        {
            int32x4_t f0 = loadPx(s[0]), f1 = loadPx(s[1]), f2 = loadPx(s[2]), f3 = loadPx(s[3]);
            s1_0 = vmulq_s32(f0, vs1Mul); s1_1 = vmulq_s32(f1, vs1Mul);
            s1_2 = vmulq_s32(f2, vs1Mul); s1_3 = vmulq_s32(f3, vs1Mul);
            s2_0 = vmulq_s32(f0, vs2Mul); s2_1 = vmulq_s32(f1, vs2Mul);
            s2_2 = vmulq_s32(f2, vs2Mul); s2_3 = vmulq_s32(f3, vs2Mul);
        }
        for (int j = 1; j <= r; j++)
        {
            size_t off = size_t(std::min(j, n - 1)) * 4;
            int32x4_t w = vdupq_n_s32(r + 1 - j);
            int32x4_t v0 = loadPx(s[0] + off), v1 = loadPx(s[1] + off), v2 = loadPx(s[2] + off), v3 = loadPx(s[3] + off);
            s3_0 = vaddq_s32(s3_0, v0); s1_0 = vmlaq_s32(s1_0, v0, w);
            s3_1 = vaddq_s32(s3_1, v1); s1_1 = vmlaq_s32(s1_1, v1, w);
            s3_2 = vaddq_s32(s3_2, v2); s1_2 = vmlaq_s32(s1_2, v2, w);
            s3_3 = vaddq_s32(s3_3, v3); s1_3 = vmlaq_s32(s1_3, v3, w);
        }

        int x = 0;
        for (; x < midStart; x++)
        {
            size_t oOut = size_t(x) * 4;
            size_t oTp = size_t(std::min(x + 1, n - 1)) * 4;
            size_t oIn = size_t(std::min(x + r + 1, n - 1)) * 4;
            storePx(d[0] + oOut, s1_0); storePx(d[1] + oOut, s1_1);
            storePx(d[2] + oOut, s1_2); storePx(d[3] + oOut, s1_3);
            stepPx(s1_0, s2_0, s3_0, loadPx(s[0]), loadPx(s[0] + oTp), loadPx(s[0] + oIn));
            stepPx(s1_1, s2_1, s3_1, loadPx(s[1]), loadPx(s[1] + oTp), loadPx(s[1] + oIn));
            stepPx(s1_2, s2_2, s3_2, loadPx(s[2]), loadPx(s[2] + oTp), loadPx(s[2] + oIn));
            stepPx(s1_3, s2_3, s3_3, loadPx(s[3]), loadPx(s[3] + oTp), loadPx(s[3] + oIn));
        }

        // Branchless interior: 4 pixels (16 bytes) at a time with 16-byte loads and stores across 4 rows
        for (; x + 4 <= midEnd; x += 4)
        {
            size_t oLv = size_t(x - r) * 4;
            size_t oTp = size_t(x + 1) * 4;
            size_t oIn = size_t(x + r + 1) * 4;
            auto doTwoRows = [&](const uint8_t* sa, const uint8_t* sb, uint8_t* da, uint8_t* db,
                                 int32x4_t& a1, int32x4_t& a2, int32x4_t& a3,
                                 int32x4_t& b1, int32x4_t& b2, int32x4_t& b3) {
                uint8x16_t lvA = vld1q_u8(sa + oLv), tpA = vld1q_u8(sa + oTp), inA = vld1q_u8(sa + oIn);
                uint8x16_t lvB = vld1q_u8(sb + oLv), tpB = vld1q_u8(sb + oTp), inB = vld1q_u8(sb + oIn);

                int16x8_t lvAlo = vreinterpretq_s16_u16(vmovl_u8(vget_low_u8(lvA)));
                int16x8_t tpAlo = vreinterpretq_s16_u16(vmovl_u8(vget_low_u8(tpA)));
                int16x8_t inAlo = vreinterpretq_s16_u16(vmovl_u8(vget_low_u8(inA)));
                int16x8_t lvBlo = vreinterpretq_s16_u16(vmovl_u8(vget_low_u8(lvB)));
                int16x8_t tpBlo = vreinterpretq_s16_u16(vmovl_u8(vget_low_u8(tpB)));
                int16x8_t inBlo = vreinterpretq_s16_u16(vmovl_u8(vget_low_u8(inB)));

                int32x4_t qa0 = quant1(a1), qb0 = quant1(b1);
                stepHalf(a1, a2, a3, vget_low_s16(lvAlo), vget_low_s16(tpAlo), vget_low_s16(inAlo));
                stepHalf(b1, b2, b3, vget_low_s16(lvBlo), vget_low_s16(tpBlo), vget_low_s16(inBlo));
                int32x4_t qa1 = quant1(a1), qb1 = quant1(b1);
                stepHalf(a1, a2, a3, vget_high_s16(lvAlo), vget_high_s16(tpAlo), vget_high_s16(inAlo));
                stepHalf(b1, b2, b3, vget_high_s16(lvBlo), vget_high_s16(tpBlo), vget_high_s16(inBlo));
                int16x8_t paLo = vmovn_high_s32(vmovn_s32(qa0), qa1);
                int16x8_t pbLo = vmovn_high_s32(vmovn_s32(qb0), qb1);

                int16x8_t lvAhi = vreinterpretq_s16_u16(vmovl_high_u8(lvA));
                int16x8_t tpAhi = vreinterpretq_s16_u16(vmovl_high_u8(tpA));
                int16x8_t inAhi = vreinterpretq_s16_u16(vmovl_high_u8(inA));
                int16x8_t lvBhi = vreinterpretq_s16_u16(vmovl_high_u8(lvB));
                int16x8_t tpBhi = vreinterpretq_s16_u16(vmovl_high_u8(tpB));
                int16x8_t inBhi = vreinterpretq_s16_u16(vmovl_high_u8(inB));

                int32x4_t qa2 = quant1(a1), qb2 = quant1(b1);
                stepHalf(a1, a2, a3, vget_low_s16(lvAhi), vget_low_s16(tpAhi), vget_low_s16(inAhi));
                stepHalf(b1, b2, b3, vget_low_s16(lvBhi), vget_low_s16(tpBhi), vget_low_s16(inBhi));
                int32x4_t qa3 = quant1(a1), qb3 = quant1(b1);
                stepHalf(a1, a2, a3, vget_high_s16(lvAhi), vget_high_s16(tpAhi), vget_high_s16(inAhi));
                stepHalf(b1, b2, b3, vget_high_s16(lvBhi), vget_high_s16(tpBhi), vget_high_s16(inBhi));
                int16x8_t paHi = vmovn_high_s32(vmovn_s32(qa2), qa3);
                int16x8_t pbHi = vmovn_high_s32(vmovn_s32(qb2), qb3);

                vst1q_u8(da + size_t(x) * 4, vreinterpretq_u8_s8(vmovn_high_s16(vmovn_s16(paLo), paHi)));
                vst1q_u8(db + size_t(x) * 4, vreinterpretq_u8_s8(vmovn_high_s16(vmovn_s16(pbLo), pbHi)));
            };
            doTwoRows(s[0], s[1], d[0], d[1], s1_0, s2_0, s3_0, s1_1, s2_1, s3_1);
            doTwoRows(s[2], s[3], d[2], d[3], s1_2, s2_2, s3_2, s1_3, s2_3, s3_3);
        }

        for (; x < n; x++)
        {
            size_t oOut = size_t(x) * 4;
            size_t oLv = size_t(std::max(x - r, 0)) * 4;
            size_t oTp = size_t(std::min(x + 1, n - 1)) * 4;
            size_t oIn = size_t(std::min(x + r + 1, n - 1)) * 4;
            storePx(d[0] + oOut, s1_0); storePx(d[1] + oOut, s1_1);
            storePx(d[2] + oOut, s1_2); storePx(d[3] + oOut, s1_3);
            stepPx(s1_0, s2_0, s3_0, loadPx(s[0] + oLv), loadPx(s[0] + oTp), loadPx(s[0] + oIn));
            stepPx(s1_1, s2_1, s3_1, loadPx(s[1] + oLv), loadPx(s[1] + oTp), loadPx(s[1] + oIn));
            stepPx(s1_2, s2_2, s3_2, loadPx(s[2] + oLv), loadPx(s[2] + oTp), loadPx(s[2] + oIn));
            stepPx(s1_3, s2_3, s3_3, loadPx(s[3] + oLv), loadPx(s[3] + oTp), loadPx(s[3] + oIn));
        }
    }

    for (; row < rows; row++)
    {
        const uint8_t* s = srcs[row];
        uint8_t* d = dsts[row];
        if (overlaps(s, d))
        {
            if (copyBuf.size() < rowBytes)
                copyBuf.resize(rowBytes);
            std::memcpy(copyBuf.data(), s, rowBytes);
            s = copyBuf.data();
        }
        int32x4_t f0 = loadPx(s);
        int32x4_t s1 = vmulq_s32(f0, vs1Mul);
        int32x4_t s2 = vmulq_s32(f0, vs2Mul);
        int32x4_t s3 = vdupq_n_s32(0);
        for (int j = 1; j <= r; j++)
        {
            int32x4_t v = loadPx(s + size_t(std::min(j, n - 1)) * 4);
            s3 = vaddq_s32(s3, v);
            s1 = vmlaq_s32(s1, v, vdupq_n_s32(r + 1 - j));
        }
        for (int x = 0; x < n; x++)
        {
            size_t oLv = size_t(std::max(x - r, 0)) * 4;
            size_t oTp = size_t(std::min(x + 1, n - 1)) * 4;
            size_t oIn = size_t(std::min(x + r + 1, n - 1)) * 4;
            storePx(d + size_t(x) * 4, s1);
            stepPx(s1, s2, s3, loadPx(s + oLv), loadPx(s + oTp), loadPx(s + oIn));
        }
    }
}
#endif

void Blur32RowsRun(Simd::Level level, const uint8_t* const* srcs, uint8_t* const* dsts, int rows, int n, int r)
{
    if (BlurSumsInRange(r))
    {
#ifdef OPENSHIINA_AVX2
        if (level == Simd::Level::Avx2)
        {
            Blur32RowsAvx2(srcs, dsts, rows, n, r);
            return;
        }
#endif
#if defined(__aarch64__)
        if (level != Simd::Level::Plain)
        {
            Blur32RowsNeon(srcs, dsts, rows, n, r);
            return;
        }
#elif defined(OPENSHIINA_VECTORS)
        if (level != Simd::Level::Plain)
        {
            Blur32RowsVectors16(srcs, dsts, rows, n, r);
            return;
        }
#endif
    }
    (void)level;
    Blur32RowsPlain(srcs, dsts, rows, n, r);
}

#if defined(__aarch64__)
/// ARM64 NEON vertical pass for r <= 255: s2 and s3 fit in uint16_t ((r + 1) * 255 <= 65280), so a
/// 32-byte strip keeps all 8 u32x4 s1 and 8 u16x8 s2/s3 accumulators in 16 NEON registers across
/// the full column height with zero stack spills and only two passes per 64-byte band.
int Blur32ColumnsNeonU16(uint8_t* const* rows, int lanes, int h, int r)
{
    int done = (lanes / 16) * 16;
    if (done == 0)
        return 0;
    int size = 2 * r + 1;
    float scale = 256.0f / float((r + 1) * (r + 1) * 255 + 1);
    float32x4_t vscale = vdupq_n_f32(scale);
    int32x4_t v255 = vdupq_n_s32(255);
    uint16x8_t vs2Mul = vdupq_n_u16(uint16_t(r + 1));
    uint32x4_t vs1Mul = vdupq_n_u32(uint32_t((r + 1) * (r + 2) / 2));
    alignas(16) uint8_t smallRing[64 * 32];
    std::vector<uint8_t> bigRing;
    uint8_t* ringData = smallRing;
    if (size > 64)
    {
        bigRing.resize(size_t(size) * 32);
        ringData = bigRing.data();
    }

    int base = 0;
    for (; base + 32 <= done; base += 32)
    {
        uint8x16_t b0a = vld1q_u8(rows[0] + base);
        uint8x16_t b0b = vld1q_u8(rows[0] + base + 16);
        for (int k = 0; k <= r; k++)
        {
            vst1q_u8(ringData + size_t(k) * 32, b0a);
            vst1q_u8(ringData + size_t(k) * 32 + 16, b0b);
        }
        uint16x8_t u0 = vmovl_u8(vget_low_u8(b0a));
        uint16x8_t u1 = vmovl_high_u8(b0a);
        uint16x8_t u2 = vmovl_u8(vget_low_u8(b0b));
        uint16x8_t u3 = vmovl_high_u8(b0b);
        uint32x4_t s1_0 = vmulq_u32(vmovl_u16(vget_low_u16(u0)), vs1Mul);
        uint32x4_t s1_1 = vmulq_u32(vmovl_high_u16(u0), vs1Mul);
        uint32x4_t s1_2 = vmulq_u32(vmovl_u16(vget_low_u16(u1)), vs1Mul);
        uint32x4_t s1_3 = vmulq_u32(vmovl_high_u16(u1), vs1Mul);
        uint32x4_t s1_4 = vmulq_u32(vmovl_u16(vget_low_u16(u2)), vs1Mul);
        uint32x4_t s1_5 = vmulq_u32(vmovl_high_u16(u2), vs1Mul);
        uint32x4_t s1_6 = vmulq_u32(vmovl_u16(vget_low_u16(u3)), vs1Mul);
        uint32x4_t s1_7 = vmulq_u32(vmovl_high_u16(u3), vs1Mul);
        uint16x8_t s2_0 = vmulq_u16(u0, vs2Mul), s2_1 = vmulq_u16(u1, vs2Mul);
        uint16x8_t s2_2 = vmulq_u16(u2, vs2Mul), s2_3 = vmulq_u16(u3, vs2Mul);
        uint16x8_t s3_0 = vdupq_n_u16(0), s3_1 = vdupq_n_u16(0);
        uint16x8_t s3_2 = vdupq_n_u16(0), s3_3 = vdupq_n_u16(0);

        int last = 0;
        for (int j = 1; j <= r; j++)
        {
            if (j <= h - 1)
                last = j;
            uint8x16_t ba = vld1q_u8(rows[last] + base);
            uint8x16_t bb = vld1q_u8(rows[last] + base + 16);
            vst1q_u8(ringData + size_t(r + j) * 32, ba);
            vst1q_u8(ringData + size_t(r + j) * 32 + 16, bb);
            uint16x8_t a0 = vmovl_u8(vget_low_u8(ba)), a1 = vmovl_high_u8(ba);
            uint16x8_t a2 = vmovl_u8(vget_low_u8(bb)), a3 = vmovl_high_u8(bb);
            uint16x4_t w16 = vdup_n_u16(uint16_t(r + 1 - j));
            uint16x8_t w16q = vcombine_u16(w16, w16);
            s3_0 = vaddq_u16(s3_0, a0); s3_1 = vaddq_u16(s3_1, a1);
            s3_2 = vaddq_u16(s3_2, a2); s3_3 = vaddq_u16(s3_3, a3);
            s1_0 = vmlal_u16(s1_0, vget_low_u16(a0), w16); s1_1 = vmlal_high_u16(s1_1, a0, w16q);
            s1_2 = vmlal_u16(s1_2, vget_low_u16(a1), w16); s1_3 = vmlal_high_u16(s1_3, a1, w16q);
            s1_4 = vmlal_u16(s1_4, vget_low_u16(a2), w16); s1_5 = vmlal_high_u16(s1_5, a2, w16q);
            s1_6 = vmlal_u16(s1_6, vget_low_u16(a3), w16); s1_7 = vmlal_high_u16(s1_7, a3, w16q);
        }

        last = std::min(r, h - 1);
        int head = r;
        for (int y = 0; y < h; y++)
        {
            int leave = head - r;
            if (leave < 0)
                leave += size;
            head++;
            if (last < h - 1)
                last++;
            if (head >= size)
                head = 0;
            const uint8_t* inRow = rows[last] + base;
            uint8_t* output = rows[y] + base;
            uint8_t* ringLeave = ringData + size_t(leave) * 32;
            const uint8_t* ringHead = ringData + size_t(head) * 32;

            uint8x16_t inA = vld1q_u8(inRow), inB = vld1q_u8(inRow + 16);
            uint8x16_t lvA = vld1q_u8(ringLeave), lvB = vld1q_u8(ringLeave + 16);
            uint8x16_t tpA = vld1q_u8(ringHead), tpB = vld1q_u8(ringHead + 16);
            vst1q_u8(ringLeave, inA);
            vst1q_u8(ringLeave + 16, inB);

            int32x4_t q0 = vminq_s32(vcvtq_s32_f32(vmulq_f32(vcvtq_f32_u32(s1_0), vscale)), v255);
            int32x4_t q1 = vminq_s32(vcvtq_s32_f32(vmulq_f32(vcvtq_f32_u32(s1_1), vscale)), v255);
            int32x4_t q2 = vminq_s32(vcvtq_s32_f32(vmulq_f32(vcvtq_f32_u32(s1_2), vscale)), v255);
            int32x4_t q3 = vminq_s32(vcvtq_s32_f32(vmulq_f32(vcvtq_f32_u32(s1_3), vscale)), v255);
            int16x8_t pA0 = vmovn_high_s32(vmovn_s32(q0), q1);
            int16x8_t pA1 = vmovn_high_s32(vmovn_s32(q2), q3);
            vst1q_u8(output, vreinterpretq_u8_s8(vmovn_high_s16(vmovn_s16(pA0), pA1)));

            int32x4_t q4 = vminq_s32(vcvtq_s32_f32(vmulq_f32(vcvtq_f32_u32(s1_4), vscale)), v255);
            int32x4_t q5 = vminq_s32(vcvtq_s32_f32(vmulq_f32(vcvtq_f32_u32(s1_5), vscale)), v255);
            int32x4_t q6 = vminq_s32(vcvtq_s32_f32(vmulq_f32(vcvtq_f32_u32(s1_6), vscale)), v255);
            int32x4_t q7 = vminq_s32(vcvtq_s32_f32(vmulq_f32(vcvtq_f32_u32(s1_7), vscale)), v255);
            int16x8_t pB0 = vmovn_high_s32(vmovn_s32(q4), q5);
            int16x8_t pB1 = vmovn_high_s32(vmovn_s32(q6), q7);
            vst1q_u8(output + 16, vreinterpretq_u8_s8(vmovn_high_s16(vmovn_s16(pB0), pB1)));

            // First 16 bytes
            {
                uint16x8_t in0 = vmovl_u8(vget_low_u8(inA)), in1 = vmovl_high_u8(inA);
                uint16x8_t lv0 = vmovl_u8(vget_low_u8(lvA)), lv1 = vmovl_high_u8(lvA);
                uint16x8_t tp0 = vmovl_u8(vget_low_u8(tpA)), tp1 = vmovl_high_u8(tpA);
                s1_0 = vsubw_u16(s1_0, vget_low_u16(s2_0)); s1_1 = vsubw_high_u16(s1_1, s2_0);
                s1_2 = vsubw_u16(s1_2, vget_low_u16(s2_1)); s1_3 = vsubw_high_u16(s1_3, s2_1);
                s2_0 = vaddq_u16(vsubq_u16(s2_0, lv0), tp0);
                s2_1 = vaddq_u16(vsubq_u16(s2_1, lv1), tp1);
                s3_0 = vaddq_u16(s3_0, in0);
                s3_1 = vaddq_u16(s3_1, in1);
                s1_0 = vaddw_u16(s1_0, vget_low_u16(s3_0)); s1_1 = vaddw_high_u16(s1_1, s3_0);
                s1_2 = vaddw_u16(s1_2, vget_low_u16(s3_1)); s1_3 = vaddw_high_u16(s1_3, s3_1);
                s3_0 = vsubq_u16(s3_0, tp0);
                s3_1 = vsubq_u16(s3_1, tp1);
            }
            // Next 16 bytes
            {
                uint16x8_t in2 = vmovl_u8(vget_low_u8(inB)), in3 = vmovl_high_u8(inB);
                uint16x8_t lv2 = vmovl_u8(vget_low_u8(lvB)), lv3 = vmovl_high_u8(lvB);
                uint16x8_t tp2 = vmovl_u8(vget_low_u8(tpB)), tp3 = vmovl_high_u8(tpB);
                s1_4 = vsubw_u16(s1_4, vget_low_u16(s2_2)); s1_5 = vsubw_high_u16(s1_5, s2_2);
                s1_6 = vsubw_u16(s1_6, vget_low_u16(s2_3)); s1_7 = vsubw_high_u16(s1_7, s2_3);
                s2_2 = vaddq_u16(vsubq_u16(s2_2, lv2), tp2);
                s2_3 = vaddq_u16(vsubq_u16(s2_3, lv3), tp3);
                s3_2 = vaddq_u16(s3_2, in2);
                s3_3 = vaddq_u16(s3_3, in3);
                s1_4 = vaddw_u16(s1_4, vget_low_u16(s3_2)); s1_5 = vaddw_high_u16(s1_5, s3_2);
                s1_6 = vaddw_u16(s1_6, vget_low_u16(s3_3)); s1_7 = vaddw_high_u16(s1_7, s3_3);
                s3_2 = vsubq_u16(s3_2, tp2);
                s3_3 = vsubq_u16(s3_3, tp3);
            }
        }
    }
    if (base < done)
    {
        uint8x16_t b0 = vld1q_u8(rows[0] + base);
        for (int k = 0; k <= r; k++)
            vst1q_u8(ringData + size_t(k) * 16, b0);
        uint16x8_t u0 = vmovl_u8(vget_low_u8(b0)), u1 = vmovl_high_u8(b0);
        uint32x4_t s1_0 = vmulq_u32(vmovl_u16(vget_low_u16(u0)), vs1Mul);
        uint32x4_t s1_1 = vmulq_u32(vmovl_high_u16(u0), vs1Mul);
        uint32x4_t s1_2 = vmulq_u32(vmovl_u16(vget_low_u16(u1)), vs1Mul);
        uint32x4_t s1_3 = vmulq_u32(vmovl_high_u16(u1), vs1Mul);
        uint16x8_t s2_0 = vmulq_u16(u0, vs2Mul), s2_1 = vmulq_u16(u1, vs2Mul);
        uint16x8_t s3_0 = vdupq_n_u16(0), s3_1 = vdupq_n_u16(0);
        int last = 0;
        for (int j = 1; j <= r; j++)
        {
            if (j <= h - 1)
                last = j;
            uint8x16_t b = vld1q_u8(rows[last] + base);
            vst1q_u8(ringData + size_t(r + j) * 16, b);
            uint16x8_t a0 = vmovl_u8(vget_low_u8(b)), a1 = vmovl_high_u8(b);
            uint16x4_t w16 = vdup_n_u16(uint16_t(r + 1 - j));
            uint16x8_t w16q = vcombine_u16(w16, w16);
            s3_0 = vaddq_u16(s3_0, a0); s3_1 = vaddq_u16(s3_1, a1);
            s1_0 = vmlal_u16(s1_0, vget_low_u16(a0), w16); s1_1 = vmlal_high_u16(s1_1, a0, w16q);
            s1_2 = vmlal_u16(s1_2, vget_low_u16(a1), w16); s1_3 = vmlal_high_u16(s1_3, a1, w16q);
        }
        last = std::min(r, h - 1);
        int head = r;
        for (int y = 0; y < h; y++)
        {
            int leave = head - r;
            if (leave < 0)
                leave += size;
            head++;
            if (last < h - 1)
                last++;
            if (head >= size)
                head = 0;
            uint8_t* ringLeave = ringData + size_t(leave) * 16;
            const uint8_t* ringHead = ringData + size_t(head) * 16;
            uint8x16_t inA = vld1q_u8(rows[last] + base);
            uint8x16_t lvA = vld1q_u8(ringLeave);
            uint8x16_t tpA = vld1q_u8(ringHead);
            vst1q_u8(ringLeave, inA);

            int32x4_t q0 = vminq_s32(vcvtq_s32_f32(vmulq_f32(vcvtq_f32_u32(s1_0), vscale)), v255);
            int32x4_t q1 = vminq_s32(vcvtq_s32_f32(vmulq_f32(vcvtq_f32_u32(s1_1), vscale)), v255);
            int32x4_t q2 = vminq_s32(vcvtq_s32_f32(vmulq_f32(vcvtq_f32_u32(s1_2), vscale)), v255);
            int32x4_t q3 = vminq_s32(vcvtq_s32_f32(vmulq_f32(vcvtq_f32_u32(s1_3), vscale)), v255);
            int16x8_t pA0 = vmovn_high_s32(vmovn_s32(q0), q1);
            int16x8_t pA1 = vmovn_high_s32(vmovn_s32(q2), q3);
            vst1q_u8(rows[y] + base, vreinterpretq_u8_s8(vmovn_high_s16(vmovn_s16(pA0), pA1)));

            uint16x8_t in0 = vmovl_u8(vget_low_u8(inA)), in1 = vmovl_high_u8(inA);
            uint16x8_t lv0 = vmovl_u8(vget_low_u8(lvA)), lv1 = vmovl_high_u8(lvA);
            uint16x8_t tp0 = vmovl_u8(vget_low_u8(tpA)), tp1 = vmovl_high_u8(tpA);
            s1_0 = vsubw_u16(s1_0, vget_low_u16(s2_0)); s1_1 = vsubw_high_u16(s1_1, s2_0);
            s1_2 = vsubw_u16(s1_2, vget_low_u16(s2_1)); s1_3 = vsubw_high_u16(s1_3, s2_1);
            s2_0 = vaddq_u16(vsubq_u16(s2_0, lv0), tp0);
            s2_1 = vaddq_u16(vsubq_u16(s2_1, lv1), tp1);
            s3_0 = vaddq_u16(s3_0, in0);
            s3_1 = vaddq_u16(s3_1, in1);
            s1_0 = vaddw_u16(s1_0, vget_low_u16(s3_0)); s1_1 = vaddw_high_u16(s1_1, s3_0);
            s1_2 = vaddw_u16(s1_2, vget_low_u16(s3_1)); s1_3 = vaddw_high_u16(s1_3, s3_1);
            s3_0 = vsubq_u16(s3_0, tp0);
            s3_1 = vsubq_u16(s3_1, tp1);
        }
    }
    return done;
}

/// ARM64 NEON vertical pass: uses the register-resident u16 s2/s3 kernel for r <= 255, and a
/// 64-byte single-pass 32-bit kernel for larger radii.
int Blur32ColumnsNeon(uint8_t* const* rows, int lanes, int h, int r)
{
    if (r <= 255)
        return Blur32ColumnsNeonU16(rows, lanes, h, r);
    constexpr int Strip = 64;
    int done = (lanes / 16) * 16;
    if (done == 0)
        return 0;
    int size = 2 * r + 1;
    float scale = 256.0f / float((r + 1) * (r + 1) * 255 + 1);
    float32x4_t vscale = vdupq_n_f32(scale);
    int32x4_t v255 = vdupq_n_s32(255);
    int32x4_t vs2Mul = vdupq_n_s32(r + 1);
    int32x4_t vs1Mul = vdupq_n_s32((r + 1) * (r + 2) / 2);
    int32x4_t vzero = vdupq_n_s32(0);
    alignas(16) uint8_t smallRing[64 * Strip];
    std::vector<uint8_t> bigRing;
    uint8_t* ringData = smallRing;
    if (size > 64)
    {
        bigRing.resize(size_t(size) * Strip);
        ringData = bigRing.data();
    }
    alignas(16) int32_t s1[Strip], s2[Strip], s3[Strip];
    for (int base = 0; base < done; base += Strip)
    {
        int n = std::min(Strip, done - base);
        const uint8_t* row0 = rows[0] + base;
        for (int k = 0; k <= r; k++)
            std::memcpy(ringData + size_t(k) * Strip, row0, size_t(n));
        for (int i = 0; i < n; i += 16)
        {
            uint8x16_t b0 = vld1q_u8(row0 + i);
            uint16x8_t u0Lo = vmovl_u8(vget_low_u8(b0));
            uint16x8_t u0Hi = vmovl_high_u8(b0);
            int32x4_t v0 = vreinterpretq_s32_u32(vmovl_u16(vget_low_u16(u0Lo)));
            int32x4_t v1 = vreinterpretq_s32_u32(vmovl_high_u16(u0Lo));
            int32x4_t v2 = vreinterpretq_s32_u32(vmovl_u16(vget_low_u16(u0Hi)));
            int32x4_t v3 = vreinterpretq_s32_u32(vmovl_high_u16(u0Hi));
            vst1q_s32(s1 + i, vmulq_s32(v0, vs1Mul));
            vst1q_s32(s1 + i + 4, vmulq_s32(v1, vs1Mul));
            vst1q_s32(s1 + i + 8, vmulq_s32(v2, vs1Mul));
            vst1q_s32(s1 + i + 12, vmulq_s32(v3, vs1Mul));
            vst1q_s32(s2 + i, vmulq_s32(v0, vs2Mul));
            vst1q_s32(s2 + i + 4, vmulq_s32(v1, vs2Mul));
            vst1q_s32(s2 + i + 8, vmulq_s32(v2, vs2Mul));
            vst1q_s32(s2 + i + 12, vmulq_s32(v3, vs2Mul));
            vst1q_s32(s3 + i, vzero);
            vst1q_s32(s3 + i + 4, vzero);
            vst1q_s32(s3 + i + 8, vzero);
            vst1q_s32(s3 + i + 12, vzero);
        }

        int last = 0;
        for (int j = 1; j <= r; j++)
        {
            if (j <= h - 1)
                last = j;
            const uint8_t* row = rows[last] + base;
            std::memcpy(ringData + size_t(r + j) * Strip, row, size_t(n));
            int16x4_t w16 = vdup_n_s16(int16_t(r + 1 - j));
            int16x8_t w16q = vcombine_s16(w16, w16);
            for (int i = 0; i < n; i += 16)
            {
                uint8x16_t b = vld1q_u8(row + i);
                int16x8_t bLo = vreinterpretq_s16_u16(vmovl_u8(vget_low_u8(b)));
                int16x8_t bHi = vreinterpretq_s16_u16(vmovl_high_u8(b));
                vst1q_s32(s3 + i, vaddw_s16(vld1q_s32(s3 + i), vget_low_s16(bLo)));
                vst1q_s32(s3 + i + 4, vaddw_high_s16(vld1q_s32(s3 + i + 4), bLo));
                vst1q_s32(s3 + i + 8, vaddw_s16(vld1q_s32(s3 + i + 8), vget_low_s16(bHi)));
                vst1q_s32(s3 + i + 12, vaddw_high_s16(vld1q_s32(s3 + i + 12), bHi));
                vst1q_s32(s1 + i, vmlal_s16(vld1q_s32(s1 + i), vget_low_s16(bLo), w16));
                vst1q_s32(s1 + i + 4, vmlal_high_s16(vld1q_s32(s1 + i + 4), bLo, w16q));
                vst1q_s32(s1 + i + 8, vmlal_s16(vld1q_s32(s1 + i + 8), vget_low_s16(bHi), w16));
                vst1q_s32(s1 + i + 12, vmlal_high_s16(vld1q_s32(s1 + i + 12), bHi, w16q));
            }
        }

        last = std::min(r, h - 1);
        int head = r;
        for (int y = 0; y < h; y++)
        {
            int leave = head - r;
            if (leave < 0)
                leave += size;
            head++;
            if (last < h - 1)
                last++;
            if (head >= size)
                head = 0;
            const uint8_t* inRow = rows[last] + base;
            uint8_t* output = rows[y] + base;
            uint8_t* ringLeave = ringData + size_t(leave) * Strip;
            const uint8_t* ringHead = ringData + size_t(head) * Strip;
            for (int i = 0; i < n; i += 16)
            {
                uint8x16_t bIn = vld1q_u8(inRow + i);
                uint8x16_t bLv = vld1q_u8(ringLeave + i);
                uint8x16_t bTp = vld1q_u8(ringHead + i);
                vst1q_u8(ringLeave + i, bIn);

                int32x4_t v1_0 = vld1q_s32(s1 + i);
                int32x4_t v1_1 = vld1q_s32(s1 + i + 4);
                int32x4_t v1_2 = vld1q_s32(s1 + i + 8);
                int32x4_t v1_3 = vld1q_s32(s1 + i + 12);
                int32x4_t q0 = vminq_s32(vcvtq_s32_f32(vmulq_f32(vcvtq_f32_s32(v1_0), vscale)), v255);
                int32x4_t q1 = vminq_s32(vcvtq_s32_f32(vmulq_f32(vcvtq_f32_s32(v1_1), vscale)), v255);
                int32x4_t q2 = vminq_s32(vcvtq_s32_f32(vmulq_f32(vcvtq_f32_s32(v1_2), vscale)), v255);
                int32x4_t q3 = vminq_s32(vcvtq_s32_f32(vmulq_f32(vcvtq_f32_s32(v1_3), vscale)), v255);
                int16x8_t pLo = vmovn_high_s32(vmovn_s32(q0), q1);
                int16x8_t pHi = vmovn_high_s32(vmovn_s32(q2), q3);
                vst1q_u8(output + i, vreinterpretq_u8_s8(vmovn_high_s16(vmovn_s16(pLo), pHi)));

                int16x8_t inLo = vreinterpretq_s16_u16(vmovl_u8(vget_low_u8(bIn)));
                int16x8_t inHi = vreinterpretq_s16_u16(vmovl_high_u8(bIn));
                int16x8_t lvLo = vreinterpretq_s16_u16(vmovl_u8(vget_low_u8(bLv)));
                int16x8_t lvHi = vreinterpretq_s16_u16(vmovl_high_u8(bLv));
                int16x8_t tpLo = vreinterpretq_s16_u16(vmovl_u8(vget_low_u8(bTp)));
                int16x8_t tpHi = vreinterpretq_s16_u16(vmovl_high_u8(bTp));
                int16x8_t dLo = vsubq_s16(tpLo, lvLo);
                int16x8_t dHi = vsubq_s16(tpHi, lvHi);

                int32x4_t v2_0 = vld1q_s32(s2 + i), v2_1 = vld1q_s32(s2 + i + 4);
                int32x4_t v2_2 = vld1q_s32(s2 + i + 8), v2_3 = vld1q_s32(s2 + i + 12);
                int32x4_t v3_0 = vld1q_s32(s3 + i), v3_1 = vld1q_s32(s3 + i + 4);
                int32x4_t v3_2 = vld1q_s32(s3 + i + 8), v3_3 = vld1q_s32(s3 + i + 12);

                v1_0 = vsubq_s32(v1_0, v2_0);
                v1_1 = vsubq_s32(v1_1, v2_1);
                v1_2 = vsubq_s32(v1_2, v2_2);
                v1_3 = vsubq_s32(v1_3, v2_3);
                v2_0 = vaddw_s16(v2_0, vget_low_s16(dLo));
                v2_1 = vaddw_high_s16(v2_1, dLo);
                v2_2 = vaddw_s16(v2_2, vget_low_s16(dHi));
                v2_3 = vaddw_high_s16(v2_3, dHi);
                v3_0 = vaddw_s16(v3_0, vget_low_s16(inLo));
                v3_1 = vaddw_high_s16(v3_1, inLo);
                v3_2 = vaddw_s16(v3_2, vget_low_s16(inHi));
                v3_3 = vaddw_high_s16(v3_3, inHi);
                v1_0 = vaddq_s32(v1_0, v3_0);
                v1_1 = vaddq_s32(v1_1, v3_1);
                v1_2 = vaddq_s32(v1_2, v3_2);
                v1_3 = vaddq_s32(v1_3, v3_3);
                v3_0 = vsubw_s16(v3_0, vget_low_s16(tpLo));
                v3_1 = vsubw_high_s16(v3_1, tpLo);
                v3_2 = vsubw_s16(v3_2, vget_low_s16(tpHi));
                v3_3 = vsubw_high_s16(v3_3, tpHi);

                vst1q_s32(s1 + i, v1_0); vst1q_s32(s1 + i + 4, v1_1);
                vst1q_s32(s1 + i + 8, v1_2); vst1q_s32(s1 + i + 12, v1_3);
                vst1q_s32(s2 + i, v2_0); vst1q_s32(s2 + i + 4, v2_1);
                vst1q_s32(s2 + i + 8, v2_2); vst1q_s32(s2 + i + 12, v2_3);
                vst1q_s32(s3 + i, v3_0); vst1q_s32(s3 + i + 4, v3_1);
                vst1q_s32(s3 + i + 8, v3_2); vst1q_s32(s3 + i + 12, v3_3);
            }
        }
    }
    return done;
}
#endif

void Blur32ColumnsRun(Simd::Level level, uint8_t* const* rows, int lanes, int h, int r)
{
    int done = 0;
    if (BlurSumsInRange(r))
    {
#ifdef OPENSHIINA_AVX2
        if (level == Simd::Level::Avx2)
            done = Blur32ColumnsAvx2(rows, lanes, h, r);
        else
#endif
#if defined(__aarch64__)
            if (level != Simd::Level::Plain)
            done = Blur32ColumnsNeon(rows, lanes, h, r);
#elif defined(OPENSHIINA_VECTORS)
            if (level != Simd::Level::Plain)
            done = Blur32ColumnsVectors<16>(rows, lanes, h, r);
#endif
    }
    (void)level;
    if (done < lanes)
        Blur32ColumnsPlain(rows, done, lanes - done, h, r);
}

void RuleWipePlain(uint8_t* out, const uint8_t* a, const uint8_t* b, const uint8_t* mask, int bytes, int16_t low, int16_t high, uint16_t start,
                   uint16_t q0, uint16_t q1)
{
    uint16_t q[2] = {q0, q1};
    for (int i = 0; i < bytes; i++)
    {
        int16_t m = int16_t(mask[i]);
        bool aboveLow = m > low, belowHigh = high > m, between = aboveLow && belowHigh;
        int t = between ? (uint16_t(uint16_t(m - start) * q[i & 1]) >> 8) & 0xFF : 0;
        int rest = between ? uint16_t(-t) & 0xFF : 0;
        int outside = (aboveLow ? 0 : a[i]) | (belowHigh ? 0 : b[i]);
        out[i] = uint8_t(uint16_t(a[i] * rest + b[i] * t) >> 8 | outside);
    }
}

#ifdef OPENSHIINA_VECTORS

/// rule wipe L / 2 bytes at a time in native L-byte 16-bit vectors (8 bytes per 128-bit register
/// on SSE2 / NEON, 16 bytes per 256-bit register on AVX2), keeping the x86 code's signed 16-bit
/// comparisons (pcmpgtw), 16-bit wrapping products, and alternating even/odd byte quotient pair.
template <int L>
[[gnu::always_inline]] inline int RuleWipeVectors(uint8_t* out, const uint8_t* a, const uint8_t* b, const uint8_t* mask, int bytes, int16_t low,
                                                  int16_t high, uint16_t start, uint16_t q0, uint16_t q1)
{
    constexpr int Step = L / 2;
    using Half = typename Simd::Lanes<L>::Half;
    using U16 = typename Simd::Lanes<L>::U16;
    typedef int16_t I16 __attribute__((vector_size(L)));
    uint16_t qInit[Step];
    for (int k = 0; k < Step; k++)
        qInit[k] = (k & 1) != 0 ? q1 : q0;
    U16 qVec;
    std::memcpy(&qVec, qInit, L);
    U16 zero = {};
    int p = 0;
    for (; p + Step <= bytes; p += Step)
    {
        Half va, vb, vm;
        std::memcpy(&va, a + p, Step);
        std::memcpy(&vb, b + p, Step);
        std::memcpy(&vm, mask + p, Step);
        I16 m = __builtin_convertvector(vm, I16);
        I16 aboveLow = m > low;
        I16 belowHigh = high > m;
        U16 uAbove = (U16)aboveLow;
        U16 uBelow = (U16)belowHigh;
        U16 uBetween = uAbove & uBelow;
        U16 prod = ((U16)m - start) * qVec;
        U16 t = (prod >> 8) & uBetween;
        U16 rest = (zero - t) & uint16_t(0xFF);
        U16 wa = __builtin_convertvector(va, U16);
        U16 wb = __builtin_convertvector(vb, U16);
        U16 outside = (wa & ~uAbove) | (wb & ~uBelow);
        U16 blended = (wa * rest + wb * t) >> 8;
        Half res = __builtin_convertvector(blended | outside, Half);
        std::memcpy(out + p, &res, Step);
    }
    return p;
}

#ifdef OPENSHIINA_AVX2
[[gnu::target("avx2")]] int RuleWipeAvx2(uint8_t* out, const uint8_t* a, const uint8_t* b, const uint8_t* mask, int bytes, int16_t low, int16_t high,
                                         uint16_t start, uint16_t q0, uint16_t q1)
{
    return RuleWipeVectors<32>(out, a, b, mask, bytes, low, high, start, q0, q1);
}
#endif

#endif

void RuleWipeRun(Simd::Level level, uint8_t* out, const uint8_t* a, const uint8_t* b, const uint8_t* mask, int bytes, int16_t low, int16_t high,
                 uint16_t start, uint16_t q0, uint16_t q1)
{
    int done = 0;
#ifdef OPENSHIINA_AVX2
    if (level == Simd::Level::Avx2)
        done = RuleWipeAvx2(out, a, b, mask, bytes, low, high, start, q0, q1);
    else
#endif
#ifdef OPENSHIINA_VECTORS
        if (level != Simd::Level::Plain)
        done = RuleWipeVectors<16>(out, a, b, mask, bytes, low, high, start, q0, q1);
#endif
    (void)level;
    if (done < bytes)
        RuleWipePlain(out + done, a + done, b + done, mask + done, bytes - done, low, high, start, q0, q1);
}

void Scale16RowPlain(uint8_t* out, int from, int to, const int* shape, const uint32_t* colFirst, const uint32_t* colLast,
                     const Scale16Source* sources, int count)
{
    for (int c = from; c < to; c++)
    {
        int f = shape[4 * c], a = shape[4 * c + 1], b = shape[4 * c + 2], flags = shape[4 * c + 3];
        uint32_t cf = colFirst[c], cl = colLast[c];
        int a0 = 0, a1 = 0, a2 = 0, a3 = 0;
        bool notOpaque = false;
        for (int k = 0; k < count; k++)
        {
            const Scale16Source& s = sources[k];
            if (s.Bytes != nullptr)
            {
                const uint8_t* src = s.Bytes;
                if ((flags & 0x80) != 0)
                {
                    int w = int(Scale16Weight(cf, s.Wy)), i = f * 4;
                    a0 += src[i] * w;
                    a1 += src[i + 1] * w;
                    a2 += src[i + 2] * w;
                    a3 += src[i + 3] * w;
                    notOpaque |= src[i + 3] != 0xFF;
                }
                if (b > a)
                {
                    int s0 = 0, s1 = 0, s2 = 0, s3 = 0;
                    for (int x = a, i = a * 4; x < b; x++, i += 4)
                    {
                        s0 += src[i];
                        s1 += src[i + 1];
                        s2 += src[i + 2];
                        s3 += src[i + 3];
                        notOpaque |= src[i + 3] != 0xFF;
                    }
                    int w = int(s.WholeWeight);
                    a0 += s0 * w;
                    a1 += s1 * w;
                    a2 += s2 * w;
                    a3 += s3 * w;
                }
                if ((flags & 0x40) != 0)
                {
                    int w = int(Scale16Weight(cl, s.Wy)), i = b * 4;
                    a0 += src[i] * w;
                    a1 += src[i + 1] * w;
                    a2 += src[i + 2] * w;
                    a3 += src[i + 3] * w;
                    notOpaque |= src[i + 3] != 0xFF;
                }
            }
            else
            {
                const uint16_t* sum = s.Sums;
                const uint8_t* and_ = s.And;
                if ((flags & 0x80) != 0)
                {
                    int w = int(Scale16Weight(cf, s.Wy)), i = f * 4;
                    a0 += sum[i] * w;
                    a1 += sum[i + 1] * w;
                    a2 += sum[i + 2] * w;
                    a3 += sum[i + 3] * w;
                    notOpaque |= and_[i + 3] != 0xFF;
                }
                if (b > a)
                {
                    int s0 = 0, s1 = 0, s2 = 0, s3 = 0;
                    for (int x = a, i = a * 4; x < b; x++, i += 4)
                    {
                        s0 += sum[i];
                        s1 += sum[i + 1];
                        s2 += sum[i + 2];
                        s3 += sum[i + 3];
                        notOpaque |= and_[i + 3] != 0xFF;
                    }
                    int w = int(s.WholeWeight);
                    a0 += s0 * w;
                    a1 += s1 * w;
                    a2 += s2 * w;
                    a3 += s3 * w;
                }
                if ((flags & 0x40) != 0)
                {
                    int w = int(Scale16Weight(cl, s.Wy)), i = b * 4;
                    a0 += sum[i] * w;
                    a1 += sum[i + 1] * w;
                    a2 += sum[i + 2] * w;
                    a3 += sum[i + 3] * w;
                    notOpaque |= and_[i + 3] != 0xFF;
                }
            }
            a0 &= 0xFFFF;
            a1 &= 0xFFFF;
            a2 &= 0xFFFF;
            a3 &= 0xFFFF;
        }
        int o = c * 4;
        out[o] = uint8_t(a0 >> 8);
        out[o + 1] = uint8_t(a1 >> 8);
        out[o + 2] = uint8_t(a2 >> 8);
        out[o + 3] = notOpaque ? uint8_t(a3 >> 8) : uint8_t(0xFF);
    }
}

#ifdef OPENSHIINA_VECTORS

/// scale16 one destination column a step in native 128-bit (SSE2 / NEON) or 256-bit (AVX2) 16-bit
/// vectors: packs the column's partial first and last pixels into one 128-bit multiply-add and sums
/// whole pixels 2 at a time (SSE2 / NEON) or 4 at a time (AVX2), tracking opaqueness alongside.
template <int L>
[[gnu::always_inline]] inline int Scale16RowVectors(uint8_t* out, int nc, const int* shape, const uint32_t* colFirst, const uint32_t* colLast,
                                                    const Scale16Source* sources, int count)
{
    using U16x8 = Simd::Lanes<16>::U16;
    using U64x2 = Simd::Lanes<16>::U64;
    using B8 = Simd::Lanes<16>::Half;
    using U16W = typename Simd::Lanes<L>::U16;
    using HalfW = typename Simd::Lanes<L>::Half;
    constexpr uint64_t Spread = 0x0001000100010001ull;
    // Fast path for Scale16Weight when every weight fits in low 15 bits and product >> 8 < 0x8000
    uint32_t maxColW = 0;
    for (int c = 0; c < nc; c++)
    {
        if (colFirst[c] > maxColW)
            maxColW = colFirst[c];
        if (colLast[c] > maxColW)
            maxColW = colLast[c];
    }
    bool simpleRow[3] = {};
    for (int k = 0; k < count; k++)
        simpleRow[k] = maxColW <= 0x7FFFu && sources[k].Wy <= 0x7FFFu && uint64_t(maxColW) * sources[k].Wy < (uint64_t(0x8000) << 8);

    for (int c = 0; c < nc; c++)
    {
        const int* sj = shape + 4 * c;
        int f = sj[0], a = sj[1], b = sj[2], flags = sj[3];
        bool hasFirst = (flags & 0x80) != 0, hasLast = (flags & 0x40) != 0;
        uint32_t cf = colFirst[c], cl = colLast[c];
        U16x8 acc = {};
        uint8_t opa = 0xFF;
        for (int k = 0; k < count; k++)
        {
            const Scale16Source& srcKind = sources[k];
            uint32_t wy = srcKind.Wy;
            uint16_t wWhole = srcKind.WholeWeight;
            bool simple = simpleRow[k];
            uint64_t wf = hasFirst ? (simple ? ((cf * wy) >> 8) : Scale16Weight(cf, wy)) * Spread : 0;
            uint64_t wl = hasLast ? (simple ? ((cl * wy) >> 8) : Scale16Weight(cl, wy)) * Spread : 0;
            if (srcKind.Bytes != nullptr)
            {
                const uint8_t* src = srcKind.Bytes;
                uint32_t pf = 0, pl = 0;
                if (hasFirst)
                {
                    std::memcpy(&pf, src + 4 * f, 4);
                    opa &= uint8_t(pf >> 24);
                }
                if (hasLast)
                {
                    std::memcpy(&pl, src + 4 * b, 4);
                    opa &= uint8_t(pl >> 24);
                }
                if (hasFirst || hasLast)
                {
                    uint64_t fl64 = uint64_t(pf) | (uint64_t(pl) << 32);
                    B8 fl8;
                    std::memcpy(&fl8, &fl64, 8);
                    U16x8 fl = __builtin_convertvector(fl8, U16x8);
                    acc += fl * (U16x8)U64x2{wf, wl};
                }
                if (b > a)
                {
                    U16x8 wsum = {};
                    int x = a;
                    if constexpr (L == 32)
                    {
                        if (x + 4 <= b)
                        {
                            U16W wsum32 = {};
                            for (; x + 4 <= b; x += 4)
                            {
                                HalfW four;
                                std::memcpy(&four, src + 4 * x, 16);
                                wsum32 += __builtin_convertvector(four, U16W);
                                opa &= src[4 * x + 3] & src[4 * x + 7] & src[4 * x + 11] & src[4 * x + 15];
                            }
                            uint16_t tmp[16];
                            std::memcpy(tmp, &wsum32, 32);
                            U16x8 lo, hi;
                            std::memcpy(&lo, tmp, 16);
                            std::memcpy(&hi, tmp + 8, 16);
                            wsum += lo + hi;
                        }
                    }
                    for (; x + 2 <= b; x += 2)
                    {
                        B8 two;
                        std::memcpy(&two, src + 4 * x, 8);
                        wsum += __builtin_convertvector(two, U16x8);
                        opa &= src[4 * x + 3] & src[4 * x + 7];
                    }
                    if (x < b)
                    {
                        uint32_t tail;
                        std::memcpy(&tail, src + 4 * x, 4);
                        opa &= uint8_t(tail >> 24);
                        uint64_t t64 = tail;
                        B8 t8;
                        std::memcpy(&t8, &t64, 8);
                        wsum += __builtin_convertvector(t8, U16x8);
                    }
                    acc += wsum * wWhole;
                }
            }
            else
            {
                const uint16_t* sum = srcKind.Sums;
                const uint8_t* and_ = srcKind.And;
                uint64_t pf = 0, pl = 0;
                if (hasFirst)
                {
                    std::memcpy(&pf, sum + 4 * f, 8);
                    opa &= and_[4 * f + 3];
                }
                if (hasLast)
                {
                    std::memcpy(&pl, sum + 4 * b, 8);
                    opa &= and_[4 * b + 3];
                }
                if (hasFirst || hasLast)
                    acc += (U16x8)U64x2{pf, pl} * (U16x8)U64x2{wf, wl};
                if (b > a)
                {
                    U16x8 wsum = {};
                    int x = a;
                    if constexpr (L == 32)
                    {
                        if (x + 4 <= b)
                        {
                            U16W wsum32 = {};
                            for (; x + 4 <= b; x += 4)
                            {
                                U16W four;
                                std::memcpy(&four, sum + 4 * x, 32);
                                wsum32 += four;
                                opa &= and_[4 * x + 3] & and_[4 * x + 7] & and_[4 * x + 11] & and_[4 * x + 15];
                            }
                            uint16_t tmp[16];
                            std::memcpy(tmp, &wsum32, 32);
                            U16x8 lo, hi;
                            std::memcpy(&lo, tmp, 16);
                            std::memcpy(&hi, tmp + 8, 16);
                            wsum += lo + hi;
                        }
                    }
                    for (; x + 2 <= b; x += 2)
                    {
                        U16x8 two;
                        std::memcpy(&two, sum + 4 * x, 16);
                        wsum += two;
                        opa &= and_[4 * x + 3] & and_[4 * x + 7];
                    }
                    if (x < b)
                    {
                        uint64_t tail;
                        std::memcpy(&tail, sum + 4 * x, 8);
                        opa &= and_[4 * x + 3];
                        wsum += (U16x8)U64x2{tail, 0};
                    }
                    acc += wsum * wWhole;
                }
            }
        }
        uint16_t lanes[8];
        std::memcpy(lanes, &acc, 16);
        int o = c * 4;
        out[o] = uint8_t(uint16_t(lanes[0] + lanes[4]) >> 8);
        out[o + 1] = uint8_t(uint16_t(lanes[1] + lanes[5]) >> 8);
        out[o + 2] = uint8_t(uint16_t(lanes[2] + lanes[6]) >> 8);
        out[o + 3] = opa == 0xFF ? uint8_t(0xFF) : uint8_t(uint16_t(lanes[3] + lanes[7]) >> 8);
    }
    return nc;
}

#ifdef OPENSHIINA_AVX2
[[gnu::target("avx2")]] int Scale16RowAvx2(uint8_t* out, int nc, const int* shape, const uint32_t* colFirst, const uint32_t* colLast,
                                           const Scale16Source* sources, int count)
{
    return Scale16RowVectors<32>(out, nc, shape, colFirst, colLast, sources, count);
}
#endif

#endif

void Scale16RowRun(Simd::Level level, uint8_t* out, int nc, const int* shape, const uint32_t* colFirst, const uint32_t* colLast,
                   const Scale16Source* sources, int count)
{
    int done = 0;
#ifdef OPENSHIINA_AVX2
    if (level == Simd::Level::Avx2)
        done = Scale16RowAvx2(out, nc, shape, colFirst, colLast, sources, count);
    else
#endif
#ifdef OPENSHIINA_VECTORS
        if (level != Simd::Level::Plain)
        done = Scale16RowVectors<16>(out, nc, shape, colFirst, colLast, sources, count);
#endif
    (void)level;
    if (done < nc)
        Scale16RowPlain(out, done, nc, shape, colFirst, colLast, sources, count);
}

void SepiaPlain(uint8_t* dst, const uint8_t* src, int bytes)
{
    for (int i = 0; i + 3 <= bytes; i += 3)
    {
        int b0 = src[i], b1 = src[i + 1], b2 = src[i + 2];
        int y = (b0 * 151 + b1 * 77 + b2 * 29) >> 8;
        dst[i] = uint8_t(y * 145 >> 8);
        dst[i + 1] = uint8_t(y * 200 >> 8);
        dst[i + 2] = uint8_t(y * 240 >> 8);
    }
}

#ifdef OPENSHIINA_VECTORS

/// Unpacks 24 BGR bytes (v0 = bytes 0..15, v1 = bytes 8..23) into 8-byte channel vectors b0, b1, b2
/// and packs 8-byte channel results back into 16 + 8 BGR bytes (in-place safe: loads finish first).
[[gnu::always_inline]] inline void SepiaUnpack24(const uint8_t* s, Simd::Lanes<16>::Half& b0, Simd::Lanes<16>::Half& b1,
                                                 Simd::Lanes<16>::Half& b2)
{
    using U8 = Simd::Lanes<16>::U8;
    U8 v0, v1;
    std::memcpy(&v0, s, 16);
    std::memcpy(&v1, s + 8, 16);
#if defined(__clang__)
    b0 = __builtin_shufflevector(v0, v1, 0, 3, 6, 9, 12, 15, 26, 29);
    b1 = __builtin_shufflevector(v0, v1, 1, 4, 7, 10, 13, 24, 27, 30);
    b2 = __builtin_shufflevector(v0, v1, 2, 5, 8, 11, 14, 25, 28, 31);
#else
    const U8 m0 = {0, 3, 6, 9, 12, 15, 26, 29, 0, 0, 0, 0, 0, 0, 0, 0};
    const U8 m1 = {1, 4, 7, 10, 13, 24, 27, 30, 0, 0, 0, 0, 0, 0, 0, 0};
    const U8 m2 = {2, 5, 8, 11, 14, 25, 28, 31, 0, 0, 0, 0, 0, 0, 0, 0};
    U8 t0 = __builtin_shuffle(v0, v1, m0);
    U8 t1 = __builtin_shuffle(v0, v1, m1);
    U8 t2 = __builtin_shuffle(v0, v1, m2);
    std::memcpy(&b0, &t0, 8);
    std::memcpy(&b1, &t1, 8);
    std::memcpy(&b2, &t2, 8);
#endif
}

[[gnu::always_inline]] inline void SepiaPack24(uint8_t* d, const Simd::Lanes<16>::Half& o0, const Simd::Lanes<16>::Half& o1,
                                               const Simd::Lanes<16>::Half& o2)
{
    using U8 = Simd::Lanes<16>::U8;
#if defined(__clang__)
    U8 o01 = __builtin_shufflevector(o0, o1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15);
    U8 o2z = __builtin_shufflevector(o2, o2, 0, 1, 2, 3, 4, 5, 6, 7, 0, 0, 0, 0, 0, 0, 0, 0);
    U8 out0 = __builtin_shufflevector(o01, o2z, 0, 8, 16, 1, 9, 17, 2, 10, 18, 3, 11, 19, 4, 12, 20, 5);
    Simd::Lanes<16>::Half out1 = __builtin_shufflevector(o01, o2z, 13, 21, 6, 14, 22, 7, 15, 23);
    std::memcpy(d, &out0, 16);
    std::memcpy(d + 16, &out1, 8);
#else
    uint8_t buf01[16], buf2[16] = {};
    std::memcpy(buf01, &o0, 8);
    std::memcpy(buf01 + 8, &o1, 8);
    std::memcpy(buf2, &o2, 8);
    U8 o01, o2z;
    std::memcpy(&o01, buf01, 16);
    std::memcpy(&o2z, buf2, 16);
    const U8 mOut0 = {0, 8, 16, 1, 9, 17, 2, 10, 18, 3, 11, 19, 4, 12, 20, 5};
    const U8 mOut1 = {13, 21, 6, 14, 22, 7, 15, 23, 0, 0, 0, 0, 0, 0, 0, 0};
    U8 out0 = __builtin_shuffle(o01, o2z, mOut0);
    U8 out1 = __builtin_shuffle(o01, o2z, mOut1);
    std::memcpy(d, &out0, 16);
    std::memcpy(d + 16, &out1, 8);
#endif
}

/// sepia 8 BGR pixels (24 bytes) at a time in 128-bit 16-bit vectors (SSE2 / NEON), or 16 pixels
/// (48 bytes) in 256-bit 16-bit vectors (AVX2). All products fit in uint16_t without overflow.
template <int L>
[[gnu::always_inline]] inline int SepiaVectors(uint8_t* dst, const uint8_t* src, int bytes)
{
    constexpr int Step = (L / 2) * 3; // 24 bytes (8 px) for L=16, 48 bytes (16 px) for L=32
    using Half = typename Simd::Lanes<L>::Half;
    using U16 = typename Simd::Lanes<L>::U16;
    using H8 = Simd::Lanes<16>::Half;
#if !defined(__clang__) && !defined(__ARM_NEON)
    if constexpr (L == 16)
    {
        // Baseline SSE2 lacks pshufb: pack 4 BGR pixels into 4-byte lanes, multiply-sum-broadcast
        // using baseline SSE2 pshuflw/pshufhw, and write overlapping 4-byte stores (in-place safe).
        const U16 wY = {151, 77, 29, 0, 151, 77, 29, 0};
        const U16 wOut = {145, 200, 240, 0, 145, 200, 240, 0};
        const U16 shuf1 = {1, 0, 3, 2, 5, 4, 7, 6};
        const U16 shuf2 = {2, 3, 0, 1, 6, 7, 4, 5};
        int q = 0;
        for (; q + 13 <= bytes; q += 12)
        {
            const uint8_t* s = src + q;
            uint32_t p0, p1, p2, p3;
            std::memcpy(&p0, s, 4);
            std::memcpy(&p1, s + 3, 4);
            std::memcpy(&p2, s + 6, 4);
            std::memcpy(&p3, s + 9, 4);
            uint64_t lo64 = uint64_t(p0) | (uint64_t(p1) << 32);
            uint64_t hi64 = uint64_t(p2) | (uint64_t(p3) << 32);
            H8 bLo, bHi;
            std::memcpy(&bLo, &lo64, 8);
            std::memcpy(&bHi, &hi64, 8);
            U16 mLo = __builtin_convertvector(bLo, U16) * wY;
            U16 mHi = __builtin_convertvector(bHi, U16) * wY;
            mLo += __builtin_shuffle(mLo, shuf1);
            mHi += __builtin_shuffle(mHi, shuf1);
            mLo += __builtin_shuffle(mLo, shuf2);
            mHi += __builtin_shuffle(mHi, shuf2);
            U16 oLo = ((mLo >> 8) * wOut) >> 8;
            U16 oHi = ((mHi >> 8) * wOut) >> 8;
            H8 rLo = __builtin_convertvector(oLo, H8);
            H8 rHi = __builtin_convertvector(oHi, H8);
            uint32_t out01[2], out23[2];
            std::memcpy(out01, &rLo, 8);
            std::memcpy(out23, &rHi, 8);
            uint8_t* d = dst + q;
            std::memcpy(d, &out01[0], 4);
            std::memcpy(d + 3, &out01[1], 4);
            std::memcpy(d + 6, &out23[0], 4);
            uint16_t tail2 = uint16_t(out23[1]);
            std::memcpy(d + 9, &tail2, 2);
            d[11] = uint8_t(out23[1] >> 16);
        }
        return q;
    }
#endif
    int p = 0;
    for (; p + Step <= bytes; p += Step)
    {
        Half b0, b1, b2;
        if constexpr (L == 16)
        {
            SepiaUnpack24(src + p, b0, b1, b2);
        }
        else
        {
            H8 a0, a1, a2, c0, c1, c2;
            SepiaUnpack24(src + p, a0, a1, a2);
            SepiaUnpack24(src + p + 24, c0, c1, c2);
            uint8_t t0[16], t1[16], t2[16];
            std::memcpy(t0, &a0, 8);
            std::memcpy(t0 + 8, &c0, 8);
            std::memcpy(t1, &a1, 8);
            std::memcpy(t1 + 8, &c1, 8);
            std::memcpy(t2, &a2, 8);
            std::memcpy(t2 + 8, &c2, 8);
            std::memcpy(&b0, t0, 16);
            std::memcpy(&b1, t1, 16);
            std::memcpy(&b2, t2, 16);
        }
        U16 y = (__builtin_convertvector(b0, U16) * uint16_t(151) + __builtin_convertvector(b1, U16) * uint16_t(77)
                 + __builtin_convertvector(b2, U16) * uint16_t(29))
                >> 8;
        Half o0 = __builtin_convertvector((y * uint16_t(145)) >> 8, Half);
        Half o1 = __builtin_convertvector((y * uint16_t(200)) >> 8, Half);
        Half o2 = __builtin_convertvector((y * uint16_t(240)) >> 8, Half);
        if constexpr (L == 16)
        {
            SepiaPack24(dst + p, o0, o1, o2);
        }
        else
        {
            uint8_t t0[16], t1[16], t2[16];
            std::memcpy(t0, &o0, 16);
            std::memcpy(t1, &o1, 16);
            std::memcpy(t2, &o2, 16);
            H8 a0, a1, a2, c0, c1, c2;
            std::memcpy(&a0, t0, 8);
            std::memcpy(&c0, t0 + 8, 8);
            std::memcpy(&a1, t1, 8);
            std::memcpy(&c1, t1 + 8, 8);
            std::memcpy(&a2, t2, 8);
            std::memcpy(&c2, t2 + 8, 8);
            SepiaPack24(dst + p, a0, a1, a2);
            SepiaPack24(dst + p + 24, c0, c1, c2);
        }
    }
    return p;
}

#ifdef OPENSHIINA_AVX2
[[gnu::target("avx2")]] int SepiaAvx2(uint8_t* dst, const uint8_t* src, int bytes)
{
    return SepiaVectors<32>(dst, src, bytes);
}
#endif

#endif

void SepiaRun(Simd::Level level, uint8_t* dst, const uint8_t* src, int bytes)
{
    int done = 0;
#ifdef OPENSHIINA_AVX2
    if (level == Simd::Level::Avx2)
        done = SepiaAvx2(dst, src, bytes);
    else
#endif
#ifdef OPENSHIINA_VECTORS
        if (level != Simd::Level::Plain)
        done = SepiaVectors<16>(dst, src, bytes);
#endif
    (void)level;
    if (done < bytes)
        SepiaPlain(dst + done, src + done, bytes - done);
}

void Enlarge16MixRowsPlain(uint8_t* out, const uint8_t* upper, const uint8_t* lower, int bytes, uint16_t wa, uint16_t wb)
{
    for (int i = 0; i < bytes; i++)
        out[i] = uint8_t(((((upper[i] * int(wa)) & 0xFFFF) + ((lower[i] * int(wb)) & 0xFFFF)) & 0xFFFF) >> 8);
}

void Enlarge16ColumnsPlain(uint8_t* out, const uint8_t* src, int from, int to, const int* fromLeft, const int* fromRight, const uint16_t* leftW,
                           const uint16_t* rightW, const uint8_t* opaqueMask)
{
    for (int c = from, o = from * 4; c < to; c++, o += 4)
    {
        int pl = fromLeft[c] * 4, pr = fromRight[c] * 4;
        for (int k = 0; k < 4; k++)
        {
            int sum = (((src[pl + k] * int(leftW[o + k])) & 0xFFFF) + ((src[pr + k] * int(rightW[o + k])) & 0xFFFF)) & 0xFFFF;
            uint8_t v = uint8_t(sum >> 8);
            if (opaqueMask != nullptr)
                v |= opaqueMask[o + k];
            out[o + k] = v;
        }
    }
}

#ifdef OPENSHIINA_VECTORS

/// enlarge16 vertical mix L / 2 bytes a step in native L-byte 16-bit vectors (8 bytes per 128-bit
/// register on SSE2 / NEON, 16 bytes per 256-bit register on AVX2).
template <int L>
[[gnu::always_inline]] inline int Enlarge16MixRowsVectors(uint8_t* out, const uint8_t* upper, const uint8_t* lower, int bytes, uint16_t wa,
                                                          uint16_t wb)
{
    constexpr int Step = L / 2;
    using Half = typename Simd::Lanes<L>::Half;
    using U16 = typename Simd::Lanes<L>::U16;
    int p = 0;
    for (; p + Step <= bytes; p += Step)
    {
        Half va, vb;
        std::memcpy(&va, upper + p, Step);
        std::memcpy(&vb, lower + p, Step);
        U16 sum = __builtin_convertvector(va, U16) * wa + __builtin_convertvector(vb, U16) * wb;
        Half res = __builtin_convertvector(sum >> 8, Half);
        std::memcpy(out + p, &res, Step);
    }
    return p;
}

/// enlarge16 horizontal mix L / 8 destination pixels a step (2 pixels per 128-bit vector on SSE2 /
/// NEON, 4 per 256-bit vector on AVX2): branchless gather of left/right pixels, contiguous 16-bit
/// weights, and optional opaque byte-0 OR mask.
template <int L>
[[gnu::always_inline]] inline int Enlarge16ColumnsVectors(uint8_t* out, const uint8_t* src, int columns, const int* fromLeft, const int* fromRight,
                                                          const uint16_t* leftW, const uint16_t* rightW, const uint8_t* opaqueMask)
{
    constexpr int Cols = L / 8;
    using Half = typename Simd::Lanes<L>::Half;
    using U16 = typename Simd::Lanes<L>::U16;
    int c = 0;
    for (; c + Cols <= columns; c += Cols)
    {
        uint32_t pl[Cols], pr[Cols];
        for (int j = 0; j < Cols; j++)
        {
            std::memcpy(&pl[j], src + 4 * fromLeft[c + j], 4);
            std::memcpy(&pr[j], src + 4 * fromRight[c + j], 4);
        }
        Half hl, hr;
        if constexpr (Cols == 2)
        {
            uint64_t l64 = uint64_t(pl[0]) | (uint64_t(pl[1]) << 32);
            uint64_t r64 = uint64_t(pr[0]) | (uint64_t(pr[1]) << 32);
            std::memcpy(&hl, &l64, 8);
            std::memcpy(&hr, &r64, 8);
        }
        else
        {
            typedef uint32_t U32x4 __attribute__((vector_size(16)));
            U32x4 l32 = {pl[0], pl[1], pl[2], pl[3]};
            U32x4 r32 = {pr[0], pr[1], pr[2], pr[3]};
            hl = (Half)l32;
            hr = (Half)r32;
        }
        U16 wl, wr;
        std::memcpy(&wl, leftW + 4 * c, L);
        std::memcpy(&wr, rightW + 4 * c, L);
        U16 sum = __builtin_convertvector(hl, U16) * wl + __builtin_convertvector(hr, U16) * wr;
        Half res = __builtin_convertvector(sum >> 8, Half);
        if (opaqueMask != nullptr)
        {
            Half om;
            std::memcpy(&om, opaqueMask + 4 * c, L / 2);
            res |= om;
        }
        std::memcpy(out + 4 * c, &res, L / 2);
    }
    return c;
}

#ifdef OPENSHIINA_AVX2
[[gnu::target("avx2")]] int Enlarge16MixRowsAvx2(uint8_t* out, const uint8_t* upper, const uint8_t* lower, int bytes, uint16_t wa, uint16_t wb)
{
    return Enlarge16MixRowsVectors<32>(out, upper, lower, bytes, wa, wb);
}

[[gnu::target("avx2")]] int Enlarge16ColumnsAvx2(uint8_t* out, const uint8_t* src, int columns, const int* fromLeft, const int* fromRight,
                                                 const uint16_t* leftW, const uint16_t* rightW, const uint8_t* opaqueMask)
{
    return Enlarge16ColumnsVectors<32>(out, src, columns, fromLeft, fromRight, leftW, rightW, opaqueMask);
}
#endif

#endif

void Enlarge16MixRowsRun(Simd::Level level, uint8_t* out, const uint8_t* upper, const uint8_t* lower, int bytes, uint16_t wa, uint16_t wb)
{
    int done = 0;
#ifdef OPENSHIINA_AVX2
    if (level == Simd::Level::Avx2)
        done = Enlarge16MixRowsAvx2(out, upper, lower, bytes, wa, wb);
    else
#endif
#ifdef OPENSHIINA_VECTORS
        if (level != Simd::Level::Plain)
        done = Enlarge16MixRowsVectors<16>(out, upper, lower, bytes, wa, wb);
#endif
    (void)level;
    if (done < bytes)
        Enlarge16MixRowsPlain(out + done, upper + done, lower + done, bytes - done, wa, wb);
}

void Enlarge16ColumnsRun(Simd::Level level, uint8_t* out, const uint8_t* src, int columns, const int* fromLeft, const int* fromRight,
                         const uint16_t* leftW, const uint16_t* rightW, const uint8_t* opaqueMask)
{
    int done = 0;
#ifdef OPENSHIINA_AVX2
    if (level == Simd::Level::Avx2)
        done = Enlarge16ColumnsAvx2(out, src, columns, fromLeft, fromRight, leftW, rightW, opaqueMask);
    else
#endif
#ifdef OPENSHIINA_VECTORS
        if (level != Simd::Level::Plain)
        done = Enlarge16ColumnsVectors<16>(out, src, columns, fromLeft, fromRight, leftW, rightW, opaqueMask);
#endif
    (void)level;
    if (done < columns)
        Enlarge16ColumnsPlain(out, src, done, columns, fromLeft, fromRight, leftW, rightW, opaqueMask);
}

} // namespace

void Blur32Rows(Simd::Level level, const uint8_t* const* srcs, uint8_t* const* dsts, int rows, int n, int r)
{
    if (rows <= 0 || n <= 0 || r <= 0)
        return;
    std::vector<uint8_t> savedIn;
    if (Verify() && level != Simd::Level::Plain)
    {
        savedIn.resize(size_t(rows) * size_t(n) * 4);
        for (int k = 0; k < rows; k++)
            std::memcpy(savedIn.data() + size_t(k) * size_t(n) * 4, srcs[k], size_t(n) * 4);
    }
    Blur32RowsRun(level, srcs, dsts, rows, n, r);
    if (!savedIn.empty())
    {
        std::vector<uint8_t> plainOut(savedIn.size());
        std::vector<const uint8_t*> pSrcs(static_cast<size_t>(rows));
        std::vector<uint8_t*> pDsts(static_cast<size_t>(rows));
        for (int k = 0; k < rows; k++)
        {
            pSrcs[size_t(k)] = savedIn.data() + size_t(k) * size_t(n) * 4;
            pDsts[size_t(k)] = plainOut.data() + size_t(k) * size_t(n) * 4;
        }
        Blur32RowsPlain(pSrcs.data(), pDsts.data(), rows, n, r);
        bool same = true;
        for (int k = 0; k < rows && same; k++)
            same = std::memcmp(pDsts[size_t(k)], dsts[k], size_t(n) * 4) == 0;
        if (!same)
        {
            Differs("blur32 rows", level, rows * n * 4);
            for (int k = 0; k < rows; k++)
                std::memcpy(dsts[k], pDsts[size_t(k)], size_t(n) * 4);
        }
    }
}

void Blur32Columns(Simd::Level level, uint8_t* const* rows, int lanes, int h, int r)
{
    if (lanes <= 0 || h <= 0 || r <= 0)
        return;
    std::vector<uint8_t> plainBuf;
    if (Verify() && level != Simd::Level::Plain)
    {
        plainBuf.resize(size_t(h) * size_t(lanes));
        for (int y = 0; y < h; y++)
            std::memcpy(plainBuf.data() + size_t(y) * size_t(lanes), rows[y], size_t(lanes));
    }
    Blur32ColumnsRun(level, rows, lanes, h, r);
    if (!plainBuf.empty())
    {
        std::vector<uint8_t*> pRows(static_cast<size_t>(h));
        for (int y = 0; y < h; y++)
            pRows[size_t(y)] = plainBuf.data() + size_t(y) * size_t(lanes);
        Blur32ColumnsPlain(pRows.data(), 0, lanes, h, r);
        bool same = true;
        for (int y = 0; y < h && same; y++)
            same = std::memcmp(pRows[size_t(y)], rows[y], size_t(lanes)) == 0;
        if (!same)
        {
            Differs("blur32 columns", level, lanes * h);
            for (int y = 0; y < h; y++)
                std::memcpy(rows[y], pRows[size_t(y)], size_t(lanes));
        }
    }
}

void RuleWipe(Simd::Level level, uint8_t* out, const uint8_t* a, const uint8_t* b, const uint8_t* mask, int bytes, int16_t low, int16_t high,
              uint16_t start, uint16_t q0, uint16_t q1)
{
    if (bytes <= 0)
        return;
    RuleWipeRun(level, out, a, b, mask, bytes, low, high, start, q0, q1);
    if (Verify() && level != Simd::Level::Plain)
    {
        std::vector<uint8_t> plain(static_cast<size_t>(bytes));
        RuleWipePlain(plain.data(), a, b, mask, bytes, low, high, start, q0, q1);
        if (std::memcmp(plain.data(), out, plain.size()) != 0)
        {
            Differs("rule wipe", level, bytes);
            std::memcpy(out, plain.data(), plain.size());
        }
    }
}

void Scale16Row(Simd::Level level, uint8_t* out, int nc, const int* shape, const uint32_t* colFirst, const uint32_t* colLast,
                const Scale16Source* sources, int count)
{
    if (nc <= 0)
        return;
    Scale16RowRun(level, out, nc, shape, colFirst, colLast, sources, count);
    if (Verify() && level != Simd::Level::Plain)
    {
        std::vector<uint8_t> plain(size_t(nc) * 4);
        Scale16RowPlain(plain.data(), 0, nc, shape, colFirst, colLast, sources, count);
        if (std::memcmp(plain.data(), out, plain.size()) != 0)
        {
            Differs("scale16 row", level, nc * 4);
            std::memcpy(out, plain.data(), plain.size());
        }
    }
}

void Sepia(Simd::Level level, uint8_t* dst, const uint8_t* src, int bytes)
{
    int n = (bytes / 3) * 3;
    if (n <= 0)
        return;
    std::vector<uint8_t> savedIn;
    if (Verify() && level != Simd::Level::Plain)
        savedIn.assign(src, src + n);
    SepiaRun(level, dst, src, n);
    if (!savedIn.empty())
    {
        std::vector<uint8_t> plain(static_cast<size_t>(n));
        SepiaPlain(plain.data(), savedIn.data(), n);
        if (std::memcmp(plain.data(), dst, plain.size()) != 0)
        {
            Differs("sepia", level, n);
            std::memcpy(dst, plain.data(), plain.size());
        }
    }
}

void Enlarge16MixRows(Simd::Level level, uint8_t* out, const uint8_t* upper, const uint8_t* lower, int bytes, uint16_t wa, uint16_t wb)
{
    if (bytes <= 0)
        return;
    Enlarge16MixRowsRun(level, out, upper, lower, bytes, wa, wb);
    if (Verify() && level != Simd::Level::Plain)
    {
        std::vector<uint8_t> plain(static_cast<size_t>(bytes));
        Enlarge16MixRowsPlain(plain.data(), upper, lower, bytes, wa, wb);
        if (std::memcmp(plain.data(), out, plain.size()) != 0)
        {
            Differs("enlarge16 mix rows", level, bytes);
            std::memcpy(out, plain.data(), plain.size());
        }
    }
}

void Enlarge16Columns(Simd::Level level, uint8_t* out, const uint8_t* src, int columns, const int* fromLeft, const int* fromRight,
                      const uint16_t* leftW, const uint16_t* rightW, const uint8_t* opaqueMask)
{
    if (columns <= 0)
        return;
    Enlarge16ColumnsRun(level, out, src, columns, fromLeft, fromRight, leftW, rightW, opaqueMask);
    if (Verify() && level != Simd::Level::Plain)
    {
        std::vector<uint8_t> plain(size_t(columns) * 4);
        Enlarge16ColumnsPlain(plain.data(), src, 0, columns, fromLeft, fromRight, leftW, rightW, opaqueMask);
        if (std::memcmp(plain.data(), out, plain.size()) != 0)
        {
            Differs("enlarge16 columns", level, columns * 4);
            std::memcpy(out, plain.data(), plain.size());
        }
    }
}

} // namespace VectorRows

} // namespace openshiina::scripting
