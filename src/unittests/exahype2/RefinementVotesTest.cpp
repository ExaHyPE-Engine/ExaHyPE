// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "exahype2/RefinementVotes.h"

#include "exahype2/Limits.h"
#include "exahype2/RefinementCommand.h"
#include "exahype2/RefinementRequests.h"
#include "peano4/CellConnectivity.h"
#include "peano4/Spacetree.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/ChunkedMemoryPool.h"
#include "tarch/accelerator/MemoryLocation.h"
#include "tarch/accelerator/ParallelFor.h"
#include "tarch/accelerator/Range.h"
#include "tarch/accelerator/accelerator.h"
#include "tarch/la/Vector.h"
#include "tarch/testing/UnitTest.h"
#include "unittests/peano4/TestGrids.h"

namespace {
  constexpr double MaxAdmissibleCellSize = 1.0;
  constexpr double MinAdmissibleCellSize = 0.1;
  constexpr double TimeStamp             = 0.5;

  struct StubSolver final {
    struct RuntimeParameters final {
      bool refinesEveryCell{false};
    };

    static GPU_CALLABLE_METHOD exahype2::RefinementCommand refinementCriterion(
      const double* const                                           Q,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellSize,
      [[maybe_unused]] const double                                 timeStamp,
      const RuntimeParameters&                                      parameters
    ) {
      if (parameters.refinesEveryCell) {
        return exahype2::RefinementCommand::Refine;
      }
      return Q == nullptr ? exahype2::RefinementCommand::Keep
                          : static_cast<exahype2::RefinementCommand>(static_cast<std::uint8_t>(Q[0]));
    }
  };

  constexpr StubSolver::RuntimeParameters CommandOfTheCell{};
  constexpr StubSolver::RuntimeParameters RefinementOfEveryCell{.refinesEveryCell = true};

  int getNumberOf(const exahype2::RefinementCommand command) { return static_cast<int>(command); }

  constexpr int Depth = 1;

  using Pool = tarch::accelerator::ChunkedMemoryPool<double>;

  const peano4::CellConnectivity& buildGrid() {
    peano4::unittests::buildRegularGrid(Depth);
    return peano4::Spacetree::getInstance().getCellConnectivity();
  }

  TARGET_DECLARE
  struct WriteCommandIntoEveryCell final {
    peano4::CellConnectivity cellConnectivity{};
    Pool::View               solution{};
    double                   code{0.0};

    INLINE_METHOD GPU_CALLABLE_METHOD void operator()(const int entry) const {
      solution.getChunk(cellConnectivity.getCells()[entry])[0] = code;
    }
  };
  TARGET_DECLARE_END

  void writeCommandIntoEveryCell(
    Pool&                             pool,
    const peano4::CellConnectivity&   cellConnectivity,
    const exahype2::RefinementCommand command
  ) {
    tarch::accelerator::parallelFor(
      tarch::accelerator::Range(cellConnectivity.getCells().size),
      WriteCommandIntoEveryCell{
        cellConnectivity.onDevice(),
        pool.getView(),
        static_cast<double>(static_cast<std::uint8_t>(command))
      }
    );
  }

  exahype2::Limits getLimitsAroundTheGrid() {
    exahype2::Limits limits;
    limits.minAdmissibleCellSize = 0.0;
    limits.maxAdmissibleCellSize = 1.0;
    return limits;
  }

  exahype2::RefinementCommand getVoteOf(const exahype2::RefinementCommand criterion, const double cellSize) {
    const auto state = static_cast<double>(static_cast<std::uint8_t>(criterion));
    return exahype2::voteWithinAdmissibleCellSizes<StubSolver>(
      &state,
      tarch::la::Vector<DIMENSIONS, double>(0.5),
      tarch::la::Vector<DIMENSIONS, double>(cellSize),
      MaxAdmissibleCellSize,
      MinAdmissibleCellSize,
      TimeStamp,
      CommandOfTheCell
    );
  }
} // namespace

UNIT_TEST("A cell above the largest admissible size refines whatever the criterion says") {
  GIVEN("A cell of twice the largest admissible size") {
    constexpr double CellSize = 2.0 * MaxAdmissibleCellSize;

    WHEN("The criterion says keep or erase") {
      const exahype2::RefinementCommand voteOfKeep  = getVoteOf(exahype2::RefinementCommand::Keep, CellSize);
      const exahype2::RefinementCommand voteOfErase = getVoteOf(exahype2::RefinementCommand::Erase, CellSize);

      THEN("Both votes refine") {
        VALIDATE_EQUALS(getNumberOf(voteOfKeep), getNumberOf(exahype2::RefinementCommand::Refine));
        VALIDATE_EQUALS(getNumberOf(voteOfErase), getNumberOf(exahype2::RefinementCommand::Refine));
      }
    }
  }
}

