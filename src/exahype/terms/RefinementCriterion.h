// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "exahype/RefinementCommand.h"
#include "tarch/la/Vector.h"

namespace exahype::terms {
  template <typename SolverType, typename Precision>
  concept HasRefinementCriterion = requires(
    const Precision* const                        Q,
    const tarch::la::Vector<DIMENSIONS, double>&  x,
    const tarch::la::Vector<DIMENSIONS, double>&  h,
    const double                                  t,
    const typename SolverType::RuntimeParameters& parameters
  ) {
    { SolverType::refinementCriterion(Q, x, h, t, parameters) } -> std::same_as<exahype::RefinementCommand>;
  };
} // namespace exahype::terms
