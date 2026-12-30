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
    callbacks.getRefinementRequests                = [&requests]() -> const std::vector<peano4::RefinementRequest>& {
      return requests;
    };
    callbacks.getMinTimeStamp = [] { return 0.0; };
    callbacks.getMaxTimeStamp = [] { return 0.0; };
    return callbacks;
  }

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
    int numberOfTimeSteps{0};
    int numberOfVolumePlots{0};
    int numberOfFacePlots{0};
    int numberOfParticlePlots{0};
    int numberOfRecords{0};
    int numberOfTimeStepsBeforeTheFirstPlot{0};
    int numberOfTimeStepsBeforeTheLastPlot{0};
    int numberOfTimeStepsBeforeTheLastFacePlot{0};
    int numberOfTimeStepsBeforeTheLastParticlePlot{0};
    int numberOfTimeStepsBeforeTheRecord{0};
    int exitCode{EXIT_SUCCESS};
  };

  struct PlottedKinds final {
    bool volumes{true};
    bool faces{true};
    bool particles{true};
  };

  /**
   * Returns the callback calls of a run and restores the global state, so the next unit test starts unaffected.
   */
  TimeLoopCalls runWithFixedTimeSteps(
    const double                    endTime,
    const std::vector<std::string>& options,
    const std::optional<int>        numberOfTimeStepsBeforeTheFailure = std::nullopt,
    const PlottedKinds&             plottedKinds                      = {}
  ) {
    constexpr double TimeStepSize             = 0.0078125;
    auto&            parameters               = exahype2::runner::RuntimeParameters::getInstance();
    const auto       numberOfSnapshotsOnEntry = std::to_string(parameters.getNumberOfSnapshots());
    const auto       numberOfTimeStepsOnEntry = std::to_string(parameters.getNumberOfTimeSteps());
    const auto&      rank                     = tarch::mpi::Rank::getInstance();
    const bool       isLastRank               = rank.getRank() == rank.getNumberOfRanks() - 1;
    prepareGridForARun();
    parameters.setGeneratedDefaults(endTime, endTime, Depth, Depth, "");
    configureParameters(options);

    const std::vector<peano4::RefinementRequest> requests;
    double                                       timeStamp = 0.0;
    TimeLoopCalls                                calls;
    const auto failOnPurpose = [&calls, numberOfTimeStepsBeforeTheFailure, isLastRank] {
      // Fails on a single rank, so the test covers the reduction that stops the other ranks.
      if (isLastRank and calls.numberOfTimeSteps == numberOfTimeStepsBeforeTheFailure) {
        tarch::triggerNonCriticalAssertion(
          "Terminated because a unit test fails this step on purpose",
          "Received the time step " + std::to_string(calls.numberOfTimeSteps)
        );
      }
    };
    auto callbacks            = getIdleCallbacks(requests);
    callbacks.initialise      = failOnPurpose;
    callbacks.performTimeStep = [&timeStamp, &calls, failOnPurpose] {
      timeStamp += TimeStepSize;
      calls.numberOfTimeSteps++;
      failOnPurpose();
    };
    if (plottedKinds.volumes) {
      callbacks.plotVolumes = [&calls] {
        if (calls.numberOfVolumePlots == 0) {
          calls.numberOfTimeStepsBeforeTheFirstPlot = calls.numberOfTimeSteps;
        }
        calls.numberOfVolumePlots++;
        calls.numberOfTimeStepsBeforeTheLastPlot = calls.numberOfTimeSteps;
      };
    }
    if (plottedKinds.faces) {
      callbacks.plotFaces = [&calls] {
        calls.numberOfFacePlots++;
        calls.numberOfTimeStepsBeforeTheLastFacePlot = calls.numberOfTimeSteps;
      };
    }
    if (plottedKinds.particles) {
      callbacks.plotParticles = [&calls] {
        calls.numberOfParticlePlots++;
        calls.numberOfTimeStepsBeforeTheLastParticlePlot = calls.numberOfTimeSteps;
      };
    }
    callbacks.recordLastTimeStamp = [&calls] {
      calls.numberOfRecords++;
      calls.numberOfTimeStepsBeforeTheRecord = calls.numberOfTimeSteps;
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
    if (numberOfTimeStepsBeforeTheFailure.has_value()) {
      tarch::resetNonCriticalAssertion();
    }
    configureParameters({"-ns", numberOfSnapshotsOnEntry, "-nt", numberOfTimeStepsOnEntry});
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
      const auto&         statistics          = exahype2::runner::getGlobalStatistics();
      const std::uint64_t solverHostBytes     = statistics.getGlobalSolverHostBytes();
      const std::uint64_t solverDeviceBytes   = statistics.getGlobalSolverDeviceBytes();
      const std::uint64_t numberOfSolverCells = statistics.getGlobalNumberOfSolverCells();
      const std::uint64_t numberOfCellDOFs    = statistics.getGlobalNumberOfCellDOFs();

      THEN("The statistics count 300 host bytes, 20 device bytes, 10 cells and 640 degrees of freedom per rank") {
        VALIDATE_EQUALS(solverHostBytes, 300 * numberOfRanks);
        VALIDATE_EQUALS(solverDeviceBytes, 20 * numberOfRanks);
        VALIDATE_EQUALS(numberOfSolverCells, 10 * numberOfRanks);
        VALIDATE_EQUALS(numberOfCellDOFs, 640 * numberOfRanks);
      }
    }
  }
}

