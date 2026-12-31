// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "TestGrids.h"

#include "peano4/Constants.h"
#include "peano4/Loop.h"
#include "peano4/Regrid.h"
#include "peano4/Spacetree.h"
#include "peano4/topology/Tree.h"
#include "tarch/Assertions.h"
#include "tarch/Termination.h"
#include "tarch/la/Vector.h"
#include "tarch/mpi/Collectives.h"
#include "tarch/mpi/Rank.h"

#include <mpi.h>

void
peano4::unittests::buildRegularGrid(
  const int                                    depth,
  const std::bitset<DIMENSIONS>&               periodicBoundaries,
  const tarch::la::Vector<DIMENSIONS, double>& domainOffset,
  const tarch::la::Vector<DIMENSIONS, double>& domainSize
) {
  auto& spacetree = peano4::Spacetree::getInstance();
  spacetree.shutdown();
  spacetree.init(domainOffset, domainSize, periodicBoundaries);
  spacetree.scheduleRegularGridConstruction(depth);
  peano4::Regrid regrid;
  if (not spacetree.regrid({}, regrid)) {
    tarch::terminateWithError("Terminated because the regrid of the test grid left the grid unchanged");
  }
}

void
peano4::unittests::refineGrid(const std::vector<peano4::RefinementRequest>& requests) {
  peano4::Regrid regrid;
  if (not peano4::Spacetree::getInstance().regrid(requests, regrid)) {
    tarch::terminateWithError("Terminated because the regrid of the test grid left the grid unchanged");
  }
}

peano4::RefinementRequest
peano4::unittests::getRefinementOfCentreCell(const int depth) {
  peano4::RefinementRequest request;
  request.setRefinementControl(peano4::RefinementRequest::RefinementControl::Refine);
  request.level   = depth;
  request.lattice = tarch::la::Vector<DIMENSIONS, int>(peano4::topology::getCellsPerAxis(depth) / 2);
  return request;
}

peano4::RefinementRequest
peano4::unittests::getRefinementOfFirstChildOfRoot(const int depth) {
  const int cellsPerAxisOfChild = peano4::topology::getCellsPerAxis(depth) / peano4::SubdivisionFactor;
  const int refinedCellsPerSide = (getRefinedCellsPerAxisAroundTheCentre() - 1) / 2;
  ASSERTION(cellsPerAxisOfChild > refinedCellsPerSide, depth, cellsPerAxisOfChild);
  ASSERTION(cellsPerAxisOfChild <= 2 * refinedCellsPerSide + 1, depth, cellsPerAxisOfChild);
  peano4::RefinementRequest request;
  request.setRefinementControl(peano4::RefinementRequest::RefinementControl::Refine);
  request.level   = depth;
  request.lattice = tarch::la::Vector<DIMENSIONS, int>(cellsPerAxisOfChild - 1 - refinedCellsPerSide);
  return request;
}

std::vector<peano4::RefinementRequest>
peano4::unittests::getErasureOfEveryCell(const int depth) {
  const int                              cellsPerAxis = peano4::topology::getCellsPerAxis(depth);
  std::vector<peano4::RefinementRequest> requests;
  for (int cell = 0; cell < peano4::power(cellsPerAxis, DIMENSIONS); cell++) {
    peano4::RefinementRequest request;
    request.setRefinementControl(peano4::RefinementRequest::RefinementControl::Erase);
    request.level   = depth;
    request.lattice = peano4::dDelinearised(cell, cellsPerAxis);
    requests.push_back(request);
  }
  return requests;
}

int
peano4::unittests::getRefinedCellsPerAxisAroundTheCentre() {
  // Adds one cell on either side of the neighbourhood, because a cell refines as soon as one of its corners is flagged.
  return peano4::CellsPerAxisOfNeighbourhood + 2;
}

int
peano4::unittests::getGlobalSumOf(const int localValue) {
  int globalValue = 0;
  tarch::mpi::allreduce(
    &localValue,
    &globalValue,
    1,
    MPI_INT,
    MPI_SUM,
    tarch::mpi::Rank::getInstance().getCommunicator()
  );
  return globalValue;
}

std::vector<double>
peano4::unittests::getGlobalMaximaOf(const std::vector<double>& localValues) {
  ASSERTION(localValues.size() <= static_cast<std::size_t>(std::numeric_limits<int>::max()), localValues.size());
  std::vector<double> globalValues(localValues.size());
  tarch::mpi::allreduce(
    localValues.data(),
    globalValues.data(),
    static_cast<int>(localValues.size()),
    MPI_DOUBLE,
    MPI_MAX,
    tarch::mpi::Rank::getInstance().getCommunicator()
  );
  return globalValues;
}
