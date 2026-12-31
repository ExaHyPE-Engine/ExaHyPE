// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/la/Scalar.h"
#include "tarch/la/Vector.h"

TARGET_DECLARE
namespace tarch::la {
  template <int Size>
  class VectorCompare;
} // namespace tarch::la

template <int Size>
class tarch::la::VectorCompare final {
public:
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr VectorCompare(double tolerance = tarch::la::NUMERICAL_ZERO_DIFFERENCE);

  INLINE_METHOD GPU_CALLABLE_METHOD constexpr bool operator()(
    const tarch::la::Vector<Size, double>& lhs,
    const tarch::la::Vector<Size, double>& rhs
  ) const;

private:
  const double _tolerance;
};
TARGET_DECLARE_END

#include "tarch/la/VectorCompare.cpph"
