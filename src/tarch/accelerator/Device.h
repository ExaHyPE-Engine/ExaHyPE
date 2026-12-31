// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/accelerator/CompileTarget.h"

namespace tarch::accelerator {
  class Device;

#if not defined(PEANO_WITH_GPU_BACKEND)
  struct CPUTeam final {
    unsigned char* scratch{nullptr};
  };

  using TeamHandle = tarch::accelerator::CPUTeam;

  inline constexpr int ThreadsPerWarp        = 1;
  inline constexpr int DefaultThreadsPerTeam = 1;
  inline constexpr int TeamScratchBytes      = 16384;
#endif
} // namespace tarch::accelerator

class tarch::accelerator::Device final {
public:
  TARGET_DECLARE
  static constexpr int DefaultDevice = 0;
  TARGET_DECLARE_END

  Device(const Device& other)            = delete;
  Device(Device&& other)                 = delete;
  Device& operator=(const Device& other) = delete;
  Device& operator=(Device&& other)      = delete;

  static Device& getInstance();

  bool init();
  void shutdown();
  [[nodiscard]] bool isInitialised() const;

  [[nodiscard]] int getNumberOfDevices() const;
  [[nodiscard]] int getNumberOfConcurrentThreads() const;
  [[nodiscard]] std::optional<bool> isMPIGPUAware() const;
  [[nodiscard]] std::string getIdOfCurrentDevice() const;

private:
  Device()  = default;
  ~Device() = default;
};
