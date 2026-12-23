# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

set(ACPP_VERSION "25.10.0" CACHE STRING "")
set(ACPP_TARGETS "" CACHE STRING "")
set(ACPP_COMPILER_FEATURE_PROFILE "full" CACHE STRING "")
set(ACPP_DEBUG_LEVEL 0 CACHE STRING "0=no debug, 1=errors, 2=warnings, 3=info")

if(DEFINED EXAHYPE_ADAPTIVECPP_DIR AND NOT EXAHYPE_ADAPTIVECPP_DIR STREQUAL "")
  set(AdaptiveCpp_DIR "${EXAHYPE_ADAPTIVECPP_DIR}" CACHE PATH "AdaptiveCpp package config dir (from the ExaHyPE core build)" FORCE)
endif()
if(DEFINED EXAHYPE_ACPP_TARGETS AND NOT EXAHYPE_ACPP_TARGETS STREQUAL "" AND ACPP_TARGETS STREQUAL "")
  set(ACPP_TARGETS "${EXAHYPE_ACPP_TARGETS}" CACHE STRING "" FORCE)
endif()
if(DEFINED EXAHYPE_ACPP_DEBUG_LEVEL)
  set(ACPP_DEBUG_LEVEL "${EXAHYPE_ACPP_DEBUG_LEVEL}" CACHE STRING "" FORCE)
endif()
if(DEFINED EXAHYPE_ACPP_COMPILER_FEATURE_PROFILE AND NOT EXAHYPE_ACPP_COMPILER_FEATURE_PROFILE STREQUAL "")
  set(ACPP_COMPILER_FEATURE_PROFILE "${EXAHYPE_ACPP_COMPILER_FEATURE_PROFILE}" CACHE STRING "" FORCE)
endif()

function(_adaptivecpp_build_parallel_args out_var out_jobs_var)
  if(DEFINED AVAILABLE_PROCESSOR_COUNT AND AVAILABLE_PROCESSOR_COUNT GREATER 0)
    set(_build_jobs "${AVAILABLE_PROCESSOR_COUNT}")
  else()
    include(ProcessorCount)
    ProcessorCount(_build_jobs)
  endif()

  if(DEFINED _build_jobs AND _build_jobs GREATER 0)
    set(${out_var} --parallel ${_build_jobs} PARENT_SCOPE)
    set(${out_jobs_var} ${_build_jobs} PARENT_SCOPE)
  else()
    set(${out_var} "" PARENT_SCOPE)
    set(${out_jobs_var} "" PARENT_SCOPE)
  endif()
endfunction()

if(ACPP_TARGETS STREQUAL "")
  if(EXAHYPE_WITH_GPU_ARCH MATCHES "^sm_")
    set(ACPP_TARGETS "cuda:${EXAHYPE_WITH_GPU_ARCH}" CACHE STRING "" FORCE)
  elseif(EXAHYPE_WITH_GPU_ARCH MATCHES "^gfx")
    set(ACPP_TARGETS "hip:${EXAHYPE_WITH_GPU_ARCH}" CACHE STRING "" FORCE)
  elseif(EXAHYPE_WITH_GPU_ARCH STREQUAL "spir64")
    set(ACPP_TARGETS "generic" CACHE STRING "" FORCE)
  else()
    message(FATAL_ERROR "EXAHYPE_WITH_GPU_BACKEND=acpp needs EXAHYPE_WITH_GPU_ARCH=sm_<capability>, gfx<architecture> or spir64")
  endif()
endif()

find_package(AdaptiveCpp CONFIG QUIET)

if(NOT AdaptiveCpp_FOUND)
  message(STATUS "AdaptiveCpp ${ACPP_VERSION} not found; fetching sources...")
  include(FetchContent)
  set(FETCHCONTENT_QUIET ON)
  _adaptivecpp_build_parallel_args(AdaptiveCpp_BUILD_PARALLEL_ARGS AdaptiveCpp_BUILD_JOBS)

  if(AdaptiveCpp_BUILD_JOBS)
    set(AdaptiveCpp_CONFIGURE_PARALLEL_ARGS
      -DACPP_SUBPROJECT_PARALLEL_JOBS=${AdaptiveCpp_BUILD_JOBS}
    )
  else()
    set(AdaptiveCpp_CONFIGURE_PARALLEL_ARGS "")
  endif()

  FetchContent_GetProperties(AdaptiveCpp)
  if(NOT AdaptiveCpp_POPULATED)
    FetchContent_Populate(AdaptiveCpp
      URL https://github.com/AdaptiveCpp/AdaptiveCpp/archive/refs/tags/v${ACPP_VERSION}.tar.gz
      DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
  endif()

  set(adaptivecpp_BINARY_DIR ${CMAKE_BINARY_DIR}/adaptivecpp-build)
  set(adaptivecpp_INSTALL_DIR ${CMAKE_BINARY_DIR}/adaptivecpp-install)
  file(MAKE_DIRECTORY ${adaptivecpp_BINARY_DIR})
  file(MAKE_DIRECTORY ${adaptivecpp_INSTALL_DIR})

  execute_process(
    COMMAND ${CMAKE_COMMAND}
      -G ${CMAKE_GENERATOR}
      -S ${adaptivecpp_SOURCE_DIR}
      -B ${adaptivecpp_BINARY_DIR}
      -DCMAKE_INSTALL_PREFIX=${adaptivecpp_INSTALL_DIR}
      -DCMAKE_BUILD_TYPE=Release
      -DCMAKE_PREFIX_PATH=${CMAKE_PREFIX_PATH}
      -DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}
      -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
      ${AdaptiveCpp_CONFIGURE_PARALLEL_ARGS}
    RESULT_VARIABLE result
    OUTPUT_QUIET
    # ERROR_QUIET
  )
  if(result)
    message(FATAL_ERROR "CMake step for AdaptiveCpp failed: ${result}")
  endif()

  execute_process(
    COMMAND ${CMAKE_COMMAND} --build ${adaptivecpp_BINARY_DIR} --config Release --target install ${AdaptiveCpp_BUILD_PARALLEL_ARGS}
    RESULT_VARIABLE result
    OUTPUT_QUIET
    # ERROR_QUIET
  )
  if(result)
    message(FATAL_ERROR "Build step for AdaptiveCpp failed: ${result}")
  endif()

  message(STATUS "AdaptiveCpp was successfully installed at ${adaptivecpp_INSTALL_DIR}")
  find_package(AdaptiveCpp CONFIG REQUIRED HINTS ${adaptivecpp_INSTALL_DIR})
endif()

message(STATUS "Found AdaptiveCpp: ${AdaptiveCpp_DIR}")
message(STATUS "Using AdaptiveCpp targets: ${ACPP_TARGETS}")
set(ExaHyPEAdaptiveCpp_FOUND "${AdaptiveCpp_FOUND}")

if(TARGET ExaHyPEOptions)
  target_compile_definitions(ExaHyPEOptions INTERFACE EXAHYPE_WITH_GPU_BACKEND_SYCL EXAHYPE_WITH_GPU_BACKEND)
endif()
