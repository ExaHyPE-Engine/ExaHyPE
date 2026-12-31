// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

namespace tarch::instrumentation {
  class Watch;
} // namespace tarch::instrumentation

/**
 * Measures the wall-clock time of an operation.
 */
class tarch::instrumentation::Watch final {
public:
  void start();
  void stop();
  [[nodiscard]] double getWallClockTime() const;

private:
  std::chrono::steady_clock::time_point _startTime{};
  std::chrono::steady_clock::duration   _elapsedTime{};
};
