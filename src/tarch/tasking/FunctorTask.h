// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/tasking/Task.h"

namespace tarch::tasking {
  class FunctorTask;
} // namespace tarch::tasking

class tarch::tasking::FunctorTask final : public tarch::tasking::Task {
public:
  FunctorTask()                                    = delete;
  FunctorTask(const FunctorTask& other)            = delete;
  FunctorTask(FunctorTask&& other)                 = delete;
  FunctorTask& operator=(const FunctorTask& other) = delete;
  FunctorTask& operator=(FunctorTask&& other)      = delete;
  ~FunctorTask() override                          = default;

  explicit FunctorTask(std::function<void()> taskFunctor);

  void run() override;

private:
  std::function<void()> _taskFunctor;
};
