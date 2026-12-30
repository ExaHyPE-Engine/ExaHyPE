# This file is part of the Peano project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org

include_guard(GLOBAL)

set(PEANO_RELEASE_DEFINITIONS -DPEANO_ASSERTIONS=0 -DPEANO_DEBUG=0 -DNDEBUG CACHE INTERNAL "" FORCE)
set(PEANO_ASSERTS_DEFINITIONS -DPEANO_ASSERTIONS=1 -DPEANO_DEBUG=0          CACHE INTERNAL "" FORCE)
set(PEANO_DEBUG_DEFINITIONS   -DPEANO_ASSERTIONS=1 -DPEANO_DEBUG=1          CACHE INTERNAL "" FORCE)

# Selects the options of MSVC for cl, clang-cl and icx on Windows, because clang-cl ignores -O3 and -fomit-frame-pointer.
foreach(language C CXX)
  if(CMAKE_${language}_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    set(PEANO_${language}_FLAGS_RELEASE /O2                       CACHE INTERNAL "")
    set(PEANO_${language}_FLAGS_ASSERTS /Z7 /O2                   CACHE INTERNAL "")
    set(PEANO_${language}_FLAGS_DEBUG   /Z7 /Od                   CACHE INTERNAL "")
  else()
    set(PEANO_${language}_FLAGS_RELEASE -O3 -fomit-frame-pointer  CACHE INTERNAL "")
    set(PEANO_${language}_FLAGS_ASSERTS -g -O2                    CACHE INTERNAL "")
    set(PEANO_${language}_FLAGS_DEBUG   -g -O0                    CACHE INTERNAL "")
  endif()
endforeach()

set(PEANO_EXTRA_C_FLAGS       "" CACHE STRING "Extra C flags (semicolon-separated)")
set(PEANO_EXTRA_CXX_FLAGS     "" CACHE STRING "Extra C++ flags (semicolon-separated)")
set(PEANO_EXTRA_CUDA_FLAGS    "" CACHE STRING "Extra CUDA flags (semicolon-separated)")
set(PEANO_EXTRA_HIP_FLAGS     "" CACHE STRING "Extra HIP flags (semicolon-separated)")
set(PEANO_EXTRA_DEFINITIONS   "" CACHE STRING "Extra preprocessor definitions (semicolon-separated)")
set(PEANO_EXTRA_LINK_FLAGS    "" CACHE STRING "Extra linker flags (semicolon-separated)")

function(peano_apply_flags)
  set(PEANO_C_WARNINGS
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
  set(PEANO_CXX_WARNINGS
    ${PEANO_C_WARNINGS}
    -Woverloaded-virtual
    -Wnon-virtual-dtor
  )
  set(PEANO_NVHPC_WARNINGS
    -W
    -Wall
    -Wextra
    -Werror
  )

  set(PEANO_CUDA_HOST_WARNINGS ${PEANO_CXX_WARNINGS})
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    list(REMOVE_ITEM PEANO_CUDA_HOST_WARNINGS -Wpedantic)
  endif()
  list(TRANSFORM PEANO_CUDA_HOST_WARNINGS PREPEND "-Xcompiler=" OUTPUT_VARIABLE PEANO_CUDA_WARNINGS)

  list(APPEND PEANO_CUDA_WARNINGS
    -Werror=all-warnings
    -Wreorder
    -Wdefault-stream-launch
    -Wext-lambda-captures-this
    #-Xptxas=--warn-on-spills # Diagnose device register spills.
    -Xcompiler=-Wno-overlength-strings
    -Xcompiler=-Wno-dtor-name
  )

  foreach(language C CXX)
    if(CMAKE_${language}_COMPILER_ID STREQUAL "MSVC")
      set(_peano_options /W4 /WX /fp:precise)
    elseif(CMAKE_${language}_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
      set(_peano_options ${PEANO_${language}_WARNINGS})
      list(REMOVE_ITEM _peano_options -W -Wall -Wextra -Werror)
      set(_peano_options /W4 ${_peano_options} /WX /fp:precise)
    elseif(CMAKE_${language}_COMPILER_ID MATCHES "^(NVHPC|PGI)$")
      # Passes separate warnings, strict IEEE 754 arithmetic and no automatic inlining, because NVHPC rejects some GCC warnings,
      # breaks the IEEE 754 rules by default and drops stores when it inlines kernels that keep data in a lower precision than they compute in.
      set(_peano_options ${PEANO_NVHPC_WARNINGS} -Kieee -Mnoautoinline)
    elseif(CMAKE_${language}_COMPILER_ID STREQUAL "IntelLLVM")
      set(_peano_options ${PEANO_${language}_WARNINGS} -ffp-model=precise -ffp-contract=on)
    elseif(CMAKE_${language}_COMPILER_ID MATCHES "^(GNU|Clang)$")
      set(_peano_options ${PEANO_${language}_WARNINGS} -ffp-contract=on)
    else()
      set(_peano_options ${PEANO_${language}_WARNINGS})
    endif()
    target_compile_options(PeanoOptions INTERFACE $<$<COMPILE_LANGUAGE:${language}>:${_peano_options}>)
  endforeach()

  target_compile_options(PeanoOptions INTERFACE
    $<$<COMPILE_LANGUAGE:HIP>:${PEANO_CXX_WARNINGS}>
    $<$<COMPILE_LANGUAGE:CUDA>:${PEANO_CUDA_WARNINGS}>
    $<$<COMPILE_LANGUAGE:CUDA>:-Xcompiler=-ffp-contract=on>
    "$<$<COMPILE_LANG_AND_ID:HIP,Clang>:SHELL:-Xarch_host -ffp-contract=on>"
  )

  target_compile_options(PeanoOptions INTERFACE
    $<$<COMPILE_LANGUAGE:C>:${PEANO_EXTRA_C_FLAGS}>
    $<$<COMPILE_LANGUAGE:CXX>:${PEANO_EXTRA_CXX_FLAGS}>
    $<$<COMPILE_LANGUAGE:CUDA>:${PEANO_EXTRA_CUDA_FLAGS}>
    $<$<COMPILE_LANGUAGE:HIP>:${PEANO_EXTRA_HIP_FLAGS}>
  )
  target_compile_definitions(PeanoOptions INTERFACE
    ${PEANO_EXTRA_DEFINITIONS}
  )
  target_link_options(PeanoOptions INTERFACE
    ${PEANO_EXTRA_LINK_FLAGS}
  )
  if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    # Keeps the debug information, which the linker would otherwise drop, and removes the unused and duplicate functions that stay in the binary with it.
    target_link_options(PeanoOptions INTERFACE /DEBUG /OPT:REF /OPT:ICF)
  endif()

  if(NOT PEANO_WITH_SANITIZER STREQUAL "none")
    if(PEANO_WITH_SANITIZER STREQUAL "address")
      set(_peano_sanitize_flag -fsanitize=address)
    elseif(PEANO_WITH_SANITIZER STREQUAL "undefined")
      set(_peano_sanitize_flag -fsanitize=undefined)
    elseif(PEANO_WITH_SANITIZER STREQUAL "address+undefined")
      set(_peano_sanitize_flag -fsanitize=address,undefined)
    elseif(PEANO_WITH_SANITIZER STREQUAL "thread")
      set(_peano_sanitize_flag -fsanitize=thread)
    else()
      message(FATAL_ERROR
        "Cannot select the sanitiser PEANO_WITH_SANITIZER='${PEANO_WITH_SANITIZER}'. "
        "Set PEANO_WITH_SANITIZER to none, address, undefined, address+undefined or thread"
      )
    endif()
    # Keeps the source locations in the sanitiser reports of an optimised build.
    set(PEANO_SANITIZER_FLAGS ${_peano_sanitize_flag} -g -fno-omit-frame-pointer)
    target_compile_options(PeanoOptions INTERFACE
      $<$<COMPILE_LANGUAGE:C>:${PEANO_SANITIZER_FLAGS}>
      $<$<COMPILE_LANGUAGE:CXX>:${PEANO_SANITIZER_FLAGS}>
    )
    target_link_options(PeanoOptions INTERFACE ${_peano_sanitize_flag})
    # Detects wrong calls of the standard library that the sanitisers miss.
    target_compile_definitions(PeanoOptions INTERFACE _GLIBCXX_ASSERTIONS)
  endif()

  if(PEANO_WITH_FPE)
    target_compile_definitions(PeanoOptions INTERFACE PEANO_WITH_FPE)
    # Keeps the fault locations in the reports and forbids speculative operations, because the traps would report their exceptions too.
    foreach(language C CXX)
      if(CMAKE_${language}_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        set(_peano_options /fp:except /Z7)
      elseif(CMAKE_${language}_COMPILER_ID STREQUAL "GNU")
        set(_peano_options -ftrapping-math -fno-omit-frame-pointer -g)
      elseif(CMAKE_${language}_COMPILER_ID MATCHES "^(Clang|AppleClang|IntelLLVM)$")
        set(_peano_options -ffp-exception-behavior=strict -fno-omit-frame-pointer -g)
      elseif(CMAKE_${language}_COMPILER_ID MATCHES "^(NVHPC|PGI)$")
        set(_peano_options -Ktrap=none -Mframe -gopt)
      else()
        set(_peano_options "")
      endif()
      target_compile_options(PeanoOptions INTERFACE $<$<COMPILE_LANGUAGE:${language}>:${_peano_options}>)
    endforeach()
  endif()

  if(PEANO_WITH_GPU_ARCH MATCHES "^sm_")
    target_compile_options(PeanoOptions INTERFACE
      $<$<COMPILE_LANG_AND_ID:C,Clang,AppleClang,IntelLLVM>:-Wno-unknown-cuda-version>
      $<$<COMPILE_LANG_AND_ID:CXX,Clang,AppleClang,IntelLLVM>:-Wno-unknown-cuda-version>
    )
  endif()

  if(PEANO_WITH_GPU_BACKEND STREQUAL "kokkos")
    # Inlines the team body of a Kokkos kernel, because Clang would otherwise keep it out of line and spill the arrays of each volume to local memory.
    target_compile_options(PeanoOptions INTERFACE
      $<$<COMPILE_LANG_AND_ID:CXX,Clang>:-mllvm;-inline-threshold=100000>
    )
  endif()

  if(NOT PEANO_WITH_SANITIZER STREQUAL "none")
    target_compile_options(PeanoOptions INTERFACE
      $<$<COMPILE_LANG_AND_ID:C,Clang,AppleClang,IntelLLVM>:-Wno-pass-failed>
      $<$<COMPILE_LANG_AND_ID:CXX,Clang,AppleClang,IntelLLVM>:-Wno-pass-failed>
    )
  endif()
endfunction()