UNIT_TEST("A cell between the two admissible sizes takes the command of the criterion") {
  GIVEN("A cell whose size is the largest admissible size over the subdivision factor") {
    constexpr double CellSize = MaxAdmissibleCellSize / peano4::SubdivisionFactor;

    WHEN("The criterion says refine, keep or erase") {
      const exahype2::RefinementCommand voteOfRefine = getVoteOf(exahype2::RefinementCommand::Refine, CellSize);
      const exahype2::RefinementCommand voteOfKeep   = getVoteOf(exahype2::RefinementCommand::Keep, CellSize);
      const exahype2::RefinementCommand voteOfErase  = getVoteOf(exahype2::RefinementCommand::Erase, CellSize);

      THEN("Every vote is the command of the criterion") {
        VALIDATE_EQUALS(getNumberOf(voteOfRefine), getNumberOf(exahype2::RefinementCommand::Refine));
        VALIDATE_EQUALS(getNumberOf(voteOfKeep), getNumberOf(exahype2::RefinementCommand::Keep));
        VALIDATE_EQUALS(getNumberOf(voteOfErase), getNumberOf(exahype2::RefinementCommand::Erase));
      }
    }
  }
}

UNIT_TEST("A refine vote turns into keep when the children would fall below the smallest admissible size") {
  GIVEN("A cell of the smallest admissible size") {
    constexpr double CellSize = MinAdmissibleCellSize;

    WHEN("The criterion says refine") {
      const exahype2::RefinementCommand vote = getVoteOf(exahype2::RefinementCommand::Refine, CellSize);

      THEN("The vote keeps the cell") {
        VALIDATE_EQUALS(getNumberOf(vote), getNumberOf(exahype2::RefinementCommand::Keep));
      }
    }
  }
}

UNIT_TEST("An erase vote turns into keep when the parent would pass the largest admissible size") {
  GIVEN("A cell of the largest admissible size") {
    constexpr double CellSize = MaxAdmissibleCellSize;

    WHEN("The criterion says erase") {
      const exahype2::RefinementCommand vote = getVoteOf(exahype2::RefinementCommand::Erase, CellSize);

      THEN("The vote keeps the cell") {
        VALIDATE_EQUALS(getNumberOf(vote), getNumberOf(exahype2::RefinementCommand::Keep));
      }
    }
  }
}

UNIT_TEST(
  "The votes pass a refine vote of every cell into the requests, drop a keep vote and free their memory on release"
) {
  GIVEN("A regular grid over every rank, a pool of one value per cell and the votes and requests of a solver") {
    const auto& cellConnectivity = buildGrid();
    const int   numberOfSlots    = cellConnectivity.getNumberOfSlots();
    Pool        pool(1, tarch::MemoryLocation::Device);
    pool.reserve(numberOfSlots);
    exahype2::RefinementVotes    votes;
    exahype2::RefinementRequests requests;

    WHEN("Every cell says refine and the solver votes on every cell") {
      writeCommandIntoEveryCell(pool, cellConnectivity, exahype2::RefinementCommand::Refine);
      requests.clear(numberOfSlots);
      votes.voteOnEveryCell<StubSolver>(
        cellConnectivity,
        std::as_const(pool).getView(),
        getLimitsAroundTheGrid(),
        TimeStamp,
        requests,
        CommandOfTheCell
      );
      const auto        refinementRequests = requests.getRefinementRequests(cellConnectivity);
      const std::size_t allocatedBytes     = votes.getAllocatedBytes().getTotal();

      THEN("Refinement requests arise and the votes occupy at least one byte per slot") {
        VALIDATE(not refinementRequests.empty());
        VALIDATE(allocatedBytes >= static_cast<std::size_t>(numberOfSlots));
      }

      AND_WHEN("Every cell says keep and the solver votes on every cell again") {
        writeCommandIntoEveryCell(pool, cellConnectivity, exahype2::RefinementCommand::Keep);
        requests.clear(numberOfSlots);
        votes.voteOnEveryCell<StubSolver>(
          cellConnectivity,
          std::as_const(pool).getView(),
          getLimitsAroundTheGrid(),
          TimeStamp,
          requests,
          CommandOfTheCell
        );
        const auto refinementRequestsOfTheKeep = requests.getRefinementRequests(cellConnectivity);

        THEN("The refinement requests stay empty") { VALIDATE(refinementRequestsOfTheKeep.empty()); }

        AND_WHEN("The solver votes on every cell again with the runtime parameter that refines every cell") {
          requests.clear(numberOfSlots);
          votes.voteOnEveryCell<StubSolver>(
            cellConnectivity,
            std::as_const(pool).getView(),
            getLimitsAroundTheGrid(),
            TimeStamp,
            requests,
            RefinementOfEveryCell
          );
          const auto refinementRequestsOfTheParameter = requests.getRefinementRequests(cellConnectivity);

          THEN("Refinement requests arise") { VALIDATE(not refinementRequestsOfTheParameter.empty()); }
        }

        AND_WHEN("The votes release their commands") {
          votes.release();
          const std::size_t bytesAfterTheRelease = votes.getAllocatedBytes().getTotal();

          THEN("The votes count zero bytes") { VALIDATE_EQUALS(bytesAfterTheRelease, std::size_t{0}); }
        }
      }
    }
  }
}

