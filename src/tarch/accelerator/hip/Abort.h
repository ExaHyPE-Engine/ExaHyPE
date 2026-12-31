// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#if defined(PEANO_WITH_GPU_BACKEND_HIP)

#include "tarch/accelerator/hip/Device.h"

namespace tarch::accelerator {
  inline __host__ __device__ void abort(const char* const message) {
    COMPILE_IF_ON_DEVICE(static constexpr char Empty[] = ""; __assert_fail(message, Empty, 0, Empty); while (true){})
    COMPILE_IF_ON_HOST(std::fputs(message, stderr); std::fflush(stderr); std::_Exit(EXIT_FAILURE);)
  }
} // namespace tarch::accelerator

#endif
