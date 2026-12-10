// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "peano4/CellConnectivity.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/Span.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/accelerator/ParallelFor.h"

#include <concepts>

namespace exahype2 {
  template <typename Operation>
  struct ForEachLevelJump;

  template <typename Operation>
  struct ForEachLevelJumpInTeam;

  /**
   * Holds for an operation that runs every level jump on one team of getTeamThreads() threads with
   * getTeamScratchBytes() bytes of team scratch.
   */
  template <typename Operation>
  concept RunsLevelJumpInTeam = requires(
    const Operation&                      operation,
    const peano4::LevelJump&              levelJump,
    const tarch::accelerator::TeamHandle& team
  ) {
    { Operation::getTeamThreads() } -> std::same_as<int>;
    { Operation::getTeamScratchBytes() } -> std::same_as<int>;
    operation(levelJump, team);
  };

  INLINE_METHOD bool containsIntermediateFace(
    const peano4::CellConnectivity& cellConnectivity,
    peano4::Adjacency               adjacency,
    int                             level
  );

  template <typename Operation>
  INLINE_METHOD void dispatchLevelJumps(tarch::Span<const peano4::LevelJump> levelJumps, const Operation& operation);

  template <typename Operation>
  INLINE_METHOD void interpolateCoarseFaces(
    const peano4::CellConnectivity& cellConnectivity,
    peano4::Adjacency               adjacency,
    const Operation&                operation
  );

  template <typename Operation>
  INLINE_METHOD void restrictFineFaces(
    const peano4::CellConnectivity& cellConnectivity,
    peano4::Adjacency               adjacency,
    const Operation&                operation
  );

  template <typename Operation>
  INLINE_METHOD void restrictFineFaces(const peano4::CellConnectivity& cellConnectivity, const Operation& operation);
} // namespace exahype2

TARGET_DECLARE
template <typename Operation>
struct exahype2::ForEachLevelJump final {
  tarch::Span<const peano4::LevelJump> levelJumps{};
  Operation                            operation{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int entry) const;
};

template <typename Operation>
struct exahype2::ForEachLevelJumpInTeam final {
  tarch::Span<const peano4::LevelJump> levelJumps{};
  Operation                            operation{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int entry, const tarch::accelerator::TeamHandle& team) const;
};
TARGET_DECLARE_END

#include "exahype2/LevelJumps.cpph"
