// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "peano4/CellConnectivity.h"

namespace peano4 {
  struct Interpolation;
  struct Restriction;
  struct TransferredCell;
  struct RankTransfer;
  struct Regrid;
} // namespace peano4

struct peano4::Interpolation final {
  int parentSlot{-1};
  int childSlot{-1};
  int childPosition{0};
};

struct peano4::Restriction final {
  int parentSlot{-1};
  int childSlots[peano4::ChildrenPerCell]{};
};

struct peano4::TransferredCell final {
  int keptSlot{-1};
  int parentSlot{-1};
  int childPosition{0};
  int childSlots[peano4::ChildrenPerCell]{};
};

struct peano4::RankTransfer final {
  int                                  rank{-1};
  std::vector<peano4::TransferredCell> sentCells{};
  std::vector<int>                     receivedSlots{};
};

struct peano4::Regrid final {
  int                                oldNumberOfSlots{0};
  int                                newNumberOfSlots{0};
  std::vector<peano4::Interpolation> interpolations{};
  std::vector<peano4::Restriction>   restrictions{};
  std::vector<peano4::RankTransfer>  rankTransfers{};
  std::vector<int>                   freedSlots{};
  std::vector<int>                   createdSlots{};
};
