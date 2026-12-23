# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

include_guard(GLOBAL)

include(CheckIPOSupported)

macro(exahype_report_ipo)
  if(IPO_SUPPORTED)
    message(STATUS "IPO/LTO enabled except in Debug mode")
  else()
    message(STATUS "Disabling IPO/LTO because ${EXAHYPE_IPO_REASON}")
  endif()
endmacro()

function(exahype_resolve_ipo)
  if(NOT EXAHYPE_WITH_SANITIZER STREQUAL "none"
     OR "${EXAHYPE_EXTRA_CXX_FLAGS} ${EXAHYPE_EXTRA_C_FLAGS} ${CMAKE_CXX_FLAGS} ${CMAKE_C_FLAGS}" MATCHES "-fsanitize")
    set(IPO_SUPPORTED FALSE)
    set(EXAHYPE_IPO_REASON "a sanitiser is enabled")
  elseif(CMAKE_CXX_COMPILER_ID STREQUAL "IntelLLVM" AND NOT EXAHYPE_WITH_GPU_BACKEND STREQUAL "none" AND EXAHYPE_WITH_GPU_VENDOR STREQUAL "intel")
    set(IPO_SUPPORTED FALSE)
    set(EXAHYPE_IPO_REASON "Intel oneAPI packs LTO objects with GPU code into offload bundles that archivers cannot index")
  else()
    check_ipo_supported(RESULT IPO_SUPPORTED OUTPUT output)
    if(NOT IPO_SUPPORTED)
      string(REGEX MATCH "[^\n]*([Ee]rror|not found|support)[^\n]*" failure "${output}")
      set(EXAHYPE_IPO_REASON "check_ipo_supported() fails: ${failure}")
    endif()
  endif()
  exahype_report_ipo()
  set(IPO_SUPPORTED "${IPO_SUPPORTED}" PARENT_SCOPE)
  set(EXAHYPE_IPO_REASON "${EXAHYPE_IPO_REASON}" PARENT_SCOPE)
endfunction()
