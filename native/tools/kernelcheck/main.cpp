// kernelcheck: every build of the vector rows (scripting/VectorRows.h: 16-byte vectors, AVX2 where
// the processor has it) against their plain loops, on random rows and weights; the bytes must be
// the same. Run on each platform the kernels are built for (a PC; the Switch through devhost).
//
//   kernelcheck [cases]
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "scripting/VectorRows.h"

using namespace openshiina::scripting;

namespace {

uint64_t s_seed = 0x9E3779B97F4A7C15ull;

uint32_t Next()
{
    s_seed ^= s_seed << 13;
    s_seed ^= s_seed >> 7;
    s_seed ^= s_seed << 17;
    return uint32_t(s_seed >> 16);
}

/// Random bytes, many of them 0 and 255 (the edges of the arithmetic, and blend32's clear pixels).
void Fill(std::vector<uint8_t>& bytes)
{
    for (auto& b : bytes)
    {
        uint32_t r = Next();
        b = (r & 7) == 0 ? 0 : (r & 7) == 1 ? 255 : uint8_t(r >> 8);
    }
}

int s_failed = 0;

void Report(const char* kernel, Simd::Level level, int run, const std::vector<uint8_t>& want, const std::vector<uint8_t>& got)
{
    for (size_t i = 0; i < want.size(); i++)
        if (want[i] != got[i])
        {
            if (s_failed++ < 20)
                std::printf("%s (%s) case %d: byte %zu is %02X, the plain loop's %02X\n", kernel, Simd::Name(level), run, i, got[i], want[i]);
            return;
        }
}

} // namespace

