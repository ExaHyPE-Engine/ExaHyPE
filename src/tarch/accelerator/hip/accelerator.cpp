// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "tarch/accelerator/accelerator.h"

#if defined(PEANO_WITH_GPU_BACKEND_HIP)

#include "tarch/Assertions.h"
#include "tarch/accelerator/hip/Device.h"

namespace {
  void activateDevice(const int device) {
    int currentDevice = -1;
    CHECK_HIP_ERROR(hipGetDevice(&currentDevice));
    if (currentDevice != device) {
      CHECK_HIP_ERROR(hipSetDevice(device));
    }
  }
} // namespace

void*
tarch::accelerator::allocateDeviceMemory(const std::size_t sizeInBytes, const int device) {
  void* data = nullptr;
  ASSERTION(device >= 0, device);
  activateDevice(device);
  CHECK_HIP_ERROR(hipMalloc(&data, sizeInBytes));
  ASSERTION(data);
  return data;
}

void*
tarch::accelerator::allocatePinnedMemory(const std::size_t sizeInBytes, const int device) {
  void* data = nullptr;
  ASSERTION(device >= 0, device);
  CHECK_HIP_ERROR(hipHostMalloc(&data, sizeInBytes));
  ASSERTION(data);
  return data;
}

void
tarch::accelerator::freeDeviceMemory(void* const data, const int device) {
  ASSERTION(device >= 0, device);
  activateDevice(device);
  CHECK_HIP_ERROR(hipFree(data));
}

void
tarch::accelerator::freePinnedMemory(void* const data, const int device) {
  ASSERTION(device >= 0, device);
  CHECK_HIP_ERROR(hipHostFree(data));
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
  CHECK_HIP_ERROR(
    hipMemcpyAsync(target, source, sizeInBytes, hipMemcpyHostToDevice, tarch::accelerator::getDeviceStream())
  );
  // Waits for the copy, because a copy from pinned host memory returns before the transfer ends and the caller could
  // overwrite its source.
  CHECK_HIP_ERROR(hipStreamSynchronize(tarch::accelerator::getDeviceStream()));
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
  CHECK_HIP_ERROR(
    hipMemcpyAsync(target, source, sizeInBytes, hipMemcpyDeviceToHost, tarch::accelerator::getDeviceStream())
  );
  // Waits for the copy, because a copy into pinned host memory returns before the transfer ends and the caller could
  // read stale values.
  CHECK_HIP_ERROR(hipStreamSynchronize(tarch::accelerator::getDeviceStream()));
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
  CHECK_HIP_ERROR(hipStreamSynchronize(tarch::accelerator::getDeviceStream()));
}

#endif // defined(PEANO_WITH_GPU_BACKEND_HIP)
