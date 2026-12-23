// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/la/Vector.h"

namespace exahype::terms {
  template <typename SolverType, typename Precision>
  concept HasDiffusiveSourceTerm = requires(
    const Precision* const                        Q,
    const Precision* const                        deltaQ,
    const tarch::la::Vector<DIMENSIONS, double>&  x,
    const tarch::la::Vector<DIMENSIONS, double>&  h,
    const double                                  t,
    const double                                  dt,
    Precision* const                              S,
    const typename SolverType::RuntimeParameters& parameters
  ) {
    { SolverType::diffusiveSourceTerm(Q, deltaQ, x, h, t, dt, S, parameters) } -> std::same_as<void>;
  };
} // namespace exahype::terms
