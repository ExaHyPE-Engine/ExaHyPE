// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#if defined(EXAHYPE_WITH_GPU_BACKEND_HIP)

#include <hip/hip_runtime.h>

namespace tarch::accelerator::hip {
  void checkError(hipError_t code, const char* expr, const char* file, int line);
} // namespace tarch::accelerator::hip

#define CHECK_HIP_ERROR(ans) \
  do { \
    tarch::accelerator::hip::checkError((ans), #ans, __FILE__, __LINE__); \
  } while (0)

#endif // defined(EXAHYPE_WITH_GPU_BACKEND_HIP)
