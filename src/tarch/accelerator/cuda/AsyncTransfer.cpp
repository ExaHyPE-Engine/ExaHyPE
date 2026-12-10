// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "tarch/accelerator/AsyncTransfer.h"

#if defined(PEANO_WITH_GPU_BACKEND_CUDA)

#include "tarch/Assertions.h"
#include "tarch/accelerator/Device.h"
#include "tarch/accelerator/cuda/Device.h"

namespace {
  void activateDevice(const int device) {
    int currentDevice = -1;
    CHECK_CUDA_ERROR(cudaGetDevice(&currentDevice));
    if (currentDevice != device) {
      CHECK_CUDA_ERROR(cudaSetDevice(device));
    }
  }
} // namespace

struct tarch::accelerator::AsyncTransfer::State final {
  int          device{-1};
  cudaStream_t stream{nullptr};
  cudaEvent_t  gatherDone{nullptr};
  cudaEvent_t  d2hDone{nullptr};
  cudaEvent_t  h2dDone{nullptr};
  bool         d2hPending{false};
  bool         h2dPending{false};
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
  CHECK_CUDA_ERROR(cudaStreamCreateWithFlags(&_state->stream, cudaStreamNonBlocking));
  CHECK_CUDA_ERROR(cudaEventCreateWithFlags(&_state->gatherDone, cudaEventDisableTiming));
  CHECK_CUDA_ERROR(cudaEventCreateWithFlags(&_state->d2hDone, cudaEventDisableTiming));
  CHECK_CUDA_ERROR(cudaEventCreateWithFlags(&_state->h2dDone, cudaEventDisableTiming));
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
  CHECK_CUDA_ERROR(cudaEventRecord(_state->gatherDone, getDeviceStream()));
  CHECK_CUDA_ERROR(cudaStreamWaitEvent(_state->stream, _state->gatherDone, 0));
  CHECK_CUDA_ERROR(cudaMemcpyAsync(hostTarget, deviceSource, sizeInBytes, cudaMemcpyDeviceToHost, _state->stream));
  CHECK_CUDA_ERROR(cudaEventRecord(_state->d2hDone, _state->stream));
  _state->d2hPending = true;
}

bool
tarch::accelerator::AsyncTransfer::isCopyFromDeviceComplete() {
  if (_state == nullptr or not _state->d2hPending) {
    return true;
  }
  activateDevice(_state->device);
  const cudaError_t status = cudaEventQuery(_state->d2hDone);
  if (status == cudaSuccess) {
    _state->d2hPending = false;
    return true;
  }
  if (status == cudaErrorNotReady) {
    return false;
  }
  CHECK_CUDA_ERROR(status);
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
  CHECK_CUDA_ERROR(cudaMemcpyAsync(deviceTarget, hostSource, sizeInBytes, cudaMemcpyHostToDevice, _state->stream));
  CHECK_CUDA_ERROR(cudaEventRecord(_state->h2dDone, _state->stream));
  _state->h2dPending = true;
}

bool
tarch::accelerator::AsyncTransfer::isCopyToDeviceComplete() {
  if (_state == nullptr or not _state->h2dPending) {
    return true;
  }
  activateDevice(_state->device);
  const cudaError_t status = cudaEventQuery(_state->h2dDone);
  if (status == cudaSuccess) {
    _state->h2dPending = false;
    return true;
  }
  if (status == cudaErrorNotReady) {
    return false;
  }
  CHECK_CUDA_ERROR(status);
  return false;
}

void
tarch::accelerator::AsyncTransfer::makeComputeWaitForCopyToDevice() {
  if (_state == nullptr or not _state->h2dPending) {
    return;
  }
  activateDevice(_state->device);
  CHECK_CUDA_ERROR(cudaStreamWaitEvent(getDeviceStream(), _state->h2dDone, 0));
}

void
tarch::accelerator::AsyncTransfer::waitForAll() {
  if (_state == nullptr or not Device::getInstance().isInitialised()) {
    return;
  }
  activateDevice(_state->device);
  CHECK_CUDA_ERROR(cudaStreamSynchronize(_state->stream));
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
    CHECK_CUDA_ERROR(cudaStreamSynchronize(_state->stream));
    CHECK_CUDA_ERROR(cudaEventDestroy(_state->h2dDone));
    CHECK_CUDA_ERROR(cudaEventDestroy(_state->d2hDone));
    CHECK_CUDA_ERROR(cudaEventDestroy(_state->gatherDone));
    CHECK_CUDA_ERROR(cudaStreamDestroy(_state->stream));
  }
  delete _state;
  _state = nullptr;
}

#endif // defined(PEANO_WITH_GPU_BACKEND_CUDA)
