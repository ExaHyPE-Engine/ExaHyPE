// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "tarch/accelerator/accelerator.h"

#if defined(PEANO_WITH_GPU_BACKEND_OMPT)

#include "tarch/Assertions.h"
#include "tarch/Termination.h"

#include <omp.h>

namespace {
  /**
   * Ends the program when omp_target_memcpy() returns the code of a failed copy.
   */
  void checkCopy(const int result, const std::size_t sizeInBytes, const int device) {
    if (result != 0) {
      tarch::terminateWithError(
        "The OpenMP runtime cannot copy " + std::to_string(sizeInBytes) + " bytes between the host and device "
        + std::to_string(device) + "."
      );
    }
  }
} // namespace

void*
tarch::accelerator::allocateDeviceMemory(std::size_t sizeInBytes, int device) {
  ASSERTION(device >= 0, device);
  void* data = omp_target_alloc(sizeInBytes, device);
  return data;
}

void*
tarch::accelerator::allocatePinnedMemory(std::size_t sizeInBytes, [[maybe_unused]] int device) {
  // The pinned host allocator llvm_omp_target_host_mem_alloc is an extension of the LLVM OpenMP runtime.
  void* data = omp_alloc(sizeInBytes, llvm_omp_target_host_mem_alloc);
  return data;
}

void
tarch::accelerator::freeDeviceMemory(void* data, int device) {
  ASSERTION(device >= 0, device);
  omp_target_free(data, device);
}

void
tarch::accelerator::freePinnedMemory(void* data, [[maybe_unused]] int device) {
  omp_free(data, llvm_omp_target_host_mem_alloc);
}

void
tarch::accelerator::copyToDeviceMemory(void* target, const void* source, std::size_t sizeInBytes, int device) {
  constexpr std::size_t TargetOffset = 0;
  constexpr std::size_t SourceOffset = 0;
  const int             hostDevice   = omp_get_initial_device();
  ASSERTION(device >= 0, device);
  checkCopy(
    omp_target_memcpy(target, source, sizeInBytes, TargetOffset, SourceOffset, device, hostDevice),
    sizeInBytes,
    device
  );
}

void
tarch::accelerator::copyToPinnedMemory(
  void*                target,
  const void*          source,
  std::size_t          sizeInBytes,
  [[maybe_unused]] int device
) {
  std::memcpy(target, source, sizeInBytes);
}

void
tarch::accelerator::copyFromDeviceMemory(const void* source, void* target, std::size_t sizeInBytes, int device) {
  constexpr std::size_t TargetOffset = 0;
  constexpr std::size_t SourceOffset = 0;
  const int             hostDevice   = omp_get_initial_device();
  ASSERTION(device >= 0, device);
  checkCopy(
    omp_target_memcpy(target, source, sizeInBytes, TargetOffset, SourceOffset, hostDevice, device),
    sizeInBytes,
    device
  );
}

void
tarch::accelerator::copyFromPinnedMemory(
  const void*          source,
  void*                target,
  std::size_t          sizeInBytes,
  [[maybe_unused]] int device
) {
  std::memcpy(target, source, sizeInBytes);
}

/**
 * Returns at once. A target region of this backend returns after its completion.
 */
void
tarch::accelerator::waitForDevice() {}

#endif // defined(PEANO_WITH_GPU_BACKEND_OMPT)
