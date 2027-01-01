// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "ChunkedTasks.h"

#include "tarch/Assertions.h"
#include "tarch/tasking/FunctorTask.h"
#include "tarch/tasking/Runtime.h"
#include "tarch/tasking/TaskGraph.h"

int
peano4::topology::getMaxNumberOfChunks() {
  return 2 * std::max(tarch::tasking::Runtime::getInstance().getNumberOfThreads(), 1) + 1;
}

int
peano4::topology::getNumberOfChunks(const int numberOfItems, const int minItemsPerChunk) {
  ASSERTION(numberOfItems >= 0, numberOfItems);
  ASSERTION(minItemsPerChunk > 0, minItemsPerChunk);
  const int numberOfThreads = tarch::tasking::Runtime::getInstance().getNumberOfThreads();
  if (numberOfThreads <= 1) {
    return 1;
  }
  return std::min(2 * numberOfThreads, std::max(1, numberOfItems / minItemsPerChunk));
}

void
peano4::topology::runChunkedTasks(
  const int                                 numberOfItems,
  const std::function<void(int, int, int)>& processRange,
  const int                                 minItemsPerChunk
) {
  const int numberOfChunks = peano4::topology::getNumberOfChunks(numberOfItems, minItemsPerChunk);
  ASSERTION(numberOfChunks >= 1 and numberOfChunks < peano4::topology::getMaxNumberOfChunks(), numberOfChunks);
  if (numberOfChunks <= 1) {
    processRange(0, 0, numberOfItems);
    return;
  }
  std::vector<char>  completionTokens(numberOfChunks);
  std::vector<void*> tokenAddresses(numberOfChunks);
  for (int chunkNumber = 0; chunkNumber < numberOfChunks; chunkNumber++) {
    const int begin = static_cast<int>(static_cast<std::int64_t>(numberOfItems) * chunkNumber / numberOfChunks);
    const int end   = static_cast<int>(static_cast<std::int64_t>(numberOfItems) * (chunkNumber + 1) / numberOfChunks);
    tokenAddresses[chunkNumber] = &completionTokens[chunkNumber];
    tarch::tasking::spawnTask(
      new tarch::tasking::FunctorTask([chunkNumber, begin, end, &processRange]() {
        processRange(chunkNumber, begin, end);
      }),
      {},
      {tokenAddresses[chunkNumber]}
    );
  }
  tarch::tasking::waitForDependencies(tokenAddresses);
}
