# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

find_package(IntelSYCL REQUIRED)
set(ExaHyPESYCL_FOUND "${IntelSYCL_FOUND}")

if(TARGET ExaHyPEOptions)
  set(_exahype_sycl_flags -fsycl -fsycl-targets=spir64)
  target_link_libraries(ExaHyPEOptions INTERFACE IntelSYCL::SYCL_CXX)
  target_compile_options(ExaHyPEOptions INTERFACE $<$<COMPILE_LANGUAGE:CXX>:${_exahype_sycl_flags}>)
  target_link_options(ExaHyPEOptions INTERFACE ${_exahype_sycl_flags})
  target_compile_definitions(ExaHyPEOptions INTERFACE EXAHYPE_WITH_GPU_BACKEND_SYCL EXAHYPE_WITH_GPU_BACKEND)
  message(STATUS "Using SYCL offloading flags: ${_exahype_sycl_flags}")
endif()
