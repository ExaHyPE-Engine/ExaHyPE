// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "peano4/Init.h"
#include "tarch/FloatingPointExceptions.h"
#include "tarch/Init.h"
#include "tarch/NonCriticalAssertions.h"
#include "tarch/instrumentation/Error.h"
#include "tarch/instrumentation/Log.h"
#include "tarch/la/Vector.h"
#include "tarch/tasking/Runtime.h"
#include "tarch/testing/UnitTest.h"

int
main(int argc, char** argv) {
  static constexpr tarch::la::Vector<DIMENSIONS, double> DomainOffset(0.0);
  static constexpr tarch::la::Vector<DIMENSIONS, double> DomainSize(1.0);

  tarch::init(&argc, &argv, {0.0, 0.0, false, false});
  tarch::instrumentation::Log::setInfoOutputEnabled(false);
  tarch::instrumentation::Log::setWarningOutputEnabled(false);

  // Keeps the trap of this thread in an optional, so it ends before the MPI finalisation at shutdown can trigger
  // a floating-point exception.
  std::optional<tarch::FloatingPointExceptions::ScopedTrap> testProcessTrap(std::in_place, __FILE__, __LINE__);
  peano4::init(DomainOffset, DomainSize);

  int returnCode = EXIT_SUCCESS;

#pragma omp parallel
  {
    const tarch::FloatingPointExceptions::ScopedTrap threadTrap(__FILE__, __LINE__);
#pragma omp barrier
    if (tarch::tasking::Runtime::getInstance().getThreadNumber() == 0) {
      returnCode = tarch::testing::runTests(argc, argv);
      if (tarch::hasNonCriticalAssertionBeenViolated()) {
        LOG_ERROR("Cannot count the unit tests as passed because a non-critical assertion failed");
        returnCode = EXIT_FAILURE;
      }
    }
#pragma omp barrier
  }

  peano4::shutdown();
  testProcessTrap.reset();
  tarch::shutdown();
  return returnCode;
}
