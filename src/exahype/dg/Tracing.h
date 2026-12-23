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
namespace exahype::dg {
  template <int NodesPerAxis, int NumberOfData, typename Storage, int... FieldIndices>
  INLINE_METHOD GPU_CALLABLE_METHOD void interpolateFields(
    exahype::particles::InterpolationScheme      scheme,
    const tarch::la::Vector<DIMENSIONS, double>& centre,
    const tarch::la::Vector<DIMENSIONS, double>& width,
    const double* NOALIAS                        quadratureNodes,
    const Storage* NOALIAS                       Q,
    const tarch::la::Vector<DIMENSIONS, double>& position,
    exahype::particles::Particle&                particle
  );

  template <int NodesPerAxis, int NumberOfData, typename Storage, int... FieldIndices>
  INLINE_METHOD GPU_CALLABLE_METHOD void interpolateFields(
    exahype::particles::FieldList<FieldIndices...> fields,
    exahype::particles::InterpolationScheme        scheme,
    const tarch::la::Vector<DIMENSIONS, double>&   centre,
    const tarch::la::Vector<DIMENSIONS, double>&   width,
    const double* NOALIAS                          quadratureNodes,
    const Storage* NOALIAS                         Q,
    const tarch::la::Vector<DIMENSIONS, double>&   position,
    exahype::particles::Particle&                  particle
  );

  template <int... Fields>
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD bool listsValue(
    exahype::particles::FieldList<Fields...> fields,
    int                                      value
  );

  template <int NodesPerAxis, typename Storage>
  INLINE_METHOD GPU_CALLABLE_METHOD double evaluateFacePolynomial(
    const tarch::la::Vector<DIMENSIONS, double>& faceCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellWidth,
    int                                          normal,
    const double* NOALIAS                        quadratureNodes,
    int                                          valuesPerNode,
    const Storage* NOALIAS                       values,
    const tarch::la::Vector<DIMENSIONS, double>& position,
    int                                          value
  );
} // namespace exahype::dg
TARGET_DECLARE_END

namespace exahype::dg {
  template <int NodesPerAxis, int NumberOfData, int NumberOfParticleData, typename Fields, typename Pool>
  struct TraceFaceValues;

  template <int NodesPerAxis, int NumberOfData, int NumberOfParticleData, typename Fields, typename Pool>
  struct TraceParticles;

  template <int NodesPerAxis, int NumberOfData, int NumberOfParticleData, int... DifferenceFields, typename Pool>
  INLINE_METHOD void traceFaceValues(
    const peano::CellConnectivity&                         cellConnectivity,
    const Pool&                                            faceStates,
    const double* NOALIAS                                  quadratureNodes,
    exahype::particles::ParticleSet<NumberOfParticleData>& particles,
    int                                                    normal,
    double                                                 position
  );

  template <int NodesPerAxis, int NumberOfData, int NumberOfParticleData, int... FieldIndices, typename Pool>
  INLINE_METHOD void traceParticles(
    const peano::CellConnectivity&                         cellConnectivity,
    const Pool&                                            solution,
    const double* NOALIAS                                  quadratureNodes,
    double                                                 timeStepSize,
    exahype::particles::ParticleSet<NumberOfParticleData>& particles,
    const exahype::particles::Forces&                      forces,
    const tarch::la::Vector<DIMENSIONS, double>&           domainOffset,
    const tarch::la::Vector<DIMENSIONS, double>&           domainWidth,
    int                                                    periodicAxes
  );
} // namespace exahype::dg

TARGET_DECLARE
/**
 * Writes the face values at the position of one particle on the plane into the particle. A field
 * of Fields receives the jump across the face, every other field the average of both sides.
 */
template <int NodesPerAxis, int NumberOfData, int NumberOfParticleData, typename Fields, typename Pool>
struct exahype::dg::TraceFaceValues final {
  peano::CellConnectivity                                   cellConnectivity{};
  typename Pool::ConstView                                  faceStates{};
  const double*                                             quadratureNodes{nullptr};
  exahype::particles::ParticleSetView<NumberOfParticleData> particles{};
  int                                                       normal{0};
  double                                                    position{0.0};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int index) const;
};

/**
 * Interpolates the fields of Fields to one particle and moves the particle by timeStepSize. With
 * samplesOnly the kernel stops after the interpolation.
 */
template <int NodesPerAxis, int NumberOfData, int NumberOfParticleData, typename Fields, typename Pool>
struct exahype::dg::TraceParticles final {
  peano::CellConnectivity                                   cellConnectivity{};
  typename Pool::ConstView                                  solution{};
  const double*                                             quadratureNodes{nullptr};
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

#include "exahype/dg/Tracing.cpph"
