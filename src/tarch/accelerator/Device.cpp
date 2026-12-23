// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#include "Device.h"

#include <omp.h>

tarch::accelerator::Device&
tarch::accelerator::Device::getInstance() {
  static Device instance;
  return instance;
}

#if not defined(EXAHYPE_WITH_GPU_BACKEND)

bool
tarch::accelerator::Device::init() {
  return isInitialised();
}

void
tarch::accelerator::Device::shutdown() {}

bool
tarch::accelerator::Device::isInitialised() const {
  return true;
}

int
tarch::accelerator::Device::getNumberOfDevices() const {
  return 0;
}

/**
 * Returns the threads of the host that run a dispatch at once.
 */
int
tarch::accelerator::Device::getNumberOfConcurrentThreads() const {
  return std::max(1, omp_get_max_threads());
}

/**
 * Returns std::nullopt. A build without a GPU backend sends host buffers only.
 */
std::optional<bool>
tarch::accelerator::Device::isMPIGPUAware() const {
  return std::nullopt;
}

/**
 * Returns an empty string. A build without a GPU backend runs on the host only.
 */
std::string
tarch::accelerator::Device::getIdOfCurrentDevice() const {
  return {};
}

#endif // EXAHYPE_WITH_GPU_BACKEND
