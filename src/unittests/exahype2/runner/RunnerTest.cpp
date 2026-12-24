// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "exahype2/runner/Runner.h"

#include "exahype2/runner/RuntimeParameters.h"
#include "exahype2/runner/Statistics.h"
#include "peano4/CellConnectivity.h"
#include "peano4/GridPhaseTimes.h"
#include "peano4/RefinementRequest.h"
#include "peano4/Regrid.h"
#include "peano4/Spacetree.h"
#include "peano4/topology/Tree.h"
#include "tarch/NonCriticalAssertions.h"
#include "tarch/accelerator/MemoryLocation.h"
#include "tarch/la/Vector.h"
#include "tarch/mpi/Rank.h"
#include "tarch/mpi/ReductionRecord.h"
#include "tarch/testing/UnitTest.h"
#include "unittests/peano4/TestGrids.h"

namespace {
  constexpr int Depth = peano4::unittests::DepthWithCoarseCellsBesideTheCentreBlock;

  /**
   * Builds the grid on the levels that the runtime parameters request, so the grid construction of a run keeps it.
   */
  void prepareGridForARun() {
    peano4::unittests::buildRegularGrid(Depth);
    exahype2::runner::RuntimeParameters::getInstance().setGeneratedDefaults(0.0, 0.0, Depth, Depth, "");
  }

  /**
   * Returns callbacks that refer to the given refinement requests, so the caller has to keep the requests alive.
   */
  exahype2::runner::SolverRepositoryCallbacks getIdleCallbacks(const std::vector<peano4::RefinementRequest>& requests) {
    exahype2::runner::SolverRepositoryCallbacks callbacks;
    callbacks.requestRefinementForGridConstruction = [] {};
    callbacks.allocate                             = [] {};
    callbacks.initialise                           = [] {};
    callbacks.performTimeStep                      = [] {};
    callbacks.regrid                               = []([[maybe_unused]] const peano4::Regrid& regrid) {};
    callbacks.plot                                 = [] {};
    callbacks.getRefinementRequests                = [&requests]() -> const std::vector<peano4::RefinementRequest>& {
      return requests;
    };
    callbacks.getMinTimeStamp = [] { return 0.0; };
    callbacks.getMaxTimeStamp = [] { return 0.0; };
    return callbacks;
  }

  void setNumberOfSnapshots(const int numberOfSnapshots) {
    std::string executable        = "UnitTests";
    std::string option            = "-ns";
    std::string value             = std::to_string(numberOfSnapshots);
    char*       arguments[]       = {executable.data(), option.data(), value.data(), nullptr};
    int         numberOfArguments = 3;
    exahype2::runner::RuntimeParameters::getInstance().configure(numberOfArguments, arguments);
  }

  /**
   * Only a configuration file switches the verbose output off. The rank and a random number in its
   * name keep the files of parallel test processes apart.
   */
  void setVerbose(const bool verbose) {
    const auto name = "runner-test-" + std::to_string(tarch::mpi::Rank::getInstance().getRank()) + "-"
      + std::to_string(std::random_device{}()) + ".json";
    const auto path = tarch::testing::getWritableTestDirectory() / std::filesystem::path(name);
    std::ofstream(path) << "{\"verbose\": " << (verbose ? "true" : "false") << "}";
    for (std::string configuration : {path.string(), std::string()}) {
      std::string executable        = "UnitTests";
      std::string option            = "--configFile";
      char*       arguments[]       = {executable.data(), option.data(), configuration.data(), nullptr};
      int         numberOfArguments = 3;
      exahype2::runner::RuntimeParameters::getInstance().configure(numberOfArguments, arguments);
    }
    std::filesystem::remove(path);
  }

  struct TimeLoopCalls final {
    int timeSteps{0};
    int plots{0};
    int records{0};
    int timeStepsBeforeTheFirstPlot{0};
    int timeStepsBeforeTheLastPlot{0};
    int timeStepsBeforeTheRecord{0};
    int exitCode{EXIT_SUCCESS};
  };

