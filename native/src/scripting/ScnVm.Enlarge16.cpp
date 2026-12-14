// C# Scripting/ScnVm.Enlarge16.cs: Ero-On! START 5DFA5, written out: the enlarging case of the
// scripts' zoom and pan in the first ShiinaRio v2.49 build (ScnVm.Scale16.cpp is its scaling-down
// case). Positions are in 1/16 pixels; each destination pixel mixes up to four source pixels.
//
// The x86 code makes a table of sW weights in the scripts' work buffer (l[12]): entry i is
// (i * 257) / sW as four 16-bit words. Across a row, x starts at dW - ((sl & 15) * sW >> 4): while
// x >= sW the source pixel is used as it is and x -= sW (at 0 the next source pixel comes, and x =
// dW); else it is mixed with the next one by the words of entries x and sW - x, and the next source
// pixel comes with x += dW - sW. Down the picture y works the same way with sH and dH: y >= sH takes
// one source row (y -= sH; at 0 the next row and y = dH), else two rows are mixed by (y << 8) / sH
// and ((sH - y) << 8) / sH (then the next row, y += dH - sH). Every product keeps its low 16 bits
// (pmullw), every sum wraps at 16 bits (paddw), and each mix ends with >> 8.
#include "scripting/ScnVm.h"
#include "scripting/ParallelRows.h"
#include "scripting/VectorRows.h"

#include <algorithm>
#include <climits>

