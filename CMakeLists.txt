# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.31)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

include(GetGitRevisionDescription)
get_git_head_revision(GIT_BRANCH GIT_COMMIT_HASH)
get_git_commit_message(GIT_COMMIT_MESSAGE)
get_git_commit_timestamp(GIT_COMMIT_TIMESTAMP)

function(escape_for_cpp_string_literal INPUT OUTPUT)
  set(_escaped "${INPUT}")
  string(REPLACE "\\" "\\\\" _escaped "${_escaped}")
  string(REPLACE "\"" "\\\"" _escaped "${_escaped}")
  string(REPLACE "\r" "" _escaped "${_escaped}")
  string(REPLACE "\n" "\\n" _escaped "${_escaped}")
  set(${OUTPUT} "${_escaped}" PARENT_SCOPE)
endfunction()

if(GIT_BRANCH MATCHES "^refs/heads/")
  string(REGEX REPLACE "^refs/heads/" "" GIT_BRANCH "${GIT_BRANCH}")
elseif(GIT_BRANCH MATCHES "^refs/remotes/")
  string(REGEX REPLACE "^refs/remotes/" "" GIT_BRANCH "${GIT_BRANCH}")
elseif(GIT_BRANCH MATCHES "^.git/")
  string(REGEX REPLACE "^.git/" "" GIT_BRANCH "${GIT_BRANCH}")
endif()
if(NOT GIT_BRANCH)
  if(DEFINED ENV{CI_MERGE_REQUEST_SOURCE_BRANCH_NAME} AND NOT "$ENV{CI_MERGE_REQUEST_SOURCE_BRANCH_NAME}" STREQUAL "")
    set(GIT_BRANCH "$ENV{CI_MERGE_REQUEST_SOURCE_BRANCH_NAME}")
  elseif(DEFINED ENV{CI_COMMIT_BRANCH} AND NOT "$ENV{CI_COMMIT_BRANCH}" STREQUAL "")
    set(GIT_BRANCH "$ENV{CI_COMMIT_BRANCH}")
  elseif(DEFINED ENV{CI_COMMIT_REF_NAME} AND NOT "$ENV{CI_COMMIT_REF_NAME}" STREQUAL "")
    set(GIT_BRANCH "$ENV{CI_COMMIT_REF_NAME}")
  else()
    set(GIT_BRANCH "Unknown")
  endif()
endif()
if(NOT GIT_COMMIT_HASH)
  set(GIT_COMMIT_HASH "Unknown")
endif()
if(NOT GIT_COMMIT_MESSAGE)
  set(GIT_COMMIT_MESSAGE "Unknown")
endif()
if(NOT GIT_COMMIT_TIMESTAMP)
  set(GIT_COMMIT_TIMESTAMP "Unknown")
endif()

escape_for_cpp_string_literal("${GIT_BRANCH}" GIT_BRANCH_ESCAPED)
escape_for_cpp_string_literal("${GIT_COMMIT_HASH}" GIT_COMMIT_HASH_ESCAPED)
escape_for_cpp_string_literal("${GIT_COMMIT_MESSAGE}" GIT_COMMIT_MESSAGE_ESCAPED)

message(STATUS "Revision: ${GIT_BRANCH} -m \"${GIT_COMMIT_MESSAGE}\" (${GIT_COMMIT_HASH}) ${GIT_COMMIT_TIMESTAMP}")

# The version is the nearest release tag v<YEAR>.<MONTH>.<PATCH>, optionally with a suffix -rc<N> for a release
# candidate. A Git checkout asks git describe; a GitHub source archive holds the output of git describe in
# .git_archival.txt. A commit after a release reports for example 2027.1.0-14-gabc123def: 14 commits after the
# release 2027.1.0. A commit without a release tag in its history reports a development version.
set(EXAHYPE_GIT_DESCRIBE "")
find_package(Git QUIET)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git" AND GIT_FOUND)
  execute_process(
    COMMAND "${GIT_EXECUTABLE}" describe --tags --dirty --always --abbrev=9 --match "v[0-9]*"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    OUTPUT_VARIABLE EXAHYPE_GIT_DESCRIBE
    RESULT_VARIABLE _exahype_describe_result
    ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE
  )
  if(NOT _exahype_describe_result EQUAL 0)
    set(EXAHYPE_GIT_DESCRIBE "")
  endif()
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git_archival.txt")
  # A copy that git archive did not write still holds the placeholders $Format:...$ and gives no version. An archive of
  # a commit without a release tag in its history has an empty describe-name and gives the commit hash.
  file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/.git_archival.txt" _exahype_archival_describe REGEX "^describe-name:")
  file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/.git_archival.txt" _exahype_archival_node REGEX "^node:")
  string(REGEX REPLACE "^describe-name:[ ]*" "" EXAHYPE_GIT_DESCRIBE "${_exahype_archival_describe}")
  string(REGEX REPLACE "^node:[ ]*" "" _exahype_archival_node "${_exahype_archival_node}")
  if(EXAHYPE_GIT_DESCRIBE STREQUAL "" AND _exahype_archival_node MATCHES "^[0-9a-f]+$")
    string(SUBSTRING "${_exahype_archival_node}" 0 9 EXAHYPE_GIT_DESCRIBE)
  endif()
  if(EXAHYPE_GIT_DESCRIBE MATCHES "Format:")
    set(EXAHYPE_GIT_DESCRIBE "")
  endif()
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/.git_archival.txt")

