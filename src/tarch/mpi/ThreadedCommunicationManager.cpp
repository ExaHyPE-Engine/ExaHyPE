// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "ThreadedCommunicationManager.h"

void
tarch::mpi::ThreadedCommunicationManager::start() {
  _pollingThread.start();
  _threadIsRunning = true;
}

void
tarch::mpi::ThreadedCommunicationManager::stop() {
  _pollingThread.stop();
  _threadIsRunning = false;
}

void
tarch::mpi::ThreadedCommunicationManager::progress() {}

void
tarch::mpi::ThreadedCommunicationManager::finishPendingWork() {
  if (not _threadIsRunning) {
    while (not runPollersOnce()) {
    }
    return;
  }

  // Waits for two passes, because the first one may have started before this call.
  const auto numberOfPassesOnEntry = _numberOfCompletedPasses.load(std::memory_order_acquire);
  while (_numberOfCompletedPasses.load(std::memory_order_acquire) < numberOfPassesOnEntry + 2
         or not _allPollersIdle.load(std::memory_order_relaxed)) {
  }
}
