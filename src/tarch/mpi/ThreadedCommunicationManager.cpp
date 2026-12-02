// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "ThreadedCommunicationManager.h"

#include "tarch/mpi/Request.h"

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

/**
 * The polling thread runs every poller. This function does nothing.
 */
void
tarch::mpi::ThreadedCommunicationManager::progress() {}

/**
 * Waits until two passes over the pollers have completed idle. A caller re-arms its pollers only
 * after the call returns. The first pass may have begun before the call. After stop(), the pollers run on the calling
 * thread.
 */
void
tarch::mpi::ThreadedCommunicationManager::finishPendingWork() {
  if (not _threadIsRunning) {
    tarch::mpi::waitUntil([this]() { return runPollersOnce(); });
    return;
  }

  const auto passesOnEntry = _numberOfCompletedPasses.load(std::memory_order_acquire);
  tarch::mpi::waitUntil([this, passesOnEntry]() {
    return _numberOfCompletedPasses.load(std::memory_order_acquire) >= passesOnEntry + 2
      and _allPollersIdle.load(std::memory_order_relaxed);
  });
}