UNIT_TEST("Every step of a run reads the sum of the values that the ranks add to the global reduction") {
  GIVEN("A prepared grid with the end time one and solvers that advance by one half per time step") {
    prepareGridForARun();
    exahype2::runner::RuntimeParameters::getInstance().setGeneratedDefaults(1.0, 1.0, Depth, Depth, "");
    const std::vector<peano4::RefinementRequest> requests;
    const auto    rank               = static_cast<std::uint64_t>(tarch::mpi::Rank::getInstance().getRank());
    const auto    numberOfRanks      = static_cast<std::uint64_t>(tarch::mpi::Rank::getInstance().getNumberOfRanks());
    const auto    sumOfRanks         = numberOfRanks * (numberOfRanks + 1) / 2;
    int           numberOfTimeSteps  = 0;
    int           slot               = -1;
    std::uint64_t numberOfAdditions  = 0;
    std::uint64_t numberOfReads      = 0;
    std::uint64_t numberOfMismatches = 0;
    auto          callbacks          = getIdleCallbacks(requests);
    callbacks.performTimeStep        = [&numberOfTimeSteps] { numberOfTimeSteps++; };
    callbacks.getMinTimeStamp        = [&numberOfTimeSteps] { return 0.5 * numberOfTimeSteps; };
    callbacks.getMaxTimeStamp        = [&numberOfTimeSteps] { return 0.5 * numberOfTimeSteps; };
    callbacks.addLocalValuesToGlobalReduction = [&slot, &numberOfAdditions, rank](tarch::mpi::ReductionRecord& record) {
      numberOfAdditions++;
      slot = record.addSum((rank + 1) * numberOfAdditions);
    };
    callbacks.readValuesFromGlobalReduction = [&slot,
                                               &numberOfAdditions,
                                               &numberOfReads,
                                               &numberOfMismatches,
                                               sumOfRanks](const tarch::mpi::ReductionRecord& record) {
      numberOfReads++;
      if (record.getSum(slot) != numberOfAdditions * sumOfRanks) {
        numberOfMismatches++;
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
        VALIDATE_EQUALS(numberOfTimeSteps, 2);
        VALIDATE(numberOfReads > std::uint64_t{2}, numberOfReads);
        VALIDATE_EQUALS(numberOfReads, numberOfAdditions);
        VALIDATE_EQUALS(numberOfMismatches, std::uint64_t{0});
      }
    }
  }
}

