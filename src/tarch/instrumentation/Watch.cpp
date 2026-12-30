// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "Watch.h"

void
tarch::instrumentation::Watch::start() {
  _startTime = std::chrono::steady_clock::now();
}

void
tarch::instrumentation::Watch::stop() {
  _elapsedTime = std::chrono::steady_clock::now() - _startTime;
}

double
tarch::instrumentation::Watch::getWallClockTime() const {
  return std::chrono::duration<double>(_elapsedTime).count();
}
