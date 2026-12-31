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
   * Picks the smallest depth, so the first cell of level one covers at least three cells per axis.
   */
  constexpr int Depth = peano4::SubdivisionFactor >= 3 ? 2 : 3;

  /**
   * Refines the grid where the curve starts, so on several ranks the first one owns only refined cells beside coarse
   * cells of another rank.
   */
  const peano4::CellConnectivity& buildCellConnectivityWithLevelJumps() {
    peano4::unittests::buildRegularGrid(Depth);
    // Keeps the requested cells one ring radius inside the far side of the first cell of level one, because a request
    // refines the cells up to the ring radius around its cell.
    const int ringRadius            = (peano4::unittests::getRefinedCellsPerAxisAroundTheCentre() - 1) / 2;
    const int requestedCellsPerAxis = peano4::power(peano4::SubdivisionFactor, Depth - 1) - ringRadius;
    ASSERTION(requestedCellsPerAxis >= 1, requestedCellsPerAxis);
    std::vector<peano4::RefinementRequest> requests;
    peano4::dForEach(requestedCellsPerAxis, [&requests](const tarch::la::Vector<DIMENSIONS, int>& lattice) {
      peano4::RefinementRequest request;
      request.setRefinementControl(peano4::RefinementRequest::RefinementControl::Refine);
      request.level   = Depth;
      request.lattice = lattice;
      requests.push_back(request);
    });
    peano4::unittests::refineGrid(requests);
    return peano4::Spacetree::getInstance().getCellConnectivity();
  }

  int getNumberOfLevelJumpsCoarserThanEveryCell(const peano4::CellConnectivity& cellConnectivity) {
    int result = 0;
    for (const auto adjacency : {peano4::Adjacency::Local, peano4::Adjacency::Remote}) {
      for (const auto& levelJump : cellConnectivity.getLevelJumps(adjacency)) {
        result += levelJump.level < cellConnectivity.getMinLevel() ? 1 : 0;
      }
    }
    return result;
  }

  /**
   * Extends the range of the local level jumps, because the remote ones follow them in memory.
   */
  tarch::Span<const peano4::LevelJump> getEveryLevelJump(const peano4::CellConnectivity& cellConnectivity) {
    const auto local  = cellConnectivity.getLevelJumps(peano4::Adjacency::Local);
    const auto remote = cellConnectivity.getLevelJumps(peano4::Adjacency::Remote);
    return {local.data, local.size + remote.size};
  }

  TARGET_DECLARE
  struct RecordVisit final {
    tarch::Span<const peano4::LevelJump> levelJumps{};
    const int*                           launched{nullptr};
    int*                                 numberOfVisitsOfLevelJump{nullptr};
    int*                                 numberOfMissedVisitsOfLevelJump{nullptr};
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
        if (launched[other] != 0 and writesReadFace and numberOfVisitsOfLevelJump[other] == 0) {
          numberOfMissedVisitsOfLevelJump[visited]++;
        }
      }
      numberOfVisitsOfLevelJump[visited]++;
    }
  };
  TARGET_DECLARE_END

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

