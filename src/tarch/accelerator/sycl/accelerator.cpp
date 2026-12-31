// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "tarch/accelerator/accelerator.h"

#if defined(PEANO_WITH_GPU_BACKEND_SYCL)

#include "tarch/Assertions.h"
#include "tarch/accelerator/sycl/Device.h"

#include <sycl/sycl.hpp>

void*
tarch::accelerator::allocateDeviceMemory(const std::size_t sizeInBytes, const int device) {
  ASSERTION(device >= 0, device);
  sycl::queue& queue = *static_cast<sycl::queue*>(tarch::accelerator::getSYCLQueue(device));
  void* const  data  = sycl::malloc_device(sizeInBytes, queue);
  ASSERTION(data);
  return data;
}

void*
tarch::accelerator::allocatePinnedMemory(const std::size_t sizeInBytes, const int device) {
  ASSERTION(device >= 0, device);
  sycl::queue& queue = *static_cast<sycl::queue*>(tarch::accelerator::getSYCLQueue(device));
  void* const  data  = sycl::malloc_host(sizeInBytes, queue);
  ASSERTION(data);
  return data;
}

void
tarch::accelerator::freeDeviceMemory(void* const data, const int device) {
  ASSERTION(device >= 0, device);
  sycl::queue& queue = *static_cast<sycl::queue*>(tarch::accelerator::getSYCLQueue(device));
  sycl::free(data, queue);
}

void
tarch::accelerator::freePinnedMemory(void* const data, const int device) {
  tarch::accelerator::freeDeviceMemory(data, device);
}

void
tarch::accelerator::copyToDeviceMemory(
  void* const       target,
  const void* const source,
  const std::size_t sizeInBytes,
  const int         device
) {
  ASSERTION(device >= 0, device);
  sycl::queue& queue = *static_cast<sycl::queue*>(tarch::accelerator::getSYCLQueue(device));
  queue.memcpy(target, source, sizeInBytes).wait();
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
  sycl::queue& queue = *static_cast<sycl::queue*>(tarch::accelerator::getSYCLQueue(device));
  queue.memcpy(target, source, sizeInBytes).wait();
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

/**
 * Blocks until the queue of the current device has completed its work.
 */
void
tarch::accelerator::waitForDevice() {
  sycl::queue& queue =
    *static_cast<sycl::queue*>(tarch::accelerator::getSYCLQueue(tarch::accelerator::getCurrentDevice()));
  queue.wait();
}

#endif // defined(PEANO_WITH_GPU_BACKEND_SYCL)
