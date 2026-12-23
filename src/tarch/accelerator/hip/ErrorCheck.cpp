// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#include "ErrorCheck.h"

#if defined(EXAHYPE_WITH_GPU_BACKEND_HIP)

#include "tarch/Termination.h"

void
tarch::accelerator::hip::checkError(
  const hipError_t  code,
  const char* const expr,
  const char* const file,
  const int         line
) {
  if (code != hipSuccess) {
    static_cast<void>(hipDeviceSynchronize());
    static_cast<void>(hipDeviceReset());
    std::ostringstream message;
    message << "The HIP call " << expr << " in " << file << "(" << line << ") failed: " << hipGetErrorString(code);
    tarch::terminateWithError(message.str());
  }
}

#endif
