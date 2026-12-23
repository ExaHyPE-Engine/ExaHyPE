// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "PDE.h"

#include "tarch/accelerator/CompileTarget.h"
#include "tarch/la/Vector.h"

namespace examples::aderdg::grmhd {
  INLINE_METHOD GPU_CALLABLE_METHOD void evaluateKerrSchildMetric(
    const tarch::la::Vector<DIMENSIONS, double>& x,
    double*                                      lapse,
    double*                                      rootDeterminant,
    double*                                      shift,
    double (&gCov)[3][3]
  );

  INLINE_METHOD GPU_CALLABLE_METHOD void setMichelAccretionPrimitives(
    const tarch::la::Vector<DIMENSIONS, double>& x,
    double*                                      V
  );

  INLINE_METHOD GPU_CALLABLE_METHOD void setMichelAccretionState(
    const tarch::la::Vector<DIMENSIONS, double>& x,
    double                                       t,
    double*                                      Q
  );

  INLINE_METHOD GPU_CALLABLE_METHOD void setAlfvenWaveState(
    const tarch::la::Vector<DIMENSIONS, double>& x,
    double                                       t,
    double*                                      Q
  );
} // namespace examples::aderdg::grmhd

#include "InitialData.cpph"
