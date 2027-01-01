// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "tarch/accelerator/accelerator.h"

#if defined(PEANO_WITH_GPU_BACKEND_CUDA)

#include "tarch/Assertions.h"
#include "tarch/accelerator/cuda/Device.h"

namespace {
  void activateDevice(const int device) {
    int currentDevice = -1;
    CHECK_CUDA_ERROR(cudaGetDevice(&currentDevice));
    if (currentDevice != device) {
      CHECK_CUDA_ERROR(cudaSetDevice(device));
    }
  }
} // namespace

void*
tarch::accelerator::allocateDeviceMemory(const std::size_t sizeInBytes, const int device) {
  void* data = nullptr;
  ASSERTION(device >= 0, device);
  activateDevice(device);
  CHECK_CUDA_ERROR(cudaMalloc(&data, sizeInBytes));
  ASSERTION(data);
  return data;
}

void*
tarch::accelerator::allocatePinnedMemory(const std::size_t sizeInBytes, const int device) {
  void* data = nullptr;
  ASSERTION(device >= 0, device);
  CHECK_CUDA_ERROR(cudaMallocHost(&data, sizeInBytes));
  ASSERTION(data);
  return data;
}

void
tarch::accelerator::freeDeviceMemory(void* const data, const int device) {
  ASSERTION(device >= 0, device);
  activateDevice(device);
  CHECK_CUDA_ERROR(cudaFree(data));
}

void
tarch::accelerator::freePinnedMemory(void* const data, const int device) {
  ASSERTION(device >= 0, device);
  CHECK_CUDA_ERROR(cudaFreeHost(data));
}

void
tarch::accelerator::copyToDeviceMemory(
  void* const       target,
  const void* const source,
  const std::size_t sizeInBytes,
  const int         device
) {
  ASSERTION(device >= 0, device);
  activateDevice(device);
  CHECK_CUDA_ERROR(
    cudaMemcpyAsync(target, source, sizeInBytes, cudaMemcpyHostToDevice, tarch::accelerator::getDeviceStream())
  );
  // Waits for the copy, because a copy from pinned host memory returns before the transfer ends and the caller could
  // overwrite its source.
  CHECK_CUDA_ERROR(cudaStreamSynchronize(tarch::accelerator::getDeviceStream()));
}

void
tarch::accelerator::copyToPinnedMemory(
  void* const                target,
  const void* const          source,
  const std::size_t          sizeInBytes,
  [[maybe_unused]] const int device
) {
  std::memcpy(target, source, sizeInBytes);
}

void
tarch::accelerator::copyFromDeviceMemory(
  const void* const source,
  void* const       target,
  const std::size_t sizeInBytes,
  const int         device
) {
  ASSERTION(device >= 0, device);
  activateDevice(device);
  CHECK_CUDA_ERROR(
    cudaMemcpyAsync(target, source, sizeInBytes, cudaMemcpyDeviceToHost, tarch::accelerator::getDeviceStream())
  );
  // Waits for the copy, because a copy into pinned host memory returns before the transfer ends and the caller could
  // read stale values.
  CHECK_CUDA_ERROR(cudaStreamSynchronize(tarch::accelerator::getDeviceStream()));
}

void
tarch::accelerator::copyFromPinnedMemory(
  const void* const          source,
  void* const                target,
  const std::size_t          sizeInBytes,
  [[maybe_unused]] const int device
) {
  std::memcpy(target, source, sizeInBytes);
}

void
tarch::accelerator::waitForDevice() {
  CHECK_CUDA_ERROR(cudaStreamSynchronize(tarch::accelerator::getDeviceStream()));
}

#endif // defined(PEANO_WITH_GPU_BACKEND_CUDA)