UNIT_TEST("The grid initialisation of a run applies only the votes of the initial condition") {
  GIVEN("A prepared grid, an initial condition that refines the centre once and a regrid that votes for a corner") {
    prepareGridForARun();
    peano4::RefinementRequest cornerRefinement{};
    cornerRefinement.setRefinementControl(peano4::RefinementRequest::RefinementControl::Refine);
    cornerRefinement.level   = Depth;
    cornerRefinement.lattice = tarch::la::Vector<DIMENSIONS, int>(0);

    std::vector<peano4::RefinementRequest> requests;
    int                                    numberOfInitialisations = 0;
    int                                    numberOfRegrids         = 0;
    auto                                   callbacks               = getIdleCallbacks(requests);
    callbacks.initialise                                           = [&requests, &numberOfInitialisations] {
      numberOfInitialisations++;
      requests.clear();
      if (numberOfInitialisations == 1) {
        requests.push_back(peano4::unittests::getRefinementOfCentreCell(Depth));
      }
    };
    callbacks.regrid = [&requests, &numberOfRegrids, &cornerRefinement]([[maybe_unused]] const peano4::Regrid& regrid) {
      numberOfRegrids++;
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
      static constexpr tarch::la::Vector<DIMENSIONS, int> Corner(0);
      const tarch::la::Vector<DIMENSIONS, int>            centreChild(
        peano4::SubdivisionFactor * (peano4::topology::getCellsPerAxis(Depth) / 2) + 1
      );

      const auto& spacetree = peano4::Spacetree::getInstance();
      const int   numberOfRefinedCentreCells =
        peano4::unittests::getGlobalSumOf(spacetree.getCellAt(Depth + 1, centreChild) >= 0 ? 1 : 0);
      const int numberOfCoarseCornerCells =
        peano4::unittests::getGlobalSumOf(spacetree.getCellAt(Depth, Corner) >= 0 ? 1 : 0);
      const int numberOfRefinedCornerCells =
        peano4::unittests::getGlobalSumOf(spacetree.getCellAt(Depth + 1, Corner) >= 0 ? 1 : 0);

      THEN("The centre refines, the corner stays coarse and two initialisations frame the one regrid") {
        VALIDATE_EQUALS(numberOfRefinedCentreCells, 1);
        VALIDATE_EQUALS(numberOfCoarseCornerCells, 1);
        VALIDATE_EQUALS(numberOfRefinedCornerCells, 0);
        VALIDATE_EQUALS(numberOfInitialisations, 2);
        VALIDATE_EQUALS(numberOfRegrids, 1);
      }
    }
  }
}

UNIT_TEST("The time loop plots before its first and after its last time step and records the last time stamp once") {
  GIVEN("Solvers whose time steps advance the time stamp by 1/128 up to the end time one tenth") {
    WHEN("Every rank runs the program with ten snapshots") {
      const TimeLoopCalls calls = runWithFixedTimeSteps(0.1, {"-ns", "10"});

      THEN("More than two plots of every kind frame the time steps and one record follows") {
        VALIDATE(calls.numberOfTimeSteps > 0, calls.numberOfTimeSteps);
        VALIDATE(calls.numberOfVolumePlots > 2, calls.numberOfVolumePlots);
        VALIDATE_EQUALS(calls.numberOfFacePlots, calls.numberOfVolumePlots);
        VALIDATE_EQUALS(calls.numberOfParticlePlots, calls.numberOfVolumePlots);
        VALIDATE_EQUALS(calls.numberOfTimeStepsBeforeTheFirstPlot, 0);
        VALIDATE_EQUALS(calls.numberOfTimeStepsBeforeTheLastPlot, calls.numberOfTimeSteps);
        VALIDATE_EQUALS(calls.numberOfRecords, 1);
        VALIDATE_EQUALS(calls.numberOfTimeStepsBeforeTheRecord, calls.numberOfTimeSteps);
      }
    }

    WHEN("Every rank runs the program with one snapshot") {
      const TimeLoopCalls calls = runWithFixedTimeSteps(0.1, {"-ns", "1"});

      THEN("One plot of the initial condition and one of the last time stamp frame the steps and one record follows") {
        VALIDATE(calls.numberOfTimeSteps > 0, calls.numberOfTimeSteps);
        VALIDATE_EQUALS(calls.numberOfVolumePlots, 2);
        VALIDATE_EQUALS(calls.numberOfFacePlots, 2);
        VALIDATE_EQUALS(calls.numberOfTimeStepsBeforeTheFirstPlot, 0);
        VALIDATE_EQUALS(calls.numberOfTimeStepsBeforeTheLastPlot, calls.numberOfTimeSteps);
        VALIDATE_EQUALS(calls.numberOfRecords, 1);
      }
    }
  }
}

