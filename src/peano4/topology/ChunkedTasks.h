// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

namespace peano4::topology {
  constexpr int DefaultMinItemsPerChunk = 4096;

  int getMaxNumberOfChunks();
  int getNumberOfChunks(int numberOfItems, int minItemsPerChunk = peano4::topology::DefaultMinItemsPerChunk);

  void runChunkedTasks(
    int                                       numberOfItems,
    const std::function<void(int, int, int)>& processRange,
    int                                       minItemsPerChunk = peano4::topology::DefaultMinItemsPerChunk
  );
} // namespace peano4::topology
