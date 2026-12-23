# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

include_guard(GLOBAL)

set(EXAHYPE_WITH_CPU_ARCH "native" CACHE STRING "Instruction set architecture (e.g. native, skylake, zen3, armv8-a)")
set(EXAHYPE_WITH_CPU_TUNE "" CACHE STRING "Tuning architecture (e.g. native, skylake, znver3); empty tunes for EXAHYPE_WITH_CPU_ARCH")

# Sets out_var to whether the compiler predefines macro under flags. check_cxx_source_compiles()
# caches the result.
function(_exahype_check_macro_defined macro flags out_var)
  set(code
    "#ifndef ${macro}
     #error ${macro} not defined
     #endif
     int main(){return 0;}"
  )
  set(_OLD_REQUIRED_FLAGS "${CMAKE_REQUIRED_FLAGS}")
  set(CMAKE_REQUIRED_FLAGS "${flags}")
  check_cxx_source_compiles("${code}" ${out_var})
  set(CMAKE_REQUIRED_FLAGS "${_OLD_REQUIRED_FLAGS}")
endfunction()

function(exahype_detect_cpu_architecture)
  set(IS_GCC   FALSE)
  set(IS_CLANG FALSE)
  set(IS_INTEL FALSE)
  set(IS_NVHPC FALSE)
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    set(IS_GCC TRUE)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    set(IS_CLANG TRUE)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "IntelLLVM|Intel")
    set(IS_INTEL TRUE)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "NVHPC|PGI")
    set(IS_NVHPC TRUE)
  endif()

  set(_DETECTED_FLAGS "")
  if(IS_GCC OR IS_CLANG OR IS_INTEL)
    if(EXAHYPE_WITH_CPU_ARCH)
      check_cxx_compiler_flag("-march=${EXAHYPE_WITH_CPU_ARCH}" HAS_MARCH)
      if(HAS_MARCH)
        list(APPEND _DETECTED_FLAGS "-march=${EXAHYPE_WITH_CPU_ARCH}")
      endif()
    endif()
    if(EXAHYPE_WITH_CPU_TUNE)
      check_cxx_compiler_flag("-mtune=${EXAHYPE_WITH_CPU_TUNE}" HAS_MTUNE)
      if(HAS_MTUNE)
        list(APPEND _DETECTED_FLAGS "-mtune=${EXAHYPE_WITH_CPU_TUNE}")
      endif()
    endif()
  elseif(IS_NVHPC)
    if(EXAHYPE_WITH_CPU_ARCH)
      check_cxx_compiler_flag("-tp=${EXAHYPE_WITH_CPU_ARCH}" HAS_TP_FLAG)
      if(HAS_TP_FLAG)
        list(APPEND _DETECTED_FLAGS "-tp=${EXAHYPE_WITH_CPU_ARCH}")
      endif()
    endif()
  endif()

  _exahype_check_macro_defined("__AVX512F__"       "${_DETECTED_FLAGS}" HAS_AVX512F)
  _exahype_check_macro_defined("__AVX2__"          "${_DETECTED_FLAGS}" HAS_AVX2)
  _exahype_check_macro_defined("__SSE2__"          "${_DETECTED_FLAGS}" HAS_SSE2)
  _exahype_check_macro_defined("__ARM_NEON"        "${_DETECTED_FLAGS}" HAS_NEON)
  _exahype_check_macro_defined("__ARM_FEATURE_SVE" "${_DETECTED_FLAGS}" HAS_SVE)

  # GCC, Clang and icpx emit 256-bit vectors on AVX-512 CPUs by default. The padded loops need all
  # eight double lanes of EXAHYPE_WITH_SIMDLEN.
  if(HAS_AVX512F AND (IS_GCC OR IS_CLANG OR IS_INTEL))
    check_cxx_compiler_flag("-mprefer-vector-width=512" HAS_PREFER_VECTOR_WIDTH_512)
    if(HAS_PREFER_VECTOR_WIDTH_512)
      list(APPEND _DETECTED_FLAGS "-mprefer-vector-width=512")
    endif()
  endif()

  set(_simdlen 2)    # double lanes for 128-bit SIMD
  set(_alignment 16)
  if(HAS_AVX512F)
    # 512-bit vectors -> 8 doubles
    set(_simdlen 8)
    set(_alignment 64)
  elseif(HAS_AVX2)
    # 256-bit vectors -> 4 doubles
    set(_simdlen 4)
    set(_alignment 32)
  elseif(HAS_SVE)
    set(_simdlen 2)
    set(_alignment 64)
  elseif(HAS_NEON)
    # AArch64 NEON: 128-bit -> 2 doubles
    set(_simdlen 2)
    set(_alignment 16)
  elseif(HAS_SSE2)
    # 128-bit -> 2 doubles
    set(_simdlen 2)
    set(_alignment 16)
  endif()

  set(EXAHYPE_WITH_SIMDLEN   ${_simdlen}        CACHE INTERNAL "Number of double-precision elements per SIMD vector (e.g., 4 for AVX2)")
  set(EXAHYPE_WITH_ALIGNMENT ${_alignment}      CACHE INTERNAL "Memory alignment in bytes required for vectorized loads/stores (e.g., 32 for AVX2)")
  set(CPU_ARCH_FLAGS         ${_DETECTED_FLAGS} CACHE INTERNAL "Detected CPU architecture compiler flags")

  message(STATUS "Detected CPU architecture flags: ${CPU_ARCH_FLAGS}")
  message(STATUS "Detected CPU features: ALIGNMENT=${EXAHYPE_WITH_ALIGNMENT}, SIMDLEN=${EXAHYPE_WITH_SIMDLEN}")

  target_compile_definitions(ExaHyPEOptions INTERFACE
    EXAHYPE_WITH_SIMDLEN=${EXAHYPE_WITH_SIMDLEN}
    EXAHYPE_WITH_ALIGNMENT=${EXAHYPE_WITH_ALIGNMENT}
  )
  # CPU_ARCH_FLAGS (e.g. -march=native -mtune=native, or -tp=native for NVHPC) are host-compiler
  # flags, and they are only validated against the C++ compiler (check_cxx_compiler_flag above).
  # Apply them to C, C++ and HIP directly, and forward them to nvcc via -Xcompiler.
  set(_exahype_cuda_arch_flags "")
  foreach(_exahype_flag ${CPU_ARCH_FLAGS})
    list(APPEND _exahype_cuda_arch_flags "$<$<COMPILE_LANGUAGE:CUDA>:-Xcompiler=${_exahype_flag}>")
  endforeach()
  target_compile_options(ExaHyPEOptions INTERFACE
    $<$<NOT:$<COMPILE_LANGUAGE:CUDA>>:${CPU_ARCH_FLAGS}>
    ${_exahype_cuda_arch_flags}
  )
endfunction()
