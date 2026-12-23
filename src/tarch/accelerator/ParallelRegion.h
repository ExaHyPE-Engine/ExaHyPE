// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include <omp.h>

namespace tarch::accelerator {
  template <typename Body>
  inline void runInParallelRegion(Body&& body) {
#pragma omp parallel default(none) shared(body) if (not omp_in_parallel())
    body();
  }
} // namespace tarch::accelerator
