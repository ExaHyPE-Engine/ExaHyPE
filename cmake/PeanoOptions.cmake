# This file is part of the Peano project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org

include_guard(GLOBAL)

option(PEANO_WITH_FPE "Build with floating-point exception traps" OFF)
option(PEANO_WITH_HDF5 "Build with HDF5 support" ON)
option(PEANO_WITH_NETCDF "Build with NetCDF support" ON)
option(PEANO_WITH_ZLIB "Build with ZLIB compression support" ON)

if(PEANO_WITH_FPE
   AND NOT MSVC
   AND NOT (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|i[3-6]86)$"))
  message(STATUS "Disabling floating-point exception traps on ${CMAKE_SYSTEM_NAME} ${CMAKE_SYSTEM_PROCESSOR}")
  set(PEANO_WITH_FPE OFF CACHE BOOL "Build with floating-point exception traps" FORCE)
endif()

set(PEANO_WITH_SANITIZER "none" CACHE STRING "Runtime sanitizer: none, address, undefined, address+undefined or thread")
set_property(CACHE PEANO_WITH_SANITIZER PROPERTY STRINGS none address undefined address+undefined thread)

set(SUPPORTED_ACCELERATOR_ARCHITECTURES
  none
  sm_75 sm_80 sm_86 sm_87 sm_89 sm_90 sm_100 sm_103 sm_120 sm_121
  gfx906 gfx908 gfx90a gfx942 gfx950
  spir64
  CACHE STRING "Editable list of supported accelerator architectures"
)
mark_as_advanced(SUPPORTED_ACCELERATOR_ARCHITECTURES)

set(PEANO_WITH_GPU_ARCH "none" CACHE STRING "${SUPPORTED_ACCELERATOR_ARCHITECTURES}")
set_property(CACHE PEANO_WITH_GPU_ARCH PROPERTY STRINGS ${SUPPORTED_ACCELERATOR_ARCHITECTURES})

set(PEANO_WITH_GPU_BACKEND "none" CACHE STRING "GPU backend: none, native, kokkos, acpp, ompt")
set_property(CACHE PEANO_WITH_GPU_BACKEND PROPERTY STRINGS none native kokkos acpp ompt)

set(SUPPORTED_DIMENSIONS
  2 3
  CACHE STRING "Editable list of supported dimensions"
)
mark_as_advanced(SUPPORTED_DIMENSIONS)

set(PEANO_WITH_SPACE_FILLING_CURVE "Peano" CACHE STRING "Space-filling curve of the grid traversal: Peano or Hilbert")
set_property(CACHE PEANO_WITH_SPACE_FILLING_CURVE PROPERTY STRINGS Peano Hilbert)

set(CMAKE_BUILD_TYPE "" CACHE INTERNAL "")
set(SUPPORTED_BUILD_TYPES
  Release Debug Asserts
  CACHE STRING "Editable list of supported build types"
)
mark_as_advanced(SUPPORTED_BUILD_TYPES)

function(peano_create_options_target)
  add_library(PeanoOptions INTERFACE)
  target_compile_features(PeanoOptions INTERFACE
    c_std_${CMAKE_C_STANDARD}
    cxx_std_${CMAKE_CXX_STANDARD}
  )
  install(TARGETS PeanoOptions EXPORT ${PROJECT_NAME}Targets)

  target_compile_definitions(PeanoOptions INTERFACE
    # Source-level spelling of the compiler's restrict qualifier. Hiding the
    # qualifier behind this macro lets clang-format align declarations.
    $<$<COMPILE_LANGUAGE:C,CXX,CUDA,HIP>:NOALIAS=__restrict__>
  )
  if(WIN32)
    # The C runtime of Windows defines M_PI and the other constants of math.h only with this macro.
    target_compile_definitions(PeanoOptions INTERFACE _USE_MATH_DEFINES)
  endif()

  target_include_directories(PeanoOptions INTERFACE
    $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/src>
    $<BUILD_INTERFACE:${CMAKE_BINARY_DIR}/src>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
  )
endfunction()

macro(peano_resolve_gpu_backend)
  if(PEANO_WITH_GPU_ARCH MATCHES "^spir")
    set(PEANO_WITH_GPU_VENDOR "intel")
  elseif(PEANO_WITH_GPU_ARCH MATCHES "^sm_")
    set(PEANO_WITH_GPU_VENDOR "nvidia")
  elseif(PEANO_WITH_GPU_ARCH MATCHES "^gfx")
    set(PEANO_WITH_GPU_VENDOR "amd")
  endif()

  if(PEANO_WITH_GPU_BACKEND STREQUAL "none")
    set(_peano_gpu_backend "no")
  elseif(PEANO_WITH_GPU_BACKEND STREQUAL "native")
    if(PEANO_WITH_GPU_VENDOR STREQUAL "nvidia")
      set(_peano_gpu_backend "cuda")
    elseif(PEANO_WITH_GPU_VENDOR STREQUAL "amd")
      set(_peano_gpu_backend "hip")
    elseif(PEANO_WITH_GPU_VENDOR STREQUAL "intel")
      set(_peano_gpu_backend "sycl")
    else()
      message(FATAL_ERROR "PEANO_WITH_GPU_BACKEND=native requires PEANO_WITH_GPU_ARCH to be set (sm_*, gfx* or spir64)")
    endif()
  elseif(PEANO_WITH_GPU_BACKEND STREQUAL "kokkos")
    set(_peano_gpu_backend "kokkos")
  elseif(PEANO_WITH_GPU_BACKEND STREQUAL "acpp")
    set(_peano_gpu_backend "sycl")
  elseif(PEANO_WITH_GPU_BACKEND STREQUAL "ompt")
    set(_peano_gpu_backend "ompt")
  else()
    message(FATAL_ERROR "Invalid PEANO_WITH_GPU_BACKEND='${PEANO_WITH_GPU_BACKEND}'. Expected none, native, kokkos, acpp or ompt")
  endif()

  if(_peano_gpu_backend STREQUAL "no" AND PEANO_WITH_GPU_ARCH AND NOT PEANO_WITH_GPU_ARCH STREQUAL "none")
    message(WARNING "PEANO_WITH_GPU_ARCH='${PEANO_WITH_GPU_ARCH}' is set but PEANO_WITH_GPU_BACKEND is 'none'; the GPU architecture is ignored")
  endif()

  if(PEANO_WITH_GPU_BACKEND STREQUAL "kokkos")
    set(IPO_SUPPORTED FALSE)
    message(STATUS "Disabling IPO/LTO for Kokkos compatibility")
  endif()
  # Sanitiser instrumentation makes ThinLTO bitcode invalid for the linker.
  if(NOT PEANO_WITH_SANITIZER STREQUAL "none"
     OR "${PEANO_EXTRA_CXX_FLAGS} ${PEANO_EXTRA_C_FLAGS} ${CMAKE_CXX_FLAGS} ${CMAKE_C_FLAGS}" MATCHES "-fsanitize")
    set(IPO_SUPPORTED FALSE)
    message(STATUS "Disabling IPO/LTO because a sanitiser is enabled")
  endif()
endmacro()
