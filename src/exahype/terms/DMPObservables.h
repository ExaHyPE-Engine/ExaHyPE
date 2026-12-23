// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

namespace exahype::terms {
  template <typename SolverType, typename Precision>
  concept HasDMPObservables = requires(
    Precision* const                              observables,
    const Precision* const                        Q,
    const typename SolverType::RuntimeParameters& parameters
  ) {
    { SolverType::mapDMPObservables(observables, Q, parameters) } -> std::same_as<void>;
  };
} // namespace exahype::terms
