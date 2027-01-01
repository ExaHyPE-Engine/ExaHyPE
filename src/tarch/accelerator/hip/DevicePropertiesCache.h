// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#if defined(PEANO_WITH_GPU_BACKEND_HIP)

#include <hip/hip_runtime.h>

namespace tarch::accelerator::hip {
  class DevicePropertiesCache;
} // namespace tarch::accelerator::hip

class tarch::accelerator::hip::DevicePropertiesCache final {
public:
  static hipDeviceProp_t& getProperties();

private:
  std::mutex                     _mutex{};
  std::map<int, hipDeviceProp_t> _propertiesOfDevice{};
};

#endif
