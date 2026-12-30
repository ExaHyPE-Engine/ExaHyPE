// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "Tree.h"

#include "peano4/RefinementRequest.h"
#include "peano4/grid/AutomatonState.h"
#include "peano4/sfc/ActiveCurve.h"
#include "peano4/topology/ChunkedTasks.h"
#include "tarch/MemoryUsage.h"
#include "tarch/Termination.h"
#include "tarch/tasking/FunctorTask.h"
#include "tarch/tasking/TaskGraph.h"

namespace {
  constexpr int SubdivisionFactor = peano4::sfc::ActiveCurve::SubdivisionFactor;
  constexpr int ChildrenPerCell   = peano4::sfc::ActiveCurve::ChildrenPerCell;

  int floorDivide(const int value, const int divisor) noexcept {
    return value >= 0 ? value / divisor : -((-value + divisor - 1) / divisor);
  }

  tarch::la::Vector<DIMENSIONS, int> getCornerLatticeOfCell(
    const tarch::la::Vector<DIMENSIONS, int>& cellLattice,
    const int                                 vertexNumber,
    const int                                 cellsPerAxisOnLevel,
    const std::bitset<DIMENSIONS>&            periodicBoundaries
  ) {
    tarch::la::Vector<DIMENSIONS, int> cornerLattice(0);
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      const int coordinate = cellLattice(axis) + ((vertexNumber >> axis) & 1);
      cornerLattice(axis)  = (periodicBoundaries[axis] and coordinate == cellsPerAxisOnLevel) ? 0 : coordinate;
    }
    return cornerLattice;
  }

  struct AdjacentCell final {
    tarch::la::Vector<DIMENSIONS, int> lattice{0};
    bool                               isInsideDomain{true};
  };

  AdjacentCell getAdjacentCellOfVertex(
    const tarch::la::Vector<DIMENSIONS, int>& vertexLattice,
    const int                                 adjacencyEntry,
    const int                                 cellsPerAxisOnLevel,
    const std::bitset<DIMENSIONS>&            periodicBoundaries
  ) {
    AdjacentCell adjacentCell;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      int coordinate = vertexLattice(axis) - 1 + ((adjacencyEntry >> axis) & 1);
      if (periodicBoundaries[axis]) {
        coordinate = (coordinate + cellsPerAxisOnLevel) % cellsPerAxisOnLevel;
      }
      adjacentCell.isInsideDomain =
        adjacentCell.isInsideDomain and coordinate >= 0 and coordinate < cellsPerAxisOnLevel;
      adjacentCell.lattice(axis) = coordinate;
    }
    return adjacentCell;
  }

  template <typename Predicate>
  bool anyGoverningVertexSatisfies(
    const tarch::la::Vector<DIMENSIONS, int>& vertexLattice,
    const int                                 coarseCellsPerAxis,
    const std::bitset<DIMENSIONS>&            periodicBoundaries,
    const Predicate&                          satisfies
  ) {
    int numberOfCandidates[DIMENSIONS];
    int candidateCoordinates[DIMENSIONS][2];
    int numberOfCombinations = 1;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      const int quotient            = vertexLattice(axis) / SubdivisionFactor;
      const int remainder           = vertexLattice(axis) % SubdivisionFactor;
      candidateCoordinates[axis][0] = quotient;
      candidateCoordinates[axis][1] = quotient + 1;
      numberOfCandidates[axis]      = remainder == 0 ? 1 : 2;
      numberOfCombinations *= numberOfCandidates[axis];
    }
    for (int combination = 0; combination < numberOfCombinations; combination++) {
      tarch::la::Vector<DIMENSIONS, int> coarseVertexLattice(0);
      int                                remainingCombination = combination;
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        coarseVertexLattice(axis) = candidateCoordinates[axis][remainingCombination % numberOfCandidates[axis]];
        remainingCombination /= numberOfCandidates[axis];
        if (periodicBoundaries[axis] and coarseVertexLattice(axis) == coarseCellsPerAxis) {
          coarseVertexLattice(axis) = 0;
        }
      }
      if (satisfies(coarseVertexLattice)) {
        return true;
      }
    }
    return false;
  }

  template <typename CellExists>
  bool everyAdjacentCellExists(
    const tarch::la::Vector<DIMENSIONS, int>& vertexLattice,
    const int                                 cellsPerAxisOnLevel,
    const std::bitset<DIMENSIONS>&            periodicBoundaries,
    const CellExists&                         cellExists
  ) {
    for (int adjacencyEntry = 0; adjacencyEntry < peano4::CellsPerVertex; adjacencyEntry++) {
      const auto adjacentCell =
        getAdjacentCellOfVertex(vertexLattice, adjacencyEntry, cellsPerAxisOnLevel, periodicBoundaries);
      if (adjacentCell.isInsideDomain and not cellExists(adjacentCell.lattice)) {
        return false;
      }
    }
    return true;
  }
} // namespace

peano4::topology::Tree::Tree(
  const int                                    rank,
  const tarch::la::Vector<DIMENSIONS, double>& domainOffset,
  const tarch::la::Vector<DIMENSIONS, double>& domainSize,
  const std::bitset<DIMENSIONS>&               periodicBoundaries
) :
  _rank(rank),
  _domainOffset(domainOffset),
  _domainSize(domainSize),
  _periodicBoundaries(periodicBoundaries) {}

int
peano4::topology::Tree::validateAndGetMaxLevel(const int depth, const RefinementPlan& refinementPlan) {
  if (depth < 0) {
    tarch::terminateWithError(
      "Terminated because the grid depth is " + std::to_string(depth) + ". Choose a non-negative grid depth"
    );
  }
  if (refinementPlan.size() > static_cast<std::size_t>(std::numeric_limits<int>::max() - depth)) {
    tarch::terminateWithError(
      "Terminated because the refinement plan with " + std::to_string(refinementPlan.size())
      + " levels below grid depth " + std::to_string(depth) + " exceeds the level range of the tree"
    );
  }

  const int              maxLevel             = depth + static_cast<int>(refinementPlan.size());
  constexpr std::int64_t MaxLatticeCoordinate = (std::int64_t{1} << LatticeKeyBitsPerAxis) - 1;
  std::int64_t           cellsPerAxisOnMaxLevel{1};
  for (int level = 0; level < maxLevel; level++) {
    if (cellsPerAxisOnMaxLevel > MaxLatticeCoordinate / SubdivisionFactor) {
      tarch::terminateWithError(
        "Terminated because the number of cells per axis on the finest grid level " + std::to_string(maxLevel)
        + " exceeds the coordinate range of the tree. Reduce the finest grid level"
      );
    }
    cellsPerAxisOnMaxLevel *= SubdivisionFactor;
  }
  return maxLevel;
}

