// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "exahype/particles/Forces.h"
#include "exahype/particles/ParticleSet.h"
#include "peano/CellConnectivity.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/la/Vector.h"

TARGET_DECLARE
namespace exahype::fv {
  template <int PatchSize, int NumberOfData, typename Storage>
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD double interpolatePiecewiseConstant(
    const tarch::la::Vector<DIMENSIONS, double>& centre,
    const tarch::la::Vector<DIMENSIONS, double>& width,
    const Storage* NOALIAS                       Q,
    const tarch::la::Vector<DIMENSIONS, double>& position,
    int                                          unknown
  );

  template <int PatchSize, int NumberOfData, typename Storage>
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD double interpolatePiecewiseLinear(
    const tarch::la::Vector<DIMENSIONS, double>& centre,
    const tarch::la::Vector<DIMENSIONS, double>& width,
    const Storage* NOALIAS                       Q,
    const tarch::la::Vector<DIMENSIONS, double>& position,
    int                                          unknown
  );

  template <int PatchSize, int NumberOfData, typename Storage, int... FieldIndices>
  INLINE_METHOD GPU_CALLABLE_METHOD void interpolateFields(
    exahype::particles::InterpolationScheme      scheme,
    const tarch::la::Vector<DIMENSIONS, double>& centre,
    const tarch::la::Vector<DIMENSIONS, double>& width,
    const Storage* NOALIAS                       Q,
    const tarch::la::Vector<DIMENSIONS, double>& position,
    exahype::particles::Particle&                particle
  );

  template <int PatchSize, int NumberOfData, typename Storage, int... FieldIndices>
  INLINE_METHOD GPU_CALLABLE_METHOD void interpolateFields(
    exahype::particles::FieldList<FieldIndices...> fields,
    exahype::particles::InterpolationScheme        scheme,
    const tarch::la::Vector<DIMENSIONS, double>&   centre,
    const tarch::la::Vector<DIMENSIONS, double>&   width,
    const Storage* NOALIAS                         Q,
    const tarch::la::Vector<DIMENSIONS, double>&   position,
    exahype::particles::Particle&                  particle
  );

  template <int PatchSize>
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD tarch::la::Vector<DIMENSIONS, double> clampIntoPatch(
    const tarch::la::Vector<DIMENSIONS, double>& centre,
    const tarch::la::Vector<DIMENSIONS, double>& width,
    const tarch::la::Vector<DIMENSIONS, double>& position
  );
} // namespace exahype::fv
TARGET_DECLARE_END

namespace exahype::fv {
  template <int PatchSize, int NumberOfData, int NumberOfParticleData, typename Fields, typename Pool>
  struct TraceParticles;

  template <int PatchSize, int NumberOfData, int NumberOfParticleData, int... FieldIndices, typename Pool>
  INLINE_METHOD void traceParticles(
    const peano::CellConnectivity&                         cellConnectivity,
    const Pool&                                            solution,
    double                                                 timeStepSize,
    exahype::particles::ParticleSet<NumberOfParticleData>& particles,
    const exahype::particles::Forces&                      forces,
    const tarch::la::Vector<DIMENSIONS, double>&           domainOffset,
    const tarch::la::Vector<DIMENSIONS, double>&           domainWidth,
    int                                                    periodicAxes
  );
} // namespace exahype::fv

TARGET_DECLARE
/**
 * Moves one particle through the patch of its cell: Interpolates the fields of Fields at the
 * particle position, applies the forces, advances the particle by timeStepSize, reflects it at
 * the walls of the axes that are not periodic and wraps it through the periodic ones. With
 * samplesOnly the kernel stops after the interpolation.
 */
template <int PatchSize, int NumberOfData, int NumberOfParticleData, typename Fields, typename Pool>
struct exahype::fv::TraceParticles final {
  peano::CellConnectivity                                   cellConnectivity{};
  typename Pool::ConstView                                  solution{};
  double                                                    timeStepSize{0.0};
  exahype::particles::ParticleSetView<NumberOfParticleData> particles{};
  exahype::particles::Forces                                forces{};
  tarch::la::Vector<DIMENSIONS, double>                     domainOffset{};
  tarch::la::Vector<DIMENSIONS, double>                     domainWidth{};
  int                                                       periodicAxes{0};
  bool                                                      samplesOnly{false};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int index, int& numberOfMovedParticles) const;
};
TARGET_DECLARE_END

#include "exahype/fv/Tracing.cpph"