UNIT_TEST("The check for intermediate faces answers no on every level of a grid whose level jumps span one level") {
  GIVEN("A grid refined in the first cell of level one") {
    const auto& cellConnectivity = buildCellConnectivityWithLevelJumps();

    WHEN("The check for intermediate faces runs on every level of the local and of the remote faces") {
      std::vector<bool> intermediateFacesOfEveryLevel;
      std::vector<bool> containsIntermediateFace;
      for (const auto adjacency : {peano4::Adjacency::Local, peano4::Adjacency::Remote}) {
        intermediateFacesOfEveryLevel.push_back(
          not cellConnectivity.getFaces(adjacency, peano4::FaceKind::Intermediate).isEmpty()
        );
        for (int level = 0; level <= cellConnectivity.getMaxLevel(); level++) {
          containsIntermediateFace.push_back(exahype2::containsIntermediateFace(cellConnectivity, adjacency, level));
        }
      }

      THEN("The grid lists zero intermediate faces and the check answers no on every level") {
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
    const tarch::accelerator::Buffer<int> localOnDevice        = getDeviceCopyOf(local);
    const tarch::accelerator::Buffer<int> remoteOnDevice       = getDeviceCopyOf(remote);
    tarch::accelerator::Buffer<int>       numberOfVisits       = getDeviceCopyOf(std::vector<int>(remote.size(), 0));
    tarch::accelerator::Buffer<int>       numberOfMissedVisits = getDeviceCopyOf(std::vector<int>(remote.size(), 0));

    WHEN("The interpolation runs over the local level jumps and then over the remote level jumps") {
      exahype2::interpolateCoarseFaces(
        cellConnectivity,
        peano4::Adjacency::Local,
        RecordVisit{levelJumps, localOnDevice.getData(), numberOfVisits.getData(), numberOfMissedVisits.getData(), true}
      );
      const std::vector<int> numberOfVisitsBeforeExchange = numberOfVisits.getValues();
      exahype2::interpolateCoarseFaces(
        cellConnectivity,
        peano4::Adjacency::Remote,
        RecordVisit{
          levelJumps,
          remoteOnDevice.getData(),
          numberOfVisits.getData(),
          numberOfMissedVisits.getData(),
          true
        }
      );
      const std::vector<int> numberOfVisitsAfterExchange = numberOfVisits.getValues();
      const std::vector<int> numberOfMissedVisitsOnHost  = numberOfMissedVisits.getValues();

      const int numberOfLevelJumpsCoarserThanEveryCell =
        peano4::unittests::getGlobalSumOf(getNumberOfLevelJumpsCoarserThanEveryCell(cellConnectivity));

      THEN("Every level jump gets one visit after the writes of its coarse face, the local level jumps first") {
        VALIDATE(not remote.empty() or tarch::mpi::Rank::getInstance().getNumberOfRanks() > 1);
        if (tarch::mpi::Rank::getInstance().getNumberOfRanks() > 1) {
          VALIDATE(numberOfLevelJumpsCoarserThanEveryCell > 0);
        }
        for (std::size_t jump = 0; jump < remote.size(); jump++) {
          VALIDATE_EQUALS(numberOfVisitsBeforeExchange[jump], local[jump], jump);
          VALIDATE_EQUALS(numberOfVisitsAfterExchange[jump], 1, jump);
          VALIDATE_EQUALS(numberOfMissedVisitsOnHost[jump], 0, jump);
        }
      }
    }
  }
}

UNIT_TEST("The restriction visits every level jump once after the writes of its fine faces") {
  GIVEN("A grid refined in the first cell of level one, a mark on every level jump and visit counters") {
    const auto& cellConnectivity   = buildCellConnectivityWithLevelJumps();
    const auto  levelJumps         = getEveryLevelJump(cellConnectivity.onDevice());
    const auto  numberOfLevelJumps = static_cast<std::size_t>(levelJumps.size);

    const tarch::accelerator::Buffer<int> everyLevelJump = getDeviceCopyOf(std::vector<int>(numberOfLevelJumps, 1));
    tarch::accelerator::Buffer<int>       numberOfVisits = getDeviceCopyOf(std::vector<int>(numberOfLevelJumps, 0));
    tarch::accelerator::Buffer<int> numberOfMissedVisits = getDeviceCopyOf(std::vector<int>(numberOfLevelJumps, 0));

    WHEN("The restriction runs over every level jump") {
      exahype2::restrictFineFaces(
        cellConnectivity,
        RecordVisit{
          levelJumps,
          everyLevelJump.getData(),
          numberOfVisits.getData(),
          numberOfMissedVisits.getData(),
          false
        }
      );
      const std::vector<int> numberOfVisitsOnHost       = numberOfVisits.getValues();
      const std::vector<int> numberOfMissedVisitsOnHost = numberOfMissedVisits.getValues();

      THEN("Every level jump gets one visit after the level jumps that write its fine faces") {
        for (std::size_t jump = 0; jump < numberOfLevelJumps; jump++) {
          VALIDATE_EQUALS(numberOfVisitsOnHost[jump], 1, jump);
          VALIDATE_EQUALS(numberOfMissedVisitsOnHost[jump], 0, jump);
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
    const tarch::accelerator::Buffer<int> localOnDevice        = getDeviceCopyOf(local);
    const tarch::accelerator::Buffer<int> remoteOnDevice       = getDeviceCopyOf(remote);
    tarch::accelerator::Buffer<int>       numberOfVisits       = getDeviceCopyOf(std::vector<int>(remote.size(), 0));
    tarch::accelerator::Buffer<int>       numberOfMissedVisits = getDeviceCopyOf(std::vector<int>(remote.size(), 0));

    WHEN("The restriction runs over the remote level jumps and then over the local level jumps") {
      exahype2::restrictFineFaces(
        cellConnectivity,
        peano4::Adjacency::Remote,
        RecordVisit{
          levelJumps,
          remoteOnDevice.getData(),
          numberOfVisits.getData(),
          numberOfMissedVisits.getData(),
          false
        }
      );
      const std::vector<int> numberOfVisitsBeforeTheMessages = numberOfVisits.getValues();
      exahype2::restrictFineFaces(
        cellConnectivity,
        peano4::Adjacency::Local,
        RecordVisit{
          levelJumps,
          localOnDevice.getData(),
          numberOfVisits.getData(),
          numberOfMissedVisits.getData(),
          false
        }
      );
      const std::vector<int> numberOfVisitsAfterTheMessages = numberOfVisits.getValues();
      const std::vector<int> numberOfMissedVisitsOnHost     = numberOfMissedVisits.getValues();

      THEN("The remote level jumps get their visit first and every level jump gets one after its fine faces") {
        for (std::size_t jump = 0; jump < remote.size(); jump++) {
          VALIDATE_EQUALS(numberOfVisitsBeforeTheMessages[jump], remote[jump], jump);
          VALIDATE_EQUALS(numberOfVisitsAfterTheMessages[jump], 1, jump);
          VALIDATE_EQUALS(numberOfMissedVisitsOnHost[jump], 0, jump);
        }
      }
    }
  }
}
