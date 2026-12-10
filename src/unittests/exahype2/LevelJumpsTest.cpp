// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "exahype2/LevelJumps.h"

#include "peano4/CellConnectivity.h"
#include "peano4/Constants.h"
#include "peano4/Loop.h"
#include "peano4/RefinementRequest.h"
#include "peano4/Spacetree.h"
#include "tarch/Assertions.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/Span.h"
#include "tarch/accelerator/Buffer.h"
#include "tarch/accelerator/MemoryLocation.h"
#include "tarch/accelerator/accelerator.h"
#include "tarch/la/Vector.h"
#include "tarch/mpi/Rank.h"
#include "tarch/testing/UnitTest.h"
#include "unittests/peano4/TestGrids.h"

namespace {
  /**
   * Smallest depth at which the first cell of level one covers at least three cells per axis.
   */
  constexpr int Depth = peano4::SubdivisionFactor >= 3 ? 2 : 3;

  /**
   * Builds the regular grid with the first cell of level one refined and level jumps around it.
   * The curve starts in that cell. On more than one rank the first rank then owns refined cells
   * only beside coarse cells of another rank.
   */
  const peano4::CellConnectivity& buildCellConnectivityWithLevelJumps() {
    peano4::unittests::buildRegularGrid(Depth);
    // A request refines the cells up to the ring radius around its cell. The requested cells
    // therefore stay one ring radius inside the far side of the first cell of level one.
    const int ringRadius            = (peano4::unittests::getNumberOfCellsPerAxisRefinedAroundTheCentre() - 1) / 2;
    const int requestedCellsPerAxis = peano4::power(peano4::SubdivisionFactor, Depth - 1) - ringRadius;
    ASSERTION(requestedCellsPerAxis >= 1, requestedCellsPerAxis);
    std::vector<peano4::RefinementRequest> requests;
    peano4::dForEach(requestedCellsPerAxis, [&requests](const tarch::la::Vector<DIMENSIONS, int>& latticeIndex) {
      peano4::RefinementRequest request;
      request.setRefinementControl(peano4::RefinementRequest::RefinementControl::Refine);
      request.level        = Depth;
      request.latticeIndex = latticeIndex;
      requests.push_back(request);
    });
    peano4::unittests::refineGrid(requests);
    return peano4::Spacetree::getInstance().getCellConnectivity();
  }

  int getNumberOfLevelJumpsCoarserThanEveryCell(const peano4::CellConnectivity& cellConnectivity) {
    int result = 0;
    for (const auto adjacency : {peano4::Adjacency::Local, peano4::Adjacency::Remote}) {
      for (const auto& levelJump : cellConnectivity.getLevelJumps(adjacency)) {
        result += levelJump.level < cellConnectivity.getMinimumLevel() ? 1 : 0;
      }
    }
    return result;
  }

  /**
   * Returns every level jump of cellConnectivity. The remote level jumps follow the local ones in
   * memory.
   */
  tarch::Span<const peano4::LevelJump> getEveryLevelJump(const peano4::CellConnectivity& cellConnectivity) {
    const auto local  = cellConnectivity.getLevelJumps(peano4::Adjacency::Local);
    const auto remote = cellConnectivity.getLevelJumps(peano4::Adjacency::Remote);
    return {local.data, local.size + remote.size};
  }

  TARGET_DECLARE
  /**
   * Counts the visits of every level jump. missedEarlierVisits counts per visit the launched level
   * jumps that are still unvisited and write a face the visited level jump reads. That face is its
   * coarse face with readsCoarseFace and one of its fine faces otherwise.
   */
  struct RecordVisit final {
    tarch::Span<const peano4::LevelJump> levelJumps{};
    const int*                           launched{nullptr};
    int*                                 visits{nullptr};
    int*                                 missedEarlierVisits{nullptr};
    bool                                 readsCoarseFace{true};

