// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "GridPhaseTimes.h"

#include "tarch/Assertions.h"
#include "tarch/Termination.h"
#include "tarch/tasking/Runtime.h"

static_assert(static_cast<int>(peano4::GridPhase::Other) + 1 == peano4::NumberOfGridPhases);

peano4::GridPhaseTimes peano4::GridPhaseTimes::_singleton;

std::string
peano4::toString(const GridPhase phase) {
  switch (phase) {
  case GridPhase::RefinementRequests:
    return "Refinement Requests";
  case GridPhase::RefinementPlan:
    return "Refinement Plan";
  case GridPhase::LoadBalancing:
    return "Load Balancing";
  case GridPhase::TreeConstruction:
    return "Tree Construction";
  case GridPhase::CellCollection:
    return "Cell Collection";
  case GridPhase::SlotAssignment:
    return "Slot Assignment";
  case GridPhase::FaceDerivation:
    return "Face Derivation";
  case GridPhase::ListOrdering:
    return "List Ordering";
  case GridPhase::CurveNumbering:
    return "Curve Numbering";
  case GridPhase::DeviceUpload:
    return "Device Upload";
  case GridPhase::SlotMoves:
    return "Slot Moves";
  case GridPhase::Statistics:
    return "Statistics";
  case GridPhase::DataMoves:
    return "Data Moves";
  case GridPhase::HaloTables:
    return "Halo Tables";
  case GridPhase::DerivedData:
    return "Derived Data";
  case GridPhase::Other:
    return "Other";
  }
  tarch::terminateWithError("Every grid phase needs a title in the reports.");
}

peano4::GridPhaseTimes&
peano4::GridPhaseTimes::getInstance() {
  return _singleton;
}

peano4::GridPhaseTimes::Durations
peano4::GridPhaseTimes::getDurations() {
  static_cast<void>(enter(_phase));
  return _durations;
}

peano4::GridPhaseTimes::ScopeCounts
peano4::GridPhaseTimes::getScopeCounts() const {
  return _scopeCounts;
}

peano4::GridPhase
peano4::GridPhaseTimes::enter(const GridPhase phase) {
  ASSERTION(tarch::tasking::Runtime::getInstance().getThreadNumber() == 0, static_cast<int>(phase));
  const auto now = std::chrono::steady_clock::now();
  _durations[static_cast<std::size_t>(_phase)] += now - _since;
  _since = now;
  return std::exchange(_phase, phase);
}

peano4::GridPhaseTimes::ScopedPhase::ScopedPhase(const GridPhase phase) :
  _enclosingPhase(peano4::GridPhaseTimes::getInstance().enter(phase)) {
  peano4::GridPhaseTimes::getInstance()._scopeCounts[static_cast<std::size_t>(phase)]++;
}

peano4::GridPhaseTimes::ScopedPhase::~ScopedPhase() {
  static_cast<void>(peano4::GridPhaseTimes::getInstance().enter(_enclosingPhase));
}
