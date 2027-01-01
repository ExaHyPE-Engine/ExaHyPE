// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "NonCriticalAssertions.h"

#include "tarch/Assertions.h"
#include "tarch/instrumentation/Debug.h"
#include "tarch/instrumentation/Error.h"
#include "tarch/mpi/Rank.h"

namespace {
  std::atomic<int> nonCriticalAssertionRank{-1};
} // namespace

void
tarch::triggerNonCriticalAssertion(const std::string& requirement, const std::string& values) {
  ASSERTION(not requirement.empty());
  int expected = -1;
  if (not nonCriticalAssertionRank.compare_exchange_strong(expected, tarch::mpi::Rank::getInstance().getRank())) {
    LOG_DEBUG(requirement);
    LOG_DEBUG("Ignored this non-critical assertion because an earlier one already stops the run");
    return;
  }

  LOG_ERROR(requirement);
  LOG_ERROR(values);
}

bool
tarch::hasNonCriticalAssertionBeenViolated() {
  return nonCriticalAssertionRank.load() >= 0;
}

int
tarch::getNonCriticalAssertionRank() {
  return nonCriticalAssertionRank.load();
}

void
tarch::adoptNonCriticalAssertionRank(const int rank) {
  int expected = -1;
  nonCriticalAssertionRank.compare_exchange_strong(expected, rank);
}

/**
 * Clears the non-critical assertion on this rank alone, so every rank has to call this function.
 */
void
tarch::resetNonCriticalAssertion() {
  nonCriticalAssertionRank.store(-1);
}
