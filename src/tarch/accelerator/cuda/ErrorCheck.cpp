// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#include "ErrorCheck.h"

#if defined(EXAHYPE_WITH_GPU_BACKEND_CUDA)

#include "tarch/Termination.h"

void
tarch::accelerator::cuda::checkError(
  const cudaError_t code,
  const char* const expr,
  const char* const file,
  const int         line
) {
  if (code != cudaSuccess) {
    cudaDeviceSynchronize();
    cudaDeviceReset();
    std::ostringstream message;
    message << "The CUDA call " << expr << " in " << file << "(" << line << ") failed: " << cudaGetErrorString(code);
    tarch::terminateWithError(message.str());
  }
}

#endif
