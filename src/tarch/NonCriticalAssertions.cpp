// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "NonCriticalAssertions.h"

#include "tarch/Assertions.h"
#include "tarch/instrumentation/Debug.h"
#include "tarch/instrumentation/Error.h"
#include "tarch/mpi/Rank.h"

namespace {
  std::atomic<int> rankWhichHasSetNonCriticalAssertion{-1};
} // namespace

void
tarch::triggerNonCriticalAssertion(const std::string& requirement, const std::string& values) {
  ASSERTION(not requirement.empty());
  int expected = -1;
  if (not rankWhichHasSetNonCriticalAssertion
            .compare_exchange_strong(expected, tarch::mpi::Rank::getInstance().getRank())) {
    LOG_DEBUG(requirement);
    LOG_DEBUG("Ignored this non-critical assertion because an earlier one already stops the run.");
    return;
  }

  LOG_ERROR(requirement);
  LOG_ERROR(values);
}

bool
tarch::hasNonCriticalAssertionBeenViolated() {
  return rankWhichHasSetNonCriticalAssertion.load() >= 0;
}

int
tarch::getNonCriticalAssertionRank() {
  return rankWhichHasSetNonCriticalAssertion.load();
}

void
tarch::adoptNonCriticalAssertionRank(const int rank) {
  int expected = -1;
  rankWhichHasSetNonCriticalAssertion.compare_exchange_strong(expected, rank);
}

/**
 * Clears the non-critical assertion on this rank alone, so every rank has to call this function.
 */
void
tarch::resetNonCriticalAssertion() {
  rankWhichHasSetNonCriticalAssertion.store(-1);
}
