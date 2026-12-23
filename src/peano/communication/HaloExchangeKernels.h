// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/ChunkedMemoryPool.h"
#include "tarch/accelerator/accelerator.h"

namespace peano {
  struct ExchangedFace;
} // namespace peano

namespace peano::communication {
  template <typename T>
  struct GatherHaloHalves;

  template <typename T>
  struct ScatterHaloHalves;
} // namespace peano::communication

TARGET_DECLARE
/**
 * Copies the half of every exchanged face that this rank owns into the send buffer.
 */
template <typename T>
struct peano::communication::GatherHaloHalves final {
  typename tarch::accelerator::ChunkedMemoryPool<T>::ConstView pool{};
  const peano::ExchangedFace*                                  entries{nullptr};
  T*                                                           send{nullptr};
  int                                                          halfSize{0};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int index) const;
};

/**
 * Copies the received half of every exchanged face into the side the neighbour owns.
 */
template <typename T>
struct peano::communication::ScatterHaloHalves final {
  const peano::ExchangedFace*                             entries{nullptr};
  const T*                                                received{nullptr};
  typename tarch::accelerator::ChunkedMemoryPool<T>::View pool{};
  int                                                     halfSize{0};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int index) const;
};
TARGET_DECLARE_END

#include "peano/communication/HaloExchangeKernels.cpph"