    INLINE_METHOD GPU_CALLABLE_METHOD void operator()(const peano4::LevelJump& levelJump) const {
      const auto visited = static_cast<int>(&levelJump - levelJumps.data);
      ASSERTION(visited >= 0 and visited < levelJumps.size, visited, levelJumps.size);
      for (int other = 0; other < levelJumps.size; other++) {
        const peano4::LevelJump& otherLevelJump = levelJumps[other];
        bool                     writesReadFace = false;
        for (int subface = 0; subface < peano4::SubfacesPerFace; subface++) {
          writesReadFace = writesReadFace
            or (readsCoarseFace ? otherLevelJump.fineFaces[subface] == levelJump.coarseFace
                                : levelJump.fineFaces[subface] == otherLevelJump.coarseFace);
        }
        if (launched[other] != 0 and writesReadFace and visits[other] == 0) {
          missedEarlierVisits[visited]++;
        }
      }
      visits[visited]++;
    }
  };
  /**
   * Runs one team per level jump, fills team scratch across the team threads and records the visit
   * and the sum of the filled scratch slots.
   */
  struct RecordTeamVisit final {
    static constexpr int ItemsPerJump = 8;

    tarch::Span<const peano4::LevelJump> levelJumps{};
    const int*                           launched{nullptr};
    int*                                 visits{nullptr};
    int*                                 missedEarlierVisits{nullptr};
    int*                                 itemsPerVisit{nullptr};
    bool                                 readsCoarseFace{true};

    [[nodiscard]] static INLINE_METHOD int getTeamThreads();
    [[nodiscard]] static INLINE_METHOD int getTeamScratchBytes();

    INLINE_METHOD GPU_CALLABLE_METHOD void operator()(
      const peano4::LevelJump&              levelJump,
      const tarch::accelerator::TeamHandle& team
    ) const {
      const int  thread  = tarch::accelerator::getThreadOfTeam(team);
      const int  threads = tarch::accelerator::getNumberOfThreadsPerTeam(team);
      int* const scratch = reinterpret_cast<int*>(tarch::accelerator::getTeamScratch(team));
      for (int item = thread; item < ItemsPerJump; item += threads) {
        scratch[item] = item + 1;
      }
      tarch::accelerator::teamBarrier(team);
      if (thread == 0) {
        const auto visited = static_cast<int>(&levelJump - levelJumps.data);
        int        sum     = 0;
        for (int item = 0; item < ItemsPerJump; item++) {
          sum += scratch[item];
        }
        itemsPerVisit[visited] = sum;
        RecordVisit{levelJumps, launched, visits, missedEarlierVisits, readsCoarseFace}(levelJump);
      }
    }
  };
  TARGET_DECLARE_END

  INLINE_METHOD int RecordTeamVisit::getTeamThreads() {
    return tarch::accelerator::getTeamThreads(ItemsPerJump);
  }

  INLINE_METHOD int RecordTeamVisit::getTeamScratchBytes() {
    return ItemsPerJump * static_cast<int>(sizeof(int));
  }

  static_assert(not exahype2::RunsLevelJumpInTeam<RecordVisit>);
  static_assert(exahype2::RunsLevelJumpInTeam<RecordTeamVisit>);

  std::vector<int> getRemoteMarks(const peano4::CellConnectivity& cellConnectivity) {
    const auto       local  = cellConnectivity.getLevelJumps(peano4::Adjacency::Local);
    const auto       remote = cellConnectivity.getLevelJumps(peano4::Adjacency::Remote);
    std::vector<int> marks(static_cast<std::size_t>(local.size), 0);
    marks.insert(marks.end(), static_cast<std::size_t>(remote.size), 1);
    return marks;
  }

  tarch::accelerator::Buffer<int> getDeviceCopyOf(const std::vector<int>& values) {
    tarch::accelerator::Buffer<int> buffer(tarch::MemoryLocation::Device);
    buffer.setValues(values);
    return buffer;
  }
} // namespace

