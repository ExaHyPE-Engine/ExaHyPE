// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

/**
 * @namespace tarch::tasking
 *
 * Contains the tasks, the task graph and the thread runtime of a process.
 */
namespace tarch::tasking {
  class Task;
} // namespace tarch::tasking

class tarch::tasking::Task {
public:
  Task()                       = default;
  Task(const Task&)            = delete;
  Task(Task&&)                 = delete;
  Task& operator=(const Task&) = delete;
  Task& operator=(Task&&)      = delete;
  virtual ~Task()              = default;

  virtual void run() = 0;
};
