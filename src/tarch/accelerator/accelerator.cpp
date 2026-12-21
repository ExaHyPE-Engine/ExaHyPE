// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "accelerator.h"

#include "tarch/Assertions.h"
#include "tarch/accelerator/MemoryBlocks.h"
#include "tarch/instrumentation/Debug.h"
#include "tarch/instrumentation/Warning.h"

namespace {
  std::atomic<bool> loggedMissingTaskloopSupport{false};

  /**
   * GrowingAllocation owns a memory block that grows when a request exceeds its capacity. The
   * block lives until releaseReductionScratch(). The lock of lockReductionScratch() covers both
   * blocks.
   */
  struct GrowingAllocation final {
    tarch::MemoryLocation location{tarch::MemoryLocation::Device};
    void*                 data{nullptr};
    std::size_t           capacity{0};
    int                   device{tarch::accelerator::Device::DefaultDevice};
  };

  GrowingAllocation reductionScratch{tarch::MemoryLocation::Device};
  GrowingAllocation reductionStaging{tarch::MemoryLocation::Pinned};
  std::atomic<bool> reductionScratchLocked{false};

  void release(GrowingAllocation& allocation) {
    if (allocation.data != nullptr) {
      tarch::freeMemory(allocation.data, allocation.location, allocation.device);
    }
    allocation.data     = nullptr;
    allocation.capacity = 0;
  }

  /**
   * Returns the address of the block with at least sizeInBytes bytes on the current device. A
   * larger request or another current device frees the old block and allocates a new one. The old
   * address is then invalid.
   */
  void* grow(GrowingAllocation& allocation, const std::size_t sizeInBytes) {
    ASSERTION(sizeInBytes > 0, sizeInBytes);
    const int device = tarch::accelerator::getCurrentDevice();
    if (sizeInBytes > allocation.capacity or device != allocation.device) {
      release(allocation);
      allocation.device   = device;
      allocation.data     = tarch::allocateMemory<char>(sizeInBytes, allocation.location, device);
      allocation.capacity = sizeInBytes;
    }
    return allocation.data;
  }
} // namespace

/**
 * Returns device memory of at least sizeInBytes bytes for the partial values of a reduction and
 * locks it until unlockReductionScratch(). One reduction at a time owns the lock. The memory lives
 * until releaseReductionScratch().
 */
void*
tarch::accelerator::lockReductionScratch(const std::size_t sizeInBytes) {
  [[maybe_unused]] const bool wasLocked = reductionScratchLocked.exchange(true, std::memory_order_acquire);
  ASSERTION(not wasLocked, sizeInBytes);
  return grow(reductionScratch, sizeInBytes);
}

/**
 * Returns pinned host memory of at least sizeInBytes bytes that receives the partial values of the
 * reduction that owns the lock.
 */
void*
tarch::accelerator::getReductionStaging(const std::size_t sizeInBytes) {
  ASSERTION(reductionScratchLocked.load(std::memory_order_relaxed), sizeInBytes);
  return grow(reductionStaging, sizeInBytes);
}

/**
 * Releases the lock of lockReductionScratch() once the reduction has read its partial values.
 */
void
tarch::accelerator::unlockReductionScratch() {
  [[maybe_unused]] const bool wasLocked = reductionScratchLocked.exchange(false, std::memory_order_release);
  ASSERTION(wasLocked);
}

/**
 * Frees the memory of both reduction buffers. The device shutdown calls this before it destroys
 * the device context and after the last reduction releases the lock.
 */
void
tarch::accelerator::releaseReductionScratch() {
  ASSERTION(not reductionScratchLocked.load(std::memory_order_relaxed));
  release(reductionScratch);
  release(reductionStaging);
}

/**
 * Returns the number of tasks that split a host loop over numberOfItems items of secondsPerItem
 * seconds each into tasks of MinimumSecondsPerHostTask seconds. The number lies between one task
 * per thread and MaximumHostTasksPerThread tasks per thread. It exceeds numberOfItems only for an
 * empty loop.
 */
