// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "exahype/terms/AnalyticalSolution.h"

namespace exahype::terms {
  template <typename SolverType>
  concept HasMeasuredUnknowns = exahype::terms::HasAnalyticalSolution<SolverType> and requires {
    { SolverType::MeasuredUnknowns.size() } -> std::convertible_to<std::size_t>;
  };
} // namespace exahype::terms
