// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "exahype/particles/Forces.h"
#include "exahype/particles/ParticleSet.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/la/Vector.h"

TARGET_DECLARE
namespace exahype::particles {
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD exahype::particles::State advancePartialStep(
    const exahype::particles::State& current,
    double                            timeStepSize,
    double                            stepFraction
  );

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD exahype::particles::State advancePartialStepWithBase(
    const exahype::particles::State& base,
    const exahype::particles::State& update,
    double                            timeStepSize,
    double                            factor
  );

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD exahype::particles::State advanceSemiImplicitPartialStep(
    const exahype::particles::State& current,
    double                            timeStepSize,
    double                            stepFraction
  );

  template <typename Interpolation>
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD tarch::la::Vector<DIMENSIONS, double> advance(
    exahype::particles::Particle&               particle,
    const exahype::particles::Forces&           forces,
    double                                       timeStepSize,
    const Interpolation&                         interpolateAt,
    const tarch::la::Vector<DIMENSIONS, double>& domainOffset,
    const tarch::la::Vector<DIMENSIONS, double>& domainWidth
  );

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD bool isPeriodic(int periodicAxes, int axis);

  INLINE_METHOD GPU_CALLABLE_METHOD void reflectAtWalls(
    exahype::particles::Particle&               particle,
    tarch::la::Vector<DIMENSIONS, double>&       position,
    double                                       dampingFactor,
    const tarch::la::Vector<DIMENSIONS, double>& domainOffset,
    const tarch::la::Vector<DIMENSIONS, double>& domainWidth,
    int                                          periodicAxes
  );

  INLINE_METHOD GPU_CALLABLE_METHOD void wrapIntoDomain(
    tarch::la::Vector<DIMENSIONS, double>&       position,
    const tarch::la::Vector<DIMENSIONS, double>& domainOffset,
    const tarch::la::Vector<DIMENSIONS, double>& domainWidth,
    int                                          periodicAxes
  );
} // namespace exahype::particles
TARGET_DECLARE_END

#include "exahype/particles/Integration.cpph"