UNIT_TEST("A run that ends at the time stamp zero plots the initial condition once if plotting is on") {
  GIVEN("Solvers whose time steps advance the time stamp by 1/128 and the end time zero") {
    WHEN("Every rank runs the program with ten snapshots") {
      const TimeLoopCalls calls = runWithFixedTimeSteps(0.0, {"-ns", "10"});

      THEN("One plot of the initial condition and one record of the last time stamp follow zero time steps") {
        VALIDATE_EQUALS(calls.numberOfTimeSteps, 0);
        VALIDATE_EQUALS(calls.numberOfVolumePlots, 1);
        VALIDATE_EQUALS(calls.numberOfFacePlots, 1);
        VALIDATE_EQUALS(calls.numberOfRecords, 1);
      }
    }

    WHEN("Every rank runs the program with zero snapshots") {
      const TimeLoopCalls calls = runWithFixedTimeSteps(0.0, {"-ns", "0"});

      THEN("One record of the last time stamp follows zero time steps and zero plots") {
        VALIDATE_EQUALS(calls.numberOfTimeSteps, 0);
        VALIDATE_EQUALS(calls.numberOfVolumePlots, 0);
        VALIDATE_EQUALS(calls.numberOfFacePlots, 0);
        VALIDATE_EQUALS(calls.numberOfRecords, 1);
      }
    }
  }
}

