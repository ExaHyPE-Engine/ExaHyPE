// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/la/Vector.h"

namespace exahype::terms {
  template <typename SolverType, typename Precision>
  concept HasReconstruction = requires(
    const Precision* const                        QL,
    const Precision* const                        Q,
    const Precision* const                        QR,
    const Precision* const                        limitedDifferences,
    const tarch::la::Vector<DIMENSIONS, double>&  x,
    const tarch::la::Vector<DIMENSIONS, double>&  h,
    const int                                     normal,
    const int                                     unknown,
    Precision&                                    reconstructedMinus,
    Precision&                                    reconstructedPlus,
    const typename SolverType::RuntimeParameters& parameters
  ) {
    {
      SolverType::reconstruct(
        QL,
        Q,
        QR,
        limitedDifferences,
        x,
        h,
        normal,
        unknown,
        reconstructedMinus,
        reconstructedPlus,
        parameters
      )
    } -> std::same_as<void>;
  };
} // namespace exahype::terms
