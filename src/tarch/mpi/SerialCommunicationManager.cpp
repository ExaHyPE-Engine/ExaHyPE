// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "SerialCommunicationManager.h"

void
tarch::mpi::SerialCommunicationManager::start() {}

void
tarch::mpi::SerialCommunicationManager::stop() {}

void
tarch::mpi::SerialCommunicationManager::progress() {
  runPollersOnce();
}

void
tarch::mpi::SerialCommunicationManager::finishPendingWork() {
  while (not runPollersOnce()) {
  }
}
