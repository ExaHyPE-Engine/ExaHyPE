// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "DevicePropertiesCache.h"

#if defined(PEANO_WITH_GPU_BACKEND_CUDA)

#include "tarch/Assertions.h"
#include "tarch/accelerator/cuda/ErrorCheck.h"

cudaDeviceProp&
tarch::accelerator::cuda::DevicePropertiesCache::getProperties() {
  static DevicePropertiesCache instance;

  int deviceId = -1;
  CHECK_CUDA_ERROR(cudaGetDevice(&deviceId));
  ASSERTION(deviceId >= 0);

  const std::scoped_lock lock(instance._mutex);
  const auto [entry, inserted] = instance._propertiesOfDevice.try_emplace(deviceId);
  if (inserted) {
    CHECK_CUDA_ERROR(cudaGetDeviceProperties(&entry->second, deviceId));
  }
  return entry->second;
}

#endif
