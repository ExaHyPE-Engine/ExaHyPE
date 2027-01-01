// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/database/SnapshotDatabase.h"
#include "tarch/la/Vector.h"

namespace exahype2::particles {
  class TrajectoryDatabase;
} // namespace exahype2::particles

/**
 * Records the trajectories of the particles and writes them into one CSV file per rank.
 */
class exahype2::particles::TrajectoryDatabase final : public tarch::database::SnapshotDatabase {
public:
  TrajectoryDatabase(double positionDelta = 1e-8, double timeDelta = 0.0, bool deltasAreRelative = false);
  TrajectoryDatabase(const TrajectoryDatabase& other)            = delete;
  TrajectoryDatabase(TrajectoryDatabase&& other)                 = delete;
  TrajectoryDatabase& operator=(const TrajectoryDatabase& other) = delete;
  TrajectoryDatabase& operator=(TrajectoryDatabase&& other)      = delete;
  ~TrajectoryDatabase() override;

  void addParticleSnapshot(
    const std::pair<int, int>&                   number,
    double                                       timeStamp,
    const tarch::la::Vector<DIMENSIONS, double>& x
  );

  void addParticleSnapshot(
    const std::pair<int, int>&                   number,
    double                                       timeStamp,
    const tarch::la::Vector<DIMENSIONS, double>& x,
    int                                          valuesPerSnapshot,
    const double*                                data,
    bool                                         dump = true
  );

  [[nodiscard]] bool isSnapshotDue(
    const std::pair<int, int>&                   number,
    const tarch::la::Vector<DIMENSIONS, double>& x,
    double                                       timeStamp
  );

protected:
  std::string getOutputFileName() const override;
  void prepareOutputStream(std::ostream& file) const override;
  void writeHeader(std::ostream& file) const override;
  bool hasUnwrittenSnapshots() const override;
  void writeUnwrittenSnapshots(std::ostream& file) override;
  void clearStorage() override;
  void resetWriteTracking() override;

private:
  static constexpr double DeltaCutoffThreshold = 1e-6;

  double _positionDelta;
  double _maxPositionDelta{0.0};
  bool   _deltasAreRelative;
  int    _rank{-1};
  int    _valuesPerSnapshot{0};

  std::map<std::pair<int, int>, int> _writtenSnapshotsPerParticle{};

  struct Entry final : Snapshot {
    tarch::la::Vector<DIMENSIONS, double> x;

    Entry(const tarch::la::Vector<DIMENSIONS, double>& position, double timeStamp, int valuesPerSnapshot);
  };

  std::map<std::pair<int, int>, std::list<Entry>> _data{};

  void writeRow(std::ostream& file, const std::pair<int, int>& number, const Entry& snapshot) const;

  [[nodiscard]] AddSnapshotAction getAction(
    const std::pair<int, int>&                   number,
    const tarch::la::Vector<DIMENSIONS, double>& x,
    double                                       timeStamp
  ) const;

  AddSnapshotAction prepareSnapshot(
    const std::pair<int, int>&                   number,
    const tarch::la::Vector<DIMENSIONS, double>& x,
    double                                       timeStamp
  );
};
