// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/la/Vector.h"

namespace exahype::terms {
  template <typename SolverType, typename Precision>
  concept HasMaxEigenvalue = requires(
    const Precision* const                        Q,
    const tarch::la::Vector<DIMENSIONS, double>&  x,
    const tarch::la::Vector<DIMENSIONS, double>&  h,
    const double                                  t,
    const double                                  dt,
    const int                                     normal,
    const typename SolverType::RuntimeParameters& parameters
  ) {
    { SolverType::maxEigenvalue(Q, x, h, t, dt, normal, parameters) } -> std::same_as<double>;
  };
} // namespace exahype::terms
