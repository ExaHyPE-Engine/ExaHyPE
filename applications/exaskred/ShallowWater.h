// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/accelerator/accelerator.h"
#include "tarch/la/Vector.h"

namespace applications::exahype2::exaskred::shallowwater {
  template <typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD T regularisedVelocity(T waterHeight, T momentum, double minWaterHeight);

  template <class Shortcuts, int NumberOfUnknowns, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD void flux(
    const T* NOALIAS                             Q,
    const tarch::la::Vector<DIMENSIONS, double>& x,
    const tarch::la::Vector<DIMENSIONS, double>& h,
    double                                       t,
    double                                       dt,
    int                                          normal,
    double                                       minWaterHeight,
    T* NOALIAS                                   F
  );

  template <class Shortcuts, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD T maxEigenvalue(
    const T* NOALIAS                             Q,
    const tarch::la::Vector<DIMENSIONS, double>& x,
    const tarch::la::Vector<DIMENSIONS, double>& h,
    double                                       t,
    double                                       dt,
    int                                          normal,
    double                                       gravity,
    double                                       minWaterHeight
  );

  template <class Shortcuts, int NumberOfUnknowns, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD void nonconservativeProduct(
    const T* NOALIAS                             Q,
    const T* NOALIAS                             deltaQ,
    const tarch::la::Vector<DIMENSIONS, double>& x,
    const tarch::la::Vector<DIMENSIONS, double>& h,
    double                                       t,
    double                                       dt,
    int                                          normal,
    double                                       gravity,
    double                                       minWaterHeight,
    T* NOALIAS                                   BTimesDeltaQ
  );
} // namespace applications::exahype2::exaskred::shallowwater

#include "ShallowWater.cpph"
