// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "SerialCommunicationManager.h"

#include "tarch/mpi/Request.h"

void
tarch::mpi::SerialCommunicationManager::start() {}

void
tarch::mpi::SerialCommunicationManager::stop() {}

/**
 * Runs one pass over the registered pollers on the calling thread.
 */
void
tarch::mpi::SerialCommunicationManager::progress() {
  runPollersOnce();
}

/**
 * Polls until every poller is idle. A caller re-arms its pollers only after the call returns.
 */
void
tarch::mpi::SerialCommunicationManager::finishPendingWork() {
  tarch::mpi::waitUntil([this]() { return runPollersOnce(); });
}
