// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "exahype2/ErrorMeasurement.h"

#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/MemoryLocation.h"
#include "tarch/accelerator/ParallelFor.h"
#include "tarch/accelerator/Range.h"
#include "tarch/accelerator/accelerator.h"
#include "tarch/database/SnapshotDatabase.h"
#include "tarch/la/Vector.h"
#include "tarch/mpi/Rank.h"
#include "tarch/testing/UnitTest.h"

namespace {
  struct LinearSolver final {
    struct RuntimeParameters final {
      double offsetOfSecondUnknown{};
    };

    static INLINE_METHOD GPU_CALLABLE_METHOD void analyticalSolution(
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const double                                 timeStamp,
      const double                                 timeStepSize,
      const double* const                          state,
      double* const                                solution,
      const RuntimeParameters&                     parameters
    ) {
      solution[0] = state[0] + timeStamp + timeStepSize;
      solution[1] = x(0) + parameters.offsetOfSecondUnknown;
    }
  };

  /**
   * The solution of LinearSolver with an error region that starts at the coordinate one along the
   * first axis and opens at the time one. The solver measures the second unknown before the first.
   */
  struct RegionSolver final {
    using RuntimeParameters = LinearSolver::RuntimeParameters;

    static constexpr std::array<int, 2> MeasuredUnknowns{1, 0};

    static INLINE_METHOD GPU_CALLABLE_METHOD void analyticalSolution(
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const double                                 timeStamp,
      const double                                 timeStepSize,
      const double* const                          state,
      double* const                                solution,
      const RuntimeParameters&                     parameters
    ) {
      LinearSolver::analyticalSolution(x, timeStamp, timeStepSize, state, solution, parameters);
    }

    static INLINE_METHOD GPU_CALLABLE_METHOD bool measuresError(
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const double                                 timeStamp,
      [[maybe_unused]] const RuntimeParameters&    parameters
    ) {
      return x(0) >= 1.0 and timeStamp >= 1.0;
    }
  };

  TARGET_DECLARE
  GPU_CALLABLE_METHOD double getErrorOfCell(const int cell) { return 0.5 * (cell + 1); }

  /**
   * Writes the norms of the error of one measured unknown and those of a solution twice the error.
   */
  struct WriteErrorsOfCell final {
    double* errors{nullptr};

    INLINE_METHOD GPU_CALLABLE_METHOD void operator()(const int cell) const {
      const double error = getErrorOfCell(cell);
      const int    first = 6 * cell;
      errors[first]      = error;
      errors[first + 1]  = error * error;
      errors[first + 2]  = error;
      errors[first + 3]  = 2.0 * error;
      errors[first + 4]  = 4.0 * error * error;
      errors[first + 5]  = 2.0 * error;
    }
  };
  TARGET_DECLARE_END

  std::string getTimeSeriesFileName(const std::string& name) {
    return (tarch::testing::getWritableTestDirectory() / name).string();
  }

  /**
   * Deletes the time series file that only the global master writes.
   */
  void deleteTimeSeriesFile(const std::string& fileName) {
    if (tarch::mpi::Rank::getInstance().isGlobalMaster()) {
      std::filesystem::remove(fileName + ".csv");
    }
  }
} // namespace

