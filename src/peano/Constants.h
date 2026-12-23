// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/accelerator/CompileTarget.h"

TARGET_DECLARE
namespace peano {
  /**
   * Returns base raised to the non-negative exponent.
   */
  constexpr int power(const int base, const int exponent) {
    int result = 1;
    for (int multiplication = 0; multiplication < exponent; multiplication++) {
      result *= base;
    }
    return result;
  }

  constexpr int FacesPerCell{2 * DIMENSIONS};

  constexpr int VerticesPerCell{peano::power(2, DIMENSIONS)};

  constexpr int CellsPerVertex{peano::VerticesPerCell};

  /**
   * Width of the neighbourhood of a cell along one axis: The cell itself and
   * its neighbour on either side.
   */
  constexpr int NeighbourhoodWidth{3};

  /**
   * Number of cells in the neighbourhood of a cell: The 3^d block of cells
   * that touch at least one vertex of it, the cell included.
   */
  constexpr int CellsPerNeighbourhood{peano::power(peano::NeighbourhoodWidth, DIMENSIONS)};
} // namespace peano
TARGET_DECLARE_END