  /**
   * Returns the callback calls of a run and restores the global state, so the next unit test starts unaffected.
   */
  TimeLoopCalls runWithFixedTimeSteps(
    const double terminalTime,
    const int    numberOfSnapshots,
    const int    failingTimeStep = 0
  ) {
    constexpr double TimeStepSize             = 0.0078125;
    auto&            parameters               = exahype2::runner::RuntimeParameters::getInstance();
    const int        numberOfSnapshotsOnEntry = parameters.getNumberOfSnapshots();
    const auto&      rank                     = tarch::mpi::Rank::getInstance();
    const bool       isLastRank               = rank.getRank() == rank.getNumberOfRanks() - 1;
    prepareGridForARun();
    parameters.setGeneratedDefaults(terminalTime, terminalTime, Depth, Depth, "");
    setNumberOfSnapshots(numberOfSnapshots);

    const std::vector<peano4::RefinementRequest> requests;
    double                                       timeStamp = 0.0;
    TimeLoopCalls                                calls;
    auto                                         callbacks = getIdleCallbacks(requests);
    callbacks.performTimeStep                              = [&timeStamp, &calls, failingTimeStep, isLastRank] {
      timeStamp += TimeStepSize;
      calls.timeSteps++;
      // Fails on a single rank, so the test covers the reduction that stops the other ranks.
      if (isLastRank and calls.timeSteps == failingTimeStep) {
        tarch::triggerNonCriticalAssertion(
          "Terminated because a unit test fails this time step on purpose",
          "Received the time step " + std::to_string(failingTimeStep)
        );
      }
    };
    callbacks.plot = [&calls] {
      if (calls.plots == 0) {
        calls.timeStepsBeforeTheFirstPlot = calls.timeSteps;
      }
      calls.plots++;
      calls.timeStepsBeforeTheLastPlot = calls.timeSteps;
    };
    callbacks.recordLastTimeStamp = [&calls] {
      calls.records++;
      calls.timeStepsBeforeTheRecord = calls.timeSteps;
    };
    callbacks.getMinTimeStamp = [&timeStamp] { return timeStamp; };
    callbacks.getMaxTimeStamp = [&timeStamp] { return timeStamp; };
    exahype2::runner::Runner runner(
      tarch::la::Vector<DIMENSIONS, double>(0.0),
      tarch::la::Vector<DIMENSIONS, double>(1.0),
      std::bitset<DIMENSIONS>(),
      callbacks
    );
    calls.exitCode = runner.run();
    if (failingTimeStep > 0) {
      tarch::resetNonCriticalAssertion();
    }
    setNumberOfSnapshots(numberOfSnapshotsOnEntry);
    return calls;
  }

  constexpr std::size_t StepColumn  = exahype2::runner::BlockIndent;
  constexpr std::size_t RowColumn   = 2 * exahype2::runner::BlockIndent;
  constexpr std::size_t PhaseColumn = 3 * exahype2::runner::BlockIndent;

  struct LabelledLine final {
    std::size_t labelColumn{0};
    std::size_t valueColumn{0};
    std::string label{};
    std::string value{};
  };

  /**
   * Two spaces or more separate a label from its value. A rule returns an empty label.
   */
  LabelledLine readLabelledLine(const std::string& line) {
    const std::string left  = "│ ";
    const std::string right = " │";
    if (not line.starts_with(left)) {
      return {};
    }
    const auto text       = line.substr(left.size(), line.size() - left.size() - right.size());
    const auto labelStart = text.find_first_not_of(' ');
    if (labelStart == std::string::npos) {
      return {};
    }
    const auto textEnd  = text.find_last_not_of(' ') + 1;
    const auto labelEnd = std::min(text.find("  ", labelStart), textEnd);
    if (labelEnd == textEnd) {
      return {labelStart, labelStart, text.substr(labelStart, textEnd - labelStart), ""};
    }
    const auto valueStart = text.find_first_not_of(' ', labelEnd);
    return {
      labelStart,
      valueStart,
      text.substr(labelStart, labelEnd - labelStart),
      text.substr(valueStart, textEnd - valueStart)
    };
  }

