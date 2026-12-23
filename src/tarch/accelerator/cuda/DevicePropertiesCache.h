// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#if defined(EXAHYPE_WITH_GPU_BACKEND_CUDA)

#include <cuda_runtime.h>

namespace tarch::accelerator::cuda {
  class DevicePropertiesCache;
} // namespace tarch::accelerator::cuda

class tarch::accelerator::cuda::DevicePropertiesCache {
public:
  static cudaDeviceProp& getProperties();

private:
  std::mutex                    _mtx;
  std::map<int, cudaDeviceProp> _devicePropCache;
};

#endif
