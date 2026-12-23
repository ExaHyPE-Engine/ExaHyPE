// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

namespace peano::topology {
  constexpr int DefaultMinimumItemsPerChunk = 4096;

  int getMaximumNumberOfChunks();
  int getNumberOfChunks(int numberOfItems, int minimumItemsPerChunk = peano::topology::DefaultMinimumItemsPerChunk);

  void runChunkedTasks(
    int                                       numberOfItems,
    const std::function<void(int, int, int)>& processRange,
    int                                       minimumItemsPerChunk = peano::topology::DefaultMinimumItemsPerChunk
  );
} // namespace peano::topology
