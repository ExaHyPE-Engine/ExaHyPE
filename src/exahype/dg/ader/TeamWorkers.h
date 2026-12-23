// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/accelerator/ParallelFor.h"

namespace exahype::dg::ader {
  struct TeamWorkers;
} // namespace exahype::dg::ader

TARGET_DECLARE
/**
 * The threads that run the predictor of one cell. A team of teamThreads threads runs groups
 * cells at once, threads threads per cell. hasCell is false on a thread whose group lies beyond the
 * last cell. Such a thread takes part in every barrier and computes nothing.
 */
struct exahype::dg::ader::TeamWorkers final {
  int                                   thread{0};
  int                                   threads{1};
  int                                   teamThread{0};
  int                                   teamThreads{1};
  int                                   group{0};
  int                                   groups{1};
  bool                                  hasCell{true};
  const tarch::accelerator::TeamHandle* team{nullptr};
  unsigned char*                        scratch{nullptr};
};

namespace exahype::dg::ader {
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD exahype::dg::ader::TeamWorkers getWorkers(
    const tarch::accelerator::TeamHandle& team,
    int                                   threadsPerCell
  );

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD exahype::dg::ader::TeamWorkers getWorkersWithThreadsOfTeam(
    const tarch::accelerator::TeamHandle& team,
    int                                   threadsPerCell
  );

  INLINE_METHOD GPU_CALLABLE_METHOD void teamBarrier(const exahype::dg::ader::TeamWorkers& workers);

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD bool isTrueInAnyThreadOfTeam(
    const exahype::dg::ader::TeamWorkers& workers,
    bool                                   condition
  );
} // namespace exahype::dg::ader
TARGET_DECLARE_END

#include "exahype/dg/ader/TeamWorkers.cpph"
