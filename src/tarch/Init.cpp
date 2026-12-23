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
tarch::init(int* argc, char*** argv, const tarch::InitConfiguration& configuration) {
  if (tarch::mpi::Rank::getInstance().init(argc, argv)) {
    tarch::mpi::Diagnostics::getInstance().setTimeoutWarning(configuration.mpiTimeoutWarning);
    tarch::mpi::Diagnostics::getInstance().setDeadlockTimeout(configuration.mpiDeadlockTimeout);
    tarch::mpi::Diagnostics::getInstance().setRequestTracking(configuration.mpiRequestTrackingEnabled);
  } else {
    tarch::terminateWithError("Terminated because the MPI library cannot be started");
  }

  // Configures the communication thread first, because it reserves one core before the task runtime sizes its team.
  tarch::mpi::AbstractCommunicationManager::configure(configuration.communicationThreadEnabled);

  if (not tarch::tasking::Runtime::getInstance().init()) {
    tarch::terminateWithError("Terminated because the task runtime cannot be started");
  }

  if (not tarch::accelerator::Device::getInstance().init()) {
    tarch::terminateWithError("Terminated because the accelerator runtime cannot be started");
  }
  // Selects the device here, so the ranks of a node take its devices in turn and every later allocation goes to it.
  const int numberOfDevices = tarch::accelerator::Device::getInstance().getNumberOfDevices();
  if (numberOfDevices > 0) {
    tarch::accelerator::setCurrentDevice(tarch::mpi::Rank::getInstance().getRankOnNode() % numberOfDevices);
  }

#ifdef PEANO_WITH_HDF5
  // Starts HDF5 here because it detects its floating-point types at its first call, and the detection fails on
  // Windows while a trap is armed.
  if (H5open() < 0) {
    tarch::terminateWithError("Terminated because the HDF5 library cannot be started");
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
