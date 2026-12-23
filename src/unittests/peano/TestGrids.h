// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "peano/CellConnectivity.h"
#include "peano/RefinementRequest.h"
#include "tarch/accelerator/CompileTarget.h"

namespace peano::unittests {
  TARGET_DECLARE
  /**
   * The smallest depth whose regular grid keeps coarse cells on both sides of the block getRefinementOfCentreCell()
   * refines.
   */
  constexpr int DepthWithCoarseCellsBesideTheCentreBlock = peano::SubdivisionFactor >= 3 ? 2 : 3;
  TARGET_DECLARE_END

  void buildRegularGrid(int depth, const std::bitset<DIMENSIONS>& periodicBoundaries = std::bitset<DIMENSIONS>());
  void refineGrid(const std::vector<peano::RefinementRequest>& requests);

  peano::RefinementRequest getRefinementOfCentreCell(int depth);
  peano::RefinementRequest getRefinementOfFirstChildOfRoot(int depth);
  std::vector<peano::RefinementRequest> getErasureOfEveryCell(int depth);

  int getNumberOfCellsPerAxisRefinedAroundTheCentre();

  int getGlobalSumOf(int localValue);
  std::vector<double> getGlobalMaximaOf(const std::vector<double>& localValues);
} // namespace peano::unittests
