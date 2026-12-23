// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/la/Vector.h"

namespace exahype::terms {
  template <typename SolverType>
  concept HasAnalyticalSolution = requires(
    const tarch::la::Vector<DIMENSIONS, double>&  x,
    const double                                  t,
    const double                                  dt,
    const double* const                           Q,
    double* const                                 solution,
    const typename SolverType::RuntimeParameters& parameters
  ) {
    { SolverType::analyticalSolution(x, t, dt, Q, solution, parameters) } -> std::same_as<void>;
  };
} // namespace exahype::terms
