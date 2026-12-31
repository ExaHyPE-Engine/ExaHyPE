// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "exahype2/particles/TrajectoryDatabase.h"

#include "tarch/database/SnapshotDatabase.h"
#include "tarch/la/Vector.h"
#include "tarch/mpi/Rank.h"
#include "tarch/testing/UnitTest.h"

namespace {
  std::string getTestFileBaseName(const std::string& name) {
    return (tarch::testing::getWritableTestDirectory() / name).string();
  }

  std::string getOutputFileName(const std::string& baseName) {
    if (tarch::mpi::Rank::getInstance().getNumberOfRanks() > 1) {
      return baseName + "-rank-" + std::to_string(tarch::mpi::Rank::getInstance().getRank()) + ".csv";
    }
    return baseName + ".csv";
  }

  std::vector<std::string> readNonEmptyLines(const std::string& fileName) {
    std::vector<std::string> lines;
    std::ifstream            file(fileName);
    std::string              line;
    while (std::getline(file, line)) {
      if (not line.empty()) {
        lines.push_back(line);
      }
    }
    return lines;
  }

  std::vector<double> parseRow(const std::string& line) {
    std::vector<double> values;
    std::istringstream  stream(line);
    std::string         cell;
    while (std::getline(stream, cell, ',')) {
      values.push_back(std::stod(cell));
    }
    return values;
  }

  tarch::la::Vector<DIMENSIONS, double> getMovingPosition(const int timeStep, const double offset) {
    tarch::la::Vector<DIMENSIONS, double> x;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      x(axis) = offset + static_cast<double>(timeStep) * (axis + 1);
    }
    return x;
  }
} // namespace

UNIT_TEST("The database appends every snapshot of every particle to its file once") {
  GIVEN("A database that writes into a new file of this rank and two particles") {
    static constexpr std::pair<int, int> FirstParticle(1, 0);
    static constexpr std::pair<int, int> SecondParticle(2, 0);
    const std::string                    baseName = getTestFileBaseName("TrajectoryDatabaseTestAppend");
    const std::string                    fileName = getOutputFileName(baseName);
    std::filesystem::remove(fileName);
    exahype2::particles::TrajectoryDatabase database;
    database.setOutputFileName(baseName);

    WHEN("The database adds three snapshots of the first moving particle and two of the second one") {
      for (int timeStep = 1; timeStep <= 3; timeStep++) {
        database.addParticleSnapshot(FirstParticle, static_cast<double>(timeStep), getMovingPosition(timeStep, 0.0));
      }
      for (int timeStep = 1; timeStep <= 2; timeStep++) {
        database.addParticleSnapshot(SecondParticle, static_cast<double>(timeStep), getMovingPosition(timeStep, 100.0));
      }
      const std::vector<std::string> lines                      = readNonEmptyLines(fileName);
      int                            numberOfFirstParticleRows  = 0;
      int                            numberOfSecondParticleRows = 0;
      for (std::size_t lineIndex = 1; lineIndex < lines.size(); lineIndex++) {
        const std::vector<double> values = parseRow(lines[lineIndex]);
        if (not values.empty() and static_cast<int>(values[0]) == 1) {
          numberOfFirstParticleRows++;
        } else if (not values.empty() and static_cast<int>(values[0]) == 2) {
          numberOfSecondParticleRows++;
        }
      }

      THEN("The file contains the header and one row per snapshot, three of the first and two of the second particle") {
        VALIDATE_EQUALS(static_cast<int>(lines.size()), 6, fileName);
        VALIDATE_EQUALS(numberOfFirstParticleRows, 3);
        VALIDATE_EQUALS(numberOfSecondParticleRows, 2);
      }
    }
    std::filesystem::remove(fileName);
  }
}

