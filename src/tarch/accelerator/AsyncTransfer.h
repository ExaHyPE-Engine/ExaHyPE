// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

namespace tarch::accelerator {
  class AsyncTransfer;
} // namespace tarch::accelerator

/**
 * Runs device-to-host and host-to-device copies on a dedicated non-blocking stream so transfers
 * overlap with work on the compute stream. Backends without async transfer streams execute the
 * copies synchronously.
 */
class tarch::accelerator::AsyncTransfer final {
public:
  AsyncTransfer()                                = default;
  AsyncTransfer(const AsyncTransfer&)            = delete;
  AsyncTransfer(AsyncTransfer&&)                 = delete;
  AsyncTransfer& operator=(const AsyncTransfer&) = delete;
  AsyncTransfer& operator=(AsyncTransfer&&)      = delete;
  ~AsyncTransfer();

  void copyFromDeviceAfterCompute(const void* deviceSource, void* hostTarget, std::size_t sizeInBytes, int device);
  [[nodiscard]] bool isCopyFromDeviceComplete();

  void copyToDevice(void* deviceTarget, const void* hostSource, std::size_t sizeInBytes, int device);
  [[nodiscard]] bool isCopyToDeviceComplete();
  void makeComputeWaitForCopyToDevice();

  void waitForAll();
  void release();

private:
  struct State;

  void ensureState(int device);

  State* _state{nullptr};
};
