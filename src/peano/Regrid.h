// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "peano/CellConnectivity.h"

namespace peano {
  struct Prolongation;
  struct Restriction;
  struct TransferredCell;
  struct RankTransfer;
  struct Regrid;
} // namespace peano

/**
 * Fills the new slot of one child from the old slot of its parent.
 */
struct peano::Prolongation final {
  int parentSlot{-1};
  int childSlot{-1};
  int childPosition{0};
};

/**
 * Fills the new slot of one parent from the old slots of its children in linearised order.
 */
struct peano::Restriction final {
  int parentSlot{-1};
  int childSlots[peano::ChildrenPerCell]{};
};

/**
 * The old slots a rank reads one sent cell from: The cell's own slot, its parent's slot or its
 * children's slots. Exactly one of the three is valid.
 */
struct peano::TransferredCell final {
  int keptSlot{-1};
  int parentSlot{-1};
  int childPosition{0};
  int childSlots[peano::ChildrenPerCell]{};
};

/**
 * The cells this rank sends to a partner rank and the slots it receives from that rank. Both lists
 * are sorted by level and lattice position. Both ranks therefore derive the same order.
 */
struct peano::RankTransfer final {
  int                                  rank{-1};
  std::vector<peano::TransferredCell> sentCells{};
  std::vector<int>                     receivedSlots{};
};

/**
 * The slot moves of one regrid. A prolongation, a restriction or a receive fills every new slot
 * outside the slots of the kept cells. A new slot never reuses a slot freed in the same regrid.
 */
struct peano::Regrid final {
  int                               oldNumberOfSlots{0};
  int                               newNumberOfSlots{0};
  std::vector<peano::Prolongation> prolongations{};
  std::vector<peano::Restriction>  restrictions{};
  std::vector<peano::RankTransfer> rankTransfers{};
  std::vector<int>                  freedSlots{};
  std::vector<int>                  createdSlots{};
};
