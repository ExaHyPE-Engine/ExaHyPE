// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/la/Vector.h"

namespace exahype::terms {
  template <typename SolverType>
  concept HasCellPredicate = requires(
    const tarch::la::Vector<DIMENSIONS, double>&  x,
    const tarch::la::Vector<DIMENSIONS, double>&  h,
    const typename SolverType::RuntimeParameters& parameters
  ) {
    { SolverType::ownsCell(x, h, parameters) } -> std::same_as<bool>;
  };
} // namespace exahype::terms
