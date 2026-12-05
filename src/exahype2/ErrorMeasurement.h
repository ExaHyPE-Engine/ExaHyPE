// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "exahype2/terms/ErrorRegion.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/Buffer.h"
#include "tarch/accelerator/MemoryLocation.h"
#include "tarch/accelerator/accelerator.h"
#include "tarch/database/GlobalTimeSeriesDatabase.h"
#include "tarch/database/SnapshotDatabase.h"
#include "tarch/la/FixedPointSum.h"
#include "tarch/la/Vector.h"

namespace exahype2 {
  struct ErrorSums;
  struct LargestErrors;
  struct MeasuredVariable;
  class ErrorMeasurement;
  template <typename SolverType, int NumberOfUnknowns, int NumberOfAuxiliaryVariables>
  struct WriteSolutionErrorsOfPoint;
  struct FindLargestErrorsOfCells;
  struct SumErrorsOfCells;
  struct MergeErrorSums;
} // namespace exahype2

/**
 * Sums of the L1 and the squared L2 errors and the largest error of a set of cells. Every order
 * of the cells returns the same bits.
 */
struct exahype2::ErrorSums final {
  TARGET_DECLARE
  static constexpr int          NumberOfNorms        = 3;
  static constexpr std::int64_t MaximumNumberOfCells = std::int64_t{1} << 40;
  TARGET_DECLARE_END

  tarch::la::FixedPointSum<MaximumNumberOfCells> summedError{};
  tarch::la::FixedPointSum<MaximumNumberOfCells> summedSquaredError{};
  double                                         maxError{0.0};

  INLINE_METHOD GPU_CALLABLE_METHOD void add(const double* errors);
  INLINE_METHOD GPU_CALLABLE_METHOD void merge(const ErrorSums& other);
};

/**
 * Largest L1 error and largest squared L2 error of a set of cells. The struct is the operation of
 * a tarch::accelerator::Custom reducer.
 */
struct exahype2::LargestErrors final {
  using ValueType = LargestErrors;

  double error{0.0};
  double squaredError{0.0};

  static INLINE_METHOD GPU_CALLABLE_METHOD LargestErrors identity();
  static INLINE_METHOD GPU_CALLABLE_METHOD LargestErrors combine(LargestErrors left, LargestErrors right);
};

/**
 * A variable of the measured unknowns, such as a velocity of three components. unknowns lists the
 * positions of its components in the measured unknowns.
 */
struct exahype2::MeasuredVariable final {
  std::string      name{};
  std::vector<int> unknowns{};
};

/**
 * Time series of the L1, L2 and Linf norms of the error of a solver and of its analytical solution.
 * A solver kernel writes ValuesPerUnknown values per measured unknown and cell into
 * getErrorsPerCell(). These are the three error norms, then the three norms of the analytical
 * solution. Each of these series of three norms merges over all ranks on the integer grid that its
 * largest values of all ranks set. The norms do not depend on the rank and thread layout.
 *
 * A record contains the error norms and the solution norms of all measured unknowns, then those of
 * every variable that open() lists. The L1 norms and the squares of the L2 norms of the unknowns of
 * a variable add up, and the Linf norm is their largest Linf norm.
 *
 * The snapshots of a solver plot the error fields of getErrorFields(). Each field lists the
 * positions of its components in the measured unknowns.
 */
class exahype2::ErrorMeasurement final {
public:
  TARGET_DECLARE
  static constexpr int NumberOfNorms    = ErrorSums::NumberOfNorms;
  static constexpr int ValuesPerUnknown = 2 * NumberOfNorms;
  TARGET_DECLARE_END

  ErrorMeasurement()                                         = default;
  ErrorMeasurement(const ErrorMeasurement& other)            = delete;
  ErrorMeasurement(ErrorMeasurement&& other)                 = delete;
  ErrorMeasurement& operator=(const ErrorMeasurement& other) = delete;
  ErrorMeasurement& operator=(ErrorMeasurement&& other)      = delete;
  ~ErrorMeasurement()                                        = default;

  void open(
    const std::string&            fileName,
    double                        timeDeltaBetweenSnapshots,
    int                           numberOfMeasuredUnknowns = 1,
    std::vector<MeasuredVariable> variables                = {}
  );
  void setSnapshotRule(tarch::database::SnapshotRule rule);
  [[nodiscard]] bool isSnapshotDue(double timeStamp);

  [[nodiscard]] const std::vector<MeasuredVariable>& getErrorFields() const;
  [[nodiscard]] const std::vector<int>& getPositionsOfErrorFields() const;

  [[nodiscard]] int getValuesPerCell() const;
  [[nodiscard]] double* getErrorsPerCell(int numberOfCells);
  INLINE_METHOD std::vector<double> record(int numberOfCells, double timeStamp);
  INLINE_METHOD std::vector<double> record(const std::vector<double>& errorsPerCell, double timeStamp);

  void release();
  [[nodiscard]] tarch::AllocatedBytes getAllocatedBytes() const;

private:
  [[nodiscard]] int getNumberOfSeries() const;
  [[nodiscard]] static std::vector<ErrorSums> getEmptySumsOfAllRanks(const std::vector<LargestErrors>& largestErrors);
  std::vector<double> record(const std::vector<ErrorSums>& localSums, double timeStamp);
  void appendNorms(
    const std::vector<double>& normsOfSeries,
    const std::vector<int>&    unknowns,
    std::vector<double>&       norms
  ) const;

