// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#if defined(EXAHYPE_WITH_GPU_BACKEND_HIP)

#include "tarch/accelerator/hip/Device.h"

namespace tarch::accelerator {
  inline __host__ __device__ void abort(const char* message) {
    COMPILE_IF_ON_DEVICE(const char empty[] = ""; __assert_fail(message, empty, 0, empty); while (true){})
    COMPILE_IF_ON_HOST(std::fputs(message, stderr); std::fflush(stderr); std::_Exit(EXIT_FAILURE);)
  }
} // namespace tarch::accelerator

#endif