void
peano4::topology::Tree::buildRegularGrid(
  const int                     depth,
  const int                     spawnLevel,
  const int                     numberOfRanks,
  const RefinementPlan&         refinementPlan,
  const std::vector<int>* const ownersOfBlocks
) {
  ASSERTION(spawnLevel >= 0 and spawnLevel <= depth, spawnLevel, depth);
  ASSERTION(numberOfRanks >= 1, numberOfRanks);
  const int maxLevel = validateAndGetMaxLevel(depth, refinementPlan);

  _depth                       = depth;
  _spawnLevel                  = spawnLevel;
  _denseBoundaryLevel          = depth;
  const int denseBoundaryLevel = _denseBoundaryLevel;
  const int wholeLevelsUpTo    = numberOfRanks > 1 ? spawnLevel : depth;
  _cellsPerAxisOfLevel.resize(maxLevel + 1);
  for (int level = 0; level <= maxLevel; level++) {
    _cellsPerAxisOfLevel[level] = peano4::topology::getCellsPerAxis(level);
  }
  _surroundedVertices.clear();
  _surroundedVerticesDerived = false;
  assignBuildFlagKeys(refinementPlan);
  derivePlanRefinedCellKeys(refinementPlan);
  _topologyNodes.clear();
  _localBlockKeys.clear();
  _ownerOfSpawnCell.clear();
  _blockSlotOfSpawnCell.clear();
  _blockLatticeOfSlot.clear();
  _materialisesWholeDomain = numberOfRanks <= 1;
  if (numberOfRanks > 1) {
    constexpr int    OwnershipPlanHeaderSize = 2;
    constexpr int    TopologyNodeStride      = 3;
    std::vector<int> derivedOwnershipPlan;
    if (ownersOfBlocks == nullptr) {
      derivedOwnershipPlan = deriveBalancedBlockOwners(depth, numberOfRanks, refinementPlan);
    }
    const auto& ownershipPlan = ownersOfBlocks == nullptr ? derivedOwnershipPlan : *ownersOfBlocks;
    if (
      ownershipPlan.size() < OwnershipPlanHeaderSize or ownershipPlan[0] != OwnershipPlanMarker or ownershipPlan[1] < 1
      or ownershipPlan.size()
        != OwnershipPlanHeaderSize + static_cast<std::size_t>(ownershipPlan[1]) * TopologyNodeStride
    ) {
      tarch::terminateWithError(
        "Terminated because the rank ownership plan with " + std::to_string(ownershipPlan.size())
        + " entries has an invalid header or length"
      );
    }
    const auto numberOfTopologyNodes = ownershipPlan[1];
    _topologyNodes.resize(numberOfTopologyNodes);
    for (int nodeIndex = 0; nodeIndex < numberOfTopologyNodes; nodeIndex++) {
      const auto planOffset    = OwnershipPlanHeaderSize + nodeIndex * TopologyNodeStride;
      const auto firstOwner    = ownershipPlan[planOffset];
      const auto lastOwner     = ownershipPlan[planOffset + 1];
      const auto childrenBlock = ownershipPlan[planOffset + 2];
      const bool childrenAreValid =
        childrenBlock == -1 or (childrenBlock > nodeIndex and childrenBlock <= numberOfTopologyNodes - ChildrenPerCell);
      if (firstOwner < 0 or firstOwner > lastOwner or lastOwner >= numberOfRanks or not childrenAreValid) {
        tarch::terminateWithError(
          "Terminated because node " + std::to_string(nodeIndex)
          + " of the rank ownership plan covers the invalid rank range from " + std::to_string(firstOwner) + " to "
          + std::to_string(lastOwner) + " for " + std::to_string(numberOfRanks)
          + " ranks or lists its children from the invalid node " + std::to_string(childrenBlock)
        );
      }
      _topologyNodes[nodeIndex] = {firstOwner, lastOwner, childrenBlock};
    }

    const int    blocksPerAxis       = getCellsPerAxisOfLevel(spawnLevel);
    std::int64_t numberOfSpawnBlocks = 1;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      numberOfSpawnBlocks *= blocksPerAxis;
    }
    for (std::int64_t blockNumber = 0; blockNumber < numberOfSpawnBlocks; blockNumber++) {
      tarch::la::Vector<DIMENSIONS, int> blockLattice(0);
      auto                               remainingIndex = blockNumber;
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        blockLattice(axis) = static_cast<int>(remainingIndex % blocksPerAxis);
        remainingIndex /= blocksPerAxis;
      }
      const auto topologyNode = getTopologyNodeAt(spawnLevel, blockLattice);
      const bool blockIsOwned = topologyNode >= 0 and _topologyNodes[topologyNode].firstOwner <= _rank
        and _rank <= _topologyNodes[topologyNode].lastOwner;
      if (not blockIsOwned) {
        continue;
      }
      // Stores the neighbour blocks too, because cells at the edge of an own block look up their neighbours there.
      for (int neighbourNumber = 0; neighbourNumber < peano4::CellsPerNeighbourhood; neighbourNumber++) {
        tarch::la::Vector<DIMENSIONS, int> neighbourLattice(0);
        int                                remainingNeighbour = neighbourNumber;
        bool                               isInsideDomain     = true;
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          int coordinate = blockLattice(axis) + remainingNeighbour % peano4::CellsPerAxisOfNeighbourhood - 1;
          remainingNeighbour /= peano4::CellsPerAxisOfNeighbourhood;
          if (_periodicBoundaries[axis]) {
            coordinate = (coordinate + blocksPerAxis) % blocksPerAxis;
          }
          isInsideDomain         = isInsideDomain and coordinate >= 0 and coordinate < blocksPerAxis;
          neighbourLattice(axis) = coordinate;
        }
        if (isInsideDomain) {
          _localBlockKeys.insert(serialiseLatticeKey(neighbourLattice));
        }
      }
    }
  }
  std::vector<peano4::grid::LatticeIndexMap> flaggedVertexKeys(refinementPlan.size());
  for (std::size_t planLevel = 0; planLevel < refinementPlan.size(); planLevel++) {
    ASSERTION(not refinementPlan[planLevel].empty(), planLevel);
    flaggedVertexKeys[planLevel].reserve(refinementPlan[planLevel].size());
#if PEANO_ASSERTIONS
    const int cellsPerAxisOnPlanLevel = getCellsPerAxisOfLevel(depth + static_cast<int>(planLevel));
#endif
    for (const auto& flaggedVertex : refinementPlan[planLevel]) {
#if PEANO_ASSERTIONS
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        ASSERTION(
          flaggedVertex(axis) >= 0 and flaggedVertex(axis) <= cellsPerAxisOnPlanLevel
            and (not _periodicBoundaries[axis] or flaggedVertex(axis) < cellsPerAxisOnPlanLevel),
          planLevel,
          axis,
          flaggedVertex(axis),
          cellsPerAxisOnPlanLevel
        );
      }
#endif
      flaggedVertexKeys[planLevel].insert(serialiseLatticeKey(flaggedVertex), 0);
    }
  }
  const auto isFlaggedVertex = [&flaggedVertexKeys,
                                depth](const int level, const tarch::la::Vector<DIMENSIONS, int>& vertexLattice) {
    const int planLevel = level - depth;
    return planLevel >= 0 and planLevel < static_cast<int>(flaggedVertexKeys.size())
      and flaggedVertexKeys[planLevel].find(serialiseLatticeKey(vertexLattice))
      != peano4::grid::LatticeIndexMap::NoEntry;
  };

  _cellLevelOffsets.assign(maxLevel + 2, 0);
  _vertexLevelOffsets.assign(maxLevel + 2, 0);
  _faceLevelOffsets.assign(maxLevel + 2, 0);
  _sparseCellIndexOfLattice.assign(maxLevel - denseBoundaryLevel, {});
  _sparseVertexIndexOfLattice.assign(maxLevel - denseBoundaryLevel, {});
  _sparseFaceIndexOfLattice.assign(maxLevel - denseBoundaryLevel, {});

  std::int64_t numberOfCells    = 0;
  std::int64_t numberOfVertices = 0;
  std::int64_t numberOfFaces    = 0;
  for (int level = 0; level <= wholeLevelsUpTo; level++) {
    _cellLevelOffsets[level]   = static_cast<int>(numberOfCells);
    _vertexLevelOffsets[level] = static_cast<int>(numberOfVertices);
    _faceLevelOffsets[level]   = static_cast<int>(numberOfFaces);

    const std::int64_t cellsPerAxisOnLevel     = getCellsPerAxisOfLevel(level);
    std::int64_t       numberOfCellsOnLevel    = 1;
    std::int64_t       numberOfVerticesOnLevel = 1;
    std::int64_t       facesPerNormalOnLevel   = cellsPerAxisOnLevel + 1;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      numberOfCellsOnLevel *= cellsPerAxisOnLevel;
      numberOfVerticesOnLevel *= cellsPerAxisOnLevel + 1;
      if (axis > 0) {
        facesPerNormalOnLevel *= cellsPerAxisOnLevel;
      }
    }
    numberOfCells += numberOfCellsOnLevel;
    numberOfVertices += numberOfVerticesOnLevel;
    numberOfFaces += DIMENSIONS * facesPerNormalOnLevel;

    if (
      numberOfCells > std::numeric_limits<int>::max() or numberOfVertices > std::numeric_limits<int>::max()
      or numberOfFaces > std::numeric_limits<int>::max()
    ) {
      tarch::terminateWithError(
        "Terminated because the regular grid of depth " + std::to_string(depth)
        + " exceeds the 32-bit index range of the tree"
      );
    }
  }
  _cellLevelOffsets[wholeLevelsUpTo + 1]   = static_cast<int>(numberOfCells);
  _vertexLevelOffsets[wholeLevelsUpTo + 1] = static_cast<int>(numberOfVertices);
  _faceLevelOffsets[wholeLevelsUpTo + 1]   = static_cast<int>(numberOfFaces);

  _cells.resize(numberOfCells);
  _vertices.resize(numberOfVertices);

  _levelLocalIndexOfCoordinate.assign(depth + 1, {});
  const auto buildInterleaveTable = [this](const int level, const int numberOfDigits) {
    int entriesPerAxis = 1;
    for (int digit = 0; digit < numberOfDigits; digit++) {
      entriesPerAxis *= SubdivisionFactor;
    }
    auto& indexOfCoordinate = _levelLocalIndexOfCoordinate[level];
    indexOfCoordinate.assign(static_cast<std::size_t>(DIMENSIONS) * entriesPerAxis, 0);
    int axisStride = 1;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      for (int coordinate = 0; coordinate < entriesPerAxis; coordinate++) {
        int levelLocalIndex     = 0;
        int digitWeight         = axisStride;
        int remainingCoordinate = coordinate;
        for (int digit = 0; digit < numberOfDigits; digit++) {
          levelLocalIndex += (remainingCoordinate % SubdivisionFactor) * digitWeight;
          remainingCoordinate /= SubdivisionFactor;
          digitWeight *= ChildrenPerCell;
        }
        indexOfCoordinate[static_cast<std::size_t>(axis) * entriesPerAxis + coordinate] = levelLocalIndex;
      }
      axisStride *= SubdivisionFactor;
    }
  };
  for (int level = 0; level <= wholeLevelsUpTo; level++) {
    buildInterleaveTable(level, level);
  }

  for (int level = 0; level <= wholeLevelsUpTo; level++) {
    const int  cellLevelOffset         = _cellLevelOffsets[level];
    const int  vertexLevelOffset       = _vertexLevelOffsets[level];
    const int  faceLevelOffset         = _faceLevelOffsets[level];
    const int  cellsPerAxisOnLevel     = getCellsPerAxisOfLevel(level);
    const int  verticesPerAxisOnLevel  = cellsPerAxisOnLevel + 1;
    const int  numberOfCellsOnLevel    = _cellLevelOffsets[level + 1] - cellLevelOffset;
    const int  numberOfVerticesOnLevel = _vertexLevelOffsets[level + 1] - vertexLevelOffset;
    const int  facesPerNormalOnLevel   = (_faceLevelOffsets[level + 1] - faceLevelOffset) / DIMENSIONS;
    const int  parentLevelOffset       = level > 0 ? _cellLevelOffsets[level - 1] : -1;
    const int  childLevelOffset        = level < wholeLevelsUpTo ? _cellLevelOffsets[level + 1] : -1;
    const bool isFinestStoredLevel     = level == wholeLevelsUpTo;
    const bool isFinestLevel           = level == depth;

    peano4::topology::runChunkedTasks(
      numberOfCellsOnLevel,
      [=, this](const int chunkNumber, const int begin, const int end) {
        static_cast<void>(chunkNumber);
        for (int levelLocalIndex = begin; levelLocalIndex < end; levelLocalIndex++) {
          auto& cell         = _cells[cellLevelOffset + levelLocalIndex];
          cell.level         = level;
          cell.parent        = level > 0 ? parentLevelOffset + levelLocalIndex / ChildrenPerCell : -1;
          cell.childrenBlock = isFinestStoredLevel ? -1 : childLevelOffset + levelLocalIndex * ChildrenPerCell;

          tarch::la::Vector<DIMENSIONS, int> lattice(0);
          int                                remainingDigits = levelLocalIndex;
          int                                axisStride      = 1;
          for (int digit = 0; digit < level; digit++) {
            int linearisedChildPosition = remainingDigits % ChildrenPerCell;
            remainingDigits /= ChildrenPerCell;
            for (int axis = 0; axis < DIMENSIONS; axis++) {
              lattice(axis) += (linearisedChildPosition % SubdivisionFactor) * axisStride;
              linearisedChildPosition /= SubdivisionFactor;
            }
            axisStride *= SubdivisionFactor;
          }
          cell.lattice   = lattice;
          cell.ownerRank = getOwnerOfCellAt(level, lattice);

          for (int vertexNumber = 0; vertexNumber < peano4::VerticesPerCell; vertexNumber++) {
            const auto cornerLattice =
              getCornerLatticeOfCell(lattice, vertexNumber, cellsPerAxisOnLevel, _periodicBoundaries);
            int rowMajorIndex = 0;
            int rowStride     = 1;
            for (int axis = 0; axis < DIMENSIONS; axis++) {
              rowMajorIndex += cornerLattice(axis) * rowStride;
              rowStride *= verticesPerAxisOnLevel;
            }
            cell.vertexIndices[vertexNumber] = vertexLevelOffset + rowMajorIndex;
          }

          for (int faceNumber = 0; faceNumber < peano4::FacesPerCell; faceNumber++) {
            const int normal          = faceNumber % DIMENSIONS;
            int       planeCoordinate = lattice(normal) + (faceNumber >= DIMENSIONS ? 1 : 0);
            if (_periodicBoundaries[normal] and planeCoordinate == cellsPerAxisOnLevel) {
              planeCoordinate = 0;
            }
            int rowMajorIndex = 0;
            int rowStride     = 1;
            for (int axis = 0; axis < DIMENSIONS; axis++) {
              rowMajorIndex += (axis == normal ? planeCoordinate : lattice(axis)) * rowStride;
              rowStride *= axis == normal ? verticesPerAxisOnLevel : cellsPerAxisOnLevel;
            }
            cell.faceIndices[faceNumber] = faceLevelOffset + normal * facesPerNormalOnLevel + rowMajorIndex;
          }
        }
      }
    );

    peano4::topology::runChunkedTasks(
      numberOfVerticesOnLevel,
      [=, this](const int chunkNumber, const int begin, const int end) {
        static_cast<void>(chunkNumber);
        for (int levelLocalIndex = begin; levelLocalIndex < end; levelLocalIndex++) {
          auto& vertex = _vertices[vertexLevelOffset + levelLocalIndex];

          tarch::la::Vector<DIMENSIONS, int> lattice(0);
          int                                remainingIndex = levelLocalIndex;
          for (int axis = 0; axis < DIMENSIONS; axis++) {
            lattice(axis) = remainingIndex % verticesPerAxisOnLevel;
            remainingIndex /= verticesPerAxisOnLevel;
          }

          vertex.level = level;
          if (isFinestLevel) {
            vertex.setState(peano4::grid::GridVertex::State::Unrefined);
          } else {
            vertex.setState(peano4::grid::GridVertex::State::Refined);
          }

#if PEANO_DEBUG
          for (int axis = 0; axis < DIMENSIONS; axis++) {
            vertex.setX(axis, _domainOffset(axis) + lattice(axis) * _domainSize(axis) / cellsPerAxisOnLevel);
          }
#endif
        }
      }
    );
  }

  if (wholeLevelsUpTo < depth) {
    const int firstSpawnCell = _cellLevelOffsets[wholeLevelsUpTo];
    const int spawnCellEnd   = _cellLevelOffsets[wholeLevelsUpTo + 1];
    _blockSlotOfSpawnCell.assign(spawnCellEnd - firstSpawnCell, -1);
    _ownerOfSpawnCell.assign(spawnCellEnd - firstSpawnCell, -1);
    for (int cellIndex = firstSpawnCell; cellIndex < spawnCellEnd; cellIndex++) {
      if (not isSplitBlockAt(_cells[cellIndex].lattice)) {
        _ownerOfSpawnCell[cellIndex - firstSpawnCell] = _cells[cellIndex].ownerRank;
      }
      if (_localBlockKeys.contains(serialiseLatticeKey(_cells[cellIndex].lattice))) {
        _blockSlotOfSpawnCell[cellIndex - firstSpawnCell] = static_cast<int>(_blockLatticeOfSlot.size());
        _blockLatticeOfSlot.push_back(_cells[cellIndex].lattice);
      }
    }
    const auto numberOfBlocks = static_cast<std::int64_t>(_blockLatticeOfSlot.size());
    for (int level = wholeLevelsUpTo + 1; level <= depth; level++) {
      _cellLevelOffsets[level]                  = static_cast<int>(numberOfCells);
      _vertexLevelOffsets[level]                = static_cast<int>(numberOfVertices);
      _faceLevelOffsets[level]                  = static_cast<int>(numberOfFaces);
      const std::int64_t cellsPerAxisOfBlock    = getCellsPerAxisOfBlock(level);
      std::int64_t       cellsPerBlock          = 1;
      std::int64_t       verticesPerBlock       = 1;
      std::int64_t       facesPerNormalPerBlock = cellsPerAxisOfBlock + 1;
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        cellsPerBlock *= cellsPerAxisOfBlock;
        verticesPerBlock *= cellsPerAxisOfBlock + 1;
        if (axis > 0) {
          facesPerNormalPerBlock *= cellsPerAxisOfBlock;
        }
      }
      numberOfCells += numberOfBlocks * cellsPerBlock;
      numberOfVertices += numberOfBlocks * verticesPerBlock;
      numberOfFaces += DIMENSIONS * numberOfBlocks * facesPerNormalPerBlock;
      if (
        numberOfCells > std::numeric_limits<int>::max() or numberOfVertices > std::numeric_limits<int>::max()
        or numberOfFaces > std::numeric_limits<int>::max()
      ) {
        tarch::terminateWithError(
          "Terminated because the regular grid of depth " + std::to_string(depth)
          + " exceeds the 32-bit index range of the tree"
        );
      }
      buildInterleaveTable(level, level - wholeLevelsUpTo);
    }
    _cellLevelOffsets[depth + 1]   = static_cast<int>(numberOfCells);
    _vertexLevelOffsets[depth + 1] = static_cast<int>(numberOfVertices);
    _faceLevelOffsets[depth + 1]   = static_cast<int>(numberOfFaces);
    _cells.resize(numberOfCells);
    _vertices.resize(numberOfVertices);

    for (int cellIndex = firstSpawnCell; cellIndex < spawnCellEnd; cellIndex++) {
      const int blockSlot = _blockSlotOfSpawnCell[cellIndex - firstSpawnCell];
      if (blockSlot >= 0) {
        _cells[cellIndex].childrenBlock = _cellLevelOffsets[wholeLevelsUpTo + 1] + blockSlot * ChildrenPerCell;
      }
    }

    for (int level = wholeLevelsUpTo + 1; level <= depth; level++) {
      const int cellsPerAxisOfBlock    = getCellsPerAxisOfBlock(level);
      const int cellsPerAxisOnLevel    = getCellsPerAxisOfLevel(level);
      int       cellsPerBlock          = 1;
      int       verticesPerBlock       = 1;
      int       facesPerNormalPerBlock = cellsPerAxisOfBlock + 1;
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        cellsPerBlock *= cellsPerAxisOfBlock;
        verticesPerBlock *= cellsPerAxisOfBlock + 1;
        if (axis > 0) {
          facesPerNormalPerBlock *= cellsPerAxisOfBlock;
        }
      }
      const auto numberOfBlocksOnLevel = static_cast<int>(numberOfBlocks);
      const int  faceLevelOffset       = _faceLevelOffsets[level];
      const int  cellLevelOffset       = _cellLevelOffsets[level];
      const int  vertexLevelOffset     = _vertexLevelOffsets[level];
      const int  parentLevelOffset     = _cellLevelOffsets[level - 1];
      const int  childLevelOffset      = level < depth ? _cellLevelOffsets[level + 1] : -1;
      const int  numberOfDigits        = level - wholeLevelsUpTo;
      const bool isFinestLevel         = level == depth;
      const auto numberOfCellsOnLevel  = static_cast<int>(numberOfBlocks * cellsPerBlock);

      // Fills the cells in parallel because every cell follows in closed form from its block and its
      // position in the block.
      peano4::topology::runChunkedTasks(
        numberOfCellsOnLevel,
        [=, this](const int chunkNumber, const int begin, const int end) {
          static_cast<void>(chunkNumber);
          for (int levelLocalIndex = begin; levelLocalIndex < end; levelLocalIndex++) {
            const int   blockSlot       = levelLocalIndex / cellsPerBlock;
            const int   blockLocalIndex = levelLocalIndex % cellsPerBlock;
            const auto& blockLattice    = _blockLatticeOfSlot[blockSlot];
            auto&       cell            = _cells[cellLevelOffset + levelLocalIndex];
            cell.level                  = level;

            tarch::la::Vector<DIMENSIONS, int> blockLocalLattice(0);
            int                                remainingDigits = blockLocalIndex;
            int                                axisStride      = 1;
            for (int digit = 0; digit < numberOfDigits; digit++) {
              int linearisedChildPosition = remainingDigits % ChildrenPerCell;
              remainingDigits /= ChildrenPerCell;
              for (int axis = 0; axis < DIMENSIONS; axis++) {
                blockLocalLattice(axis) += (linearisedChildPosition % SubdivisionFactor) * axisStride;
                linearisedChildPosition /= SubdivisionFactor;
              }
              axisStride *= SubdivisionFactor;
            }
            for (int axis = 0; axis < DIMENSIONS; axis++) {
              cell.lattice(axis) = blockLattice(axis) * cellsPerAxisOfBlock + blockLocalLattice(axis);
            }
            cell.parent = numberOfDigits == 1
              ? firstSpawnCell + getInterleavedIndex(wholeLevelsUpTo, blockLattice)
              : parentLevelOffset + blockSlot * (cellsPerBlock / ChildrenPerCell) + blockLocalIndex / ChildrenPerCell;
            cell.childrenBlock =
              isFinestLevel ? -1 : childLevelOffset + (blockSlot * cellsPerBlock + blockLocalIndex) * ChildrenPerCell;
            cell.ownerRank = getOwnerOfCellAt(level, cell.lattice);

            bool touchesBlockBoundary = false;
            for (int axis = 0; axis < DIMENSIONS; axis++) {
              touchesBlockBoundary = touchesBlockBoundary or blockLocalLattice(axis) == 0
                or blockLocalLattice(axis) == cellsPerAxisOfBlock - 1;
            }
            if (touchesBlockBoundary) {
              for (int vertexNumber = 0; vertexNumber < peano4::VerticesPerCell; vertexNumber++) {
                cell.vertexIndices[vertexNumber] = getVertexAt(
                  level,
                  getCornerLatticeOfCell(cell.lattice, vertexNumber, cellsPerAxisOnLevel, _periodicBoundaries)
                );
                ASSERTION(cell.vertexIndices[vertexNumber] >= 0, level, levelLocalIndex, vertexNumber);
              }
              for (int faceNumber = 0; faceNumber < peano4::FacesPerCell; faceNumber++) {
                const int normal      = faceNumber % DIMENSIONS;
                auto      faceLattice = cell.lattice;
                if (faceNumber >= DIMENSIONS) {
                  faceLattice(normal) += 1;
                }
                cell.faceIndices[faceNumber] = getFaceAt(level, normal, faceLattice);
                ASSERTION(cell.faceIndices[faceNumber] >= 0, level, levelLocalIndex, faceNumber);
              }
            } else {
              for (int vertexNumber = 0; vertexNumber < peano4::VerticesPerCell; vertexNumber++) {
                int rowMajorIndex = 0;
                int rowStride     = 1;
                for (int axis = 0; axis < DIMENSIONS; axis++) {
                  rowMajorIndex += (blockLocalLattice(axis) + ((vertexNumber >> axis) & 1)) * rowStride;
                  rowStride *= cellsPerAxisOfBlock + 1;
                }
                cell.vertexIndices[vertexNumber] = vertexLevelOffset + blockSlot * verticesPerBlock + rowMajorIndex;
              }
              for (int faceNumber = 0; faceNumber < peano4::FacesPerCell; faceNumber++) {
                const int normal        = faceNumber % DIMENSIONS;
                int       rowMajorIndex = 0;
                int       rowStride     = 1;
                for (int axis = 0; axis < DIMENSIONS; axis++) {
                  const int sideOffset = (axis == normal and faceNumber >= DIMENSIONS) ? 1 : 0;
                  rowMajorIndex += (blockLocalLattice(axis) + sideOffset) * rowStride;
                  rowStride *= axis == normal ? cellsPerAxisOfBlock + 1 : cellsPerAxisOfBlock;
                }
                cell.faceIndices[faceNumber] = faceLevelOffset
                  + (normal * numberOfBlocksOnLevel + blockSlot) * facesPerNormalPerBlock + rowMajorIndex;
              }
#if PEANO_ASSERTIONS
              const auto firstCornerLattice =
                getCornerLatticeOfCell(cell.lattice, 0, cellsPerAxisOnLevel, _periodicBoundaries);
              ASSERTION(cell.vertexIndices[0] == getVertexAt(level, firstCornerLattice), level, levelLocalIndex);
#endif
              ASSERTION(cell.faceIndices[0] == getFaceAt(level, 0, cell.lattice), level, levelLocalIndex);
            }
          }
        }
      );

      peano4::topology::runChunkedTasks(
        static_cast<int>(numberOfBlocks * verticesPerBlock),
        [=, this](const int chunkNumber, const int begin, const int end) {
          static_cast<void>(chunkNumber);
          for (int slotNumber = begin; slotNumber < end; slotNumber++) {
            const int                          blockSlot      = slotNumber / verticesPerBlock;
            int                                remainingIndex = slotNumber % verticesPerBlock;
            tarch::la::Vector<DIMENSIONS, int> vertexLattice(0);
            for (int axis = 0; axis < DIMENSIONS; axis++) {
              vertexLattice(axis) =
                _blockLatticeOfSlot[blockSlot](axis) * cellsPerAxisOfBlock + remainingIndex % (cellsPerAxisOfBlock + 1);
              remainingIndex /= cellsPerAxisOfBlock + 1;
            }
            auto& vertex = _vertices[vertexLevelOffset + slotNumber];
            vertex.level = level;
            if (getVertexAt(level, vertexLattice) != vertexLevelOffset + slotNumber) {
              // Skips a vertex on a block boundary that a lower block owns, because every vertex belongs to exactly one
              // block.
              continue;
            }
            if (isFinestLevel) {
              vertex.setState(peano4::grid::GridVertex::State::Unrefined);
            } else {
              vertex.setState(peano4::grid::GridVertex::State::Refined);
            }
#if PEANO_DEBUG
            // Wraps the coordinate of a periodic boundary vertex to the lower boundary because its slot
            // lies in the last block.
            for (int axis = 0; axis < DIMENSIONS; axis++) {
              const int wrappedCoordinate =
                (_periodicBoundaries[axis] and vertexLattice(axis) == cellsPerAxisOnLevel) ? 0 : vertexLattice(axis);
              vertex.setX(axis, _domainOffset(axis) + wrappedCoordinate * _domainSize(axis) / cellsPerAxisOnLevel);
            }
#endif
          }
        }
      );
    }
  }

  if (not refinementPlan.empty()) {
    // Skips a flag outside the materialised blocks of a partitioned rank because it belongs to another rank.
    for (const auto& flaggedVertex : refinementPlan[0]) {
      const int vertexIndex = getVertexAt(depth, flaggedVertex);
      if (vertexIndex >= 0) {
        _vertices[vertexIndex].setState(peano4::grid::GridVertex::State::Refined);
      }
    }
  }

  if (maxLevel == denseBoundaryLevel) {
    _numberOfFaces = static_cast<int>(numberOfFaces);
    return;
  }

  std::vector<int> refinedCells;
  {
    const int cellsPerAxisOnBaseDepth = getCellsPerAxisOfLevel(depth);
    for (const auto& flaggedVertex : refinementPlan[0]) {
      for (int adjacencyEntry = 0; adjacencyEntry < peano4::CellsPerVertex; adjacencyEntry++) {
        const auto adjacentCell =
          getAdjacentCellOfVertex(flaggedVertex, adjacencyEntry, cellsPerAxisOnBaseDepth, _periodicBoundaries);
        if (adjacentCell.isInsideDomain and isLocalBlockOfCell(depth, adjacentCell.lattice)) {
          refinedCells.push_back(getCellAt(depth, adjacentCell.lattice));
        }
      }
    }
    std::sort(refinedCells.begin(), refinedCells.end());
    refinedCells.erase(std::unique(refinedCells.begin(), refinedCells.end()), refinedCells.end());
  }

  for (int level = denseBoundaryLevel + 1; level <= maxLevel; level++) {
    const int sparseLevelIndex    = level - denseBoundaryLevel - 1;
    const int cellsPerAxisOnLevel = getCellsPerAxisOfLevel(level);
    const int firstCellOnLevel    = static_cast<int>(_cells.size());
    _cellLevelOffsets[level]      = firstCellOnLevel;
    _vertexLevelOffsets[level]    = static_cast<int>(_vertices.size());
    _faceLevelOffsets[level]      = static_cast<int>(numberOfFaces);

    auto& cellIndexOfLattice   = _sparseCellIndexOfLattice[sparseLevelIndex];
    auto& vertexIndexOfLattice = _sparseVertexIndexOfLattice[sparseLevelIndex];
    auto& faceIndexOfLattice   = _sparseFaceIndexOfLattice[sparseLevelIndex];

    int verticesPerRefinedCell       = 1;
    int facesPerNormalPerRefinedCell = SubdivisionFactor + 1;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      verticesPerRefinedCell *= SubdivisionFactor + 1;
      if (axis > 0) {
        facesPerNormalPerRefinedCell *= SubdivisionFactor;
      }
    }
    cellIndexOfLattice.reserve(refinedCells.size() * ChildrenPerCell);
    vertexIndexOfLattice.reserve(refinedCells.size() * verticesPerRefinedCell);
    for (auto& faceMap : faceIndexOfLattice) {
      faceMap.reserve(refinedCells.size() * facesPerNormalPerRefinedCell);
    }

    _cells.resize(_cells.size() + refinedCells.size() * ChildrenPerCell);
    // Fills the children in parallel because every child follows in closed form from its parent.
    peano4::topology::runChunkedTasks(
      static_cast<int>(refinedCells.size()),
      [=, this, &refinedCells](const int chunkNumber, const int begin, const int end) {
        static_cast<void>(chunkNumber);
        for (int parentNumber = begin; parentNumber < end; parentNumber++) {
          const int parentCellIndex             = refinedCells[parentNumber];
          const int childrenBlock               = firstCellOnLevel + parentNumber * ChildrenPerCell;
          _cells[parentCellIndex].childrenBlock = childrenBlock;
          for (int linearisedChildPosition = 0; linearisedChildPosition < ChildrenPerCell; linearisedChildPosition++) {
            auto& cell          = _cells[childrenBlock + linearisedChildPosition];
            cell.level          = level;
            cell.parent         = parentCellIndex;
            cell.childrenBlock  = -1;
            int remainingDigits = linearisedChildPosition;
            for (int axis = 0; axis < DIMENSIONS; axis++) {
              cell.lattice(axis) =
                _cells[parentCellIndex].lattice(axis) * SubdivisionFactor + remainingDigits % SubdivisionFactor;
              remainingDigits /= SubdivisionFactor;
            }
            cell.ownerRank = getOwnerOfCellAt(level, cell.lattice);
          }
        }
      }
    );
    // Fills the cell, vertex and face maps in three concurrent tasks, each serially in cell order, so every rank
    // gets the same numbering.
    const int                                       firstVertexOnLevel = static_cast<int>(_vertices.size());
    std::vector<tarch::la::Vector<DIMENSIONS, int>> latticeOfNewVertex;
    char                                            cellMapFilled{};
    char                                            vertexMapFilled{};
    char                                            faceMapFilled{};
    tarch::tasking::spawnTask(
      new tarch::tasking::FunctorTask([this, firstCellOnLevel, &cellIndexOfLattice]() {
        for (int cellIndex = firstCellOnLevel; cellIndex < static_cast<int>(_cells.size()); cellIndex++) {
          cellIndexOfLattice.insert(serialiseLatticeKey(_cells[cellIndex].lattice), cellIndex);
        }
      }),
      {},
      {&cellMapFilled}
    );
    tarch::tasking::spawnTask(
      new tarch::tasking::FunctorTask([this,
                                       firstCellOnLevel,
                                       firstVertexOnLevel,
                                       cellsPerAxisOnLevel,
                                       &vertexIndexOfLattice,
                                       &latticeOfNewVertex]() {
        for (int cellIndex = firstCellOnLevel; cellIndex < static_cast<int>(_cells.size()); cellIndex++) {
          auto& cell = _cells[cellIndex];
          for (int vertexNumber = 0; vertexNumber < peano4::VerticesPerCell; vertexNumber++) {
            const auto vertexLattice =
              getCornerLatticeOfCell(cell.lattice, vertexNumber, cellsPerAxisOnLevel, _periodicBoundaries);
            const auto [vertexIndex, isNewVertex] = vertexIndexOfLattice.insert(
              serialiseLatticeKey(vertexLattice),
              firstVertexOnLevel + static_cast<int>(latticeOfNewVertex.size())
            );
            if (isNewVertex) {
              latticeOfNewVertex.push_back(vertexLattice);
            }
            cell.vertexIndices[vertexNumber] = vertexIndex;
          }
        }
      }),
      {},
      {&vertexMapFilled}
    );
    tarch::tasking::spawnTask(
      new tarch::tasking::FunctorTask(
        [this, firstCellOnLevel, cellsPerAxisOnLevel, &faceIndexOfLattice, &numberOfFaces]() {
          for (int cellIndex = firstCellOnLevel; cellIndex < static_cast<int>(_cells.size()); cellIndex++) {
            auto& cell = _cells[cellIndex];
            for (int faceNumber = 0; faceNumber < peano4::FacesPerCell; faceNumber++) {
              const int normal      = faceNumber % DIMENSIONS;
              auto      faceLattice = cell.lattice;
              if (faceNumber >= DIMENSIONS) {
                faceLattice(normal) += 1;
              }
              if (_periodicBoundaries[normal] and faceLattice(normal) == cellsPerAxisOnLevel) {
                faceLattice(normal) = 0;
              }
              const auto [faceIndex, isNewFace] =
                faceIndexOfLattice[normal].insert(serialiseLatticeKey(faceLattice), static_cast<int>(numberOfFaces));
              if (isNewFace) {
                numberOfFaces++;
              }
              cell.faceIndices[faceNumber] = faceIndex;
            }
          }
        }
      ),
      {},
      {&faceMapFilled}
    );

    const auto isPersistentVertex = [&](const tarch::la::Vector<DIMENSIONS, int>& vertexLattice) {
      return everyAdjacentCellExists(
        vertexLattice,
        cellsPerAxisOnLevel,
        _periodicBoundaries,
        [&](const tarch::la::Vector<DIMENSIONS, int>& cellLattice) { return cellExistsInPlan(level, cellLattice); }
      );
    };

    {
      std::array<void*, 2> classifyDependencies{&cellMapFilled, &vertexMapFilled};
      tarch::tasking::waitForDependencies(classifyDependencies);
    }
    // Classifies the new vertices in parallel because their slots are disjoint.
    _vertices.resize(_vertices.size() + latticeOfNewVertex.size());
    peano4::topology::runChunkedTasks(
      static_cast<int>(latticeOfNewVertex.size()),
      [&](const int chunkNumber, const int begin, const int end) {
        static_cast<void>(chunkNumber);
        for (int newVertexNumber = begin; newVertexNumber < end; newVertexNumber++) {
          const auto&              vertexLattice = latticeOfNewVertex[newVertexNumber];
          peano4::grid::GridVertex vertex{};
          vertex.level         = level;
          const bool isFlagged = isFlaggedVertex(level, vertexLattice);
          if (not isPersistentVertex(vertexLattice)) {
            ASSERTION(not isFlagged, level);
            vertex.setState(peano4::grid::GridVertex::State::HangingVertex);
          } else if (isFlagged) {
            vertex.setState(peano4::grid::GridVertex::State::Refined);
          } else {
            vertex.setState(peano4::grid::GridVertex::State::Unrefined);
          }
#if PEANO_DEBUG
          for (int axis = 0; axis < DIMENSIONS; axis++) {
            vertex.setX(axis, _domainOffset(axis) + vertexLattice(axis) * _domainSize(axis) / cellsPerAxisOnLevel);
          }
#endif
          _vertices[firstVertexOnLevel + newVertexNumber] = vertex;
        }
      }
    );

    tarch::tasking::waitForDependency(&faceMapFilled);

    if (level < maxLevel) {
#if PEANO_ASSERTIONS
      if (level >= depth) {
        for (const auto& flaggedVertex : refinementPlan[level - depth]) {
          const auto flaggedVertexIndex = vertexIndexOfLattice.find(serialiseLatticeKey(flaggedVertex));
          // Refines a flagged vertex only inside the materialised blocks of a partitioned rank because
          // the lookup returns -1 outside them.
          ASSERTION(flaggedVertexIndex >= 0 or not _materialisesWholeDomain, level);
          if (flaggedVertexIndex >= 0) {
            ASSERTION(_vertices[flaggedVertexIndex].getState() == peano4::grid::GridVertex::State::Refined, level);
          }
        }
      }
#endif
      std::vector<int> refinedCellsOnLevel;
      for (int cellIndex = firstCellOnLevel; cellIndex < static_cast<int>(_cells.size()); cellIndex++) {
        const auto& cell = _cells[cellIndex];
        for (int vertexNumber = 0; vertexNumber < peano4::VerticesPerCell; vertexNumber++) {
          if (_vertices[cell.vertexIndices[vertexNumber]].getState() == peano4::grid::GridVertex::State::Refined) {
            refinedCellsOnLevel.push_back(cellIndex);
            break;
          }
        }
      }
      refinedCells = std::move(refinedCellsOnLevel);
    }

    if (
      static_cast<std::int64_t>(_cells.size()) > std::numeric_limits<int>::max()
      or static_cast<std::int64_t>(_vertices.size()) > std::numeric_limits<int>::max()
      or numberOfFaces > std::numeric_limits<int>::max()
    ) {
      tarch::terminateWithError(
        "Terminated because the adaptive grid over depth " + std::to_string(depth)
        + " exceeds the 32-bit index range of the tree"
      );
    }
  }

  _cellLevelOffsets[maxLevel + 1]   = static_cast<int>(_cells.size());
  _vertexLevelOffsets[maxLevel + 1] = static_cast<int>(_vertices.size());
  _faceLevelOffsets[maxLevel + 1]   = static_cast<int>(numberOfFaces);
  _numberOfFaces                    = static_cast<int>(numberOfFaces);
}

