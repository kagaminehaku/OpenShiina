// The rows of the pixel routines that are plain arithmetic on each byte, as vectors (Simd.h): the
// native routines call them a row at a time (with Simd::Best()), tools/kernelcheck each build of
// them against the plain loop.
#pragma once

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

} // namespace openshiina::scripting::VectorRows
