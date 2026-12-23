// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "peano/CellConnectivity.h"
#include "peano/Constants.h"
#include "tarch/accelerator/CompileTarget.h"

namespace exahype::fv::unittests {
  struct HaloProfileSetup;

  double getLinearHaloProfile(int layer, double firstPosition, double secondPosition, int unknown);
  double getFinePosition(int volume, int subface);
  std::vector<double> getFineFaceWithProfile(int normal, int firstSubface, int secondSubface);
} // namespace exahype::fv::unittests

TARGET_DECLARE
/**
 * The patch and halo extents of the transfer tests.
 */
struct exahype::fv::unittests::HaloProfileSetup final {
  static constexpr int DOFsPerAxis       = 3;
  static constexpr int HaloSize          = 2;
  static constexpr int NumberOfData      = 2;
  static constexpr int SubdivisionFactor = peano::SubdivisionFactor;
  static constexpr int ChildrenPerCell   = peano::ChildrenPerCell;
  static constexpr int VolumesPerCell    = peano::power(DOFsPerAxis, DIMENSIONS);
  static constexpr int VolumesPerLayer   = peano::power(DOFsPerAxis, DIMENSIONS - 1);
  static constexpr int VolumesPerFace    = 2 * HaloSize * VolumesPerLayer;
  static constexpr int ValuesPerCell     = VolumesPerCell * NumberOfData;
  static constexpr int ValuesPerFace     = VolumesPerFace * NumberOfData;
  static constexpr int SecondExtent      = DIMENSIONS == 3 ? DOFsPerAxis : 1;
};
TARGET_DECLARE_END
