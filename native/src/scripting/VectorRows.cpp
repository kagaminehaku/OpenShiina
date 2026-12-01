#include "scripting/VectorRows.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <cstring>
#include <string_view>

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

#ifdef OPENSHIINA_AVX2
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

} // namespace VectorRows

} // namespace openshiina::scripting
