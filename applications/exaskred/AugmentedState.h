// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/accelerator/accelerator.h"
#include "tarch/la/Vector.h"

namespace applications::exahype2::exaskred::riemann {
  enum class WetDryState {
    DryDry,
    WetWet,
    WetDryInundation,
    WetDryWall,
    WetDryWallInundation,
    DryWetInundation,
    DryWetWall,
    DryWetWallInundation
  };

  enum class RiemannStructure {
    DrySingleRarefaction,  // Contact discontinuity in the first wave family, rarefaction in the second.
    SingleRarefactionDry,  // Rarefaction in the first wave family, contact discontinuity in the second.
    ShockShock,            // Shocks in both wave families.
    ShockRarefaction,      // Shock in the first wave family, rarefaction in the second.
    RarefactionShock,      // Rarefaction in the first wave family, shock in the second.
    RarefactionRarefaction // Rarefactions in both wave families.
  };

  template <class T>
  INLINE_METHOD GPU_CALLABLE_METHOD applications::exahype2::exaskred::riemann::RiemannStructure
  determineRiemannStructure(
    const T& hLeft,
    const T& hRight,
    const T& uLeft,
    const T& uRight,
    const T& gravity,
    const T& hThreshold
  );

  template <class T>
  INLINE_METHOD GPU_CALLABLE_METHOD void solveLinearEquation(
    const T matrix[3][3],
    const T rightHandSide[3],
    T       solution[3]
  );

  template <class T>
  INLINE_METHOD GPU_CALLABLE_METHOD T computeMiddleState(
    const T&                                                     hLeft,
    const T&                                                     hRight,
    const T&                                                     uLeft,
    const T&                                                     uRight,
    applications::exahype2::exaskred::riemann::RiemannStructure& riemannStructure,
    T*                                                           middleSpeeds,
    const T&                                                     gravity,
    const T&                                                     hThreshold
  );

  template <class T>
  INLINE_METHOD GPU_CALLABLE_METHOD applications::exahype2::exaskred::riemann::WetDryState determineWetDryState(
    T&                                                           hLeft,
    T&                                                           huLeft,
    T&                                                           uLeft,
    T&                                                           vLeft,
    T&                                                           bLeft,
    T&                                                           hRight,
    T&                                                           huRight,
    T&                                                           uRight,
    T&                                                           vRight,
    T&                                                           bRight,
    T&                                                           hMiddle,
    applications::exahype2::exaskred::riemann::RiemannStructure& riemannStructure,
    T*                                                           middleSpeeds,
    const T&                                                     gravity,
    const T&                                                     hThreshold
  );

  template <class T>
  INLINE_METHOD GPU_CALLABLE_METHOD void computeWaveDecomposition(
    const T&                                                     hLeft,
    const T&                                                     huLeft,
    const T&                                                     uLeft,
    const T&                                                     vLeft,
    const T&                                                     bLeft,
    const T&                                                     hRight,
    const T&                                                     huRight,
    const T&                                                     uRight,
    const T&                                                     vRight,
    const T&                                                     bRight,
    T&                                                           hMiddle,
    const T&                                                     sqrtGhLeft,
    const T&                                                     sqrtGhRight,
    const T&                                                     sqrthLeft,
    const T&                                                     sqrthRight,
    applications::exahype2::exaskred::riemann::WetDryState       wetDryState,
    applications::exahype2::exaskred::riemann::RiemannStructure& riemannStructure,
    T                                                            fWaves[3][3],
    T                                                            waveSpeeds[3],
    T*                                                           middleSpeeds,
    const T&                                                     gravity,
    const T&                                                     hThreshold
  );

  template <typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD void capDryReceiverMomentum(
    bool dryReceiver,
    T    receiverHeightBeforeUpdate,
    T    incomingWater,
    T    velocityScale,
    T    cfl,
    T    minWaterHeight,
    T&   incomingMomentumNormal,
    T&   incomingMomentumTransverse
  );

  /**
   * Follows the augmented solver of George (https://doi.org/10.1016/j.jcp.2007.10.027), except for the wave speeds of
   * the middle state.
   */
  template <class Shortcuts, int BathymetryIndex, bool BathymetryIsUnknown, class T>
  INLINE_METHOD GPU_CALLABLE_METHOD T augmentedState(
    const T* NOALIAS                             QL,
    const T* NOALIAS                             QR,
    const tarch::la::Vector<DIMENSIONS, double>& x,
    const tarch::la::Vector<DIMENSIONS, double>& h,
    double                                       t,
    double                                       dt,
    int                                          normal,
    double                                       gravity,
    double                                       minWaterHeight,
    T* NOALIAS                                   FL,
    T* NOALIAS                                   FR
  );
} // namespace applications::exahype2::exaskred::riemann

#include "AugmentedState.cpph"
