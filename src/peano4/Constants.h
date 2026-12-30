// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/accelerator/CompileTarget.h"

TARGET_DECLARE
namespace peano4 {
  constexpr int power(const int base, const int exponent) {
    int result = 1;
    for (int multiplication = 0; multiplication < exponent; multiplication++) {
      result *= base;
    }
    return result;
  }

  constexpr int FacesPerCell{2 * DIMENSIONS};

  constexpr int VerticesPerCell{peano4::power(2, DIMENSIONS)};

  constexpr int CellsPerVertex{peano4::VerticesPerCell};

  constexpr int CellsPerAxisOfNeighbourhood{3};

  constexpr int CellsPerNeighbourhood{peano4::power(peano4::CellsPerAxisOfNeighbourhood, DIMENSIONS)};
} // namespace peano4
TARGET_DECLARE_END
