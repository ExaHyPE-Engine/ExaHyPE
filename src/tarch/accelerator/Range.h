// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/accelerator/CompileTarget.h"

namespace tarch::accelerator {
  struct Range final {
    int n{0};

    GPU_CALLABLE_METHOD constexpr explicit Range(const int size) :
      n(size) {}
  };

  template <int D>
  struct RangeMD final {
    static_assert(D == 2 or D == 3, "Expected a multidimensional parallel loop in 2D or 3D");
    int n[D]{};

    GPU_CALLABLE_METHOD constexpr RangeMD(const int nx, const int ny) :
      n{nx, ny} {
      static_assert(D == 2, "Expected a 2D parallel loop for two extents");
    }

    GPU_CALLABLE_METHOD constexpr RangeMD(const int nx, const int ny, const int nz) :
      n{nx, ny, nz} {
      static_assert(D == 3, "Expected a 3D parallel loop for three extents");
    }
  };

  struct TeamRange final {
    static constexpr int BackendDefault = -1;

    int n{0};
    int threadsPerTeam{BackendDefault};
    int scratchBytes{BackendDefault};

    GPU_CALLABLE_METHOD constexpr explicit TeamRange(const int size) :
      n(size) {}

    GPU_CALLABLE_METHOD constexpr TeamRange(
      const int size,
      const int requestedThreadsPerTeam,
      const int requestedScratchBytes
    ) :
      n(size),
      threadsPerTeam(requestedThreadsPerTeam),
      scratchBytes(requestedScratchBytes) {}
  };
} // namespace tarch::accelerator
