// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "tarch/NonCriticalAssertions.h"

#include "tarch/mpi/Rank.h"
#include "tarch/testing/UnitTest.h"

UNIT_TEST("Adopting the rank -1 leaves the non-critical assertion rank at -1 and keeps the violation flag false") {
  GIVEN("The rank -1") {
    constexpr int NoRank = -1;

    WHEN("The test adopts the rank as the non-critical assertion rank") {
      tarch::adoptNonCriticalAssertionRank(NoRank);
      const int  nonCriticalAssertionRank = tarch::getNonCriticalAssertionRank();
      const bool hasBeenViolated          = tarch::hasNonCriticalAssertionBeenViolated();

      THEN("The non-critical assertion rank stays -1 and the violation flag stays false") {
        VALIDATE_EQUALS(nonCriticalAssertionRank, -1);
        VALIDATE(not hasBeenViolated);
      }
    }
  }
}

UNIT_TEST("A reset clears a non-critical assertion and lets this rank adopt the one of another rank") {
  GIVEN("A non-critical assertion that this rank has triggered") {
    const int rank = tarch::mpi::Rank::getInstance().getRank();
    tarch::triggerNonCriticalAssertion(
      "Terminated because a unit test triggers this non-critical assertion on purpose",
      "Received the rank " + std::to_string(rank)
    );
    const int rankBeforeReset = tarch::getNonCriticalAssertionRank();

    WHEN("The test resets the non-critical assertion") {
      tarch::resetNonCriticalAssertion();
      const int  rankAfterReset  = tarch::getNonCriticalAssertionRank();
      const bool hasBeenViolated = tarch::hasNonCriticalAssertionBeenViolated();

      THEN("The non-critical assertion rank changes from this rank to -1 and the violation flag is false") {
        VALIDATE_EQUALS(rankBeforeReset, rank);
        VALIDATE_EQUALS(rankAfterReset, -1);
        VALIDATE(not hasBeenViolated);
      }

      AND_WHEN("The test adopts the non-critical assertion of the next rank") {
        tarch::adoptNonCriticalAssertionRank(rank + 1);
        const int adoptedRank = tarch::getNonCriticalAssertionRank();
        tarch::resetNonCriticalAssertion();

        THEN("The non-critical assertion belongs to the next rank") { VALIDATE_EQUALS(adoptedRank, rank + 1); }
      }
    }
  }
}
