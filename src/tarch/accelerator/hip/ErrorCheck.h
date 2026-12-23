// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#if defined(PEANO_WITH_GPU_BACKEND_HIP)

#include <hip/hip_runtime.h>

/**
 * @namespace tarch::accelerator::hip
 *
 * Contains the error check of the HIP calls.
 */
namespace tarch::accelerator::hip {
  void checkError(hipError_t code, const char* expr, const char* file, int line);
} // namespace tarch::accelerator::hip

#define CHECK_HIP_ERROR(ans) \
  do { \
    tarch::accelerator::hip::checkError((ans), #ans, __FILE__, __LINE__); \
  } while (0)

#endif // defined(PEANO_WITH_GPU_BACKEND_HIP)
