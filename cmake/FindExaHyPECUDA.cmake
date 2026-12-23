# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

find_package(CUDAToolkit REQUIRED)
set(ExaHyPECUDA_FOUND "${CUDAToolkit_FOUND}")

if(TARGET ExaHyPEOptions)
  target_link_libraries(ExaHyPEOptions INTERFACE
    CUDA::toolkit
    CUDA::cudart
    CUDA::cublas
  )
  target_compile_options(ExaHyPEOptions INTERFACE
    -fPIC
    $<$<COMPILE_LANGUAGE:CUDA>:-Xcompiler=-Wno-gnu-line-marker>
    $<$<COMPILE_LANGUAGE:CUDA>:--extended-lambda>
    $<$<COMPILE_LANGUAGE:CUDA>:--expt-relaxed-constexpr>
  )
  target_compile_features(ExaHyPEOptions INTERFACE cuda_std_20)
  target_compile_definitions(ExaHyPEOptions INTERFACE EXAHYPE_WITH_GPU_BACKEND_CUDA EXAHYPE_WITH_GPU_BACKEND)
endif()
