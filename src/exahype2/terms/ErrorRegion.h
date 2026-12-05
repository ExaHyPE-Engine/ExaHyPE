// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/la/Vector.h"

namespace exahype2::terms {
  /**
   * measuresError() returns whether the error measurement covers the point x at the time t. The
   * measurement of a solver that lacks measuresError() covers every point.
   */
  template <typename SolverType>
  concept HasErrorRegion = requires(
    const tarch::la::Vector<DIMENSIONS, double>&  x,
    const double                                  t,
    const typename SolverType::RuntimeParameters& parameters
  ) {
    { SolverType::measuresError(x, t, parameters) } -> std::same_as<bool>;
  };
} // namespace exahype2::terms
