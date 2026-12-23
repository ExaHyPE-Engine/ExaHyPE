// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

namespace exahype::terms {
  template <typename SolverType, int NumberOfPointSources>
  concept HasPointSourceLocations = requires(
    double                                        location[NumberOfPointSources][DIMENSIONS],
    const typename SolverType::RuntimeParameters& parameters
  ) {
    { SolverType::initPointSourceLocations(location, parameters) } -> std::same_as<void>;
  };
} // namespace exahype::terms
