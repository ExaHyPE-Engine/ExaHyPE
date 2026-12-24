// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "Runner.h"

#include "exahype2/runner/RuntimeParameters.h"
#include "peano4/CellConnectivity.h"
#include "peano4/GridPhaseTimes.h"
#include "peano4/Init.h"
#include "peano4/Regrid.h"
#include "peano4/Spacetree.h"
#include "peano4/Version.h"
#include "peano4/sfc/ActiveCurve.h"
#include "tarch/Assertions.h"
#include "tarch/CPUFeatureDetection.h"
#include "tarch/EnvironmentVariables.h"
#include "tarch/FloatingPointExceptions.h"
#include "tarch/Init.h"
#include "tarch/NonCriticalAssertions.h"
#include "tarch/StackSizeLimitDetection.h"
#include "tarch/Termination.h"
#include "tarch/accelerator/Device.h"
#include "tarch/instrumentation/Log.h"
#include "tarch/instrumentation/ScoreP.h"
#include "tarch/instrumentation/Warning.h"
#include "tarch/instrumentation/Watch.h"
#include "tarch/la/ScalarOperations.h"
#include "tarch/mpi/AbstractCommunicationManager.h"
#include "tarch/mpi/Collectives.h"
#include "tarch/mpi/Rank.h"
#include "tarch/mpi/ReductionRecord.h"
#include "tarch/plotter/FileWriter.h"
#include "tarch/plotter/Format.h"
#include "tarch/reader/JSONReader.h"
#include "tarch/tasking/Runtime.h"

#include <mpi.h>

namespace {
  struct PhaseName final {
    static constexpr const char* GridConstruction   = "Grid Construction";
    static constexpr const char* AllocateMemory     = "Allocate Memory";
    static constexpr const char* GridInitialisation = "Grid Initialisation";
    static constexpr const char* Plot               = "Plot";
    static constexpr const char* TimeStep           = "Time Step";
    static constexpr const char* DynamicAMR         = "Dynamic AMR";
    static constexpr const char* BetweenSteps       = "Between Steps";
    static constexpr const char* TimeLoop           = "Time Loop";
  };

  bool isHelpRequested(const int argc, char* const* const argv) {
    for (int index = 1; index < argc; ++index) {
      const auto argument = std::string(argv[index]);
      if (argument == "--help" or argument == "-h") {
        return true;
      }
    }
    return false;
  }

  std::string getMPITransport() {
    const std::optional<std::string> pointToPointLayer = tarch::getEnvironmentVariable("OMPI_MCA_pml");
    const std::optional<std::string> byteTransport     = tarch::getEnvironmentVariable("OMPI_MCA_btl");
    if (not pointToPointLayer.has_value() and not byteTransport.has_value()) {
      return "Library Default";
    }
    std::string description = pointToPointLayer.value_or("Library Default");
    if (byteTransport.has_value()) {
      description += " over " + *byteTransport;
    }
    return description;
  }

  /**
   * Returns the free and the total space of the shared memory file system, because the OpenMP runtime and the MPI
   * transports of a node map their segments into it.
   */
  std::string getMemoryFilesystemHeadroom() {
    std::error_code error;
    const auto      space = std::filesystem::space("/dev/shm", error);
    if (error) {
      return "Unavailable";
    }
    return "Free " + exahype2::runner::Format::getMemory(space.available) + " of "
      + exahype2::runner::Format::getMemory(space.capacity);
  }

#if defined(PEANO_WITH_GPU_BACKEND)
  /**
   * Returns the smallest and the largest number of GPUs per node through collective MPI calls, so a call on a single
   * rank would wait forever for the other ranks.
   */
  std::optional<std::pair<int, int>> countDevicesPerNode() {
    constexpr int              IdLength = 64;
    std::array<char, IdLength> idOfRank{};
    const auto                 id = tarch::accelerator::Device::getInstance().getIdOfCurrentDevice();
    ASSERTION(id.size() < IdLength, id);
    id.copy(idOfRank.data(), IdLength - 1);

    const auto& rank             = tarch::mpi::Rank::getInstance();
    MPI_Comm    nodeCommunicator = MPI_COMM_NULL;
    MPI_Comm_split_type(rank.getCommunicator(), MPI_COMM_TYPE_SHARED, rank.getRank(), MPI_INFO_NULL, &nodeCommunicator);
    int ranksOfNode = 0;
    MPI_Comm_size(nodeCommunicator, &ranksOfNode);
    std::vector<char> idsOfNode(static_cast<std::size_t>(ranksOfNode) * IdLength);
    tarch::mpi::allgather(idOfRank.data(), IdLength, MPI_CHAR, idsOfNode.data(), IdLength, MPI_CHAR, nodeCommunicator);
    MPI_Comm_free(&nodeCommunicator);

    std::set<std::string> devicesOfNode;
    for (std::size_t offset = 0; offset < idsOfNode.size(); offset += IdLength) {
      devicesOfNode.emplace(idsOfNode.data() + offset);
    }
    const int          numberOfDevices = static_cast<int>(devicesOfNode.size());
    std::array<int, 3> maxima{-numberOfDevices, numberOfDevices, devicesOfNode.contains("") ? 1 : 0};
    tarch::mpi::allreduce(MPI_IN_PLACE, maxima.data(), 3, MPI_INT, MPI_MAX, rank.getCommunicator());
    ASSERTION(numberOfDevices >= 1 and numberOfDevices <= ranksOfNode, numberOfDevices, ranksOfNode);
    if (maxima[2] != 0) {
      return std::nullopt;
    }
    return std::pair{-maxima[0], maxima[1]};
  }
#endif

  /**
   * Returns the GPU backend and the number of GPUs per node through collective MPI calls, so a call on a single rank
   * would wait forever for the other ranks.
   */
  std::string getGPUBackendLabel() {
#if defined(PEANO_WITH_GPU_BACKEND_SYCL)
    const std::string backend = "SYCL";
#elif defined(PEANO_WITH_GPU_BACKEND_HIP)
    const std::string backend = "HIP";
#elif defined(PEANO_WITH_GPU_BACKEND_CUDA)
    const std::string backend = "CUDA";
#elif defined(PEANO_WITH_GPU_BACKEND_KOKKOS)
    const std::string backend = "Kokkos";
#elif defined(PEANO_WITH_GPU_BACKEND_OMPT)
    const std::string backend = "OMPT";
#else
    const std::string backend = "None";
#endif
#if defined(PEANO_WITH_GPU_BACKEND)
    const auto devicesPerNode = countDevicesPerNode();
    if (not devicesPerNode) {
      return backend;
    }
    const auto [fewestDevices, mostDevices] = *devicesPerNode;
    std::string devices                     = exahype2::runner::Format::getNumber(mostDevices);
    if (fewestDevices != mostDevices) {
      devices = exahype2::runner::Format::getNumber(fewestDevices) + " .. " + devices;
    }
    return backend + ", " + devices + (mostDevices == 1 ? " Device per Node" : " Devices per Node");
#else
    return backend;
#endif
  }

