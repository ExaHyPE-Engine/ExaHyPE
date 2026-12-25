// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/CompilerSpecificSettings.h"

/**
 * SIMD lanes, padding and loop annotations that depend on the element type of a loop.
 *
 * PEANO_VECTOR_BYTES is the width of one SIMD vector. A vector holds PEANO_VECTOR_BYTES / sizeof(T)
 * values of type T: on AVX-512 eight doubles, sixteen floats or thirty-two half-precision values.
 * The functions of tarch::simd take the vector width as a template argument. tarch::SimdLanes and
 * the functions next to it use PEANO_VECTOR_BYTES.
 * The padding uses it only in a build without a GPU backend, see tarch::getPaddingVectorBytes().
 */
namespace tarch::simd {
  /**
   * Values of type T per vector of VectorBytes bytes.
   */
  template <int VectorBytes, typename T>
  constexpr int lanesOf() {
    static_assert(VectorBytes > 0 and (VectorBytes & (VectorBytes - 1)) == 0, "the vector width is a power of two");
    static_assert(VectorBytes % static_cast<int>(sizeof(T)) == 0, "a vector holds a whole number of values");
    return VectorBytes / static_cast<int>(sizeof(T));
  }

  /**
   * The largest power of two that is at most count. count is positive.
   */
  constexpr int largestPowerOfTwoNotAbove(const int count) {
    int power = 1;
    while (power * 2 <= count) {
      power *= 2;
    }
    return power;
  }

  /**
   * The padded count of count values of type T: count rounded up to whole vectors, so that a loop
   * over the padded count has no remainder. This also holds for counts below one vector: five
   * floats pad to eight with 32-byte vectors and to sixteen with 64-byte vectors. Measured on
   * AVX-512, whole vectors were faster than padding small counts to the next power of two only,
   * e.g. four doubles to four instead of eight. With a vector of one value of T nothing is padded.
   */
  template <int VectorBytes, typename T>
  constexpr int paddedCountOf(const int count) {
    constexpr int Lanes = lanesOf<VectorBytes, T>();
    if (count <= 0) {
      return 0;
    }
    return (count + Lanes - 1) / Lanes * Lanes;
  }

  /**
   * The simdlen of a loop of TripCount iterations over values of type T: the lanes, but never more
   * than the loop has iterations, and a power of two. A loop asked for more lanes than it has
   * iterations runs scalar or with a poorly fitting vector width.
   */
  template <int VectorBytes, typename T, int TripCount>
  constexpr int simdLengthOf() {
    constexpr int Lanes = lanesOf<VectorBytes, T>();
    return largestPowerOfTwoNotAbove(TripCount < 1 ? 1 : (TripCount < Lanes ? TripCount : Lanes));
  }

  /**
   * Whether a loop of TripCount iterations over values of type T is shorter than one vector or has
   * at most two iterations. Clang vectorises such a loop only if it may unroll it completely.
   */
  template <int VectorBytes, typename T, int TripCount>
  constexpr bool isShortSimdLoop() {
    return TripCount < lanesOf<VectorBytes, T>() or TripCount <= 2;
  }

  /**
   * The unroll count of SIMD_FOR_UNROLL_IF_SHORT. A count of at least the trip count unrolls
   * completely, a count of one forbids unrolling.
   *
   * - A loop shorter than one vector or of at most two iterations unrolls completely, so that the
   *   compiler can pack its operations into one vector. Clang does not vectorise a loop of one or
   *   two iterations that it may not unroll, so a loop of one iteration gets a count of two.
   * - A longer loop with vectors of 16 bytes unrolls by its number of vector iterations.
   *   The loop is then vectorised first and unrolled after.
   * - A longer loop with wider vectors (AVX2, AVX-512) does not unroll.
   */
  template <int VectorBytes, typename T, int TripCount>
  constexpr int unrollCountIfShortOf() {
    constexpr int Lanes = lanesOf<VectorBytes, T>();
    if (isShortSimdLoop<VectorBytes, T, TripCount>()) {
      return TripCount > 2 ? TripCount : 2;
    }
    return VectorBytes <= 16 ? (TripCount + Lanes - 1) / Lanes : 1;
  }