UNIT_TEST("A snapshot is due for the newest time stamp and one time delta after it") {
  GIVEN("A measurement and the name of its time series file") {
    exahype2::ErrorMeasurement measurement;
    const std::string          fileName = getTimeSeriesFileName("ErrorMeasurementDueTest");

    WHEN("The measurement answers whether a snapshot is due before it opens") {
      const bool isDue = measurement.isSnapshotDue(0.0);

      THEN("isSnapshotDue() returns false") { VALIDATE_EQUALS(isDue, false); }
    }

    WHEN("The measurement opens with the time delta one and records the time stamp one half") {
      measurement.open(fileName, 1.0);
      const bool                  isDueBeforeTheRecord = measurement.isSnapshotDue(0.5);
      [[maybe_unused]] const auto norms                = measurement.record(std::vector<double>{}, 0.5);
      const bool                  isDueAtTheRecord     = measurement.isSnapshotDue(0.5);
      const bool                  isDueWithinTheDelta  = measurement.isSnapshotDue(0.9);
      const bool                  isDueAfterTheDelta   = measurement.isSnapshotDue(1.5);

      THEN("A snapshot is due before and at the record and one time delta later but not in between") {
        VALIDATE_EQUALS(isDueBeforeTheRecord, true);
        VALIDATE_EQUALS(isDueAtTheRecord, true);
        VALIDATE_EQUALS(isDueWithinTheDelta, false);
        VALIDATE_EQUALS(isDueAfterTheDelta, true);
      }
      deleteTimeSeriesFile(fileName);
    }
  }
}

UNIT_TEST("Under the rule EveryLaterTimestamp a snapshot is due for every later time stamp within the time delta") {
  GIVEN("A measurement that opens with the time delta one and records the time stamp one half") {
    exahype2::ErrorMeasurement measurement;
    const std::string          fileName = getTimeSeriesFileName("ErrorMeasurementLaterTest");
    measurement.open(fileName, 1.0);
    [[maybe_unused]] const auto norms               = measurement.record(std::vector<double>{}, 0.5);
    const bool                  isDueWithinTheDelta = measurement.isSnapshotDue(0.75);

    WHEN("The measurement switches to the rule EveryLaterTimestamp") {
      measurement.setSnapshotRule(tarch::database::SnapshotRule::EveryLaterTimestamp);
      const bool isDueAtALaterTimeStamp      = measurement.isSnapshotDue(0.75);
      const bool isDueAtTheRecordedTimeStamp = measurement.isSnapshotDue(0.5);

      THEN("A snapshot is due at the later time stamp within the time delta but not at the recorded one") {
        VALIDATE_EQUALS(isDueWithinTheDelta, false);
        VALIDATE_EQUALS(isDueAtALaterTimeStamp, true);
        VALIDATE_EQUALS(isDueAtTheRecordedTimeStamp, false);
      }
    }
    deleteTimeSeriesFile(fileName);
  }
}

UNIT_TEST("Redistributing contributions below one rounding unit over the ranks preserves the norms bitwise") {
  GIVEN("An open measurement and three cells, two of which contribute less than one rounding unit of the first") {
    const int                  rank          = tarch::mpi::Rank::getInstance().getRank();
    const int                  numberOfRanks = tarch::mpi::Rank::getInstance().getNumberOfRanks();
    const int                  lastOwner     = numberOfRanks > 1 ? 1 : 0;
    const std::string          fileName      = getTimeSeriesFileName("ErrorMeasurementPartitionTest");
    exahype2::ErrorMeasurement measurement;
    measurement.open(fileName, 0.0);
    const std::vector<double> errors{
      1.0,
      4.0,
      1.0,
      1.0,
      4.0,
      1.0, // the first cell
      0x1p-53,
      0x1p-50,
      0.0,
      0x1p-53,
      0x1p-50,
      0.0, // the second cell
      0x1p-53,
      0x1p-50,
      0.0,
      0x1p-53,
      0x1p-50,
      0.0 // the third cell
    };

    WHEN("Rank zero records the three cells and then rank zero and another rank record them split") {
      const auto together = measurement.record(rank == 0 ? errors : std::vector<double>{}, 0.0);

      std::vector<double> partitionedErrors;
      if (rank == 0) {
        partitionedErrors.insert(partitionedErrors.end(), errors.begin(), errors.begin() + 12);
      }
      if (rank == lastOwner) {
        partitionedErrors.insert(partitionedErrors.end(), errors.begin() + 12, errors.end());
      }
      const auto partitioned = measurement.record(partitionedErrors, 1.0);

      THEN("The L1 norms keep both small contributions and both records give the same norms bitwise") {
        VALIDATE_EQUALS(together[0], 1.0 + 0x1p-52);
        VALIDATE_EQUALS(together[3], 1.0 + 0x1p-52);
        VALIDATE_EQUALS(together.size(), partitioned.size());
        for (std::size_t norm = 0; norm < together.size(); norm++) {
          VALIDATE_EQUALS(together[norm], partitioned[norm], norm);
        }
      }
    }
    deleteTimeSeriesFile(fileName);
  }
}

