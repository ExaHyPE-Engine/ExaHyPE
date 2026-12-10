// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "tarch/accelerator/AsyncTransfer.h"

#if defined(PEANO_WITH_GPU_BACKEND_HIP)

#include "tarch/Assertions.h"
#include "tarch/accelerator/Device.h"
#include "tarch/accelerator/hip/Device.h"

namespace {
  void activateDevice(const int device) {
    int currentDevice = -1;
    CHECK_HIP_ERROR(hipGetDevice(&currentDevice));
    if (currentDevice != device) {
      CHECK_HIP_ERROR(hipSetDevice(device));
    }
  }
} // namespace

struct tarch::accelerator::AsyncTransfer::State final {
  int         device{-1};
  hipStream_t stream{nullptr};
  hipEvent_t  gatherDone{nullptr};
  hipEvent_t  d2hDone{nullptr};
  hipEvent_t  h2dDone{nullptr};
  bool        d2hPending{false};
  bool        h2dPending{false};
};

tarch::accelerator::AsyncTransfer::~AsyncTransfer() {
  release();
}

void
tarch::accelerator::AsyncTransfer::ensureState(const int device) {
  ASSERTION(device >= 0, device);
  if (_state != nullptr and _state->device == device) {
    return;
  }
  release();
  activateDevice(device);
  _state         = new State{};
  _state->device = device;
  CHECK_HIP_ERROR(hipStreamCreateWithFlags(&_state->stream, hipStreamNonBlocking));
  CHECK_HIP_ERROR(hipEventCreateWithFlags(&_state->gatherDone, hipEventDisableTiming));
  CHECK_HIP_ERROR(hipEventCreateWithFlags(&_state->d2hDone, hipEventDisableTiming));
  CHECK_HIP_ERROR(hipEventCreateWithFlags(&_state->h2dDone, hipEventDisableTiming));
}

void
tarch::accelerator::AsyncTransfer::copyFromDeviceAfterCompute(
  const void* const deviceSource,
  void* const       hostTarget,
  const std::size_t sizeInBytes,
  const int         device
) {
  ASSERTION(sizeInBytes > 0, sizeInBytes);
  ensureState(device);
  activateDevice(device);
  CHECK_HIP_ERROR(hipEventRecord(_state->gatherDone, getDeviceStream()));
  CHECK_HIP_ERROR(hipStreamWaitEvent(_state->stream, _state->gatherDone, 0));
  CHECK_HIP_ERROR(hipMemcpyAsync(hostTarget, deviceSource, sizeInBytes, hipMemcpyDeviceToHost, _state->stream));
  CHECK_HIP_ERROR(hipEventRecord(_state->d2hDone, _state->stream));
  _state->d2hPending = true;
}

bool
tarch::accelerator::AsyncTransfer::isCopyFromDeviceComplete() {
  if (_state == nullptr or not _state->d2hPending) {
    return true;
  }
  activateDevice(_state->device);
  const hipError_t status = hipEventQuery(_state->d2hDone);
  if (status == hipSuccess) {
    _state->d2hPending = false;
    return true;
  }
  if (status == hipErrorNotReady) {
    return false;
  }
  CHECK_HIP_ERROR(status);
  return false;
}

void
tarch::accelerator::AsyncTransfer::copyToDevice(
  void* const       deviceTarget,
  const void* const hostSource,
  const std::size_t sizeInBytes,
  const int         device
) {
  ASSERTION(sizeInBytes > 0, sizeInBytes);
  ensureState(device);
  activateDevice(device);
  CHECK_HIP_ERROR(hipMemcpyAsync(deviceTarget, hostSource, sizeInBytes, hipMemcpyHostToDevice, _state->stream));
  CHECK_HIP_ERROR(hipEventRecord(_state->h2dDone, _state->stream));
  _state->h2dPending = true;
}

bool
tarch::accelerator::AsyncTransfer::isCopyToDeviceComplete() {
  if (_state == nullptr or not _state->h2dPending) {
    return true;
  }
  activateDevice(_state->device);
  const hipError_t status = hipEventQuery(_state->h2dDone);
  if (status == hipSuccess) {
    _state->h2dPending = false;
    return true;
  }
  if (status == hipErrorNotReady) {
    return false;
  }
  CHECK_HIP_ERROR(status);
  return false;
}

void
tarch::accelerator::AsyncTransfer::makeComputeWaitForCopyToDevice() {
  if (_state == nullptr or not _state->h2dPending) {
    return;
  }
  activateDevice(_state->device);
  CHECK_HIP_ERROR(hipStreamWaitEvent(getDeviceStream(), _state->h2dDone, 0));
}

void
tarch::accelerator::AsyncTransfer::waitForAll() {
  if (_state == nullptr or not Device::getInstance().isInitialised()) {
    return;
  }
  activateDevice(_state->device);
  CHECK_HIP_ERROR(hipStreamSynchronize(_state->stream));
  _state->d2hPending = false;
  _state->h2dPending = false;
}

void
tarch::accelerator::AsyncTransfer::release() {
  if (_state == nullptr) {
    return;
  }
  if (Device::getInstance().isInitialised()) {
    activateDevice(_state->device);
    CHECK_HIP_ERROR(hipStreamSynchronize(_state->stream));
    CHECK_HIP_ERROR(hipEventDestroy(_state->h2dDone));
    CHECK_HIP_ERROR(hipEventDestroy(_state->d2hDone));
    CHECK_HIP_ERROR(hipEventDestroy(_state->gatherDone));
    CHECK_HIP_ERROR(hipStreamDestroy(_state->stream));
  }
  delete _state;
  _state = nullptr;
}

#endif // defined(PEANO_WITH_GPU_BACKEND_HIP)
