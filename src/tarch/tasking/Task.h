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
  Task()                             = default;
  Task(const Task& other)            = delete;
  Task(Task&& other)                 = delete;
  Task& operator=(const Task& other) = delete;
  Task& operator=(Task&& other)      = delete;
  virtual ~Task()                    = default;

  virtual void run() = 0;
};
