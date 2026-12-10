// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#if not defined(__APPLE__)
#define COMPILER_HAS_SYSINFO
#define COMPILER_HAS_PROC_STAT
#endif

#if not defined(LITTLE_ENDIAN)
#define LITTLE_ENDIAN
#endif

#if not defined(PEANO_WITH_ALIGNMENT)
#error "Peano compiles inside its CMake build only."
#endif

#if not defined(PEANO_WITH_SIMDLEN)
#error "Peano compiles inside its CMake build only."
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
#define SIMD(...) // The spir64 device pass of icpx rejects the simdlen clause.
#elif defined(PEANO_WITH_FPE) and defined(__clang__) and not defined(__INTEL_LLVM_COMPILER)
#define SIMD(...) // Clang cannot vectorise under the strict exception behaviour of PEANO_WITH_FPE and would warn.
#elif defined(_MSC_VER) and not defined(__clang__)
#define SIMD(...) // MSVC reads the pragma only with -openmp:experimental.
#else
#define SIMD(...) _PRAGMA(omp simd __VA_ARGS__ simdlen(PEANO_WITH_SIMDLEN))
#endif

#if defined(__clang__) or defined(__NVCOMPILER) or defined(__CUDA_ARCH__)
#define UNROLL(numberOfIterations) _PRAGMA(unroll numberOfIterations)
#elif defined(__GNUC__) and not defined(__CUDACC__)
#define UNROLL(numberOfIterations) _PRAGMA(GCC unroll numberOfIterations) // GCC spells the pragma "GCC unroll".
#else
#define UNROLL(numberOfIterations) // The host pass of nvcc rejects both spellings. MSVC reads neither.
#endif
