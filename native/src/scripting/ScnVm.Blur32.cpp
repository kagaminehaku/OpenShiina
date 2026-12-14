// C# Scripting/ScnVm.Blur32.cs: Bitch Nee-chan's blur (START 9F5E6, SSE2; Bitch Gakuen's too): a tent
// filter on 32-bit pixels, along the rows (radius rx, from the source into the destination) and then
// down the columns of the destination (radius ry), written out from its x86 code. Each line runs
// three sums over its pixels (edges repeated): S1 the tent-weighted sum the pixel comes from, S2 and
// S3 the plain sums of the window's left half (with the centre) and right half, kept in a ring of
// 2r + 1 pixels; a pixel is (int)(float(S1) * (256f / ((r + 1)^2 * 255 + 1))), saturated to a byte.
// A radius of 0 copies the rows (or leaves the columns).
// The columns run all at once, a row of the picture a step (the sums of every column side by side),
// in place: a row is read into the sums before it is written.
#include "scripting/ScnVm.h"
#include "scripting/ParallelRows.h"
#include "scripting/VectorRows.h"

#include <algorithm>
#include <vector>

namespace openshiina::scripting {

bool ScnVm::Blur32(int dst, int dstStride, int w, int h, int src, int srcStride, int rx, int ry)
{
    if (w <= 0 || h <= 0 || rx < 0 || ry < 0)
        return false;
    Simd::Level level = Simd::Best();
    if (rx == 0)
    {
        for (int y = 0; y < h; y++)
            CopyMemory(dst + y * dstStride, src + y * srcStride, w * 4);
    }
    else
    {
        // A row at a time: its pixels read before it is written. Rows that share bytes with other
        // rows' destinations run one after the other (they come out as one after the other makes them)
        int64_t srcEnd = src + int64_t(h - 1) * srcStride + w * int64_t(4), dstEnd = dst + int64_t(h - 1) * dstStride + w * int64_t(4);
        bool apart = src >= dstEnd || dst >= srcEnd || (src == dst && srcStride == dstStride);
        if (apart && srcStride > 0 && dstStride > 0)
        {
            ParallelRows::For(h, int64_t(w) * h, [&](int from, int to) {
                int count = to - from;
                std::vector<const uint8_t*> srcs(static_cast<size_t>(count));
                std::vector<uint8_t*> dsts(static_cast<size_t>(count));
                for (int k = 0; k < count; k++)
                {
                    int y = from + k;
                    srcs[size_t(k)] = Bytes(src + y * srcStride, w * 4);
                    dsts[size_t(k)] = Bytes(dst + y * dstStride, w * 4);
                }
                VectorRows::Blur32Rows(level, srcs.data(), dsts.data(), count, w, rx);
            });
        }
        else
        {
            openshiina::Bytes output(size_t(w) * 4);
            for (int y = 0; y < h; y++)
            {
                const uint8_t* srcPtr = Bytes(src + y * srcStride, w * 4);
                uint8_t* outPtr = output.data();
                VectorRows::Blur32Rows(level, &srcPtr, &outPtr, 1, w, rx);
                std::copy(output.begin(), output.end(), Bytes(dst + y * dstStride, w * 4));
            }
        }
    }
    if (ry == 0)
        return true;
    // Columns are independent: bands of them (64 bytes, as the C# player's) run on several cores
    int lanes = w * 4, band = 64;
    int bands = (lanes + band - 1) / band;
    ParallelRows::For(bands, int64_t(w) * h, [&](int from, int to) { BlurColumns(dst, dstStride, from * band, std::min(lanes, to * band), h, ry); });
    return true;
}

void ScnVm::BlurColumns(int dst, int stride, int first, int end, int h, int r)
{
    int lanes = end - first;
    dst += first;
    std::vector<uint8_t*> rows(static_cast<size_t>(h));
    for (int y = 0; y < h; y++)
        rows[size_t(y)] = Bytes(dst + y * stride, lanes);
    VectorRows::Blur32Columns(Simd::Best(), rows.data(), lanes, h, r);
}

} // namespace openshiina::scripting
