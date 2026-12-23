// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#if defined(EXAHYPE_WITH_GPU_BACKEND_HIP)

#include <hip/hip_runtime.h>

namespace tarch::accelerator::hip {
  class DevicePropertiesCache;
} // namespace tarch::accelerator::hip

class tarch::accelerator::hip::DevicePropertiesCache {
public:
  static hipDeviceProp_t& getProperties();

private:
  std::mutex                     _mtx;
  std::map<int, hipDeviceProp_t> _devicePropCache;
};

#endif