  /**
   * The unroll count of SIMD_FOR_NO_UNROLL: a short loop unrolls completely as in
   * unrollCountIfShortOf(), a longer loop does not unroll.
   */
  template <int VectorBytes, typename T, int TripCount>
  constexpr int noUnrollCountOf() {
    return isShortSimdLoop<VectorBytes, T, TripCount>() ? unrollCountIfShortOf<VectorBytes, T, TripCount>() : 1;
  }

  /**
   * Whether count values of type T fill whole vectors without a remainder: count is a positive
   * multiple of the lanes. Every padded count has this property. A layout or a padded loop asserts
   * it for the counts it relies on, e.g.
   * static_assert(tarch::isPaddedForSimd<ComputePrecision>(PaddedNumberOfData)).
   */
  template <int VectorBytes, typename T>
  constexpr bool fitsTheLanes(const int count) {
    constexpr int Lanes = lanesOf<VectorBytes, T>();
    return count > 0 and count % Lanes == 0;
  }
} // namespace tarch::simd

namespace tarch {
  /**
   * Values of type T per SIMD vector of the target.
   */
  template <typename T>
  constexpr int SimdLanes = simd::lanesOf<PEANO_VECTOR_BYTES, T>();

  /**
   * The vector width in bytes that the padding of values of type T uses: PEANO_VECTOR_BYTES.
   * In a build with a GPU backend padding is counter-productive, as each thread runs over the
   * work serially, so we turn the padding off.
   */
  template <typename T>
  constexpr int getPaddingVectorBytes() {
#if defined(PEANO_WITH_GPU_BACKEND)
    return static_cast<int>(sizeof(T));
#else
    return PEANO_VECTOR_BYTES;
#endif
  }

  /**
   * The padded count of count values of type T on the target, see simd::paddedCountOf() and
   * getPaddingVectorBytes().
   */
  template <typename T>
  constexpr int getPaddedCountOf(const int count) {
    return simd::paddedCountOf<getPaddingVectorBytes<T>(), T>(count);
  }

  /**
   * The simdlen of SIMD_FOR() and SIMD_FOR_UNROLL_IF_SHORT() on the target.
   */
  template <typename T, int TripCount>
  constexpr int SimdLength = simd::simdLengthOf<PEANO_VECTOR_BYTES, T, TripCount>();

  /**
   * The unroll count of SIMD_FOR_UNROLL_IF_SHORT() on the target.
   */
  template <typename T, int TripCount>
  constexpr int SimdUnrollCountIfShort = simd::unrollCountIfShortOf<PEANO_VECTOR_BYTES, T, TripCount>();

  /**
   * The unroll count of SIMD_FOR_NO_UNROLL() on the target.
   */
  template <typename T, int TripCount>
  constexpr int SimdNoUnrollCount = simd::noUnrollCountOf<PEANO_VECTOR_BYTES, T, TripCount>();

  /**
   * Whether count values of type T fill whole vectors of the padding of the target, see
   * simd::fitsTheLanes() and getPaddingVectorBytes(). Every count does in a build with a GPU backend.
   */
  template <typename T>
  constexpr bool isPaddedForSimd(const int count) {
    return simd::fitsTheLanes<getPaddingVectorBytes<T>(), T>(count);
  }
} // namespace tarch

