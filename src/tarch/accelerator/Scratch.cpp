// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "Scratch.h"

#include "tarch/Assertions.h"
#include "tarch/accelerator/Device.h"

#include <omp.h>

int
tarch::accelerator::getNumberOfScratchChunks(const int workItems) {
#if defined(PEANO_WITH_GPU_BACKEND)
  return workItems;
#else
  return std::max(1, omp_in_parallel() ? omp_get_num_threads() : omp_get_max_threads());
#endif
}

int
tarch::accelerator::getNumberOfPersistentTeams(const int workItems, const int teamThreads) {
  ASSERTION(workItems >= 0, workItems);
  ASSERTION(teamThreads > 0, teamThreads);
#if defined(PEANO_WITH_GPU_BACKEND)
  const int concurrentTeams = tarch::accelerator::Device::getInstance().getNumberOfConcurrentThreads() / teamThreads;
  return std::max(1, std::min(workItems, concurrentTeams));
#else
  return std::max(1, workItems);
#endif
}
