// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "tarch/accelerator/accelerator.h"

#if defined(PEANO_WITH_GPU_BACKEND_OMPT)

#include "tarch/Assertions.h"

#include <omp.h>

void*
tarch::accelerator::allocateDeviceMemory(const std::size_t sizeInBytes, const int device) {
  ASSERTION(device >= 0, device);
  void* const data = omp_target_alloc(sizeInBytes, device);
  ASSERTION(data);
  return data;
}

void*
tarch::accelerator::allocatePinnedMemory(const std::size_t sizeInBytes, [[maybe_unused]] const int device) {
  void* const data = omp_alloc(sizeInBytes, llvm_omp_target_host_mem_alloc);
  ASSERTION(data);
  return data;
}

void
tarch::accelerator::freeDeviceMemory(void* const data, const int device) {
  ASSERTION(device >= 0, device);
  omp_target_free(data, device);
}

void
tarch::accelerator::freePinnedMemory(void* const data, [[maybe_unused]] const int device) {
  omp_free(data, llvm_omp_target_host_mem_alloc);
}

void
tarch::accelerator::copyToDeviceMemory(
  void* const       target,
  const void* const source,
  const std::size_t sizeInBytes,
  const int         device
) {
  constexpr std::size_t TargetOffset = 0;
  constexpr std::size_t SourceOffset = 0;
  const int             hostDevice   = omp_get_initial_device();
  ASSERTION(device >= 0, device);
  omp_target_memcpy(target, source, sizeInBytes, TargetOffset, SourceOffset, device, hostDevice);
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
  constexpr std::size_t TargetOffset = 0;
  constexpr std::size_t SourceOffset = 0;
  const int             hostDevice   = omp_get_initial_device();
  ASSERTION(device >= 0, device);
  omp_target_memcpy(target, source, sizeInBytes, TargetOffset, SourceOffset, hostDevice, device);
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
tarch::accelerator::waitForDevice() {}

#endif // defined(PEANO_WITH_GPU_BACKEND_OMPT)
