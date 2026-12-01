// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "peano4/CellConnectivity.h"
#include "peano4/Constants.h"
#include "peano4/HaloExchange.h"
#include "tarch/Assertions.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/MemoryUsage.h"
#include "tarch/accelerator/ChunkedMemoryPool.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/accelerator/MemoryLocation.h"

namespace exahype2::fv {
  template <typename T>
  struct HaloView;

  template <typename T>
  class HaloPool;

  template <typename T>
  class HaloExchanges;
} // namespace exahype2::fv

TARGET_DECLARE
/**
 * Non-owning view onto face halo data. When splitByAxis is false, every face lives in faces[0]
 * indexed by its global face number. When splitByAxis is true, faces with normal axis live in
 * faces[axis] indexed by their per-axis face index so each normal axis can have its own chunk size.
 */
template <typename T>
struct exahype2::fv::HaloView final {
  using ValueType = std::remove_const_t<T>;
  using PoolView  = std::conditional_t<
     std::is_const_v<T>,
     typename tarch::accelerator::ChunkedMemoryPool<ValueType>::ConstView,
     typename tarch::accelerator::ChunkedMemoryPool<ValueType>::View>;

  PoolView   faces[DIMENSIONS]{};
  const int* faceNormals{nullptr};
  const int* faceAxisIndices{nullptr};
  int        numberOfFaces{0};
  bool       splitByAxis{false};

  HaloView() noexcept                  = default;
  HaloView(const HaloView&) noexcept   = default;
  HaloView& operator=(const HaloView&) = default;

  INLINE_METHOD GPU_CALLABLE_METHOD explicit HaloView(const PoolView& singlePool) noexcept :
    splitByAxis(false) {
    faces[0] = singlePool;
  }

  template <typename U>
    requires(std::is_const_v<T> and std::is_same_v<ValueType, U>)
  INLINE_METHOD GPU_CALLABLE_METHOD HaloView(const HaloView<U>& other) noexcept :
    faceNormals(other.faceNormals),
    faceAxisIndices(other.faceAxisIndices),
    numberOfFaces(other.numberOfFaces),
    splitByAxis(other.splitByAxis) {
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      faces[axis] = {
        other.faces[axis].segments,
        other.faces[axis].segmentSizeExponent,
        other.faces[axis].slotMask,
        other.faces[axis].paddedChunkSize
      };
    }
  }

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD T* getChunk(const int face) const noexcept {
    if (splitByAxis) {
      ASSERTION(face >= 0 and face < numberOfFaces, face, numberOfFaces);
      return faces[faceNormals[face]].getChunk(faceAxisIndices[face]);
    }
    return faces[0].getChunk(face);
  }

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD int getPaddedChunkSize(const int face) const noexcept {
    if (splitByAxis) {
      ASSERTION(face >= 0 and face < numberOfFaces, face, numberOfFaces);
      return faces[faceNormals[face]].paddedChunkSize;
    }
    return faces[0].paddedChunkSize;
  }
};
TARGET_DECLARE_END

/**
 * Owns face halo storage, either as one ChunkedMemoryPool (splitByAxis == false) or as one
 * ChunkedMemoryPool per normal axis (splitByAxis == true) when faces on different normal axes have
 * different tangential extensions.
 */
template <typename T>
class exahype2::fv::HaloPool final {
public:
  using ValueType = T;
  using Pool      = tarch::accelerator::ChunkedMemoryPool<T>;
  using View      = exahype2::fv::HaloView<T>;
  using ConstView = exahype2::fv::HaloView<const T>;

  HaloPool()                                 = delete;
  HaloPool(const HaloPool& other)            = delete;
  HaloPool(HaloPool&& other) noexcept        = default;
  HaloPool& operator=(const HaloPool& other) = delete;
  HaloPool& operator=(HaloPool&& other)      = default;
  ~HaloPool() noexcept                       = default;

