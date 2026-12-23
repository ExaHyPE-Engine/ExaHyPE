// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/accelerator/accelerator.h"
#include "tarch/la/Vector.h"

namespace applications::exaskred::riemann {
  template <
    class Shortcuts,
    int BathymetryIndex,
    int NumberOfUnknowns,
    int NumberOfAuxiliaryVariables,
    int Order,
    typename T,
    typename MaxEigenvalue,
    typename InterfaceGravity
  >
  INLINE_METHOD GPU_CALLABLE_METHOD double wellBalancedRusanov(
    const T* const NOALIAS                       QL,
    const T* const NOALIAS                       QR,
    const tarch::la::Vector<DIMENSIONS, double>& x,
    const tarch::la::Vector<DIMENSIONS, double>& h,
    const double                                 t,
    const double                                 dt,
    const int                                    normal,
    MaxEigenvalue&&                              maxEigenvalue,
    InterfaceGravity&&                           interfaceGravity,
    T* const NOALIAS                             FL,
    T* const NOALIAS                             FR
  );
} // namespace applications::exaskred::riemann

#include "WellBalancedRusanov.cpph"
