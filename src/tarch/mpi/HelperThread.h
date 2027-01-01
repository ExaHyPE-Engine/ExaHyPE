// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

namespace tarch::mpi {
  class HelperThread;
} // namespace tarch::mpi

class tarch::mpi::HelperThread final {
public:
  explicit HelperThread(std::function<bool()> pollFunction);
  HelperThread(const HelperThread& other)            = delete;
  HelperThread(HelperThread&& other)                 = delete;
  HelperThread& operator=(const HelperThread& other) = delete;
  HelperThread& operator=(HelperThread&& other)      = delete;
  ~HelperThread();

  void start();
  void stop();
  bool hasFinished() const;

private:
  const std::function<bool()> _pollFunction;
  std::atomic<bool>           _hasFinished{true};
  std::atomic<bool>           _stopRequested{false};
  std::thread                 _thread{};
};