  std::string getOnOff(const bool value) { return value ? "On" : "Off"; }

  std::string getGPUAwareMPILabel() {
#if defined(PEANO_WITH_GPU_BACKEND)
    const auto isGPUAware = tarch::accelerator::Device::getInstance().isMPIGPUAware();
    return isGPUAware.has_value() ? getOnOff(*isGPUAware) : "Unknown";
#else
    return "Not Used";
#endif
  }

  std::string renderStatistics(const std::vector<exahype2::runner::SolverStatistic>& statistics) {
    std::ostringstream out;
    for (const auto& statistic : statistics) {
      if (not out.str().empty()) {
        out << " · ";
      }
      out << statistic.label << " = ";
      if (statistic.kind == exahype2::runner::SolverStatistic::Kind::Count) {
        out << statistic.count;
      } else if (statistic.minimum == statistic.maximum) {
        out << exahype2::runner::Format::getScientific(statistic.minimum);
      } else {
        out << "[" << exahype2::runner::Format::getScientific(statistic.minimum) << ", "
            << exahype2::runner::Format::getScientific(statistic.maximum) << "]";
      }
    }
    return out.str();
  }

  std::string getPerformanceOf(const double cellUpdates, const double dofUpdates, const double seconds) {
    ASSERTION(seconds > 0.0 and cellUpdates >= 0.0 and dofUpdates >= 0.0, seconds, cellUpdates, dofUpdates);
    std::ostringstream performance;
    performance << exahype2::runner::Format::getRate(cellUpdates / seconds, "Cell");
    if (dofUpdates > 0.0) {
      performance << " · " << exahype2::runner::Format::getRate(dofUpdates / seconds, "DoF");
    }
    return performance.str();
  }
} // namespace

const char*
exahype2::runner::Runner::getStepName(const Step step) {
  switch (step) {
  case Step::CreateGrid:
    return PhaseName::GridConstruction;
  case Step::AllocateMemory:
    return PhaseName::AllocateMemory;
  case Step::InitGrid:
    return PhaseName::GridInitialisation;
  case Step::PlotSolution:
    return PhaseName::Plot;
  case Step::TimeStep:
    return PhaseName::TimeStep;
  case Step::DynamicAMR:
    return PhaseName::DynamicAMR;
  }
  tarch::terminateWithError("Terminated because the run reached an undefined step");
}

int
exahype2::runner::Runner::launch(
  const tarch::la::Vector<DIMENSIONS, double>&       domainOffset,
  const tarch::la::Vector<DIMENSIONS, double>&       domainSize,
  const std::bitset<DIMENSIONS>&                     periodicBoundaries,
  const exahype2::runner::SolverRepositoryCallbacks& callbacks,
  int&                                               argc,
  char**                                             argv
) {
  auto& parameters = exahype2::runner::RuntimeParameters::getInstance();
  if (isHelpRequested(argc, argv)) {
    parameters.printUsage(std::filesystem::path(argc > 0 ? argv[0] : "").filename().string());
    if (callbacks.printApplicationHelp) {
      callbacks.printApplicationHelp();
    }
    return EXIT_SUCCESS;
  }

  // Parses the configuration first, so a configuration error stops the process before MPI starts.
  parameters.configure(argc, argv);

  auto* const configReader         = parameters.getConfigReader();
  const auto  applicationParserRan = static_cast<bool>(callbacks.loadApplicationParameters);
  if (applicationParserRan) {
    callbacks.loadApplicationParameters(configReader, argc, argv);
  }
  // Checks the keys after the application has read its own, because both parsers read the same file.
  if (configReader != nullptr and applicationParserRan) {
    const auto unrecognisedKeys = configReader->getUnusedKeys();
    if (not unrecognisedKeys.empty()) {
      std::string joined;
      for (const auto& key : unrecognisedKeys) {
        joined += joined.empty() ? "" : ", ";
        joined += key;
      }
      tarch::terminateWithError(
        "Terminated because the configuration file '" + parameters.getConfigFilePath() + "' contains unknown keys ("
        + joined + "). Use the options that --help lists"
      );
    }
  }
  // Treats every remaining argument as unknown, because each parser removes the arguments that it reads.
  if (argc > 1) {
    std::string unrecognised;
    for (int index = 1; index < argc; ++index) {
      if (not unrecognised.empty()) {
        unrecognised += ' ';
      }
      unrecognised += argv[index];
    }
    tarch::terminateWithError(
      "Terminated because the command line contains unknown arguments (" + unrecognised
      + "). Use the options that --help lists"
    );
  }

  const auto verbose = parameters.isVerbose();
  tarch::instrumentation::Log::setLogTimeStamp(verbose);
  tarch::instrumentation::Log::setLogTimeStampHumanReadable(true);
  tarch::instrumentation::Log::setLogThreadName(verbose);
  tarch::instrumentation::Log::setLogScopeName(verbose);
  tarch::instrumentation::Log::setLogMessageType(true);

  tarch::init(
    &argc,
    &argv,
    {parameters.getMPITimeoutWarning(),
     parameters.getMPIDeadlockTimeout(),
     parameters.isMPIRequestTrackingEnabled(),
     parameters.isCommunicationThreadEnabled()}
  );
  std::optional<tarch::FloatingPointExceptions::ScopedTrap> launchTrap(std::in_place, __FILE__, __LINE__);
  tarch::instrumentation::Log::setLogMachineName(tarch::mpi::Rank::getInstance().getNumberOfRanks() > 1);
  tarch::plotter::FileWriter::setDoublePrecisionOutput(parameters.getPlotDoublePrecision());
  peano4::Spacetree::getInstance().enableDynamicLoadBalancing(not parameters.isLoadBalancingDisabled());

  const auto& outputDirectory = parameters.getOutputPath();
  if (tarch::mpi::Rank::getInstance().isGlobalMaster()) {
    std::error_code outputDirectoryError;
    std::filesystem::create_directories(outputDirectory, outputDirectoryError);
    if (outputDirectoryError) {
      tarch::terminateWithError(
        "Terminated because the output directory '" + outputDirectory + "' cannot be created ("
        + outputDirectoryError.message() + "). Choose another directory with --outputPath"
      );
    }
    const auto      outputGitignore = std::filesystem::path(outputDirectory) / ".gitignore";
    std::error_code outputGitignoreError;
    const bool      outputGitignoreExists = std::filesystem::exists(outputGitignore, outputGitignoreError);
    if (outputGitignoreError) {
      tarch::terminateWithError(
        "Terminated because the file '" + outputGitignore.string() + "' cannot be checked ("
        + outputGitignoreError.message() + "). Choose another directory with --outputPath"
      );
    }
    if (not outputGitignoreExists) {
      std::ofstream gitignore(outputGitignore);
      if (not gitignore) {
        tarch::terminateWithError(
          "Terminated because the file '" + outputGitignore.string()
          + "' cannot be created. Choose another directory with --outputPath"
        );
      }
      gitignore << "*\n";
    }
  }
  tarch::mpi::barrier(tarch::mpi::Rank::getInstance().getCommunicator());
  tarch::instrumentation::Log::setOutputFile(outputDirectory + parameters.getExecutableName() + ".log");

  peano4::init(domainOffset, domainSize, periodicBoundaries);
  // Schedules the same base grid on every rank, because each rank derives its part without communication.
  peano4::Spacetree::getInstance().scheduleRegularGridConstruction(parameters.getGridLevels());

  if (callbacks.startSimulation) {
    callbacks.startSimulation();
  }

  exahype2::runner::Runner runner(domainOffset, domainSize, periodicBoundaries, callbacks);
  int                      returnCode = EXIT_SUCCESS;
#pragma omp parallel default(none) shared(runner, returnCode)
  {
    // Enables the traps in every thread, because each thread has a floating-point environment of its own.
    const tarch::FloatingPointExceptions::ScopedTrap threadTrap(__FILE__, __LINE__);
#pragma omp barrier
    if (tarch::tasking::Runtime::getInstance().getThreadNumber() == 0) {
      returnCode = runner.run();
    }
#pragma omp barrier
  }

  if (callbacks.finishSimulation) {
    callbacks.finishSimulation();
  }
  peano4::shutdown();
  launchTrap.reset();
  tarch::shutdown();
  return returnCode;
}