UNIT_TEST("The solution error compares against the analytical solution at the degree of freedom") {
  GIVEN("A state of two unknowns and one auxiliary variable at the coordinate four along the first axis") {
    constexpr std::array<int, 2> MeasuredUnknowns{0, 1};
    const double                 value[] = {1.0, 2.0, 99.0};

    tarch::la::Vector<DIMENSIONS, double> x(0.0);
    x(0) = 4.0;

    WHEN("The error at the time 0.4, the step 0.1 and the second unknown offset by one accumulates with weight two") {
      const LinearSolver::RuntimeParameters parameters{.offsetOfSecondUnknown = 1.0};
      double                                errors[12]{};
      exahype2::accumulateSolutionError<LinearSolver, 2, 1>(
        MeasuredUnknowns,
        value,
        x,
        0.4,
        0.1,
        2.0,
        errors,
        parameters
      );

      THEN("Every unknown adds its errors 0.5 and 3 and its exact values 1.5 and 5 to its six norms") {
        const double expected[12] = {1.0, 0.5, 0.5, 3.0, 4.5, 1.5, 6.0, 18.0, 3.0, 10.0, 50.0, 5.0};
        for (int value = 0; value < 12; value++) {
          VALIDATE_NUMERICAL_EQUALS(errors[value], expected[value], value);
        }
      }
    }
  }
}

UNIT_TEST("A snapshot point gets the solution minus the analytical solution and zero outside the error region") {
  GIVEN(
    "A state of two unknowns and one auxiliary variable, measured in the order of the second and the first unknown"
  ) {
    const double                          value[] = {1.0, 2.0, 99.0};
    const RegionSolver::RuntimeParameters parameters{.offsetOfSecondUnknown = 1.0};
    const std::vector<int>                positionsOfErrorFields{1, 0};

    tarch::la::Vector<DIMENSIONS, double> inside(0.0);
    inside(0) = 4.0;
    tarch::la::Vector<DIMENSIONS, double> outside(0.0);
    outside(0) = 0.5;

    WHEN(
      "The errors at the coordinate 4 at the times 0.4 and 1.4 and at the coordinate 0.5 at the time 1.4 are written"
    ) {
      double early[2]{7.0, 7.0};
      double beside[2]{7.0, 7.0};
      double late[2]{7.0, 7.0};
      double plotted[2]{7.0, 7.0};
      exahype2::writeSolutionErrors<RegionSolver, 2, 1>(
        RegionSolver::MeasuredUnknowns,
        value,
        inside,
        0.4,
        0.1,
        early,
        parameters
      );
      exahype2::writeSolutionErrors<RegionSolver, 2, 1>(
        RegionSolver::MeasuredUnknowns,
        value,
        outside,
        1.4,
        0.1,
        beside,
        parameters
      );
      exahype2::writeSolutionErrors<RegionSolver, 2, 1>(
        RegionSolver::MeasuredUnknowns,
        value,
        inside,
        1.4,
        0.1,
        late,
        parameters
      );
      exahype2::WriteSolutionErrorsOfPoint<RegionSolver, 2, 1>{positionsOfErrorFields, 1.4, 0.1, parameters}(
        value,
        inside,
        plotted
      );

      THEN("Only the coordinate 4 at the time 1.4 gets the errors -3 and -1.5, and the plot lists them by field") {
        VALIDATE_NUMERICAL_EQUALS(early[0], 0.0);
        VALIDATE_NUMERICAL_EQUALS(early[1], 0.0);
        VALIDATE_NUMERICAL_EQUALS(beside[0], 0.0);
        VALIDATE_NUMERICAL_EQUALS(beside[1], 0.0);
        VALIDATE_NUMERICAL_EQUALS(late[0], 2.0 - 5.0);
        VALIDATE_NUMERICAL_EQUALS(late[1], 1.0 - 2.5);
        VALIDATE_NUMERICAL_EQUALS(plotted[0], 1.0 - 2.5);
        VALIDATE_NUMERICAL_EQUALS(plotted[1], 2.0 - 5.0);
      }
    }
  }
}

