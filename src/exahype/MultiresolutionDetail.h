// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "exahype/RefinementCommand.h"
#include "peano/CellConnectivity.h"
#include "peano/Constants.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"

TARGET_DECLARE
namespace exahype {
  /**
   * Hysteresis ratio between the refine and the erase threshold of the detail criterion. The
   * detail of an affine fit shrinks by this factor from one level to the next.
   */
  constexpr double DefaultCoarsenSafetyFactor{peano::power(peano::SubdivisionFactor, 2)};

  INLINE_METHOD GPU_CALLABLE_METHOD exahype::RefinementCommand getRefinementCommandFromDetail(
    double detail,
    double eps                 = 1.0e-2,
    double coarsenSafetyFactor = exahype::DefaultCoarsenSafetyFactor
  );
} // namespace exahype
TARGET_DECLARE_END

namespace exahype {
  template <std::size_t NumberOfVolumesPerAxis>
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr std::array<double, NumberOfVolumesPerAxis>
  getVolumeCentresInUnitInterval();

  template <std::size_t NumberOfNodesPerAxis, typename Value, typename Indicator>
  INLINE_METHOD GPU_CALLABLE_METHOD double computeMultiresolutionDetail(
    const Value* NOALIAS                            Q,
    const std::array<double, NumberOfNodesPerAxis>& nodesInUnitInterval,
    int                                             numberOfUnknownsPlusAuxiliaryVariables,
    const Indicator&                                indicator,
    double                                          floor = 1.0e-12
  );

  template <std::size_t NumberOfNodesPerAxis, typename Value, typename... Indicators>
  INLINE_METHOD GPU_CALLABLE_METHOD exahype::RefinementCommand refineOnDetail(
    const Value*                                    Q,
    const std::array<double, NumberOfNodesPerAxis>& nodesInUnitInterval,
    int                                             numberOfUnknownsPlusAuxiliaryVariables,
    double                                          eps,
    double                                          coarsenSafetyFactor,
    const Indicators&... indicators
  );
} // namespace exahype

#include "exahype/MultiresolutionDetail.cpph"
