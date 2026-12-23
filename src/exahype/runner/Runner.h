// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "exahype/runner/Console.h"
#include "exahype/runner/Statistics.h"
#include "peano/RefinementRequest.h"
#include "tarch/accelerator/MemoryLocation.h"
#include "tarch/instrumentation/Measurement.h"
#include "tarch/la/Vector.h"

namespace peano {
  struct Regrid;
} // namespace peano

namespace tarch::mpi {
  class ReductionRecord;
} // namespace tarch::mpi

namespace tarch::reader {
  class JSONReader;
} // namespace tarch::reader

namespace exahype::runner {
  struct SolverRepositoryCallbacks;
  class Runner;

  using ConfigurationEntries = std::vector<std::pair<std::string, std::string>>;
  using ConfigurationSummary = std::vector<std::pair<std::string, exahype::runner::ConfigurationEntries>>;
} // namespace exahype::runner

/**
 * Connects the runner to the generated solvers, whose statistics must not communicate because each rank reports a time
 * step by its own clock.
 */
struct exahype::runner::SolverRepositoryCallbacks {
  std::function<void()>                                                          printApplicationHelp{};
  std::function<void(tarch::reader::JSONReader* reader, int& argc, char** argv)> loadApplicationParameters{};

  std::function<void()> startSimulation{};
  std::function<void()> finishSimulation{};

  std::function<void()>                  allocate{};
  std::function<tarch::AllocatedBytes()> getAllocatedBytes{};

  std::function<void()>                            requestRefinementForGridConstruction{};
  std::function<void()>                            initialise{};
  std::function<void()>                            performTimeStep{};
  std::function<void(const peano::Regrid& regrid)> regrid{};
  std::function<void()>                            plot{};
  std::function<void()>                            recordLastTimeStamp{};

  std::function<void(tarch::mpi::ReductionRecord& record)>       addLocalValuesToGlobalReduction{};
  std::function<void(const tarch::mpi::ReductionRecord& record)> readValuesFromGlobalReduction{};

  std::function<const std::vector<peano::RefinementRequest>&()> getRefinementRequests{};

  std::function<double()>                             getMinTimeStamp{};
  std::function<double()>                             getMaxTimeStamp{};
  std::function<std::uint64_t()>                      getNumberOfSolverCells{};
  std::function<std::uint64_t()>                      getNumberOfCellDOFs{};
  std::function<exahype::runner::SolverStatistics()> getSolverStatistics{};

  std::function<exahype::runner::ConfigurationSummary()> getConfigurationSummary{};
};

class exahype::runner::Runner final {
public:
  enum class Step : int { CreateGrid = 0, AllocateMemory, InitGrid, PlotSolution, TimeStep, DynamicAMR };

  static int launch(
    const tarch::la::Vector<DIMENSIONS, double>&       domainOffset,
    const tarch::la::Vector<DIMENSIONS, double>&       domainSize,
    const std::bitset<DIMENSIONS>&                     periodicBoundaries,
    const exahype::runner::SolverRepositoryCallbacks& callbacks,
    int&                                               argc,
    char**                                             argv
  );

  Runner(
    tarch::la::Vector<DIMENSIONS, double>       domainOffset,
    tarch::la::Vector<DIMENSIONS, double>       domainSize,
    std::bitset<DIMENSIONS>                     periodicBoundaries,
    exahype::runner::SolverRepositoryCallbacks callbacks
  );

  Runner(const Runner&)            = delete;
  Runner(Runner&&)                 = delete;
  Runner& operator=(const Runner&) = delete;
  Runner& operator=(Runner&&)      = delete;
  ~Runner()                        = default;

  int run();

private:
  static constexpr double SecondsBetweenMeshUpdateReports = 5.0;
  static constexpr int    MaximumMeshUpdateSteps          = 1024;
  static constexpr int    MaximumInitialisationRounds     = 16;

  struct MeshUpdates {
    int                            regrids{0};
    int                            steps{0};
    double                         wallClock{0.0};
    exahype::runner::GridSnapshot before{};
    exahype::runner::GridSnapshot after{};
  };

  struct StepTime {
    std::string                         name{};
    tarch::instrumentation::Measurement measurement{};
  };

  enum class Section { None, TimeStep, MeshUpdates, Plot, Summary };

  static const char* getStepName(Step step);
  static std::string describeMeshUpdates(const MeshUpdates& updates);
  static std::string describeRepetitions(const std::string& phaseName, int count, int regrids);

  tarch::la::Vector<DIMENSIONS, double>       _domainOffset;
  tarch::la::Vector<DIMENSIONS, double>       _domainSize;
  std::bitset<DIMENSIONS>                     _periodicBoundaries;
  exahype::runner::SolverRepositoryCallbacks _callbacks;
  exahype::runner::Report                    _report{};
  Section                                     _openSection{Section::None};
  std::size_t                                 _valueColumn{0};

  tarch::instrumentation::Measurement _timeStepMeasurement{};
  tarch::instrumentation::Measurement _plotMeasurement{};
  tarch::instrumentation::Measurement _meshUpdateMeasurement{};
  std::vector<StepTime>               _stepTimes{};

  MeshUpdates _meshUpdates{};
  bool        _meshUpdatesStarted{false};
  int         _numberOfRegrids{0};

  double _timeSteppingSeconds{0.0};
  double _cellUpdates{0.0};
  double _dofUpdates{0.0};
  double _meshUpdateSecondsBeforeTimeLoop{0.0};

  unsigned long _stepsSinceReport{0};
  double        _stepSecondsSinceReport{0.0};
  double        _cellUpdatesSinceReport{0.0};
  double        _dofUpdatesSinceReport{0.0};
  double        _measuredSecondsSinceReport{0.0};

  double runStep(Step step);
  void executeStep(Step step);
  void finishStep(Step step);
  void regrid(bool dataLive);

  void reportConfiguration();
  void constructGrid();
  void initialiseGrid();
  [[nodiscard]] bool hasPendingMeshUpdates() const;
  void applyMeshUpdates();
  double runMeshUpdateStep(bool startsRegrid);
  void reportMeshUpdates();
  void startMeshUpdates();
  void runTimeLoop();
  void reportSummary();

  void logTimeStep(
    double        minimumTimeStamp,
    double        maximumTimeStamp,
    double        terminalTime,
    unsigned long completedSteps,
    int           maximumSteps
  );

  void logPlot(int snapshot, int numberOfSnapshots, double timeStamp, double wallClockSeconds);
  void openSection(Section section);
  [[nodiscard]] std::string formatETA(double fraction) const;
  void widenValueColumn(std::size_t indentation, const std::string& label);
  void writeLabelled(std::size_t indentation, const std::string& label, const std::string& value);
};
