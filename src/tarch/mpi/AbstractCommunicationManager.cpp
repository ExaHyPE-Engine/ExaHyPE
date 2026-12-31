// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "AbstractCommunicationManager.h"

#include "tarch/Assertions.h"
#include "tarch/mpi/Rank.h"
#include "tarch/mpi/SerialCommunicationManager.h"
#include "tarch/mpi/ThreadedCommunicationManager.h"

bool tarch::mpi::AbstractCommunicationManager::_dedicatedThreadIsUsed = false;

tarch::mpi::AbstractCommunicationManager&
tarch::mpi::AbstractCommunicationManager::getInstance() {
  static tarch::mpi::SerialCommunicationManager   serialManager;
  static tarch::mpi::ThreadedCommunicationManager threadedManager;
  if (usesDedicatedThread()) {
    return threadedManager;
  }
  return serialManager;
}

void
tarch::mpi::AbstractCommunicationManager::configure(const bool communicationThreadEnabled) {
  _dedicatedThreadIsUsed = communicationThreadEnabled and tarch::mpi::Rank::getInstance().getNumberOfRanks() > 1;
}

bool
tarch::mpi::AbstractCommunicationManager::usesDedicatedThread() {
  return _dedicatedThreadIsUsed;
}

/**
 * Requires a call before the start, because the polling thread reads the list without a lock.
 */
void
tarch::mpi::AbstractCommunicationManager::registerPoller(Poller poller) {
  ASSERTION(static_cast<bool>(poller));
  _pollers.push_back(std::move(poller));
}

bool
tarch::mpi::AbstractCommunicationManager::runPollersOnce() {
  bool allPollersIdle = true;
  for (auto& poller : _pollers) {
    allPollersIdle = poller() and allPollersIdle;
  }
  return allPollersIdle;
}
