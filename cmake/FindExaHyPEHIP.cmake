# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

find_package(hip CONFIG REQUIRED)
set(ExaHyPEHIP_FOUND "${hip_FOUND}")

if(TARGET ExaHyPEOptions)
  target_link_libraries(ExaHyPEOptions INTERFACE hip::host)
  target_compile_options(ExaHyPEOptions INTERFACE -fPIC)
  target_compile_features(ExaHyPEOptions INTERFACE hip_std_20)
  target_compile_definitions(ExaHyPEOptions INTERFACE EXAHYPE_WITH_GPU_BACKEND_HIP EXAHYPE_WITH_GPU_BACKEND)
endif()
