// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/la/Scalar.h"
#include "tarch/la/Vector.h"

TARGET_DECLARE
namespace tarch::la {
  template <int N>
  struct VectorCompare;
} // namespace tarch::la

template <int N>
struct tarch::la::VectorCompare {
public:
  INLINE_METHOD GPU_CALLABLE_METHOD VectorCompare(double accuracy = tarch::la::NUMERICAL_ZERO_DIFFERENCE);

  INLINE_METHOD GPU_CALLABLE_METHOD bool operator()(
    const tarch::la::Vector<N, double>& left,
    const tarch::la::Vector<N, double>& right
  ) const;

private:
  const double _accuracy;
};
TARGET_DECLARE_END

#include "tarch/la/VectorCompare.cpph"