exahype2::runner::Runner::Runner(
  const tarch::la::Vector<DIMENSIONS, double> domainOffset,
  const tarch::la::Vector<DIMENSIONS, double> domainSize,
  const std::bitset<DIMENSIONS>               periodicBoundaries,
  exahype2::runner::SolverRepositoryCallbacks callbacks,
  const exahype2::runner::Report::Writer&     reportWriter
) :
  _domainOffset(domainOffset),
  _domainSize(domainSize),
  _periodicBoundaries(periodicBoundaries),
  _callbacks(std::move(callbacks)),
  _report(reportWriter) {
  ASSERTION(static_cast<bool>(_callbacks.requestRefinementForGridConstruction));
  ASSERTION(static_cast<bool>(_callbacks.allocate));
  ASSERTION(static_cast<bool>(_callbacks.initialise));
  ASSERTION(static_cast<bool>(_callbacks.performTimeStep));
  ASSERTION(static_cast<bool>(_callbacks.regrid));
  ASSERTION(static_cast<bool>(_callbacks.plot));
  ASSERTION(static_cast<bool>(_callbacks.getRefinementRequests));
}

void
exahype2::runner::Runner::regrid(const bool dataLive) {
  auto&          spacetree = peano4::Spacetree::getInstance();
  peano4::Regrid regrid;
  const bool     changed = spacetree.regrid(_callbacks.getRefinementRequests(), regrid);
  if (changed and dataLive) {
    _callbacks.regrid(regrid);
    // Releases the storage of the old cells last, because the solvers have just read their data from it.
    spacetree.finishRegrid();
  }
}

void
exahype2::runner::Runner::executeStep(const Step step) {
  const tarch::FloatingPointExceptions::ScopedTrap scopedTrap(__FILE__, __LINE__);
  switch (step) {
  case Step::CreateGrid:
    _callbacks.requestRefinementForGridConstruction();
    regrid(false);
    break;
  case Step::AllocateMemory:
    _callbacks.allocate();
    break;
  case Step::InitGrid:
    _callbacks.initialise();
    break;
  case Step::PlotSolution:
    _callbacks.plot();
    break;
  case Step::TimeStep:
    _callbacks.performTimeStep();
    break;
  case Step::DynamicAMR:
    regrid(true);
    break;
  }
}

/**
 * Reduces the values of the step on every rank, so all ranks take the same decision on the next step.
 */
void
exahype2::runner::Runner::finishStep(const Step step) {
  auto&      statistics = exahype2::runner::getGlobalStatistics();
  const auto bytes      = _callbacks.getAllocatedBytes ? _callbacks.getAllocatedBytes() : tarch::AllocatedBytes{};
  statistics.setLocalSolverBytes(bytes.host, bytes.device);
  statistics.setLocalCellUpdates(
    _callbacks.getNumberOfSolverCells ? _callbacks.getNumberOfSolverCells() : 0,
    _callbacks.getNumberOfCellDOFs ? _callbacks.getNumberOfCellDOFs() : 0
  );

  const int assertionRank = tarch::getNonCriticalAssertionRank();
  ASSERTION(assertionRank >= -1, assertionRank);
  // Shifts the rank by one, because the reduction takes unsigned values and -1 stands for a rank that passed the step.
  const int                   shiftedAssertionRank = assertionRank + 1;
  tarch::mpi::ReductionRecord record;
  statistics.addLocalValuesToGlobalReduction(record, step != Step::TimeStep);
  const int assertionSlot = record.addMaximum(static_cast<std::uint64_t>(shiftedAssertionRank));
  if (_callbacks.addLocalValuesToGlobalReduction) {
    _callbacks.addLocalValuesToGlobalReduction(record);
  }
  record.allreduce(tarch::mpi::Rank::getInstance().getCommunicator());

  statistics.readValuesFromGlobalReduction(record);
  tarch::adoptNonCriticalAssertionRank(static_cast<int>(record.getMaximum(assertionSlot)) - 1);
  if (_callbacks.readValuesFromGlobalReduction) {
    _callbacks.readValuesFromGlobalReduction(record);
  }
}

