# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

include_guard(GLOBAL)

option(EXAHYPE_WITH_FPE "Build with floating-point exception traps" OFF)
option(EXAHYPE_WITH_HDF5 "Build with HDF5 support" ON)
option(EXAHYPE_WITH_NETCDF "Build with NetCDF support" ON)
option(EXAHYPE_WITH_ZLIB "Build with ZLIB compression support" ON)

if(EXAHYPE_WITH_FPE
   AND NOT MSVC
   AND NOT (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|i[3-6]86)$"))
  message(STATUS "Disabling floating-point exception traps on ${CMAKE_SYSTEM_NAME} ${CMAKE_SYSTEM_PROCESSOR}")
  set(EXAHYPE_WITH_FPE OFF CACHE BOOL "Build with floating-point exception traps" FORCE)
endif()

set(EXAHYPE_WITH_SANITIZER "none" CACHE STRING "Runtime sanitizer: none, address, undefined, address+undefined or thread")
set_property(CACHE EXAHYPE_WITH_SANITIZER PROPERTY STRINGS none address undefined address+undefined thread)

set(SUPPORTED_ACCELERATOR_ARCHITECTURES
  none
  sm_75 sm_80 sm_86 sm_87 sm_89 sm_90 sm_100 sm_103 sm_120 sm_121
  gfx906 gfx908 gfx90a gfx942 gfx950
  spir64
  CACHE STRING "Editable list of supported accelerator architectures"
)
mark_as_advanced(SUPPORTED_ACCELERATOR_ARCHITECTURES)

set(EXAHYPE_WITH_GPU_ARCH "none" CACHE STRING "${SUPPORTED_ACCELERATOR_ARCHITECTURES}")
set_property(CACHE EXAHYPE_WITH_GPU_ARCH PROPERTY STRINGS ${SUPPORTED_ACCELERATOR_ARCHITECTURES})

set(EXAHYPE_WITH_GPU_BACKEND "none" CACHE STRING "GPU backend: none, native, kokkos, acpp, ompt")
set_property(CACHE EXAHYPE_WITH_GPU_BACKEND PROPERTY STRINGS none native kokkos acpp ompt)

set(SUPPORTED_DIMENSIONS
  2 3
  CACHE STRING "Editable list of supported dimensions"
)
mark_as_advanced(SUPPORTED_DIMENSIONS)

set(EXAHYPE_WITH_SPACE_FILLING_CURVE "Peano" CACHE STRING "Space-filling curve of the grid traversal: Peano or Hilbert")
set_property(CACHE EXAHYPE_WITH_SPACE_FILLING_CURVE PROPERTY STRINGS Peano Hilbert)

set(CMAKE_BUILD_TYPE "" CACHE INTERNAL "")
set(SUPPORTED_BUILD_TYPES
  Release Debug Asserts
  CACHE STRING "Editable list of supported build types"
)
mark_as_advanced(SUPPORTED_BUILD_TYPES)

function(exahype_create_options_target)
  add_library(ExaHyPEOptions INTERFACE)
  target_compile_features(ExaHyPEOptions INTERFACE
    c_std_${CMAKE_C_STANDARD}
    cxx_std_${CMAKE_CXX_STANDARD}
  )
  install(TARGETS ExaHyPEOptions EXPORT ${PROJECT_NAME}Targets)

  target_compile_definitions(ExaHyPEOptions INTERFACE
    # Source-level spelling of the compiler's restrict qualifier. Hiding the
    # qualifier behind this macro lets clang-format align declarations.
    $<$<COMPILE_LANGUAGE:C,CXX,CUDA,HIP>:NOALIAS=__restrict__>
  )
  if(WIN32)
    # The C runtime of Windows defines M_PI and the other constants of math.h only with this macro.
    target_compile_definitions(ExaHyPEOptions INTERFACE _USE_MATH_DEFINES)
  endif()

  target_include_directories(ExaHyPEOptions INTERFACE
    $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/src>
    $<BUILD_INTERFACE:${CMAKE_BINARY_DIR}/src>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
  )
endfunction()

macro(exahype_resolve_gpu_backend)
  if(EXAHYPE_WITH_GPU_ARCH MATCHES "^spir")
    set(EXAHYPE_WITH_GPU_VENDOR "intel")
  elseif(EXAHYPE_WITH_GPU_ARCH MATCHES "^sm_")
    set(EXAHYPE_WITH_GPU_VENDOR "nvidia")
  elseif(EXAHYPE_WITH_GPU_ARCH MATCHES "^gfx")
    set(EXAHYPE_WITH_GPU_VENDOR "amd")
  endif()

  if(EXAHYPE_WITH_GPU_BACKEND STREQUAL "none")
    set(_exahype_gpu_backend "no")
  elseif(EXAHYPE_WITH_GPU_BACKEND STREQUAL "native")
    if(EXAHYPE_WITH_GPU_VENDOR STREQUAL "nvidia")
      set(_exahype_gpu_backend "cuda")
    elseif(EXAHYPE_WITH_GPU_VENDOR STREQUAL "amd")
      set(_exahype_gpu_backend "hip")
    elseif(EXAHYPE_WITH_GPU_VENDOR STREQUAL "intel")
      set(_exahype_gpu_backend "sycl")
    else()
      message(FATAL_ERROR "EXAHYPE_WITH_GPU_BACKEND=native requires EXAHYPE_WITH_GPU_ARCH to be set (sm_*, gfx* or spir64)")
    endif()
  elseif(EXAHYPE_WITH_GPU_BACKEND STREQUAL "kokkos")
    set(_exahype_gpu_backend "kokkos")
  elseif(EXAHYPE_WITH_GPU_BACKEND STREQUAL "acpp")
    set(_exahype_gpu_backend "sycl")
  elseif(EXAHYPE_WITH_GPU_BACKEND STREQUAL "ompt")
    set(_exahype_gpu_backend "ompt")
  else()
    message(FATAL_ERROR "Invalid EXAHYPE_WITH_GPU_BACKEND='${EXAHYPE_WITH_GPU_BACKEND}'. Expected none, native, kokkos, acpp or ompt")
  endif()

  if(_exahype_gpu_backend STREQUAL "no" AND EXAHYPE_WITH_GPU_ARCH AND NOT EXAHYPE_WITH_GPU_ARCH STREQUAL "none")
    message(WARNING "EXAHYPE_WITH_GPU_ARCH='${EXAHYPE_WITH_GPU_ARCH}' is set but EXAHYPE_WITH_GPU_BACKEND is 'none'; the GPU architecture is ignored")
  endif()
endmacro()