UNIT_TEST(
  "During grid construction, every cell above the largest admissible size refines and every other cell keeps its size"
) {
  GIVEN("A regular grid over every rank, the votes and requests of a solver and the limits around the grid") {
    const auto&                  cellConnectivity = buildGrid();
    exahype2::RefinementVotes    votes;
    exahype2::RefinementRequests requests;
    exahype2::Limits             limits = getLimitsAroundTheGrid();

    WHEN("The solver votes on the grid construction with a largest admissible size below the cell size") {
      limits.maxAdmissibleCellSize = 0.5 / peano4::SubdivisionFactor;
      requests.clear(cellConnectivity.getNumberOfSlots());
      votes.voteOnGridConstruction<StubSolver, double>(cellConnectivity, limits, requests, CommandOfTheCell);
      const auto refinementRequests = requests.getRefinementRequests(cellConnectivity);

      THEN("Refinement requests arise") { VALIDATE(not refinementRequests.empty()); }
    }

    WHEN("The solver votes on the grid construction with the largest admissible size one") {
      limits.maxAdmissibleCellSize = 1.0;
      requests.clear(cellConnectivity.getNumberOfSlots());
      votes.voteOnGridConstruction<StubSolver, double>(cellConnectivity, limits, requests, CommandOfTheCell);
      const auto refinementRequests = requests.getRefinementRequests(cellConnectivity);

      THEN("The refinement requests stay empty") { VALIDATE(refinementRequests.empty()); }
    }
  }
}

UNIT_TEST("Only the listed cells vote whatever the other cells say") {
  GIVEN("A regular grid over every rank whose cells all say refine and the votes and requests of a solver") {
    const auto& cellConnectivity = buildGrid();
    const int   numberOfSlots    = cellConnectivity.getNumberOfSlots();
    Pool        pool(1, tarch::MemoryLocation::Device);
    pool.reserve(numberOfSlots);
    writeCommandIntoEveryCell(pool, cellConnectivity, exahype2::RefinementCommand::Refine);
    exahype2::RefinementVotes    votes;
    exahype2::RefinementRequests requests;

    WHEN("The solver votes on an empty list of cells") {
      const std::vector<int> listed;
      requests.clear(numberOfSlots);
      votes.voteOnCells<StubSolver>(
        cellConnectivity,
        listed,
        std::as_const(pool).getView(),
        getLimitsAroundTheGrid(),
        TimeStamp,
        requests,
        CommandOfTheCell
      );
      const auto refinementRequests = requests.getRefinementRequests(cellConnectivity);

      THEN("The refinement requests stay empty") { VALIDATE(refinementRequests.empty()); }
    }

    WHEN("The solver votes on a list of the first cell of every rank") {
      std::vector<int> listed;
      if (not cellConnectivity.getCells().isEmpty()) {
        listed.push_back(cellConnectivity.getCells()[0]);
      }
      requests.clear(numberOfSlots);
      votes.voteOnCells<StubSolver>(
        cellConnectivity,
        listed,
        std::as_const(pool).getView(),
        getLimitsAroundTheGrid(),
        TimeStamp,
        requests,
        CommandOfTheCell
      );
      const auto refinementRequests = requests.getRefinementRequests(cellConnectivity);

      THEN("Refinement requests arise") { VALIDATE(not refinementRequests.empty()); }
    }
  }
}

UNIT_TEST("Limits that fix the grid skip the votes") {
  GIVEN("A regular grid over every rank, limits that admit its cell size alone and a refine vote in every cell") {
    const auto&      cellConnectivity = buildGrid();
    const int        numberOfSlots    = cellConnectivity.getNumberOfSlots();
    const double     cellSize         = cellConnectivity.getCellSizeOfLevel(cellConnectivity.getMaxLevel(), 0);
    exahype2::Limits fixingLimits;
    fixingLimits.minAdmissibleCellSize = cellSize;
    fixingLimits.maxAdmissibleCellSize = cellSize;
    Pool pool(1, tarch::MemoryLocation::Device);
    pool.reserve(numberOfSlots);
    writeCommandIntoEveryCell(pool, cellConnectivity, exahype2::RefinementCommand::Refine);

    WHEN("The solver votes on every cell under the fixing limits and then under limits around the grid") {
      exahype2::RefinementVotes    votes;
      exahype2::RefinementRequests requests;
      requests.clear(numberOfSlots);
      votes.voteOnEveryCell<StubSolver>(
        cellConnectivity,
        std::as_const(pool).getView(),
        fixingLimits,
        TimeStamp,
        requests,
        CommandOfTheCell
      );
      const auto fixedRequests = requests.getRefinementRequests(cellConnectivity);
      requests.clear(numberOfSlots);
      votes.voteOnEveryCell<StubSolver>(
        cellConnectivity,
        std::as_const(pool).getView(),
        getLimitsAroundTheGrid(),
        TimeStamp,
        requests,
        CommandOfTheCell
      );
      const auto openRequests = requests.getRefinementRequests(cellConnectivity);
      votes.release();

      THEN("The fixing limits leave the requests empty and the limits around the grid lead to requests") {
        VALIDATE(fixedRequests.empty());
        VALIDATE(not openRequests.empty());
      }
    }
  }
}
