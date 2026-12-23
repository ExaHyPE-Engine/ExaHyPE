# This file is part of the Peano project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org

find_package(OpenMP REQUIRED)
set(PeanoOMPT_FOUND "${OpenMP_FOUND}")

if(TARGET PeanoOptions)
  set(OFFLOADING_FLAGS "")
  set(OFFLOADING_COMPILE_FLAGS "")
  if(NOT DEFINED PEANO_WITH_GPU_ARCH OR "${PEANO_WITH_GPU_ARCH}" STREQUAL "none")
    message(FATAL_ERROR
      "Cannot select a GPU target for PEANO_WITH_GPU_ARCH='${PEANO_WITH_GPU_ARCH}'. "
      "Set PEANO_WITH_GPU_ARCH to sm_<cc>, gfx<arch> or spir64"
    )
  endif()

  if(${CMAKE_CXX_COMPILER_ID} MATCHES ".*[Cc]lang")
    if(PEANO_WITH_GPU_VENDOR STREQUAL "nvidia")
      set(OFFLOADING_FLAGS -fopenmp-targets=nvptx64-nvidia-cuda --offload-arch=${PEANO_WITH_GPU_ARCH})
    elseif(PEANO_WITH_GPU_VENDOR STREQUAL "amd")
      set(OFFLOADING_FLAGS -fopenmp-targets=amdgcn-amd-amdhsa --offload-arch=${PEANO_WITH_GPU_ARCH})
    elseif(PEANO_WITH_GPU_VENDOR STREQUAL "intel")
      set(OFFLOADING_FLAGS -fopenmp-targets=spir64)
    endif()
    # Keeps every local of a device function in the private memory of its thread, because the threads of a team exchange data only through the team scratch.
    list(APPEND OFFLOADING_COMPILE_FLAGS -fopenmp-cuda-mode)
    # Allows more iterations of the OpenMP optimiser, because the ADER-DG predictor kernel needs more than the default.
    list(APPEND OFFLOADING_COMPILE_FLAGS -mllvm=-openmp-opt-max-iterations=1024)
    # Reports the variables that the OpenMP optimiser leaves in team memory and the kernels that it cannot optimise.
    list(APPEND OFFLOADING_COMPILE_FLAGS -Rpass-missed=openmp-opt -Rpass-analysis=openmp-opt)

  elseif(${CMAKE_CXX_COMPILER_ID} MATCHES "NVHPC|PGI")
    if(PEANO_WITH_GPU_VENDOR STREQUAL "nvidia")
      string(REPLACE "sm_" "cc" NVHPC_ARCH "${PEANO_WITH_GPU_ARCH}")
      set(OFFLOADING_FLAGS -mp=gpu -gpu=${NVHPC_ARCH})
    endif()

  elseif(${CMAKE_CXX_COMPILER_ID} MATCHES "Intel|IntelLLVM")
    if(PEANO_WITH_GPU_VENDOR STREQUAL "intel")
      set(OFFLOADING_FLAGS -fopenmp-targets=spir64)
      set(OFFLOADING_COMPILE_FLAGS -Xopenmp-target-frontend=spir64 -mllvm=-jump-threading-threshold=0)
    endif()
  endif()

  if(NOT OFFLOADING_FLAGS)
    message(FATAL_ERROR
      "Cannot offload with PEANO_WITH_GPU_BACKEND=ompt and ${CMAKE_CXX_COMPILER_ID} to "
      "PEANO_WITH_GPU_ARCH=${PEANO_WITH_GPU_ARCH}. Use Clang with sm_*, gfx* or spir64, NVHPC with "
      "sm_* or Intel with spir64"
    )
  endif()

  target_link_libraries(PeanoOptions INTERFACE OpenMP::OpenMP_CXX)
  target_compile_options(PeanoOptions INTERFACE
    $<$<COMPILE_LANGUAGE:CXX>:${OFFLOADING_FLAGS}>
    $<$<COMPILE_LANGUAGE:CXX>:${OFFLOADING_COMPILE_FLAGS}>
  )
  target_link_options(PeanoOptions INTERFACE ${OFFLOADING_FLAGS} ${OpenMP_CXX_FLAGS})
  message(STATUS "Using OpenMP offloading flags: ${OFFLOADING_FLAGS} ${OFFLOADING_COMPILE_FLAGS}")
  target_compile_definitions(PeanoOptions INTERFACE PEANO_WITH_GPU_BACKEND_OMPT PEANO_WITH_GPU_BACKEND)
endif()
