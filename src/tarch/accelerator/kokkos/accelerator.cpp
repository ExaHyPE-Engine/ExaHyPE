// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "tarch/accelerator/accelerator.h"

#if defined(PEANO_WITH_GPU_BACKEND_KOKKOS)

#include "tarch/Assertions.h"

#include <Kokkos_Core.hpp>

void*
tarch::accelerator::allocateDeviceMemory(const std::size_t sizeInBytes, [[maybe_unused]] const int device) {
  void* const data = Kokkos::kokkos_malloc<Kokkos::DefaultExecutionSpace::memory_space>(sizeInBytes);
  ASSERTION(data);
  return data;
}

void*
tarch::accelerator::allocatePinnedMemory(const std::size_t sizeInBytes, [[maybe_unused]] const int device) {
  void* const data = Kokkos::kokkos_malloc<Kokkos::SharedHostPinnedSpace>(sizeInBytes);
  ASSERTION(data);
  return data;
}

void
tarch::accelerator::freeDeviceMemory(void* const data, [[maybe_unused]] const int device) {
  Kokkos::kokkos_free<Kokkos::DefaultExecutionSpace::memory_space>(data);
}

void
tarch::accelerator::freePinnedMemory(void* const data, [[maybe_unused]] const int device) {
  Kokkos::kokkos_free<Kokkos::SharedHostPinnedSpace>(data);
}

void
tarch::accelerator::copyToDeviceMemory(
  void* const                target,
  const void* const          source,
  const std::size_t          sizeInBytes,
  [[maybe_unused]] const int device
) {
  using SourceView = Kokkos::View<const unsigned char*, Kokkos::HostSpace, Kokkos::MemoryTraits<Kokkos::Unmanaged>>;
  const SourceView sourceView(static_cast<const unsigned char*>(source), sizeInBytes);

  using TargetView =
    Kokkos::View<unsigned char*, Kokkos::DefaultExecutionSpace::memory_space, Kokkos::MemoryTraits<Kokkos::Unmanaged>>;
  const TargetView targetView(static_cast<unsigned char*>(target), sizeInBytes);

  Kokkos::deep_copy(targetView, sourceView);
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
  const void* const          source,
  void* const                target,
  const std::size_t          sizeInBytes,
  [[maybe_unused]] const int device
) {
  using SourceView = Kokkos::View<
    const unsigned char*,
    Kokkos::DefaultExecutionSpace::memory_space,
    Kokkos::MemoryTraits<Kokkos::Unmanaged>
  >;
  const SourceView sourceView(static_cast<const unsigned char*>(source), sizeInBytes);

  using TargetView = Kokkos::View<unsigned char*, Kokkos::HostSpace, Kokkos::MemoryTraits<Kokkos::Unmanaged>>;
  const TargetView targetView(static_cast<unsigned char*>(target), sizeInBytes);

  Kokkos::deep_copy(targetView, sourceView);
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
 * Blocks until every Kokkos execution space has completed its work.
 */
void
tarch::accelerator::waitForDevice() {
  Kokkos::fence();
}

#endif // defined(PEANO_WITH_GPU_BACKEND_KOKKOS)
