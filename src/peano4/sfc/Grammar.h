// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"

namespace peano4::sfc {
  struct Grammar;

  template <class NonTerminal, int NumberOfChildren>
  struct Production;
} // namespace peano4::sfc

TARGET_DECLARE
struct peano4::sfc::Grammar {
  enum Step : std::uint8_t { Left, Right, Down, Up, Back, Front };

  INLINE_METHOD static constexpr int getAxis(Step step);
  INLINE_METHOD static constexpr int getDirection(Step step);

  template <class NonTerminal, class... Symbols>
  INLINE_METHOD static constexpr peano4::sfc::Production<NonTerminal, (sizeof...(Symbols) + 1) / 2> production(
    NonTerminal leftHandSide,
    Symbols... symbols
  );

private:
  template <std::size_t Position, class NonTerminal, int NumberOfChildren>
  INLINE_METHOD static constexpr void placeSymbols(peano4::sfc::Production<NonTerminal, NumberOfChildren>& result);

  template <std::size_t Position, class NonTerminal, int NumberOfChildren, class Symbol, class... Symbols>
  INLINE_METHOD static constexpr void placeSymbols(
    peano4::sfc::Production<NonTerminal, NumberOfChildren>& result,
    Symbol                                                  symbol,
    Symbols... symbols
  );
};

template <class NonTerminal, int NumberOfChildren>
struct peano4::sfc::Production final {
  NonTerminal                                                  leftHandSide{};
  std::array<NonTerminal, NumberOfChildren>                    children{};
  std::array<peano4::sfc::Grammar::Step, NumberOfChildren - 1> steps{};
};
TARGET_DECLARE_END

#include "peano4/sfc/Grammar.cpph"