double
exahype2::runner::Runner::runStep(const Step step) {
  auto&      gridPhaseTimes   = peano4::GridPhaseTimes::getInstance();
  const auto gridPhasesBefore = gridPhaseTimes.getDurations();
  executeStep(step);
  finishStep(step);
  const auto gridPhasesAfter = gridPhaseTimes.getDurations();

  const auto name   = std::string(getStepName(step));
  auto       record = std::find_if(_stepTimes.begin(), _stepTimes.end(), [&name](const StepTime& stepTime) {
    return stepTime.name == name;
  });
  if (record == _stepTimes.end()) {
    _stepTimes.push_back({name, {}, {}});
    record = std::prev(_stepTimes.end());
  }
  auto seconds = std::chrono::duration<double>::zero();
  for (std::size_t phase = 0; phase < gridPhasesAfter.size(); phase++) {
    const auto duration = gridPhasesAfter[phase] - gridPhasesBefore[phase];
    record->gridPhases[phase] += duration;
    seconds += duration;
  }
  record->measurement.setValue(seconds.count());
  return seconds.count();
}

int
exahype2::runner::Runner::run() {
  reportConfiguration();
  _gridPhasesBeforeFirstStep = peano4::GridPhaseTimes::getInstance().getDurations();
  constructGrid();
  {
    SCOREP_USER_REGION(PhaseName::AllocateMemory, SCOREP_USER_REGION_TYPE_PHASE)
    static_cast<void>(runStep(Step::AllocateMemory));
  }
  initialiseGrid();
  runTimeLoop();
  const bool failed = tarch::hasNonCriticalAssertionBeenViolated();
  if (not failed) {
    reportSummary();
  }
  _report.rule();
  _report.line(failed ? "Run terminated after an error" : "Run terminated successfully");
  _report.line("Goodbye");
  _report.close();
  return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}

void
exahype2::runner::Runner::reportConfiguration() {
  const auto&             parameters = exahype2::runner::RuntimeParameters::getInstance();
  exahype2::runner::Table report;
  if (not parameters.getProjectName().empty()) {
    report.add("Application", "Project", parameters.getProjectName());
  }
  if (not parameters.getExecutableName().empty()) {
    report.add("Application", "Executable", parameters.getExecutableName());
  }

  report.add("Build", "Dimensions", exahype2::runner::Format::getNumber(DIMENSIONS));
  report.add(
    "Build",
    "Space-Filling Curve",
    std::string(peano4::sfc::ActiveCurve::Name) + " (" + exahype2::runner::Format::getNumber(peano4::SubdivisionFactor)
      + " Children per Axis)"
  );
  const auto& rank          = tarch::mpi::Rank::getInstance();
  const auto  numberOfRanks = rank.getNumberOfRanks();
  const auto  numberOfNodes = rank.getNumberOfNodes();
  report.add(
    "Build",
    "MPI",
    exahype2::runner::Format::getNumber(numberOfRanks) + (numberOfRanks == 1 ? " Rank on " : " Ranks on ")
      + exahype2::runner::Format::getNumber(numberOfNodes) + (numberOfNodes == 1 ? " Node" : " Nodes")
  );
  const auto numberOfThreads = tarch::tasking::Runtime::getInstance().getNumberOfThreads();
  report.add(
    "Build",
    "OpenMP",
    exahype2::runner::Format::getNumber(numberOfThreads) + (numberOfThreads == 1 ? " Thread" : " Threads")
  );
  report.add("Build", "CPU Features", exahype2::runner::Format::getNumber(tarch::detectCPUFeatures()));
  report.add("Build", "Stack Size", exahype2::runner::Format::getNumber(tarch::detectStackSizeLimit()));
  report.add("Build", "GPU Backend", getGPUBackendLabel());
  report.add("Build", "GPU-Aware MPI", getGPUAwareMPILabel());
  report.add("Build", "Diagnostics", "Assertions=" + getOnOff(PEANO_ASSERTIONS) + " · Debug=" + getOnOff(PEANO_DEBUG));
  report.add("Build", "Git Branch", peano4::version::GitBranch);
  report.add("Build", "Git Commit", peano4::version::GitCommitHash);
  if (not parameters.getConfigFilePath().empty()) {
    report.add("Build", "Runtime Configuration", "JSON file \"" + parameters.getConfigFilePath() + "\"");
  }

  std::ostringstream domain;
  for (int dimension = 0; dimension < DIMENSIONS; ++dimension) {
    domain << (dimension == 0 ? "" : " x ") << "[" << _domainOffset[dimension] << ", "
           << (_domainOffset[dimension] + _domainSize[dimension]) << "]";
  }
  std::ostringstream    periodic;
  static constexpr char AxisNames[]         = "XYZ";
  bool                  hasPeriodicBoundary = false;
  for (int dimension = 0; dimension < DIMENSIONS; ++dimension) {
    if (_periodicBoundaries[dimension]) {
      periodic << (hasPeriodicBoundary ? ", " : "") << AxisNames[dimension];
      hasPeriodicBoundary = true;
    }
  }
  const auto         periodicAxes = periodic.str();
  std::ostringstream gridLevels;
  gridLevels << parameters.getGridLevels() << " .. " << parameters.getMaxGridLevels();
  std::ostringstream patchSizes;
  patchSizes << exahype2::runner::Format::getNumber(parameters.getMinAdmissiblePatchSize(_domainSize)) << " .. "
             << exahype2::runner::Format::getNumber(parameters.getMaxAdmissiblePatchSize(_domainSize));
  report.add("Domain & Grid", "Domain", domain.str());
  report.add("Domain & Grid", "Periodic Boundaries", periodicAxes.empty() ? "None" : periodicAxes);
  report.add("Domain & Grid", "Grid Levels", gridLevels.str());
  report.add("Domain & Grid", "Patch Size", patchSizes.str());

  report.add(
    "Time Stepping",
    "Terminal Time",
    exahype2::runner::RuntimeParameters::formatTerminalTime(parameters.getMinTerminalTime()) + " .. "
      + exahype2::runner::RuntimeParameters::formatTerminalTime(parameters.getMaxTerminalTime())
  );
  report.add(
    "Time Stepping",
    "Time Step Limit",
    parameters.getNumberOfTimeSteps() > 0 ? exahype2::runner::Format::getNumber(parameters.getNumberOfTimeSteps())
                                          : std::string("Unbounded")
  );
  report.add("Time Stepping", "First Plot", exahype2::runner::Format::getNumber(parameters.getFirstPlotTimeStamp()));
  report.add("Time Stepping", "Snapshots", exahype2::runner::Format::getNumber(parameters.getNumberOfSnapshots()));
  report.add("Time Stepping", "Plot Format", tarch::plotter::toString(parameters.getPlotFormat()));
  report.add("Time Stepping", "Output", parameters.getOutputPath());
  report.add(
    "Time Stepping",
    "Log Interval",
    exahype2::runner::Format::getNumber(parameters.getTimeStepLogInterval()) + " s"
  );

  report.add("MPI", "Transport", getMPITransport());
  report.add("MPI", "Memory Filesystem", getMemoryFilesystemHeadroom());
  report.add("MPI", "Communication Thread", getOnOff(tarch::mpi::AbstractCommunicationManager::usesDedicatedThread()));
  report.add("MPI", "Timeout Warning", exahype2::runner::Format::getNumber(parameters.getMPITimeoutWarning()) + " s");
  report.add("MPI", "Deadlock Timeout", exahype2::runner::Format::getNumber(parameters.getMPIDeadlockTimeout()) + " s");
  report.add("MPI", "Request Tracking", getOnOff(parameters.isMPIRequestTrackingEnabled()));
  report.add("MPI", "Dynamic Load Balancing", getOnOff(not parameters.isLoadBalancingDisabled()));

  if (_callbacks.getConfigurationSummary) {
    for (const auto& [section, entries] : _callbacks.getConfigurationSummary()) {
      for (const auto& [label, value] : entries) {
        report.add(section, label, value);
      }
    }
  }

  _report.line("Peano 4 (C) www.peano-framework.org");
  if (_callbacks.getCopyrightBanner) {
    _report.line(_callbacks.getCopyrightBanner());
  }
  _report.rule();
  for (const auto& bodyLine : report.render()) {
    _report.line(bodyLine);
  }
  _report.rule();
}

