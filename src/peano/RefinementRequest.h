// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/CompilerSpecificSettings.h"
#include "tarch/la/Vector.h"

namespace peano {
  struct RefinementRequest;
} // namespace peano

/**
 * A request to refine or to erase the cell at a level and lattice position.
 */
struct peano::RefinementRequest {
public:
  enum class RefinementControl : std::uint8_t { Refine = 0, Erase = 1 };

  std::uint8_t refinementControl{static_cast<std::uint8_t>(RefinementControl::Refine)};

  std::int32_t level{0};

  tarch::la::Vector<DIMENSIONS, int> latticeIndex{0};

  RefinementRequest() noexcept = default;

  [[nodiscard]] INLINE_METHOD RefinementControl getRefinementControl() const noexcept;
  INLINE_METHOD void setRefinementControl(RefinementControl value) noexcept;

  [[nodiscard]] std::string toString() const;

  bool operator<(const RefinementRequest& other) const noexcept;
  bool operator==(const RefinementRequest& other) const noexcept;
};

std::ostream& operator<<(std::ostream& out, const peano::RefinementRequest& request);

#include "peano/RefinementRequest.cpph"
