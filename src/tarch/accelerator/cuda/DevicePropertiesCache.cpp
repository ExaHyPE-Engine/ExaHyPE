// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#include "DevicePropertiesCache.h"

#if defined(EXAHYPE_WITH_GPU_BACKEND_CUDA)

#include "tarch/Assertions.h"
#include "tarch/accelerator/cuda/ErrorCheck.h"

cudaDeviceProp&
tarch::accelerator::cuda::DevicePropertiesCache::getProperties() {
  static DevicePropertiesCache instance;

  int deviceId = -1;
  CHECK_CUDA_ERROR(cudaGetDevice(&deviceId));
  ASSERTION(deviceId >= 0);

  std::lock_guard<std::mutex> guard(instance._mtx);

  if (instance._devicePropCache.find(deviceId) == instance._devicePropCache.end()) {
    instance._devicePropCache[deviceId] = cudaDeviceProp();
    CHECK_CUDA_ERROR(cudaGetDeviceProperties(&instance._devicePropCache[deviceId], deviceId));
  }

  return instance._devicePropCache[deviceId];
}

#endif