UNIT_TEST("The next dump writes the snapshots added without a dump in the order of the particle numbers") {
  GIVEN("A database that writes into a new file of this rank and the particles two and one with one data entry") {
    static constexpr std::pair<int, int> FirstParticle(2, 0);
    static constexpr std::pair<int, int> SecondParticle(1, 0);
    constexpr double                     Data     = 7.0;
    const std::string                    baseName = getTestFileBaseName("TrajectoryDatabaseTestDump");
    const std::string                    fileName = getOutputFileName(baseName);
    std::filesystem::remove(fileName);
    exahype2::particles::TrajectoryDatabase database;
    database.setOutputFileName(baseName);

    WHEN("The database adds one snapshot of the particle two and then one of the particle one without a dump") {
      database.addParticleSnapshot(FirstParticle, 1.0, getMovingPosition(1, 0.0), 1, &Data, false);
      database.addParticleSnapshot(SecondParticle, 1.0, getMovingPosition(1, 100.0), 1, &Data, false);
      const bool fileExistsBeforeTheDump = std::filesystem::exists(fileName);

      THEN("The database leaves the file to the next dump") { VALIDATE(not fileExistsBeforeTheDump, fileName); }

      AND_WHEN("The database dumps its file") {
        database.dumpCSVFile();
        const std::vector<std::string> lines = readNonEmptyLines(fileName);
        const int firstRowParticle           = lines.size() == 3 ? static_cast<int>(parseRow(lines[1])[0]) : -1;
        const int secondRowParticle          = lines.size() == 3 ? static_cast<int>(parseRow(lines[2])[0]) : -1;

        THEN("The file contains the header, the row of the particle one and the row of the particle two") {
          VALIDATE_EQUALS(static_cast<int>(lines.size()), 3, fileName);
          VALIDATE_EQUALS(firstRowParticle, 1);
          VALIDATE_EQUALS(secondRowParticle, 2);
        }
      }
    }
    std::filesystem::remove(fileName);
  }
}

UNIT_TEST("A cleared database writes its file from scratch") {
  GIVEN("A database that writes into a new file of this rank and one particle") {
    static constexpr std::pair<int, int> Particle(4, 2);
    const std::string                    baseName = getTestFileBaseName("TrajectoryDatabaseTestClear");
    const std::string                    fileName = getOutputFileName(baseName);
    std::filesystem::remove(fileName);
    exahype2::particles::TrajectoryDatabase database;
    database.setOutputFileName(baseName);

    WHEN("The database adds two snapshots of the moving particle") {
      for (int timeStep = 1; timeStep <= 2; timeStep++) {
        database.addParticleSnapshot(Particle, static_cast<double>(timeStep), getMovingPosition(timeStep, 0.0));
      }
      const int numberOfLines = static_cast<int>(readNonEmptyLines(fileName).size());

      THEN("The file contains the header and two rows") { VALIDATE_EQUALS(numberOfLines, 3, fileName); }

      AND_WHEN("The database clears and adds one snapshot at the time five") {
        database.clear();
        database.addParticleSnapshot(Particle, 5.0, getMovingPosition(9, 0.0));
        const std::vector<std::string> lines  = readNonEmptyLines(fileName);
        const std::vector<double>      values = lines.size() == 2 ? parseRow(lines[1]) : std::vector<double>{};

        THEN("The file contains the header and the one row of the time five") {
          VALIDATE_EQUALS(static_cast<int>(lines.size()), 2, fileName);
          VALIDATE_EQUALS(static_cast<int>(values.size()), 3 + DIMENSIONS);
          VALIDATE_NUMERICAL_EQUALS(values[2], 5.0);
        }
      }
    }
    std::filesystem::remove(fileName);
  }
}

