// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "AutomatonState.h"

#include "tarch/Assertions.h"

static_assert(std::is_standard_layout_v<peano4::grid::AutomatonState>);
static_assert(std::is_trivially_copyable_v<peano4::grid::AutomatonState>);

std::ostream&
operator<<(std::ostream& out, const peano4::grid::AutomatonState& state) {
  return (out << state.toString());
}

std::string
peano4::grid::AutomatonState::toString() const {
  std::ostringstream out;
  out << "AutomatonState{";

  out << "Level=" << level;

  out << ", CellOffset=[";
  for (int axis = 0; axis < DIMENSIONS; axis++) {
    if (axis > 0) {
      out << ",";
    }
    out << std::setprecision(6) << cellOffset[axis];
  }
  out << "]";

  out << ", CellSize=[";
  for (int axis = 0; axis < DIMENSIONS; axis++) {
    if (axis > 0) {
      out << ",";
    }
    out << std::setprecision(6) << cellSize[axis];
  }
  out << "]";

  out << ", CurveState=" << static_cast<int>(curveState);

  out << "}";

  return out.str();
}

void
peano4::grid::AutomatonState::refineState(
  const peano4::grid::AutomatonState& coarseGrid,
  peano4::grid::AutomatonState        fineGridStates[peano4::sfc::ActiveCurve::ChildrenPerCell]
) {
  ASSERTION(coarseGrid.level >= 0, coarseGrid.toString());
  constexpr int SubdivisionFactor = peano4::sfc::ActiveCurve::SubdivisionFactor;
  for (const auto& child : peano4::sfc::ActiveCurve::getChildren(coarseGrid.curveState)) {
    ASSERTION(
      child.linearisedPosition < peano4::sfc::ActiveCurve::ChildrenPerCell,
      static_cast<int>(child.linearisedPosition),
      coarseGrid.toString()
    );
    auto& fineGridState      = fineGridStates[child.linearisedPosition];
    fineGridState.level      = coarseGrid.level + 1;
    fineGridState.curveState = child.state;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      ASSERTION(coarseGrid.cellSize(axis) > 0.0, coarseGrid.toString(), axis);
      fineGridState.cellSize(axis) = coarseGrid.cellSize(axis) / SubdivisionFactor;
      fineGridState.cellOffset(axis) =
        coarseGrid.cellOffset(axis) + child.position[axis] * coarseGrid.cellSize(axis) / SubdivisionFactor;
    }
  }
}
