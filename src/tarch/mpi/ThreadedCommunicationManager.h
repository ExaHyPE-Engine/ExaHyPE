// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/mpi/AbstractCommunicationManager.h"
#include "tarch/mpi/HelperThread.h"

namespace tarch::mpi {
  class ThreadedCommunicationManager;
} // namespace tarch::mpi

class tarch::mpi::ThreadedCommunicationManager final : public tarch::mpi::AbstractCommunicationManager {
public:
  ThreadedCommunicationManager()                                                     = default;
  ThreadedCommunicationManager(const ThreadedCommunicationManager& other)            = delete;
  ThreadedCommunicationManager(ThreadedCommunicationManager&& other)                 = delete;
  ThreadedCommunicationManager& operator=(const ThreadedCommunicationManager& other) = delete;
  ThreadedCommunicationManager& operator=(ThreadedCommunicationManager&& other)      = delete;
  ~ThreadedCommunicationManager() override                                           = default;

  void start() override;
  void stop() override;
  void progress() override;
  void finishPendingWork() override;

private:
  static constexpr int MaxNumberOfBusyPasses = 16;

  static constexpr std::chrono::microseconds PacedPassSleep{20};

  std::atomic<bool>          _allPollersIdle{false};
  std::atomic<unsigned long> _numberOfCompletedPasses{0};
  bool                       _threadIsRunning{false};
  int                        _numberOfBusyPasses{0};

  tarch::mpi::HelperThread _pollingThread{[this]() -> bool {
    const bool allPollersIdle = runPollersOnce();
    _allPollersIdle.store(allPollersIdle, std::memory_order_relaxed);
    _numberOfCompletedPasses.fetch_add(1, std::memory_order_release);
    if (allPollersIdle) {
      _numberOfBusyPasses = 0;
    } else if (_numberOfBusyPasses < MaxNumberOfBusyPasses) {
      _numberOfBusyPasses++;
    } else {
      std::this_thread::sleep_for(PacedPassSleep);
    }
    return false;
  }};
};
