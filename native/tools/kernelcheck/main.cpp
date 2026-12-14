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
            // scale32's columns: shapes as the tables make them (a partly covered first and last
            // pixel or not, whole ones between, a column's last pixel the next one's first), one to
            // three kinds of rows of any words, weights of 0-2047 or any
            {
                std::vector<int> shape;
                int x = 0, nc = int(Next() % 90 + 1);
                for (int k = 0; k < nc; k++)
                {
                    int flags = (Next() & 1 ? 0x80 : 0) | (Next() & 1 ? 0x40 : 0), count = int(Next() % (run % 9 == 0 ? 12 : 3));
                    int a = x + ((flags & 0x80) != 0 ? 1 : 0), b = a + count;
                    shape.insert(shape.end(), {x, a, b, flags});
                    x = b;
                }
                int width = x + 1;
                // weights: scale32's (0-2047), scale16's (0-32767) or any words
                int mode = run % 4;
                auto weight = [mode]() { return uint16_t(mode == 0 ? Next() : mode == 1 ? Next() % 32768 : Next() % 2048); };
                std::vector<std::vector<uint16_t>> lanes(3), prefix(3);
                std::vector<std::vector<uint64_t>> weights(3);
                VectorRows::ScaleKind kinds[3];
                int count = int(Next() % 3 + 1);
                for (int k = 0; k < count; k++)
                {
                    lanes[k].resize(size_t(width + 1) * 4);
                    for (auto& w : lanes[k])
                        w = uint16_t(k == 1 ? Next() : Next() & 0xFF);
                    std::fill(lanes[k].end() - 4, lanes[k].end(), uint16_t(0));
                    prefix[k].resize(size_t(width + 1) * 4);
                    VectorRows::ScalePrefix(lanes[k].data(), width, prefix[k].data());
                    weights[k].resize(size_t(nc) * 2);
                    for (int c = 0; c < nc; c++)
                    {
                        int flags = shape[4 * c + 3];
                        weights[k][2 * c] = (flags & 0x80) != 0 ? weight() * 0x0001000100010001ull : 0;
                        weights[k][2 * c + 1] = (flags & 0x40) != 0 ? weight() * 0x0001000100010001ull : 0;
                    }
                    kinds[k] = {lanes[k].data(), prefix[k].data(), weights[k].data(), weight()};
                }
                int from = int(Next() % 2);
                want.assign(size_t(nc) * 4, 0);
                got.assign(size_t(nc) * 4, 0);
                VectorRows::ScaleColumns(Simd::Level::Plain, from, nc, shape.data(), kinds, count, want.data());
                VectorRows::ScaleColumns(level, from, nc, shape.data(), kinds, count, got.data());
                Report("scale32 columns", level, run, want, got);
            }
            // scale32's rows widened to words, and whether every pixel is opaque
            {
                // (rows of every pixel opaque, of none, and mixed)
                if (run % 3 != 2)
                    for (int p = 3; p < bytes; p += 4)
                        a[size_t(p)] = run % 3 == 0 ? 0xFF : uint8_t(Next() % 255);
                std::vector<uint16_t> wantWords(size_t(bytes) + 4, 1), gotWords(size_t(bytes) + 4, 2);
                int wantOpaque = VectorRows::WidenBytes(Simd::Level::Plain, a.data(), bytes, wantWords.data());
                int gotOpaque = VectorRows::WidenBytes(level, a.data(), bytes, gotWords.data());
                want.assign(reinterpret_cast<const uint8_t*>(wantWords.data()), reinterpret_cast<const uint8_t*>(wantWords.data() + wantWords.size()));
                got.assign(reinterpret_cast<const uint8_t*>(gotWords.data()), reinterpret_cast<const uint8_t*>(gotWords.data() + gotWords.size()));
                want.push_back(uint8_t(wantOpaque));
                got.push_back(uint8_t(gotOpaque));
                Report("scale32 widen", level, run, want, got);
            }
            // subpixel32's whole pixels: fractions of 0-15 (the bilinear weights their 16-bit
            // products), or any words
            {
                int n = bytes / 4;
                bool any = run % 5 == 0;
                uint32_t f0 = Next() & 15, f4 = (16 - f0) & 15, f8 = Next() & 15, fc = (16 - f8) & 15;
                for (auto kind : {VectorRows::SubpixelKind::Across, VectorRows::SubpixelKind::Vertical, VectorRows::SubpixelKind::Bilinear})
                {
                    uint16_t w0, w1, w2, w3;
                    if (any)
                        w0 = uint16_t(Next()), w1 = uint16_t(Next()), w2 = uint16_t(Next()), w3 = uint16_t(Next());
                    else if (kind == VectorRows::SubpixelKind::Bilinear)
                        w0 = uint16_t(f0 * f8), w1 = uint16_t(f4 * f8), w2 = uint16_t(f0 * fc), w3 = uint16_t(f4 * fc);
                    else if (kind == VectorRows::SubpixelKind::Across)
                        w0 = uint16_t(f0), w1 = uint16_t(f4), w2 = 0, w3 = 0;
                    else
                        w0 = uint16_t(f8), w1 = 0, w2 = uint16_t(fc), w3 = 0;
                    const uint8_t* q = kind == VectorRows::SubpixelKind::Across ? nullptr : b.data();
                    // (one build, the compiler's own vectors: against the MMX code's sums a byte at
                    // a time - pmullw / paddw wrap in 16 bits, psrlw, packuswb)
                    want.assign(size_t(n) * 4, 0);
                    got.assign(size_t(n) * 4, 0);
                    for (int j = 0; j < (n - 1) * 4; j++)
                    {
                        uint16_t x = kind == VectorRows::SubpixelKind::Across     ? uint16_t(uint16_t(a[j] * w0) + uint16_t(a[j + 4] * w1)) >> 4
                                     : kind == VectorRows::SubpixelKind::Vertical ? uint16_t(uint16_t(a[j] * w0) + uint16_t(q[j] * w2)) >> 4
                                                                                  : uint16_t(uint16_t(a[j] * w0) + uint16_t(a[j + 4] * w1)
                                                                                             + uint16_t(q[j] * w2) + uint16_t(q[j + 4] * w3)) >> 8;
                        want[size_t(j)] = uint8_t(x > 255 ? 255 : x);
                    }
                    VectorRows::SubpixelMiddle(kind, a.data(), q, got.data(), n - 1, w0, w1, w2, w3);
                    Report("subpixel32 middle", level, run, want, got);
                }
            }
            // blur32 rows: radii 0..64 and large radii (including >= 2900 for the plain branch),
            // n from 1 to 2000, odd and even row counts, both out-of-place and in-place
            {
                int rows = int(Next() % 5 + 1);
                int n = run % 17 == 0 ? int(Next() % 2000 + 1) : int(Next() % 120 + 1);
                int r = run % 500 == 0 ? int(2899 + (Next() % 200)) : int(Next() % 65);
                bool inPlace = (Next() & 1) != 0;
                std::vector<uint8_t> srcBuf(size_t(rows) * size_t(n) * 4);
                Fill(srcBuf);
                want.assign(srcBuf.size(), 0);
                got.assign(srcBuf.size(), 0);
                std::vector<const uint8_t*> wSrcs(static_cast<size_t>(rows)), gSrcs(static_cast<size_t>(rows));
                std::vector<uint8_t*> wDsts(static_cast<size_t>(rows)), gDsts(static_cast<size_t>(rows));
                if (inPlace)
                {
                    want = srcBuf;
                    got = srcBuf;
                    for (int k = 0; k < rows; k++)
                    {
                        wSrcs[size_t(k)] = wDsts[size_t(k)] = want.data() + size_t(k) * size_t(n) * 4;
                        gSrcs[size_t(k)] = gDsts[size_t(k)] = got.data() + size_t(k) * size_t(n) * 4;
                    }
                }
                else
                {
                    for (int k = 0; k < rows; k++)
                    {
                        wSrcs[size_t(k)] = gSrcs[size_t(k)] = srcBuf.data() + size_t(k) * size_t(n) * 4;
                        wDsts[size_t(k)] = want.data() + size_t(k) * size_t(n) * 4;
                        gDsts[size_t(k)] = got.data() + size_t(k) * size_t(n) * 4;
                    }
                }
                VectorRows::Blur32Rows(Simd::Level::Plain, wSrcs.data(), wDsts.data(), rows, n, r);
                VectorRows::Blur32Rows(level, gSrcs.data(), gDsts.data(), rows, n, r);
                Report("blur32 rows", level, run, want, got);
            }
            // blur32 columns: bands of 1..96 lanes (including odd tails), h 1..40, radii 0..64 and >= 2900
            {
                int lanes = int(Next() % 96 + 1);
                int h = int(Next() % 40 + 1);
                int r = run % 1000 == 0 ? int(2899 + (Next() % 50)) : int(Next() % 65);
                want.resize(size_t(h) * size_t(lanes));
                Fill(want);
                got = want;
                std::vector<uint8_t*> wRows(static_cast<size_t>(h)), gRows(static_cast<size_t>(h));
                for (int y = 0; y < h; y++)
                {
                    wRows[size_t(y)] = want.data() + size_t(y) * size_t(lanes);
                    gRows[size_t(y)] = got.data() + size_t(y) * size_t(lanes);
                }
                VectorRows::Blur32Columns(Simd::Level::Plain, wRows.data(), lanes, h, r);
                VectorRows::Blur32Columns(level, gRows.data(), lanes, h, r);
                Report("blur32 columns", level, run, want, got);
            }
            // rule wipe: lengths 1..2850 (including odd), edge spans (1, 2, 255, 256, 300, negative),
            // edge from (negative, 0, large), and arbitrary 16-bit parameters
            {
                int rwBytes = run % 13 == 0 ? int(Next() % 2850 + 1) : int(Next() % 97 + 1);
                std::vector<uint8_t> ra(static_cast<size_t>(rwBytes)), rb(static_cast<size_t>(rwBytes)), rm(static_cast<size_t>(rwBytes));
                Fill(ra);
                Fill(rb);
                Fill(rm);
                int16_t low, high;
                uint16_t start, q0, q1;
                if (run % 5 == 0)
                {
                    low = int16_t(Next());
                    high = int16_t(Next());
                    start = uint16_t(Next());
                    q0 = uint16_t(Next());
                    q1 = uint16_t(Next());
                }
                else
                {
                    static constexpr int Spans[] = {1, 2, 3, 16, 64, 128, 255, 256, 300, -1, -16, -256};
                    static constexpr int Froms[] = {-300, -16, -1, 0, 1, 127, 255, 256, 32760, 40000};
                    int span = (Next() & 1) != 0 ? Spans[Next() % (sizeof(Spans) / sizeof(Spans[0]))] : int(Next() % 512) - 255;
                    if (span == 0)
                        span = 1;
                    int from = (Next() & 1) != 0 ? Froms[Next() % (sizeof(Froms) / sizeof(Froms[0]))] : int(Next() % 1024) - 512;
                    low = int16_t(std::max(from, 0));
                    high = int16_t(from + span);
                    start = uint16_t(from);
                    uint32_t quotient = 0x10000u / uint32_t(span), packed = quotient << 16 | quotient;
                    q0 = uint16_t(packed);
                    q1 = uint16_t(packed >> 16);
                }
                want.assign(static_cast<size_t>(rwBytes), 0);
                got.assign(static_cast<size_t>(rwBytes), 0);
                VectorRows::RuleWipe(Simd::Level::Plain, want.data(), ra.data(), rb.data(), rm.data(), rwBytes, low, high, start, q0, q1);
                VectorRows::RuleWipe(level, got.data(), ra.data(), rb.data(), rm.data(), rwBytes, low, high, start, q0, q1);
                Report("rule wipe", level, run, want, got);
            }
            // scale16 row: nc 1..750 (up to 3000 bytes), single-row Bytes and multi-row Sums/And,
            // realistic 0..256 weights and arbitrary 32-bit weights, all-opaque / mixed / clear alpha
            {
                int nc = run % 19 == 0 ? int(Next() % 750 + 1) : int(Next() % 48 + 1);
                std::vector<int> shape;
                shape.reserve(size_t(nc) * 4);
                std::vector<uint32_t> colFirst(static_cast<size_t>(nc)), colLast(static_cast<size_t>(nc));
                int x = 0;
                bool anyW = run % 4 == 0;
                auto wgen = [anyW]() { return anyW ? Next() : (Next() % 257); };
                for (int c = 0; c < nc; c++)
                {
                    int flags = (Next() & 1 ? 0x80 : 0) | (Next() & 1 ? 0x40 : 0);
                    int cnt = int(Next() % (run % 11 == 0 ? 6 : 3));
                    int a = x + ((flags & 0x80) != 0 ? 1 : 0), b = a + cnt;
                    shape.insert(shape.end(), {x, a, b, flags});
                    colFirst[size_t(c)] = (flags & 0x80) != 0 ? wgen() : 0;
                    colLast[size_t(c)] = (flags & 0x40) != 0 ? wgen() : 0;
                    x = b;
                }
                int width = x + 1;
                int sCount = int(Next() % 3 + 1);
                std::vector<std::vector<uint8_t>> rowBytes(static_cast<size_t>(sCount));
                std::vector<std::vector<uint16_t>> rowSums(static_cast<size_t>(sCount));
                std::vector<std::vector<uint8_t>> rowAnds(static_cast<size_t>(sCount));
                VectorRows::Scale16Source sources[3];
                for (int k = 0; k < sCount; k++)
                {
                    uint32_t wy = wgen();
                    uint16_t ww = uint16_t(VectorRows::Scale16Weight(wgen(), wy));
                    bool useSums = (k == 1 && (Next() & 1) != 0);
                    if (!useSums)
                    {
                        rowBytes[size_t(k)].resize(size_t(width) * 4);
                        Fill(rowBytes[size_t(k)]);
                        if (run % 3 == 0)
                            for (int p = 3; p < width * 4; p += 4)
                                rowBytes[size_t(k)][size_t(p)] = 0xFF;
                        sources[k] = {rowBytes[size_t(k)].data(), nullptr, nullptr, wy, ww};
                    }
                    else
                    {
                        rowSums[size_t(k)].resize(size_t(width) * 4);
                        rowAnds[size_t(k)].resize(size_t(width) * 4);
                        for (auto& v : rowSums[size_t(k)])
                            v = uint16_t(Next());
                        Fill(rowAnds[size_t(k)]);
                        if (run % 3 == 0)
                            for (int p = 3; p < width * 4; p += 4)
                                rowAnds[size_t(k)][size_t(p)] = 0xFF;
                        sources[k] = {nullptr, rowSums[size_t(k)].data(), rowAnds[size_t(k)].data(), wy, ww};
                    }
                }
                want.assign(size_t(nc) * 4, 0);
                got.assign(size_t(nc) * 4, 0);
                VectorRows::Scale16Row(Simd::Level::Plain, want.data(), nc, shape.data(), colFirst.data(), colLast.data(), sources, sCount);
                VectorRows::Scale16Row(level, got.data(), nc, shape.data(), colFirst.data(), colLast.data(), sources, sCount);
                Report("scale16 row", level, run, want, got);
            }
            // sepia: lengths 1..2880 (multiples of 3, 24, and odd), out-of-place and in-place (dst == src)
            {
                int sepBytes = run % 13 == 0 ? int(Next() % 2880 + 1) : int(Next() % 97 + 1);
                bool inPlace = (Next() & 1) != 0;
                std::vector<uint8_t> srcBuf(static_cast<size_t>(sepBytes));
                Fill(srcBuf);
                if (inPlace)
                {
                    want = srcBuf;
                    got = srcBuf;
                    VectorRows::Sepia(Simd::Level::Plain, want.data(), want.data(), sepBytes);
                    VectorRows::Sepia(level, got.data(), got.data(), sepBytes);
                }
                else
                {
                    want.assign(static_cast<size_t>(sepBytes), 0xCC);
                    got.assign(static_cast<size_t>(sepBytes), 0xCC);
                    VectorRows::Sepia(Simd::Level::Plain, want.data(), srcBuf.data(), sepBytes);
                    VectorRows::Sepia(level, got.data(), srcBuf.data(), sepBytes);
                }
                Report("sepia", level, run, want, got);
            }
            // enlarge16 mix rows: lengths 1..2850 (including odd), realistic 0..256 and arbitrary 16-bit weights
            {
                int mBytes = run % 13 == 0 ? int(Next() % 2850 + 1) : int(Next() % 97 + 1);
                std::vector<uint8_t> up(static_cast<size_t>(mBytes)), lo(static_cast<size_t>(mBytes));
                Fill(up);
                Fill(lo);
                uint16_t wa = run % 4 == 0 ? uint16_t(Next()) : uint16_t(Next() % 257);
                uint16_t wb = run % 4 == 0 ? uint16_t(Next()) : uint16_t(256 - (wa & 0xFF));
                want.assign(static_cast<size_t>(mBytes), 0);
                got.assign(static_cast<size_t>(mBytes), 0);
                VectorRows::Enlarge16MixRows(Simd::Level::Plain, want.data(), up.data(), lo.data(), mBytes, wa, wb);
                VectorRows::Enlarge16MixRows(level, got.data(), up.data(), lo.data(), mBytes, wa, wb);
                Report("enlarge16 mix rows", level, run, want, got);
            }
            // enlarge16 columns: 1..750 columns (up to 3000 bytes), unmixed and mixed columns, with and without opaque mask
            {
                int cols = run % 17 == 0 ? int(Next() % 750 + 1) : int(Next() % 65 + 1);
                int srcW = int(Next() % 200 + 2);
                std::vector<uint8_t> srcRow(size_t(srcW) * 4);
                Fill(srcRow);
                std::vector<int> fLeft(static_cast<size_t>(cols)), fRight(static_cast<size_t>(cols));
                std::vector<uint16_t> lw(size_t(cols) * 4), rw(size_t(cols) * 4);
                std::vector<uint8_t> oMask(size_t(cols) * 4, 0);
                bool useOpaque = (Next() & 1) != 0;
                bool anyW = run % 4 == 0;
                for (int c = 0; c < cols; c++)
                {
                    int idx = int(Next() % uint32_t(srcW - 1));
                    bool mixed = (Next() & 1) != 0;
                    fLeft[size_t(c)] = idx;
                    fRight[size_t(c)] = mixed ? idx + 1 : idx;
                    for (int k = 0; k < 4; k++)
                    {
                        if (!mixed)
                        {
                            lw[size_t(c) * 4 + size_t(k)] = 0x100;
                            rw[size_t(c) * 4 + size_t(k)] = 0;
                        }
                        else if (anyW)
                        {
                            lw[size_t(c) * 4 + size_t(k)] = uint16_t(Next());
                            rw[size_t(c) * 4 + size_t(k)] = uint16_t(Next());
                        }
                        else
                        {
                            uint16_t w = uint16_t(Next() % 258);
                            lw[size_t(c) * 4 + size_t(k)] = w;
                            rw[size_t(c) * 4 + size_t(k)] = uint16_t(257 - w);
                        }
                    }
                    if (useOpaque && (mixed || (Next() & 1) != 0))
                        oMask[size_t(c) * 4] = 0xFF;
                }
                const uint8_t* maskPtr = useOpaque ? oMask.data() : nullptr;
                want.assign(size_t(cols) * 4, 0);
                got.assign(size_t(cols) * 4, 0);
                VectorRows::Enlarge16Columns(Simd::Level::Plain, want.data(), srcRow.data(), cols, fLeft.data(), fRight.data(), lw.data(), rw.data(), maskPtr);
                VectorRows::Enlarge16Columns(level, got.data(), srcRow.data(), cols, fLeft.data(), fRight.data(), lw.data(), rw.data(), maskPtr);
                Report("enlarge16 columns", level, run, want, got);
            }
        }
    }
    std::printf("%d cases: %s\n", cases, s_failed == 0 ? "every byte the same" : (std::to_string(s_failed) + " differed").c_str());
    return s_failed == 0 ? 0 : 1;
}