  std::size_t findLine(
    const std::vector<std::string>& report,
    const std::string&              label,
    const std::size_t               labelColumn,
    const std::size_t               firstLine = 0
  ) {
    for (std::size_t line = firstLine; line < report.size(); line++) {
      const auto labelled = readLabelledLine(report[line]);
      if (labelled.label == label and labelled.labelColumn == labelColumn) {
        return line;
      }
    }
    return report.size();
  }

  std::vector<std::string> getRowLabelsBelow(const std::vector<std::string>& report, const std::size_t firstLine) {
    std::vector<std::string> labels;
    auto                     line = firstLine + 1;
    while (line < report.size() and readLabelledLine(report[line]).labelColumn == RowColumn) {
      labels.push_back(readLabelledLine(report[line]).label);
      line++;
    }
    return labels;
  }

  std::size_t findEndOfBlock(const std::vector<std::string>& report, const std::size_t firstLine) {
    auto line = firstLine;
    while (line < report.size() and report[line].starts_with("│")) {
      line++;
    }
    return line;
  }

  /**
   * Runs two time steps with one solver. The first time step requests the refinement of the centre
   * cell. The regrid sleeps in the data moves phase and deletes the request. Returns the report of
   * this rank and restores the verbose flag.
   */
  std::vector<std::string> getReportOfARunWithOneRegrid(const bool verbose) {
    auto&      parameters     = exahype2::runner::RuntimeParameters::getInstance();
    const bool verboseOnEntry = parameters.isVerbose();
    prepareGridForARun();
    parameters.setGeneratedDefaults(1.0, 1.0, Depth, Depth, "");
    setVerbose(verbose);
    std::vector<peano4::RefinementRequest> requests;
    std::vector<std::string>               report;
    int                                    timeSteps = 0;
    auto                                   callbacks = getIdleCallbacks(requests);
    callbacks.performTimeStep                        = [&requests, &timeSteps] {
      timeSteps++;
      if (timeSteps == 1) {
        requests.push_back(peano4::unittests::getRefinementOfCentreCell(Depth));
      }
    };
    callbacks.regrid = [&requests]([[maybe_unused]] const peano4::Regrid& regrid) {
      const peano4::GridPhaseTimes::ScopedPhase phase(peano4::GridPhase::DataMoves);
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
      requests.clear();
    };
    callbacks.getMinTimeStamp     = [&timeSteps] { return 0.5 * timeSteps; };
    callbacks.getMaxTimeStamp     = [&timeSteps] { return 0.5 * timeSteps; };
    callbacks.getSolverStatistics = [] {
      return exahype2::runner::SolverStatistics{{"Solver", {exahype2::runner::makeValueStatistic("dt", 0.5)}}};
    };
    exahype2::runner::Runner runner(
      tarch::la::Vector<DIMENSIONS, double>(0.0),
      tarch::la::Vector<DIMENSIONS, double>(1.0),
      std::bitset<DIMENSIONS>(),
      callbacks,
      [&report](const std::string& line) { report.push_back(line); }
    );
    runner.run();
    setVerbose(verboseOnEntry);
    return report;
  }
} // namespace