UNIT_TEST("A failed run plots its final state once if plotting is on") {
  GIVEN("Solvers whose third time step triggers a non-critical assertion on the last rank") {
    constexpr int FailingTimeStep = 3;

    WHEN("Every rank runs the program with one snapshot") {
      const TimeLoopCalls calls = runWithFixedTimeSteps(0.1, {"-ns", "1"}, FailingTimeStep);

      THEN("One plot of the initial condition and one of the final state frame three time steps on every rank") {
        VALIDATE_EQUALS(calls.numberOfTimeSteps, FailingTimeStep);
        VALIDATE_EQUALS(calls.numberOfVolumePlots, 2);
        VALIDATE_EQUALS(calls.numberOfFacePlots, 2);
        VALIDATE_EQUALS(calls.numberOfTimeStepsBeforeTheLastPlot, FailingTimeStep);
        VALIDATE_EQUALS(calls.numberOfRecords, 1);
        VALIDATE_EQUALS(calls.exitCode, EXIT_FAILURE);
      }
    }

    WHEN("Every rank runs the program with zero snapshots") {
      const TimeLoopCalls calls = runWithFixedTimeSteps(0.1, {"-ns", "0"}, FailingTimeStep);

      THEN("Every rank stops after three time steps and zero plots") {
        VALIDATE_EQUALS(calls.numberOfTimeSteps, FailingTimeStep);
        VALIDATE_EQUALS(calls.numberOfVolumePlots, 0);
        VALIDATE_EQUALS(calls.numberOfFacePlots, 0);
        VALIDATE_EQUALS(calls.numberOfRecords, 1);
        VALIDATE_EQUALS(calls.exitCode, EXIT_FAILURE);
      }
    }

    WHEN("Every rank runs the program with a negative number of snapshots") {
      const TimeLoopCalls calls = runWithFixedTimeSteps(0.1, {"-ns", "-1"}, FailingTimeStep);

      THEN("Every rank stops after three time steps and zero plots") {
        VALIDATE_EQUALS(calls.numberOfTimeSteps, FailingTimeStep);
        VALIDATE_EQUALS(calls.numberOfVolumePlots, 0);
        VALIDATE_EQUALS(calls.numberOfFacePlots, 0);
        VALIDATE_EQUALS(calls.numberOfRecords, 1);
        VALIDATE_EQUALS(calls.exitCode, EXIT_FAILURE);
      }
    }

    WHEN("Every rank runs the program with one snapshot and a limit of ten time steps") {
      const TimeLoopCalls calls = runWithFixedTimeSteps(0.1, {"-ns", "1", "-nt", "10"}, FailingTimeStep);

      THEN("One plot of the initial condition and one of the final state frame three time steps on every rank") {
        VALIDATE_EQUALS(calls.numberOfTimeSteps, FailingTimeStep);
        VALIDATE_EQUALS(calls.numberOfVolumePlots, 2);
        VALIDATE_EQUALS(calls.numberOfFacePlots, 2);
        VALIDATE_EQUALS(calls.numberOfTimeStepsBeforeTheLastPlot, FailingTimeStep);
        VALIDATE_EQUALS(calls.numberOfRecords, 1);
        VALIDATE_EQUALS(calls.exitCode, EXIT_FAILURE);
      }
    }
  }

  GIVEN("Solvers whose initialisation triggers a non-critical assertion on the last rank") {
    constexpr int NumberOfTimeStepsBeforeTheFailure = 0;

    WHEN("Every rank runs the program with ten snapshots") {
      const TimeLoopCalls calls = runWithFixedTimeSteps(0.1, {"-ns", "10"}, NumberOfTimeStepsBeforeTheFailure);

      THEN("Every rank plots the initial condition once and stops before the first time step") {
        VALIDATE_EQUALS(calls.numberOfTimeSteps, 0);
        VALIDATE_EQUALS(calls.numberOfVolumePlots, 1);
        VALIDATE_EQUALS(calls.numberOfFacePlots, 1);
        VALIDATE_EQUALS(calls.numberOfRecords, 1);
        VALIDATE_EQUALS(calls.exitCode, EXIT_FAILURE);
      }
    }

    WHEN("Every rank runs the program with zero snapshots") {
      const TimeLoopCalls calls = runWithFixedTimeSteps(0.1, {"-ns", "0"}, NumberOfTimeStepsBeforeTheFailure);

      THEN("Every rank stops before the first time step and the first plot") {
        VALIDATE_EQUALS(calls.numberOfTimeSteps, 0);
        VALIDATE_EQUALS(calls.numberOfVolumePlots, 0);
        VALIDATE_EQUALS(calls.numberOfFacePlots, 0);
        VALIDATE_EQUALS(calls.numberOfRecords, 1);
        VALIDATE_EQUALS(calls.exitCode, EXIT_FAILURE);
      }
    }
  }
}

