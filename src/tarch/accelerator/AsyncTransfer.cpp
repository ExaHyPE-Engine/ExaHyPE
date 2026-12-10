// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "AsyncTransfer.h"

#if not defined(PEANO_WITH_GPU_BACKEND_CUDA) and not defined(PEANO_WITH_GPU_BACKEND_HIP)

#include "tarch/accelerator/accelerator.h"

tarch::accelerator::AsyncTransfer::~AsyncTransfer() = default;

void
tarch::accelerator::AsyncTransfer::copyFromDeviceAfterCompute(
  const void* const deviceSource,
  void* const       hostTarget,
  const std::size_t sizeInBytes,
  const int         device
) {
  tarch::accelerator::copyFromDeviceMemory(deviceSource, hostTarget, sizeInBytes, device);
}

bool
tarch::accelerator::AsyncTransfer::isCopyFromDeviceComplete() {
  return true;
}

void
tarch::accelerator::AsyncTransfer::copyToDevice(
  void* const       deviceTarget,
  const void* const hostSource,
  const std::size_t sizeInBytes,
  const int         device
) {
  tarch::accelerator::copyToDeviceMemory(deviceTarget, hostSource, sizeInBytes, device);
}

bool
tarch::accelerator::AsyncTransfer::isCopyToDeviceComplete() {
  return true;
}

void
tarch::accelerator::AsyncTransfer::makeComputeWaitForCopyToDevice() {}

void
tarch::accelerator::AsyncTransfer::waitForAll() {}

void
tarch::accelerator::AsyncTransfer::release() {}

void
tarch::accelerator::AsyncTransfer::ensureState([[maybe_unused]] const int device) {}

#endif