int
tarch::accelerator::getNumberOfHostTasks(
  const int    numberOfItems,
  const int    numberOfThreads,
  const double secondsPerItem
) {
  ASSERTION(numberOfItems >= 0, numberOfItems);
  ASSERTION(numberOfThreads > 0, numberOfThreads);
  ASSERTION(std::isfinite(secondsPerItem) and secondsPerItem >= 0.0, secondsPerItem);
  const int fewestTasks = std::max(1, std::min(numberOfItems, numberOfThreads));
  const int mostTasks =
    std::max(1, std::min(numberOfItems, tarch::accelerator::MaximumHostTasksPerThread * numberOfThreads));
  const double tasksOfMinimumWork = std::min(
    numberOfItems * secondsPerItem / tarch::accelerator::MinimumSecondsPerHostTask,
    static_cast<double>(mostTasks)
  );
  return std::clamp(static_cast<int>(std::lround(tasksOfMinimumWork)), fewestTasks, mostTasks);
}

void
tarch::accelerator::reportMissingTaskloopSupportOnce() {
  if (not loggedMissingTaskloopSupport.exchange(true, std::memory_order_relaxed)) {
    LOG_WARNING("The compiler does not support OpenMP taskloops. The parallel loops run slower.");
  }
}

void*
tarch::accelerator::allocateHeapMemory(const std::size_t sizeInBytes) {
  return ::operator new(sizeInBytes, std::align_val_t(PEANO_WITH_ALIGNMENT));
}

void
tarch::accelerator::freeHeapMemory(void* const data) {
  ::operator delete(data, std::align_val_t(PEANO_WITH_ALIGNMENT));
}

void
tarch::accelerator::copyToHeapMemory(void* const target, const void* const source, const std::size_t sizeInBytes) {
  std::memcpy(target, source, sizeInBytes);
}

void
tarch::accelerator::copyFromHeapMemory(const void* const source, void* const target, const std::size_t sizeInBytes) {
  std::memcpy(target, source, sizeInBytes);
}

void
tarch::freeMemory(void* const memoryPtr, const tarch::MemoryLocation location, const int device) {
  tarch::accelerator::freeRawData(memoryPtr, location, device);
}

void*
tarch::accelerator::allocateRawData(
  const std::size_t           sizeInBytes,
  const tarch::MemoryLocation location,
  const int                   device
) {
  ASSERTION(sizeInBytes > 0, sizeInBytes, tarch::toString(location));

  void* data = nullptr;
  switch (location) {
  case tarch::MemoryLocation::Heap:
    data = tarch::accelerator::allocateHeapMemory(sizeInBytes);
    break;
  case tarch::MemoryLocation::Pinned:
    data = tarch::accelerator::allocatePinnedMemory(sizeInBytes, device);
    break;
  case tarch::MemoryLocation::Device:
    data = tarch::accelerator::allocateDeviceMemory(sizeInBytes, device);
    break;
  }
  ASSERTION(data);

  tarch::accelerator::MemoryBlocks::getInstance().bookmarkMemoryBlock(data, sizeInBytes);
  return data;
}

void
tarch::accelerator::freeRawData(void* const data, const tarch::MemoryLocation location, const int device) {
  if (data == nullptr) {
    return;
  }

  tarch::accelerator::MemoryBlocks::getInstance().removeMemoryBlock(data);

  switch (location) {
  case tarch::MemoryLocation::Heap:
    tarch::accelerator::freeHeapMemory(data);
    break;
  case tarch::MemoryLocation::Pinned:
    tarch::accelerator::freePinnedMemory(data, device);
    break;
  case tarch::MemoryLocation::Device:
    tarch::accelerator::freeDeviceMemory(data, device);
    break;
  }
}

void
tarch::accelerator::copyTo(
  void* const                 target,
  const void* const           source,
  const std::size_t           sizeInBytes,
  const tarch::MemoryLocation location,
  const int                   device
) {
  ASSERTION(target, sizeInBytes, tarch::toString(location));
  ASSERTION(source, sizeInBytes, tarch::toString(location));
  ASSERTION(sizeInBytes > 0, sizeInBytes, tarch::toString(location));

  switch (location) {
  case tarch::MemoryLocation::Heap:
    LOG_DEBUG("Copy " << sizeInBytes << " bytes from host to host");
    tarch::accelerator::copyToHeapMemory(target, source, sizeInBytes);
    break;
  case tarch::MemoryLocation::Device:
    LOG_DEBUG("Copy " << sizeInBytes << " bytes from host to device");
    tarch::accelerator::copyToDeviceMemory(target, source, sizeInBytes, device);
    break;
  case tarch::MemoryLocation::Pinned:
    LOG_DEBUG("Copy " << sizeInBytes << " bytes from host to pinned host memory");
    tarch::accelerator::copyToPinnedMemory(target, source, sizeInBytes, device);
    break;
  }
}