std::vector<peano4::grid::LatticeIndexMap>
peano4::topology::Tree::deriveRefinedCellKeyTables(
  const int                      depth,
  const std::bitset<DIMENSIONS>& periodicBoundaries,
  const RefinementPlan&          refinementPlan
) {
  std::vector<peano4::grid::LatticeIndexMap> refinedCellKeyTables(refinementPlan.size());
  if (refinementPlan.empty()) {
    return refinedCellKeyTables;
  }

  std::vector<peano4::grid::LatticeIndexMap> flaggedVertexKeys(refinementPlan.size());
  for (std::size_t planLevel = 0; planLevel < refinementPlan.size(); planLevel++) {
    flaggedVertexKeys[planLevel].reserve(refinementPlan[planLevel].size());
    for (const auto& flaggedVertex : refinementPlan[planLevel]) {
      flaggedVertexKeys[planLevel].insert(serialiseLatticeKey(flaggedVertex), 0);
    }
  }
  const auto hasFlaggedCorner =
    [&](const int level, const int cellsPerAxisOnLevel, const tarch::la::Vector<DIMENSIONS, int>& cellLattice) {
      for (int vertexNumber = 0; vertexNumber < peano4::VerticesPerCell; vertexNumber++) {
        const auto cornerLattice =
          getCornerLatticeOfCell(cellLattice, vertexNumber, cellsPerAxisOnLevel, periodicBoundaries);
        if (
          flaggedVertexKeys[level - depth].find(serialiseLatticeKey(cornerLattice))
          != peano4::grid::LatticeIndexMap::NoEntry
        ) {
          return true;
        }
      }
      return false;
    };

  const int cellsPerAxisOnBaseDepth = peano4::topology::getCellsPerAxis(depth);
  auto&     refinedOnBaseDepth      = refinedCellKeyTables[0];
  refinedOnBaseDepth.reserve(refinementPlan[0].size() * peano4::CellsPerVertex);
  std::vector<tarch::la::Vector<DIMENSIONS, int>> refinedOnCoarserLevel;
  for (const auto& flaggedVertex : refinementPlan[0]) {
    for (int adjacencyEntry = 0; adjacencyEntry < peano4::CellsPerVertex; adjacencyEntry++) {
      const auto adjacentCell =
        getAdjacentCellOfVertex(flaggedVertex, adjacencyEntry, cellsPerAxisOnBaseDepth, periodicBoundaries);
      if (
        adjacentCell.isInsideDomain and refinedOnBaseDepth.insert(serialiseLatticeKey(adjacentCell.lattice), 0).second
      ) {
        refinedOnCoarserLevel.push_back(adjacentCell.lattice);
      }
    }
  }

  for (std::size_t planLevel = 1; planLevel < refinementPlan.size(); planLevel++) {
    const int level               = depth + static_cast<int>(planLevel);
    const int cellsPerAxisOnLevel = peano4::topology::getCellsPerAxis(level);
    refinedCellKeyTables[planLevel].reserve(refinedOnCoarserLevel.size() * ChildrenPerCell);
    std::vector<tarch::la::Vector<DIMENSIONS, int>> refinedOnLevel;
    for (const auto& parentLattice : refinedOnCoarserLevel) {
      for (int linearisedChildPosition = 0; linearisedChildPosition < ChildrenPerCell; linearisedChildPosition++) {
        tarch::la::Vector<DIMENSIONS, int> childLattice(0);
        int                                remainingDigits = linearisedChildPosition;
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          childLattice(axis) = parentLattice(axis) * SubdivisionFactor + remainingDigits % SubdivisionFactor;
          remainingDigits /= SubdivisionFactor;
        }
        if (hasFlaggedCorner(level, cellsPerAxisOnLevel, childLattice)) {
          refinedCellKeyTables[planLevel].insert(serialiseLatticeKey(childLattice), 0);
          refinedOnLevel.push_back(childLattice);
        }
      }
    }
    refinedOnCoarserLevel = std::move(refinedOnLevel);
  }
  return refinedCellKeyTables;
}

