// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "exahype2/runner/Runner.h"

#include "exahype2/runner/RuntimeParameters.h"
#include "exahype2/runner/Statistics.h"
#include "peano4/CellConnectivity.h"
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
   * Builds the regular grid of Depth levels and sets the runtime parameters to Depth levels and the terminal time zero.
   * The grid construction of a run then keeps this grid. Solvers at the time stamp zero have reached the terminal time.
   */
  void prepareGridForARun() {
    peano4::unittests::buildRegularGrid(Depth);
    exahype2::runner::RuntimeParameters::getInstance().setGeneratedDefaults(0.0, 0.0, Depth, Depth, "");
  }

  /**
   * Returns callbacks with empty phases and solvers that stay at the time stamp zero. The callbacks
   * return requests as their refinement requests. The caller keeps requests alive as long as the callbacks.
   */
  exahype2::runner::SolverRepositoryCallbacks getIdleCallbacks(const std::vector<peano4::RefinementRequest>& requests) {
    exahype2::runner::SolverRepositoryCallbacks callbacks;
    callbacks.requestRefinementForGridConstruction = [] {};
    callbacks.allocate                             = [] {};
    callbacks.initialise                           = [] {};
    callbacks.performTimeStep                      = [] {};
    callbacks.regrid                               = []([[maybe_unused]] const peano4::Regrid& regrid) {};
    callbacks.plotVolume                           = [] {};
    callbacks.getRefinementRequests                = [&requests]() -> const std::vector<peano4::RefinementRequest>& {
      return requests;
    };
    callbacks.getMinTimeStamp = [] { return 0.0; };
    callbacks.getMaxTimeStamp = [] { return 0.0; };
    return callbacks;
  }

  /**
   * Passes the options to the runtime parameters as a command line does.
   */
  void configureParameters(std::vector<std::string> options) {
    options.insert(options.begin(), "UnitTests");
    std::vector<char*> arguments;
    for (auto& option : options) {
      arguments.push_back(option.data());
    }
    arguments.push_back(nullptr);
    int numberOfArguments = static_cast<int>(options.size());
    exahype2::runner::RuntimeParameters::getInstance().configure(numberOfArguments, arguments.data());
  }

  struct TimeLoopCalls final {
    int timeSteps{0};
    int volumePlots{0};
    int facePlots{0};
    int records{0};
    int timeStepsBeforeTheFirstPlot{0};
    int timeStepsBeforeTheLastPlot{0};
    int timeStepsBeforeTheLastFacePlot{0};
    int timeStepsBeforeTheRecord{0};
    int exitCode{EXIT_SUCCESS};
  };

  /**
   * Runs the program up to the terminal time one tenth with the snapshot options and solvers whose time steps advance
   * the time stamp by 1/128. A positive failingTimeStep raises a non-critical assertion in that time step. Without
   * withFacePlots, the callbacks have no face plot. Returns the calls of the callbacks and the exit code, and restores
   * the number of snapshots and the assertion state. The volume and face snapshots take the value of -ns again.
   */
  TimeLoopCalls runWithFixedTimeSteps(
    const std::vector<std::string>& snapshotOptions,
    const int                       failingTimeStep = 0,
    const bool                      withFacePlots   = true
  ) {
    constexpr double TerminalTime     = 0.1;
    constexpr double TimeStepSize     = 0.0078125;
    auto&            parameters       = exahype2::runner::RuntimeParameters::getInstance();
    const auto       snapshotsOnEntry = std::to_string(parameters.getNumberOfSnapshots());
    prepareGridForARun();
    parameters.setGeneratedDefaults(TerminalTime, TerminalTime, Depth, Depth, "");
    configureParameters(snapshotOptions);

    const std::vector<peano4::RefinementRequest> requests;
    double                                       timeStamp = 0.0;
    TimeLoopCalls                                calls;
    auto                                         callbacks = getIdleCallbacks(requests);
    callbacks.performTimeStep                              = [&timeStamp, &calls, failingTimeStep] {
      timeStamp += TimeStepSize;
      calls.timeSteps++;
      if (calls.timeSteps == failingTimeStep) {
        tarch::triggerNonCriticalAssertion("The test fails this time step.", "");
      }
    };
    callbacks.plotVolume = [&calls] {
      if (calls.volumePlots == 0) {
        calls.timeStepsBeforeTheFirstPlot = calls.timeSteps;
      }
      calls.volumePlots++;
      calls.timeStepsBeforeTheLastPlot = calls.timeSteps;
    };
    if (withFacePlots) {
      callbacks.plotFaces = [&calls] {
        calls.facePlots++;
        calls.timeStepsBeforeTheLastFacePlot = calls.timeSteps;
      };
    }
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
    tarch::resetNonCriticalAssertion();
    configureParameters({"-ns", snapshotsOnEntry, "-nsv", "-1", "-nsf", "-1"});
    return calls;
  }
} // namespace

