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
  const auto   platforms           = sycl::platform::get_platforms();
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
    const std::string platformName = platform.get_info<sycl::info::platform::name>();
    for (const auto& device : platform.get_devices()) {
      const std::string deviceName = device.get_info<sycl::info::device::name>();

      if (device.get_info<sycl::info::device::device_type>() != selectedType) {
        LOG_INFO(
          "Skipping the physical device #" << physicalDeviceIndex << " (" << platformName << " / " << deviceName
                                           << ") because its type differs from " << selectedTypeName
        );
        ++physicalDeviceIndex;
        continue;
      }

      LOG_INFO(
        "Initialising the physical device #" << physicalDeviceIndex << " (" << platformName << " / " << deviceName
                                             << ") as logical device #" << logicalDeviceIndex
      );
      syclQueues.insert({logicalDeviceIndex, sycl::queue(device)});
      ++logicalDeviceIndex;
      ++physicalDeviceIndex;
    }
  }

  if (syclQueues.empty()) {
    tarch::terminateWithError(
      "Terminated because the SYCL runtime finds 0 GPU or CPU devices. Install a working driver for a GPU or CPU "
      "device of the SYCL runtime"
    );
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

int
tarch::accelerator::Device::getNumberOfConcurrentThreads() const {
  const sycl::device device        = syclQueues[tarch::accelerator::getCurrentDevice()].get_device();
  const auto         numberOfUnits = static_cast<int>(device.get_info<sycl::info::device::max_compute_units>());
  const auto         itemsPerGroup = static_cast<int>(device.get_info<sycl::info::device::max_work_group_size>());
  return std::max(1, numberOfUnits * itemsPerGroup);
}

/**
 * Returns an empty answer, because SYCL does not report the vendor of the device.
 */
std::optional<bool>
tarch::accelerator::Device::isMPIGPUAware() const {
  return std::nullopt;
}

std::string
tarch::accelerator::Device::getIdOfCurrentDevice() const {
  return {};
}

void*
tarch::accelerator::getSYCLQueue(const int number) {
  ASSERTION(syclQueues.count(number) == 1, number);
  return &syclQueues[number];
}

#endif // defined(PEANO_WITH_GPU_BACKEND_SYCL)
