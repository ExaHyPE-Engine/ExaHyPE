# This file is part of the Peano project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org

include_guard(GLOBAL)

set(PEANO_WITH_CPU_ARCH "native" CACHE STRING "Instruction set architecture (e.g. native, skylake, zen3, armv8-a)")
set(PEANO_WITH_CPU_TUNE "" CACHE STRING "Tuning architecture (e.g. native, skylake, znver3); empty tunes for PEANO_WITH_CPU_ARCH")
set(PEANO_WITH_MAX_VECTOR_BYTES "" CACHE STRING
  "Optional upper bound in bytes (16, 32 or 64) for the SIMD vector width of the detected architecture")

# Sets out_var to whether the compiler predefines macro under flags. check_cxx_source_compiles()
# caches the result.
function(_peano_check_macro_defined macro flags out_var)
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

function(peano_detect_cpu_architecture)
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
    if(PEANO_WITH_CPU_ARCH)
      check_cxx_compiler_flag("-march=${PEANO_WITH_CPU_ARCH}" HAS_MARCH)
      if(HAS_MARCH)
        list(APPEND _DETECTED_FLAGS "-march=${PEANO_WITH_CPU_ARCH}")
      endif()
    endif()
    if(PEANO_WITH_CPU_TUNE)
      check_cxx_compiler_flag("-mtune=${PEANO_WITH_CPU_TUNE}" HAS_MTUNE)
      if(HAS_MTUNE)
        list(APPEND _DETECTED_FLAGS "-mtune=${PEANO_WITH_CPU_TUNE}")
      endif()
    endif()
  elseif(IS_NVHPC)
    if(PEANO_WITH_CPU_ARCH)
      check_cxx_compiler_flag("-tp=${PEANO_WITH_CPU_ARCH}" HAS_TP_FLAG)
      if(HAS_TP_FLAG)
        list(APPEND _DETECTED_FLAGS "-tp=${PEANO_WITH_CPU_ARCH}")
      endif()
    endif()
  endif()

  _peano_check_macro_defined("__AVX512F__"       "${_DETECTED_FLAGS}" HAS_AVX512F)
  _peano_check_macro_defined("__AVX2__"          "${_DETECTED_FLAGS}" HAS_AVX2)
  _peano_check_macro_defined("__SSE2__"          "${_DETECTED_FLAGS}" HAS_SSE2)
  _peano_check_macro_defined("__ARM_NEON"        "${_DETECTED_FLAGS}" HAS_NEON)
  _peano_check_macro_defined("__ARM_FEATURE_SVE" "${_DETECTED_FLAGS}" HAS_SVE)

  # The vector width in bytes. The number of lanes of a loop follows from it and the width of its
  # element type (tarch/Simd.h). SVE has a vector length that is only known at run time: the padded
  # loops use the 128-bit width of the SVE implementations Peano runs on (Neoverse V2).
  set(_vector_bytes 16)
  set(_alignment 16)
  if(HAS_AVX512F)
    set(_vector_bytes 64)
    set(_alignment 64)
  elseif(HAS_AVX2)
    set(_vector_bytes 32)
    set(_alignment 32)
  elseif(HAS_SVE)
    set(_vector_bytes 16)
    set(_alignment 64)
  elseif(HAS_NEON OR HAS_SSE2)
    set(_vector_bytes 16)
    set(_alignment 16)
  endif()
  if(NOT PEANO_WITH_MAX_VECTOR_BYTES STREQUAL "")
    if(NOT PEANO_WITH_MAX_VECTOR_BYTES MATCHES "^(16|32|64)$")
      message(FATAL_ERROR "PEANO_WITH_MAX_VECTOR_BYTES must be 16, 32 or 64 (got '${PEANO_WITH_MAX_VECTOR_BYTES}')")
    endif()
    if(PEANO_WITH_MAX_VECTOR_BYTES LESS _vector_bytes)
      set(_vector_bytes ${PEANO_WITH_MAX_VECTOR_BYTES})
    endif()
  endif()
  # GCC, Clang and icpx emit 256-bit vectors on AVX-512 CPUs by default. The padded loops need the
  # full 512-bit width.
  if(_vector_bytes EQUAL 64 AND (IS_GCC OR IS_CLANG OR IS_INTEL))
    check_cxx_compiler_flag("-mprefer-vector-width=512" HAS_PREFER_VECTOR_WIDTH_512)
    if(HAS_PREFER_VECTOR_WIDTH_512)
      list(APPEND _DETECTED_FLAGS "-mprefer-vector-width=512")
    endif()
  endif()

  set(PEANO_VECTOR_BYTES   ${_vector_bytes} CACHE INTERNAL "Width in bytes of one SIMD vector (e.g., 32 for AVX2)")
  set(PEANO_WITH_ALIGNMENT ${_alignment} CACHE INTERNAL "Memory alignment in bytes required for vectorized loads/stores (e.g., 32 for AVX2)")
  set(CPU_ARCH_FLAGS ${_DETECTED_FLAGS}  CACHE INTERNAL "Detected CPU architecture compiler flags")

  message(STATUS "Detected CPU architecture flags: ${CPU_ARCH_FLAGS}")
  message(STATUS "Detected CPU features: ALIGNMENT=${PEANO_WITH_ALIGNMENT}, VECTOR_BYTES=${PEANO_VECTOR_BYTES}")

  target_compile_definitions(PeanoOptions INTERFACE
    PEANO_VECTOR_BYTES=${PEANO_VECTOR_BYTES}
    PEANO_WITH_ALIGNMENT=${PEANO_WITH_ALIGNMENT}
  )
  # CPU_ARCH_FLAGS (e.g. -march=native -mtune=native, or -tp=native for NVHPC) are host-compiler
  # flags, and they are only validated against the C++ compiler (check_cxx_compiler_flag above).
  # Apply them to C, C++ and HIP directly, and forward them to nvcc via -Xcompiler.
  set(_peano_cuda_arch_flags "")
  foreach(_peano_flag ${CPU_ARCH_FLAGS})
    list(APPEND _peano_cuda_arch_flags "$<$<COMPILE_LANGUAGE:CUDA>:-Xcompiler=${_peano_flag}>")
  endforeach()
  target_compile_options(PeanoOptions INTERFACE
    $<$<NOT:$<COMPILE_LANGUAGE:CUDA>>:${CPU_ARCH_FLAGS}>
    ${_peano_cuda_arch_flags}
  )
endfunction()
