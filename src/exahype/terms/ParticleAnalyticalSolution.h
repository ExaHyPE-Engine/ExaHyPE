// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

namespace exahype::terms {
  template <typename SolverType, typename Particle>
  concept HasParticleAnalyticalSolution = requires(
    Particle* const                               particle,
    const double                                  t,
    const double                                  dt,
    double* const                                 solution,
    const typename SolverType::RuntimeParameters& parameters
  ) {
    { SolverType::analyticalSolution(particle, t, dt, solution, parameters) } -> std::same_as<void>;
  };
} // namespace exahype::terms
