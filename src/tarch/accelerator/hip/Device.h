// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#if defined(PEANO_WITH_GPU_BACKEND_HIP)

#include "tarch/accelerator/hip/ErrorCheck.h"

#include <hip/hip_runtime.h>

namespace tarch::accelerator {
  void setDeviceStream(hipStream_t stream);
  hipStream_t getDeviceStream();

  struct HIPTeam final {
    unsigned char* scratch{nullptr};
  };

  using TeamHandle = tarch::accelerator::HIPTeam;

  inline constexpr int HIPBlockSize          = 256;
  inline constexpr int HIPMaxNumberOfBlocks  = 65535;
  inline constexpr int ThreadsPerWarp        = 64;
  inline constexpr int DefaultThreadsPerTeam = tarch::accelerator::HIPBlockSize;
  inline constexpr int TeamScratchBytes      = 16384;
} // namespace tarch::accelerator

#endif
