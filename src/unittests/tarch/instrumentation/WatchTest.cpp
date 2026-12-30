// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "tarch/instrumentation/Watch.h"

#include "tarch/testing/UnitTest.h"

UNIT_TEST("The wall-clock time of a stopped watch covers every sleep between its start and its stop") {
  GIVEN("A watch that starts and a sleep time") {
    constexpr double              SleepTime = 0.02;
    tarch::instrumentation::Watch watch;
    watch.start();

    WHEN("The watch stops after one sleep and stops again after a second sleep") {
      std::this_thread::sleep_for(std::chrono::duration<double>(SleepTime));
      watch.stop();
      const double firstWallClockTime = watch.getWallClockTime();
      std::this_thread::sleep_for(std::chrono::duration<double>(SleepTime));
      watch.stop();
      const double secondWallClockTime = watch.getWallClockTime();

      THEN("The first wall-clock time covers one sleep and the second covers both") {
        VALIDATE(firstWallClockTime >= SleepTime, firstWallClockTime);
        VALIDATE(secondWallClockTime >= firstWallClockTime + SleepTime, firstWallClockTime, secondWallClockTime);
      }
    }
  }
}

UNIT_TEST("A watch reports a wall-clock time of zero until it starts and stops") {
  GIVEN("A watch") {
    tarch::instrumentation::Watch watch;

    THEN("The wall-clock time is zero") { VALIDATE_EQUALS(watch.getWallClockTime(), 0.0); }

    WHEN("The watch starts and stops") {
      watch.start();
      watch.stop();

      THEN("The wall-clock time is not negative") { VALIDATE(watch.getWallClockTime() >= 0.0); }
    }
  }
}