void
exahype2::runner::Runner::constructGrid() {
  const auto& parameters = exahype2::runner::RuntimeParameters::getInstance();
  const auto& statistics = exahype2::runner::getGlobalStatistics();

  tarch::instrumentation::Watch constructionWatch("exahype2::runner::Runner", "constructGrid", false, false);
  constructionWatch.start();

  const auto coarsestAdmissiblePatchSize = parameters.getMaxAdmissiblePatchSize(_domainSize);
  auto       currentMinimumPatchSize     = std::numeric_limits<double>::max();
  bool       finishConditionSeenLastStep = false;
  bool       settled                     = false;
  int        steps                       = 0;
  while (not settled and steps < MaximumMeshUpdateSteps) {
    {
      SCOREP_USER_REGION(PhaseName::GridConstruction, SCOREP_USER_REGION_TYPE_COMMON)
      static_cast<void>(runStep(Step::CreateGrid));
    }
    steps++;
    if (tarch::la::smaller(statistics.getGlobalMinimumCellWidth(), currentMinimumPatchSize)) {
      currentMinimumPatchSize     = statistics.getGlobalMinimumCellWidth();
      finishConditionSeenLastStep = false;
    }
    const bool converged = tarch::la::smallerEquals(currentMinimumPatchSize, coarsestAdmissiblePatchSize)
      and statistics.getGlobalNumberOfStationaryRegrids() >= 1;
    settled                     = converged and finishConditionSeenLastStep;
    finishConditionSeenLastStep = converged;
  }
  if (not settled) {
    tarch::terminateWithError(
      "Terminated because the grid still changes after " + std::to_string(MaximumMeshUpdateSteps)
      + " construction steps. Check the refinement criterion of the solvers"
    );
  }
  constructionWatch.stop();
  const std::string summary = exahype2::runner::Format::getWallClock(constructionWatch.getCalendarTime()) + " · "
    + describeRepetitions(PhaseName::GridConstruction, steps, 0);
  const auto              grid = exahype2::runner::collectGridSnapshot();
  exahype2::runner::Table constructed;
  constructed.add(1, "Grid Constructed", summary);
  constructed.add(2, exahype2::runner::describeGridTransition(grid, grid));
  _report.write(constructed);
}

/**
 * Initialises the solution again after every regrid, so every cell refines by the analytic initial condition.
 */
void
exahype2::runner::Runner::initialiseGrid() {
  SCOREP_USER_REGION(PhaseName::GridInitialisation, SCOREP_USER_REGION_TYPE_PHASE)
  const auto gridBefore     = exahype2::runner::collectGridSnapshot();
  double     elapsedSeconds = runStep(Step::InitGrid);
  // Marks the solver data after the first initialisation, so every later regrid keeps it.
  peano4::Spacetree::getInstance().markPersistentDataLive();
  int rounds = 1;
  while (hasPendingMeshUpdates() and rounds < MaximumInitialisationRounds) {
    if (not _meshUpdatesStarted or _meshUpdates.steps == 0) {
      startMeshUpdates();
    }
    runMeshUpdateStep(true);
    elapsedSeconds += runStep(Step::InitGrid);
    rounds++;
  }
  if (hasPendingMeshUpdates()) {
    tarch::terminateWithError(
      "Terminated because the grid still changes after " + std::to_string(MaximumInitialisationRounds)
      + " initialisation rounds. Check that the refinement criterion never refines and erases the same cells in turn "
        "and that it requests levels between -lmin and -lmax"
    );
  }
  const std::string summary = exahype2::runner::Format::getWallClock(elapsedSeconds) + " · "
    + describeRepetitions(PhaseName::GridInitialisation, rounds, 0);
  exahype2::runner::Table initialised;
  initialised.add(1, "Grid Initialised", summary);
  if (_meshUpdates.steps > 0) {
    initialised.add(1, PhaseName::DynamicAMR, describeMeshUpdates(_meshUpdates));
  }
  startMeshUpdates();
  initialised.add(2, exahype2::runner::describeGridTransition(gridBefore, _meshUpdates.before));
  _report.write(initialised);
  _report.rule();
}

bool
exahype2::runner::Runner::hasPendingMeshUpdates() const {
  return peano4::Spacetree::getInstance().requestsChangePlan(_callbacks.getRefinementRequests());
}

std::string
exahype2::runner::Runner::describeMeshUpdates(const MeshUpdates& updates) {
  ASSERTION(updates.regrids >= 0 and updates.steps >= updates.regrids, updates.regrids, updates.steps);
  return exahype2::runner::Format::getWallClock(updates.wallClock) + " · "
    + describeRepetitions(PhaseName::DynamicAMR, updates.steps, updates.regrids);
}

std::string
exahype2::runner::Runner::describeRepetitions(const std::string& phaseName, const int count, const int regrids) {
  ASSERTION(count >= 0 and regrids >= 0, count, regrids);
  const auto getCountOf = [](const int number, const std::string& singular) {
    return exahype2::runner::Format::getGroupedNumber(static_cast<unsigned long>(number)) + " " + singular
      + (number == 1 ? "" : "s");
  };
  if (phaseName == PhaseName::Plot) {
    return getCountOf(count, "Plot");
  }
  if (phaseName == PhaseName::DynamicAMR) {
    return getCountOf(regrids, "Regrid") + " · " + getCountOf(count, "Step");
  }
  if (phaseName == PhaseName::GridInitialisation) {
    return getCountOf(count, "Round");
  }
  return getCountOf(count, "Step");
}

