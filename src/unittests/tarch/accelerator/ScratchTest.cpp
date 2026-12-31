// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "tarch/accelerator/Scratch.h"

#include "tarch/accelerator/Buffer.h"
#include "tarch/accelerator/Device.h"
#include "tarch/accelerator/ParallelFor.h"
#include "tarch/accelerator/ParallelReduce.h"
#include "tarch/accelerator/Range.h"
#include "tarch/accelerator/Reducer.h"
#include "tarch/accelerator/accelerator.h"
#include "tarch/testing/UnitTest.h"

#include <omp.h>

namespace {
  TARGET_DECLARE
  constexpr int ChunkSize = 4;

  struct CountScratchViolation final {
    int* memory{nullptr};
    int  numberOfChunks{0};

    INLINE_METHOD GPU_CALLABLE_METHOD void operator()(const int workItem, int& accumulator) const {
      const int chunk = tarch::accelerator::getScratchChunk(workItem);
      if (chunk < 0 or chunk >= numberOfChunks) {
        accumulator++;
        return;
      }
      int* const own = memory + chunk * ChunkSize;
      for (int entry = 0; entry < ChunkSize; entry++) {
        own[entry] = workItem + entry;
      }
      for (int entry = 0; entry < ChunkSize; entry++) {
        if (own[entry] != workItem + entry) {
          accumulator++;
        }
      }
    }
  };
  TARGET_DECLARE_END

  int getNumberOfScratchViolations(const int numberOfWorkItems, const int numberOfChunks, int* const memory) {
    int numberOfScratchViolations = 0;
    tarch::accelerator::parallelReduce(
      tarch::accelerator::Range(numberOfWorkItems),
      CountScratchViolation{memory, numberOfChunks},
      tarch::accelerator::Sum<int>{numberOfScratchViolations}
    );
    return numberOfScratchViolations;
  }
} // namespace

UNIT_TEST("Every work item gets a chunk below the number of chunks and reads back what it writes into it") {
  GIVEN("A dispatch of 1000 work items") {
    constexpr int NumberOfWorkItems = 1000;

    WHEN("The host computes the number of chunks of this dispatch and of an empty dispatch") {
      const int numberOfChunks       = tarch::accelerator::getNumberOfScratchChunks(NumberOfWorkItems);
      const int numberOfChunksOfNone = tarch::accelerator::getNumberOfScratchChunks(0);

      THEN("The dispatch receives at least one chunk and the empty dispatch zero chunks or the same number") {
        VALIDATE(numberOfChunks >= 1);
        VALIDATE(numberOfChunksOfNone == 0 or numberOfChunksOfNone == numberOfChunks);
      }

      AND_WHEN("Every work item writes into its chunk of a device scratch buffer and reads the chunk back") {
        tarch::accelerator::Buffer<int> scratch{tarch::MemoryLocation::Device};
        scratch.allocate(static_cast<std::size_t>(numberOfChunks) * ChunkSize);
        const int numberOfScratchViolations =
          getNumberOfScratchViolations(NumberOfWorkItems, numberOfChunks, scratch.getData());

        THEN("Every work item stays inside its chunk") { VALIDATE_EQUALS(numberOfScratchViolations, 0); }
      }
    }
  }
}

UNIT_TEST("The chunks cover the team of the enclosing parallel region even when a nested region would run one thread") {
  GIVEN("A dispatch of 1000 work items") {
    constexpr int NumberOfWorkItems = 1000;

    WHEN("The host computes the number of chunks while a nested region would run one thread") {
      const int maxNumberOfThreads = omp_get_max_threads();
      omp_set_num_threads(1);
      const int numberOfChunks = tarch::accelerator::getNumberOfScratchChunks(NumberOfWorkItems);
      omp_set_num_threads(maxNumberOfThreads);

      AND_WHEN("Every work item writes into its chunk of a device scratch buffer and reads the chunk back") {
        tarch::accelerator::Buffer<int> scratch{tarch::MemoryLocation::Device};
        scratch.allocate(static_cast<std::size_t>(numberOfChunks) * ChunkSize);
        const int numberOfScratchViolations =
          getNumberOfScratchViolations(NumberOfWorkItems, numberOfChunks, scratch.getData());

        THEN("Every work item stays inside its chunk") { VALIDATE_EQUALS(numberOfScratchViolations, 0); }
      }
    }
  }
}

UNIT_TEST(
  "A dispatch runs at least one team, at most one team per work item and on a device at most its resident teams"
) {
  GIVEN("The threads of a default team and twice the number of teams that the device keeps resident at once") {
    const int threadsPerTeam = tarch::accelerator::getThreadsPerTeam(tarch::accelerator::TeamRange::BackendDefault);
    const int numberOfConcurrentTeams =
      tarch::accelerator::Device::getInstance().getNumberOfConcurrentThreads() / threadsPerTeam;
    const int numberOfWorkItems = 2 * std::max(1, numberOfConcurrentTeams);

    WHEN("The persistent teams of these work items, of zero work items and of one work item are counted") {
      const int numberOfTeams = tarch::accelerator::getNumberOfPersistentTeams(numberOfWorkItems, threadsPerTeam);
      const int numberOfTeamsOfZeroItems = tarch::accelerator::getNumberOfPersistentTeams(0, threadsPerTeam);
      const int numberOfTeamsOfOneItem   = tarch::accelerator::getNumberOfPersistentTeams(1, threadsPerTeam);

      THEN("The work items run on one team or more and on one team per work item or fewer") {
        VALIDATE(numberOfTeams >= 1 and numberOfTeams <= numberOfWorkItems, numberOfTeams, numberOfWorkItems);
        VALIDATE_EQUALS(numberOfTeamsOfZeroItems, 1);
        VALIDATE_EQUALS(numberOfTeamsOfOneItem, 1);
#if defined(PEANO_WITH_GPU_BACKEND)
        VALIDATE(numberOfTeams <= std::max(1, numberOfConcurrentTeams), numberOfTeams, numberOfConcurrentTeams);
#else
        VALIDATE_EQUALS(numberOfTeams, numberOfWorkItems);
#endif
      }
    }
  }
}
