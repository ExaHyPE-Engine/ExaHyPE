// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "peano4/CellConnectivity.h"
#include "peano4/Constants.h"
#include "tarch/accelerator/CompileTarget.h"

namespace exahype2::fv::unittests {
  struct HaloProfileSetup;

  double getLinearHaloProfile(int layer, double firstPosition, double secondPosition, int unknown);
  double getFinePosition(int volume, int subface);
  std::vector<double> getFineFaceWithProfile(int normal, int firstSubface, int secondSubface);
} // namespace exahype2::fv::unittests

TARGET_DECLARE
struct exahype2::fv::unittests::HaloProfileSetup final {
  static constexpr int VolumesPerAxis         = 3;
  static constexpr int HaloSize               = 2;
  static constexpr int NumberOfData           = 2;
  static constexpr int SubdivisionFactor      = peano4::SubdivisionFactor;
  static constexpr int ChildrenPerCell        = peano4::ChildrenPerCell;
  static constexpr int VolumesPerPatch        = peano4::power(VolumesPerAxis, DIMENSIONS);
  static constexpr int VolumesPerLayer        = peano4::power(VolumesPerAxis, DIMENSIONS - 1);
  static constexpr int VolumesPerFace         = 2 * HaloSize * VolumesPerLayer;
  static constexpr int ValuesPerPatch         = VolumesPerPatch * NumberOfData;
  static constexpr int ValuesPerFace          = VolumesPerFace * NumberOfData;
  static constexpr int VolumesAlongSecondAxis = DIMENSIONS == 3 ? VolumesPerAxis : 1;
};
TARGET_DECLARE_END
