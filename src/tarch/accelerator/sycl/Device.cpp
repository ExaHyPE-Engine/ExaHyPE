// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "Device.h"

#if defined(PEANO_WITH_GPU_BACKEND_SYCL)

#include "tarch/Assertions.h"
#include "tarch/Termination.h"
#include "tarch/accelerator/Device.h"
#include "tarch/accelerator/accelerator.h"
#include "tarch/instrumentation/Info.h"

#include <sycl/sycl.hpp>

namespace {
  std::map<int, sycl::queue> syclQueues;
} // namespace

bool
tarch::accelerator::Device::init() {
  auto         platforms           = sycl::platform::get_platforms();
  unsigned int physicalDeviceIndex = 0;
  unsigned int logicalDeviceIndex  = 0;

  syclQueues.clear();

  auto selectedType = sycl::info::device_type::cpu;
  for (const auto& platform : platforms) {
    if (not platform.get_devices(sycl::info::device_type::gpu).empty()) {
      selectedType = sycl::info::device_type::gpu;
    }
  }
  const std::string selectedTypeName = selectedType == sycl::info::device_type::gpu ? "GPU" : "CPU";

  for (const auto& platform : platforms) {
    std::string platformName = platform.get_info<sycl::info::platform::name>();
    for (const auto& device : platform.get_devices()) {
      std::string deviceName = device.get_info<sycl::info::device::name>();

      if (device.get_info<sycl::info::device::device_type>() != selectedType) {
        LOG_INFO(
          "Skipping physical device #" + std::to_string(physicalDeviceIndex) + " (" + platformName + " / " + deviceName
          + ") because it is not a " + selectedTypeName
        );
        ++physicalDeviceIndex;
        continue;
      }

      LOG_INFO(
        "Initialising physical device #" + std::to_string(physicalDeviceIndex) + " (" + platformName + " / "
        + deviceName + ") as logical device #" + std::to_string(logicalDeviceIndex)
      );
      syclQueues.insert({logicalDeviceIndex, sycl::queue(device)});
      ++logicalDeviceIndex;
      ++physicalDeviceIndex;
    }
  }

  if (syclQueues.empty()) {
    tarch::terminateWithError("The SYCL runtime needs a GPU or CPU device with a working driver.");
  }

  return isInitialised();
}

void
tarch::accelerator::Device::shutdown() {
  for (auto& queue : syclQueues) {
    queue.second.wait();
  }
  tarch::accelerator::releaseReductionScratch();
  syclQueues.clear();
}

bool
tarch::accelerator::Device::isInitialised() const {
  return not syclQueues.empty();
}

int
tarch::accelerator::Device::getNumberOfDevices() const {
  return static_cast<int>(syclQueues.size());
}

/**
 * Returns the work items the current device runs at once. These are its compute units times the
 * largest work group of one compute unit.
 */
int
tarch::accelerator::Device::getNumberOfConcurrentThreads() const {
  const sycl::device device = syclQueues[tarch::accelerator::getCurrentDevice()].get_device();
  const auto         units  = static_cast<int>(device.get_info<sycl::info::device::max_compute_units>());
  const auto         items  = static_cast<int>(device.get_info<sycl::info::device::max_work_group_size>());
  return std::max(1, units * items);
}

/**
 * Returns std::nullopt. The MPI query is vendor-specific and SYCL does not report the vendor of the
 * device.
 */
std::optional<bool>
tarch::accelerator::Device::isMPIGPUAware() const {
  return std::nullopt;
}

std::optional<bool>
tarch::accelerator::Device::canAccessPeers() const {
#if defined(SYCL_EXT_ONEAPI_PEER_ACCESS)
  if (syclQueues.size() <= 1) {
    return std::nullopt;
  }
  const int          currentIndex  = tarch::accelerator::getCurrentDevice();
  const sycl::device currentDevice = syclQueues[currentIndex].get_device();
  for (const auto& [peerIndex, queue] : syclQueues) {
    if (peerIndex == currentIndex) {
      continue;
    }
    if (not currentDevice.ext_oneapi_can_access_peer(queue.get_device())) {
      return false;
    }
  }
  return true;
#else
  return std::nullopt;
#endif
}

/**
 * Returns an empty string. SYCL does not report the physical address of a device.
 */
std::string
tarch::accelerator::Device::getIdOfCurrentDevice() const {
  return {};
}

/**
 * Returns the queue of a logical device number. The logical number counts the devices of the
 * selected type only and differs from the physical device number.
 */
void*
tarch::accelerator::getSYCLQueue(int number) {
  ASSERTION(syclQueues.count(number) == 1, number);
  return &syclQueues[number];
}

#endif // defined(PEANO_WITH_GPU_BACKEND_SYCL)