UNIT_TEST("The error fields list every variable, or one field of all unnamed measured unknowns") {
  GIVEN("A measurement of three unknowns in the variables u and p and a measurement of two unnamed unknowns") {
    const std::string          fileName = getTimeSeriesFileName("ErrorMeasurementFieldsTest");
    exahype2::ErrorMeasurement withVariables;
    exahype2::ErrorMeasurement withoutVariables;

    WHEN("Both measurements open") {
      withVariables.open(fileName, 0.0, 3, {{"u", {0, 2}}, {"p", {1}}});
      withoutVariables.open(fileName, 0.0, 2);

      THEN("The fields are error:u and error:p with the positions 0, 2 and 1, or error with the positions 0 and 1") {
        VALIDATE_EQUALS(withVariables.getErrorFields().size(), std::size_t{2});
        VALIDATE_EQUALS(withVariables.getErrorFields()[0].name, std::string("error:u"));
        VALIDATE_EQUALS(withVariables.getErrorFields()[1].name, std::string("error:p"));
        VALIDATE((withVariables.getPositionsOfErrorFields() == std::vector<int>{0, 2, 1}));
        VALIDATE_EQUALS(withoutVariables.getErrorFields().size(), std::size_t{1});
        VALIDATE_EQUALS(withoutVariables.getErrorFields()[0].name, std::string("error"));
        VALIDATE((withoutVariables.getPositionsOfErrorFields() == std::vector<int>{0, 1}));
      }
    }
    deleteTimeSeriesFile(fileName);
  }
}

UNIT_TEST("The solution error skips every point outside the error region of the solver") {
  GIVEN(
    "A state of two unknowns and one auxiliary variable and errors of one, two and a quarter before the accumulation"
  ) {
    constexpr std::array<int, 2>          MeasuredUnknowns{0, 1};
    const double                          value[] = {1.0, 2.0, 99.0};
    const RegionSolver::RuntimeParameters parameters{.offsetOfSecondUnknown = 1.0};

    tarch::la::Vector<DIMENSIONS, double> inside(0.0);
    inside(0) = 4.0;
    tarch::la::Vector<DIMENSIONS, double> outside(0.0);
    outside(0) = 0.5;

    WHEN("The errors at the coordinates 0.5 and 4 accumulate with weight two at the time 0.4 and at the time 1.4") {
      double early[12]{1.0, 2.0, 0.25};
      double beside[12]{1.0, 2.0, 0.25};
      double late[12]{1.0, 2.0, 0.25};
      exahype2::accumulateSolutionError<RegionSolver, 2, 1>(
        MeasuredUnknowns,
        value,
        inside,
        0.4,
        0.1,
        2.0,
        early,
        parameters
      );
      exahype2::accumulateSolutionError<RegionSolver, 2, 1>(
        MeasuredUnknowns,
        value,
        outside,
        1.4,
        0.1,
        2.0,
        beside,
        parameters
      );
      exahype2::accumulateSolutionError<RegionSolver, 2, 1>(
        MeasuredUnknowns,
        value,
        inside,
        1.4,
        0.1,
        2.0,
        late,
        parameters
      );

      THEN("Only the coordinate 4 at the time 1.4 adds its weighted errors 1.5 and 3 and exact values 2.5 and 5") {
        const double before[12] = {1.0, 2.0, 0.25};
        const double after[12]  = {4.0, 6.5, 1.5, 5.0, 12.5, 2.5, 6.0, 18.0, 3.0, 10.0, 50.0, 5.0};
        for (int value = 0; value < 12; value++) {
          VALIDATE_NUMERICAL_EQUALS(early[value], before[value], value);
          VALIDATE_NUMERICAL_EQUALS(beside[value], before[value], value);
          VALIDATE_NUMERICAL_EQUALS(late[value], after[value], value);
        }
      }
    }
  }
}

