// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/la/Vector.h"

namespace exahype2::terms {
  /**
   * Expects a value for every unknown, because some solvers pass memory with old values.
   */
  template <typename SolverType, typename Precision>
  concept HasDiffusiveFlux = requires(
    const Precision* const                        Q,
    const Precision* const                        gradient[DIMENSIONS],
    const tarch::la::Vector<DIMENSIONS, double>&  x,
    const tarch::la::Vector<DIMENSIONS, double>&  h,
    const double                                  t,
    const double                                  dt,
    const int                                     normal,
    Precision* const                              F,
    const typename SolverType::RuntimeParameters& parameters
  ) {
    { SolverType::flux(Q, gradient, x, h, t, dt, normal, F, parameters) } -> std::same_as<void>;
  };
} // namespace exahype2::terms