UNIT_TEST("A run sums the bytes, the cells and the cell degrees of freedom of the solvers over the ranks") {
  GIVEN("A regular grid prepared for a run and a runner whose solvers report fixed figures on every rank") {
    prepareGridForARun();
    const std::vector<peano4::RefinementRequest> requests;
    auto                                         callbacks = getIdleCallbacks(requests);
    callbacks.getAllocatedBytes                            = [] { return tarch::AllocatedBytes{300, 20}; };
    callbacks.getNumberOfSolverCells                       = [] { return std::uint64_t{10}; };
    callbacks.getNumberOfCellDOFs                          = [] { return std::uint64_t{640}; };
    exahype2::runner::Runner runner(
      tarch::la::Vector<DIMENSIONS, double>(0.0),
      tarch::la::Vector<DIMENSIONS, double>(1.0),
      std::bitset<DIMENSIONS>(),
      callbacks
    );
    const auto numberOfRanks = static_cast<std::uint64_t>(tarch::mpi::Rank::getInstance().getNumberOfRanks());

    WHEN("Every rank runs the program") {
      runner.run();
      const auto&         statistics        = exahype2::runner::getGlobalStatistics();
      const std::uint64_t solverHostBytes   = statistics.getGlobalSolverHostBytes();
      const std::uint64_t solverDeviceBytes = statistics.getGlobalSolverDeviceBytes();
      const std::uint64_t solverCells       = statistics.getGlobalNumberOfSolverCells();
      const std::uint64_t cellDOFs          = statistics.getGlobalNumberOfCellDOFs();

      THEN("The statistics count 300 host bytes, 20 device bytes, 10 cells and 640 degrees of freedom per rank") {
        VALIDATE_EQUALS(solverHostBytes, 300 * numberOfRanks);
        VALIDATE_EQUALS(solverDeviceBytes, 20 * numberOfRanks);
        VALIDATE_EQUALS(solverCells, 10 * numberOfRanks);
        VALIDATE_EQUALS(cellDOFs, 640 * numberOfRanks);
      }
    }
  }
}

UNIT_TEST("Every step of a run reads the sum of the values that the ranks add to the global reduction") {
  GIVEN("A prepared grid with the terminal time one and solvers that advance by one half per time step") {
    prepareGridForARun();
    exahype2::runner::RuntimeParameters::getInstance().setGeneratedDefaults(1.0, 1.0, Depth, Depth, "");
    const std::vector<peano4::RefinementRequest> requests;
    const auto    rank          = static_cast<std::uint64_t>(tarch::mpi::Rank::getInstance().getRank());
    const auto    numberOfRanks = static_cast<std::uint64_t>(tarch::mpi::Rank::getInstance().getNumberOfRanks());
    const auto    sumOfRanks    = numberOfRanks * (numberOfRanks + 1) / 2;
    int           timeSteps     = 0;
    int           slot          = -1;
    std::uint64_t additions     = 0;
    std::uint64_t reads         = 0;
    std::uint64_t mismatches    = 0;
    auto          callbacks     = getIdleCallbacks(requests);
    callbacks.performTimeStep   = [&timeSteps] { timeSteps++; };
    callbacks.getMinTimeStamp   = [&timeSteps] { return 0.5 * timeSteps; };
    callbacks.getMaxTimeStamp   = [&timeSteps] { return 0.5 * timeSteps; };
    callbacks.addLocalValuesToGlobalReduction = [&slot, &additions, rank](tarch::mpi::ReductionRecord& record) {
      additions++;
      slot = record.addSum((rank + 1) * additions);
    };
    callbacks.readValuesFromGlobalReduction =
      [&slot, &additions, &reads, &mismatches, sumOfRanks](const tarch::mpi::ReductionRecord& record) {
        reads++;
        if (record.getSum(slot) != additions * sumOfRanks) {
          mismatches++;
        }
      };
    exahype2::runner::Runner runner(
      tarch::la::Vector<DIMENSIONS, double>(0.0),
      tarch::la::Vector<DIMENSIONS, double>(1.0),
      std::bitset<DIMENSIONS>(),
      callbacks
    );

    WHEN("Every rank runs the program") {
      runner.run();

      THEN("Two time steps run, every step adds and reads once and every read returns the sum over the ranks") {
        VALIDATE_EQUALS(timeSteps, 2);
        VALIDATE(reads > std::uint64_t{2}, reads);
        VALIDATE_EQUALS(reads, additions);
        VALIDATE_EQUALS(mismatches, std::uint64_t{0});
      }
    }
  }
}

