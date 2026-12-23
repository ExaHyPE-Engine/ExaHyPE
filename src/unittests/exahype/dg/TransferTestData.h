// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "exahype/dg/Basis.h"
#include "peano/CellConnectivity.h"
#include "tarch/Assertions.h"

namespace exahype::dg::unittests {
  struct TransferSetup;
  struct TransferOperators;

  double getLinearTransferProfile(const double* coordinates, int axes, int value);
  double getTransferConstantOf(int value);
  void setTransferCoordinatesOf(double* coordinates, int axes, int node, int block);

  template <int Nodes>
  INLINE_METHOD void fillLinearTransferProfile(double* values, int axes, int block);

  template <int Nodes>
  INLINE_METHOD void fillTransferConstant(double* values);
} // namespace exahype::dg::unittests

/**
 * The Gauss-Legendre basis of the transfer tests.
 */
struct exahype::dg::unittests::TransferSetup final {
  static constexpr int SubdivisionFactor = peano::SubdivisionFactor;
  static constexpr int ChildrenPerCell   = peano::ChildrenPerCell;
  static constexpr int NodesPerAxis      = 2;
  static constexpr int ValuesPerNode     = 2;
  static constexpr int FaceNodes         = exahype::dg::getNodesPerFace(NodesPerAxis);
  static constexpr int CellNodes         = exahype::dg::getNodesPerCell(NodesPerAxis);

  static const double QuadratureNodes[NodesPerAxis];
  static const double QuadratureWeights[NodesPerAxis];
};

/**
 * The transfer operators of the basis in the layout of the generated tables.
 */
struct exahype::dg::unittests::TransferOperators final {
  exahype::dg::AMRMatrices1D<TransferSetup::NodesPerAxis> prolongation{
    exahype::dg::transposePerChild<TransferSetup::NodesPerAxis>(
      exahype::dg::getInterpolationMatrix1D<TransferSetup::NodesPerAxis>(TransferSetup::QuadratureNodes)
    )
  };
  exahype::dg::AMRMatrices1D<TransferSetup::NodesPerAxis> restriction{
    exahype::dg::transposePerChild<TransferSetup::NodesPerAxis>(
      exahype::dg::getWeightedRestrictionMatrix1D<TransferSetup::NodesPerAxis>(
        TransferSetup::QuadratureNodes,
        TransferSetup::QuadratureWeights
      )
    )
  };
};

#include "unittests/exahype/dg/TransferTestData.cpph"