UNIT_TEST("The error accumulation weights the measured unknowns and skips every other one") {
  GIVEN("A single-precision state of three values, its exact solution and accumulated errors") {
    constexpr std::array<int, 2> MeasuredUnknowns{0, 2};
    const float                  value[]         = {1.0F, 100.0F, 4.0F};
    const double                 exactSolution[] = {3.0, 0.0, -3.0};
    double                       errors[12]      = {0.5, 0.25, 1.5};

    WHEN("The errors of the unknowns zero and two accumulate with the weight one half") {
      exahype2::accumulateError(MeasuredUnknowns, value, exactSolution, 0.5, errors);

      THEN("The norms of the unknowns zero and two grow by their errors 2 and 7 and their exact values 3 and 3") {
        const double expected[12] = {1.5, 2.25, 2.0, 1.5, 4.5, 3.0, 3.5, 24.5, 7.0, 1.5, 4.5, 3.0};
        for (int entry = 0; entry < 12; entry++) {
          VALIDATE_NUMERICAL_EQUALS(errors[entry], expected[entry], entry);
        }
      }
    }
  }
}

UNIT_TEST("A record sums the integral norms over the ranks and takes the largest error of all ranks") {
  GIVEN("An open measurement and two cells on every rank, the first of which has the rank as its largest error") {
    const auto                 rank          = static_cast<double>(tarch::mpi::Rank::getInstance().getRank());
    const auto                 numberOfRanks = static_cast<double>(tarch::mpi::Rank::getInstance().getNumberOfRanks());
    const std::string          fileName      = getTimeSeriesFileName("ErrorMeasurementTest");
    exahype2::ErrorMeasurement measurement;
    measurement.open(fileName, 0.0);
    const std::vector<double> errorsPerCell{1.0, 4.0, rank, 3.0, 9.0, 3.0, 2.0, 5.0, 0.5, 1.0, 1.0, 1.0};

    WHEN("The measurement records the errors of the cells") {
      const auto norms = measurement.record(errorsPerCell, 0.25);

      THEN("The L1 and L2 norms sum over the ranks and the Linf norm is the largest value of all ranks") {
        VALIDATE_EQUALS(norms.size(), std::size_t{6});
        VALIDATE_NUMERICAL_EQUALS(norms[0], 3.0 * numberOfRanks);
        VALIDATE_NUMERICAL_EQUALS(norms[1], std::sqrt(9.0 * numberOfRanks));
        VALIDATE_NUMERICAL_EQUALS(norms[2], std::max(numberOfRanks - 1.0, 0.5));
        VALIDATE_NUMERICAL_EQUALS(norms[3], 4.0 * numberOfRanks);
        VALIDATE_NUMERICAL_EQUALS(norms[4], std::sqrt(10.0 * numberOfRanks));
        VALIDATE_NUMERICAL_EQUALS(norms[5], 3.0);
      }
    }

    WHEN("The measurement records zero cells") {
      const auto emptyNorms = measurement.record(std::vector<double>{}, 0.5);

      THEN("Every norm is zero") {
        VALIDATE_EQUALS(emptyNorms.size(), std::size_t{6});
        for (std::size_t norm = 0; norm < emptyNorms.size(); norm++) {
          VALIDATE_NUMERICAL_EQUALS(emptyNorms[norm], 0.0, norm);
        }
      }
    }
    deleteTimeSeriesFile(fileName);
  }
}

