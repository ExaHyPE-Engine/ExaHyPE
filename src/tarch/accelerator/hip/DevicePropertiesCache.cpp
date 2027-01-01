// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "DevicePropertiesCache.h"

#if defined(PEANO_WITH_GPU_BACKEND_HIP)

#include "tarch/Assertions.h"
#include "tarch/accelerator/hip/ErrorCheck.h"

hipDeviceProp_t&
tarch::accelerator::hip::DevicePropertiesCache::getProperties() {
  static DevicePropertiesCache instance;

  int deviceId = -1;
  CHECK_HIP_ERROR(hipGetDevice(&deviceId));
  ASSERTION(deviceId >= 0);

  const std::scoped_lock lock(instance._mutex);
  const auto [entry, inserted] = instance._propertiesOfDevice.try_emplace(deviceId);
  if (inserted) {
    CHECK_HIP_ERROR(hipGetDeviceProperties(&entry->second, deviceId));
  }
  return entry->second;
}

#endif
