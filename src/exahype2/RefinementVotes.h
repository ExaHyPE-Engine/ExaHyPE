// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "exahype2/RefinementCommand.h"
#include "peano4/CellConnectivity.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/Span.h"
#include "tarch/accelerator/Buffer.h"
#include "tarch/accelerator/MemoryLocation.h"
#include "tarch/accelerator/accelerator.h"
#include "tarch/la/Vector.h"

namespace exahype2 {
  struct Limits;
  class RefinementRequests;
  class RefinementVotes;

  template <typename Derived, typename StoragePrecision>
  struct VoteOnGridConstruction;

  template <typename Derived, typename SolutionView>
  struct VoteOnRefinement;
} // namespace exahype2

class exahype2::RefinementVotes final {
public:
  RefinementVotes()                                        = default;
  RefinementVotes(const RefinementVotes& other)            = delete;
  RefinementVotes(RefinementVotes&& other)                 = delete;
  RefinementVotes& operator=(const RefinementVotes& other) = delete;
  RefinementVotes& operator=(RefinementVotes&& other)      = delete;
  ~RefinementVotes()                                       = default;

  template <typename Derived, typename StoragePrecision>
  INLINE_METHOD void voteOnGridConstruction(
    const peano4::CellConnectivity&            cellConnectivity,
    const exahype2::Limits&                    limits,
    exahype2::RefinementRequests&              requests,
    const typename Derived::RuntimeParameters& parameters
  );

  template <typename Derived, typename SolutionView>
  INLINE_METHOD void voteOnEveryCell(
    const peano4::CellConnectivity&            cellConnectivity,
    const SolutionView&                        solution,
    const exahype2::Limits&                    limits,
    double                                     timeStamp,
    exahype2::RefinementRequests&              requests,
    const typename Derived::RuntimeParameters& parameters
  );

  template <typename Derived, typename SolutionView>
  INLINE_METHOD void voteOnCells(
    const peano4::CellConnectivity&            cellConnectivity,
    const std::vector<int>&                    cells,
    const SolutionView&                        solution,
    const exahype2::Limits&                    limits,
    double                                     timeStamp,
    exahype2::RefinementRequests&              requests,
    const typename Derived::RuntimeParameters& parameters
  );

  INLINE_METHOD void release();
  [[nodiscard]] INLINE_METHOD tarch::AllocatedBytes getAllocatedBytes() const;

private:
  [[nodiscard]] static INLINE_METHOD bool canRefineOrErase(
    const peano4::CellConnectivity& cellConnectivity,
    const exahype2::Limits&         limits
  );

  INLINE_METHOD void reserve(int numberOfSlots);

  INLINE_METHOD void merge(
    const peano4::CellConnectivity& cellConnectivity,
    int                             numberOfVotes,
    tarch::Span<const int>          cellsOnHost,
    exahype2::RefinementRequests&   requests
  );

  tarch::accelerator::Buffer<exahype2::RefinementCommand> _commands{tarch::MemoryLocation::Device};
  std::vector<exahype2::RefinementCommand>                _commandsOnHost{};
  tarch::accelerator::Buffer<int>                         _listedCells{tarch::MemoryLocation::Device};
};

TARGET_DECLARE
namespace exahype2 {
  template <typename Derived, typename StoragePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD exahype2::RefinementCommand voteWithinAdmissibleCellSizes(
    const StoragePrecision*                      Q,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       maxAdmissibleCellSize,
    double                                       minAdmissibleCellSize,
    double                                       timeStamp,
    const typename Derived::RuntimeParameters&   parameters
  );
} // namespace exahype2

template <typename Derived, typename StoragePrecision>
struct exahype2::VoteOnGridConstruction final {
  peano4::CellConnectivity            cellConnectivity{};
  exahype2::RefinementCommand*        commands{nullptr};
  double                              maxAdmissibleCellSize{0.0};
  double                              minAdmissibleCellSize{0.0};
  typename Derived::RuntimeParameters parameters{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int entry, int& accumulator) const;
};

template <typename Derived, typename SolutionView>
struct exahype2::VoteOnRefinement final {
  peano4::CellConnectivity            cellConnectivity{};
  tarch::Span<const int>              cells{};
  SolutionView                        solution{};
  exahype2::RefinementCommand*        commands{nullptr};
  double                              maxAdmissibleCellSize{0.0};
  double                              minAdmissibleCellSize{0.0};
  double                              timeStamp{0.0};
  typename Derived::RuntimeParameters parameters{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int entry, int& accumulator) const;
};
TARGET_DECLARE_END

#include "exahype2/RefinementVotes.cpph"
