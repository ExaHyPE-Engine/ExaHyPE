// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#include "AutomatonState.h"

#include "tarch/Assertions.h"

static_assert(std::is_standard_layout_v<peano::grid::AutomatonState>);
static_assert(std::is_trivially_copyable_v<peano::grid::AutomatonState>);

std::ostream&
operator<<(std::ostream& out, const peano::grid::AutomatonState& state) {
  return (out << state.toString());
}

std::string
peano::grid::AutomatonState::toString() const {
  std::ostringstream out;
  out << "AutomatonState{";

  out << "Level=" << level;

  out << ", x=[";
  for (auto i = 0; i < x.getSize(); i++) {
    if (i > 0) {
      out << ",";
    }
    out << std::setprecision(6) << x[i];
  }
  out << "]";

  out << ", h=[";
  for (auto i = 0; i < h.getSize(); i++) {
    if (i > 0) {
      out << ",";
    }
    out << std::setprecision(6) << h[i];
  }
  out << "]";

  out << ", CurveState=" << static_cast<int>(curveState);

  out << "}";

  return out.str();
}

/**
 * Derives the states of the children of a cell. The array fineGridStates stores the children by
 * their linearised position in the parent, with the first axis running fastest.
 */
void
peano::grid::AutomatonState::refineState(
  const peano::grid::AutomatonState& coarseGrid,
  peano::grid::AutomatonState        fineGridStates[peano::sfc::ActiveCurve::ChildrenPerCell]
) {
  ASSERTION(coarseGrid.level >= 0, coarseGrid.toString());
  constexpr int SubdivisionFactor = peano::sfc::ActiveCurve::SubdivisionFactor;
  for (const auto& child : peano::sfc::ActiveCurve::getChildren(coarseGrid.curveState)) {
    ASSERTION(
      child.linearisedPosition < peano::sfc::ActiveCurve::ChildrenPerCell,
      static_cast<int>(child.linearisedPosition),
      coarseGrid.toString()
    );
    auto& fineGridState      = fineGridStates[child.linearisedPosition];
    fineGridState.level      = coarseGrid.level + 1;
    fineGridState.curveState = child.state;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      ASSERTION(coarseGrid.h(axis) > 0.0, coarseGrid.toString(), axis);
      fineGridState.h(axis) = coarseGrid.h(axis) / SubdivisionFactor;
      fineGridState.x(axis) = coarseGrid.x(axis) + child.position[axis] * coarseGrid.h(axis) / SubdivisionFactor;
    }
  }
}
