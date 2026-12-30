// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "Scratch.h"

#include "tarch/Assertions.h"
#include "tarch/accelerator/Device.h"

#include <omp.h>

int
tarch::accelerator::getNumberOfScratchChunks(const int numberOfWorkItems) {
#if defined(PEANO_WITH_GPU_BACKEND)
  return numberOfWorkItems;
#else
  return std::max(1, omp_in_parallel() ? omp_get_num_threads() : omp_get_max_threads());
#endif
}

int
tarch::accelerator::getNumberOfPersistentTeams(const int numberOfWorkItems, const int threadsPerTeam) {
  ASSERTION(numberOfWorkItems >= 0, numberOfWorkItems);
  ASSERTION(threadsPerTeam > 0, threadsPerTeam);
#if defined(PEANO_WITH_GPU_BACKEND)
  const int numberOfConcurrentTeams =
    tarch::accelerator::Device::getInstance().getNumberOfConcurrentThreads() / threadsPerTeam;
  return std::max(1, std::min(numberOfWorkItems, numberOfConcurrentTeams));
#else
  return std::max(1, numberOfWorkItems);
#endif
}
