// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/accelerator/CompileTarget.h"
#include "tarch/accelerator/Device.h"
#include "tarch/accelerator/MemoryLocation.h"

#if defined(PEANO_WITH_GPU_BACKEND_KOKKOS)
#include "tarch/accelerator/kokkos/Abort.h"
#elif defined(PEANO_WITH_GPU_BACKEND_CUDA)
#include "tarch/accelerator/cuda/Abort.h"
#elif defined(PEANO_WITH_GPU_BACKEND_HIP)
#include "tarch/accelerator/hip/Abort.h"
#elif defined(PEANO_WITH_GPU_BACKEND_SYCL)
#include "tarch/accelerator/sycl/Abort.h"
#elif defined(PEANO_WITH_GPU_BACKEND_OMPT)
#include "tarch/accelerator/ompt/Abort.h"
#endif

/**
 * @namespace tarch::accelerator
 *
 * Contains the interface to the host and the GPU backends with memory pools, buffers and parallel
 * loops.
 */
namespace tarch::accelerator {
#if not defined(PEANO_WITH_GPU_BACKEND_KOKKOS) and not defined(PEANO_WITH_GPU_BACKEND_CUDA) \
  and not defined(PEANO_WITH_GPU_BACKEND_HIP) and not defined(PEANO_WITH_GPU_BACKEND_SYCL) \
  and not defined(PEANO_WITH_GPU_BACKEND_OMPT)
  TARGET_DECLARE
  inline GPU_CALLABLE_METHOD void abort(const char* message) {
    std::fputs(message, stderr);
    std::fflush(stderr);
    std::_Exit(EXIT_FAILURE);
  }
  TARGET_DECLARE_END
#endif

  void* allocateHeapMemory(std::size_t sizeInBytes);
  void* allocateDeviceMemory(std::size_t sizeInBytes, int device);
  void* allocatePinnedMemory(std::size_t sizeInBytes, int device);
  void* allocateRawData(std::size_t sizeInBytes, tarch::MemoryLocation location, int device);
  void freeHeapMemory(void* data);
  void freeDeviceMemory(void* data, int device);
  void freePinnedMemory(void* data, int device);
  void freeRawData(void* data, tarch::MemoryLocation location, int device);
  void copyToHeapMemory(void* target, const void* source, std::size_t sizeInBytes);
  void copyToDeviceMemory(void* target, const void* source, std::size_t sizeInBytes, int device);
  void copyToPinnedMemory(void* target, const void* source, std::size_t sizeInBytes, int device);
  void copyTo(void* target, const void* source, std::size_t sizeInBytes, tarch::MemoryLocation location, int device);
  void copyFromHeapMemory(const void* source, void* target, std::size_t sizeInBytes);
  void copyFromDeviceMemory(const void* source, void* target, std::size_t sizeInBytes, int device);
  void copyFromPinnedMemory(const void* source, void* target, std::size_t sizeInBytes, int device);
  void copyFrom(const void* source, void* target, std::size_t sizeInBytes, tarch::MemoryLocation location, int device);

  void setCurrentDevice(int device);
  int getCurrentDevice();
  void waitForDevice();

  void* lockReductionScratch(std::size_t sizeInBytes);
  void* getReductionStaging(std::size_t sizeInBytes);
  void unlockReductionScratch();
  void releaseReductionScratch();

  inline constexpr int    MaximumHostTasksPerThread = 64;
  inline constexpr double MinimumSecondsPerHostTask = 50e-6;

  int getNumberOfHostTasks(int numberOfItems, int numberOfThreads, double secondsPerItem);
  void reportMissingTaskloopSupportOnce();
} // namespace tarch::accelerator

namespace tarch {
  template <class T>
  T* allocateMemory(
    std::size_t           count,
    tarch::MemoryLocation location,
    int                   device = tarch::accelerator::getCurrentDevice()
  ) {
    return reinterpret_cast<T*>(tarch::accelerator::allocateRawData(count * sizeof(T), location, device));
  }

  void freeMemory(void* memoryPtr, tarch::MemoryLocation location, int device = tarch::accelerator::getCurrentDevice());

  template <class To, class From>
  void copyTo(
    To*                   to,
    const From*           from,
    std::size_t           count,
    tarch::MemoryLocation location,
    int                   device = tarch::accelerator::getCurrentDevice()
  ) {
    static_assert(sizeof(To) == sizeof(From), "Expected source and target values of equal size");
    tarch::accelerator::copyTo(to, from, count * sizeof(To), location, device);
  }

  template <class From, class To>
  void copyFrom(
    const From*           from,
    To*                   to,
    std::size_t           count,
    tarch::MemoryLocation location,
    int                   device = tarch::accelerator::getCurrentDevice()
  ) {
    static_assert(sizeof(From) == sizeof(To), "Expected source and target values of equal size");
    tarch::accelerator::copyFrom(from, to, count * sizeof(From), location, device);
  }
} // namespace tarch