void
peano4::topology::Tree::derivePlanRefinedCellKeys(const RefinementPlan& refinementPlan) {
  _planRefinedCellKeys = deriveRefinedCellKeyTables(_depth, _periodicBoundaries, refinementPlan);
}

void
peano4::topology::Tree::assignBuildFlagKeys(const RefinementPlan& refinementPlan) {
  _buildFlagKeys.assign(refinementPlan.size(), {});
  for (std::size_t planLevel = 0; planLevel < refinementPlan.size(); planLevel++) {
    _buildFlagKeys[planLevel].reserve(refinementPlan[planLevel].size());
    for (const auto& flaggedVertex : refinementPlan[planLevel]) {
      _buildFlagKeys[planLevel].insert(serialiseLatticeKey(flaggedVertex), 0);
    }
  }
}

bool
peano4::topology::Tree::cellExistsInPlan(const int level, const tarch::la::Vector<DIMENSIONS, int>& cellLattice) const {
  if (level <= _depth) {
    return true;
  }
  tarch::la::Vector<DIMENSIONS, int> parentLattice(0);
  for (int axis = 0; axis < DIMENSIONS; axis++) {
    parentLattice(axis) = cellLattice(axis) / SubdivisionFactor;
  }
  return isCellRefinedInPlan(level - 1, parentLattice);
}

