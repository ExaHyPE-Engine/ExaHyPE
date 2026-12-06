// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "peano4/GridPhaseTimes.h"

#include "tarch/testing/UnitTest.h"

namespace {
  using Clock = std::chrono::steady_clock;

  Clock::duration getGrowthOf(
    const peano4::GridPhaseTimes::Durations& before,
    const peano4::GridPhaseTimes::Durations& after,
    const peano4::GridPhase                  phase
  ) {
    const auto index = static_cast<std::size_t>(phase);
    return after[index] - before[index];
  }
} // namespace

UNIT_TEST("A scoped phase receives the time of its scope and the phase around it receives the time around it") {
  GIVEN("The durations of the phases before the scopes and a sleep time") {
    constexpr auto SleepTime      = std::chrono::milliseconds(10);
    auto&          gridPhaseTimes = peano4::GridPhaseTimes::getInstance();
    const auto     before         = gridPhaseTimes.getDurations();

    WHEN("A tree construction sleeps, a face derivation inside it sleeps and the tree construction sleeps again") {
      {
        const peano4::GridPhaseTimes::ScopedPhase tree(peano4::GridPhase::TreeConstruction);
        std::this_thread::sleep_for(SleepTime);
        {
          const peano4::GridPhaseTimes::ScopedPhase faces(peano4::GridPhase::FaceDerivation);
          std::this_thread::sleep_for(SleepTime);
        }
        std::this_thread::sleep_for(SleepTime);
      }
      const auto after = gridPhaseTimes.getDurations();

      THEN("The tree construction grows by two sleeps or more, the face derivation by one or more and the rest stays") {
        const auto tree  = getGrowthOf(before, after, peano4::GridPhase::TreeConstruction);
        const auto faces = getGrowthOf(before, after, peano4::GridPhase::FaceDerivation);
        VALIDATE(tree >= 2 * SleepTime, tree.count());
        VALIDATE(faces >= SleepTime, faces.count());
        for (int phase = 0; phase < peano4::NumberOfGridPhases; phase++) {
          const auto gridPhase = static_cast<peano4::GridPhase>(phase);
          const bool slept =
            gridPhase == peano4::GridPhase::TreeConstruction or gridPhase == peano4::GridPhase::FaceDerivation;
          if (not slept and gridPhase != peano4::GridPhase::Other) {
            VALIDATE(getGrowthOf(before, after, gridPhase) == Clock::duration::zero(), phase);
          }
        }
      }
    }
  }
}

UNIT_TEST("A phase counts one scope per scope object and keeps its count when a scope inside it ends") {
  GIVEN("The scope counts of the phases") {
    auto&      gridPhaseTimes = peano4::GridPhaseTimes::getInstance();
    const auto before         = gridPhaseTimes.getScopeCounts();

    WHEN("A tree construction runs with a face derivation inside it and the test reads the durations") {
      {
        const peano4::GridPhaseTimes::ScopedPhase tree(peano4::GridPhase::TreeConstruction);
        const peano4::GridPhaseTimes::ScopedPhase faces(peano4::GridPhase::FaceDerivation);
      }
      static_cast<void>(gridPhaseTimes.getDurations());
      const auto after = gridPhaseTimes.getScopeCounts();

      THEN("The tree construction and the face derivation count one scope each and the rest keeps its count") {
        auto expectedCounts = before;
        expectedCounts[static_cast<std::size_t>(peano4::GridPhase::TreeConstruction)]++;
        expectedCounts[static_cast<std::size_t>(peano4::GridPhase::FaceDerivation)]++;
        VALIDATE(after == expectedCounts);
      }
    }
  }
}

UNIT_TEST("The durations of all phases add up to the wall clock between two readings") {
  GIVEN("A clock reading before and after the first reading of the durations") {
    auto&      gridPhaseTimes = peano4::GridPhaseTimes::getInstance();
    const auto outerStart     = Clock::now();
    const auto before         = gridPhaseTimes.getDurations();
    const auto innerStart     = Clock::now();

    WHEN("A slots phase sleeps and clock readings frame the second reading of the durations") {
      {
        const peano4::GridPhaseTimes::ScopedPhase slots(peano4::GridPhase::SlotAssignment);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
      }
      const auto innerEnd = Clock::now();
      const auto after    = gridPhaseTimes.getDurations();
      const auto outerEnd = Clock::now();

      THEN("The sum of the growth of all phases lies between the inner and the outer clock readings") {
        auto growth = Clock::duration::zero();
        for (std::size_t phase = 0; phase < after.size(); phase++) {
          growth += after[phase] - before[phase];
        }
        VALIDATE(growth >= innerEnd - innerStart, growth.count());
        VALIDATE(growth <= outerEnd - outerStart, growth.count());
      }
    }
  }
}

UNIT_TEST("Every grid phase has its own title") {
  GIVEN("The titles of all grid phases") {
    std::set<std::string> titles;
    for (int phase = 0; phase < peano4::NumberOfGridPhases; phase++) {
      titles.insert(peano4::toString(static_cast<peano4::GridPhase>(phase)));
    }

    THEN("The titles differ from each other and from the empty text") {
      VALIDATE_EQUALS(titles.size(), static_cast<std::size_t>(peano4::NumberOfGridPhases));
      VALIDATE(not titles.contains(""));
    }
  }
}
