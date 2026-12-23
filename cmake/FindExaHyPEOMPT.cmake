# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

find_package(OpenMP REQUIRED)
set(ExaHyPEOMPT_FOUND "${OpenMP_FOUND}")

if(TARGET ExaHyPEOptions)
  set(OFFLOADING_FLAGS "")
  set(OFFLOADING_COMPILE_FLAGS "")
  if(NOT DEFINED EXAHYPE_WITH_GPU_ARCH OR "${EXAHYPE_WITH_GPU_ARCH}" STREQUAL "none")
    message(FATAL_ERROR "EXAHYPE_WITH_GPU_ARCH must be set to one of: sm_<cc>, gfx<arch>, spir64")
  endif()

  if(${CMAKE_CXX_COMPILER_ID} MATCHES ".*[Cc]lang")
    if(EXAHYPE_WITH_GPU_VENDOR STREQUAL "nvidia")
      set(OFFLOADING_FLAGS -fopenmp-targets=nvptx64-nvidia-cuda --offload-arch=${EXAHYPE_WITH_GPU_ARCH})
    elseif(EXAHYPE_WITH_GPU_VENDOR STREQUAL "amd")
      set(OFFLOADING_FLAGS -fopenmp-targets=amdgcn-amd-amdhsa --offload-arch=${EXAHYPE_WITH_GPU_ARCH})
    elseif(EXAHYPE_WITH_GPU_VENDOR STREQUAL "intel")
      set(OFFLOADING_FLAGS -fopenmp-targets=spir64)
    endif()
    # With -fopenmp-cuda-mode clang keeps every local of a device function in the private memory of
    # its thread. The threads of a team exchange data through a team scratch that the OpenMP backend
    # allocates with omp_pteam_mem_alloc.
    list(APPEND OFFLOADING_COMPILE_FLAGS -fopenmp-cuda-mode)
    # The ADER-DG predictor kernel needs more OpenMP optimiser iterations than the default.
    list(APPEND OFFLOADING_COMPILE_FLAGS -mllvm=-openmp-opt-max-iterations=1024)
    # These remarks report the variables the OpenMP optimiser leaves in team memory and the kernels it
    # cannot optimise.
    list(APPEND OFFLOADING_COMPILE_FLAGS -Rpass-missed=openmp-opt -Rpass-analysis=openmp-opt)

  elseif(${CMAKE_CXX_COMPILER_ID} MATCHES "NVHPC|PGI")
    if(EXAHYPE_WITH_GPU_VENDOR STREQUAL "nvidia")
      string(REPLACE "sm_" "cc" NVHPC_ARCH "${EXAHYPE_WITH_GPU_ARCH}")
      set(OFFLOADING_FLAGS -mp=gpu -gpu=${NVHPC_ARCH})
    endif()

  elseif(${CMAKE_CXX_COMPILER_ID} MATCHES "Intel|IntelLLVM")
    if(EXAHYPE_WITH_GPU_VENDOR STREQUAL "intel")
      set(OFFLOADING_FLAGS -fopenmp-targets=spir64)
      set(OFFLOADING_COMPILE_FLAGS -Xopenmp-target-frontend=spir64 -mllvm=-jump-threading-threshold=0)
    endif()
  endif()

  if(NOT OFFLOADING_FLAGS)
    message(FATAL_ERROR
      "Cannot offload with EXAHYPE_WITH_GPU_BACKEND=ompt and ${CMAKE_CXX_COMPILER_ID} to "
      "EXAHYPE_WITH_GPU_ARCH=${EXAHYPE_WITH_GPU_ARCH}. Use Clang with sm_*, gfx* or spir64, NVHPC with "
      "sm_* or Intel with spir64"
    )
  endif()

  target_link_libraries(ExaHyPEOptions INTERFACE OpenMP::OpenMP_CXX)
  target_compile_options(ExaHyPEOptions INTERFACE
    $<$<COMPILE_LANGUAGE:CXX>:${OFFLOADING_FLAGS}>
    $<$<COMPILE_LANGUAGE:CXX>:${OFFLOADING_COMPILE_FLAGS}>
  )
  target_link_options(ExaHyPEOptions INTERFACE ${OFFLOADING_FLAGS} ${OpenMP_CXX_FLAGS})
  message(STATUS "Using OpenMP offloading flags: ${OFFLOADING_FLAGS} ${OFFLOADING_COMPILE_FLAGS}")
  target_compile_definitions(ExaHyPEOptions INTERFACE EXAHYPE_WITH_GPU_BACKEND_OMPT EXAHYPE_WITH_GPU_BACKEND)
endif()
