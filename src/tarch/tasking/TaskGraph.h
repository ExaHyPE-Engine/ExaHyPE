// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/CompilerSpecificSettings.h"

namespace tarch::tasking {
  class Task;

  enum class RunSerial { No, Yes };

  using DependencyTokens    = std::span<void* const>;
  using DependencyTokenList = std::initializer_list<void*>;

  void spawnTask(
    tarch::tasking::Task*            task,
    tarch::tasking::DependencyTokens inDependencies  = {},
    tarch::tasking::DependencyTokens outDependencies = {},
    tarch::tasking::RunSerial        runSerial       = tarch::tasking::RunSerial::No
  );

  INLINE_METHOD void spawnTask(
    tarch::tasking::Task*               task,
    tarch::tasking::DependencyTokenList inDependencies,
    tarch::tasking::DependencyTokenList outDependencies,
    tarch::tasking::RunSerial           runSerial = tarch::tasking::RunSerial::No
  );

  void waitForDependency(void* dependency);
  void waitForDependencies(tarch::tasking::DependencyTokens dependencies);
} // namespace tarch::tasking

#include "tarch/tasking/TaskGraph.cpph"