int main(int argc, char** argv)
{
    int cases = argc > 1 ? std::atoi(argv[1]) : 20000;
    std::vector<Simd::Level> levels = {Simd::Level::V16};
    if (Simd::Best() == Simd::Level::Avx2)
        levels.push_back(Simd::Level::Avx2);
    std::printf("Builds checked: %s%s\n", Simd::Name(Simd::Level::V16), levels.size() > 1 ? ", avx2" : "");
    std::vector<uint8_t> a, b, c, want, got;
    for (int run = 0; run < cases; run++)
    {
        int bytes = int(Next() % 700 + 1) * 4;
        a.resize(size_t(bytes) + 4);
        b.resize(size_t(bytes) + 4);
        c.resize(size_t(bytes));
        Fill(a);
        Fill(b);
        Fill(c);
        for (Simd::Level level : levels)
        {
            // blend32: the weights the routine makes, or any (their products wrap)
            {
                uint32_t ra = Next() & 0xFF, rb = Next() & 0xFF;
                uint32_t w = run % 3 == 0 ? Next() & 0xFFFF : ra + rb == 0 ? 0 : uint32_t(uint64_t(rb) * 0x101 / (ra + rb));
                uint32_t w2 = run % 3 == 0 ? Next() & 0xFFFF : 0x101 - w;
                want.assign(size_t(bytes), 0);
                got.assign(size_t(bytes), 0);
                VectorRows::Blend32(Simd::Level::Plain, want.data(), a.data(), b.data(), bytes, w, w2);
                VectorRows::Blend32(level, got.data(), a.data(), b.data(), bytes, w, w2);
                Report("blend32", level, run, want, got);
            }
            // shift32: weights of sixteenths, or any 16-bit ones
            {
                int fx = int(Next() % 17), fy = int(Next() % 17);
                bool any = run % 4 == 0;
                uint32_t w00 = any ? Next() & 0xFFFF : uint16_t((16 - fx) * (16 - fy)), w01 = any ? Next() & 0xFFFF : uint16_t(fx * (16 - fy));
                uint32_t w10 = any ? Next() & 0xFFFF : uint16_t((16 - fx) * fy), w11 = any ? Next() & 0xFFFF : uint16_t(fx * fy);
                want.assign(size_t(bytes), 0);
                got.assign(size_t(bytes), 0);
                VectorRows::Shift32(Simd::Level::Plain, want.data(), a.data(), b.data(), bytes, w00, w01, w10, w11);
                VectorRows::Shift32(level, got.data(), a.data(), b.data(), bytes, w00, w01, w10, w11);
                Report("shift32", level, run, want, got);
            }
            // rulealpha: limits as the scripts give them (0-255), or any 16-bit ones
            {
                int imax = run % 5 == 0 ? int(int16_t(Next())) : int(Next() % 300) - 20;
                int imin = run % 5 == 0 ? int(int16_t(Next())) : int(Next() % 300) - 20;
                uint32_t divisor = uint32_t(imax - imin + 1);
                if (divisor == 0)
                    divisor = 1;
                uint16_t q = uint16_t(0x8080u / divisor), bias = uint16_t(imin == 0 ? 0 : imin - 1);
                bool invert = (Next() & 1) != 0;
                want.assign(c.begin(), c.end());
                got.assign(c.begin(), c.end());
                VectorRows::RuleAlpha(Simd::Level::Plain, want.data(), b.data(), bytes, invert, q, bias, int16_t(imax), int16_t(imin));
                VectorRows::RuleAlpha(level, got.data(), b.data(), bytes, invert, q, bias, int16_t(imax), int16_t(imin));
                Report("rulealpha", level, run, want, got);
            }
            // mask byte 0
            {
                want.assign(c.begin(), c.end());
                got.assign(c.begin(), c.end());
                VectorRows::MaskByte0(Simd::Level::Plain, want.data(), b.data(), bytes);
                VectorRows::MaskByte0(level, got.data(), b.data(), bytes);
                Report("mask byte 0", level, run, want, got);
            }
            // 04C4's alpha pixels: a's pixels onto c, with no table or one of 0s, 255s and others;
            // runs of all clear and all opaque pixels too
            {
                int n = bytes / 4;
                uint8_t table[256];
                for (auto& t : table)
                {
                    uint32_t r = Next();
                    t = (r & 3) == 0 ? 0 : (r & 3) == 1 ? 255 : uint8_t(r >> 8);
                }
                if (run % 7 == 0)
                    for (int p = 0; p < n; p++)
                        a[size_t(p) * 4] = (p / 16) % 2 == 0 ? 0 : 255;
                const uint8_t* t = run % 2 == 0 ? nullptr : table;
                want.assign(c.begin(), c.begin() + n * 3);
                got.assign(c.begin(), c.begin() + n * 3);
                VectorRows::AlphaPixels(Simd::Level::Plain, n, a.data(), want.data(), t);
                VectorRows::AlphaPixels(level, n, a.data(), got.data(), t);
                Report("04C4 alpha pixels", level, run, want, got);
            }
            // 0562's over: alphas of 0, 255 and others (fill's), whole steps of the fast ones too
            {
                int n = bytes / 4;
                want.assign(c.begin(), c.begin() + n * 4);
                if (run % 3 == 0)
                    for (int p = 0; p < n; p++)
                        a[size_t(p) * 4] = (p / 8) % 3 == 0 ? 0 : (p / 8) % 3 == 1 ? 255 : a[size_t(p) * 4];
                got = want;
                VectorRows::OverPixels(Simd::Level::Plain, n, a.data(), want.data());
                VectorRows::OverPixels(level, n, a.data(), got.data());
                Report("0562 over", level, run, want, got);
            }
            // 04C4's one colour at an alpha
            {
                int n = bytes / 3, alpha = int(Next() % 257);
                if (alpha == 256)
                    alpha = 255;
                want.assign(c.begin(), c.begin() + n * 3);
                got.assign(c.begin(), c.begin() + n * 3);
                VectorRows::ColourAlpha(Simd::Level::Plain, n, want.data(), b[0], b[1], b[2], alpha);
                VectorRows::ColourAlpha(level, n, got.data(), b[0], b[1], b[2], alpha);
                Report("04C4 colour alpha", level, run, want, got);
            }
        }
    }
    std::printf("%d cases: %s\n", cases, s_failed == 0 ? "every byte the same" : (std::to_string(s_failed) + " differed").c_str());
    return s_failed == 0 ? 0 : 1;
}
