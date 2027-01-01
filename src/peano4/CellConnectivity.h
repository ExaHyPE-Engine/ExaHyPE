// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "peano4/Constants.h"
#include "peano4/sfc/ActiveCurve.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/Span.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/la/Vector.h"

namespace peano4 {
  enum class FaceKind : std::uint8_t;
  enum class Adjacency : std::uint8_t;
  struct LevelJump;
  struct ExchangedFace;
  struct Neighbour;
  class CellConnectivity;
  class Spacetree;

  TARGET_DECLARE
  constexpr int SubdivisionFactor = peano4::sfc::ActiveCurve::SubdivisionFactor;
  constexpr int ChildrenPerCell   = peano4::sfc::ActiveCurve::ChildrenPerCell;
  constexpr int SubfacesPerFace   = peano4::power(peano4::SubdivisionFactor, DIMENSIONS - 1);
  constexpr int NumberOfFaceKinds = 5;
  TARGET_DECLARE_END
} // namespace peano4

/**
 * Lists the kinds in this order, because the solvers loop over ranges of consecutive kinds.
 */
enum class peano4::FaceKind : std::uint8_t { Interior, Boundary, Hanging, Coarse, Intermediate };

enum class peano4::Adjacency : std::uint8_t { Local, Remote };

struct peano4::LevelJump final {
  int coarseFace{-1};
  int coarseSide{0};
  int level{0};
  int fineFaces[peano4::SubfacesPerFace]{};
};

struct peano4::ExchangedFace final {
  int face{-1};
  int side{0};
};

struct peano4::Neighbour final {
  int rank{-1};
  int firstFace{0};
  int numberOfFaces{0};
};

/**
 * Lists the cells and faces of a rank with their positions, levels and neighbours for the kernels.
 */
class peano4::CellConnectivity final {
public:
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getNumberOfSlots() const noexcept;
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getNumberOfFaces() const noexcept;
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getMinLevel() const noexcept;
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getMaxLevel() const noexcept;

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::Span<const int> getCells() const noexcept;
  [[nodiscard]] INLINE_METHOD constexpr tarch::Span<const int> getCells(peano4::Adjacency adjacency) const noexcept;

  [[nodiscard]] INLINE_METHOD constexpr tarch::Span<const int> getCells(
    peano4::Adjacency adjacency,
    int               level
  ) const noexcept;

  [[nodiscard]] INLINE_METHOD constexpr tarch::Span<const int> getFaces(
    peano4::Adjacency adjacency,
    peano4::FaceKind  kind
  ) const noexcept;

  [[nodiscard]] INLINE_METHOD constexpr tarch::Span<const int> getFaces(
    peano4::Adjacency adjacency,
    peano4::FaceKind  firstKind,
    peano4::FaceKind  lastKind
  ) const noexcept;

  [[nodiscard]] INLINE_METHOD constexpr tarch::Span<const peano4::LevelJump> getLevelJumps(
    peano4::Adjacency adjacency
  ) const noexcept;

  [[nodiscard]] INLINE_METHOD constexpr tarch::Span<const peano4::LevelJump> getLevelJumps(
    peano4::Adjacency adjacency,
    int               level
  ) const noexcept;

  [[nodiscard]] INLINE_METHOD constexpr tarch::Span<const peano4::LevelJump> getLevelJumps(
    peano4::Adjacency adjacency,
    int               firstLevel,
    int               lastLevel
  ) const noexcept;

  [[nodiscard]] INLINE_METHOD constexpr tarch::Span<const peano4::Neighbour> getNeighbours() const noexcept;

  [[nodiscard]] INLINE_METHOD constexpr tarch::Span<const peano4::ExchangedFace> getExchangedFaces(
    const peano4::Neighbour& neighbour
  ) const noexcept;

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getCellLevel(int cell) const noexcept;

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Vector<DIMENSIONS, int> getCellLattice(
    int cell
  ) const noexcept;

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Vector<DIMENSIONS, double> getCellCentre(
    int cell
  ) const noexcept;

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr double getCellCentre(int cell, int axis) const noexcept;

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Vector<DIMENSIONS, double> getCellSize(
    int cell
  ) const noexcept;

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr double getCellSize(int cell, int axis) const noexcept;
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getCellFace(int cell, int faceNumber) const noexcept;
  [[nodiscard]] INLINE_METHOD constexpr int getCellCurveIndex(int cell) const noexcept;

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr peano4::FaceKind getFaceKind(int face) const noexcept;
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getFaceNormal(int face) const noexcept;
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getFaceLevel(int face) const noexcept;

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Vector<DIMENSIONS, int> getFaceLattice(
    int face
  ) const noexcept;

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Vector<DIMENSIONS, double> getFaceCentre(
    int face
  ) const noexcept;

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr double getFaceCentre(int face, int axis) const noexcept;

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Vector<DIMENSIONS, double> getFaceSize(
    int face
  ) const noexcept;

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr double getFaceSize(int face, int axis) const noexcept;
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getFaceCell(int face, int side) const noexcept;

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Vector<DIMENSIONS, double>
  getCellCentreBesideFace(int face, int side) const noexcept;

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr double getCellSizeOfLevel(
    int level,
    int axis
  ) const noexcept;

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Vector<DIMENSIONS, double>
  getDomainOffset() const noexcept;

  [[nodiscard]] INLINE_METHOD constexpr const CellConnectivity& onDevice() const noexcept;

private:
  friend class peano4::Spacetree;

  [[nodiscard]] INLINE_METHOD constexpr int getRangeIndexOfLevel(peano4::Adjacency adjacency, int level) const noexcept;

  [[nodiscard]] INLINE_METHOD constexpr int getRangeIndexOfKind(
    peano4::Adjacency adjacency,
    peano4::FaceKind  kind
  ) const noexcept;

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr double getPositionOfLatticeCoordinate(
    double latticeCoordinate,
    int    level,
    int    axis
  ) const noexcept;

  int _numberOfSlots{0};
  int _numberOfFaces{0};
  int _numberOfCells{0};
  int _numberOfLevelJumps{0};
  int _numberOfNeighbours{0};
  int _minLevel{0};
  int _maxLevel{0};

  const int* _cells{nullptr};
  const int* _cellRanges{nullptr};
  const int* _cellLevel{nullptr};
  const int* _cellLattice{nullptr};
  const int* _facesOfCell{nullptr};
  const int* _cellCurveIndex{nullptr};

  const int*              _faces{nullptr};
  const int*              _faceRanges{nullptr};
  const int*              _faceLevel{nullptr};
  const int*              _faceNormal{nullptr};
  const int*              _faceLattice{nullptr};
  const int*              _cellsOfFace{nullptr};
  const peano4::FaceKind* _faceKind{nullptr};

  const peano4::LevelJump* _levelJumps{nullptr};
  const int*               _levelJumpRanges{nullptr};

  const peano4::Neighbour*     _neighbours{nullptr};
  const peano4::ExchangedFace* _exchangedFaces{nullptr};

  const double* _cellSizeOfLevel{nullptr};
  double        _domainOffset[DIMENSIONS]{};
  double        _domainCentre[DIMENSIONS]{};

  const CellConnectivity* _deviceTwin{nullptr};
};

#include "peano4/CellConnectivity.cpph"