void
tarch::accelerator::copyFrom(
  const void* const           source,
  void* const                 target,
  const std::size_t           sizeInBytes,
  const tarch::MemoryLocation location,
  const int                   device
) {
  ASSERTION(target, sizeInBytes, tarch::toString(location));
  ASSERTION(source, sizeInBytes, tarch::toString(location));
  ASSERTION(sizeInBytes > 0, sizeInBytes, tarch::toString(location));

  switch (location) {
  case tarch::MemoryLocation::Heap:
    LOG_DEBUG("Copy " << sizeInBytes << " bytes from host to host");
    tarch::accelerator::copyFromHeapMemory(source, target, sizeInBytes);
    break;
  case tarch::MemoryLocation::Device:
    LOG_DEBUG("Copy " << sizeInBytes << " bytes from device to host");
    tarch::accelerator::copyFromDeviceMemory(source, target, sizeInBytes, device);
    break;
  case tarch::MemoryLocation::Pinned:
    LOG_DEBUG("Copy " << sizeInBytes << " bytes from pinned host memory to host");
    tarch::accelerator::copyFromPinnedMemory(source, target, sizeInBytes, device);
    break;
  }
}

namespace {
  int currentDevice = tarch::accelerator::Device::DefaultDevice;
} // namespace

/**
 * Sets the device of every kernel launch and of every allocation without an explicit device, for
 * all host threads. tarch::init() sets the device of the rank before the first allocation.
 */
void
tarch::accelerator::setCurrentDevice(const int device) {
  ASSERTION(device >= 0, device);
  currentDevice = device;
}

int
tarch::accelerator::getCurrentDevice() {
  return currentDevice;
}

#if not defined(PEANO_WITH_GPU_BACKEND)
void*
tarch::accelerator::allocateDeviceMemory(const std::size_t sizeInBytes, [[maybe_unused]] const int device) {
  return tarch::accelerator::allocateHeapMemory(sizeInBytes);
}

void*
tarch::accelerator::allocatePinnedMemory(const std::size_t sizeInBytes, [[maybe_unused]] const int device) {
  return tarch::accelerator::allocateHeapMemory(sizeInBytes);
}

void
tarch::accelerator::freeDeviceMemory(void* const data, [[maybe_unused]] const int device) {
  tarch::accelerator::freeHeapMemory(data);
}

void
tarch::accelerator::freePinnedMemory(void* const data, [[maybe_unused]] const int device) {
  tarch::accelerator::freeHeapMemory(data);
}

void
tarch::accelerator::copyToDeviceMemory(
  void* const                target,
  const void* const          source,
  const std::size_t          sizeInBytes,
  [[maybe_unused]] const int device
) {
  tarch::accelerator::copyToHeapMemory(target, source, sizeInBytes);
}

void
tarch::accelerator::copyToPinnedMemory(
  void* const                target,
  const void* const          source,
  const std::size_t          sizeInBytes,
  [[maybe_unused]] const int device
) {
  tarch::accelerator::copyToHeapMemory(target, source, sizeInBytes);
}

void
tarch::accelerator::copyFromDeviceMemory(
  const void* const          source,
  void* const                target,
  const std::size_t          sizeInBytes,
  [[maybe_unused]] const int device
) {
  tarch::accelerator::copyFromHeapMemory(source, target, sizeInBytes);
}

void
tarch::accelerator::copyFromPinnedMemory(
  const void* const          source,
  void* const                target,
  const std::size_t          sizeInBytes,
  [[maybe_unused]] const int device
) {
  tarch::accelerator::copyFromHeapMemory(source, target, sizeInBytes);
}

void
tarch::accelerator::waitForDevice() {}

#endif // PEANO_WITH_GPU_BACKEND
