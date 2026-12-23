// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "Constants.h"

#include "tarch/Assertions.h"
#include "tarch/accelerator/accelerator.h"

namespace applications::exagrype {
  template <class Shortcuts>
  INLINE_METHOD GPU_CALLABLE_METHOD double maxEigenvalue(const double* NOALIAS Q, int normal);
} // namespace applications::exagrype

#include "applications/exagrype/MaxEigenvalue.cpph"
