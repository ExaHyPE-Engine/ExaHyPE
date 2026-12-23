// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/accelerator/CompileTarget.h"

namespace applications::exaskred::forcing {
  INLINE_METHOD GPU_CALLABLE_METHOD double getCoriolisParameterOnSphere(
    double latitudeInDegrees,
    double angularVelocity
  );

  INLINE_METHOD GPU_CALLABLE_METHOD double getManningFriction(
    double waterHeight,
    double momentumX,
    double momentumY,
    double gravity,
    double manningCoefficient,
    double minimumWaterHeight
  );
} // namespace applications::exaskred::forcing

#include "Forcing.cpph"
