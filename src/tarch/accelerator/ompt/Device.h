// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#if defined(PEANO_WITH_GPU_BACKEND_OMPT)

#include "tarch/accelerator/CompileTarget.h"

// Declares the constants at namespace scope, because a static constexpr member of a class template that only host code
// reads leaves its offloading entry without a device address and so stops the compilation or the loading of the image.
namespace tarch::accelerator {
  TARGET_DECLARE
  constexpr int TeamScratchBytes      = 16384;
  constexpr int OMPTThreadsPerTeam    = 256;
  constexpr int ThreadsPerWarp        = 32;
  constexpr int DefaultThreadsPerTeam = tarch::accelerator::OMPTThreadsPerTeam;

  struct OMPTTeam final {
    unsigned char* scratch{nullptr};
    int*           votes{nullptr};
  };

  using TeamHandle = tarch::accelerator::OMPTTeam;
  TARGET_DECLARE_END
} // namespace tarch::accelerator

#endif