void
exahype2::runner::Runner::startMeshUpdates() {
  _meshUpdates        = MeshUpdates{};
  _meshUpdates.before = exahype2::runner::collectGridSnapshot();
  _meshUpdatesStarted = true;
}

void
exahype2::runner::Runner::reportMeshUpdates() {
  if (_meshUpdates.steps == 0) {
    return;
  }
  _meshUpdates.after = exahype2::runner::collectGridSnapshot();
  openSection(Section::MeshUpdates);
  exahype2::runner::Table meshUpdates;
  meshUpdates.add(1, PhaseName::DynamicAMR, describeMeshUpdates(_meshUpdates));
  meshUpdates.add(2, exahype2::runner::describeGridTransition(_meshUpdates.before, _meshUpdates.after));
  _report.write(meshUpdates);
  startMeshUpdates();
}

void
exahype2::runner::Runner::applyMeshUpdates() {
  SCOREP_USER_REGION(PhaseName::DynamicAMR, SCOREP_USER_REGION_TYPE_PHASE)
  if (not _meshUpdatesStarted or _meshUpdates.steps == 0) {
    startMeshUpdates();
  }
  int    stepsOfThisRegrid{0};
  double secondsSinceLastReport{0.0};
  while (hasPendingMeshUpdates() and stepsOfThisRegrid < MaximumMeshUpdateSteps) {
    secondsSinceLastReport += runMeshUpdateStep(stepsOfThisRegrid == 0);
    stepsOfThisRegrid++;
    if (secondsSinceLastReport >= SecondsBetweenMeshUpdateReports) {
      reportMeshUpdates();
      secondsSinceLastReport = 0.0;
    }
  }
  if (hasPendingMeshUpdates()) {
    reportMeshUpdates();
    tarch::terminateWithError(
      "Terminated because the grid still changes after " + std::to_string(MaximumMeshUpdateSteps)
      + " regrid steps at t = " + exahype2::runner::Format::getScientific(_callbacks.getMinTimeStamp())
      + ". Check the refinement criterion of the solvers"
    );
  }
}

double
exahype2::runner::Runner::runMeshUpdateStep(const bool startsRegrid) {
  if (startsRegrid) {
    _numberOfRegrids++;
  }
  // Counts a running regrid again after a report, because the report clears the collected regrids.
  if (startsRegrid or _meshUpdates.steps == 0) {
    _meshUpdates.regrids++;
  }
  const double elapsedSeconds = runStep(Step::DynamicAMR);
  ASSERTION(elapsedSeconds >= 0.0, elapsedSeconds);
  _meshUpdates.wallClock += elapsedSeconds;
  _meshUpdateMeasurement.setValue(elapsedSeconds);
  _meshUpdates.steps++;
  return elapsedSeconds;
}

std::string
exahype2::runner::Runner::formatETA(const double fraction) const {
  const auto regridSeconds = _meshUpdateMeasurement.getAccumulatedValue() - _meshUpdateSecondsBeforeTimeLoop;
  const auto elapsed       = _timeSteppingSeconds + _plotMeasurement.getAccumulatedValue() + regridSeconds;
  if (elapsed <= 0.0 or fraction <= 0.0 or fraction >= 1.0) {
    return "";
  }
  const double remainingSeconds = elapsed * (1.0 - fraction) / fraction;
  if (remainingSeconds >= std::numeric_limits<double>::max() / 10.0) {
    return "";
  }
  return exahype2::runner::Format::getDuration(remainingSeconds);
}

void
exahype2::runner::Runner::logTimeStep(
  const double        minimumTimeStamp,
  const double        maximumTimeStamp,
  const double        terminalTime,
  const unsigned long completedSteps,
  const int           maximumSteps
) {
  ASSERTION(completedSteps > 0 and _stepsSinceReport > 0, completedSteps, _stepsSinceReport);
  [[maybe_unused]] const bool timeStampIsFinite = std::isfinite(minimumTimeStamp);
  ASSERTION(timeStampIsFinite and minimumTimeStamp <= maximumTimeStamp, minimumTimeStamp, maximumTimeStamp);
  reportMeshUpdates();

  const bool timeBounded = terminalTime > 0.0 and terminalTime < std::numeric_limits<double>::max() / 10.0;
  double     fraction    = -1.0;
  if (maximumSteps > 0) {
    fraction = std::clamp(static_cast<double>(completedSteps) / maximumSteps, 0.0, 1.0);
  } else if (timeBounded) {
    // Uses the minimum time stamp, because every cell has reached at least this time.
    fraction = std::clamp(minimumTimeStamp / terminalTime, 0.0, 1.0);
  }
  const std::string estimatedTimeRemaining = fraction > 0.0 ? formatETA(fraction) : "";

  exahype2::runner::SolverStatistics solvers;
  if (_callbacks.getSolverStatistics) {
    solvers = _callbacks.getSolverStatistics();
  }

  std::string label =
    std::string(PhaseName::TimeStep) + " " + exahype2::runner::Format::getGroupedNumber(completedSteps);
  if (maximumSteps > 0) {
    label += "/" + exahype2::runner::Format::getGroupedNumber(static_cast<unsigned long>(maximumSteps));
  }

  std::ostringstream timeStep;
  timeStep << exahype2::runner::Format::getWallClock(_stepSecondsSinceReport / static_cast<double>(_stepsSinceReport))
           << " · t = " << exahype2::runner::Format::getScientific(minimumTimeStamp);
  // Prints a range for local time stepping, because the cells then have different time stamps.
  if (maximumTimeStamp > minimumTimeStamp) {
    timeStep << " .. " << exahype2::runner::Format::getScientific(maximumTimeStamp);
  }
  if (timeBounded) {
    timeStep << " / " << exahype2::runner::Format::getScientific(terminalTime);
  }
  if (fraction >= 0.0) {
    timeStep << " · " << std::lround(fraction * 100.0) << " %";
    if (not estimatedTimeRemaining.empty()) {
      timeStep << " · ETA " << estimatedTimeRemaining;
    }
  }

  openSection(Section::TimeStep);
  exahype2::runner::Table rows;
  rows.add(1, label, timeStep.str());
  for (const auto& [name, statistics] : solvers) {
    rows.add(2, name, renderStatistics(statistics));
  }
  if (_measuredSecondsSinceReport > 0.0) {
    rows.add(
      2,
      "Performance",
      getPerformanceOf(_cellUpdatesSinceReport, _dofUpdatesSinceReport, _measuredSecondsSinceReport)
    );
  }
  _report.write(rows);
  _stepsSinceReport           = 0;
  _stepSecondsSinceReport     = 0.0;
  _cellUpdatesSinceReport     = 0.0;
  _dofUpdatesSinceReport      = 0.0;
  _measuredSecondsSinceReport = 0.0;
}

