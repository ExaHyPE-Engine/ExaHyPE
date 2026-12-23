// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "Constants.h"

#include "tarch/Assertions.h"
#include "tarch/accelerator/accelerator.h"

namespace applications::exagrype {
  template <class Shortcuts>
  INLINE_METHOD GPU_CALLABLE_METHOD void sourceTerm(const double* NOALIAS Q, double* NOALIAS S);
} // namespace applications::exagrype

#include "applications/exagrype/SourceTerm.cpph"
