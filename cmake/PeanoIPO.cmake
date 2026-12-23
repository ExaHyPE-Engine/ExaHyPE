# This file is part of the Peano project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org

include_guard(GLOBAL)

include(CheckIPOSupported)

macro(peano_report_ipo)
  if(IPO_SUPPORTED)
    message(STATUS "Enabling IPO/LTO except in Debug mode")
  else()
    message(STATUS "Disabling IPO/LTO because ${PEANO_IPO_REASON}")
  endif()
endmacro()

function(peano_resolve_ipo)
  if(NOT PEANO_WITH_SANITIZER STREQUAL "none"
     OR "${PEANO_EXTRA_CXX_FLAGS} ${PEANO_EXTRA_C_FLAGS} ${CMAKE_CXX_FLAGS} ${CMAKE_C_FLAGS}" MATCHES "-fsanitize")
    set(IPO_SUPPORTED FALSE)
    set(PEANO_IPO_REASON "a sanitiser is enabled")
  elseif(CMAKE_CXX_COMPILER_ID STREQUAL "IntelLLVM" AND NOT PEANO_WITH_GPU_BACKEND STREQUAL "none" AND PEANO_WITH_GPU_VENDOR STREQUAL "intel")
    set(IPO_SUPPORTED FALSE)
    set(PEANO_IPO_REASON "Intel oneAPI packs LTO objects with GPU code into offload bundles that archivers cannot index")
  else()
    check_ipo_supported(RESULT IPO_SUPPORTED OUTPUT output)
    if(NOT IPO_SUPPORTED)
      string(REGEX MATCH "[^\n]*([Ee]rror|not found|support)[^\n]*" failure "${output}")
      set(PEANO_IPO_REASON "check_ipo_supported() fails: ${failure}")
    endif()
  endif()
  peano_report_ipo()
  set(IPO_SUPPORTED "${IPO_SUPPORTED}" PARENT_SCOPE)
  set(PEANO_IPO_REASON "${PEANO_IPO_REASON}" PARENT_SCOPE)
endfunction()