UNIT_TEST("Volume, face and particle snapshots follow their own numbers of snapshots") {
  GIVEN("Solvers whose time steps advance the time stamp by 1/128 up to the end time one tenth") {
    WHEN("Every rank runs the program with two volume, five face and three particle snapshots") {
      const TimeLoopCalls calls = runWithFixedTimeSteps(0.1, {"-ns", "10", "-nsv", "2", "-nsf", "5", "-nsp", "3"});

      THEN("Every kind plots the initial condition and its own number of snapshots and ends after the last step") {
        VALIDATE_EQUALS(calls.numberOfVolumePlots, 3);
        VALIDATE_EQUALS(calls.numberOfFacePlots, 6);
        VALIDATE_EQUALS(calls.numberOfParticlePlots, 4);
        VALIDATE_EQUALS(calls.numberOfTimeStepsBeforeTheLastPlot, calls.numberOfTimeSteps);
        VALIDATE_EQUALS(calls.numberOfTimeStepsBeforeTheLastFacePlot, calls.numberOfTimeSteps);
        VALIDATE_EQUALS(calls.numberOfTimeStepsBeforeTheLastParticlePlot, calls.numberOfTimeSteps);
        VALIDATE_EQUALS(calls.numberOfRecords, 1);
      }
    }

    WHEN("Every rank runs the program with two volume, five face and one particle snapshot and ten time steps") {
      const TimeLoopCalls calls = runWithFixedTimeSteps(0.1, {"-nt", "10", "-nsv", "2", "-nsf", "5", "-nsp", "1"});

      THEN("Every kind plots the initial condition and its own number of snapshots and ends after the tenth step") {
        VALIDATE_EQUALS(calls.numberOfTimeSteps, 10);
        VALIDATE_EQUALS(calls.numberOfVolumePlots, 3);
        VALIDATE_EQUALS(calls.numberOfFacePlots, 6);
        VALIDATE_EQUALS(calls.numberOfParticlePlots, 2);
        VALIDATE_EQUALS(calls.numberOfTimeStepsBeforeTheLastPlot, 10);
        VALIDATE_EQUALS(calls.numberOfTimeStepsBeforeTheLastFacePlot, 10);
        VALIDATE_EQUALS(calls.numberOfTimeStepsBeforeTheLastParticlePlot, 10);
      }
    }

    WHEN("Every rank runs the program with more snapshots of every kind than time steps") {
      const TimeLoopCalls calls = runWithFixedTimeSteps(0.1, {"-ns", "50", "-nt", "10"});

      THEN("The initial condition and every time step get one plot of each kind") {
        VALIDATE_EQUALS(calls.numberOfTimeSteps, 10);
        VALIDATE_EQUALS(calls.numberOfVolumePlots, 11);
        VALIDATE_EQUALS(calls.numberOfFacePlots, 11);
        VALIDATE_EQUALS(calls.numberOfParticlePlots, 11);
      }
    }

    WHEN("Every rank runs the program with a negative number of volume snapshots and one face snapshot") {
      const TimeLoopCalls calls = runWithFixedTimeSteps(0.1, {"-ns", "10", "-nsv", "-1", "-nsf", "1"});

      THEN("Zero volume plots run and the faces plot the initial condition and the last time stamp") {
        VALIDATE(calls.numberOfTimeSteps > 0, calls.numberOfTimeSteps);
        VALIDATE_EQUALS(calls.numberOfVolumePlots, 0);
        VALIDATE_EQUALS(calls.numberOfFacePlots, 2);
        VALIDATE_EQUALS(calls.numberOfTimeStepsBeforeTheLastFacePlot, calls.numberOfTimeSteps);
      }
    }

    WHEN("Every rank runs the program with one snapshot of every kind but solvers that plot particles alone") {
      const TimeLoopCalls calls = runWithFixedTimeSteps(
        0.1,
        {"-nsv", "1", "-nsf", "1", "-nsp", "1"},
        std::nullopt,
        {.volumes = false, .faces = false}
      );

      THEN("The particles plot the initial condition and the last time stamp") {
        VALIDATE(calls.numberOfTimeSteps > 0, calls.numberOfTimeSteps);
        VALIDATE_EQUALS(calls.numberOfVolumePlots, 0);
        VALIDATE_EQUALS(calls.numberOfFacePlots, 0);
        VALIDATE_EQUALS(calls.numberOfParticlePlots, 2);
        VALIDATE_EQUALS(calls.numberOfTimeStepsBeforeTheLastParticlePlot, calls.numberOfTimeSteps);
        VALIDATE_EQUALS(calls.exitCode, EXIT_SUCCESS);
      }
    }

    WHEN("Every rank runs the program with solvers that plot zero kinds") {
      const TimeLoopCalls calls =
        runWithFixedTimeSteps(0.1, {"-ns", "10"}, std::nullopt, {.volumes = false, .faces = false, .particles = false});

      THEN("The run reaches its end and records the last time stamp once") {
        VALIDATE(calls.numberOfTimeSteps > 0, calls.numberOfTimeSteps);
        VALIDATE_EQUALS(calls.numberOfRecords, 1);
        VALIDATE_EQUALS(calls.numberOfTimeStepsBeforeTheRecord, calls.numberOfTimeSteps);
        VALIDATE_EQUALS(calls.exitCode, EXIT_SUCCESS);
      }
    }
  }
}