UNIT_TEST("containsIntermediateFace() returns false on every level of a grid whose level jumps span one level") {
  GIVEN("A grid refined in the first cell of level one") {
    const auto& cellConnectivity = buildCellConnectivityWithLevelJumps();

    WHEN("containsIntermediateFace() checks every level of the local and of the remote faces") {
      std::vector<bool> intermediateFacesOfEveryLevel;
      std::vector<bool> containsIntermediateFace;
      for (const auto adjacency : {peano4::Adjacency::Local, peano4::Adjacency::Remote}) {
        intermediateFacesOfEveryLevel.push_back(
          not cellConnectivity.getFaces(adjacency, peano4::FaceKind::Intermediate).isEmpty()
        );
        for (int level = 0; level <= cellConnectivity.getMaximumLevel(); level++) {
          containsIntermediateFace.push_back(exahype2::containsIntermediateFace(cellConnectivity, adjacency, level));
        }
      }

      THEN("The grid lists zero intermediate faces and containsIntermediateFace() returns false on every level") {
        for (std::size_t entry = 0; entry < intermediateFacesOfEveryLevel.size(); entry++) {
          VALIDATE(not intermediateFacesOfEveryLevel[entry], entry);
        }
        for (std::size_t entry = 0; entry < containsIntermediateFace.size(); entry++) {
          VALIDATE(not containsIntermediateFace[entry], entry);
        }
      }
    }
  }
}

UNIT_TEST("The interpolations visit every level jump once after the writes of its coarse face, on every rank") {
  GIVEN("A grid refined in the first cell of level one, marks of its local and remote level jumps and visit counters") {
    const auto& cellConnectivity = buildCellConnectivityWithLevelJumps();
    const auto  levelJumps       = getEveryLevelJump(cellConnectivity.onDevice());

    const std::vector<int> remote = getRemoteMarks(cellConnectivity);
    std::vector<int>       local(remote.size());
    for (std::size_t jump = 0; jump < remote.size(); jump++) {
      local[jump] = 1 - remote[jump];
    }
    const tarch::accelerator::Buffer<int> localOnDevice  = getDeviceCopyOf(local);
    const tarch::accelerator::Buffer<int> remoteOnDevice = getDeviceCopyOf(remote);
    tarch::accelerator::Buffer<int>       visits         = getDeviceCopyOf(std::vector<int>(remote.size(), 0));
    tarch::accelerator::Buffer<int>       missedVisits   = getDeviceCopyOf(std::vector<int>(remote.size(), 0));

    WHEN("The interpolation runs over the local level jumps and then over the remote level jumps") {
      exahype2::interpolateCoarseFaces(
        cellConnectivity,
        peano4::Adjacency::Local,
        RecordVisit{levelJumps, localOnDevice.getData(), visits.getData(), missedVisits.getData(), true}
      );
      const std::vector<int> visitsBeforeExchange = visits.getValues();
      exahype2::interpolateCoarseFaces(
        cellConnectivity,
        peano4::Adjacency::Remote,
        RecordVisit{levelJumps, remoteOnDevice.getData(), visits.getData(), missedVisits.getData(), true}
      );
      const std::vector<int> visitsAfterExchange = visits.getValues();
      const std::vector<int> missed              = missedVisits.getValues();

      const int levelJumpsCoarserThanEveryCell =
        peano4::unittests::getGlobalSumOf(getNumberOfLevelJumpsCoarserThanEveryCell(cellConnectivity));

      THEN("Every level jump gets one visit after the writes of its coarse face, the local level jumps first") {
        VALIDATE(not remote.empty() or tarch::mpi::Rank::getInstance().getNumberOfRanks() > 1);
        if (tarch::mpi::Rank::getInstance().getNumberOfRanks() > 1) {
          VALIDATE(levelJumpsCoarserThanEveryCell > 0);
        }
        for (std::size_t jump = 0; jump < remote.size(); jump++) {
          VALIDATE_EQUALS(visitsBeforeExchange[jump], local[jump], jump);
          VALIDATE_EQUALS(visitsAfterExchange[jump], 1, jump);
          VALIDATE_EQUALS(missed[jump], 0, jump);
        }
      }
    }
  }
}

