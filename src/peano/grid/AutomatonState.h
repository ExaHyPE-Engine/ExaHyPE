// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "peano/sfc/ActiveCurve.h"
#include "tarch/la/Vector.h"

namespace peano::grid {
  struct AutomatonState;
} // namespace peano::grid

/**
 * Describes one cell of the traversal: Its geometry, its level and the state
 * of the space-filling curve within it. The curve state selects the order in
 * which refineState() visits the children. The members run from the widest to
 * the narrowest and leave the least padding.
 */
struct peano::grid::AutomatonState {
  tarch::la::Vector<DIMENSIONS, double> x{};
  tarch::la::Vector<DIMENSIONS, double> h{};

  int level{0};

  std::uint8_t curveState{peano::sfc::ActiveCurve::RootState};

  AutomatonState() noexcept = default;

  [[nodiscard]] std::string toString() const;

  static void refineState(
    const AutomatonState& coarseGrid,
    AutomatonState        fineGridStates[peano::sfc::ActiveCurve::ChildrenPerCell]
  );
};

std::ostream& operator<<(std::ostream& out, const peano::grid::AutomatonState& state);
