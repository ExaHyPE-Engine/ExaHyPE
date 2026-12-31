// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "exahype2/particles/Forces.h"
#include "exahype2/particles/ParticleSet.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/la/Vector.h"

TARGET_DECLARE
namespace exahype2::particles {
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr exahype2::particles::State advancePartialStep(
    const exahype2::particles::State& current,
    double                            timeStepSize,
    double                            stepFraction
  );

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr exahype2::particles::State advancePartialStepWithBase(
    const exahype2::particles::State& base,
    const exahype2::particles::State& update,
    double                            timeStepSize,
    double                            factor
  );

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr exahype2::particles::State advanceSemiImplicitPartialStep(
    const exahype2::particles::State& current,
    double                            timeStepSize,
    double                            stepFraction
  );

  template <typename Interpolation>
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD tarch::la::Vector<DIMENSIONS, double> advance(
    exahype2::particles::Particle&               particle,
    const exahype2::particles::Forces&           forces,
    double                                       timeStepSize,
    const Interpolation&                         interpolateAt,
    const tarch::la::Vector<DIMENSIONS, double>& domainOffset,
    const tarch::la::Vector<DIMENSIONS, double>& domainSize
  );

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr bool isPeriodic(int periodicAxes, int axis);

  INLINE_METHOD GPU_CALLABLE_METHOD void reflectAtWalls(
    exahype2::particles::Particle&               particle,
    tarch::la::Vector<DIMENSIONS, double>&       position,
    double                                       dampingFactor,
    const tarch::la::Vector<DIMENSIONS, double>& domainOffset,
    const tarch::la::Vector<DIMENSIONS, double>& domainSize,
    int                                          periodicAxes
  );

  INLINE_METHOD GPU_CALLABLE_METHOD void wrapIntoDomain(
    tarch::la::Vector<DIMENSIONS, double>&       position,
    const tarch::la::Vector<DIMENSIONS, double>& domainOffset,
    const tarch::la::Vector<DIMENSIONS, double>& domainSize,
    int                                          periodicAxes
  );
} // namespace exahype2::particles
TARGET_DECLARE_END

#include "exahype2/particles/Integration.cpph"