UNIT_TEST("The restriction visits every level jump once after the writes of its fine faces") {
  GIVEN("A grid refined in the first cell of level one, a mark on every level jump and visit counters") {
    const auto& cellConnectivity = buildCellConnectivityWithLevelJumps();
    const auto  levelJumps       = getEveryLevelJump(cellConnectivity.onDevice());
    const auto  count            = static_cast<std::size_t>(levelJumps.size);

    const tarch::accelerator::Buffer<int> everyLevelJump = getDeviceCopyOf(std::vector<int>(count, 1));
    tarch::accelerator::Buffer<int>       visits         = getDeviceCopyOf(std::vector<int>(count, 0));
    tarch::accelerator::Buffer<int>       missedVisits   = getDeviceCopyOf(std::vector<int>(count, 0));

    WHEN("The restriction runs over every level jump") {
      exahype2::restrictFineFaces(
        cellConnectivity,
        RecordVisit{levelJumps, everyLevelJump.getData(), visits.getData(), missedVisits.getData(), false}
      );
      const std::vector<int> visitCounts = visits.getValues();
      const std::vector<int> missed      = missedVisits.getValues();

      THEN("Every level jump gets one visit after the level jumps that write its fine faces") {
        for (std::size_t jump = 0; jump < count; jump++) {
          VALIDATE_EQUALS(visitCounts[jump], 1, jump);
          VALIDATE_EQUALS(missed[jump], 0, jump);
        }
      }
    }
  }
}

UNIT_TEST("The remote and the local restriction visit every level jump once after the writes of its fine faces") {
  GIVEN("A grid refined in the first cell of level one, marks of its local and remote level jumps and visit counters") {
    const auto& cellConnectivity = buildCellConnectivityWithLevelJumps();
    const auto  levelJumps       = getEveryLevelJump(cellConnectivity.onDevice());

    const std::vector<int> remote = getRemoteMarks(cellConnectivity);
    std::vector<int>       local(remote.size());
    for (std::size_t jump = 0; jump < remote.size(); jump++) {
      local[jump] = 1 - remote[jump];
    }
    const tarch::accelerator::Buffer<int> localOnDevice  = getDeviceCopyOf(local);
    const tarch::accelerator::Buffer<int> remoteOnDevice = getDeviceCopyOf(remote);
    tarch::accelerator::Buffer<int>       visits         = getDeviceCopyOf(std::vector<int>(remote.size(), 0));
    tarch::accelerator::Buffer<int>       missedVisits   = getDeviceCopyOf(std::vector<int>(remote.size(), 0));

    WHEN("The restriction runs over the remote level jumps and then over the local level jumps") {
      exahype2::restrictFineFaces(
        cellConnectivity,
        peano4::Adjacency::Remote,
        RecordVisit{levelJumps, remoteOnDevice.getData(), visits.getData(), missedVisits.getData(), false}
      );
      const std::vector<int> visitsBeforeTheMessages = visits.getValues();
      exahype2::restrictFineFaces(
        cellConnectivity,
        peano4::Adjacency::Local,
        RecordVisit{levelJumps, localOnDevice.getData(), visits.getData(), missedVisits.getData(), false}
      );
      const std::vector<int> visitsAfterTheMessages = visits.getValues();
      const std::vector<int> missed                 = missedVisits.getValues();

      THEN("The remote level jumps get their visit first and every level jump gets one after its fine faces") {
        for (std::size_t jump = 0; jump < remote.size(); jump++) {
          VALIDATE_EQUALS(visitsBeforeTheMessages[jump], remote[jump], jump);
          VALIDATE_EQUALS(visitsAfterTheMessages[jump], 1, jump);
          VALIDATE_EQUALS(missed[jump], 0, jump);
        }
      }
    }
  }
}

