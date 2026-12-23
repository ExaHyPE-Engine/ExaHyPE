// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "exahype/ErrorMeasurement.h"
#include "exahype/particles/ParticleSet.h"
#include "tarch/CompilerSpecificSettings.h"

namespace exahype::particles {
  template <typename SolverType, int NumberOfData>
  INLINE_METHOD std::array<double, exahype::ErrorMeasurement::NumberOfNorms> measurePositionErrors(
    exahype::particles::ParticleSet<NumberOfData>& particles,
    double                                          timeStamp,
    double                                          timeStepSize,
    exahype::ErrorMeasurement&                     measurement,
    const typename SolverType::RuntimeParameters&   parameters
  );
} // namespace exahype::particles

#include "exahype/particles/ParticleErrorMeasurement.cpph"