bool
peano4::topology::Tree::isCellRefinedInPlan(
  const int                                 level,
  const tarch::la::Vector<DIMENSIONS, int>& cellLattice
) const {
  if (level < _depth) {
    return false;
  }
  const auto planLevel = static_cast<std::size_t>(level - _depth);
  return planLevel < _planRefinedCellKeys.size()
    and _planRefinedCellKeys[planLevel].find(serialiseLatticeKey(cellLattice))
    != peano4::grid::LatticeIndexMap::NoEntry;
}

bool
peano4::topology::Tree::hasRefinedGoverningVertex(
  const int                                 level,
  const tarch::la::Vector<DIMENSIONS, int>& vertexLattice
) const {
  if (level <= _depth) {
    return true;
  }
  // Reads the coarser vertices, because the cells around a vertex do not tell the rim of a refined region from its
  // interior.
  return anyGoverningVertexSatisfies(
    vertexLattice,
    peano4::topology::getCellsPerAxis(level - 1),
    _periodicBoundaries,
    [&](const tarch::la::Vector<DIMENSIONS, int>& coarseVertexLattice) {
      return isVertexRefinedInPlan(level - 1, coarseVertexLattice);
    }
  );
}

void
peano4::topology::Tree::deriveSurroundedVertices() const {
  if (_surroundedVerticesDerived) {
    return;
  }

  _surroundedVertices.assign(_buildFlagKeys.size(), {});

  for (std::size_t planLevel = 0; planLevel < _buildFlagKeys.size(); planLevel++) {
    const int level               = _depth + static_cast<int>(planLevel);
    const int cellsPerAxisOnLevel = getCellsPerAxisOfLevel(level);

    const auto forEachAdjacentCell = [&](const tarch::la::Vector<DIMENSIONS, int>& vertexLattice, const auto& visit) {
      for (int adjacencyEntry = 0; adjacencyEntry < peano4::CellsPerVertex; adjacencyEntry++) {
        const auto adjacentCell =
          getAdjacentCellOfVertex(vertexLattice, adjacencyEntry, cellsPerAxisOnLevel, _periodicBoundaries);
        if (adjacentCell.isInsideDomain) {
          visit(adjacentCell.lattice);
        }
      }
    };

    // Collects only the corners of refined cells as candidates because every other vertex has an
    // unrefined neighbour.
    const auto&               refinedCellKeys = _planRefinedCellKeys[planLevel];
    std::vector<std::int64_t> candidateVertexKeys;
    candidateVertexKeys.reserve(refinedCellKeys.getSize() * peano4::VerticesPerCell);
    refinedCellKeys.forEachEntry([&](const std::int64_t refinedCellKey, const int unusedValue) {
      static_cast<void>(unusedValue);
      const auto cellLattice = deserialiseLatticeKey(refinedCellKey);
      for (int vertexNumber = 0; vertexNumber < peano4::VerticesPerCell; vertexNumber++) {
        candidateVertexKeys.push_back(serialiseLatticeKey(
          getCornerLatticeOfCell(cellLattice, vertexNumber, cellsPerAxisOnLevel, _periodicBoundaries)
        ));
      }
    });
    std::sort(candidateVertexKeys.begin(), candidateVertexKeys.end());
    candidateVertexKeys.erase(
      std::unique(candidateVertexKeys.begin(), candidateVertexKeys.end()),
      candidateVertexKeys.end()
    );

    // Runs the checks as chunked tasks because they read only constant tables.
    std::vector<char> candidateIsSurrounded(candidateVertexKeys.size(), 0);
    peano4::topology::runChunkedTasks(
      static_cast<int>(candidateVertexKeys.size()),
      [&](const int chunkNumber, const int begin, const int end) {
        static_cast<void>(chunkNumber);
        for (int candidateNumber = begin; candidateNumber < end; candidateNumber++) {
          const auto vertexLattice = deserialiseLatticeKey(candidateVertexKeys[candidateNumber]);
          if (isVertexRefinedInPlan(level, vertexLattice) or not hasRefinedGoverningVertex(level, vertexLattice)) {
            continue;
          }
          bool surrounded            = true;
          int  numberOfExistingCells = 0;
          forEachAdjacentCell(vertexLattice, [&](const tarch::la::Vector<DIMENSIONS, int>& cellLattice) {
            if (not cellExistsInPlan(level, cellLattice)) {
              return;
            }
            numberOfExistingCells++;
            surrounded = surrounded
              and refinedCellKeys.find(serialiseLatticeKey(cellLattice)) != peano4::grid::LatticeIndexMap::NoEntry;
          });
          if (surrounded and numberOfExistingCells > 0) {
            candidateIsSurrounded[candidateNumber] = 1;
          }
        }
      }
    );
    for (std::size_t candidateNumber = 0; candidateNumber < candidateVertexKeys.size(); candidateNumber++) {
      if (candidateIsSurrounded[candidateNumber] != 0) {
        _surroundedVertices[planLevel].push_back(candidateVertexKeys[candidateNumber]);
      }
    }
  }

  _surroundedVerticesDerived = true;
}