  INLINE_METHOD HaloPool(
    const std::array<int, DIMENSIONS>& chunkSizes,
    const bool                         splitByAxis,
    const tarch::MemoryLocation        location = tarch::MemoryLocation::Device
  ) noexcept :
    _splitByAxis(splitByAxis) {
    if (_splitByAxis) {
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        _pools[static_cast<std::size_t>(axis)].emplace(chunkSizes[static_cast<std::size_t>(axis)], location);
      }
    } else {
      for (int axis = 1; axis < DIMENSIONS; axis++) {
        ASSERTION(chunkSizes[static_cast<std::size_t>(axis)] == chunkSizes[0], axis, chunkSizes[0]);
      }
      _pools[0].emplace(chunkSizes[0], location);
    }
  }

  INLINE_METHOD explicit HaloPool(
    const int                   chunkSize,
    const tarch::MemoryLocation location = tarch::MemoryLocation::Device
  ) noexcept :
    _splitByAxis(false) {
    _pools[0].emplace(chunkSize, location);
  }

  [[nodiscard]] INLINE_METHOD bool isSplitByAxis() const noexcept { return _splitByAxis; }

  INLINE_METHOD void reserve(const peano4::CellConnectivity& cellConnectivity) {
    _numberOfFaces = cellConnectivity.getNumberOfFaces();
    if (_splitByAxis) {
      const auto& viewConnectivity =
        _pools[0]->isHostAccessible() ? cellConnectivity : cellConnectivity.onDevice();
      _faceNormals         = viewConnectivity.getFaceNormals();
      _faceAxisIndices     = viewConnectivity.getFaceAxisIndices();
      _hostFaceNormals     = cellConnectivity.getFaceNormals();
      _hostFaceAxisIndices = cellConnectivity.getFaceAxisIndices();
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        _pools[static_cast<std::size_t>(axis)]->reserve(cellConnectivity.getNumberOfFaces(axis));
      }
    } else {
      _faceNormals         = nullptr;
      _faceAxisIndices     = nullptr;
      _hostFaceNormals     = nullptr;
      _hostFaceAxisIndices = nullptr;
      _pools[0]->reserve(_numberOfFaces);
    }
  }

  INLINE_METHOD void release() noexcept {
    _faceNormals         = nullptr;
    _faceAxisIndices     = nullptr;
    _hostFaceNormals     = nullptr;
    _hostFaceAxisIndices = nullptr;
    _numberOfFaces       = 0;
    if (_splitByAxis) {
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        _pools[static_cast<std::size_t>(axis)]->release();
      }
    } else {
      _pools[0]->release();
    }
  }

  [[nodiscard]] INLINE_METHOD const HaloPool& download(HaloPool& copyOnHost) const {
    ASSERTION(_splitByAxis == copyOnHost._splitByAxis, _splitByAxis, copyOnHost._splitByAxis);
    if (_pools[0]->isHostAccessible()) {
      return *this;
    }
    copyOnHost._faceNormals         = _hostFaceNormals;
    copyOnHost._faceAxisIndices     = _hostFaceAxisIndices;
    copyOnHost._hostFaceNormals     = _hostFaceNormals;
    copyOnHost._hostFaceAxisIndices = _hostFaceAxisIndices;
    copyOnHost._numberOfFaces       = _numberOfFaces;
    if (_splitByAxis) {
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        (void)_pools[static_cast<std::size_t>(axis)]->download(*copyOnHost._pools[static_cast<std::size_t>(axis)]);
      }
    } else {
      (void)_pools[0]->download(*copyOnHost._pools[0]);
    }
    return copyOnHost;
  }

  [[nodiscard]] INLINE_METHOD View getView() noexcept {
    View view{};
    view.faceNormals     = _faceNormals;
    view.faceAxisIndices = _faceAxisIndices;
    view.numberOfFaces   = _numberOfFaces;
    view.splitByAxis     = _splitByAxis;
    if (_splitByAxis) {
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        view.faces[axis] = _pools[static_cast<std::size_t>(axis)]->getView();
      }
    } else {
      view.faces[0] = _pools[0]->getView();
    }
    return view;
  }

  [[nodiscard]] INLINE_METHOD ConstView getView() const noexcept {
    ConstView view{};
    view.faceNormals     = _faceNormals;
    view.faceAxisIndices = _faceAxisIndices;
    view.numberOfFaces   = _numberOfFaces;
    view.splitByAxis     = _splitByAxis;
    if (_splitByAxis) {
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        view.faces[axis] = std::as_const(*_pools[static_cast<std::size_t>(axis)]).getView();
      }
    } else {
      view.faces[0] = std::as_const(*_pools[0]).getView();
    }
    return view;
  }

  [[nodiscard]] INLINE_METHOD T* getChunk(const int face) noexcept {
    if (_splitByAxis) {
      ASSERTION(face >= 0 and face < _numberOfFaces, face, _numberOfFaces);
      return _pools[static_cast<std::size_t>(_hostFaceNormals[face])]->getChunk(_hostFaceAxisIndices[face]);
    }
    return _pools[0]->getChunk(face);
  }

  [[nodiscard]] INLINE_METHOD const T* getChunk(const int face) const noexcept {
    if (_splitByAxis) {
      ASSERTION(face >= 0 and face < _numberOfFaces, face, _numberOfFaces);
      return _pools[static_cast<std::size_t>(_hostFaceNormals[face])]->getChunk(_hostFaceAxisIndices[face]);
    }
    return _pools[0]->getChunk(face);
  }

  [[nodiscard]] INLINE_METHOD Pool& getPool() noexcept {
    ASSERTION(not _splitByAxis);
    return *_pools[0];
  }

  [[nodiscard]] INLINE_METHOD Pool& getAxisPool(const int axis) noexcept {
    ASSERTION(_splitByAxis and axis >= 0 and axis < DIMENSIONS, _splitByAxis, axis);
    return *_pools[static_cast<std::size_t>(axis)];
  }

  [[nodiscard]] INLINE_METHOD int getChunkSize() const noexcept {
    ASSERTION(not _splitByAxis);
    return _pools[0]->getChunkSize();
  }

  [[nodiscard]] INLINE_METHOD int getChunkSize(const int axis) const noexcept {
    ASSERTION(axis >= 0 and axis < DIMENSIONS, axis);
    return _splitByAxis ? _pools[static_cast<std::size_t>(axis)]->getChunkSize() : _pools[0]->getChunkSize();
  }

  [[nodiscard]] INLINE_METHOD std::array<int, DIMENSIONS> getChunkSizes() const noexcept {
    std::array<int, DIMENSIONS> sizes{};
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      sizes[static_cast<std::size_t>(axis)] = getChunkSize(axis);
    }
    return sizes;
  }

  [[nodiscard]] INLINE_METHOD tarch::AllocatedBytes getAllocatedBytes() const noexcept {
    if (_splitByAxis) {
      tarch::AllocatedBytes total{};
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        total = total + _pools[static_cast<std::size_t>(axis)]->getAllocatedBytes();
      }
      return total;
    }
    return _pools[0]->getAllocatedBytes();
  }