if(EXAHYPE_GIT_DESCRIBE MATCHES "^v([0-9]+)\\.([0-9]+)\\.([0-9]+)(-rc[0-9]+)?(-[0-9]+-g[0-9a-f]+)?(-dirty)?$")
  set(EXAHYPE_VERSION "${CMAKE_MATCH_1}.${CMAKE_MATCH_2}.${CMAKE_MATCH_3}")
  string(SUBSTRING "${EXAHYPE_GIT_DESCRIBE}" 1 -1 EXAHYPE_VERSION_STRING)
elseif(EXAHYPE_GIT_DESCRIBE)
  set(EXAHYPE_VERSION "0.0.0")
  set(EXAHYPE_VERSION_STRING "development version ${EXAHYPE_GIT_DESCRIBE}")
else()
  set(EXAHYPE_VERSION "0.0.0")
  set(EXAHYPE_VERSION_STRING "unknown version")
endif()
escape_for_cpp_string_literal("${EXAHYPE_VERSION_STRING}" EXAHYPE_VERSION_STRING_ESCAPED)
message(STATUS "Version: ${EXAHYPE_VERSION_STRING}")

# The engine and the Python code generator print the same banner.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/api/exahype/banner.txt" EXAHYPE_BANNER)
string(REGEX REPLACE "\n$" "" EXAHYPE_BANNER "${EXAHYPE_BANNER}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/api/exahype/banner.txt")

# CMAKE_NOT_USING_CONFIG_FLAGS stops CMake from caching flags for its predefined build types.
set(CMAKE_NOT_USING_CONFIG_FLAGS TRUE)
project(ExaHyPE
  VERSION ${EXAHYPE_VERSION}
  DESCRIPTION "ExaHyPE is an open-source simulation engine for dynamically adaptive simulations of hyperbolic PDEs"
  LANGUAGES
    C
    CXX
)

include(ProcessorCount)
ProcessorCount(AVAILABLE_PROCESSOR_COUNT)

set(CMAKE_C_STANDARD 17 CACHE STRING "")
set(CMAKE_C_STANDARD_REQUIRED TRUE)
set(CMAKE_C_EXTENSIONS OFF)

set(CMAKE_CXX_STANDARD 20 CACHE STRING "")
set(CMAKE_CXX_STANDARD_REQUIRED TRUE)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_CXX_VISIBILITY_INLINES_HIDDEN YES)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON CACHE INTERNAL "")

set_property(GLOBAL PROPERTY USE_FOLDERS ON)

file(WRITE "${PROJECT_BINARY_DIR}/.gitignore" "*")

include(GNUInstallDirs)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR})
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR})
set(CMAKE_INSTALL_RPATH_USE_LINK_PATH TRUE)

option(BUILD_TESTING "Build the unit tests" OFF)
include(CTest)

include(CheckCXXSourceCompiles)
include(CheckCXXCompilerFlag)

include(ExaHyPEInstallHeaders)
include(ExaHyPEEnableGPULanguage)
include(ExaHyPETarget)
include(ExaHyPEHostDependencies)
include(ExaHyPEOptions)
include(ExaHyPEFlags)
include(ExaHyPEDetectCPUArch)
include(ExaHyPEIPO)
include(ExaHyPEOpenMPFeatures)

exahype_create_options_target()
exahype_apply_flags()
exahype_find_host_dependencies()
exahype_check_openmp_features()
exahype_resolve_gpu_backend()
exahype_detect_cpu_architecture()
exahype_resolve_ipo()

if(_exahype_gpu_backend STREQUAL "cuda")
  exahype_enable_cuda_language()
elseif(_exahype_gpu_backend STREQUAL "hip")
  exahype_enable_hip_language()
endif()
if(NOT _exahype_gpu_backend STREQUAL "no")
  exahype_find_gpu_backend()
endif()

add_subdirectory(src)

include(CMakePackageConfigHelpers)

write_basic_package_version_file(
  ${PROJECT_NAME}ConfigVersion.cmake
  VERSION ${PROJECT_VERSION}
  # Bugfix releases of the same YEAR.MONTH release are compatible. A development version is 0.0.0.
  COMPATIBILITY SameMinorVersion
)

configure_package_config_file(
  ${CMAKE_SOURCE_DIR}/cmake/Config.cmake.in
  ${CMAKE_BINARY_DIR}/${PROJECT_NAME}Config.cmake
  INSTALL_DESTINATION ${CMAKE_INSTALL_PREFIX}
)

install(DIRECTORY
  ${CMAKE_SOURCE_DIR}/cmake
  DESTINATION ${CMAKE_INSTALL_PREFIX}
  FILES_MATCHING PATTERN "*.cmake"
)

install(DIRECTORY
  ${CMAKE_SOURCE_DIR}/api
  DESTINATION ${CMAKE_INSTALL_PREFIX}
)

export(EXPORT ${PROJECT_NAME}Targets
  FILE ${CMAKE_BINARY_DIR}/${PROJECT_NAME}Targets.cmake
  NAMESPACE ${PROJECT_NAME}::
)

install(EXPORT ${PROJECT_NAME}Targets
  DESTINATION ${CMAKE_INSTALL_PREFIX}
  NAMESPACE ${PROJECT_NAME}::
)

install(FILES
  ${CMAKE_SOURCE_DIR}/LICENSE
  ${CMAKE_SOURCE_DIR}/README.md
  ${CMAKE_SOURCE_DIR}/CONTRIBUTING.md
  ${CMAKE_SOURCE_DIR}/CODE_OF_CONDUCT.md
  ${CMAKE_SOURCE_DIR}/CITATION.cff
  ${CMAKE_BINARY_DIR}/CMakeCache.txt
  ${CMAKE_BINARY_DIR}/${PROJECT_NAME}Config.cmake
  ${CMAKE_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake
  DESTINATION ${CMAKE_INSTALL_PREFIX}
)
