// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"

namespace tarch {
  template <typename Element>
  struct Span;
} // namespace tarch

template <typename Element>
struct tarch::Span final {
  Element* data{nullptr};
  int      size{0};

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr Element& operator[](int index) const noexcept;
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr Element* begin() const noexcept;
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr Element* end() const noexcept;
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr bool isEmpty() const noexcept;
};

#include "tarch/Span.cpph"
