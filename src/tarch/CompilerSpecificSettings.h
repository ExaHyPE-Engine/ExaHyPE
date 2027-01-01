// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#if defined(__linux__)
#define COMPILER_HAS_SYSINFO
#define COMPILER_HAS_PROC_STAT
#endif

#if not defined(LITTLE_ENDIAN)
#define LITTLE_ENDIAN
#endif

#if not defined(PEANO_WITH_ALIGNMENT)
#error "Expected a compilation inside the CMake build"
#endif

#if not defined(PEANO_WITH_SIMDLEN)
#error "Expected a compilation inside the CMake build"
#endif

#if not defined(PEANO_ASSERTIONS)
#define PEANO_ASSERTIONS 0
#endif

#if not defined(PEANO_DEBUG)
#define PEANO_DEBUG 0
#endif

#if defined(_MSC_VER)
#define INLINE_METHOD __forceinline
#elif defined(__GNUC__) or defined(__clang__) or defined(__INTEL_COMPILER) or defined(__INTEL_LLVM_COMPILER) \
  or defined(__NVCOMPILER)
#define INLINE_METHOD inline __attribute__((always_inline))
#else
#define INLINE_METHOD inline
#endif

#define STR1(...) #__VA_ARGS__
#define STR(...) STR1(__VA_ARGS__)
#define _PRAGMA(...) _Pragma(STR(__VA_ARGS__))

#if defined(__SPIR__) or defined(__SPIRV__)
// Skips the pragma, because the device compiler of Intel rejects its vector length.
#define SIMD(...)
#elif defined(PEANO_WITH_FPE) and defined(__clang__) and not defined(__INTEL_LLVM_COMPILER)
// Skips the pragma, because Clang cannot vectorise with floating-point traps and would warn.
#define SIMD(...)
#elif defined(_MSC_VER) and not defined(__clang__)
// Skips the pragma, because MSVC reads it only with an experimental option.
#define SIMD(...)
#else
#define SIMD(...) _PRAGMA(omp simd __VA_ARGS__ simdlen(PEANO_WITH_SIMDLEN))
#endif

#if defined(__clang__) or defined(__NVCOMPILER) or defined(__CUDA_ARCH__)
#define UNROLL(numberOfIterations) _PRAGMA(unroll numberOfIterations)
#elif defined(__GNUC__) and not defined(__CUDACC__)
#define UNROLL(numberOfIterations) _PRAGMA(GCC unroll numberOfIterations)
#else
// Skips the pragma, because the host pass of nvcc rejects both spellings and MSVC reads neither.
#define UNROLL(numberOfIterations)
#endif
