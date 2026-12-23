// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/la/Vector.h"

namespace exahype::terms {
  /**
   * flux() overwrites every entry of F with the flux along normal.
   */
  template <typename SolverType, typename Precision>
  concept HasDiffusiveFlux = requires(
    const Precision* const                        Q,
    const Precision* const                        gradient[DIMENSIONS],
    const tarch::la::Vector<DIMENSIONS, double>&  x,
    const tarch::la::Vector<DIMENSIONS, double>&  h,
    const double                                  t,
    const double                                  dt,
    const int                                     normal,
    Precision* const                              F,
    const typename SolverType::RuntimeParameters& parameters
  ) {
    { SolverType::flux(Q, gradient, x, h, t, dt, normal, F, parameters) } -> std::same_as<void>;
  };
} // namespace exahype::terms
