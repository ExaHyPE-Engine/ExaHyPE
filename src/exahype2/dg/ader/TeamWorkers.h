// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/accelerator/ParallelFor.h"

namespace exahype2::dg::ader {
  struct TeamWorkers;
} // namespace exahype2::dg::ader

TARGET_DECLARE
struct exahype2::dg::ader::TeamWorkers final {
  int                                   thread{0};
  int                                   threadsPerCell{1};
  int                                   teamThread{0};
  int                                   threadsPerTeam{1};
  int                                   group{0};
  int                                   groupsPerTeam{1};
  bool                                  hasCell{true};
  const tarch::accelerator::TeamHandle* team{nullptr};
  unsigned char*                        scratch{nullptr};
};

namespace exahype2::dg::ader {
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD exahype2::dg::ader::TeamWorkers getWorkers(
    const tarch::accelerator::TeamHandle& team,
    int                                   threadsPerCell
  );

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD exahype2::dg::ader::TeamWorkers getWorkersWithThreadsOfTeam(
    const tarch::accelerator::TeamHandle& team,
    int                                   threadsPerCell
  );

  INLINE_METHOD GPU_CALLABLE_METHOD void teamBarrier(const exahype2::dg::ader::TeamWorkers& workers);

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD bool isTrueInAnyThreadOfTeam(
    const exahype2::dg::ader::TeamWorkers& workers,
    bool                                   condition
  );
} // namespace exahype2::dg::ader
TARGET_DECLARE_END

#include "exahype2/dg/ader/TeamWorkers.cpph"
