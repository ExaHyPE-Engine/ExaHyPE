// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/la/Vector.h"

namespace exahype::terms {
  template <typename SolverType, typename Precision>
  concept HasBoundaryConditions = requires(
    const Precision* const                        inside,
    Precision* const                              outside,
    const tarch::la::Vector<DIMENSIONS, double>&  x,
    const tarch::la::Vector<DIMENSIONS, double>&  h,
    const double                                  t,
    const int                                     normal,
    const typename SolverType::RuntimeParameters& parameters
  ) {
    { SolverType::boundaryConditions(inside, outside, x, h, t, normal, parameters) } -> std::same_as<void>;
  };

  template <typename SolverType>
  concept IsPeriodicAlongEveryAxis = static_cast<bool>(
    SolverType::PeriodicBoundaries[0] and SolverType::PeriodicBoundaries[1]
    and SolverType::PeriodicBoundaries[DIMENSIONS - 1]
  );

  template <typename SolverType, typename Precision>
  concept HasBoundaryConditionsWhereNeeded = exahype::terms::HasBoundaryConditions<SolverType, Precision>
    or exahype::terms::IsPeriodicAlongEveryAxis<SolverType>;
} // namespace exahype::terms