UNIT_TEST("The grid initialisation of a run applies only the votes of the initial condition") {
  GIVEN("A prepared grid, an initial condition that refines the centre once and a regrid that votes for a corner") {
    prepareGridForARun();
    peano4::RefinementRequest cornerRefinement{};
    cornerRefinement.setRefinementControl(peano4::RefinementRequest::RefinementControl::Refine);
    cornerRefinement.level        = Depth;
    cornerRefinement.latticeIndex = tarch::la::Vector<DIMENSIONS, int>(0);

    std::vector<peano4::RefinementRequest> requests;
    int                                    initialisations = 0;
    int                                    regrids         = 0;
    auto                                   callbacks       = getIdleCallbacks(requests);
    callbacks.initialise                                   = [&requests, &initialisations] {
      initialisations++;
      requests.clear();
      if (initialisations == 1) {
        requests.push_back(peano4::unittests::getRefinementOfCentreCell(Depth));
      }
    };
    callbacks.regrid = [&requests, &regrids, &cornerRefinement]([[maybe_unused]] const peano4::Regrid& regrid) {
      regrids++;
      requests = {cornerRefinement};
    };
    exahype2::runner::Runner runner(
      tarch::la::Vector<DIMENSIONS, double>(0.0),
      tarch::la::Vector<DIMENSIONS, double>(1.0),
      std::bitset<DIMENSIONS>(),
      callbacks
    );

    WHEN("Every rank runs the program") {
      runner.run();
      const auto& spacetree   = peano4::Spacetree::getInstance();
      const auto  centreChild = tarch::la::Vector<DIMENSIONS, int>(
        peano4::SubdivisionFactor * (peano4::topology::getCellsPerAxis(Depth) / 2) + 1
      );
      const auto corner = tarch::la::Vector<DIMENSIONS, int>(0);
      const int  refinedCentreCells =
        peano4::unittests::getGlobalSumOf(spacetree.getCellAt(Depth + 1, centreChild) >= 0 ? 1 : 0);
      const int coarseCornerCells = peano4::unittests::getGlobalSumOf(spacetree.getCellAt(Depth, corner) >= 0 ? 1 : 0);
      const int refinedCornerCells =
        peano4::unittests::getGlobalSumOf(spacetree.getCellAt(Depth + 1, corner) >= 0 ? 1 : 0);

      THEN("The centre refines, the corner stays coarse and two initialisations frame the one regrid") {
        VALIDATE_EQUALS(refinedCentreCells, 1);
        VALIDATE_EQUALS(coarseCornerCells, 1);
        VALIDATE_EQUALS(refinedCornerCells, 0);
        VALIDATE_EQUALS(initialisations, 2);
        VALIDATE_EQUALS(regrids, 1);
      }
    }
  }
}

UNIT_TEST("The grid construction, the grid initialisation, a time step and a regrid start their values in one column") {
  GIVEN("The report of a run with one solver and one regrid between its two time steps") {
    const auto report = getReportOfARunWithOneRegrid(false);

    WHEN("The test reads the first row of each of the four blocks and the rows below it") {
      const auto constructed = findLine(report, "Grid Constructed", StepColumn);
      const auto initialised = findLine(report, "Grid Initialised", StepColumn);
      const auto timeStep    = findLine(report, "Time Step 1", StepColumn);
      const auto regrid      = findLine(report, "Dynamic AMR", StepColumn);

      THEN("Grid rows follow the three grid blocks, the solver row the time step and all values start in one column") {
        VALIDATE(constructed < initialised and initialised < timeStep, constructed, initialised);
        VALIDATE(timeStep < regrid and regrid < report.size(), timeStep, regrid);
        const auto valueColumn = readLabelledLine(report[constructed]).valueColumn;
        for (const std::size_t first : {constructed, initialised, timeStep, regrid}) {
          VALIDATE_EQUALS(readLabelledLine(report[first]).valueColumn, valueColumn, report[first]);
          const auto firstRowBelow = readLabelledLine(report[first + 1]);
          VALIDATE_EQUALS(firstRowBelow.label, std::string(first == timeStep ? "Solver" : "Cells"));
          for (auto line = first + 1; readLabelledLine(report[line]).labelColumn == RowColumn; line++) {
            VALIDATE_EQUALS(readLabelledLine(report[line]).valueColumn, valueColumn, report[line]);
          }
        }
      }
    }
  }
}

