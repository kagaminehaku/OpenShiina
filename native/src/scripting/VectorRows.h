// The rows of the pixel routines that are plain arithmetic on each byte, as vectors (Simd.h): the
// native routines call them a row at a time (with Simd::Best()), tools/kernelcheck each build of
// them against the plain loop.
#pragma once

#include <algorithm>
#include <cstdint>

#include "scripting/Simd.h"

namespace openshiina::scripting::VectorRows {

/// blend32 (ScnVm.NativeKernels.cpp): each byte (a * w + b * w2) & 0xFFFF >> 8, a pixel whose first
/// byte is 0 taking the other's other three bytes. bytes: a multiple of 4.
void Blend32(Simd::Level level, uint8_t* out, const uint8_t* a, const uint8_t* b, int bytes, uint32_t w, uint32_t w2);

/// shift32: each byte (top[k] w00 + top[k + 4] w01 + bottom[k] w10 + bottom[k + 4] w11) in 16 bits
/// >> 8; top and bottom have bytes + 4.
void Shift32(Simd::Level level, uint8_t* out, const uint8_t* top, const uint8_t* bottom, int bytes, uint32_t w00, uint32_t w01, uint32_t w10,
             uint32_t w11);

/// rulealpha's alpha: the first byte of each pixel of out (S's row, copied there) made from the mask
/// row's fourth byte (see ScnVm::RuleAlpha).
void RuleAlpha(Simd::Level level, uint8_t* out, const uint8_t* mask, int bytes, bool invert, uint16_t q, uint16_t bias, int16_t max,
               int16_t min);

/// "mask byte 0": the first byte of each pixel times (the second byte of mask's pixel + 1), >> 8.
void MaskByte0(Simd::Level level, uint8_t* row, const uint8_t* mask, int bytes);

/// 04C4's pixels with an alpha each (ScnVm.Sprites.cpp, run method 4): n pixels of in (alpha, b, g,
/// r) onto out (b, g, r), the alpha through table when there is one: 0xFF copies the colour, 0
/// leaves the picture, else d + ((s - d) a >> 8).
void AlphaPixels(Simd::Level level, int n, const uint8_t* in, uint8_t* out, const uint8_t* table);

/// 0562's "over" of one pixel (ScnVm.Layers.cpp): source and dst are (alpha, b, g, r) from the low
/// byte up; source alpha 0 keeps dst, 255 or a clear dst copies the source, else both mixed.
uint32_t Over(uint32_t dst, uint32_t source);

/// Over on n pixels of source onto dst (4 bytes each; run method 4 of 0562).
void OverPixels(Simd::Level level, int n, const uint8_t* source, uint8_t* dst);

/// 04C4's one colour at an alpha over n pixels of out (b, g, r; run methods 5 and up): d + ((c - d) a >> 8).
void ColourAlpha(Simd::Level level, int n, uint8_t* out, uint8_t b, uint8_t g, uint8_t r, int alpha);

/// One kind of source row of a scale32 destination row (ScnVm.Scale32.cpp: the partly covered first
/// row, the whole rows' sums, the partly covered last row): its pixels as four 16-bit words each, with
/// one more pixel of zeros after them; Prefix (ScalePrefix) the running sums of those pixels; Weights
/// two a column, its partly covered first and last pixels' (the same word four times; 0 where the
/// column has no such pixel); Whole the whole pixels' weight.
struct ScaleKind
{
    const uint16_t* Lanes;
    const uint16_t* Prefix;
    const uint64_t* Weights;
    uint16_t Whole;
};

/// scale32's pmaddwd of two [w, w] pairs, >>> 21 (0-2047).
inline uint32_t ScaleWeight(uint32_t a, uint32_t b)
{
    int d = int16_t(a) * int16_t(b) + int16_t(a >> 16) * int16_t(b >> 16);
    return uint32_t(d) >> 21;
}

/// scale32's destination columns from..to - 1 of one row: each word of a column is, over the kinds,
/// the sum (in 16 bits, wrapping as the MMX words do) of lanes[f] * first + (lanes[a] + ... +
/// lanes[b - 1]) * Whole + lanes[b] * last, with f, a and b the column's shape (4 ints a column: f, a,
/// b, flags) and first and last its weights; out (4 bytes a column, from column 0) gets each word's
/// high byte.
void ScaleColumns(Simd::Level level, int from, int to, const int* shape, const ScaleKind* kinds, int count, uint8_t* out);

/// The running sums of a row of pixels of four words (16 bits, wrapping): prefix[x] the sum of
/// pixels 0 to x - 1, for x from 0 to pixels.
void ScalePrefix(const uint16_t* lanes, int pixels, uint16_t* prefix);

/// scale32's whole source rows: a row of bytes added to 16-bit sums (wrapping) and ANDed into a mask.
void SumRow(Simd::Level level, const uint8_t* row, int bytes, uint16_t* sum, uint8_t* mask);

/// WidenBytes' answer about the pixels' fourth bytes: every one 0xFF, none 0xFF.
constexpr int AllOpaque = 1, NoneOpaque = 2;

/// A row of bytes as 16-bit words (out: bytes words, then 4 of zeros); returns AllOpaque, NoneOpaque
/// or 0 (some pixels are opaque, some are not).
int WidenBytes(Simd::Level level, const uint8_t* in, int bytes, uint16_t* out);

/// OPENSHIINA_VERIFY_VECTORS=1 (every vector row done again by the plain loop and compared).
bool Verifying();

/// subpixel32's whole pixels' kinds: from one source row, from two lined up across, from 2 x 2.
enum class SubpixelKind
{
    Across,
    Vertical,
    Bilinear,
};

/// subpixel32's whole pixels (ScnVm.Subpixel32.cpp), each byte j of n pixels in 16 bits (wrapping),
/// shifted, then at most 255 (packuswb):
///   Across: (p[j] w0 + p[j + 4] w1) >> 4;
///   Vertical: (p[j] w0 + q[j] w2) >> 4;
///   Bilinear: (p[j] w0 + p[j + 4] w1 + q[j] w2 + q[j + 4] w3) >> 8.
/// p and q have n + 1 pixels, apart from out. Plain loops the compiler makes vectors (faster than
/// vector types here): one build for every processor.
void SubpixelMiddle(SubpixelKind kind, const uint8_t* p, const uint8_t* q, uint8_t* out, int n, uint16_t w0, uint16_t w1, uint16_t w2, uint16_t w3);

/// blur32's horizontal pass (ScnVm.Blur32.cpp): rows independent lines of n 32-bit pixels through
/// the tent filter of radius r (r > 0), srcs[k] -> dsts[k] (each n * 4 bytes; may be in place).
void Blur32Rows(Simd::Level level, const uint8_t* const* srcs, uint8_t* const* dsts, int rows, int n, int r);

/// blur32's vertical pass (ScnVm.Blur32.cpp): a band of lanes bytes across h rows (rows[y] has
/// lanes bytes), in place, through the tent filter of radius r (r > 0).
void Blur32Columns(Simd::Level level, uint8_t* const* rows, int lanes, int h, int r);

/// rule wipe (ScnVm.NativeRoutines.cpp): blends bytes bytes of a and b into out by mask using
/// low, high, start and the alternating quotient pair (q0 for even bytes, q1 for odd).
void RuleWipe(Simd::Level level, uint8_t* out, const uint8_t* a, const uint8_t* b, const uint8_t* mask, int bytes, int16_t low, int16_t high,
              uint16_t start, uint16_t q0, uint16_t q1);

/// One kind of source row of a scale16 destination row (ScnVm.Scale16.cpp): either a single row of
/// bytes (Bytes non-null) or the 16-bit wrapping sums and byte-AND of multiple whole source rows
/// (Sums and And non-null).
struct Scale16Source
{
    const uint8_t* Bytes;
    const uint16_t* Sums;
    const uint8_t* And;
    uint32_t Wy;
    uint16_t WholeWeight;
};

/// scale16's pmaddwd of two weights as [w, w] dwords, >>> 8, packssdw: the weight of one source pixel.
inline uint32_t Scale16Weight(uint32_t a, uint32_t b)
{
    int sum = int16_t(a & 0xFFFF) * int16_t(b & 0xFFFF) + int16_t(a >> 16) * int16_t(b >> 16);
    return std::min(uint32_t(sum) >> 8, 0x7FFFu);
}

/// scale16's destination row of nc pixels (ScnVm.Scale16.cpp): shape has 4 ints per column
/// (f, a, b, flags), colFirst and colLast hold each column's partial weights (0 when absent), and
/// sources[0..count-1] hold the active source row kinds. Sets byte 3 to 0xFF when every counted
/// source pixel has byte 3 == 0xFF.
void Scale16Row(Simd::Level level, uint8_t* out, int nc, const int* shape, const uint32_t* colFirst, const uint32_t* colLast,
                const Scale16Source* sources, int count);

/// sepia (ScnVm.NativeRoutines.cpp): BGR pixels, bytes rounded down to a multiple of 3, from src
/// into dst (may be in place, dst == src): y = (151 b0 + 77 b1 + 29 b2) >> 8, then (145, 200, 240).
void Sepia(Simd::Level level, uint8_t* dst, const uint8_t* src, int bytes);

/// enlarge16's vertical row mix (ScnVm.Enlarge16.cpp): each byte
/// (uint16_t(upper[i] * wa) + uint16_t(lower[i] * wb)) >> 8 (16-bit wrapping).
void Enlarge16MixRows(Simd::Level level, uint8_t* out, const uint8_t* upper, const uint8_t* lower, int bytes, uint16_t wa, uint16_t wb);

/// enlarge16's horizontal column mix (ScnVm.Enlarge16.cpp): for each column c of columns, mixes
/// 4-byte pixels src[fromLeft[c]] and src[fromRight[c]] by leftW[4*c..4*c+3] and rightW[4*c..4*c+3]
/// in 16-bit wrapping arithmetic >> 8, then ORs opaqueMask[4*c..4*c+3] when opaqueMask is non-null.
void Enlarge16Columns(Simd::Level level, uint8_t* out, const uint8_t* src, int columns, const int* fromLeft, const int* fromRight,
                      const uint16_t* leftW, const uint16_t* rightW, const uint8_t* opaqueMask);

} // namespace openshiina::scripting::VectorRows
