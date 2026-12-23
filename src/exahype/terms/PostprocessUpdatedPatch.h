// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/la/Vector.h"

namespace exahype::terms {
  template <typename SolverType, typename Precision>
  concept HasPostprocessUpdatedPatch = requires(
    Precision* const                              Q,
    const tarch::la::Vector<DIMENSIONS, double>&  x,
    const tarch::la::Vector<DIMENSIONS, double>&  h,
    const double                                  t,
    const double                                  dt,
    const typename SolverType::RuntimeParameters& parameters
  ) {
    { SolverType::postprocessUpdatedPatch(Q, x, h, t, dt, parameters) } -> std::same_as<void>;
  };
} // namespace exahype::terms
