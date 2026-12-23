// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/accelerator/CompileTarget.h"

TARGET_DECLARE
namespace exahype::dg::ader {
  /**
   * NonlinearPredictor::predict() returns this value when the Picard iteration reaches its sweep
   * limit before the tolerance.
   */
  constexpr int UnconvergedPicardIteration = -2;

  /**
   * NonlinearPredictor::predict() returns this value when an iterate is not finite or leaves the
   * divergence bound.
   */
  constexpr int DivergedPicardIteration = -1;
} // namespace exahype::dg::ader
TARGET_DECLARE_END
