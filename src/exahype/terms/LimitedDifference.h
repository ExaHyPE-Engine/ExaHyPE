// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/la/Vector.h"

namespace exahype::terms {
  template <typename SolverType, typename Precision>
  concept HasLimitedDifference = requires(
    const Precision* const                        QL,
    const Precision* const                        Q,
    const Precision* const                        QR,
    const tarch::la::Vector<DIMENSIONS, double>&  x,
    const tarch::la::Vector<DIMENSIONS, double>&  h,
    const int                                     normal,
    const int                                     unknown,
    const typename SolverType::RuntimeParameters& parameters
  ) {
    { SolverType::limitedDifference(QL, Q, QR, x, h, normal, unknown, parameters) } -> std::same_as<Precision>;
  };
} // namespace exahype::terms