private:
  bool                                        _splitByAxis{false};
  const int*                                  _faceNormals{nullptr};
  const int*                                  _faceAxisIndices{nullptr};
  const int*                                  _hostFaceNormals{nullptr};
  const int*                                  _hostFaceAxisIndices{nullptr};
  int                                         _numberOfFaces{0};
  std::array<std::optional<Pool>, DIMENSIONS> _pools{};
};

/**
 * Owns the peano4::HaloExchange instance(s) matching a HaloPool: one exchange when splitByAxis is
 * false, or one normal-filtered exchange per axis when splitByAxis is true.
 */
template <typename T>
class exahype2::fv::HaloExchanges final {
public:
  using Exchange = peano4::HaloExchange<T>;

  HaloExchanges()                                      = delete;
  HaloExchanges(const HaloExchanges& other)            = delete;
  HaloExchanges(HaloExchanges&& other)                 = delete;
  HaloExchanges& operator=(const HaloExchanges& other) = delete;
  HaloExchanges& operator=(HaloExchanges&& other)      = delete;
  ~HaloExchanges() noexcept                            = default;

  INLINE_METHOD explicit HaloExchanges(HaloPool<T>& pool) :
    _splitByAxis(pool.isSplitByAxis()) {
    if (_splitByAxis) {
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        _exchanges[static_cast<std::size_t>(axis)].emplace(pool.getAxisPool(axis), axis);
      }
    } else {
      _exchanges[0].emplace(pool.getPool());
    }
  }

  INLINE_METHOD void rebuild(const peano4::CellConnectivity& cellConnectivity) {
    if (_splitByAxis) {
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        _exchanges[static_cast<std::size_t>(axis)]->rebuild(cellConnectivity);
      }
    } else {
      _exchanges[0]->rebuild(cellConnectivity);
    }
  }

  INLINE_METHOD void release() {
    if (_splitByAxis) {
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        _exchanges[static_cast<std::size_t>(axis)]->release();
      }
    } else {
      _exchanges[0]->release();
    }
  }

  INLINE_METHOD void post() {
    ASSERTION(not _splitByAxis);
    _exchanges[0]->post();
  }

  INLINE_METHOD void wait() {
    ASSERTION(not _splitByAxis);
    _exchanges[0]->wait();
  }

  INLINE_METHOD void post(const int axis) {
    ASSERTION(_splitByAxis and axis >= 0 and axis < DIMENSIONS, _splitByAxis, axis);
    _exchanges[static_cast<std::size_t>(axis)]->post();
  }

  INLINE_METHOD void wait(const int axis) {
    ASSERTION(_splitByAxis and axis >= 0 and axis < DIMENSIONS, _splitByAxis, axis);
    _exchanges[static_cast<std::size_t>(axis)]->wait();
  }

  [[nodiscard]] INLINE_METHOD Exchange& getExchange() noexcept {
    ASSERTION(not _splitByAxis);
    return *_exchanges[0];
  }

  [[nodiscard]] INLINE_METHOD Exchange& getExchange(const int axis) noexcept {
    ASSERTION(_splitByAxis and axis >= 0 and axis < DIMENSIONS, _splitByAxis, axis);
    return *_exchanges[static_cast<std::size_t>(axis)];
  }

  [[nodiscard]] INLINE_METHOD tarch::AllocatedBytes getAllocatedBytes() const noexcept {
    if (_splitByAxis) {
      tarch::AllocatedBytes total{};
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        total = total + _exchanges[static_cast<std::size_t>(axis)]->getAllocatedBytes();
      }
      return total;
    }
    return _exchanges[0]->getAllocatedBytes();
  }

private:
  bool                                            _splitByAxis{false};
  std::array<std::optional<Exchange>, DIMENSIONS> _exchanges{};
};
