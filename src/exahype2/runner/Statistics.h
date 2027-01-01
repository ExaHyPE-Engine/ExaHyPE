// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/CompilerSpecificSettings.h"

namespace tarch::mpi {
  class ReductionRecord;
} // namespace tarch::mpi

namespace exahype2::runner {
  struct SolverStatistic;
  class GlobalStatistics;
  struct GridSnapshot;
  class Report;

  using SolverStatistics = std::vector<std::pair<std::string, std::vector<exahype2::runner::SolverStatistic>>>;

  INLINE_METHOD exahype2::runner::SolverStatistic makeValueStatistic(const char* label, double value);
  INLINE_METHOD exahype2::runner::SolverStatistic makeRangeStatistic(const char* label, double minimum, double maximum);
  INLINE_METHOD exahype2::runner::SolverStatistic makeCountStatistic(const char* label, long value);

  template <typename Solver, typename AppendAdditionalStatistics>
  INLINE_METHOD std::pair<std::string, std::vector<exahype2::runner::SolverStatistic>> makeSolverStatistics(
    const char*                       solverName,
    const Solver&                     solver,
    const AppendAdditionalStatistics& appendAdditionalStatistics
  );

  exahype2::runner::GlobalStatistics& getGlobalStatistics();

  exahype2::runner::GridSnapshot collectGridSnapshot();
  std::vector<std::string> describeGridSnapshot(const exahype2::runner::GridSnapshot& snapshot);

  std::vector<std::string> describeGridTransition(
    const exahype2::runner::GridSnapshot& before,
    const exahype2::runner::GridSnapshot& after
  );

  void writeGridSnapshot(exahype2::runner::Report& report);
} // namespace exahype2::runner

struct exahype2::runner::SolverStatistic final {
  enum class Kind { Value, Count };

  std::string label{};
  Kind        kind{Kind::Value};
  double      minimum{0.0};
  double      maximum{0.0};
  long        count{0};
};

class exahype2::runner::GlobalStatistics final {
public:
  void setLocalSolverBytes(std::size_t hostBytes, std::size_t deviceBytes);
  void setLocalCellUpdates(std::uint64_t numberOfSolverCells, std::uint64_t numberOfCellDOFs);
  void addLocalValuesToGlobalReduction(tarch::mpi::ReductionRecord& record, bool refreshMemory);
  void readValuesFromGlobalReduction(const tarch::mpi::ReductionRecord& record);

  [[nodiscard]] std::uint64_t getGlobalNumberOfInnerUnrefinedCells() const;
  [[nodiscard]] std::uint64_t getGlobalNumberOfInnerRefinedCells() const;
  [[nodiscard]] std::uint64_t getGlobalNumberOfFaces() const;
  [[nodiscard]] std::uint64_t getGlobalNumberOfHangingFaces() const;
  [[nodiscard]] std::uint64_t getGlobalMinNumberOfRankBoundaryFaces() const;
  [[nodiscard]] std::uint64_t getGlobalMaxNumberOfRankBoundaryFaces() const;
  [[nodiscard]] double getGlobalRankBoundaryFacePercentage() const;
  [[nodiscard]] std::uint64_t getGlobalMinRankLoad() const;
  [[nodiscard]] std::uint64_t getGlobalMaxRankLoad() const;
  [[nodiscard]] std::uint64_t getGlobalCellConnectivityHostBytes() const;
  [[nodiscard]] std::uint64_t getGlobalCellConnectivityDeviceBytes() const;
  [[nodiscard]] std::uint64_t getGlobalTreeBytes() const;
  [[nodiscard]] std::uint64_t getGlobalSolverHostBytes() const;
  [[nodiscard]] std::uint64_t getGlobalSolverDeviceBytes() const;
  [[nodiscard]] std::uint64_t getGlobalNumberOfSolverCells() const;
  [[nodiscard]] std::uint64_t getGlobalNumberOfCellDOFs() const;
  [[nodiscard]] std::uint64_t getGlobalProcessMemoryUsageInBytes() const;
  [[nodiscard]] std::uint64_t getGlobalTotalMemoryInBytes() const;
  [[nodiscard]] std::uint64_t getGlobalAvailableMemoryInBytes() const;
  [[nodiscard]] double getGlobalInterRankBalance() const;
  [[nodiscard]] int getGlobalMinLevel() const;
  [[nodiscard]] int getGlobalMaxLevel() const;
  [[nodiscard]] double getGlobalMinCellSize() const;
  [[nodiscard]] int getGlobalNumberOfStationaryRegrids() const;

private:
  static constexpr std::chrono::seconds MemorySamplingInterval{1};

  std::chrono::steady_clock::time_point _lastMemorySample{};
  std::uint64_t                         _localProcessMemoryUsageInBytes{0};
  std::uint64_t                         _localTotalMemoryInBytes{0};
  std::uint64_t                         _localAvailableMemoryInBytes{0};
  std::uint64_t                         _localSolverHostBytes{0};
  std::uint64_t                         _localSolverDeviceBytes{0};
  std::uint64_t                         _localNumberOfSolverCells{0};
  std::uint64_t                         _localNumberOfCellDOFs{0};
  int                                   _firstSumSlot{0};
  int                                   _firstMinimumSlot{0};
  int                                   _firstMaximumSlot{0};

  std::uint64_t _globalNumberOfInnerUnrefinedCells{0};
  std::uint64_t _globalNumberOfInnerRefinedCells{0};
  std::uint64_t _globalNumberOfFaces{0};
  std::uint64_t _globalNumberOfHangingFaces{0};
  std::uint64_t _globalNumberOfRankBoundaryFaces{0};
  std::uint64_t _globalMinNumberOfRankBoundaryFaces{0};
  std::uint64_t _globalMaxNumberOfRankBoundaryFaces{0};
  std::uint64_t _globalMinRankLoad{0};
  std::uint64_t _globalMaxRankLoad{0};
  std::uint64_t _globalCellConnectivityHostBytes{0};
  std::uint64_t _globalCellConnectivityDeviceBytes{0};
  std::uint64_t _globalTreeBytes{0};
  std::uint64_t _globalSolverHostBytes{0};
  std::uint64_t _globalSolverDeviceBytes{0};
  std::uint64_t _globalNumberOfSolverCells{0};
  std::uint64_t _globalNumberOfCellDOFs{0};
  std::uint64_t _globalProcessMemoryUsageInBytes{0};
  std::uint64_t _globalTotalMemoryInBytes{0};
  std::uint64_t _globalAvailableMemoryInBytes{0};
  int           _globalMinLevel{0};
  int           _globalMaxLevel{0};
  double        _globalMinCellSize{0.0};
  int           _globalNumberOfStationaryRegrids{0};
};

struct exahype2::runner::GridSnapshot final {
  enum Row {
    GridCells,
    GridFaces,
    GridLevels,
    MPILoadBalance,
    MPIRankBoundaryFaces,
    MemoryCPUGrid,
    MemoryGPUGrid,
    MemoryCPUSolver,
    MemoryGPUSolver,
    MemoryResident,
    MemoryFree,
    NumberOfRows
  };

  struct Entry final {
    std::string value{};
    std::string detail{};
    std::string suffix{};
  };

  std::array<Entry, NumberOfRows> entries{{}};
};

#include "exahype2/runner/Statistics.cpph"
