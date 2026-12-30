// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "applications/exaskred/AugmentedState.h"
#include "applications/exaskred/Landslide.h"
#include "applications/exaskred/ShallowWater.h"
#include "applications/exaskred/WellBalancedRusanov.h"
#include "tarch/accelerator/accelerator.h"
#include "tarch/la/Vector.h"

namespace applications::exahype2::exaskred::coupled {
  template <class Shortcuts>
  struct SlideLayer final {
    static constexpr int h  = Shortcuts::lsh;
    static constexpr int hu = Shortcuts::lshu;
    static constexpr int z  = Shortcuts::z;
  };

  struct WaterView final {
    static constexpr int h            = 0;
    static constexpr int hu           = 1;
    static constexpr int hv           = 2;
    static constexpr int b            = 3;
    static constexpr int NumberOfData = 4;
  };

  struct SlideView final {
    static constexpr int h            = 0;
    static constexpr int hu           = 1;
    static constexpr int hv           = 2;
    static constexpr int z            = 3;
    static constexpr int WaterHeight  = 4;
    static constexpr int NumberOfData = 5;
  };

  template <class Shortcuts, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD bool isSlideSubmerged(const T* NOALIAS Q, double minWaterHeight);

  template <class Shortcuts, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD double getSlideGravity(
    const T* NOALIAS                                            Q,
    const applications::exahype2::exaskred::landslide::Physics& physics,
    double                                                      minWaterHeight
  );

  template <class Shortcuts, int NumberOfUnknowns, int NumberOfAuxiliaryVariables, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD void sanitiseDryLayers(
    const T* NOALIAS                                            QIn,
    T* NOALIAS                                                  QOut,
    const applications::exahype2::exaskred::landslide::Physics& physics,
    double                                                      minWaterHeight
  );

  template <class Shortcuts, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD void gatherWaterView(const T* NOALIAS Q, T* NOALIAS view);

  template <class Shortcuts, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD void gatherSlideView(const T* NOALIAS Q, T* NOALIAS view);

  /**
   * Moves the water and the granular material below their dry thresholds into the bed of the water layer, so a thin
   * layer at rest keeps the free surface of its wet neighbours.
   */
  template <class Shortcuts, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD void addRemovedLayersToBed(
    const T* NOALIAS Q,
    const T* NOALIAS sanitisedQ,
    T* NOALIAS       waterView
  );

  template <class Shortcuts, int NumberOfUnknowns, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD void flux(
    const T* NOALIAS                                            Q,
    const tarch::la::Vector<DIMENSIONS, double>&                x,
    const tarch::la::Vector<DIMENSIONS, double>&                h,
    double                                                      t,
    double                                                      dt,
    int                                                         normal,
    const applications::exahype2::exaskred::landslide::Physics& physics,
    double                                                      minWaterHeight,
    T* NOALIAS                                                  F
  );

  template <class Shortcuts, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD double maxEigenvalue(
    const T* NOALIAS                                            Q,
    const tarch::la::Vector<DIMENSIONS, double>&                x,
    const tarch::la::Vector<DIMENSIONS, double>&                h,
    double                                                      t,
    double                                                      dt,
    int                                                         normal,
    const applications::exahype2::exaskred::landslide::Physics& physics,
    double                                                      minWaterHeight,
    double                                                      sourceEigenvalueScaling
  );

  template <class Shortcuts, int NumberOfUnknowns, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD void nonconservativeProduct(
    const T* NOALIAS                                            Q,
    const T* NOALIAS                                            deltaQ,
    const tarch::la::Vector<DIMENSIONS, double>&                x,
    const tarch::la::Vector<DIMENSIONS, double>&                h,
    double                                                      t,
    double                                                      dt,
    int                                                         normal,
    const applications::exahype2::exaskred::landslide::Physics& physics,
    double                                                      minWaterHeight,
    T* NOALIAS                                                  BTimesDeltaQ
  );

  template <class Shortcuts, int NumberOfUnknowns, int NumberOfAuxiliaryVariables, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD void diffusiveSourceTerm(
    const T* NOALIAS                                            Q,
    const T* NOALIAS                                            deltaQ,
    const tarch::la::Vector<DIMENSIONS, double>&                x,
    const tarch::la::Vector<DIMENSIONS, double>&                h,
    double                                                      t,
    double                                                      dt,
    const applications::exahype2::exaskred::landslide::Physics& physics,
    double                                                      minWaterHeight,
    T* NOALIAS                                                  S
  );

  template <class Shortcuts, int NumberOfUnknowns, int NumberOfAuxiliaryVariables, int Order, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD double solveRiemannProblem(
    const T* NOALIAS                                            QL,
    const T* NOALIAS                                            QR,
    const tarch::la::Vector<DIMENSIONS, double>&                x,
    const tarch::la::Vector<DIMENSIONS, double>&                h,
    double                                                      t,
    double                                                      dt,
    int                                                         normal,
    const applications::exahype2::exaskred::landslide::Physics& physics,
    double                                                      minWaterHeight,
    T* NOALIAS                                                  FL,
    T* NOALIAS                                                  FR
  );

  template <class Shortcuts, int NumberOfUnknowns, int NumberOfAuxiliaryVariables, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD double solveSubcellRiemannProblem(
    const T* NOALIAS                                            QL,
    const T* NOALIAS                                            QR,
    const tarch::la::Vector<DIMENSIONS, double>&                x,
    const tarch::la::Vector<DIMENSIONS, double>&                h,
    double                                                      t,
    double                                                      dt,
    int                                                         normal,
    const applications::exahype2::exaskred::landslide::Physics& physics,
    double                                                      minWaterHeight,
    T* NOALIAS                                                  FL,
    T* NOALIAS                                                  FR
  );
} // namespace applications::exahype2::exaskred::coupled

#include "Coupled.cpph"
