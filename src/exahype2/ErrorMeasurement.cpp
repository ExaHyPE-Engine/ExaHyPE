// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "ErrorMeasurement.h"

#include "tarch/Assertions.h"
#include "tarch/mpi/Collectives.h"
#include "tarch/mpi/Rank.h"

#include <mpi.h>

namespace {
  /**
   * Returns the names of the error norms and of the solution norms with the suffix.
   */
  std::string getColumnNames(const std::string& suffix) {
    std::string result;
    for (const char* const quantity : {"error", "exact"}) {
      for (const char* const norm : {"l1", "l2", "linf"}) {
        result += std::string(result.empty() ? "" : ", ") + norm + "-" + quantity + suffix;
      }
    }
    return result;
  }
} // namespace

/**
 * Sets the output file name on the global master only. Only the global master writes the file. The
 * columns l1-error, l2-error and linf-error and l1-exact, l2-exact and linf-exact cover all
 * numberOfMeasuredUnknowns measured unknowns. With two or more variables, every variable adds these
 * six columns with its name after a colon, for example l2-error:p.
 *
 * The error fields of a snapshot are error:<name> for every variable. Unnamed unknowns get the one
 * field error.
 */
void
exahype2::ErrorMeasurement::open(
  const std::string&                      fileName,
  const double                            timeDeltaBetweenSnapshots,
  const int                               numberOfMeasuredUnknowns,
  std::vector<exahype2::MeasuredVariable> variables
) {
  ASSERTION(std::isfinite(timeDeltaBetweenSnapshots) and timeDeltaBetweenSnapshots >= 0.0, timeDeltaBetweenSnapshots);
  ASSERTION(numberOfMeasuredUnknowns > 0, numberOfMeasuredUnknowns);
  for ([[maybe_unused]] const auto& variable : variables) {
    ASSERTION(not variable.name.empty() and not variable.unknowns.empty(), variable.name);
    for ([[maybe_unused]] const int unknown : variable.unknowns) {
      ASSERTION(unknown >= 0 and unknown < numberOfMeasuredUnknowns, variable.name, unknown, numberOfMeasuredUnknowns);
    }
  }
  if (tarch::mpi::Rank::getInstance().isGlobalMaster()) {
    _database.setOutputFileName(fileName);
  }
  _errorFields.clear();
  for (const auto& variable : variables) {
    _errorFields.push_back({"error:" + variable.name, variable.unknowns});
  }
  if (variables.empty()) {
    std::vector<int> allUnknowns(static_cast<std::size_t>(numberOfMeasuredUnknowns));
    std::iota(allUnknowns.begin(), allUnknowns.end(), 0);
    _errorFields.push_back({"error", std::move(allUnknowns)});
  }
  _positionsOfErrorFields.clear();
  for (const auto& field : _errorFields) {
    _positionsOfErrorFields.insert(_positionsOfErrorFields.end(), field.unknowns.begin(), field.unknowns.end());
  }

  // A single variable repeats the columns of all measured unknowns.
  if (variables.size() < 2) {
    variables.clear();
  }
  std::string dataName = getColumnNames("");
  for (const auto& variable : variables) {
    dataName += ", " + getColumnNames(":" + variable.name);
  }
  _database.setDataName(dataName);
  _database.setTimeDeltaBetweenTwoSnapshots(timeDeltaBetweenSnapshots);
  _numberOfMeasuredUnknowns = numberOfMeasuredUnknowns;
  _variables                = std::move(variables);
  _open                     = true;
}

const std::vector<exahype2::MeasuredVariable>&
exahype2::ErrorMeasurement::getErrorFields() const {
  return _errorFields;
}

const std::vector<int>&
exahype2::ErrorMeasurement::getPositionsOfErrorFields() const {
  return _positionsOfErrorFields;
}

void
exahype2::ErrorMeasurement::setSnapshotRule(const tarch::database::SnapshotRule rule) {
  _database.setSnapshotRule(rule);
}

/**
 * Returns whether record() adds or replaces a snapshot at timeStamp. Every rank returns the same
 * answer.
 */
bool
exahype2::ErrorMeasurement::isSnapshotDue(const double timeStamp) {
  return _open and _database.isSnapshotDue(timeStamp);
}

int
exahype2::ErrorMeasurement::getValuesPerCell() const {
  return ValuesPerUnknown * _numberOfMeasuredUnknowns;
}

/**
 * Returns the number of series of three norms, two per measured unknown.
 */
int
exahype2::ErrorMeasurement::getNumberOfSeries() const {
  return 2 * _numberOfMeasuredUnknowns;
}

/**
 * Returns a device buffer with room for getValuesPerCell() values per cell.
 */
double*
exahype2::ErrorMeasurement::getErrorsPerCell(const int numberOfCells) {
  ASSERTION(numberOfCells >= 0, numberOfCells);
  const auto numberOfErrors = static_cast<std::size_t>(numberOfCells) * getValuesPerCell();
  if (_errorsPerCell.getSize() < numberOfErrors) {
    _errorsPerCell.allocate(numberOfErrors);
  }
  return _errorsPerCell.getData();
}

