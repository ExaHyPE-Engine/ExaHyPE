// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "exahype2/runner/Console.h"
#include "exahype2/runner/Statistics.h"
#include "peano4/RefinementRequest.h"
#include "tarch/accelerator/MemoryLocation.h"
#include "tarch/instrumentation/Measurement.h"
#include "tarch/la/Vector.h"

namespace peano4 {
  struct Regrid;
} // namespace peano4

namespace tarch::mpi {
  class ReductionRecord;
} // namespace tarch::mpi

namespace tarch::reader {
  class JSONReader;
} // namespace tarch::reader

/**
 * @namespace exahype2::runner
 *
 * Contains the runner of an application with its command line, its runtime parameters, its time
 * loop and its statistics.
 */
namespace exahype2::runner {
  struct SolverRepositoryCallbacks;
  class Runner;

  using ConfigurationEntries = std::vector<std::pair<std::string, std::string>>;
  using ConfigurationSummary = std::vector<std::pair<std::string, exahype2::runner::ConfigurationEntries>>;
} // namespace exahype2::runner

/**
 * Connects the runner to the generated solvers, whose statistics must not communicate because each rank reports a time
 * step by its own clock.
 */
struct exahype2::runner::SolverRepositoryCallbacks final {
  std::function<std::string()> getCopyrightBanner{};

  std::function<void()>                                                          printApplicationHelp{};
  std::function<void(tarch::reader::JSONReader* reader, int& argc, char** argv)> loadApplicationParameters{};

  std::function<void()> startSimulation{};
  std::function<void()> finishSimulation{};

  std::function<void()>                  allocate{};
  std::function<tarch::AllocatedBytes()> getAllocatedBytes{};

  std::function<void()>                             requestRefinementForGridConstruction{};
  std::function<void()>                             initialise{};
  std::function<void()>                             performTimeStep{};
  std::function<void(const peano4::Regrid& regrid)> regrid{};
  std::function<void()>                             plotVolumes{};
  std::function<void()>                             plotFaces{};
  std::function<void()>                             plotParticles{};
  std::function<void()>                             recordLastTimeStamp{};

  std::function<void(tarch::mpi::ReductionRecord& record)>       addLocalValuesToGlobalReduction{};
  std::function<void(const tarch::mpi::ReductionRecord& record)> readValuesFromGlobalReduction{};

  std::function<const std::vector<peano4::RefinementRequest>&()> getRefinementRequests{};

  std::function<double()>                             getMinTimeStamp{};
  std::function<double()>                             getMaxTimeStamp{};
  std::function<std::uint64_t()>                      getNumberOfSolverCells{};
  std::function<std::uint64_t()>                      getNumberOfCellDOFs{};
  std::function<exahype2::runner::SolverStatistics()> getSolverStatistics{};

  std::function<exahype2::runner::ConfigurationSummary()> getConfigurationSummary{};
};

/**
 * Runs a simulation from the grid construction through the time loop to the final summary.
 */
class exahype2::runner::Runner final {
public:
  enum class Step : int {
    CreateGrid = 0,
    AllocateMemory,
    InitGrid,
    PlotVolumes,
    PlotFaces,
    PlotParticles,
    TimeStep,
    DynamicAMR
  };

  static int launch(
    const tarch::la::Vector<DIMENSIONS, double>&       domainOffset,
    const tarch::la::Vector<DIMENSIONS, double>&       domainSize,
    const std::bitset<DIMENSIONS>&                     periodicBoundaries,
    const exahype2::runner::SolverRepositoryCallbacks& callbacks,
    int&                                               argc,
    char**                                             argv
  );

  Runner(
    tarch::la::Vector<DIMENSIONS, double>       domainOffset,
    tarch::la::Vector<DIMENSIONS, double>       domainSize,
    std::bitset<DIMENSIONS>                     periodicBoundaries,
    exahype2::runner::SolverRepositoryCallbacks callbacks
  );

  Runner(const Runner& other)            = delete;
  Runner(Runner&& other)                 = delete;
  Runner& operator=(const Runner& other) = delete;
  Runner& operator=(Runner&& other)      = delete;
  ~Runner()                              = default;

  int run();

private:
  static constexpr double SecondsBetweenGridUpdateReports = 5.0;
  static constexpr int    MaxNumberOfGridUpdateSteps      = 1024;
  static constexpr int    MaxNumberOfInitialisationRounds = 16;

  struct GridUpdates final {
    int                            numberOfRegrids{0};
    int                            numberOfSteps{0};
    double                         wallClockSeconds{0.0};
    exahype2::runner::GridSnapshot before{};
    exahype2::runner::GridSnapshot after{};
  };

  struct StepTime final {
    std::string                         name{};
    tarch::instrumentation::Measurement measurement{};
  };

  enum class Section { None, TimeStep, GridUpdates, Plot, Summary };

  static const char* getStepName(Step step);
  static std::string describeGridUpdates(const GridUpdates& updates);
  static std::string describeRepetitions(const std::string& phaseName, int numberOfRepetitions, int numberOfRegrids);

  tarch::la::Vector<DIMENSIONS, double>       _domainOffset;
  tarch::la::Vector<DIMENSIONS, double>       _domainSize;
  std::bitset<DIMENSIONS>                     _periodicBoundaries;
  exahype2::runner::SolverRepositoryCallbacks _callbacks;
  exahype2::runner::Report                    _report{};
  Section                                     _openSection{Section::None};
  std::size_t                                 _valueColumn{0};

  tarch::instrumentation::Measurement _timeStepMeasurement{};
  tarch::instrumentation::Measurement _plotMeasurement{};
  tarch::instrumentation::Measurement _gridUpdateMeasurement{};
  std::vector<StepTime>               _stepTimes{};

  GridUpdates _gridUpdates{};
  bool        _gridUpdatesStarted{false};
  int         _numberOfRegrids{0};

  double _timeSteppingSeconds{0.0};
  double _numberOfCellUpdates{0.0};
  double _numberOfDOFUpdates{0.0};
  double _gridUpdateSecondsBeforeTimeLoop{0.0};

  unsigned long _numberOfStepsSinceReport{0};
  double        _stepSecondsSinceReport{0.0};
  double        _numberOfCellUpdatesSinceReport{0.0};
  double        _numberOfDOFUpdatesSinceReport{0.0};
  double        _measuredSecondsSinceReport{0.0};

  double runStep(Step step);
  void executeStep(Step step);
  void finishStep(Step step);
  void regrid(bool dataLive);

  void reportConfiguration();
  void constructGrid();
  void initialiseGrid();
  [[nodiscard]] bool hasPendingGridUpdates() const;
  void applyGridUpdates();
  double runGridUpdateStep(bool startsRegrid);
  void reportGridUpdates();
  void startGridUpdates();
  void runTimeLoop();
  void reportSummary();

  void logTimeStep(
    double        minTimeStamp,
    double        maxTimeStamp,
    double        minEndTime,
    unsigned long numberOfCompletedTimeSteps,
    int           numberOfTimeSteps
  );

  void logPlot(const std::string& label, double timeStamp, double wallClockSeconds);
  void openSection(Section section);
  [[nodiscard]] std::string formatETA(double fraction) const;
  void widenValueColumn(std::size_t indentation, const std::string& label);
  void writeLabelled(std::size_t indentation, const std::string& label, const std::string& value);
};
