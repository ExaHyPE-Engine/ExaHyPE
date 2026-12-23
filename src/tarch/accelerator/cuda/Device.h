// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#if defined(EXAHYPE_WITH_GPU_BACKEND_CUDA)

#include "tarch/accelerator/cuda/ErrorCheck.h"

#include <cuda_runtime.h>

namespace tarch::accelerator {
  void setDeviceStream(cudaStream_t stream);
  cudaStream_t getDeviceStream();

  // The team overloads read threadIdx and blockDim. The scratch is the shared memory of the block.
  struct CUDATeam final {
    unsigned char* scratch{nullptr};
  };
  using TeamHandle = tarch::accelerator::CUDATeam;

  inline constexpr int CUDABlockSize         = 256;
  inline constexpr int CUDAMaxNumberOfBlocks = 65535;
  inline constexpr int ThreadsPerWarp        = 32;
  // A team launch runs one block per team of at most CUDABlockSize threads with at most
  // TeamScratchBytes of shared memory. A launch with TeamRange::BackendDefault runs
  // DefaultThreadsPerTeam threads.
  inline constexpr int DefaultThreadsPerTeam = tarch::accelerator::CUDABlockSize;
  inline constexpr int TeamScratchBytes      = 16384;
} // namespace tarch::accelerator

#endif