UNIT_TEST("Team-based interpolation and restriction visit every level jump once with team scratch") {
  GIVEN("A grid refined in the first cell of level one and team visit counters") {
    const auto& cellConnectivity = buildCellConnectivityWithLevelJumps();
    const auto  levelJumps       = getEveryLevelJump(cellConnectivity.onDevice());
    const auto  count            = static_cast<std::size_t>(levelJumps.size);
    const int   expectedItemSum  = RecordTeamVisit::ItemsPerJump * (RecordTeamVisit::ItemsPerJump + 1) / 2;

    const std::vector<int> remote = getRemoteMarks(cellConnectivity);
    std::vector<int>       local(count);
    for (std::size_t jump = 0; jump < count; jump++) {
      local[jump] = 1 - remote[jump];
    }
    const tarch::accelerator::Buffer<int> localOnDevice  = getDeviceCopyOf(local);
    const tarch::accelerator::Buffer<int> remoteOnDevice = getDeviceCopyOf(remote);
    const tarch::accelerator::Buffer<int> everyLevelJump = getDeviceCopyOf(std::vector<int>(count, 1));

    tarch::accelerator::Buffer<int> interpVisits = getDeviceCopyOf(std::vector<int>(count, 0));
    tarch::accelerator::Buffer<int> interpMissed = getDeviceCopyOf(std::vector<int>(count, 0));
    tarch::accelerator::Buffer<int> interpItems  = getDeviceCopyOf(std::vector<int>(count, 0));

    tarch::accelerator::Buffer<int> restrictVisits = getDeviceCopyOf(std::vector<int>(count, 0));
    tarch::accelerator::Buffer<int> restrictMissed = getDeviceCopyOf(std::vector<int>(count, 0));
    tarch::accelerator::Buffer<int> restrictItems  = getDeviceCopyOf(std::vector<int>(count, 0));

    WHEN("Team operations run over the interpolation and restriction level jumps") {
      exahype2::interpolateCoarseFaces(
        cellConnectivity,
        peano4::Adjacency::Local,
        RecordTeamVisit{
          levelJumps,
          localOnDevice.getData(),
          interpVisits.getData(),
          interpMissed.getData(),
          interpItems.getData(),
          true
        }
      );
      exahype2::interpolateCoarseFaces(
        cellConnectivity,
        peano4::Adjacency::Remote,
        RecordTeamVisit{
          levelJumps,
          remoteOnDevice.getData(),
          interpVisits.getData(),
          interpMissed.getData(),
          interpItems.getData(),
          true
        }
      );
      exahype2::restrictFineFaces(
        cellConnectivity,
        RecordTeamVisit{
          levelJumps,
          everyLevelJump.getData(),
          restrictVisits.getData(),
          restrictMissed.getData(),
          restrictItems.getData(),
          false
        }
      );

      const std::vector<int> interpVisitCounts   = interpVisits.getValues();
      const std::vector<int> interpMissedCounts  = interpMissed.getValues();
      const std::vector<int> interpItemSums      = interpItems.getValues();
      const std::vector<int> restrictVisitCounts = restrictVisits.getValues();
      const std::vector<int> restrictMissedCounts = restrictMissed.getValues();
      const std::vector<int> restrictItemSums    = restrictItems.getValues();

      THEN("Every level jump runs in one team with intact team scratch and zero missed dependencies") {
        for (std::size_t jump = 0; jump < count; jump++) {
          VALIDATE_EQUALS(interpVisitCounts[jump], 1, jump);
          VALIDATE_EQUALS(interpMissedCounts[jump], 0, jump);
          VALIDATE_EQUALS(interpItemSums[jump], expectedItemSum, jump);
          VALIDATE_EQUALS(restrictVisitCounts[jump], 1, jump);
          VALIDATE_EQUALS(restrictMissedCounts[jump], 0, jump);
          VALIDATE_EQUALS(restrictItemSums[jump], expectedItemSum, jump);
        }
      }
    }
  }
}
