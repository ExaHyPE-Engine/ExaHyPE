// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "exahype2/dg/limiting/LimiterStatus.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/ChunkedMemoryPool.h"
#include "tarch/accelerator/CompileTarget.h"

namespace exahype2::fv::ader {
  /**
   * The entries of the status chunk of one cell. Status holds the
   * exahype2::dg::limiting::LimiterStatus of the patch after its correction: Troubled when the patch
   * repeats its step with the fallback scheme, Halo when it takes the fallback flux on a face to such
   * a patch, and Regular otherwise. Between the prediction and the correction, PredictorDiverged
   * marks a patch with a volume whose Picard iteration diverged or stopped at its sweep limit.
   */
  enum class StatusEntry : int { Status = 0, PredictorDiverged = 1 };

  TARGET_DECLARE
  /**
   * The size of the status chunk of one cell.
   */
  constexpr int NumberOfStatusEntries = 2;
  TARGET_DECLARE_END
} // namespace exahype2::fv::ader

namespace exahype2::fv::ader {
  INLINE_METHOD void fillEveryChunk(tarch::accelerator::ChunkedMemoryPool<int>& pool, int value);
} // namespace exahype2::fv::ader

#include "exahype2/fv/ader/LimiterStatus.cpph"