  static INLINE_METHOD LargestErrors getLargestErrorsOfCells(
    const double* errorsPerCell,
    int           numberOfCells,
    int           valuesPerCell,
    int           firstValue
  );
  static INLINE_METHOD ErrorSums sumErrorsOfCells(
    const double*                          errorsPerCell,
    int                                    numberOfCells,
    int                                    valuesPerCell,
    int                                    firstValue,
    const ErrorSums&                       emptySums,
    tarch::accelerator::Buffer<ErrorSums>& partialSums
  );

  tarch::database::GlobalTimeSeriesDatabase _database{};
  bool                                      _open{false};
  int                                       _numberOfMeasuredUnknowns{1};
  std::vector<MeasuredVariable>             _variables{};
  std::vector<MeasuredVariable>             _errorFields{};
  std::vector<int>                          _positionsOfErrorFields{};
  tarch::accelerator::Buffer<double>        _errorsPerCell{tarch::MemoryLocation::Device};
  tarch::accelerator::Buffer<ErrorSums>     _partialSums{tarch::MemoryLocation::Device};
};

TARGET_DECLARE
/**
 * Finds the largest L1 value and the largest squared L2 value of one series. The series starts at
 * firstValue of the valuesPerCell values of every cell.
 */
struct exahype2::FindLargestErrorsOfCells final {
  const double* errorsPerCell{nullptr};
  int           valuesPerCell{ErrorSums::NumberOfNorms};
  int           firstValue{0};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int cell, LargestErrors& largestErrors) const;
};

/**
 * Sums one series. The series starts at firstValue of the valuesPerCell values of every cell.
 */
struct exahype2::SumErrorsOfCells final {
  const double* errorsPerCell{nullptr};
  int           valuesPerCell{ErrorSums::NumberOfNorms};
  int           firstValue{0};
  int           numberOfCells{0};
  int           numberOfPartialSums{0};
  ErrorSums     emptySums{};
  ErrorSums*    partialSums{nullptr};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int partialSum) const;
};

struct exahype2::MergeErrorSums final {
  ErrorSums* partialSums{nullptr};
  int        stride{0};
  int        numberOfPartialSums{0};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int partialSum) const;
};

/**
 * Writes the solution minus the analytical solution of the measured unknowns of SolverType at a plot
 * point x into derivedValues, in the order of the positions of the error fields. The errors are zero
 * at a point outside the error region of the solver.
 */
template <typename SolverType, int NumberOfUnknowns, int NumberOfAuxiliaryVariables>
struct exahype2::WriteSolutionErrorsOfPoint final {
  const std::vector<int>&                       positionsOfErrorFields;
  double                                        timeStamp{0.0};
  double                                        timeStepSize{0.0};
  const typename SolverType::RuntimeParameters& parameters;

  template <typename Precision>
  INLINE_METHOD void operator()(
    const Precision*                             state,
    const tarch::la::Vector<DIMENSIONS, double>& x,
    double*                                      derivedValues
  ) const;
};

namespace exahype2 {
  template <std::size_t NumberOfMeasuredUnknowns, typename Precision>
  INLINE_METHOD GPU_CALLABLE_METHOD void accumulateError(
    const std::array<int, NumberOfMeasuredUnknowns>& measuredUnknowns,
    const Precision*                                 value,
    const double*                                    exactSolution,
    double                                           weight,
    double (&errors)[ErrorMeasurement::ValuesPerUnknown * NumberOfMeasuredUnknowns]
  );

  template <typename SolverType, int NumberOfUnknowns, int NumberOfAuxiliaryVariables, typename Precision>
  INLINE_METHOD GPU_CALLABLE_METHOD bool evaluateAnalyticalSolution(
    const Precision*                             value,
    const tarch::la::Vector<DIMENSIONS, double>& x,
    double                                       timeStamp,
    double                                       timeStepSize,
    double (&solution)[NumberOfUnknowns],
    const typename SolverType::RuntimeParameters& parameters
  );

  template <
    typename SolverType,
    int         NumberOfUnknowns,
    int         NumberOfAuxiliaryVariables,
    std::size_t NumberOfMeasuredUnknowns,
    typename Precision
  >
  INLINE_METHOD GPU_CALLABLE_METHOD void writeSolutionErrors(
    const std::array<int, NumberOfMeasuredUnknowns>& measuredUnknowns,
    const Precision*                                 value,
    const tarch::la::Vector<DIMENSIONS, double>&     x,
    double                                           timeStamp,
    double                                           timeStepSize,
    double (&errors)[NumberOfMeasuredUnknowns],
    const typename SolverType::RuntimeParameters& parameters
  );

  template <
    typename SolverType,
    int         NumberOfUnknowns,
    int         NumberOfAuxiliaryVariables,
    std::size_t NumberOfMeasuredUnknowns,
    typename Precision
  >
  INLINE_METHOD GPU_CALLABLE_METHOD void accumulateSolutionError(
    const std::array<int, NumberOfMeasuredUnknowns>& measuredUnknowns,
    const Precision*                                 value,
    const tarch::la::Vector<DIMENSIONS, double>&     x,
    double                                           timeStamp,
    double                                           timeStepSize,
    double                                           weight,
    double (&errors)[ErrorMeasurement::ValuesPerUnknown * NumberOfMeasuredUnknowns],
    const typename SolverType::RuntimeParameters& parameters
  );
} // namespace exahype2
TARGET_DECLARE_END

#include "exahype2/ErrorMeasurement.cpph"
