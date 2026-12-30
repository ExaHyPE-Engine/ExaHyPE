// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"

namespace exahype2::dg::limiting {
  /**
   * Orders the statuses by severity, because the limiter compares them and takes their maximum.
   */
  enum class LimiterStatus : int { Regular = 0, Halo = 1, Limited = 2, Troubled = 3 };

  enum class StatusEntry : int { Status = 0, PreviousStatus = 1, WasTroubled = 2, PredictorDiverged = 3 };

  TARGET_DECLARE
  constexpr int NumberOfSpreadRings = static_cast<int>(exahype2::dg::limiting::LimiterStatus::Troubled)
    - static_cast<int>(exahype2::dg::limiting::LimiterStatus::Halo);

  constexpr int NumberOfStatusEntries = 4;
  TARGET_DECLARE_END
} // namespace exahype2::dg::limiting

TARGET_DECLARE
namespace exahype2::dg::limiting {
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr bool runsSubcellScheme(exahype2::dg::limiting::LimiterStatus status);

  INLINE_METHOD GPU_CALLABLE_METHOD constexpr exahype2::dg::limiting::LimiterStatus mergeLimiterStatus(
    exahype2::dg::limiting::LimiterStatus left,
    exahype2::dg::limiting::LimiterStatus right
  );

  INLINE_METHOD GPU_CALLABLE_METHOD constexpr exahype2::dg::limiting::LimiterStatus spreadLimiterStatus(
    exahype2::dg::limiting::LimiterStatus neighbourStatus
  );
} // namespace exahype2::dg::limiting
TARGET_DECLARE_END

#include "exahype2/dg/limiting/LimiterStatus.cpph"
