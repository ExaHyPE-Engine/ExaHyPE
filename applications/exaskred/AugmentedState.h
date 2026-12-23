// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/accelerator/accelerator.h"
#include "tarch/la/Vector.h"

namespace applications::exaskred::riemann {
  template <class Shortcuts, int BathymetryIndex, bool BathymetryIsUnknown, class T>
  INLINE_METHOD GPU_CALLABLE_METHOD T augmentedState(
    const T* const NOALIAS                       QL,
    const T* const NOALIAS                       QR,
    const tarch::la::Vector<DIMENSIONS, double>& x,
    const tarch::la::Vector<DIMENSIONS, double>& h,
    const double                                 t,
    const double                                 dt,
    const int                                    normal,
    const double                                 gravity,
    const double                                 minimumWaterHeight,
    T* const NOALIAS                             FL,
    T* const NOALIAS                             FR
  );
} // namespace applications::exaskred::riemann

#include "AugmentedState.cpph"
