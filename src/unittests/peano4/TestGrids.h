// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "peano4/CellConnectivity.h"
#include "peano4/RefinementRequest.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/la/Vector.h"

namespace peano4::unittests {
  TARGET_DECLARE
  /**
   * The smallest depth whose regular grid keeps coarse cells on both sides of the block getRefinementOfCentreCell()
   * refines.
   */
  constexpr int DepthWithCoarseCellsBesideTheCentreBlock = peano4::SubdivisionFactor >= 3 ? 2 : 3;
  TARGET_DECLARE_END

  void buildRegularGrid(
    int                                          depth,
    const std::bitset<DIMENSIONS>&               periodicBoundaries = std::bitset<DIMENSIONS>(),
    const tarch::la::Vector<DIMENSIONS, double>& domainOffset       = tarch::la::Vector<DIMENSIONS, double>(0.0),
    const tarch::la::Vector<DIMENSIONS, double>& domainWidth        = tarch::la::Vector<DIMENSIONS, double>(1.0)
  );
  void refineGrid(const std::vector<peano4::RefinementRequest>& requests);

  peano4::RefinementRequest getRefinementOfCentreCell(int depth);
  peano4::RefinementRequest getRefinementOfFirstChildOfRoot(int depth);
  std::vector<peano4::RefinementRequest> getErasureOfEveryCell(int depth);

  int getNumberOfCellsPerAxisRefinedAroundTheCentre();

  int getGlobalSumOf(int localValue);
  std::vector<double> getGlobalMaximaOf(const std::vector<double>& localValues);
} // namespace peano4::unittests