UNIT_TEST("A run sums the bytes, the cells and the cell degrees of freedom of the solvers over the ranks") {
  GIVEN("A regular grid prepared for a run and a runner whose solvers report fixed figures on every rank") {
    prepareGridForARun();
    const std::vector<peano4::RefinementRequest> requests;
    auto                                         callbacks = getIdleCallbacks(requests);
    callbacks.getAllocatedBytes                            = [] { return tarch::AllocatedBytes{300, 20}; };
    callbacks.getNumberOfSolverCells                       = [] { return std::uint64_t{10}; };
    callbacks.getNumberOfCellDoFs                          = [] { return std::uint64_t{640}; };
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
      const std::uint64_t cellDoFs          = statistics.getGlobalNumberOfCellDoFs();

      THEN("The statistics count 300 host bytes, 20 device bytes, 10 cells and 640 degrees of freedom per rank") {
        VALIDATE_EQUALS(solverHostBytes, 300 * numberOfRanks);
        VALIDATE_EQUALS(solverDeviceBytes, 20 * numberOfRanks);
        VALIDATE_EQUALS(solverCells, 10 * numberOfRanks);
        VALIDATE_EQUALS(cellDoFs, 640 * numberOfRanks);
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

UNIT_TEST("The time loop plots before its first and after its last time step and records the last time stamp once") {
  GIVEN("Solvers whose time steps advance the time stamp by 1/128 up to the terminal time one tenth") {
    WHEN("Every rank runs the program with ten snapshots") {
      const TimeLoopCalls calls = runWithFixedTimeSteps({"-ns", "10"});

      THEN("More than two plots frame the time steps, the faces plot with the volume and one record follows") {
        VALIDATE(calls.timeSteps > 0, calls.timeSteps);
        VALIDATE(calls.volumePlots > 2, calls.volumePlots);
        VALIDATE_EQUALS(calls.facePlots, calls.volumePlots);
        VALIDATE_EQUALS(calls.timeStepsBeforeTheFirstPlot, 0);
        VALIDATE_EQUALS(calls.timeStepsBeforeTheLastPlot, calls.timeSteps);
        VALIDATE_EQUALS(calls.records, 1);
        VALIDATE_EQUALS(calls.timeStepsBeforeTheRecord, calls.timeSteps);
      }
    }

    WHEN("Every rank runs the program with one snapshot") {
      const TimeLoopCalls calls = runWithFixedTimeSteps({"-ns", "1"});

      THEN("One plot of the initial condition and one of the last time stamp frame the steps and one record follows") {
        VALIDATE(calls.timeSteps > 0, calls.timeSteps);
        VALIDATE_EQUALS(calls.volumePlots, 2);
        VALIDATE_EQUALS(calls.facePlots, 2);
        VALIDATE_EQUALS(calls.timeStepsBeforeTheFirstPlot, 0);
        VALIDATE_EQUALS(calls.timeStepsBeforeTheLastPlot, calls.timeSteps);
        VALIDATE_EQUALS(calls.records, 1);
      }
    }
  }
}

UNIT_TEST("A run that fails writes its final snapshot only if it writes snapshots") {
  GIVEN("Solvers whose third time step raises a non-critical assertion") {
    constexpr int FailingTimeStep = 3;

    WHEN("Every rank runs the program with one snapshot") {
      const TimeLoopCalls calls = runWithFixedTimeSteps({"-ns", "1"}, FailingTimeStep);

      THEN("The run stops after the third step with a plot of the initial condition and one of the final state") {
        VALIDATE_EQUALS(calls.timeSteps, FailingTimeStep);
        VALIDATE_EQUALS(calls.volumePlots, 2);
        VALIDATE_EQUALS(calls.facePlots, 2);
        VALIDATE_EQUALS(calls.timeStepsBeforeTheLastPlot, FailingTimeStep);
        VALIDATE_EQUALS(calls.exitCode, EXIT_FAILURE);
      }
    }

    WHEN("Every rank runs the program without snapshots") {
      const TimeLoopCalls calls = runWithFixedTimeSteps({"-ns", "0"}, FailingTimeStep);

      THEN("The run stops after the third step without a plot") {
        VALIDATE_EQUALS(calls.timeSteps, FailingTimeStep);
        VALIDATE_EQUALS(calls.volumePlots, 0);
        VALIDATE_EQUALS(calls.facePlots, 0);
        VALIDATE_EQUALS(calls.exitCode, EXIT_FAILURE);
      }
    }
  }
}

UNIT_TEST("Volume and face snapshots follow their own numbers of snapshots") {
  GIVEN("Solvers whose time steps advance the time stamp by 1/128 up to the terminal time one tenth") {
    WHEN("Every rank runs the program with two volume and five face snapshots") {
      const TimeLoopCalls calls = runWithFixedTimeSteps({"-ns", "10", "-nsv", "2", "-nsf", "5"});

      THEN("The initial plot and two volume and five face snapshots follow and both end after the last step") {
        VALIDATE_EQUALS(calls.volumePlots, 3);
        VALIDATE_EQUALS(calls.facePlots, 6);
        VALIDATE_EQUALS(calls.timeStepsBeforeTheLastPlot, calls.timeSteps);
        VALIDATE_EQUALS(calls.timeStepsBeforeTheLastFacePlot, calls.timeSteps);
        VALIDATE_EQUALS(calls.records, 1);
      }
    }

    WHEN("Every rank runs the program without volume snapshots and with one face snapshot") {
      const TimeLoopCalls calls = runWithFixedTimeSteps({"-ns", "10", "-nsv", "0", "-nsf", "1"});

      THEN("No volume plot runs and the faces plot the initial condition and the last time stamp") {
        VALIDATE(calls.timeSteps > 0, calls.timeSteps);
        VALIDATE_EQUALS(calls.volumePlots, 0);
        VALIDATE_EQUALS(calls.facePlots, 2);
        VALIDATE_EQUALS(calls.timeStepsBeforeTheLastFacePlot, calls.timeSteps);
      }
    }

    WHEN("Every rank runs the program with face snapshots but without a face plot") {
      const TimeLoopCalls calls = runWithFixedTimeSteps({"-ns", "10", "-nsv", "1", "-nsf", "5"}, 0, false);

      THEN("Only the two volume plots run") {
        VALIDATE_EQUALS(calls.volumePlots, 2);
        VALIDATE_EQUALS(calls.facePlots, 0);
      }
    }
  }
}