UNIT_TEST("The summary of a run starts the values of its grid, memory and time rows in one column") {
  GIVEN("The report of a run with one solver and one regrid between its two time steps") {
    const auto report = getReportOfARunWithOneRegrid(false);

    WHEN("The test reads the summary from the grid title to the average time step") {
      const auto timeSpent = findLine(report, "Time Spent", StepColumn);
      const auto grid      = findLine(report, "Final Grid", StepColumn);
      const auto average   = findLine(report, "Average Time Step", RowColumn, timeSpent);
      const auto end       = findEndOfBlock(report, timeSpent);

      THEN("The grid title opens the summary behind a rule and every row with a value starts it in the same column") {
        VALIDATE(grid < timeSpent and timeSpent < average and average < end, grid, timeSpent);
        VALIDATE(report[grid - 1].starts_with("├"), report[grid - 1]);
        VALIDATE_EQUALS(findEndOfBlock(report, grid), end);
        const auto  valueColumn = readLabelledLine(report[average]).valueColumn;
        std::size_t rows        = 0;
        for (std::size_t line = grid; line < end; line++) {
          const auto row = readLabelledLine(report[line]);
          if (not row.value.empty()) {
            VALIDATE_EQUALS(row.labelColumn, RowColumn, report[line]);
            VALIDATE_EQUALS(row.valueColumn, valueColumn, report[line]);
            rows++;
          }
        }
        VALIDATE(rows >= std::size_t{10}, rows);
      }
    }
  }
}

UNIT_TEST("The final grid of the summary lists the rows of the constructed grid") {
  GIVEN("The report of a run with one solver and one regrid between its two time steps") {
    const auto report = getReportOfARunWithOneRegrid(false);

    WHEN("The test reads the labels of the rows below the constructed grid and below the final grid") {
      const auto constructed = findLine(report, "Grid Constructed", StepColumn);
      const auto finalGrid   = findLine(report, "Final Grid", StepColumn);
      const auto timeSpent   = findLine(report, "Time Spent", StepColumn);

      THEN("Both blocks list the same rows and the time rows follow the final grid") {
        const auto rows = getRowLabelsBelow(report, constructed);
        VALIDATE(constructed < finalGrid and finalGrid < report.size(), constructed, finalGrid);
        VALIDATE(rows.size() >= std::size_t{3}, rows.size());
        VALIDATE(rows == getRowLabelsBelow(report, finalGrid));
        VALIDATE_EQUALS(timeSpent, finalGrid + rows.size() + 1);
      }
    }
  }
}

UNIT_TEST("The summary of a verbose run lists the grid phases of a step kind below its row") {
  GIVEN("The report of a verbose run whose regrid sleeps one hundredth of a second in the data moves phase") {
    const auto report = getReportOfARunWithOneRegrid(true);

    WHEN("The test reads the rows of the time spent") {
      const auto timeSpent    = findLine(report, "Time Spent", StepColumn);
      const auto regrid       = findLine(report, "Dynamic AMR", RowColumn, timeSpent);
      const auto dataMoves    = findLine(report, "Data Moves", PhaseColumn, timeSpent);
      const auto betweenSteps = findLine(report, "Between Steps", RowColumn, timeSpent);

      THEN("The data moves are a phase of the dynamic AMR with one hundredth of a second or more") {
        VALIDATE(regrid < dataMoves and dataMoves < betweenSteps, regrid, dataMoves);
        VALIDATE(betweenSteps < report.size(), betweenSteps);
        for (std::size_t line = regrid + 1; line <= dataMoves; line++) {
          VALIDATE_EQUALS(readLabelledLine(report[line]).labelColumn, PhaseColumn, report[line]);
        }
        const auto regridRow    = readLabelledLine(report[regrid]);
        const auto dataMovesRow = readLabelledLine(report[dataMoves]);
        VALIDATE_EQUALS(dataMovesRow.valueColumn, regridRow.valueColumn);
        VALIDATE(std::stod(dataMovesRow.value) >= 0.01, dataMovesRow.value);
        VALIDATE(std::stod(regridRow.value) >= std::stod(dataMovesRow.value), regridRow.value);
      }
    }
  }
}

