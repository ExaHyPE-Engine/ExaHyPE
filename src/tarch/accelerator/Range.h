// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/accelerator/CompileTarget.h"

namespace tarch::accelerator {
  struct Range {
    int n;

    GPU_CALLABLE_METHOD constexpr explicit Range(int size) :
      n(size) {}
  };

  template <int D>
  struct RangeMD {
    static_assert(D == 2 or D == 3, "Expected a multidimensional parallel loop in 2D or 3D");
    int n[D];

    GPU_CALLABLE_METHOD constexpr RangeMD(int nx, int ny) :
      n{nx, ny} {
      static_assert(D == 2, "Expected a 2D parallel loop for two extents");
    }

    GPU_CALLABLE_METHOD constexpr RangeMD(int nx, int ny, int nz) :
      n{nx, ny, nz} {
      static_assert(D == 3, "Expected a 3D parallel loop for three extents");
    }
  };

  struct TeamRange {
    static constexpr int BackendDefault = -1;

    int n;
    int threads;
    int scratchBytes;

    GPU_CALLABLE_METHOD constexpr explicit TeamRange(int size) :
      n(size),
      threads(BackendDefault),
      scratchBytes(BackendDefault) {}

    GPU_CALLABLE_METHOD constexpr TeamRange(int size, int threadsPerTeam, int bytesOfTeamScratch) :
      n(size),
      threads(threadsPerTeam),
      scratchBytes(bytesOfTeamScratch) {}
  };
} // namespace tarch::accelerator