/**
 * Merges the sums of every series over all ranks, records the norms at timeStamp and returns them.
 * Every rank calls this function collectively.
 */
std::vector<double>
exahype2::ErrorMeasurement::record(const std::vector<ErrorSums>& localSums, const double timeStamp) {
  ASSERTION(_open);
  ASSERTION(static_cast<int>(localSums.size()) == getNumberOfSeries(), localSums.size(), getNumberOfSeries());
  static_assert(std::is_trivially_copyable_v<ErrorSums>);

  const auto&            rank           = tarch::mpi::Rank::getInstance();
  const int              numberOfRanks  = rank.getNumberOfRanks();
  const int              numberOfSeries = getNumberOfSeries();
  const int              bytesPerRank   = numberOfSeries * static_cast<int>(sizeof(ErrorSums));
  std::vector<ErrorSums> sumsOfRanks(static_cast<std::size_t>(numberOfRanks) * numberOfSeries);
  tarch::mpi::allgather(
    localSums.data(),
    bytesPerRank,
    MPI_BYTE,
    sumsOfRanks.data(),
    bytesPerRank,
    MPI_BYTE,
    rank.getCommunicator()
  );

  // The L1 norm, the squared L2 norm and the Linf norm of every series.
  std::vector<double> normsOfSeries(static_cast<std::size_t>(numberOfSeries) * NumberOfNorms);
  for (int series = 0; series < numberOfSeries; series++) {
    ErrorSums globalSums = sumsOfRanks[static_cast<std::size_t>(series)];
    for (int sumsOfRank = 1; sumsOfRank < numberOfRanks; sumsOfRank++) {
      globalSums.merge(sumsOfRanks[static_cast<std::size_t>(sumsOfRank) * numberOfSeries + series]);
    }
    const auto first         = static_cast<std::size_t>(series) * NumberOfNorms;
    normsOfSeries[first]     = globalSums.summedError.round();
    normsOfSeries[first + 1] = globalSums.summedSquaredError.round();
    normsOfSeries[first + 2] = globalSums.maxError;
  }

  std::vector<int> allUnknowns(static_cast<std::size_t>(_numberOfMeasuredUnknowns));
  std::iota(allUnknowns.begin(), allUnknowns.end(), 0);
  std::vector<double> norms;
  appendNorms(normsOfSeries, allUnknowns, norms);
  for (const auto& variable : _variables) {
    appendNorms(normsOfSeries, variable.unknowns, norms);
  }
  _database.addGlobalSnapshot(timeStamp, static_cast<int>(norms.size()), norms.data());
  return norms;
}

/**
 * Appends the L1, L2 and Linf norms of the error and then of the analytical solution over the
 * measured unknowns to norms. The sums run in the order of unknowns.
 */
void
exahype2::ErrorMeasurement::appendNorms(
  const std::vector<double>& normsOfSeries,
  const std::vector<int>&    unknowns,
  std::vector<double>&       norms
) const {
  for (int quantity = 0; quantity < 2; quantity++) {
    double summed        = 0.0;
    double summedSquared = 0.0;
    double largest       = 0.0;
    for (const int unknown : unknowns) {
      const auto first = static_cast<std::size_t>(2 * unknown + quantity) * NumberOfNorms;
      summed += normsOfSeries[first];
      summedSquared += normsOfSeries[first + 1];
      largest = std::max(largest, normsOfSeries[first + 2]);
    }
    norms.push_back(summed);
    norms.push_back(std::sqrt(summedSquared));
    norms.push_back(largest);
  }
}

/**
 * Returns sums without terms for every series, with the largest values over all ranks as bounds.
 * Every rank calls this function collectively and receives the same bounds.
 */
std::vector<exahype2::ErrorSums>
exahype2::ErrorMeasurement::getEmptySumsOfAllRanks(const std::vector<LargestErrors>& largestErrors) {
  std::vector<double> localLargest;
  localLargest.reserve(2 * largestErrors.size());
  for (const auto& largest : largestErrors) {
    localLargest.push_back(largest.error);
    localLargest.push_back(largest.squaredError);
  }
  std::vector<double> globalLargest(localLargest.size(), 0.0);
  tarch::mpi::allreduce(
    localLargest.data(),
    globalLargest.data(),
    static_cast<int>(localLargest.size()),
    MPI_DOUBLE,
    MPI_MAX,
    tarch::mpi::Rank::getInstance().getCommunicator()
  );
  std::vector<ErrorSums> sums(largestErrors.size());
  for (std::size_t series = 0; series < sums.size(); series++) {
    sums[series].summedError.clear(globalLargest[2 * series]);
    sums[series].summedSquaredError.clear(globalLargest[2 * series + 1]);
  }
  return sums;
}

void
exahype2::ErrorMeasurement::release() {
  _errorsPerCell.release();
  _partialSums.release();
}

tarch::AllocatedBytes
exahype2::ErrorMeasurement::getAllocatedBytes() const {
  return _errorsPerCell.getAllocatedBytes() + _partialSums.getAllocatedBytes();
}
