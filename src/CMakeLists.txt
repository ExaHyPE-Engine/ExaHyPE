# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

set(HEADER_EXTENSIONS_TO_GLOB
  "*.h"
  "*.hxx"
  "*.h++"
  "*.hpp"
  "*.cpph"
  "*.cuh"
  "*.inc"
  "*.inl"
)

add_subdirectory(tarch)
add_subdirectory(peano)
add_subdirectory(exahype)
if(BUILD_TESTING)
  add_subdirectory(unittests)
endif()

foreach(mode IN LISTS SUPPORTED_BUILD_TYPES)
  foreach(dim IN LISTS SUPPORTED_DIMENSIONS)
    add_library(ExaHyPERuntime${mode}${dim}D INTERFACE)
    target_link_libraries(ExaHyPERuntime${mode}${dim}D INTERFACE
      ExaHyPE${mode}${dim}D
    )
    install(TARGETS ExaHyPERuntime${mode}${dim}D
      EXPORT ${PROJECT_NAME}Targets
    )
  endforeach()
endforeach()
