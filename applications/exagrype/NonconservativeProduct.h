// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "Constants.h"

#include "tarch/Assertions.h"
#include "tarch/accelerator/accelerator.h"

namespace applications::exagrype {
  template <class Shortcuts>
  INLINE_METHOD GPU_CALLABLE_METHOD void nonconservativeProduct(
    const double* NOALIAS Q,
    const double* NOALIAS deltaQ,
    int                   normal,
    double* NOALIAS       BTimesDeltaQ
  );
} // namespace applications::exagrype

#include "applications/exagrype/NonconservativeProduct.cpph"