/**
 * The following macros annotate the loop that follows them as a SIMD loop, i.e. one we wish to
 * vectorise. They take (T, TripCount, clauses...): T is the element type that sets the padding of
 * the arrays of the loop, TripCount is the number of iterations of the loop. Further OpenMP
 * clauses such as aligned() or reduction() follow.
 *
 * All three request `omp simd` with simdlen tarch::SimdLength<T, TripCount>, i.e. the lanes of T
 * but never more than the loop has iterations. SIMD_FOR() leaves unrolling up to the compiler.
 * SIMD_FOR_NO_UNROLL() forbids unrolling in Clang-based host compilers, so the loop reaches the
 * vectoriser as a loop and keeps the independence of its iterations. A short loop still unrolls
 * completely, as in SIMD_FOR_UNROLL_IF_SHORT().
 * SIMD_FOR_UNROLL_IF_SHORT() also fixes the unrolling in Clang-based host compilers, icpx
 * included: it unrolls a loop that is shorter than one vector of T or has at most two iterations
 * completely. A longer loop unrolls by its number of vector iterations with 16-byte vectors and
 * not at all with wider vectors, see tarch::simd::unrollCountIfShortOf().
 *
 * Rationale: Clang unrolls a short loop with a constant trip count completely before it vectorises.
 * If the enclosing loop then has a simple body, Clang vectorises the enclosing loop instead, and
 * accesses of the former inner loop become gathers/scatters with the stride of the inner loop.
 * Without unrolling, the inner loop is vectorised. A loop shorter than one vector cannot fill
 * a vector, so unrolling lets the compiler pack its operations into one vector instead.
 *
 * Which macro to use:
 * - If an outer loop body holds little else than the inner loop: use SIMD_FOR_UNROLL_IF_SHORT().
 * - If the loop reads and writes through pointers that may overlap, e.g. in place: use
 *   SIMD_FOR_NO_UNROLL(). Unrolled, the compiler would have to prove that they do not overlap.
 * - If an outer loop also calls a function or writes into an array that the SIMD loop then reads:
 *   use SIMD_FOR(). The operation blocks vectorisation on the enclosing loop, and the compiler's
 *   own unrolling keeps the values written in registers instead of reloading them.
 *   If the compiler can inline the function (user functions with LTO), add NO_SIMD_FOR().
 *
 * NO_SIMD_FOR(clauses...) prevents vectorisation of the loop that follows (`omp simd simdlen(1)`).
 * Use it on an outer loop if the inner loop should be the one vectorised. Arrays that every
 * iteration overwrites need private().
 *
 * All four macros are empty in the spir64 device pass (which rejects the simdlen clause), for Clang
 * in a build with PEANO_WITH_FPE (which cannot vectorise under its strict exception behaviour and
 * would warn) and for MSVC (which reads the pragma only with -openmp:experimental).
 */
#if defined(__SPIR__) or defined(__SPIRV__) \
  or (defined(PEANO_WITH_FPE) and defined(__clang__) and not defined(__INTEL_LLVM_COMPILER)) \
  or (defined(_MSC_VER) and not defined(__clang__))
#define SIMD_FOR(T, TripCount, ...)
#define SIMD_FOR_NO_UNROLL(T, TripCount, ...)
#define SIMD_FOR_UNROLL_IF_SHORT(T, TripCount, ...)
#define NO_SIMD_FOR(...)
#else
#define SIMD_FOR(T, TripCount, ...) _PRAGMA(omp simd __VA_ARGS__ simdlen(::tarch::SimdLength<T, TripCount>))
// Clang reads simdlen(1) alone as a request to interleave and warns if it cannot.
#if defined(__clang__)
#define NO_SIMD_FOR(...) _PRAGMA(omp simd __VA_ARGS__ simdlen(1)) _PRAGMA(clang loop interleave_count(1))
#else
#define NO_SIMD_FOR(...) _PRAGMA(omp simd __VA_ARGS__ simdlen(1))
#endif
#if defined(__clang__) \
  and not( \
    defined(__CUDA_ARCH__) or defined(__HIP_DEVICE_COMPILE__) or defined(__NVPTX__) or defined(__AMDGCN__) \
    or defined(__SYCL_DEVICE_ONLY__) \
  )
#define SIMD_FOR_NO_UNROLL(T, TripCount, ...) \
  SIMD_FOR(T, TripCount, __VA_ARGS__) _PRAGMA(unroll::tarch::SimdNoUnrollCount<T, TripCount>)
#define SIMD_FOR_UNROLL_IF_SHORT(T, TripCount, ...) \
  SIMD_FOR(T, TripCount, __VA_ARGS__) _PRAGMA(unroll::tarch::SimdUnrollCountIfShort<T, TripCount>)
#else
#define SIMD_FOR_NO_UNROLL(T, TripCount, ...) SIMD_FOR(T, TripCount, __VA_ARGS__)
#define SIMD_FOR_UNROLL_IF_SHORT(T, TripCount, ...) SIMD_FOR(T, TripCount, __VA_ARGS__)
#endif
#endif