UNIT_TEST("A record lists the norms of all measured unknowns and then those of every variable") {
  GIVEN("A measurement of three unknowns, the variable p of the first and the variable u of the others") {
    const auto                 numberOfRanks = static_cast<double>(tarch::mpi::Rank::getInstance().getNumberOfRanks());
    const std::string          fileName      = getTimeSeriesFileName("ErrorMeasurementVariablesTest");
    exahype2::ErrorMeasurement measurement;
    measurement.open(fileName, 0.0, 3, {{"p", {0}}, {"u", {1, 2}}});

    WHEN(
      "Every rank records one cell in which unknown k has the error norms k+1, 4(k+1) and 2(k+1) and the solution norms 2, 4 and 2"
    ) {
      std::vector<double> errorsPerCell;
      for (int unknown = 0; unknown < 3; unknown++) {
        const double scale = 1.0 + unknown;
        errorsPerCell.insert(errorsPerCell.end(), {scale, 4.0 * scale, 2.0 * scale, 2.0, 4.0, 2.0});
      }
      const int  valuesPerCell = measurement.getValuesPerCell();
      const auto norms         = measurement.record(errorsPerCell, 0.0);

      THEN("The six norms of all unknowns precede the six norms of p and the six norms of u") {
        const double ranks      = numberOfRanks;
        const double expected[] = {
          6.0 * ranks,
          std::sqrt(24.0 * ranks),
          6.0,
          6.0 * ranks,
          std::sqrt(12.0 * ranks),
          2.0,
          1.0 * ranks,
          std::sqrt(4.0 * ranks),
          2.0,
          2.0 * ranks,
          std::sqrt(4.0 * ranks),
          2.0,
          5.0 * ranks,
          std::sqrt(20.0 * ranks),
          6.0,
          4.0 * ranks,
          std::sqrt(8.0 * ranks),
          2.0
        };
        VALIDATE_EQUALS(valuesPerCell, 18);
        VALIDATE_EQUALS(norms.size(), std::size_t{18});
        for (std::size_t norm = 0; norm < norms.size(); norm++) {
          VALIDATE_NUMERICAL_EQUALS(norms[norm], expected[norm], norm);
        }
      }
    }
    deleteTimeSeriesFile(fileName);
  }
}

UNIT_TEST("The device sums of the cell errors give bitwise the norms of the host sums in either cell order") {
  GIVEN("The errors of 3000 cells over nine orders of magnitude and a measurement that recorded them on the host") {
    constexpr int       NumberOfCells = 3000;
    const auto          numberOfRanks = static_cast<double>(tarch::mpi::Rank::getInstance().getNumberOfRanks());
    std::vector<double> ascending;
    ascending.reserve(static_cast<std::size_t>(NumberOfCells) * 6);
    for (int cell = 0; cell < NumberOfCells; cell++) {
      const double error = std::pow(10.0, -static_cast<double>(cell % 9)) * (1.0 + cell);
      const double exact = std::pow(10.0, -static_cast<double>(cell % 7)) * (2.0 + cell);
      ascending.insert(ascending.end(), {error, error * error, error, exact, exact * exact, exact});
    }
    std::vector<double> descending;
    descending.reserve(ascending.size());
    for (int cell = NumberOfCells - 1; cell >= 0; cell--) {
      const auto first = 6 * static_cast<std::ptrdiff_t>(cell);
      descending.insert(descending.end(), ascending.begin() + first, ascending.begin() + first + 6);
    }

    const std::string          fileName = getTimeSeriesFileName("ErrorMeasurementOrderTest");
    exahype2::ErrorMeasurement measurement;
    measurement.open(fileName, 0.0);
    const auto hostNorms = measurement.record(ascending, 0.0);

    WHEN("Every rank adds up the errors of the cells in cell order in double precision") {
      double sumInCellOrder = 0.0;
      for (int cell = 0; cell < NumberOfCells; cell++) {
        sumInCellOrder += ascending[6 * static_cast<std::size_t>(cell)];
      }
      const double sumOfAllRanks = numberOfRanks * sumInCellOrder;

      THEN("The L1 norm of the host record divided by the sum of all ranks equals one") {
        VALIDATE_NUMERICAL_EQUALS(hostNorms[0] / sumOfAllRanks, 1.0, hostNorms[0], sumOfAllRanks);
      }
    }

    WHEN("The measurement sums the errors in ascending cell order on the device") {
      tarch::copyTo(
        measurement.getErrorsPerCell(NumberOfCells),
        ascending.data(),
        ascending.size(),
        tarch::MemoryLocation::Device
      );
      const auto norms = measurement.record(NumberOfCells, 1.0);

      THEN("The norms equal the norms of the host sums bitwise") {
        VALIDATE_EQUALS(norms.size(), hostNorms.size());
        for (std::size_t norm = 0; norm < norms.size(); norm++) {
          VALIDATE_EQUALS(norms[norm], hostNorms[norm], norm);
        }
      }
    }

    WHEN("The measurement sums the errors in descending cell order on the device") {
      tarch::copyTo(
        measurement.getErrorsPerCell(NumberOfCells),
        descending.data(),
        descending.size(),
        tarch::MemoryLocation::Device
      );
      const auto norms = measurement.record(NumberOfCells, 1.0);

      THEN("The norms equal the norms of the host sums bitwise") {
        VALIDATE_EQUALS(norms.size(), hostNorms.size());
        for (std::size_t norm = 0; norm < norms.size(); norm++) {
          VALIDATE_EQUALS(norms[norm], hostNorms[norm], norm);
        }
      }
    }

    WHEN("The measurement records the errors of zero cells") {
      const auto norms = measurement.record(0, 1.0);

      THEN("Every norm is zero") {
        VALIDATE_EQUALS(norms.size(), std::size_t{6});
        for (std::size_t norm = 0; norm < norms.size(); norm++) {
          VALIDATE_EQUALS(norms[norm], 0.0, norm);
        }
      }
    }
    deleteTimeSeriesFile(fileName);
  }
}

