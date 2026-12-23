# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

include_guard(GLOBAL)

macro(_exahype_resolve_gpu_backend out_backend)
  if(DEFINED _exahype_gpu_backend)
    set(${out_backend} "${_exahype_gpu_backend}")
  elseif(DEFINED EXAHYPE_WITH_GPU_BACKEND)
    set(${out_backend} "${EXAHYPE_WITH_GPU_BACKEND}")
  else()
    set(${out_backend} "no")
  endif()
endmacro()

macro(_exahype_resolve_gpu_arch out_arch)
  if(DEFINED EXAHYPE_WITH_GPU_ARCH)
    set(${out_arch} "${EXAHYPE_WITH_GPU_ARCH}")
  else()
    set(${out_arch} "none")
  endif()
endmacro()

macro(exahype_enable_cuda_language)
  _exahype_resolve_gpu_arch(_exahype_cuda_gpu_arch)
  string(REGEX MATCH "[0-9]+$" _exahype_cuda_arch "${_exahype_cuda_gpu_arch}")
  message(STATUS "Using CUDA_ARCH=${_exahype_cuda_arch}")

  set(CMAKE_CUDA_HOST_COMPILER "${CMAKE_CXX_COMPILER}")
  set(CMAKE_CUDA_ARCHITECTURES "${_exahype_cuda_arch}" CACHE STRING "" FORCE)
  enable_language(CUDA)
endmacro()

macro(exahype_enable_hip_language)
  _exahype_resolve_gpu_arch(_exahype_hip_arch)
  message(STATUS "Using HIP_ARCH=${_exahype_hip_arch}")

  set(HIP_PLATFORM "amd" CACHE STRING "" FORCE)
  set(CMAKE_HIP_PLATFORM "amd" CACHE STRING "" FORCE)
  set(CMAKE_HIP_ARCHITECTURES "${_exahype_hip_arch}" CACHE STRING "" FORCE)
  enable_language(HIP)
endmacro()

macro(exahype_enable_gpu_language)
  _exahype_resolve_gpu_backend(_exahype_gpu_backend)

  # ${ARGN} is the explicit list of GPU kernel sources emitted by the code generator (GENERATED_GPU_SOURCES).
  set(_exahype_gpu_sources ${ARGN})

  if(_exahype_gpu_sources AND _exahype_gpu_backend STREQUAL "cuda")
    exahype_enable_cuda_language()
    foreach(_exahype_src ${_exahype_gpu_sources})
      #message(STATUS "Setting CUDA language for file: ${_exahype_src}")
      set_source_files_properties(${_exahype_src} PROPERTIES LANGUAGE CUDA)
    endforeach()
  elseif(_exahype_gpu_sources AND _exahype_gpu_backend STREQUAL "hip")
    exahype_enable_hip_language()
    foreach(_exahype_src ${_exahype_gpu_sources})
      #message(STATUS "Setting HIP language for file: ${_exahype_src}")
      set_source_files_properties(${_exahype_src} PROPERTIES LANGUAGE HIP)
    endforeach()
  endif()
endmacro()
