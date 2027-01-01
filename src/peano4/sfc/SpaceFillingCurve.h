// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "peano4/Constants.h"
#include "peano4/sfc/Grammar.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/la/Vector.h"

/**
 * @namespace peano4::sfc
 *
 * Contains the Peano and Hilbert space-filling curves and the grammars that derive them.
 */
namespace peano4::sfc {
  template <class CurveGrammar>
  class SpaceFillingCurve;
} // namespace peano4::sfc

TARGET_DECLARE
/**
 * Derives the order in which a space-filling curve visits the children of a cell from the grammar of the curve.
 */
template <class CurveGrammar>
class peano4::sfc::SpaceFillingCurve final {
public:
  using NonTerminal = typename CurveGrammar::NonTerminal;

  static constexpr std::string_view Name{CurveGrammar::Name};

  static constexpr int SubdivisionFactor{CurveGrammar::SubdivisionFactor};
  static constexpr int ChildrenPerCell{peano4::power(SubdivisionFactor, DIMENSIONS)};
  static constexpr int NumberOfStates{static_cast<int>(CurveGrammar::Productions.size())};

  static constexpr std::uint8_t RootState{static_cast<std::uint8_t>(CurveGrammar::StartSymbol)};

  struct Child final {
    std::uint8_t                         linearisedPosition{0};
    std::uint8_t                         state{0};
    std::array<std::uint8_t, DIMENSIONS> position{};

    [[nodiscard]] INLINE_METHOD constexpr tarch::la::Vector<DIMENSIONS, int> getPositionWithinParent() const;
  };

  using ChildSequence = std::array<Child, ChildrenPerCell>;
  using ChildOrder    = std::array<ChildSequence, NumberOfStates>;

  INLINE_METHOD static const ChildSequence& getChildren(int state);

private:
  using Position = std::array<int, DIMENSIONS>;
  using Point    = std::array<double, DIMENSIONS>;

  INLINE_METHOD static constexpr ChildOrder deriveChildOrder();

  INLINE_METHOD static constexpr bool productionsAreInSymbolOrder();
  INLINE_METHOD static constexpr bool everyProductionTilesTheCell();
  INLINE_METHOD static constexpr bool childrenConnect();

  INLINE_METHOD static constexpr std::array<Position, ChildrenPerCell> getPositions(int state);
  INLINE_METHOD static constexpr std::array<Point, NumberOfStates> getLimitPointsWithin(int child);

  static_assert(
    std::is_same_v<
      typename std::remove_cv_t<decltype(CurveGrammar::Productions)>::value_type,
      peano4::sfc::Production<NonTerminal, ChildrenPerCell>
    >,
    "Expected a rule of the space-filling curve to list as many children as a cell contains"
  );
  static_assert(
    productionsAreInSymbolOrder(),
    "Expected the space-filling curve to list each rule at the position of its symbol"
  );
  static_assert(
    everyProductionTilesTheCell(),
    "Expected a rule of the space-filling curve to visit every child of a cell once in unit steps"
  );
  static_assert(
    childrenConnect(),
    "Expected the space-filling curve to enter each child where it leaves the previous child"
  );
};
TARGET_DECLARE_END

#include "peano4/sfc/SpaceFillingCurve.cpph"