bool
peano4::topology::Tree::updateRefinementPlan(
  const std::vector<peano4::RefinementRequest>& requests,
  RefinementPlan&                               refinementPlan
) const {
  bool hasRefineRequests = false;
  bool hasEraseRequests  = false;
  for (const auto& request : requests) {
    if (request.getRefinementControl() == peano4::RefinementRequest::RefinementControl::Refine) {
      hasRefineRequests = true;
    } else {
      hasEraseRequests = true;
    }
  }
  if (not hasRefineRequests and not hasEraseRequests) {
    return false;
  }

  const int maxLevel = _depth + static_cast<int>(refinementPlan.size());

  // Records only the added and the removed flags of every level and of the first level below the plan
  // because the build flag tables store the flags of the given plan.
  ASSERTION(_buildFlagKeys.size() == refinementPlan.size(), _buildFlagKeys.size(), refinementPlan.size());
  for (std::size_t planLevel = 0; planLevel < refinementPlan.size(); planLevel++) {
    ASSERTION(
      _buildFlagKeys[planLevel].getSize() == refinementPlan[planLevel].size(),
      planLevel,
      _buildFlagKeys[planLevel].getSize(),
      refinementPlan[planLevel].size()
    );
  }
  const auto          numberOfFlagLevels = refinementPlan.size() + 1;
  FlaggedKeysPerLevel addedKeys(numberOfFlagLevels);
  FlaggedKeysPerLevel removedKeysPerLevel(numberOfFlagLevels);
  const auto          isFlagged = [&](const int level, const std::int64_t vertexKey) {
    const auto planLevel = static_cast<std::size_t>(level - _depth);
    ASSERTION(planLevel < numberOfFlagLevels, level, _depth, numberOfFlagLevels);
    return (planLevel < _buildFlagKeys.size()
            and _buildFlagKeys[planLevel].find(vertexKey) != peano4::grid::LatticeIndexMap::NoEntry)
      or addedKeys[planLevel].contains(vertexKey);
  };
  const auto flagVertex = [&](const int level, const tarch::la::Vector<DIMENSIONS, int>& vertexLattice) {
    ASSERTION(not isVertexRefinedInPlan(level, vertexLattice), level);
    return addedKeys[level - _depth].insert(serialiseLatticeKey(vertexLattice)).second;
  };

  const auto vertexLatticeOfCorner =
    [this](const int level, const tarch::la::Vector<DIMENSIONS, int>& cellLattice, const int vertexNumber) {
      return getCornerLatticeOfCell(
        cellLattice,
        vertexNumber,
        peano4::topology::getCellsPerAxis(level),
        _periodicBoundaries
      );
    };

  bool changed = false;

  // Lists the cells that a refine request covers for the erase pass to skip, because a cell that a request
  // refines never coarsens.
  FlaggedKeysPerLevel refiningCells(numberOfFlagLevels);

  for (const auto& request : requests) {
    if (request.getRefinementControl() != peano4::RefinementRequest::RefinementControl::Refine) {
      continue;
    }
    const int finestLevelInBand = std::min(request.level, maxLevel);
    for (int level = _depth; level <= finestLevelInBand; level++) {
      const int cellsPerAxisOnLevel = peano4::topology::getCellsPerAxis(level);
      const int cellsPerBandCell    = peano4::topology::getCellsPerAxis(request.level - level);

      tarch::la::Vector<DIMENSIONS, int> firstCandidate(0);
      tarch::la::Vector<DIMENSIONS, int> candidatesPerAxis(0);
      int                                numberOfCandidates = 1;
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        int minCoordinate = floorDivide(request.lattice(axis) - 1, cellsPerBandCell);
        int maxCoordinate = floorDivide(request.lattice(axis) + 1, cellsPerBandCell);
        if (not _periodicBoundaries[axis]) {
          minCoordinate = std::max(minCoordinate, 0);
          maxCoordinate = std::min(maxCoordinate, cellsPerAxisOnLevel - 1);
        }
        firstCandidate(axis)    = minCoordinate;
        candidatesPerAxis(axis) = std::max(maxCoordinate - minCoordinate + 1, 0);
        numberOfCandidates *= candidatesPerAxis(axis);
      }

      for (int candidate = 0; candidate < numberOfCandidates; candidate++) {
        tarch::la::Vector<DIMENSIONS, int> cellLattice(0);
        int                                remainingIndex = candidate;
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          int coordinate = firstCandidate(axis) + remainingIndex % candidatesPerAxis(axis);
          if (_periodicBoundaries[axis]) {
            coordinate = (coordinate % cellsPerAxisOnLevel + cellsPerAxisOnLevel) % cellsPerAxisOnLevel;
          }
          cellLattice(axis) = coordinate;
          remainingIndex /= candidatesPerAxis(axis);
        }
        if (not cellExistsInPlan(level, cellLattice)) {
          continue;
        }
        if (hasEraseRequests) {
          refiningCells[level - _depth].insert(serialiseLatticeKey(cellLattice));
        }
        for (int vertexNumber = 0; vertexNumber < peano4::VerticesPerCell; vertexNumber++) {
          const auto cornerLattice = vertexLatticeOfCorner(level, cellLattice, vertexNumber);
          if (not isVertexRefinedInPlan(level, cornerLattice) and hasRefinedGoverningVertex(level, cornerLattice)) {
            changed = flagVertex(level, cornerLattice) or changed;
          }
        }
      }
    }
  }

  // Derives the surrounded vertices from the built grid because a vertex flagged in this round refines its
  // neighbourhood only after its own refinement exists.
  deriveSurroundedVertices();
  ASSERTION(_surroundedVertices.size() < numberOfFlagLevels, _surroundedVertices.size(), numberOfFlagLevels);
  for (std::size_t planLevel = 0; planLevel < _surroundedVertices.size(); planLevel++) {
    for (const auto surroundedKey : _surroundedVertices[planLevel]) {
      ASSERTION(
        _buildFlagKeys[planLevel].find(surroundedKey) == peano4::grid::LatticeIndexMap::NoEntry,
        planLevel,
        surroundedKey
      );
      changed = addedKeys[planLevel].insert(surroundedKey).second or changed;
    }
  }

  if (hasEraseRequests) {
    // Clears the flags at the corners of the requested cell, so the caller has to promote an erase request to the
    // parent cell.
    FlaggedKeysPerLevel erasingCells(numberOfFlagLevels);
    for (const auto& request : requests) {
      if (request.getRefinementControl() != peano4::RefinementRequest::RefinementControl::Erase) {
        continue;
      }
      const int planLevel = request.level - _depth;
      if (planLevel >= 0 and planLevel < static_cast<int>(erasingCells.size())) {
        erasingCells[planLevel].insert(serialiseLatticeKey(request.lattice));
      }
    }

    const auto cellErases = [&](const int level, const tarch::la::Vector<DIMENSIONS, int>& cellLattice) {
      const auto cellKey   = serialiseLatticeKey(cellLattice);
      const int  planLevel = level - _depth;
      return erasingCells[planLevel].contains(cellKey) and not refiningCells[planLevel].contains(cellKey);
    };

    struct EraseCandidate final {
      int          level{0};
      std::int64_t vertexKey{0};
    };
    std::vector<EraseCandidate> candidates;
    for (std::size_t planLevel = 0; planLevel < erasingCells.size(); planLevel++) {
      const int                        level               = _depth + static_cast<int>(planLevel);
      const int                        cellsPerAxisOnLevel = peano4::topology::getCellsPerAxis(level);
      std::unordered_set<std::int64_t> candidateKeysOnLevel;
      for (const auto erasingCellKey : erasingCells[planLevel]) {
        const auto cellLattice = deserialiseLatticeKey(erasingCellKey);
        for (int vertexNumber = 0; vertexNumber < peano4::VerticesPerCell; vertexNumber++) {
          const auto vertexKey = serialiseLatticeKey(
            getCornerLatticeOfCell(cellLattice, vertexNumber, cellsPerAxisOnLevel, _periodicBoundaries)
          );
          if (isFlagged(level, vertexKey) and candidateKeysOnLevel.insert(vertexKey).second) {
            candidates.push_back({level, vertexKey});
          }
        }
      }
    }

    // Applies the removals together after the pass because the candidates read the flags of this round
    // in chunked tasks.
    std::vector<char> candidateIsRemoved(candidates.size(), 0);
    peano4::topology::runChunkedTasks(
      static_cast<int>(candidates.size()),
      [&](const int chunkNumber, const int begin, const int end) {
        static_cast<void>(chunkNumber);
        for (int candidateNumber = begin; candidateNumber < end; candidateNumber++) {
          const int  level               = candidates[candidateNumber].level;
          const int  cellsPerAxisOnLevel = peano4::topology::getCellsPerAxis(level);
          const auto vertexLattice       = deserialiseLatticeKey(candidates[candidateNumber].vertexKey);

          bool       vetoed          = false;
          const auto finerPlanLevel  = static_cast<std::size_t>(level - _depth) + 1;
          const bool finerLevelFlags = finerPlanLevel < numberOfFlagLevels
            and ((finerPlanLevel < _buildFlagKeys.size() and _buildFlagKeys[finerPlanLevel].getSize() > 0)
                 or not addedKeys[finerPlanLevel].empty());
          if (finerLevelFlags) {
            // Keeps the flag while a finer flag lies around the vertex, because the finer vertex could lose the cells
            // around it.
            constexpr int                      GovernedVerticesPerAxis = 2 * SubdivisionFactor - 1;
            tarch::la::Vector<DIMENSIONS, int> fineNeighbourhoodLattice(0);
            int                                numberOfPositions = 1;
            for (int axis = 0; axis < DIMENSIONS; axis++) {
              numberOfPositions *= GovernedVerticesPerAxis;
            }
            for (int positionNumber = 0; positionNumber < numberOfPositions and not vetoed; positionNumber++) {
              int  remainingIndex = positionNumber;
              bool isValid        = true;
              for (int axis = 0; axis < DIMENSIONS; axis++) {
                int fineCoordinate = SubdivisionFactor * vertexLattice(axis) + remainingIndex % GovernedVerticesPerAxis
                  - (SubdivisionFactor - 1);
                remainingIndex /= GovernedVerticesPerAxis;
                if (_periodicBoundaries[axis]) {
                  const int fineCellsPerAxis = SubdivisionFactor * cellsPerAxisOnLevel;
                  fineCoordinate             = (fineCoordinate + fineCellsPerAxis) % fineCellsPerAxis;
                } else {
                  isValid =
                    isValid and fineCoordinate >= 0 and fineCoordinate <= SubdivisionFactor * cellsPerAxisOnLevel;
                }
                fineNeighbourhoodLattice(axis) = fineCoordinate;
              }
              vetoed = isValid and isFlagged(level + 1, serialiseLatticeKey(fineNeighbourhoodLattice));
            }
          }
          if (vetoed) {
            continue;
          }

          bool everyNeighbourCellErases = true;
          for (int adjacencyEntry = 0; adjacencyEntry < peano4::CellsPerVertex and everyNeighbourCellErases;
               adjacencyEntry++) {
            const auto adjacentCell =
              getAdjacentCellOfVertex(vertexLattice, adjacencyEntry, cellsPerAxisOnLevel, _periodicBoundaries);
            if (not adjacentCell.isInsideDomain or not cellExistsInPlan(level, adjacentCell.lattice)) {
              continue;
            }
            everyNeighbourCellErases = cellErases(level, adjacentCell.lattice);
          }
          if (everyNeighbourCellErases) {
            candidateIsRemoved[candidateNumber] = 1;
          }
        }
      }
    );
    for (std::size_t candidateNumber = 0; candidateNumber < candidates.size(); candidateNumber++) {
      if (candidateIsRemoved[candidateNumber] != 0) {
        removedKeysPerLevel[candidates[candidateNumber].level - _depth].insert(candidates[candidateNumber].vertexKey);
      }
    }

    // Keeps a flag whose removal leaves the refinement of every cell unchanged, in repeated passes,
    // because the finer vertices along it would hang between two persistent cells.
    for (int level = _depth; level <= maxLevel; level++) {
      const int  cellsPerAxisOnLevel = peano4::topology::getCellsPerAxis(level);
      auto&      removedKeys         = removedKeysPerLevel[level - _depth];
      const auto cellKeepsAFlag      = [&](const tarch::la::Vector<DIMENSIONS, int>& cellLattice) {
        for (int vertexNumber = 0; vertexNumber < peano4::VerticesPerCell; vertexNumber++) {
          const auto cornerKey = serialiseLatticeKey(
            getCornerLatticeOfCell(cellLattice, vertexNumber, cellsPerAxisOnLevel, _periodicBoundaries)
          );
          if (isFlagged(level, cornerKey) and not removedKeys.contains(cornerKey)) {
            return true;
          }
        }
        return false;
      };
      bool keptAFlag = true;
      while (keptAFlag) {
        keptAFlag = false;
        for (auto removedKey = removedKeys.begin(); removedKey != removedKeys.end();) {
          const auto vertexLattice                = deserialiseLatticeKey(*removedKey);
          bool       everyNeighbourCellKeepsAFlag = true;
          for (int adjacencyEntry = 0; adjacencyEntry < peano4::CellsPerVertex and everyNeighbourCellKeepsAFlag;
               adjacencyEntry++) {
            const auto adjacentCell =
              getAdjacentCellOfVertex(vertexLattice, adjacencyEntry, cellsPerAxisOnLevel, _periodicBoundaries);
            if (adjacentCell.isInsideDomain and cellExistsInPlan(level, adjacentCell.lattice)) {
              everyNeighbourCellKeepsAFlag = cellKeepsAFlag(adjacentCell.lattice);
            }
          }
          if (everyNeighbourCellKeepsAFlag) {
            removedKey = removedKeys.erase(removedKey);
            keptAFlag  = true;
          } else {
            ++removedKey;
          }
        }
      }
      changed = changed or not removedKeys.empty();
    }
  }

  if (not changed) {
    return false;
  }

  RefinementPlan updatedPlan;
  updatedPlan.reserve(numberOfFlagLevels);
  for (std::size_t planLevel = 0; planLevel < numberOfFlagLevels; planLevel++) {
    auto&       updatedLevel = updatedPlan.emplace_back();
    const auto& removedKeys  = removedKeysPerLevel[planLevel];
    const bool  hasStanding  = planLevel < refinementPlan.size();
    if (addedKeys[planLevel].empty() and removedKeys.empty()) {
      if (hasStanding) {
        updatedLevel = std::move(refinementPlan[planLevel]);
      }
      continue;
    }
    std::vector<std::int64_t> sortedAddedKeys(addedKeys[planLevel].begin(), addedKeys[planLevel].end());
    std::sort(sortedAddedKeys.begin(), sortedAddedKeys.end());
    const std::vector<tarch::la::Vector<DIMENSIONS, int>> emptyLevel;
    const auto& standingLevel = hasStanding ? refinementPlan[planLevel] : emptyLevel;
    const bool  hasRemovals   = not removedKeys.empty();
    updatedLevel.reserve(standingLevel.size() + sortedAddedKeys.size());
    std::size_t addedNumber = 0;
    const auto  appendAdded = [&](const std::int64_t addedKey) {
      if (not hasRemovals or not removedKeys.contains(addedKey)) {
        updatedLevel.push_back(deserialiseLatticeKey(addedKey));
      }
    };
#if PEANO_ASSERTIONS
    std::int64_t previousStandingKey = -1;
#endif
    for (const auto& standingVertex : standingLevel) {
      const auto standingKey = serialiseLatticeKey(standingVertex);
#if PEANO_ASSERTIONS
      ASSERTION(previousStandingKey < standingKey, planLevel, previousStandingKey, standingKey);
      previousStandingKey = standingKey;
#endif
      for (; addedNumber < sortedAddedKeys.size() and sortedAddedKeys[addedNumber] < standingKey; addedNumber++) {
        appendAdded(sortedAddedKeys[addedNumber]);
      }
      ASSERTION(addedNumber == sortedAddedKeys.size() or sortedAddedKeys[addedNumber] != standingKey, standingKey);
      if (not hasRemovals or not removedKeys.contains(standingKey)) {
        updatedLevel.push_back(standingVertex);
      }
    }
    for (; addedNumber < sortedAddedKeys.size(); addedNumber++) {
      appendAdded(sortedAddedKeys[addedNumber]);
    }
  }
  while (not updatedPlan.empty() and updatedPlan.back().empty()) {
    updatedPlan.pop_back();
  }
  refinementPlan = std::move(updatedPlan);
  return true;
}

