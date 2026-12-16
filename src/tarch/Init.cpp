// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "Init.h"

#include "tarch/Termination.h"
#include "tarch/accelerator/Device.h"
#include "tarch/accelerator/MemoryBlocks.h"
#include "tarch/accelerator/accelerator.h"
#include "tarch/instrumentation/Log.h"
#include "tarch/mpi/AbstractCommunicationManager.h"
#include "tarch/mpi/Diagnostics.h"
#include "tarch/mpi/Rank.h"
#include "tarch/tasking/Runtime.h"

#ifdef PEANO_WITH_HDF5
#include <hdf5.h>
#endif

void
tarch::init(int* argc, char*** argv, const InitConfiguration& configuration) {
  tarch::installTerminateHandler();
  if (tarch::mpi::Rank::getInstance().init(argc, argv)) {
    tarch::mpi::Diagnostics::getInstance().setTimeoutWarning(configuration.mpiTimeoutWarning);
    tarch::mpi::Diagnostics::getInstance().setDeadlockTimeout(configuration.mpiDeadlockTimeout);
    tarch::mpi::Diagnostics::getInstance().setRequestTracking(configuration.mpiRequestTrackingEnabled);
  } else {
    tarch::terminateWithError("The MPI library cannot start.");
  }

  // The communication thread reserves one core before the task runtime sizes its team.
  tarch::mpi::AbstractCommunicationManager::configure(configuration.communicationThreadEnabled);

  if (not tarch::tasking::Runtime::getInstance().init()) {
    tarch::terminateWithError("The task runtime cannot start.");
  }

  if (not tarch::accelerator::Device::getInstance().init()) {
    tarch::terminateWithError("The accelerator runtime cannot start.");
  }
  // The ranks of a node take its devices in turn. Every later buffer allocates on the device that
  // is current.
  const int numberOfDevices = tarch::accelerator::Device::getInstance().getNumberOfDevices();
  if (numberOfDevices > 0) {
    tarch::accelerator::setCurrentDevice(tarch::mpi::Rank::getInstance().getRankOnNode() % numberOfDevices);
  }

#ifdef PEANO_WITH_HDF5
  // HDF5 detects its floating-point types at its first call. The detection fails on Windows while a trap is armed.
  if (H5open() < 0) {
    tarch::terminateWithError("The HDF5 library cannot start.");
  }
#endif
}

void
tarch::shutdown() {
  tarch::accelerator::Device::getInstance().shutdown();
#if PEANO_DEBUG
  tarch::accelerator::MemoryBlocks::getInstance().checkForMemoryLeaks();
  tarch::accelerator::MemoryBlocks::getInstance().clear();
#endif
  tarch::tasking::Runtime::getInstance().shutdown();
  tarch::instrumentation::Log::close();
  tarch::mpi::Rank::getInstance().shutdown();
}