UNIT_TEST("The grid phases of a step kind add up to its wall clock") {
  GIVEN("The report of a verbose run whose regrid sleeps one hundredth of a second in the data moves phase") {
    const auto report = getReportOfARunWithOneRegrid(true);

    WHEN("The test adds the seconds of the phase rows below the dynamic AMR") {
      const auto timeSpent = findLine(report, "Time Spent", StepColumn);
      const auto regrid    = findLine(report, "Dynamic AMR", RowColumn, timeSpent);
      double     sum       = 0.0;
      auto       line      = regrid + 1;
      while (line < report.size() and readLabelledLine(report[line]).labelColumn == PhaseColumn) {
        sum += std::stod(readLabelledLine(report[line]).value);
        line++;
      }

      THEN("The sum equals the seconds of the dynamic AMR up to the last decimal of every row") {
        // Every row rounds to its last decimal. A phase that prints as zero stays out.
        constexpr double Rounding = 1e-4 * (peano4::NumberOfGridPhases + 1);
        const double     seconds  = std::stod(readLabelledLine(report[regrid]).value);
        VALIDATE(line > regrid + 1, line);
        VALIDATE(sum < seconds + Rounding and seconds < sum + Rounding, sum, seconds);
      }
    }
  }
}

UNIT_TEST("The summary of a run that is not verbose lists the step kinds and the time between the steps") {
  GIVEN("The report of a run whose regrid sleeps one hundredth of a second in the data moves phase") {
    const auto report = getReportOfARunWithOneRegrid(false);

    WHEN("The test reads the rows of the time spent") {
      const auto timeSpent    = findLine(report, "Time Spent", StepColumn);
      const auto regrid       = findLine(report, "Dynamic AMR", RowColumn, timeSpent);
      const auto betweenSteps = findLine(report, "Between Steps", RowColumn, timeSpent);
      const auto end          = findEndOfBlock(report, timeSpent);

      THEN("Every row below the title is a step kind, the time between the steps or an average") {
        VALIDATE(regrid < betweenSteps and betweenSteps < end, regrid, betweenSteps);
        VALIDATE(std::stod(readLabelledLine(report[regrid]).value) >= 0.01, report[regrid]);
        for (std::size_t line = timeSpent + 1; line < end; line++) {
          VALIDATE_EQUALS(readLabelledLine(report[line]).labelColumn, RowColumn, report[line]);
        }
      }
    }
  }
}