std::vector<int>
peano4::topology::Tree::getOwnersOfBlocks() const {
  if (_topologyNodes.empty()) {
    return {};
  }
  constexpr int    OwnershipPlanHeaderSize = 2;
  constexpr int    TopologyNodeStride      = 3;
  std::vector<int> ownershipPlan(OwnershipPlanHeaderSize + _topologyNodes.size() * TopologyNodeStride, 0);
  ownershipPlan[0] = OwnershipPlanMarker;
  ownershipPlan[1] = static_cast<int>(_topologyNodes.size());
  for (int nodeIndex = 0; nodeIndex < static_cast<int>(_topologyNodes.size()); nodeIndex++) {
    const auto planOffset         = OwnershipPlanHeaderSize + nodeIndex * TopologyNodeStride;
    ownershipPlan[planOffset]     = _topologyNodes[nodeIndex].firstOwner;
    ownershipPlan[planOffset + 1] = _topologyNodes[nodeIndex].lastOwner;
    ownershipPlan[planOffset + 2] = _topologyNodes[nodeIndex].childrenBlock;
  }
  return ownershipPlan;
}

peano4::topology::Tree::PlanLeafWeights
peano4::topology::Tree::derivePlanLeafWeights(const int depth, const RefinementPlan& refinementPlan) const {
  const int       maxLevel = validateAndGetMaxLevel(depth, refinementPlan);
  PlanLeafWeights weights;
  weights.depth = depth;

  std::vector<peano4::grid::LatticeIndexMap> flaggedVertexKeys(refinementPlan.size());
  for (std::size_t planLevel = 0; planLevel < refinementPlan.size(); planLevel++) {
    flaggedVertexKeys[planLevel].reserve(refinementPlan[planLevel].size());
    for (const auto& flaggedVertex : refinementPlan[planLevel]) {
      flaggedVertexKeys[planLevel].insert(serialiseLatticeKey(flaggedVertex), 0);
    }
  }

  auto& refinedCellKeys = weights.refinedCellKeys;
  refinedCellKeys.resize(maxLevel + 1);
  std::vector<std::vector<tarch::la::Vector<DIMENSIONS, int>>> refinedCells(maxLevel + 1);
  const int cellsPerAxisOnBaseDepth = peano4::topology::getCellsPerAxis(depth);
  if (not refinementPlan.empty()) {
    for (const auto& flaggedVertex : refinementPlan[0]) {
      for (int adjacencyEntry = 0; adjacencyEntry < peano4::CellsPerVertex; adjacencyEntry++) {
        const auto adjacentCell =
          getAdjacentCellOfVertex(flaggedVertex, adjacencyEntry, cellsPerAxisOnBaseDepth, _periodicBoundaries);
        if (
          adjacentCell.isInsideDomain
          and refinedCellKeys[depth].insert(serialiseLatticeKey(adjacentCell.lattice), 0).second
        ) {
          refinedCells[depth].push_back(adjacentCell.lattice);
        }
      }
    }
  }

  for (int level = depth + 1; level < maxLevel and not refinedCells[level - 1].empty(); level++) {
    const int   cellsPerAxisOnLevel = peano4::topology::getCellsPerAxis(level);
    const auto& flagsOnLevel        = flaggedVertexKeys[level - depth];
    for (const auto& parentLattice : refinedCells[level - 1]) {
      for (int linearisedChildPosition = 0; linearisedChildPosition < ChildrenPerCell; linearisedChildPosition++) {
        tarch::la::Vector<DIMENSIONS, int> childLattice(0);
        int                                remainingDigits = linearisedChildPosition;
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          childLattice(axis) = parentLattice(axis) * SubdivisionFactor + remainingDigits % SubdivisionFactor;
          remainingDigits /= SubdivisionFactor;
        }
        bool childIsRefined = false;
        for (int vertexNumber = 0; vertexNumber < peano4::VerticesPerCell and not childIsRefined; vertexNumber++) {
          const auto vertexLattice =
            getCornerLatticeOfCell(childLattice, vertexNumber, cellsPerAxisOnLevel, _periodicBoundaries);
          childIsRefined =
            flagsOnLevel.find(serialiseLatticeKey(vertexLattice)) != peano4::grid::LatticeIndexMap::NoEntry;
        }
        if (childIsRefined) {
          refinedCellKeys[level].insert(serialiseLatticeKey(childLattice), 0);
          refinedCells[level].push_back(childLattice);
        }
      }
    }
  }

  auto& adaptiveLeafDeltas = weights.adaptiveLeafDeltas;
  adaptiveLeafDeltas.resize(maxLevel + 1);
  for (int level = depth; level < maxLevel; level++) {
    for (const auto& refinedCell : refinedCells[level]) {
      adaptiveLeafDeltas[level][serialiseLatticeKey(refinedCell)] += ChildrenPerCell - 1;
    }
  }
  for (int level = maxLevel; level > 0; level--) {
    for (const auto& [cellKey, leafDelta] : adaptiveLeafDeltas[level]) {
      auto parentLattice = deserialiseLatticeKey(cellKey);
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        parentLattice(axis) /= SubdivisionFactor;
      }
      adaptiveLeafDeltas[level - 1][serialiseLatticeKey(parentLattice)] += leafDelta;
    }
  }

  auto& regularLeafWeights = weights.regularLeafWeights;
  regularLeafWeights.assign(depth + 1, 1);
  for (int level = depth - 1; level >= 0; level--) {
    if (regularLeafWeights[level + 1] > std::numeric_limits<int>::max() / ChildrenPerCell) {
      tarch::terminateWithError(
        "Terminated because the regular grid of depth " + std::to_string(depth)
        + " exceeds the 32-bit index range of the tree"
      );
    }
    regularLeafWeights[level] = regularLeafWeights[level + 1] * ChildrenPerCell;
  }
  return weights;
}

std::int64_t
peano4::topology::Tree::PlanLeafWeights::getLeafWeight(
  const int                                 level,
  const tarch::la::Vector<DIMENSIONS, int>& lattice
) const {
  ASSERTION(level >= 0 and level < static_cast<int>(adaptiveLeafDeltas.size()), level, adaptiveLeafDeltas.size());
  auto       leafWeight = level < depth ? regularLeafWeights[level] : std::int64_t{1};
  const auto leafDelta  = adaptiveLeafDeltas[level].find(serialiseLatticeKey(lattice));
  if (leafDelta != adaptiveLeafDeltas[level].end()) {
    leafWeight += leafDelta->second;
  }
  return leafWeight;
}

std::vector<std::int64_t>
peano4::topology::Tree::deriveRankLoads(
  const int               depth,
  const int               numberOfRanks,
  const RefinementPlan&   refinementPlan,
  const std::vector<int>& ownershipPlan
) const {
  ASSERTION(numberOfRanks >= 1, numberOfRanks);
  constexpr int OwnershipPlanHeaderSize = 2;
  constexpr int TopologyNodeStride      = 3;
  if (
    ownershipPlan.size() < OwnershipPlanHeaderSize or ownershipPlan[0] != OwnershipPlanMarker or ownershipPlan[1] < 1
    or ownershipPlan.size() != OwnershipPlanHeaderSize + static_cast<std::size_t>(ownershipPlan[1]) * TopologyNodeStride
  ) {
    tarch::terminateWithError(
      "Terminated because the rank ownership plan with " + std::to_string(ownershipPlan.size())
      + " entries has an invalid header or length"
    );
  }
  const int  numberOfTopologyNodes = ownershipPlan[1];
  const auto planLeafWeights       = derivePlanLeafWeights(depth, refinementPlan);

  std::vector<std::int64_t> loads(numberOfRanks, 0);
  const auto                accumulate =
    [&](const auto& recurse, const int nodeIndex, const int level, const tarch::la::Vector<DIMENSIONS, int>& lattice)
    -> void {
    const auto planOffset    = OwnershipPlanHeaderSize + nodeIndex * TopologyNodeStride;
    const int  firstOwner    = ownershipPlan[planOffset];
    const int  lastOwner     = ownershipPlan[planOffset + 1];
    const int  childrenBlock = ownershipPlan[planOffset + 2];
    if (firstOwner < 0 or firstOwner > lastOwner or lastOwner >= numberOfRanks) {
      tarch::terminateWithError(
        "Terminated because node " + std::to_string(nodeIndex)
        + " of the rank ownership plan covers the invalid rank range from " + std::to_string(firstOwner) + " to "
        + std::to_string(lastOwner) + " for " + std::to_string(numberOfRanks) + " ranks"
      );
    }
    // Gives a leaf to the first rank of a split because an ownership plan of a deeper refinement plan
    // may split a leaf of this plan.
    const auto leafWeight = planLeafWeights.getLeafWeight(level, lattice);
    if (firstOwner == lastOwner or leafWeight == 1) {
      loads[firstOwner] += leafWeight;
      return;
    }
    if (childrenBlock <= nodeIndex or childrenBlock > numberOfTopologyNodes - ChildrenPerCell) {
      tarch::terminateWithError(
        "Terminated because node " + std::to_string(nodeIndex)
        + " of the rank ownership plan lists its children from the invalid node " + std::to_string(childrenBlock)
      );
    }
    for (int linearisedChildPosition = 0; linearisedChildPosition < ChildrenPerCell; linearisedChildPosition++) {
      tarch::la::Vector<DIMENSIONS, int> childLattice(0);
      int                                remainingDigits = linearisedChildPosition;
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        childLattice(axis) = lattice(axis) * SubdivisionFactor + remainingDigits % SubdivisionFactor;
        remainingDigits /= SubdivisionFactor;
      }
      recurse(recurse, childrenBlock + linearisedChildPosition, level + 1, childLattice);
    }
  };
  accumulate(accumulate, 0, 0, tarch::la::Vector<DIMENSIONS, int>(0));
  return loads;
}

bool
peano4::topology::Tree::ownershipPlanSplitsParentOfLeaf(
  const int               depth,
  const int               spawnLevel,
  const RefinementPlan&   refinementPlan,
  const std::vector<int>& ownershipPlan
) const {
  constexpr int OwnershipPlanHeaderSize = 2;
  constexpr int TopologyNodeStride      = 3;
  if (
    ownershipPlan.size() < OwnershipPlanHeaderSize or ownershipPlan[0] != OwnershipPlanMarker or ownershipPlan[1] < 1
    or ownershipPlan.size() != OwnershipPlanHeaderSize + static_cast<std::size_t>(ownershipPlan[1]) * TopologyNodeStride
  ) {
    tarch::terminateWithError(
      "Terminated because the rank ownership plan with " + std::to_string(ownershipPlan.size())
      + " entries has an invalid header or length"
    );
  }
  const int  numberOfTopologyNodes = ownershipPlan[1];
  const auto planLeafWeights       = derivePlanLeafWeights(depth, refinementPlan);

  const auto splitsParentOfLeaf =
    [&](const auto& recurse, const int nodeIndex, const int level, const tarch::la::Vector<DIMENSIONS, int>& lattice)
    -> bool {
    const auto planOffset    = OwnershipPlanHeaderSize + nodeIndex * TopologyNodeStride;
    const int  firstOwner    = ownershipPlan[planOffset];
    const int  lastOwner     = ownershipPlan[planOffset + 1];
    const int  childrenBlock = ownershipPlan[planOffset + 2];
    if (firstOwner == lastOwner) {
      return false;
    }
    if (childrenBlock <= nodeIndex or childrenBlock > numberOfTopologyNodes - ChildrenPerCell) {
      tarch::terminateWithError(
        "Terminated because node " + std::to_string(nodeIndex)
        + " of the rank ownership plan lists its children from the invalid node " + std::to_string(childrenBlock)
      );
    }
    for (int linearisedChildPosition = 0; linearisedChildPosition < ChildrenPerCell; linearisedChildPosition++) {
      tarch::la::Vector<DIMENSIONS, int> childLattice(0);
      int                                remainingDigits = linearisedChildPosition;
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        childLattice(axis) = lattice(axis) * SubdivisionFactor + remainingDigits % SubdivisionFactor;
        remainingDigits /= SubdivisionFactor;
      }
      if (
        (level + 1 >= depth and level > spawnLevel and planLeafWeights.getLeafWeight(level + 1, childLattice) == 1)
        or recurse(recurse, childrenBlock + linearisedChildPosition, level + 1, childLattice)
      ) {
        return true;
      }
    }
    return false;
  };
  return splitsParentOfLeaf(splitsParentOfLeaf, 0, 0, tarch::la::Vector<DIMENSIONS, int>(0));
}

