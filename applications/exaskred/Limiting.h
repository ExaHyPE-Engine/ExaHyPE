// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/accelerator/accelerator.h"

namespace applications::exaskred::limiting {
  template <typename T>
  struct CellStatistics {
    bool finite         = true;
    T    minHeight      = std::numeric_limits<T>::max();
    T    maxHeight      = std::numeric_limits<T>::lowest();
    T    minBathymetry  = std::numeric_limits<T>::max();
    T    maxBathymetry  = std::numeric_limits<T>::lowest();
    T    minFreeSurface = std::numeric_limits<T>::max();
    T    maxFreeSurface = std::numeric_limits<T>::lowest();
    T    maxMomentum    = T{};
  };

  template <class Shortcuts, int NumberOfUnknowns, int NumberOfAuxiliaryVariables, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD applications::exaskred::limiting::CellStatistics<T> collectCellStatistics(
    const T* const Q,
    const int      numberOfStates
  );

  template <class Shortcuts, int NumberOfUnknowns, int NumberOfAuxiliaryVariables, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD bool isWetCell(
    const T* const Q,
    const int      numberOfStates,
    const double   minimumWaterHeight
  );

  template <class Shortcuts, int NumberOfUnknowns, int NumberOfAuxiliaryVariables, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD bool hasBoundedDepthVariation(
    const T* const Q,
    const int      numberOfStates,
    const double   minimumWaterHeight,
    const double   maximumRelativeDepthVariation
  );

  template <class Shortcuts, int NumberOfUnknowns, int NumberOfAuxiliaryVariables, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD bool isAdmissibleState(const T* const Q, const double minimumWaterHeight);
} // namespace applications::exaskred::limiting

#include "Limiting.cpph"
