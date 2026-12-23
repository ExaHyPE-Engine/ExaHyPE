// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "exahype/particles/ParticleSet.h"
#include "exahype/particles/TrajectoryDatabase.h"
#include "tarch/CompilerSpecificSettings.h"

namespace exahype::particles {
  template <int NumberOfData>
  [[nodiscard]] INLINE_METHOD bool isSnapshotDue(
    exahype::particles::ParticleSet<NumberOfData>& particles,
    double                                          timeStamp,
    double                                          initialRecordTime,
    double                                          lastRecordTime,
    exahype::particles::TrajectoryDatabase&        database
  );

  template <int NumberOfData>
  [[nodiscard]] INLINE_METHOD bool isSnapshotDueOnSomeRank(
    exahype::particles::ParticleSet<NumberOfData>& particles,
    double                                          timeStamp,
    double                                          initialRecordTime,
    double                                          lastRecordTime,
    exahype::particles::TrajectoryDatabase&        database
  );

  template <int NumberOfData>
  INLINE_METHOD void recordSnapshots(
    exahype::particles::ParticleSet<NumberOfData>& particles,
    double                                          timeStamp,
    double                                          initialRecordTime,
    double                                          lastRecordTime,
    exahype::particles::TrajectoryDatabase&        database
  );
} // namespace exahype::particles

#include "exahype/particles/TrajectoryRecording.cpph"
