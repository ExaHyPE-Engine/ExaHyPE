// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"

#include <omp.h>

namespace tarch::accelerator {
  int getNumberOfScratchChunks(int workItems);
  int getNumberOfPersistentTeams(int workItems, int teamThreads);
  INLINE_METHOD GPU_CALLABLE_METHOD int getScratchChunk(int workItem);
} // namespace tarch::accelerator

#include "tarch/accelerator/Scratch.cpph"
