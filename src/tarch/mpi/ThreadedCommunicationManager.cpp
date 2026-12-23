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

  const auto passesOnEntry = _numberOfCompletedPasses.load(std::memory_order_acquire);
  while (_numberOfCompletedPasses.load(std::memory_order_acquire) < passesOnEntry + 2
         or not _allPollersIdle.load(std::memory_order_relaxed)) {
  }
}
