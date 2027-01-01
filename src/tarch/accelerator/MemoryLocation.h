// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/CompilerSpecificSettings.h"

namespace tarch {
  enum class MemoryLocation { Heap, Device, Pinned };

  struct AllocatedBytes;

  std::string toString(tarch::MemoryLocation value);

  [[nodiscard]] INLINE_METHOD constexpr bool isGPUMemory(tarch::MemoryLocation location);

  INLINE_METHOD constexpr tarch::AllocatedBytes operator+(
    const tarch::AllocatedBytes& left,
    const tarch::AllocatedBytes& right
  );
} // namespace tarch

struct tarch::AllocatedBytes final {
  std::size_t host{0};
  std::size_t device{0};

  [[nodiscard]] static INLINE_METHOD constexpr AllocatedBytes in(tarch::MemoryLocation location, std::size_t bytes);
  [[nodiscard]] static INLINE_METHOD constexpr AllocatedBytes onHost(std::size_t bytes);
  [[nodiscard]] INLINE_METHOD constexpr std::size_t getTotal() const;
  INLINE_METHOD constexpr AllocatedBytes& operator+=(const AllocatedBytes& other);
};

#include "tarch/accelerator/MemoryLocation.cpph"
