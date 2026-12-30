// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "TransferTestData.h"

const double exahype2::dg::unittests::TransferSetup::QuadraturePoints[NodesPerAxis] = {
  0.5 - 0.5 / std::sqrt(3.0),
  0.5 + 0.5 / std::sqrt(3.0)
};
const double exahype2::dg::unittests::TransferSetup::QuadratureWeights[NodesPerAxis] = {0.5, 0.5};

double
exahype2::dg::unittests::getLinearTransferProfile(
  const double* const coordinates,
  const int           numberOfAxes,
  const int           value
) {
  double result = 1.0 + value;
  for (int axis = 0; axis < numberOfAxes; axis++) {
    result += (2.0 + axis + value) * coordinates[axis];
  }
  return result;
}

double
exahype2::dg::unittests::getTransferConstantOf(const int value) {
  return 1.0 / 3.0 + 0.1 * value;
}

void
exahype2::dg::unittests::setTransferCoordinatesOf(
  double* const coordinates,
  const int     numberOfAxes,
  const int     node,
  const int     block
) {
  int nodeRemainder  = node;
  int blockRemainder = block;
  for (int axis = 0; axis < numberOfAxes; axis++) {
    const double nodeCoordinate = TransferSetup::QuadraturePoints[nodeRemainder % TransferSetup::NodesPerAxis];
    // Reads a negative block as the whole coarse cell or face, because only the children have a number.
    coordinates[axis] = block < 0
      ? nodeCoordinate
      : (blockRemainder % TransferSetup::SubdivisionFactor + nodeCoordinate) / TransferSetup::SubdivisionFactor;
    nodeRemainder /= TransferSetup::NodesPerAxis;
    blockRemainder /= TransferSetup::SubdivisionFactor;
  }
}
