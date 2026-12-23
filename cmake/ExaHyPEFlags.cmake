# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

include_guard(GLOBAL)

set(EXAHYPE_RELEASE_DEFINITIONS -DEXAHYPE_ASSERTIONS=0 -DEXAHYPE_DEBUG=0 -DNDEBUG CACHE INTERNAL "" FORCE)
set(EXAHYPE_ASSERTS_DEFINITIONS -DEXAHYPE_ASSERTIONS=1 -DEXAHYPE_DEBUG=0          CACHE INTERNAL "" FORCE)
set(EXAHYPE_DEBUG_DEFINITIONS   -DEXAHYPE_ASSERTIONS=1 -DEXAHYPE_DEBUG=1          CACHE INTERNAL "" FORCE)

# cl, clang-cl and icx on Windows read the options of MSVC. clang-cl ignores -O3 and -fomit-frame-pointer.
foreach(language C CXX)
  if(CMAKE_${language}_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    set(EXAHYPE_${language}_FLAGS_RELEASE /O2                       CACHE INTERNAL "")
    set(EXAHYPE_${language}_FLAGS_ASSERTS /Z7 /O2                   CACHE INTERNAL "")
    set(EXAHYPE_${language}_FLAGS_DEBUG   /Z7 /Od                   CACHE INTERNAL "")
  else()
    set(EXAHYPE_${language}_FLAGS_RELEASE -O3 -fomit-frame-pointer  CACHE INTERNAL "")
    set(EXAHYPE_${language}_FLAGS_ASSERTS -g -O2                    CACHE INTERNAL "")
    set(EXAHYPE_${language}_FLAGS_DEBUG   -g -O0                    CACHE INTERNAL "")
  endif()
endforeach()

set(EXAHYPE_EXTRA_C_FLAGS       "" CACHE STRING "Extra C flags (semicolon-separated)")
set(EXAHYPE_EXTRA_CXX_FLAGS     "" CACHE STRING "Extra C++ flags (semicolon-separated)")
set(EXAHYPE_EXTRA_CUDA_FLAGS    "" CACHE STRING "Extra CUDA flags (semicolon-separated)")
set(EXAHYPE_EXTRA_HIP_FLAGS     "" CACHE STRING "Extra HIP flags (semicolon-separated)")
set(EXAHYPE_EXTRA_DEFINITIONS   "" CACHE STRING "Extra preprocessor definitions (semicolon-separated)")
set(EXAHYPE_EXTRA_LINK_FLAGS    "" CACHE STRING "Extra linker flags (semicolon-separated)")

function(exahype_apply_flags)
  set(EXAHYPE_C_WARNINGS
    -W
    -Wall
    -Wextra
    -Wpedantic
    -Wcast-align
    -Wreturn-type
    -Wnull-dereference
    -Wno-unused-parameter
    -Wunused-but-set-variable
    -Wformat=2
    -Wcast-qual
    # -Wdouble-promotion
    -Werror
  )
  set(EXAHYPE_CXX_WARNINGS
    ${EXAHYPE_C_WARNINGS}
    -Woverloaded-virtual
    -Wnon-virtual-dtor
  )
  set(EXAHYPE_NVHPC_WARNINGS
    -W
    -Wall
    -Wextra
    -Werror
  )

  set(EXAHYPE_CUDA_HOST_WARNINGS ${EXAHYPE_CXX_WARNINGS})
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    list(REMOVE_ITEM EXAHYPE_CUDA_HOST_WARNINGS -Wpedantic)
  endif()
  list(TRANSFORM EXAHYPE_CUDA_HOST_WARNINGS PREPEND "-Xcompiler=" OUTPUT_VARIABLE EXAHYPE_CUDA_WARNINGS)

  list(APPEND EXAHYPE_CUDA_WARNINGS
    -Werror=all-warnings
    -Wreorder # nvcc checks the member initialisation order of device code.
    -Wdefault-stream-launch
    -Wext-lambda-captures-this
    #-Xptxas=--warn-on-spills # Diagnose device register spills.
    -Xcompiler=-Wno-overlength-strings
    -Xcompiler=-Wno-dtor-name
  )

  foreach(language C CXX)
    if(CMAKE_${language}_COMPILER_ID STREQUAL "MSVC")
      set(_exahype_options /W4 /WX /fp:precise)
    elseif(CMAKE_${language}_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
      set(_exahype_options ${EXAHYPE_${language}_WARNINGS})
      list(REMOVE_ITEM _exahype_options -W -Wall -Wextra -Werror)
      set(_exahype_options /W4 ${_exahype_options} /WX /fp:precise)
    elseif(CMAKE_${language}_COMPILER_ID MATCHES "^(NVHPC|PGI)$")
      # NVHPC and PGI reject some of the GCC warning flags. They get a warning list of their own.
      # NVHPC follows the IEEE 754 floating-point rules only with -Kieee.
      # When NVHPC inlines functions on its own, it drops stores in the kernels that keep data in a
      # lower precision than they compute in. -Mnoautoinline turns this inlining off.
      set(_exahype_options ${EXAHYPE_NVHPC_WARNINGS} -Kieee -Mnoautoinline)
    elseif(CMAKE_${language}_COMPILER_ID STREQUAL "IntelLLVM")
      set(_exahype_options ${EXAHYPE_${language}_WARNINGS} -ffp-model=precise -ffp-contract=on)
    elseif(CMAKE_${language}_COMPILER_ID MATCHES "^(GNU|Clang)$")
      set(_exahype_options ${EXAHYPE_${language}_WARNINGS} -ffp-contract=on)
    else()
      set(_exahype_options ${EXAHYPE_${language}_WARNINGS})
    endif()
    target_compile_options(ExaHyPEOptions INTERFACE $<$<COMPILE_LANGUAGE:${language}>:${_exahype_options}>)
  endforeach()

  target_compile_options(ExaHyPEOptions INTERFACE
    $<$<COMPILE_LANGUAGE:HIP>:${EXAHYPE_CXX_WARNINGS}>
    $<$<COMPILE_LANGUAGE:CUDA>:${EXAHYPE_CUDA_WARNINGS}>
    $<$<COMPILE_LANGUAGE:CUDA>:-Xcompiler=-ffp-contract=on>
    "$<$<COMPILE_LANG_AND_ID:HIP,Clang>:SHELL:-Xarch_host -ffp-contract=on>"
  )

  target_compile_options(ExaHyPEOptions INTERFACE
    $<$<COMPILE_LANGUAGE:C>:${EXAHYPE_EXTRA_C_FLAGS}>
    $<$<COMPILE_LANGUAGE:CXX>:${EXAHYPE_EXTRA_CXX_FLAGS}>
    $<$<COMPILE_LANGUAGE:CUDA>:${EXAHYPE_EXTRA_CUDA_FLAGS}>
    $<$<COMPILE_LANGUAGE:HIP>:${EXAHYPE_EXTRA_HIP_FLAGS}>
  )
  target_compile_definitions(ExaHyPEOptions INTERFACE
    ${EXAHYPE_EXTRA_DEFINITIONS}
  )
  target_link_options(ExaHyPEOptions INTERFACE
    ${EXAHYPE_EXTRA_LINK_FLAGS}
  )
  if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    # Without /DEBUG, the linker drops the debug information of /Z7.
    # /OPT:REF and /OPT:ICF remove the unused and duplicate functions that /DEBUG keeps.
    target_link_options(ExaHyPEOptions INTERFACE /DEBUG /OPT:REF /OPT:ICF)
  endif()

  if(NOT EXAHYPE_WITH_SANITIZER STREQUAL "none")
    if(EXAHYPE_WITH_SANITIZER STREQUAL "address")
      set(_exahype_sanitize_flag -fsanitize=address)
    elseif(EXAHYPE_WITH_SANITIZER STREQUAL "undefined")
      set(_exahype_sanitize_flag -fsanitize=undefined)
    elseif(EXAHYPE_WITH_SANITIZER STREQUAL "address+undefined")
      set(_exahype_sanitize_flag -fsanitize=address,undefined)
    elseif(EXAHYPE_WITH_SANITIZER STREQUAL "thread")
      set(_exahype_sanitize_flag -fsanitize=thread)
    else()
      message(FATAL_ERROR "EXAHYPE_WITH_SANITIZER accepts none, address, undefined, address+undefined or thread only (got '${EXAHYPE_WITH_SANITIZER}')")
    endif()
    # Frame pointers and line tables retain source locations in optimised sanitizer reports.
    set(EXAHYPE_SANITIZER_FLAGS ${_exahype_sanitize_flag} -g -fno-omit-frame-pointer)
    target_compile_options(ExaHyPEOptions INTERFACE
      $<$<COMPILE_LANGUAGE:C>:${EXAHYPE_SANITIZER_FLAGS}>
      $<$<COMPILE_LANGUAGE:CXX>:${EXAHYPE_SANITIZER_FLAGS}>
    )
    target_link_options(ExaHyPEOptions INTERFACE ${_exahype_sanitize_flag})
    # The libstdc++ assertions detect library precondition violations that the sanitizers miss.
    target_compile_definitions(ExaHyPEOptions INTERFACE _GLIBCXX_ASSERTIONS)
  endif()

  if(EXAHYPE_WITH_FPE)
    target_compile_definitions(ExaHyPEOptions INTERFACE EXAHYPE_WITH_FPE)
    # Frame pointers and debug information keep fault locations in fatal reports. Strict exception
    # semantics forbid speculative operations. A trap would report the exceptions of such an
    # operation.
    foreach(language C CXX)
      if(CMAKE_${language}_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        set(_exahype_options /fp:except /Z7)
      elseif(CMAKE_${language}_COMPILER_ID STREQUAL "GNU")
        set(_exahype_options -ftrapping-math -fno-omit-frame-pointer -g)
      elseif(CMAKE_${language}_COMPILER_ID MATCHES "^(Clang|AppleClang|IntelLLVM)$")
        set(_exahype_options -ffp-exception-behavior=strict -fno-omit-frame-pointer -g)
      elseif(CMAKE_${language}_COMPILER_ID MATCHES "^(NVHPC|PGI)$")
        set(_exahype_options -Ktrap=none -Mframe -gopt)
      else()
        set(_exahype_options "")
      endif()
      target_compile_options(ExaHyPEOptions INTERFACE $<$<COMPILE_LANGUAGE:${language}>:${_exahype_options}>)
    endforeach()
  endif()

  if(EXAHYPE_WITH_GPU_ARCH MATCHES "^sm_")
    target_compile_options(ExaHyPEOptions INTERFACE
      $<$<COMPILE_LANG_AND_ID:C,Clang,AppleClang,IntelLLVM>:-Wno-unknown-cuda-version>
      $<$<COMPILE_LANG_AND_ID:CXX,Clang,AppleClang,IntelLLVM>:-Wno-unknown-cuda-version>
    )
  endif()

  if(EXAHYPE_WITH_GPU_BACKEND STREQUAL "kokkos")
    # Clang's device pass keeps the team body of a Kokkos kernel out of line under its default
    # inline threshold and spills the per-volume arrays of that body to local memory.
    # This threshold inlines the body as nvcc does. Clang applies an LLVM option to the host pass
    # and the device pass alike.
    target_compile_options(ExaHyPEOptions INTERFACE
      $<$<COMPILE_LANG_AND_ID:CXX,Clang>:-mllvm;-inline-threshold=100000>
    )
  endif()

  if(NOT EXAHYPE_WITH_SANITIZER STREQUAL "none")
    target_compile_options(ExaHyPEOptions INTERFACE
      $<$<COMPILE_LANG_AND_ID:C,Clang,AppleClang,IntelLLVM>:-Wno-pass-failed>
      $<$<COMPILE_LANG_AND_ID:CXX,Clang,AppleClang,IntelLLVM>:-Wno-pass-failed>
    )
  endif()
endfunction()
