// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

namespace exahype::terms {
  template <typename SolverType, typename Precision>
  concept HasPointSource = requires(
    const Precision* const                        Q,
    const double* const                           x,
    const double                                  t,
    const double                                  dt,
    Precision* const                              forceVector,
    const int                                     n,
    const typename SolverType::RuntimeParameters& parameters
  ) {
    { SolverType::pointSource(Q, x, t, dt, forceVector, n, parameters) } -> std::same_as<void>;
  };
} // namespace exahype::terms
