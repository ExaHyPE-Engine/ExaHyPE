// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "exahype/RefinementCommand.h"
#include "peano/RefinementRequest.h"
#include "tarch/Span.h"

namespace peano {
  class CellConnectivity;
} // namespace peano

namespace exahype {
  class RefinementRequests;
} // namespace exahype

/**
 * Merged refinement votes of all solvers, one per cell slot. A refine vote refines its cell. The
 * erase votes of all children of one parent erase the parent.
 */
class exahype::RefinementRequests final {
public:
  void clear(int numberOfSlots);

  void merge(const std::vector<exahype::RefinementCommand>& commands, tarch::Span<const int> cells);
  void merge(exahype::RefinementCommand command, tarch::Span<const int> cells);

  [[nodiscard]] std::vector<peano::RefinementRequest> getRefinementRequests(
    const peano::CellConnectivity& cellConnectivity
  ) const;

  [[nodiscard]] std::vector<peano::RefinementRequest> getLocalRefinementRequests(
    const peano::CellConnectivity& cellConnectivity
  ) const;

  [[nodiscard]] static std::vector<peano::RefinementRequest> gatherRefinementRequests(
    std::vector<peano::RefinementRequest> requests
  );

private:
  static constexpr std::uint8_t NoVote = 255;

  std::vector<std::uint8_t> _votes{};
};
