// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/CompilerSpecificSettings.h"
#include "tarch/la/Vector.h"

namespace peano::grid {
  struct GridVertex;
} // namespace peano::grid

struct peano::grid::GridVertex {
  enum class State : std::uint8_t { HangingVertex = 0, Unrefined = 1, Refined = 2 };

  std::uint8_t state{static_cast<std::uint8_t>(State::Unrefined)};

  int level{0};

#if EXAHYPE_DEBUG
  tarch::la::Vector<DIMENSIONS, double> x{};
#endif

  GridVertex() noexcept = default;

  [[nodiscard]] INLINE_METHOD State getState() const noexcept;
  INLINE_METHOD void setState(State value) noexcept;

#if EXAHYPE_DEBUG
  [[nodiscard]] INLINE_METHOD const tarch::la::Vector<DIMENSIONS, double>& getX() const noexcept;
  INLINE_METHOD void setX(const tarch::la::Vector<DIMENSIONS, double>& value) noexcept;
  [[nodiscard]] INLINE_METHOD double getX(int axis) const noexcept;
  INLINE_METHOD void setX(int axis, double value) noexcept;
#endif

  [[nodiscard]] std::string toString() const;
};

std::ostream& operator<<(std::ostream& out, const peano::grid::GridVertex& vertex);

#include "peano/grid/GridVertex.cpph"