UNIT_TEST("A record of the owned buffer gives the norms of the errors a kernel wrote into it") {
  GIVEN("An open measurement and the errors of five cells on the host") {
    constexpr int              NumberOfCells = 5;
    const std::string          fileName      = getTimeSeriesFileName("ErrorMeasurementBufferTest");
    exahype2::ErrorMeasurement measurement;
    measurement.open(fileName, 0.0);

    std::vector<double> errorsOnHost;
    for (int cell = 0; cell < NumberOfCells; cell++) {
      const double error = getErrorOfCell(cell);
      errorsOnHost.insert(
        errorsOnHost.end(),
        {error, error * error, error, 2.0 * error, 4.0 * error * error, 2.0 * error}
      );
    }

    WHEN("A kernel writes the errors into the buffer of the measurement and the measurement records them") {
      tarch::accelerator::parallelFor(
        tarch::accelerator::Range(NumberOfCells),
        WriteErrorsOfCell{measurement.getErrorsPerCell(NumberOfCells)}
      );
      const std::size_t allocatedBytes = measurement.getAllocatedBytes().getTotal();
      const auto        norms          = measurement.record(NumberOfCells, 0.25);
      const auto        expected       = measurement.record(errorsOnHost, 0.5);

      THEN("The buffer stores the errors of every cell and the norms equal the norms of the host record") {
        VALIDATE(allocatedBytes >= static_cast<std::size_t>(NumberOfCells) * 6 * sizeof(double));
        VALIDATE_EQUALS(norms.size(), expected.size());
        for (std::size_t norm = 0; norm < norms.size(); norm++) {
          VALIDATE_EQUALS(norms[norm], expected[norm], norm);
        }
      }

      AND_WHEN("The measurement releases its buffers") {
        measurement.release();
        const std::size_t bytesAfterTheRelease = measurement.getAllocatedBytes().getTotal();

        THEN("The measurement occupies zero bytes") { VALIDATE_EQUALS(bytesAfterTheRelease, std::size_t{0}); }
      }
    }
    deleteTimeSeriesFile(fileName);
  }
}
