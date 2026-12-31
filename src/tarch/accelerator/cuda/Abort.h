// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#if defined(PEANO_WITH_GPU_BACKEND_CUDA)

#include "tarch/accelerator/cuda/Device.h"

extern "C" [[noreturn]] __device__ void __assertfail(
  const void*  message,
  const void*  file,
  unsigned int line,
  const void*  function,
  std::size_t  charSize
);

namespace tarch::accelerator {
  inline __host__ __device__ void abort(const char* const message) {
    COMPILE_IF_ON_DEVICE(
      static constexpr char Empty[] = ""; __assertfail(
        static_cast<const void*>(message),
        static_cast<const void*>(Empty),
        0,
        static_cast<const void*>(Empty),
        sizeof(char)
      );
    )
    COMPILE_IF_ON_HOST(std::fputs(message, stderr); std::fflush(stderr); std::_Exit(EXIT_FAILURE);)
  }
} // namespace tarch::accelerator

#endif