void
exahype2::runner::Runner::openSection(const Section section) {
  if (section != Section::Plot or _openSection != Section::Plot) {
    _report.rule();
  }
  _openSection = section;
}

void
exahype2::runner::Runner::logPlot(
  const int    snapshot,
  const int    numberOfSnapshots,
  const double timeStamp,
  const double wallClockSeconds
) {
  [[maybe_unused]] const bool timeStampIsFinite = std::isfinite(timeStamp);
  ASSERTION(wallClockSeconds >= 0.0 and timeStampIsFinite, wallClockSeconds, timeStamp);
  std::ostringstream label;
  if (snapshot <= 0) {
    label << "Initial Plot";
  } else {
    label << "Plot " << snapshot;
    if (numberOfSnapshots > 0) {
      label << "/" << numberOfSnapshots;
    }
  }
  openSection(Section::Plot);
  exahype2::runner::Table plot;
  plot.add(
    1,
    label.str(),
    exahype2::runner::Format::getWallClock(wallClockSeconds)
      + " · t = " + exahype2::runner::Format::getScientific(timeStamp)
  );
  _report.write(plot);
}

void
exahype2::runner::Runner::runTimeLoop() {
  SCOREP_USER_REGION(PhaseName::TimeLoop, SCOREP_USER_REGION_TYPE_PHASE)
  const auto& parameters     = exahype2::runner::RuntimeParameters::getInstance();
  const bool  isGlobalMaster = tarch::mpi::Rank::getInstance().isGlobalMaster();

  _meshUpdateSecondsBeforeTimeLoop = _meshUpdateMeasurement.getAccumulatedValue();

  const auto    firstPlotTimeStamp = parameters.getFirstPlotTimeStamp();
  double        nextMinPlot        = firstPlotTimeStamp;
  double        nextMaxPlot        = firstPlotTimeStamp;
  double        nextPlotAtStep     = 0.0;
  unsigned long completedTimeSteps = 0;
  int           completedPlots     = 0;
  unsigned long lastLoggedStep     = 0;
  bool          justWroteSnapshot  = false;
  auto          lastReport         = std::chrono::steady_clock::now();

  const int  maxTimeSteps = parameters.getNumberOfTimeSteps();
  const bool stepLimited  = maxTimeSteps > 0;

  enum class Action { TimeStep, Plot, Stop };
  while (true) {
    // Decides from values that the last step has reduced, so every rank takes the same action.
    if (hasPendingMeshUpdates() and not tarch::hasNonCriticalAssertionBeenViolated()) {
      applyMeshUpdates();
    }
    const double minTerminal      = parameters.getMinTerminalTime();
    const double maxTerminal      = parameters.getMaxTerminalTime();
    const double plotEnd          = maxTerminal < std::numeric_limits<double>::max() / 10.0 ? maxTerminal : minTerminal;
    const int    snapshots        = parameters.getNumberOfSnapshots();
    const double snapshotInterval = snapshots <= 0 ? 0.0 : plotEnd / snapshots;
    const double stepPlotInterval =
      (stepLimited and snapshots > 0) ? static_cast<double>(maxTimeSteps) / snapshots : 0.0;

    const double minStamp             = _callbacks.getMinTimeStamp();
    const double maxStamp             = _callbacks.getMaxTimeStamp();
    const bool   firstPlotTimeReached = minStamp >= firstPlotTimeStamp or maxStamp >= firstPlotTimeStamp;
    if (stepLimited and not firstPlotTimeReached) {
      nextPlotAtStep = static_cast<double>(completedTimeSteps) + 1.0;
    }
    const bool failed           = tarch::hasNonCriticalAssertionBeenViolated();
    const bool isBeforeTheEnd   = stepLimited ? completedTimeSteps < static_cast<unsigned long>(maxTimeSteps)
                                              : (minStamp < minTerminal and maxStamp < maxTerminal);
    const bool keepTimeStepping = isBeforeTheEnd and not failed;

    Action action;
    if (
      stepLimited and stepPlotInterval > 0.0 and keepTimeStepping and firstPlotTimeReached
      and static_cast<double>(completedTimeSteps) >= nextPlotAtStep
    ) {
      nextPlotAtStep += stepPlotInterval;
      if (nextPlotAtStep <= static_cast<double>(completedTimeSteps)) {
        if (isGlobalMaster) {
          LOG_WARNING("Detected more snapshots than time steps. The run writes one snapshot per time step");
        }
        nextPlotAtStep = static_cast<double>(completedTimeSteps) + 1.0;
      }
      justWroteSnapshot = true;
      action            = Action::Plot;
    } else if (
      not stepLimited and snapshotInterval > 0.0 and keepTimeStepping
      and (completedTimeSteps == 0 or completedPlots < snapshots - 1)
      and (minStamp >= nextMinPlot or maxStamp >= nextMaxPlot)
    ) {
      // Stops one snapshot early, because the end of the run writes the last one.
      nextMinPlot += snapshotInterval;
      nextMaxPlot += snapshotInterval;
      if (nextMinPlot < minStamp) {
        if (isGlobalMaster) {
          LOG_WARNING("Detected more snapshots than time steps. The run writes one snapshot per time step");
        }
        nextMinPlot = minStamp + snapshotInterval;
      } else if (nextMaxPlot < maxStamp) {
        if (isGlobalMaster) {
          LOG_WARNING("Detected more snapshots than time steps. The run writes one snapshot per time step");
        }
        nextMaxPlot = maxStamp + snapshotInterval;
      }
      nextMaxPlot       = std::max(nextMaxPlot, nextMinPlot);
      justWroteSnapshot = true;
      action            = Action::Plot;
    } else if (keepTimeStepping) {
      justWroteSnapshot = false;
      action            = Action::TimeStep;
    } else if (not justWroteSnapshot and snapshots > 0) {
      justWroteSnapshot = true;
      nextMinPlot       = std::numeric_limits<double>::max();
      nextMaxPlot       = std::numeric_limits<double>::max();
      nextPlotAtStep    = std::numeric_limits<double>::max();
      action            = Action::Plot;
    } else {
      action = Action::Stop;
    }

    if (action == Action::Stop) {
      if (_callbacks.recordLastTimeStamp) {
        _callbacks.recordLastTimeStamp();
      }
      // Skips the report of a failed time step, because the step leaves invalid data.
      if (not failed and completedTimeSteps > 0 and completedTimeSteps != lastLoggedStep) {
        logTimeStep(
          _callbacks.getMinTimeStamp(),
          _callbacks.getMaxTimeStamp(),
          minTerminal,
          completedTimeSteps,
          maxTimeSteps
        );
      } else {
        reportMeshUpdates();
      }
      break;
    }

    if (action == Action::Plot) {
      double elapsedSeconds = 0.0;
      {
        SCOREP_USER_REGION(PhaseName::Plot, SCOREP_USER_REGION_TYPE_COMMON)
        elapsedSeconds = runStep(Step::PlotSolution);
      }
      _plotMeasurement.setValue(elapsedSeconds);
      // Counting the plot of the initial condition would drop one of the requested snapshots.
      if (completedTimeSteps == 0) {
        logPlot(0, 0, _callbacks.getMinTimeStamp(), elapsedSeconds);
      } else {
        ++completedPlots;
        logPlot(completedPlots, snapshots, _callbacks.getMinTimeStamp(), elapsedSeconds);
      }
      continue;
    }

    double elapsedSeconds = 0.0;
    {
      SCOREP_USER_REGION(PhaseName::TimeStep, SCOREP_USER_REGION_TYPE_COMMON)
      elapsedSeconds = runStep(Step::TimeStep);
    }
    _timeSteppingSeconds += elapsedSeconds;
    _stepsSinceReport++;
    _stepSecondsSinceReport += elapsedSeconds;
    // Leaves the first step out of the throughput, because it warms the caches and the runtime.
    if (completedTimeSteps > 0) {
      const auto& statistics = exahype2::runner::getGlobalStatistics();
      const auto  cells      = static_cast<double>(statistics.getGlobalNumberOfSolverCells());
      const auto  cellDOFs   = static_cast<double>(statistics.getGlobalNumberOfCellDOFs());
      _timeStepMeasurement.setValue(elapsedSeconds);
      _cellUpdates += cells;
      _dofUpdates += cellDOFs;
      _cellUpdatesSinceReport += cells;
      _dofUpdatesSinceReport += cellDOFs;
      _measuredSecondsSinceReport += elapsedSeconds;
    }
    ++completedTimeSteps;

    const auto now = std::chrono::steady_clock::now();
    // Skips the report of a failed time step, because the step leaves invalid data.
    if (
      not tarch::hasNonCriticalAssertionBeenViolated()
      and (lastLoggedStep == 0 or std::chrono::duration<double>(now - lastReport).count() >= parameters.getTimeStepLogInterval())
    ) {
      logTimeStep(
        _callbacks.getMinTimeStamp(),
        _callbacks.getMaxTimeStamp(),
        minTerminal,
        completedTimeSteps,
        maxTimeSteps
      );
      lastLoggedStep = completedTimeSteps;
      lastReport     = now;
    }
  }
}