UNIT_TEST("A snapshot is due for a new particle, on a move and after the time delta and the database stores it") {
  GIVEN("A database with the time delta one, a particle, its position and a moved position") {
    static constexpr std::pair<int, int>                   Particle(3, 0);
    static constexpr tarch::la::Vector<DIMENSIONS, double> Position(0.5);
    static constexpr tarch::la::Vector<DIMENSIONS, double> MovedPosition(0.75);
    const std::string                                      baseName = getTestFileBaseName("TrajectoryDatabaseTestDue");
    const std::string                                      fileName = getOutputFileName(baseName);
    std::filesystem::remove(fileName);
    exahype2::particles::TrajectoryDatabase database(1e-8, 1.0);
    database.setOutputFileName(baseName);

    THEN("A snapshot of the particle is due before the database stores its first snapshot") {
      VALIDATE(database.isSnapshotDue(Particle, Position, 0.0));
    }

    WHEN("The database stores a snapshot of the particle at the time zero") {
      database.addParticleSnapshot(Particle, 0.0, Position);

      THEN("A snapshot is due only on a move or after the time delta") {
        VALIDATE(not database.isSnapshotDue(Particle, Position, 0.0));
        VALIDATE(database.isSnapshotDue(Particle, MovedPosition, 0.0));
        VALIDATE(not database.isSnapshotDue(Particle, Position, 0.5));
        VALIDATE(database.isSnapshotDue(Particle, MovedPosition, 0.5));
        VALIDATE(database.isSnapshotDue(Particle, Position, 1.0));
      }

      AND_WHEN("The database adds snapshots of the particle at its position at the times one half and one") {
        database.addParticleSnapshot(Particle, 0.5, Position);
        database.addParticleSnapshot(Particle, 1.0, Position);
        const int numberOfLines = static_cast<int>(readNonEmptyLines(fileName).size());

        THEN("The file contains the header and the snapshots of the times zero and one") {
          VALIDATE_EQUALS(numberOfLines, 3, fileName);
        }
      }
    }
    std::filesystem::remove(fileName);
  }
}

UNIT_TEST(
  "Under the snapshot rule for every later time stamp a snapshot of a particle at rest is due within the time delta"
) {
  GIVEN("A database with the time delta one and a snapshot of a particle at rest at the time zero") {
    static constexpr std::pair<int, int>                   Particle(3, 0);
    static constexpr tarch::la::Vector<DIMENSIONS, double> Position(0.5);
    const std::string baseName = getTestFileBaseName("TrajectoryDatabaseTestLater");
    const std::string fileName = getOutputFileName(baseName);
    std::filesystem::remove(fileName);
    exahype2::particles::TrajectoryDatabase database(1e-8, 1.0);
    database.setOutputFileName(baseName);
    database.addParticleSnapshot(Particle, 0.0, Position);
    const bool isDueWithinTheDelta = database.isSnapshotDue(Particle, Position, 0.5);

    WHEN("The database switches to the snapshot rule for every later time stamp") {
      database.setSnapshotRule(tarch::database::SnapshotRule::EveryLaterTimeStamp);
      const bool isDueAtALaterTime    = database.isSnapshotDue(Particle, Position, 0.5);
      const bool isDueAtTheStoredTime = database.isSnapshotDue(Particle, Position, 0.0);

      THEN("A snapshot is due at the later time within the time delta but not at the stored time") {
        VALIDATE(not isDueWithinTheDelta);
        VALIDATE(isDueAtALaterTime);
        VALIDATE(not isDueAtTheStoredTime);
      }

      AND_WHEN("The database adds the snapshot of the time one half") {
        database.addParticleSnapshot(Particle, 0.5, Position);
        const bool isDueAtTheAddedTime = database.isSnapshotDue(Particle, Position, 0.5);
        const int  numberOfLines       = static_cast<int>(readNonEmptyLines(fileName).size());

        THEN("A snapshot is not due at that time and the file contains the header and both snapshots") {
          VALIDATE(not isDueAtTheAddedTime);
          VALIDATE_EQUALS(numberOfLines, 3, fileName);
        }
      }
    }
    std::filesystem::remove(fileName);
  }
}
