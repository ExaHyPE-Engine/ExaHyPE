// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#if defined(EXAHYPE_WITH_GPU_BACKEND_KOKKOS)

#include "tarch/accelerator/kokkos/Device.h"

#include <Kokkos_Abort.hpp>

namespace tarch::accelerator {
  inline KOKKOS_FUNCTION void abort(const char* message) {
    COMPILE_IF_ON_DEVICE(Kokkos::abort(message);)
    COMPILE_IF_ON_HOST(Kokkos::abort(message);)
  }
} // namespace tarch::accelerator

#endif
