// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#include "FunctorTask.h"

tarch::tasking::FunctorTask::FunctorTask(std::function<void()> taskFunctor) :
  _taskFunctor(std::move(taskFunctor)) {}

void
tarch::tasking::FunctorTask::run() {
  _taskFunctor();
}