namespace openshiina::scripting {

namespace {

/// A destination row of Enlarge16: its source row, and whether it mixes it with the next by Upper and Lower.
struct Enlarge16Row
{
    int Source;
    bool Mixed;
    int Upper, Lower;
};

} // namespace

bool ScnVm::Enlarge16(int dst, int dstPitch, int dl, int dt, int dr, int db, int src, int srcPitch, int sl, int st, int sr, int sb, int table,
                      int scale, bool opaque)
{
    int dW = dr - dl, dH = db - dt, sW = sr - sl, sH = sb - st;
    if (dW == 0 || dH == 0 || sW == 0 || sH == 0)
        return true;
    if (sW < 0 || sH < 0 || dW < sW || dH < sH || dW > 0x7FFFFF || dH > 0x7FFFFF)
        return false;

    // The weight table, written as the x86 code writes it; read back with the entry past its end
    // (x = 0 when dW = sW reads it)
    openshiina::Bytes entries(size_t(sW + 1) * 8);
    for (int i = 0; i < sW; i++)
    {
        uint16_t w = uint16_t(i * scale / sW);
        for (int k = 0; k < 4; k++)
        {
            entries[size_t(i) * 8 + size_t(k) * 2] = uint8_t(w);
            entries[size_t(i) * 8 + size_t(k) * 2 + 1] = uint8_t(w >> 8);
        }
    }
    WriteBytes(table, entries.data(), sW * 8);
    ReadBytes(table + sW * 8, entries.data() + size_t(sW) * 8, 8);
    auto weight = [&](int entry, int lane) { return entries[size_t(entry) * 8 + size_t(lane) * 2] | entries[size_t(entry) * 8 + size_t(lane) * 2 + 1] << 8; };

    // The walk across a row is the same for every row: per destination column the source pixel,
    // and whether it is mixed with the next one (by the words of entries x, sW - x)
    int columns = dW >> 4;
    std::vector<int> from(static_cast<size_t>(columns)), mixLeft(static_cast<size_t>(columns)), mixRight(static_cast<size_t>(columns));   // mixLeft -1: the pixel as it is
    int x = dW - int(uint32_t((sl & 15) * sW) >> 4), at = 0, width = 1;
    for (int c = 0; c < columns; c++)
    {
        from[size_t(c)] = at;
        if (x < sW)
        {
            mixLeft[size_t(c)] = x;
            mixRight[size_t(c)] = sW - x;
            width = std::max(width, at + 2);
            at++;
            x += dW - sW;
        }
        else
        {
            mixLeft[size_t(c)] = -1;
            width = std::max(width, at + 1);
            x -= sW;
            if (x == 0)
            {
                at++;
                x = dW;
            }
        }
    }
    // The two words a mixed column uses, per lane (unmixed columns: left = 0x100, right = 0, same index)
    std::vector<int> fromRight(static_cast<size_t>(columns));
    std::vector<uint16_t> leftW(size_t(columns) * 4), rightW(size_t(columns) * 4);
    openshiina::Bytes opaqueMixed, opaqueUnmixed;
    if (opaque)
    {
        opaqueMixed.assign(size_t(columns) * 4, 0);
        opaqueUnmixed.assign(size_t(columns) * 4, 0);
    }
    for (int c = 0; c < columns; c++)
    {
        if (mixLeft[size_t(c)] >= 0)
        {
            fromRight[size_t(c)] = from[size_t(c)] + 1;
            for (int k = 0; k < 4; k++)
            {
                leftW[size_t(c) * 4 + size_t(k)] = uint16_t(weight(mixLeft[size_t(c)], k));
                rightW[size_t(c) * 4 + size_t(k)] = uint16_t(weight(mixRight[size_t(c)], k));
            }
            if (opaque)
                opaqueUnmixed[size_t(c) * 4] = 0xFF;
        }
        else
        {
            fromRight[size_t(c)] = from[size_t(c)];
            for (int k = 0; k < 4; k++)
            {
                leftW[size_t(c) * 4 + size_t(k)] = 0x100;
                rightW[size_t(c) * 4 + size_t(k)] = 0;
            }
        }
        if (opaque)
            opaqueMixed[size_t(c) * 4] = 0xFF;
    }

    // The walk down the picture: per destination row its source row, one or two mixed by
    // (y << 8) / sH and ((sH - y) << 8) / sH
    std::vector<Enlarge16Row> rows(size_t(dH >> 4));
    int y = dH - int(uint32_t((st & 15) * sH) >> 4), source = 0;
    int maxSrcRow = 0;
    for (auto& row : rows)
    {
        if (y >= sH)
        {
            row = {source, false, 0, 0};
            maxSrcRow = std::max(maxSrcRow, source + 1);
            y -= sH;
            if (y == 0)
            {
                source++;
                y = dH;
            }
        }
        else
        {
            row = {source, true, ((y << 8) / sH) & 0xFFFF, (((sH - y) << 8) / sH) & 0xFFFF};
            maxSrcRow = std::max(maxSrcRow, source + 2);
            source++;
            y += dH - sH;
        }
    }

    int srcBase = src + int(uint32_t(st) >> 4) * srcPitch + int(uint32_t(sl) >> 4) * 4;
    int dstBase = dst + int(uint32_t(dt) >> 4) * dstPitch + int(uint32_t(dl) >> 4) * 4;
    // (the GPU's kernel is the other build's)
    if (!opaque && UseGpu("enlarge16", int64_t(rows.size()) * columns))
    {
        std::vector<std::array<int, 4>> rowEntries;
        for (const auto& row : rows)
            rowEntries.push_back({row.Source, row.Mixed ? 1 : 0, row.Upper, row.Lower});
        std::vector<std::array<int, 10>> columnEntries(static_cast<size_t>(columns));
        for (size_t c = 0; c < size_t(columns); c++)
        {
            auto& e = columnEntries[c];
            e[0] = from[c];
            e[1] = mixLeft[c] >= 0 ? 1 : 0;
            for (size_t k = 0; k < 4; k++)
            {
                e[2 + k] = mixLeft[c] >= 0 ? leftW[c * 4 + k] : 0;
                e[6 + k] = mixLeft[c] >= 0 ? rightW[c * 4 + k] : 0;
            }
        }
        if (!Enlarge16OnGpu(rowEntries, columnEntries, width, srcBase, srcPitch, dstBase, dstPitch))
            GpuFailed("enlarge16");
        else if (!GpuCheck)
            return true;
    }
    int srcBytes = width * 4;
    int64_t sourceEnd = maxSrcRow > 0 ? int64_t(srcBase) + int64_t(maxSrcRow - 1) * srcPitch + srcBytes : int64_t(srcBase);
    int64_t targetEnd = !rows.empty() ? int64_t(dstBase) + int64_t(rows.size() - 1) * dstPitch + int64_t(columns) * 4 : int64_t(dstBase);
    bool direct = !rows.empty() && columns > 0 && srcPitch > 0 && dstPitch > 0
                  && (maxSrcRow == 0 || sourceEnd <= dstBase || targetEnd <= srcBase)
                  && (maxSrcRow == 0 || (sourceEnd - srcBase <= INT_MAX && IsContiguous(srcBase, int(sourceEnd - srcBase))))
                  && (targetEnd - dstBase <= INT_MAX && IsContiguous(dstBase, int(targetEnd - dstBase)));
    Simd::Level level = Simd::Best();
    // Rows are independent: bands of them run on all cores
    ParallelRows::For(int(rows.size()), int64_t(rows.size()) * columns, [&](int first, int last) {
        openshiina::Bytes upper, lower, output;
        openshiina::Bytes mixed(static_cast<size_t>(srcBytes));
        if (!direct)
        {
            upper.resize(static_cast<size_t>(srcBytes));
            lower.resize(static_cast<size_t>(srcBytes));
            output.resize(size_t(columns) * 4);
        }
        for (size_t r = size_t(first); r < size_t(last); r++)
        {
            const auto& row = rows[r];
            const uint8_t* srcRow;
            if (direct)
            {
                const uint8_t* upPtr = Bytes(srcBase + row.Source * srcPitch, srcBytes);
                if (!row.Mixed)
                    srcRow = upPtr;
                else
                {
                    const uint8_t* loPtr = Bytes(srcBase + (row.Source + 1) * srcPitch, srcBytes);
                    VectorRows::Enlarge16MixRows(level, mixed.data(), upPtr, loPtr, srcBytes, uint16_t(row.Upper), uint16_t(row.Lower));
                    srcRow = mixed.data();
                }
            }
            else
            {
                ReadBytes(srcBase + row.Source * srcPitch, upper.data(), srcBytes);
                if (!row.Mixed)
                    srcRow = upper.data();
                else
                {
                    ReadBytes(srcBase + (row.Source + 1) * srcPitch, lower.data(), srcBytes);
                    VectorRows::Enlarge16MixRows(level, mixed.data(), upper.data(), lower.data(), srcBytes, uint16_t(row.Upper), uint16_t(row.Lower));
                    srcRow = mixed.data();
                }
            }
            const uint8_t* maskPtr = opaque ? (row.Mixed ? opaqueMixed.data() : opaqueUnmixed.data()) : nullptr;
            if (direct)
            {
                uint8_t* dstPtr = Bytes(dstBase + int(r) * dstPitch, columns * 4);
                VectorRows::Enlarge16Columns(level, dstPtr, srcRow, columns, from.data(), fromRight.data(), leftW.data(), rightW.data(), maskPtr);
            }
            else
            {
                VectorRows::Enlarge16Columns(level, output.data(), srcRow, columns, from.data(), fromRight.data(), leftW.data(), rightW.data(), maskPtr);
                WriteBytes(dstBase + int(r) * dstPitch, output);
            }
        }
    });
    GpuDone("enlarge16");
    return true;
}

} // namespace openshiina::scripting
