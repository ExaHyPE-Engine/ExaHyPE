// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/ChunkedMemoryPool.h"
#include "tarch/accelerator/accelerator.h"

namespace peano4 {
  struct Interpolation;
  struct Restriction;
  struct TransferredCell;
} // namespace peano4

namespace peano4::communication {
  template <typename Transfer>
  struct PrepareInterpolations;

  template <typename Transfer>
  struct PrepareRestrictions;

  template <typename Transfer>
  struct PrepareSentCells;

  template <typename T, typename Transfer>
  struct InterpolateChunks;

  template <typename T, typename Transfer>
  struct RestrictChunks;

  template <typename T, typename Transfer>
  struct GatherChunks;

  template <typename T>
  struct ScatterChunks;
} // namespace peano4::communication

TARGET_DECLARE
template <typename Transfer>
struct peano4::communication::PrepareInterpolations final {
  const peano4::Interpolation* interpolations{nullptr};
  Transfer                     transfer{};
  double*                      prepared{nullptr};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int workItem) const;
};

template <typename Transfer>
struct peano4::communication::PrepareRestrictions final {
  const peano4::Restriction* restrictions{nullptr};
  Transfer                   transfer{};
  double*                    prepared{nullptr};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int workItem) const;
};

template <typename Transfer>
struct peano4::communication::PrepareSentCells final {
  const peano4::TransferredCell* cells{nullptr};
  Transfer                       transfer{};
  double*                        prepared{nullptr};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int workItem) const;
};

template <typename T, typename Transfer>
struct peano4::communication::InterpolateChunks final {
  const peano4::Interpolation*                            interpolations{nullptr};
  typename tarch::accelerator::ChunkedMemoryPool<T>::View pool{};
  Transfer                                                transfer{};
  const double*                                           prepared{nullptr};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int workItem) const;
};

template <typename T, typename Transfer>
struct peano4::communication::RestrictChunks final {
  const peano4::Restriction*                              restrictions{nullptr};
  typename tarch::accelerator::ChunkedMemoryPool<T>::View pool{};
  Transfer                                                transfer{};
  const double*                                           prepared{nullptr};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int workItem) const;
};

template <typename T, typename Transfer>
struct peano4::communication::GatherChunks final {
  const peano4::TransferredCell* cells{nullptr};
  T*                             send{nullptr};
  Transfer                       transfer{};
  int                            chunkSize{0};
  const double*                  prepared{nullptr};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int workItem) const;
};

template <typename T>
struct peano4::communication::ScatterChunks final {
  const int*                                              slots{nullptr};
  const T*                                                received{nullptr};
  typename tarch::accelerator::ChunkedMemoryPool<T>::View pool{};
  int                                                     chunkSize{0};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int index) const;
};
TARGET_DECLARE_END

#include "peano4/communication/MigrationExchangeKernels.cpph"
