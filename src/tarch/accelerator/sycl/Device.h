// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#if defined(PEANO_WITH_GPU_BACKEND_SYCL)

#include "tarch/CompilerSpecificSettings.h"

#include <sycl/sycl.hpp>

namespace tarch::accelerator {
  struct SYCLTeam final {
    const ::sycl::nd_item<1>& item;
    unsigned char*            scratch{nullptr};
  };

  using TeamHandle = tarch::accelerator::SYCLTeam;

  inline constexpr int SYCLLocalSize         = 256;
  inline constexpr int ThreadsPerWarp        = 32;
  inline constexpr int DefaultThreadsPerTeam = tarch::accelerator::SYCLLocalSize;
  inline constexpr int TeamScratchBytes      = 16384;

  void* getSYCLQueue(int number);
  INLINE_METHOD constexpr int getTeamScratchWords(int requested);
} // namespace tarch::accelerator

#endif
