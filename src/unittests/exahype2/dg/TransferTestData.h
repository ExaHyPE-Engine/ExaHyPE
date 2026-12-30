// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "exahype2/dg/Basis.h"
#include "peano4/CellConnectivity.h"
#include "tarch/Assertions.h"

namespace exahype2::dg::unittests {
  struct TransferSetup;
  struct TransferOperators;

  double getLinearTransferProfile(const double* coordinates, int numberOfAxes, int value);
  double getTransferConstantOf(int value);
  void setTransferCoordinatesOf(double* coordinates, int numberOfAxes, int node, int block);

  template <int NumberOfNodes>
  INLINE_METHOD void fillLinearTransferProfile(double* values, int numberOfAxes, int block);

  template <int NumberOfNodes>
  INLINE_METHOD void fillTransferConstant(double* values);
} // namespace exahype2::dg::unittests

struct exahype2::dg::unittests::TransferSetup final {
  static constexpr int SubdivisionFactor = peano4::SubdivisionFactor;
  static constexpr int ChildrenPerCell   = peano4::ChildrenPerCell;
  static constexpr int NodesPerAxis      = 2;
  static constexpr int ValuesPerNode     = 2;
  static constexpr int NodesPerFace      = exahype2::dg::getNodesPerFace(NodesPerAxis);
  static constexpr int NodesPerCell      = exahype2::dg::getNodesPerCell(NodesPerAxis);

  static const double QuadraturePoints[NodesPerAxis];
  static const double QuadratureWeights[NodesPerAxis];
};

struct exahype2::dg::unittests::TransferOperators final {
  exahype2::dg::AMRMatrices<TransferSetup::NodesPerAxis> interpolationMatrix{
    exahype2::dg::transposePerChild<TransferSetup::NodesPerAxis>(
      exahype2::dg::getInterpolationMatrix<TransferSetup::NodesPerAxis>(TransferSetup::QuadraturePoints)
    )
  };
  exahype2::dg::AMRMatrices<TransferSetup::NodesPerAxis> restrictionMatrix{
    exahype2::dg::transposePerChild<TransferSetup::NodesPerAxis>(
      exahype2::dg::getWeightedRestrictionMatrix<TransferSetup::NodesPerAxis>(
        TransferSetup::QuadraturePoints,
        TransferSetup::QuadratureWeights
      )
    )
  };
};

#include "unittests/exahype2/dg/TransferTestData.cpph"
