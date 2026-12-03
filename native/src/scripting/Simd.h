// The pixel routines' vectors, written once for every processor: GCC's and Clang's vector types
// (vector_size), which the compiler turns into SSE2 on x86-64 (every x86-64 has it), NEON on ARM64
// (the Switch, phones, Apple and Windows ARM) and AVX2 where a kernel is built for it and the
// processor has it (checked when the program runs: older x86-64 processors have none). Integer
// lanes only: their sums and products wrap and shift the same on every processor, so a kernel
// gives the bytes of its plain loop (tools/kernelcheck compares them on random rows).
//
// A kernel is a template on its step in bytes: 16 (SSE2 / NEON), 32 (AVX2, instantiated inside a
// function built for it), 0 (the plain loop, for compilers without vector types). No vector is
// passed to or returned from a function that is not inlined (a 32-byte one would change the calling
// convention outside the AVX2 code): kernels load and store with memcpy.
#pragma once

#include <cstdint>

#if defined(__GNUC__) || defined(__clang__)
#define OPENSHIINA_VECTORS 1
#endif

#if defined(OPENSHIINA_VECTORS) && (defined(__x86_64__) || defined(__i386__))
#define OPENSHIINA_AVX2 1
#endif

namespace openshiina::scripting::Simd {

#ifdef OPENSHIINA_VECTORS
/// The vector types of a step of L bytes: L bytes, words and dwords, and the bytes widened to words (2L bytes).
template <int L>
struct Lanes
{
    typedef uint8_t U8 __attribute__((vector_size(L)));
    typedef uint8_t Half __attribute__((vector_size(L / 2)));
    typedef uint16_t U16 __attribute__((vector_size(L)));
    typedef uint32_t U32 __attribute__((vector_size(L)));
    typedef int32_t I32 __attribute__((vector_size(L)));
    typedef uint64_t U64 __attribute__((vector_size(L)));
    typedef uint16_t Wide16 __attribute__((vector_size(2 * L)));
};
#endif

/// Which build of the kernels runs: the plain loops, 16-byte vectors (SSE2 / NEON) or AVX2.
enum class Level
{
    Plain,
    V16,
    Avx2,
};

/// The best this processor runs (checked once).
Level Best();

/// "avx2", "sse2", "neon" or "plain".
const char* Name(Level level);

} // namespace openshiina::scripting::Simd
