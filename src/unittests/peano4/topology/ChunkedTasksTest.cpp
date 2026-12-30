// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "peano4/topology/ChunkedTasks.h"

#include "tarch/tasking/Runtime.h"
#include "tarch/testing/UnitTest.h"

UNIT_TEST("Chunked tasks visit every item of a range once, in contiguous ascending chunks below the chunk bound") {
  GIVEN("A range of 10000 items and the chunk minimum 64") {
    constexpr int NumberOfItems    = 10000;
    constexpr int MinItemsPerChunk = 64;

    WHEN("The range runs as chunked tasks and every chunk counts the visits of its items and stores its range") {
      const int                        maxNumberOfChunks = peano4::topology::getMaxNumberOfChunks();
      std::vector<std::atomic<int>>    numberOfVisitsOfItem(NumberOfItems);
      std::vector<std::pair<int, int>> rangeOfChunk(maxNumberOfChunks, {-1, -1});
      std::atomic<int>                 numberOfChunks{0};
      std::atomic<int>                 numberOfChunksBeyondTheBound{0};
      peano4::topology::runChunkedTasks(
        NumberOfItems,
        [&](const int chunkNumber, const int begin, const int end) {
          if (chunkNumber < 0 or chunkNumber >= maxNumberOfChunks) {
            numberOfChunksBeyondTheBound++;
            return;
          }
          rangeOfChunk[chunkNumber] = {begin, end};
          numberOfChunks++;
          for (int itemNumber = begin; itemNumber < end; itemNumber++) {
            numberOfVisitsOfItem[itemNumber]++;
          }
        },
        MinItemsPerChunk
      );

      THEN("Every chunk number stays below the bound and the number of chunks follows the chunk minimum") {
        VALIDATE_EQUALS(numberOfChunksBeyondTheBound.load(), 0, maxNumberOfChunks);
        VALIDATE_EQUALS(numberOfChunks.load(), peano4::topology::getNumberOfChunks(NumberOfItems, MinItemsPerChunk));
      }

      THEN("Every item receives one visit and the chunks tile the range in ascending order") {
        for (int itemNumber = 0; itemNumber < NumberOfItems; itemNumber++) {
          VALIDATE_EQUALS(numberOfVisitsOfItem[itemNumber].load(), 1, itemNumber);
        }
        int expectedBegin = 0;
        for (int chunkNumber = 0; chunkNumber < numberOfChunks; chunkNumber++) {
          VALIDATE_EQUALS(rangeOfChunk[chunkNumber].first, expectedBegin, chunkNumber);
          VALIDATE(rangeOfChunk[chunkNumber].second > rangeOfChunk[chunkNumber].first, chunkNumber);
          expectedBegin = rangeOfChunk[chunkNumber].second;
        }
        VALIDATE_EQUALS(expectedBegin, NumberOfItems);
      }
    }
  }
}

UNIT_TEST("The number of chunks grows from one for a short range to two per thread for a long range") {
  GIVEN("The default chunk minimum and the chunks of two minimums and of a long range for the running threads") {
    constexpr int MinItemsPerChunk            = peano4::topology::DefaultMinItemsPerChunk;
    const int     numberOfThreads             = tarch::tasking::Runtime::getInstance().getNumberOfThreads();
    const int     numberOfChunksOfTwoMinimums = numberOfThreads > 1 ? 2 : 1;
    const int     numberOfChunksOfLongRange   = numberOfThreads > 1 ? 2 * numberOfThreads : 1;

    WHEN("The test counts the chunks of an empty range, of ranges below and at two minimums and of 1000 minimums") {
      const int numberOfChunksOfEmptyRange       = peano4::topology::getNumberOfChunks(0);
      const int numberOfChunksBelowTwoMinimums   = peano4::topology::getNumberOfChunks(2 * MinItemsPerChunk - 1);
      const int numberOfChunksAtTwoMinimums      = peano4::topology::getNumberOfChunks(2 * MinItemsPerChunk);
      const int numberOfChunksAtTwoSmallMinimums = peano4::topology::getNumberOfChunks(64, 32);
      const int numberOfChunksOfThousandMinimums = peano4::topology::getNumberOfChunks(1000 * MinItemsPerChunk);

      THEN("Every number matches its range and the running threads and the long range stays below the chunk bound") {
        VALIDATE_EQUALS(numberOfChunksOfEmptyRange, 1);
        VALIDATE_EQUALS(numberOfChunksBelowTwoMinimums, 1);
        VALIDATE_EQUALS(numberOfChunksAtTwoMinimums, numberOfChunksOfTwoMinimums);
        VALIDATE_EQUALS(numberOfChunksAtTwoSmallMinimums, numberOfChunksOfTwoMinimums);
        VALIDATE_EQUALS(numberOfChunksOfThousandMinimums, numberOfChunksOfLongRange);
        VALIDATE(numberOfChunksOfLongRange < peano4::topology::getMaxNumberOfChunks(), numberOfChunksOfLongRange);
      }
    }
  }
}

UNIT_TEST("A range below two chunk minimums runs as one chunk in the calling thread") {
  GIVEN("A range of 100 items and the number of the calling thread") {
    constexpr int NumberOfItems = 100;
    const int     callingThread = tarch::tasking::Runtime::getInstance().getThreadNumber();

    WHEN("The range runs as chunked tasks and every chunk stores its number, its range and its thread") {
      std::vector<int> chunkNumbers;
      int              firstBegin  = -1;
      int              firstEnd    = -1;
      int              chunkThread = -1;
      peano4::topology::runChunkedTasks(NumberOfItems, [&](const int chunkNumber, const int begin, const int end) {
        chunkNumbers.push_back(chunkNumber);
        firstBegin  = begin;
        firstEnd    = end;
        chunkThread = tarch::tasking::Runtime::getInstance().getThreadNumber();
      });

      THEN("One chunk with the number zero covers the whole range in the calling thread") {
        for (const int chunkNumber : chunkNumbers) {
          VALIDATE_EQUALS(chunkNumber, 0);
        }
        VALIDATE_EQUALS(static_cast<int>(chunkNumbers.size()), 1);
        VALIDATE_EQUALS(firstBegin, 0);
        VALIDATE_EQUALS(firstEnd, NumberOfItems);
        VALIDATE_EQUALS(chunkThread, callingThread);
      }
    }
  }
}

UNIT_TEST("An empty range calls the chunk body once with an empty range") {
  GIVEN("A range of zero items") {
    constexpr int NumberOfItems = 0;

    WHEN("The range runs as chunked tasks and every chunk stores its number and counts its items") {
      std::vector<int> chunkNumbers;
      int              numberOfVisitedItems = 0;
      peano4::topology::runChunkedTasks(NumberOfItems, [&](const int chunkNumber, const int begin, const int end) {
        chunkNumbers.push_back(chunkNumber);
        numberOfVisitedItems += end - begin;
      });

      THEN("One chunk with the number zero runs over zero items") {
        for (const int chunkNumber : chunkNumbers) {
          VALIDATE_EQUALS(chunkNumber, 0);
        }
        VALIDATE_EQUALS(static_cast<int>(chunkNumbers.size()), 1);
        VALIDATE_EQUALS(numberOfVisitedItems, 0);
      }
    }
  }
}
