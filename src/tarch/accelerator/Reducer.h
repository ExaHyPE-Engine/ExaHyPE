// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/accelerator/accelerator.h"

namespace tarch::accelerator {
  template <typename T>
  struct Max final {
    using ValueType = T;
    T& target;

    static GPU_CALLABLE_METHOD constexpr T identity() { return std::numeric_limits<T>::lowest(); }
    static GPU_CALLABLE_METHOD constexpr T combine(const T left, const T right) { return right > left ? right : left; }
  };

  template <typename T>
  struct Min final {
    using ValueType = T;
    T& target;

    static GPU_CALLABLE_METHOD constexpr T identity() { return std::numeric_limits<T>::max(); }
    static GPU_CALLABLE_METHOD constexpr T combine(const T left, const T right) { return right < left ? right : left; }
  };

  template <typename T>
  struct Sum final {
    using ValueType = T;
    T& target;

    static GPU_CALLABLE_METHOD constexpr T identity() { return T{0}; }
    static GPU_CALLABLE_METHOD constexpr T combine(const T left, const T right) { return left + right; }
  };

  /**
   * Requires an operation that is independent of the order, because each backend merges the partial values differently.
   */
  template <typename Op>
  struct Custom final {
    using ValueType = typename Op::ValueType;
    ValueType& target;

    static GPU_CALLABLE_METHOD constexpr ValueType identity() { return Op::identity(); }

    static GPU_CALLABLE_METHOD constexpr ValueType combine(const ValueType left, const ValueType right) {
      return Op::combine(left, right);
    }
  };
} // namespace tarch::accelerator