/**
 * Returns the time between the steps as the remainder of the wall clock, so the times of the summary add up to it.
 */
exahype2::runner::Runner::StepTime
exahype2::runner::Runner::getTimeBetweenSteps() const {
  StepTime betweenSteps{PhaseName::BetweenSteps, {}, peano4::GridPhaseTimes::getInstance().getDurations()};
  auto     seconds = std::chrono::duration<double>::zero();
  for (std::size_t phase = 0; phase < betweenSteps.gridPhases.size(); phase++) {
    betweenSteps.gridPhases[phase] -= _gridPhasesBeforeFirstStep[phase];
    for (const auto& stepTime : _stepTimes) {
      betweenSteps.gridPhases[phase] -= stepTime.gridPhases[phase];
    }
    seconds += betweenSteps.gridPhases[phase];
  }
  betweenSteps.measurement.setValue(seconds.count());
  return betweenSteps;
}

void
exahype2::runner::Runner::reportSummary() {
  openSection(Section::Summary);
  const auto              grid = exahype2::runner::collectGridSnapshot();
  exahype2::runner::Table summary;
  summary.add(1, "Final Grid", "");
  summary.add(2, exahype2::runner::describeGridTransition(grid, grid));

  static constexpr std::array<const char*, 6> StepOrder = {
    PhaseName::GridConstruction,
    PhaseName::AllocateMemory,
    PhaseName::GridInitialisation,
    PhaseName::Plot,
    PhaseName::DynamicAMR,
    PhaseName::TimeStep
  };
  const auto stepPosition = [](const std::string& name) {
    const auto position = std::find(StepOrder.begin(), StepOrder.end(), name);
    return std::distance(StepOrder.begin(), position);
  };
  auto stepTimes = _stepTimes;
  std::stable_sort(stepTimes.begin(), stepTimes.end(), [&stepPosition](const StepTime& left, const StepTime& right) {
    return stepPosition(left.name) < stepPosition(right.name);
  });
  stepTimes.push_back(getTimeBetweenSteps());

  std::vector<peano4::GridPhaseTimes::Durations> gridPhases;
  for (const auto& stepTime : stepTimes) {
    gridPhases.push_back(stepTime.gridPhases);
  }
  const auto phaseRows = exahype2::runner::RuntimeParameters::getInstance().isVerbose()
    ? exahype2::runner::describeGridPhasesOfAllRanks(gridPhases)
    : std::vector<exahype2::runner::LabelledValues>(stepTimes.size());

  constexpr const char* TimeSpent = "Time Spent";
  for (std::size_t stepKind = 0; stepKind < stepTimes.size(); stepKind++) {
    const auto&        name        = stepTimes[stepKind].name;
    const auto&        measurement = stepTimes[stepKind].measurement;
    std::ostringstream value;
    value << exahype2::runner::Format::getSeconds(measurement.getAccumulatedValue()) << " s";
    if (name != PhaseName::AllocateMemory and name != PhaseName::BetweenSteps) {
      value << "  (" << describeRepetitions(name, measurement.getNumberOfMeasurements(), _numberOfRegrids) << ")";
    }
    summary.add(TimeSpent, name, value.str());
    summary.add(3, phaseRows[stepKind]);
  }
  if (_timeStepMeasurement.getNumberOfMeasurements() > 0) {
    summary.add(
      TimeSpent,
      "Average Time Step",
      exahype2::runner::Format::getSeconds(_timeStepMeasurement.getAverageValue()) + " s  ("
        + describeRepetitions(PhaseName::TimeStep, _timeStepMeasurement.getNumberOfMeasurements(), 0) + ")"
    );
    const auto measuredSeconds = _timeStepMeasurement.getAccumulatedValue();
    // Divides the summed updates by the summed time, because the number of cells changes during the run.
    if (measuredSeconds > 0.0) {
      summary.add(TimeSpent, "Average Performance", getPerformanceOf(_cellUpdates, _dofUpdates, measuredSeconds));
    }
  }
  _report.write(summary);
}
