// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/accelerator/accelerator.h"

namespace applications::exahype2::exaskred::limiting {
  template <typename T>
  struct CellStatistics final {
    bool finite{true};
    T    minHeight{std::numeric_limits<T>::max()};
    T    maxHeight{std::numeric_limits<T>::lowest()};
    T    minBathymetry{std::numeric_limits<T>::max()};
    T    maxBathymetry{std::numeric_limits<T>::lowest()};
    T    minFreeSurface{std::numeric_limits<T>::max()};
    T    maxFreeSurface{std::numeric_limits<T>::lowest()};
    T    maxMomentum{0.0};
  };

  template <class Shortcuts, int NumberOfUnknowns, int NumberOfAuxiliaryVariables, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD applications::exahype2::exaskred::limiting::CellStatistics<T> collectCellStatistics(
    const T* Q,
    int      numberOfStates
  );

  template <class Shortcuts, int NumberOfUnknowns, int NumberOfAuxiliaryVariables, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD bool isWetCell(const T* Q, int numberOfStates, double minWaterHeight);

  template <class Shortcuts, int NumberOfUnknowns, int NumberOfAuxiliaryVariables, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD bool hasBoundedHeightVariation(
    const T* Q,
    int      numberOfStates,
    double   minWaterHeight,
    double   maxRelativeHeightVariation
  );

  template <class Shortcuts, int NumberOfUnknowns, int NumberOfAuxiliaryVariables, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD bool isAdmissibleState(const T* Q, double minWaterHeight);
} // namespace applications::exahype2::exaskred::limiting

#include "Limiting.cpph"
