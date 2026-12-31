// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "tarch/accelerator/Device.h"

#if defined(PEANO_WITH_GPU_BACKEND_OMPT)

#include "tarch/Assertions.h"
#include "tarch/Termination.h"
#include "tarch/accelerator/accelerator.h"

#include <omp.h>

namespace {
  int numberOfDevices = 0;
} // namespace

bool
tarch::accelerator::Device::init() {
  numberOfDevices = omp_get_num_devices();
  if (numberOfDevices == 0) {
    tarch::terminateWithError(
      "Terminated because the OpenMP runtime finds 0 GPU devices for this executable. Install a working GPU driver, build for the architecture of the GPU, or set LIBOMPTARGET_DEBUG=1 to see the reason"
    );
  }
  return isInitialised();
}

void
tarch::accelerator::Device::shutdown() {
#pragma omp taskwait
  tarch::accelerator::releaseReductionScratch();
  numberOfDevices = 0;
}

bool
tarch::accelerator::Device::isInitialised() const {
  return numberOfDevices > 0;
}

int
tarch::accelerator::Device::getNumberOfDevices() const {
  return numberOfDevices;
}

int
tarch::accelerator::Device::getNumberOfConcurrentThreads() const {
  const int device         = tarch::accelerator::getCurrentDevice();
  int       numberOfTeams  = 0;
  int       threadsPerTeam = 0;
#pragma omp target teams map(from : numberOfTeams, threadsPerTeam) device(device)
#pragma omp parallel
  {
    if (omp_get_team_num() == 0 and omp_get_thread_num() == 0) {
      numberOfTeams  = omp_get_num_teams();
      threadsPerTeam = omp_get_num_threads();
    }
  }
  return std::max(1, numberOfTeams * threadsPerTeam);
}

/**
 * Returns an empty answer, because OpenMP does not report the vendor of the device.
 */
std::optional<bool>
tarch::accelerator::Device::isMPIGPUAware() const {
  return std::nullopt;
}

std::string
tarch::accelerator::Device::getIdOfCurrentDevice() const {
  return {};
}

#endif // defined(PEANO_WITH_GPU_BACKEND_OMPT)
