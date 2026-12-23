// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#include "exahype/particles/ParticleErrorMeasurement.h"

#include "exahype/ErrorMeasurement.h"
#include "exahype/particles/ParticleSet.h"
#include "peano/Spacetree.h"
#include "tarch/mpi/Rank.h"
#include "tarch/testing/UnitTest.h"
#include "unittests/peano/TestGrids.h"

namespace {
  constexpr int Depth        = 1;
  constexpr int NumberOfData = 2;

  struct ShiftedSolver final {
    struct RuntimeParameters final {
      double shiftAlongFirstAxis{};
    };

    static void analyticalSolution(
      const exahype::particles::Particle* const particle,
      [[maybe_unused]] const double             t,
      [[maybe_unused]] const double             dt,
      double* const                             solution,
      const RuntimeParameters&                  parameters
    ) {
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        solution[axis] = particle->getX(axis);
      }
      solution[0] += parameters.shiftAlongFirstAxis;
      for (int entry = 0; entry < NumberOfData; entry++) {
        solution[DIMENSIONS + entry] = particle->getData(entry);
      }
    }
  };

  /**
   * Deletes the time series file that only the global master writes.
   */
  void deleteTimeSeriesFile(const std::string& fileName) {
    if (tarch::mpi::Rank::getInstance().isGlobalMaster()) {
      std::filesystem::remove(fileName + ".csv");
    }
  }
} // namespace

UNIT_TEST("The norms sum the position errors of every particle of every rank") {
  GIVEN("Three particles on the diagonal of a regular grid over every rank and an open measurement") {
    peano::unittests::buildRegularGrid(Depth);
    const auto& cellConnectivity = peano::Spacetree::getInstance().getCellConnectivity();

    exahype::particles::ParticleSet<NumberOfData> particles;
    std::vector<double>                           candidates;
    for (const double coordinate : {0.2, 0.5, 0.8}) {
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        candidates.push_back(coordinate);
      }
      candidates.push_back(1.0);
      candidates.push_back(2.0);
    }
    particles.insert(cellConnectivity, candidates);
    const auto globalNumberOfParticles = static_cast<double>(peano::unittests::getGlobalSumOf(particles.getSize()));

    exahype::ErrorMeasurement measurement;
    const std::string fileName = (tarch::testing::getWritableTestDirectory() / "ParticleErrorMeasurementTest").string();
    measurement.open(fileName, 0.0);

    WHEN("The measurement records the position errors against the exact position half a unit along the first axis") {
      const ShiftedSolver::RuntimeParameters parameters{.shiftAlongFirstAxis = 0.5};
      const auto                             norms =
        exahype::particles::measurePositionErrors<ShiftedSolver>(particles, 0.25, 0.1, measurement, parameters);

      THEN("The L1 norm adds one half and the squared L2 norm one quarter per particle, the Linf norm is one half") {
        VALIDATE_NUMERICAL_EQUALS(norms[0], 0.5 * globalNumberOfParticles);
        VALIDATE_NUMERICAL_EQUALS(norms[1], std::sqrt(0.25 * globalNumberOfParticles));
        VALIDATE_NUMERICAL_EQUALS(norms[2], 0.5);
      }
    }
    deleteTimeSeriesFile(fileName);
  }
}
