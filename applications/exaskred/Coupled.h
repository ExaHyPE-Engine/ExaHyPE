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
  template <typename T>
  struct WaterLayer;

  template <typename T>
  struct SlideLayer;

  template <typename State>
  INLINE_METHOD GPU_CALLABLE_METHOD bool isSlideSubmerged(const State& Q, double minWaterHeight);

  template <typename State>
  INLINE_METHOD GPU_CALLABLE_METHOD double getSlideGravity(
    const State&                                                Q,
    const applications::exahype2::exaskred::landslide::Physics& physics,
    double                                                      minWaterHeight
  );

  template <typename State>
  INLINE_METHOD GPU_CALLABLE_METHOD void sanitiseDryLayers(
    const State&                                                QIn,
    State&                                                      QOut,
    const applications::exahype2::exaskred::landslide::Physics& physics,
    double                                                      minWaterHeight
  );

  template <typename State>
  INLINE_METHOD GPU_CALLABLE_METHOD void addRemovedLayersToBed(
    const State&                    Q,
    const State&                    sanitisedQ,
    WaterLayer<decltype(State::h)>& waterLayer
  );

  template <typename State>
  INLINE_METHOD GPU_CALLABLE_METHOD WaterLayer<decltype(State::h)> getWaterLayerOf(const State& Q);

  template <typename State>
  INLINE_METHOD GPU_CALLABLE_METHOD SlideLayer<decltype(State::h)> getSlideLayerOf(const State& Q);

  template <typename State, typename Flux>
  INLINE_METHOD GPU_CALLABLE_METHOD void flux(
    const State&                                                Q,
    const tarch::la::Vector<DIMENSIONS, double>&                x,
    const tarch::la::Vector<DIMENSIONS, double>&                h,
    double                                                      t,
    double                                                      dt,
    int                                                         normal,
    const applications::exahype2::exaskred::landslide::Physics& physics,
    double                                                      minWaterHeight,
    Flux&                                                       F
  );

  template <typename State>
  INLINE_METHOD GPU_CALLABLE_METHOD double maxEigenvalue(
    const State&                                                Q,
    const tarch::la::Vector<DIMENSIONS, double>&                x,
    const tarch::la::Vector<DIMENSIONS, double>&                h,
    double                                                      t,
    double                                                      dt,
    int                                                         normal,
    const applications::exahype2::exaskred::landslide::Physics& physics,
    double                                                      minWaterHeight,
    double                                                      sourceEigenvalueScaling
  );

  template <typename State, typename Difference, typename NonconservativeProduct>
  INLINE_METHOD GPU_CALLABLE_METHOD void nonconservativeProduct(
    const State&                                                Q,
    const Difference&                                           deltaQ,
    const tarch::la::Vector<DIMENSIONS, double>&                x,
    const tarch::la::Vector<DIMENSIONS, double>&                h,
    double                                                      t,
    double                                                      dt,
    int                                                         normal,
    const applications::exahype2::exaskred::landslide::Physics& physics,
    double                                                      minWaterHeight,
    NonconservativeProduct&                                     BTimesDeltaQ
  );

  template <typename State, typename Gradient, typename Source>
  INLINE_METHOD GPU_CALLABLE_METHOD void diffusiveSourceTerm(
    const State&                                                Q,
    const Gradient&                                             deltaQ,
    const tarch::la::Vector<DIMENSIONS, double>&                x,
    const tarch::la::Vector<DIMENSIONS, double>&                h,
    double                                                      t,
    double                                                      dt,
    const applications::exahype2::exaskred::landslide::Physics& physics,
    double                                                      minWaterHeight,
    Source&                                                     S
  );

  template <typename FaceStates, typename FaceFluxes>
  INLINE_METHOD GPU_CALLABLE_METHOD double solveRiemannProblem(
    const FaceStates&                                           QL,
    const FaceStates&                                           QR,
    const tarch::la::Vector<DIMENSIONS, double>&                x,
    const tarch::la::Vector<DIMENSIONS, double>&                h,
    double                                                      t,
    double                                                      dt,
    int                                                         normal,
    const applications::exahype2::exaskred::landslide::Physics& physics,
    double                                                      minWaterHeight,
    FaceFluxes&                                                 FL,
    FaceFluxes&                                                 FR
  );

  template <typename State, typename Flux>
  INLINE_METHOD GPU_CALLABLE_METHOD double solveSubcellRiemannProblem(
    const State&                                                QL,
    const State&                                                QR,
    const tarch::la::Vector<DIMENSIONS, double>&                x,
    const tarch::la::Vector<DIMENSIONS, double>&                h,
    double                                                      t,
    double                                                      dt,
    int                                                         normal,
    const applications::exahype2::exaskred::landslide::Physics& physics,
    double                                                      minWaterHeight,
    Flux&                                                       FL,
    Flux&                                                       FR
  );
} // namespace applications::exahype2::exaskred::coupled

template <typename T>
struct applications::exahype2::exaskred::coupled::WaterLayer final {
  T                                h{};
  tarch::la::Vector<DIMENSIONS, T> hu{};
  T                                b{};
};

template <typename T>
struct applications::exahype2::exaskred::coupled::SlideLayer final {
  T                                h{};
  tarch::la::Vector<DIMENSIONS, T> hu{};
  T                                z{};
  T                                waterHeight{};
};

#include "Coupled.cpph"
