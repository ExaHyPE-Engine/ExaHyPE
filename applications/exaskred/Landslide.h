// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/accelerator/accelerator.h"
#include "tarch/la/Vector.h"

namespace applications::exahype2::exaskred::landslide {
  struct Physics final {
    double gravity{0.0};
    double minLayerHeight{0.0};
    double coulombFriction{0.0};
    double inverseTurbulentFrictionLength{0.0};
    double slideDensity{0.0};
    double waterDensity{0.0};
    double waterLevel{0.0};
    double waterFrictionDragCoefficient{0.0};
    double waterPressureDragCoefficient{0.0};
  };

  template <class Shortcuts, int NumberOfUnknowns, int NumberOfAuxiliaryVariables, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD void sanitiseDryState(
    const T* NOALIAS                                            QIn,
    T* NOALIAS                                                  QOut,
    const applications::exahype2::exaskred::landslide::Physics& physics
  );

  INLINE_METHOD GPU_CALLABLE_METHOD double getSubmergedGravity(
    const applications::exahype2::exaskred::landslide::Physics& physics
  );

  template <class Shortcuts, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD bool isSubmergedByBathymetry(
    const T* NOALIAS                                            Q,
    const applications::exahype2::exaskred::landslide::Physics& physics
  );

  template <class Shortcuts, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD double getEffectiveGravity(
    const T* NOALIAS                                            Q,
    const applications::exahype2::exaskred::landslide::Physics& physics
  );

  template <class Shortcuts, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD double getInterfaceEffectiveGravity(
    const T* NOALIAS                                            QL,
    const T* NOALIAS                                            QR,
    const applications::exahype2::exaskred::landslide::Physics& physics
  );

  template <class Shortcuts, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD double getWaterFrictionDragSourceSpeed(
    const T* NOALIAS                                            Q,
    const applications::exahype2::exaskred::landslide::Physics& physics,
    bool                                                        submerged
  );

  template <class Shortcuts, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD double getWaterFrictionDragSourceSpeed(
    const T* NOALIAS                                            Q,
    const applications::exahype2::exaskred::landslide::Physics& physics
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
    double                                                      gravity,
    T* NOALIAS                                                  F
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
    T* NOALIAS                                                  F
  );

  template <class Shortcuts, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD double getFluxEigenvalue(
    const T* NOALIAS                                            Q,
    const tarch::la::Vector<DIMENSIONS, double>&                x,
    const tarch::la::Vector<DIMENSIONS, double>&                h,
    double                                                      t,
    double                                                      dt,
    int                                                         normal,
    const applications::exahype2::exaskred::landslide::Physics& physics,
    double                                                      gravity
  );

  template <class Shortcuts, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD double getFluxEigenvalue(
    const T* NOALIAS                                            Q,
    const tarch::la::Vector<DIMENSIONS, double>&                x,
    const tarch::la::Vector<DIMENSIONS, double>&                h,
    double                                                      t,
    double                                                      dt,
    int                                                         normal,
    const applications::exahype2::exaskred::landslide::Physics& physics
  );

  template <class Shortcuts, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD double getEffectiveMaxEigenvalue(
    const T* NOALIAS                                            Q,
    const tarch::la::Vector<DIMENSIONS, double>&                x,
    const tarch::la::Vector<DIMENSIONS, double>&                h,
    double                                                      t,
    double                                                      dt,
    int                                                         normal,
    const applications::exahype2::exaskred::landslide::Physics& physics,
    double                                                      gravity,
    bool                                                        submerged,
    double                                                      sourceEigenvalueScaling
  );

  template <class Shortcuts, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD double getEffectiveMaxEigenvalue(
    const T* NOALIAS                                            Q,
    const tarch::la::Vector<DIMENSIONS, double>&                x,
    const tarch::la::Vector<DIMENSIONS, double>&                h,
    double                                                      t,
    double                                                      dt,
    int                                                         normal,
    const applications::exahype2::exaskred::landslide::Physics& physics,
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
    double                                                      gravity,
    T* NOALIAS                                                  BTimesDeltaQ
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
    double                                                      gravity,
    bool                                                        submerged,
    T* NOALIAS                                                  S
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
    T* NOALIAS                                                  S
  );
} // namespace applications::exahype2::exaskred::landslide

#include "Landslide.cpph"