UNIT_TEST("The time loop plots before its first and after its last time step and records the last time stamp once") {
  GIVEN("Solvers whose time steps advance the time stamp by 1/128 up to the terminal time one tenth") {
    WHEN("Every rank runs the program with ten snapshots") {
      const TimeLoopCalls calls = runWithFixedTimeSteps(0.1, 10);

      THEN("More than two plots frame the time steps and the record of the last time stamp follows the last step") {
        VALIDATE(calls.timeSteps > 0, calls.timeSteps);
        VALIDATE(calls.plots > 2, calls.plots);
        VALIDATE_EQUALS(calls.timeStepsBeforeTheFirstPlot, 0);
        VALIDATE_EQUALS(calls.timeStepsBeforeTheLastPlot, calls.timeSteps);
        VALIDATE_EQUALS(calls.records, 1);
        VALIDATE_EQUALS(calls.timeStepsBeforeTheRecord, calls.timeSteps);
      }
    }

    WHEN("Every rank runs the program with one snapshot") {
      const TimeLoopCalls calls = runWithFixedTimeSteps(0.1, 1);

      THEN("One plot of the initial condition and one of the last time stamp frame the steps and one record follows") {
        VALIDATE(calls.timeSteps > 0, calls.timeSteps);
        VALIDATE_EQUALS(calls.plots, 2);
        VALIDATE_EQUALS(calls.timeStepsBeforeTheFirstPlot, 0);
        VALIDATE_EQUALS(calls.timeStepsBeforeTheLastPlot, calls.timeSteps);
        VALIDATE_EQUALS(calls.records, 1);
      }
    }
  }
}

UNIT_TEST("A run that ends at the time stamp zero plots the initial condition once if plotting is on") {
  GIVEN("Solvers whose time steps advance the time stamp by 1/128 and the terminal time zero") {
    WHEN("Every rank runs the program with ten snapshots") {
      const TimeLoopCalls calls = runWithFixedTimeSteps(0.0, 10);

      THEN("One plot of the initial condition and one record of the last time stamp follow zero time steps") {
        VALIDATE_EQUALS(calls.timeSteps, 0);
        VALIDATE_EQUALS(calls.plots, 1);
        VALIDATE_EQUALS(calls.records, 1);
      }
    }

    WHEN("Every rank runs the program with zero snapshots") {
      const TimeLoopCalls calls = runWithFixedTimeSteps(0.0, 0);

      THEN("One record of the last time stamp follows zero time steps and zero plots") {
        VALIDATE_EQUALS(calls.timeSteps, 0);
        VALIDATE_EQUALS(calls.plots, 0);
        VALIDATE_EQUALS(calls.records, 1);
      }
    }
  }
}

UNIT_TEST("A failed run plots its final state once if plotting is on") {
  GIVEN("Solvers whose third time step raises a non-critical assertion on the last rank") {
    constexpr int FailingTimeStep = 3;

    WHEN("Every rank runs the program with one snapshot") {
      const TimeLoopCalls calls = runWithFixedTimeSteps(0.1, 1, FailingTimeStep);

      THEN("One plot of the initial condition and one of the final state frame three time steps on every rank") {
        VALIDATE_EQUALS(calls.timeSteps, FailingTimeStep);
        VALIDATE_EQUALS(calls.plots, 2);
        VALIDATE_EQUALS(calls.timeStepsBeforeTheLastPlot, FailingTimeStep);
        VALIDATE_EQUALS(calls.records, 1);
        VALIDATE_EQUALS(calls.exitCode, EXIT_FAILURE);
      }
    }

    WHEN("Every rank runs the program with zero snapshots") {
      const TimeLoopCalls calls = runWithFixedTimeSteps(0.1, 0, FailingTimeStep);

      THEN("Every rank stops after three time steps and zero plots") {
        VALIDATE_EQUALS(calls.timeSteps, FailingTimeStep);
        VALIDATE_EQUALS(calls.plots, 0);
        VALIDATE_EQUALS(calls.records, 1);
        VALIDATE_EQUALS(calls.exitCode, EXIT_FAILURE);
      }
    }

    WHEN("Every rank runs the program with a negative number of snapshots") {
      const TimeLoopCalls calls = runWithFixedTimeSteps(0.1, -1, FailingTimeStep);

      THEN("Every rank stops after three time steps and zero plots") {
        VALIDATE_EQUALS(calls.timeSteps, FailingTimeStep);
        VALIDATE_EQUALS(calls.plots, 0);
        VALIDATE_EQUALS(calls.records, 1);
        VALIDATE_EQUALS(calls.exitCode, EXIT_FAILURE);
      }
    }
  }
}