int
peano4::topology::Tree::deriveSpawnLevel(const int targetLevel, const int numberOfRanks) {
  ASSERTION(targetLevel >= 0, targetLevel);
  ASSERTION(numberOfRanks >= 1, numberOfRanks);
  constexpr auto MaxNumberOfOwnershipUnits = std::numeric_limits<std::int64_t>::max();
  constexpr int  MinOwnershipUnitsPerRank  = 16;
  const auto     getNumberOfOwnershipUnits = [](const int level) {
    const auto cellsPerAxisOnLevel    = static_cast<std::int64_t>(peano4::topology::getCellsPerAxis(level));
    auto       numberOfOwnershipUnits = static_cast<std::int64_t>(ChildrenPerCell);
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      if (numberOfOwnershipUnits > MaxNumberOfOwnershipUnits / cellsPerAxisOnLevel) {
        return MaxNumberOfOwnershipUnits;
      }
      numberOfOwnershipUnits *= cellsPerAxisOnLevel;
    }
    return numberOfOwnershipUnits;
  };
  const auto ownershipUnitsPerRank          = numberOfRanks == 1 ? 1 : MinOwnershipUnitsPerRank;
  const auto requiredNumberOfOwnershipUnits = static_cast<std::int64_t>(numberOfRanks) * ownershipUnitsPerRank;
  int        spawnLevel                     = 0;
  while (spawnLevel < targetLevel - 1 and getNumberOfOwnershipUnits(spawnLevel) < requiredNumberOfOwnershipUnits) {
    spawnLevel++;
  }
  return spawnLevel;
}

std::vector<int>
peano4::topology::Tree::deriveBalancedBlockOwners(
  const int             depth,
  const int             numberOfRanks,
  const RefinementPlan& refinementPlan
) const {
  if (numberOfRanks < 1) {
    tarch::terminateWithError(
      "Terminated because the number of ranks is " + std::to_string(numberOfRanks)
      + ". Choose a positive number of ranks"
    );
  }

  const int maxLevel = validateAndGetMaxLevel(depth, refinementPlan);

  const auto  planLeafWeights = derivePlanLeafWeights(depth, refinementPlan);
  const auto& refinedCellKeys = planLeafWeights.refinedCellKeys;
  const auto  getLeafWeight   = [&planLeafWeights](const int level, const tarch::la::Vector<DIMENSIONS, int>& lattice) {
    return planLeafWeights.getLeafWeight(level, lattice);
  };
  static constexpr tarch::la::Vector<DIMENSIONS, int> RootLattice(0);

  const auto totalWeight = getLeafWeight(0, RootLattice);
  if (totalWeight < 1 or totalWeight > std::numeric_limits<int>::max()) {
    tarch::terminateWithError(
      "Terminated because the number of leaves of the refinement plan is " + std::to_string(totalWeight)
      + " and lies outside the range from 1 to " + std::to_string(std::numeric_limits<int>::max())
    );
  }
  const auto numberOfActiveRanks = static_cast<int>(std::min<std::int64_t>(numberOfRanks, totalWeight));

  std::vector<std::int64_t> rankBoundaries(numberOfActiveRanks + 1, 0);
  rankBoundaries[numberOfActiveRanks] = totalWeight;
  peano4::grid::AutomatonState rootState{};
  rootState.cellOffset = _domainOffset;
  rootState.cellSize   = _domainSize;
  {
    int          nextBoundary              = 1;
    std::int64_t leafPrefix                = 0;
    const auto   placeBoundariesWithinUnit = [&](const std::int64_t unitWeight) {
      while (nextBoundary < numberOfActiveRanks
             and static_cast<std::int64_t>(nextBoundary) * totalWeight
               <= (leafPrefix + unitWeight) * numberOfActiveRanks) {
        const auto targetWeightNumerator = static_cast<std::int64_t>(nextBoundary) * totalWeight;
        const auto distanceBefore        = std::abs(leafPrefix * numberOfActiveRanks - targetWeightNumerator);
        const auto distanceAfter = std::abs((leafPrefix + unitWeight) * numberOfActiveRanks - targetWeightNumerator);
        auto       boundary      = distanceBefore < distanceAfter ? leafPrefix : leafPrefix + unitWeight;
        // Moves a boundary at or before its predecessor to the end of the unit because it would leave a
        // rank without leaves, and only several boundaries inside one unit can still coincide there.
        if (boundary <= rankBoundaries[nextBoundary - 1]) {
          boundary = leafPrefix + unitWeight;
        }
        rankBoundaries[nextBoundary] = boundary;
        nextBoundary++;
      }
      leafPrefix += unitWeight;
    };
    // Treats a parent of a leaf below the spawn level as indivisible because its children coarsen
    // together and restrict to one coarse face.
    const int  spawnLevel             = deriveSpawnLevel(depth, numberOfRanks);
    const auto hasOnlyRefinedChildren = [&](const int level, const tarch::la::Vector<DIMENSIONS, int>& lattice) {
      if (level + 1 > maxLevel) {
        return false;
      }
      const auto& childFlags = refinedCellKeys[level + 1];
      for (int linearisedChildPosition = 0; linearisedChildPosition < ChildrenPerCell; linearisedChildPosition++) {
        tarch::la::Vector<DIMENSIONS, int> childLattice(0);
        int                                remainingDigits = linearisedChildPosition;
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          childLattice(axis) = lattice(axis) * SubdivisionFactor + remainingDigits % SubdivisionFactor;
          remainingDigits /= SubdivisionFactor;
        }
        if (childFlags.find(serialiseLatticeKey(childLattice)) == peano4::grid::LatticeIndexMap::NoEntry) {
          return false;
        }
      }
      return true;
    };
    const auto walkUnits = [&](
                             const auto&                               recurse,
                             const peano4::grid::AutomatonState&       state,
                             const int                                 level,
                             const tarch::la::Vector<DIMENSIONS, int>& lattice
                           ) -> void {
      const auto subtreeWeight = getLeafWeight(level, lattice);
      const bool isIndivisible =
        level + 1 >= depth and level > spawnLevel and not hasOnlyRefinedChildren(level, lattice);
      const bool containsBoundary = nextBoundary < numberOfActiveRanks
        and static_cast<std::int64_t>(nextBoundary) * totalWeight < (leafPrefix + subtreeWeight) * numberOfActiveRanks;
      if (isIndivisible or not containsBoundary) {
        placeBoundariesWithinUnit(subtreeWeight);
        return;
      }
      peano4::grid::AutomatonState fineGridStates[ChildrenPerCell];
      peano4::grid::AutomatonState::refineState(state, fineGridStates);
      for (const auto& child : peano4::sfc::ActiveCurve::getChildren(state.curveState)) {
        recurse(
          recurse,
          fineGridStates[child.linearisedPosition],
          level + 1,
          lattice * SubdivisionFactor + child.getPositionWithinParent()
        );
      }
    };
    walkUnits(walkUnits, rootState, 0, RootLattice);
    ASSERTION(leafPrefix == totalWeight, leafPrefix, totalWeight);
  }
  const auto ownerOfLeaf = [&rankBoundaries](const std::int64_t leafNumber) {
    return static_cast<int>(
      std::upper_bound(rankBoundaries.begin() + 1, rankBoundaries.end(), leafNumber) - rankBoundaries.begin() - 1
    );
  };

  std::vector<peano4::topology::TopologyNode> topologyNodes(1);
  const auto materialiseOwnership = [&](
                                      const auto&                               recurse,
                                      const peano4::grid::AutomatonState&       state,
                                      const int                                 level,
                                      const tarch::la::Vector<DIMENSIONS, int>& lattice,
                                      const std::int64_t                        firstLeaf,
                                      const std::int64_t                        numberOfLeavesInSubtree,
                                      const int                                 topologyNode
                                    ) -> void {
    topologyNodes[topologyNode].firstOwner = ownerOfLeaf(firstLeaf);
    topologyNodes[topologyNode].lastOwner  = ownerOfLeaf(firstLeaf + numberOfLeavesInSubtree - 1);
    if (topologyNodes[topologyNode].firstOwner == topologyNodes[topologyNode].lastOwner) {
      return;
    }
    ASSERTION(level < maxLevel, level, maxLevel);
    if (topologyNodes.size() > static_cast<std::size_t>(std::numeric_limits<int>::max() - ChildrenPerCell)) {
      tarch::terminateWithError(
        "Terminated because the rank ownership plan with " + std::to_string(topologyNodes.size())
        + " nodes exceeds the 32-bit index range of the tree"
      );
    }
    const auto childrenBlock                  = static_cast<int>(topologyNodes.size());
    topologyNodes[topologyNode].childrenBlock = childrenBlock;
    topologyNodes.resize(topologyNodes.size() + ChildrenPerCell);

    peano4::grid::AutomatonState fineGridStates[ChildrenPerCell];
    peano4::grid::AutomatonState::refineState(state, fineGridStates);
    auto nextLeaf = firstLeaf;
    for (const auto& child : peano4::sfc::ActiveCurve::getChildren(state.curveState)) {
      const auto childLattice = lattice * SubdivisionFactor + child.getPositionWithinParent();
      const auto childWeight  = getLeafWeight(level + 1, childLattice);
      recurse(
        recurse,
        fineGridStates[child.linearisedPosition],
        level + 1,
        childLattice,
        nextLeaf,
        childWeight,
        childrenBlock + child.linearisedPosition
      );
      nextLeaf += childWeight;
    }
    ASSERTION(nextLeaf == firstLeaf + numberOfLeavesInSubtree, nextLeaf, firstLeaf, numberOfLeavesInSubtree);
  };

  materialiseOwnership(materialiseOwnership, rootState, 0, RootLattice, 0, totalWeight, 0);

  constexpr int    OwnershipPlanHeaderSize = 2;
  constexpr int    TopologyNodeStride      = 3;
  std::vector<int> ownershipPlan(OwnershipPlanHeaderSize + topologyNodes.size() * TopologyNodeStride, 0);
  ownershipPlan[0] = OwnershipPlanMarker;
  ownershipPlan[1] = static_cast<int>(topologyNodes.size());
  for (int nodeIndex = 0; nodeIndex < static_cast<int>(topologyNodes.size()); nodeIndex++) {
    const auto planOffset         = OwnershipPlanHeaderSize + nodeIndex * TopologyNodeStride;
    ownershipPlan[planOffset]     = topologyNodes[nodeIndex].firstOwner;
    ownershipPlan[planOffset + 1] = topologyNodes[nodeIndex].lastOwner;
    ownershipPlan[planOffset + 2] = topologyNodes[nodeIndex].childrenBlock;
  }
  return ownershipPlan;
}

std::size_t
peano4::topology::Tree::getAllocatedBytes() const noexcept {
  std::size_t result = tarch::getAllocatedBytesOf(_blockSlotOfSpawnCell)
    + tarch::getAllocatedBytesOf(_blockLatticeOfSlot) + tarch::getAllocatedBytesOf(_ownerOfSpawnCell)
    + tarch::getAllocatedBytesOf(_topologyNodes) + tarch::getAllocatedBytesOf(_cells)
    + tarch::getAllocatedBytesOf(_vertices) + tarch::getAllocatedBytesOf(_cellLevelOffsets)
    + tarch::getAllocatedBytesOf(_levelLocalIndexOfCoordinate) + tarch::getAllocatedBytesOf(_vertexLevelOffsets)
    + tarch::getAllocatedBytesOf(_faceLevelOffsets) + tarch::getAllocatedBytesOf(_cellsPerAxisOfLevel)
    + tarch::getAllocatedBytesOf(_sparseCellIndexOfLattice) + tarch::getAllocatedBytesOf(_sparseVertexIndexOfLattice)
    + tarch::getAllocatedBytesOf(_sparseFaceIndexOfLattice) + tarch::getAllocatedBytesOf(_surroundedVertices)
    + tarch::getAllocatedBytesOf(_buildFlagKeys) + tarch::getAllocatedBytesOf(_planRefinedCellKeys)
    + _localBlockKeys.size() * sizeof(std::int64_t);
  for (const auto& indexOfCoordinate : _levelLocalIndexOfCoordinate) {
    result += tarch::getAllocatedBytesOf(indexOfCoordinate);
  }
  for (const auto& surroundedVertices : _surroundedVertices) {
    result += tarch::getAllocatedBytesOf(surroundedVertices);
  }
  for (const auto* const maps :
       {&_sparseCellIndexOfLattice, &_sparseVertexIndexOfLattice, &_buildFlagKeys, &_planRefinedCellKeys}) {
    for (const auto& map : *maps) {
      result += map.getAllocatedBytes();
    }
  }
  for (const auto& mapsOfLevel : _sparseFaceIndexOfLattice) {
    for (const auto& map : mapsOfLevel) {
      result += map.getAllocatedBytes();
    }
  }
  return result;
}
