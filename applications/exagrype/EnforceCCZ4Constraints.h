// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/Assertions.h"
#include "tarch/accelerator/accelerator.h"

namespace applications::exagrype {
  template <class Shortcuts>
  INLINE_METHOD GPU_CALLABLE_METHOD void enforceCCZ4Constraints(
    double* NOALIAS Q,
    int             numberOfDOFs,
    int             strideBetweenDOFs
  );
} // namespace applications::exagrype

#include "applications/exagrype/EnforceCCZ4Constraints.cpph"
