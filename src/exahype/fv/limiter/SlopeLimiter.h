// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"

namespace exahype::fv::limiter {
  template <typename Limiter>
  concept SlopeLimiter = std::is_empty_v<Limiter>;

  struct Zero;
  struct Average;
  struct Minmod;
  struct VanAlbada;
  struct Superbee;
  struct MinmodCentral;
} // namespace exahype::fv::limiter

TARGET_DECLARE
/**
 * Zero slope. The scheme becomes first-order piecewise constant.
 */
struct exahype::fv::limiter::Zero final {
  template <typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD static ComputePrecision limitedDifference(
    ComputePrecision forwardDifference,
    ComputePrecision backwardDifference
  );
};

/**
 * Unlimited central difference. The scheme is not monotone.
 */
struct exahype::fv::limiter::Average final {
  template <typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD static ComputePrecision limitedDifference(
    ComputePrecision forwardDifference,
    ComputePrecision backwardDifference
  );
};

/**
 * Most diffusive second-order limiter.
 */
struct exahype::fv::limiter::Minmod final {
  template <typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD static ComputePrecision limitedDifference(
    ComputePrecision forwardDifference,
    ComputePrecision backwardDifference
  );
};

/**
 * Smooth limiter, less diffusive than Minmod. Opposite-sign differences give a small counter-slope.
 */
struct exahype::fv::limiter::VanAlbada final {
  template <typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD static ComputePrecision limitedDifference(
    ComputePrecision forwardDifference,
    ComputePrecision backwardDifference
  );
};

/**
 * Most compressive second-order limiter. The limiter also steepens smooth profiles.
 */
struct exahype::fv::limiter::Superbee final {
  template <typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD static ComputePrecision limitedDifference(
    ComputePrecision forwardDifference,
    ComputePrecision backwardDifference
  );
};

/**
 * Monotonised central-difference limiter.
 */
struct exahype::fv::limiter::MinmodCentral final {
  template <typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD static ComputePrecision limitedDifference(
    ComputePrecision forwardDifference,
    ComputePrecision backwardDifference
  );
};
TARGET_DECLARE_END

#include "exahype/fv/limiter/SlopeLimiter.cpph"
