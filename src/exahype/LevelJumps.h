// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "peano/CellConnectivity.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/Span.h"
#include "tarch/accelerator/CompileTarget.h"

namespace exahype {
  template <typename Operation>
  struct ForEachLevelJump;

  INLINE_METHOD bool containsIntermediateFace(
    const peano::CellConnectivity& cellConnectivity,
    peano::Adjacency               adjacency,
    int                            level
  );

  template <typename Operation>
  INLINE_METHOD void interpolateCoarseFaces(
    const peano::CellConnectivity& cellConnectivity,
    peano::Adjacency               adjacency,
    const Operation&               operation
  );

  template <typename Operation>
  INLINE_METHOD void restrictFineFaces(
    const peano::CellConnectivity& cellConnectivity,
    peano::Adjacency               adjacency,
    const Operation&               operation
  );

  template <typename Operation>
  INLINE_METHOD void restrictFineFaces(const peano::CellConnectivity& cellConnectivity, const Operation& operation);
} // namespace exahype

TARGET_DECLARE
template <typename Operation>
struct exahype::ForEachLevelJump final {
  tarch::Span<const peano::LevelJump> levelJumps{};
  Operation                           operation{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int entry) const;
};
TARGET_DECLARE_END

#include "exahype/LevelJumps.cpph"
