// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "exahype2/dg/Basis.h"

#include "peano4/CellConnectivity.h"
#include "peano4/Constants.h"
#include "peano4/Loop.h"
#include "tarch/accelerator/Buffer.h"
#include "tarch/accelerator/MemoryLocation.h"
#include "tarch/accelerator/ParallelFor.h"
#include "tarch/accelerator/Range.h"
#include "tarch/la/Vector.h"
#include "tarch/testing/UnitTest.h"
#include "unittests/exahype2/dg/TransferTestData.h"

namespace {
  constexpr int NodesPerAxis               = 3;
  constexpr int NumberOfUnknowns           = 2;
  constexpr int NumberOfAuxiliaryVariables = 1;
  constexpr int NumberOfData               = NumberOfUnknowns + NumberOfAuxiliaryVariables;
  constexpr int NodesPerFace               = exahype2::dg::getNodesPerFace(NodesPerAxis);
  constexpr int NodesPerCell               = exahype2::dg::getNodesPerCell(NodesPerAxis);
  constexpr int GradientValuesPerAxis      = NodesPerCell * NumberOfData;
  constexpr int NodeStride                 = NumberOfData + 2;

  struct Order2Layout final {
    static constexpr int DGOrder                    = NodesPerAxis - 1;
    static constexpr int NumberOfUnknowns           = ::NumberOfUnknowns;
    static constexpr int NumberOfAuxiliaryVariables = ::NumberOfAuxiliaryVariables;
  };

  struct ExactWidthLayout final {
    static constexpr int DGOrder                    = NodesPerAxis - 1;
    static constexpr int NumberOfUnknowns           = PEANO_WITH_SIMDLEN;
    static constexpr int NumberOfAuxiliaryVariables = 0;
  };

  struct OneAboveWidthLayout final {
    static constexpr int DGOrder                    = NodesPerAxis - 1;
    static constexpr int NumberOfUnknowns           = PEANO_WITH_SIMDLEN + 1;
    static constexpr int NumberOfAuxiliaryVariables = 0;
  };

  using PaddedCell        = exahype2::dg::PaddedLayout<Order2Layout>;
  using ExactWidthCell    = exahype2::dg::PaddedLayout<ExactWidthLayout>;
  using OneAboveWidthCell = exahype2::dg::PaddedLayout<OneAboveWidthLayout>;

  static_assert(PaddedCell::NodesPerAxis == NodesPerAxis);
  static_assert(PaddedCell::NodesPerAxisIn3D == (DIMENSIONS > 2 ? NodesPerAxis : 1));
  static_assert(PaddedCell::NodesPerFace == NodesPerFace);
  static_assert(PaddedCell::NodesPerCell == NodesPerCell);
  static_assert(PaddedCell::NodesPerCell == PaddedCell::NodesPerFace * NodesPerAxis);
  static_assert(PaddedCell::SpaceTimeNodesPerCell == NodesPerCell * NodesPerAxis);
  static_assert(PaddedCell::NumberOfUnknowns == NumberOfUnknowns);
  static_assert(PaddedCell::NumberOfData == NumberOfData);

  static_assert(PaddedCell::PaddedNumberOfUnknowns % PEANO_WITH_SIMDLEN == 0);
  static_assert(PaddedCell::PaddedNumberOfUnknowns >= NumberOfUnknowns);
  static_assert(PaddedCell::PaddedNumberOfUnknowns - NumberOfUnknowns < PEANO_WITH_SIMDLEN);
  static_assert(PaddedCell::PaddedNumberOfData % PEANO_WITH_SIMDLEN == 0);
  static_assert(PaddedCell::PaddedNumberOfData >= NumberOfData);
  static_assert(PaddedCell::PaddedNumberOfData - NumberOfData < PEANO_WITH_SIMDLEN);

  static_assert(ExactWidthCell::NodesPerAxis == NodesPerAxis);
  static_assert(ExactWidthCell::PaddedNumberOfUnknowns == PEANO_WITH_SIMDLEN);
  static_assert(ExactWidthCell::PaddedNumberOfData == PEANO_WITH_SIMDLEN);
  static_assert(OneAboveWidthCell::NodesPerAxis == NodesPerAxis);
  static_assert(OneAboveWidthCell::PaddedNumberOfUnknowns == 2 * PEANO_WITH_SIMDLEN);
  static_assert(OneAboveWidthCell::PaddedNumberOfData == 2 * PEANO_WITH_SIMDLEN);

  constexpr int FluxValuesPerAxis = NodesPerCell * PaddedCell::PaddedNumberOfUnknowns;

  const double QuadraturePoints[NodesPerAxis] = {0.5 * (1.0 - std::sqrt(0.6)), 0.5, 0.5 * (1.0 + std::sqrt(0.6))};

  constexpr double QuadraturePointsP1[] = {0.21132486540518713, 0.7886751345948129};
  constexpr double QuadraturePointsP2[] = {0.1127016653792583, 0.5, 0.8872983346207417};

  double getBasisValue(const double x, const int node) {
    double result = 1.0;
    for (int other = 0; other < NodesPerAxis; other++) {
      if (other != node) {
        result *= (x - QuadraturePoints[other]) / (QuadraturePoints[node] - QuadraturePoints[other]);
      }
    }
    return result;
  }

  double getBasisDerivative(const double x, const int node) {
    double result = 0.0;
    for (int omitted = 0; omitted < NodesPerAxis; omitted++) {
      if (omitted != node) {
        double term = 1.0 / (QuadraturePoints[node] - QuadraturePoints[omitted]);
        for (int other = 0; other < NodesPerAxis; other++) {
          if (other != node and other != omitted) {
            term *= (x - QuadraturePoints[other]) / (QuadraturePoints[node] - QuadraturePoints[other]);
          }
        }
        result += term;
      }
    }
    return result;
  }

  struct DerivativeOperator final {
    double entries[NodesPerAxis * NodesPerAxis]{};

    DerivativeOperator() {
      for (int row = 0; row < NodesPerAxis; row++) {
        for (int column = 0; column < NodesPerAxis; column++) {
          entries[row * NodesPerAxis + column] = getBasisDerivative(QuadraturePoints[row], column);
        }
      }
    }
  };

  struct EndCoefficients final {
    double left[NodesPerAxis]{};
    double right[NodesPerAxis]{};

    EndCoefficients() {
      for (int node = 0; node < NodesPerAxis; node++) {
        left[node]  = getBasisValue(0.0, node);
        right[node] = getBasisValue(1.0, node);
      }
    }
  };

  int getCellNodeInAxisOrder(const int normal, const int faceNode, const int lineNode) {
    auto nodeIndex    = peano4::dDelinearisedExclusive(faceNode, NodesPerAxis, normal);
    nodeIndex(normal) = lineNode;
    return peano4::dLinearised(nodeIndex, NodesPerAxis);
  }

  tarch::la::Vector<DIMENSIONS, double> getCellSize() {
    tarch::la::Vector<DIMENSIONS, double> cellSize;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      cellSize(axis) = 0.5 + 0.25 * axis;
    }
    return cellSize;
  }

  tarch::la::Vector<DIMENSIONS, double> getRampOverAxes(const double first, const double increment) {
    tarch::la::Vector<DIMENSIONS, double> result;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      result(axis) = first + increment * axis;
    }
    return result;
  }

  double getAffineField(const tarch::la::Vector<DIMENSIONS, double>& position) {
    double result = 1.0;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      result += (1.0 + axis) * position(axis);
    }
    return result;
  }

  void fillAffineNodalValues(
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    const int                                    order,
    const double* NOALIAS const                  quadraturePoints,
    double* NOALIAS const                        values
  ) {
    peano4::dForEach(order + 1, [&](const tarch::la::Vector<DIMENSIONS, int>& node) {
      tarch::la::Vector<DIMENSIONS, double> position;
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        position(axis) = cellCentre(axis) - 0.5 * cellSize(axis) + quadraturePoints[node(axis)] * cellSize(axis);
      }
      values[peano4::dLinearised(node, order + 1)] = getAffineField(position);
    });
  }

  constexpr int    WalkNodesPerAxis  = 2;
  constexpr int    WalkValuesPerNode = 3;
  constexpr int    WalkNodesPerCell  = exahype2::dg::getNodesPerCell(WalkNodesPerAxis);
  constexpr auto   WalkValuesPerCell = static_cast<std::size_t>(WalkNodesPerCell) * WalkValuesPerNode;
  constexpr double WalkCellSize      = 2.0;
  constexpr double WalkPoints[]      = {0.25, 0.75};
  constexpr double WalkWeights[]     = {0.5, 0.5};

  constexpr int NumberOfEntries     = PEANO_WITH_SIMDLEN;
  constexpr int NumberOfTargetNodes = 4;
  constexpr int NumberOfSourceNodes = 2;

  // Fills distinct and non-symmetric entries, so an index mix-up does not cancel out.
  void fillOperands(
    double (&values)[NumberOfSourceNodes * NumberOfEntries],
    double (&operatorMatrix)[NumberOfTargetNodes * NumberOfSourceNodes]
  ) {
    for (int entry = 0; entry < NumberOfSourceNodes * NumberOfEntries; entry++) {
      values[entry] = 1.0 + 0.25 * entry;
    }
    for (int entry = 0; entry < NumberOfTargetNodes * NumberOfSourceNodes; entry++) {
      operatorMatrix[entry] = 2.0 - 0.125 * entry;
    }
  }

  constexpr int    SubdivisionFactor  = peano4::SubdivisionFactor;
  constexpr int    MatrixNodesPerAxis = 4;
  constexpr double MatrixNodes[MatrixNodesPerAxis]{
    0.06943184420297371,
    0.33000947820757187,
    0.6699905217924281,
    0.9305681557970262
  };
  constexpr double MatrixWeights[MatrixNodesPerAxis]{
    0.1739274225687269,
    0.3260725774312731,
    0.3260725774312731,
    0.1739274225687269
  };

  constexpr auto Interpolation = exahype2::dg::getInterpolationMatrix<MatrixNodesPerAxis>(MatrixNodes);
  constexpr auto Restriction   = exahype2::dg::getRestrictionMatrix<MatrixNodesPerAxis>(MatrixNodes);
  constexpr auto WeightedRestriction =
    exahype2::dg::getWeightedRestrictionMatrix<MatrixNodesPerAxis>(MatrixNodes, MatrixWeights);

  static_assert(
    Interpolation.size() == static_cast<std::size_t>(SubdivisionFactor) * MatrixNodesPerAxis * MatrixNodesPerAxis
  );

  constexpr int getIndex(const int child, const int row, const int column) {
    return (child * MatrixNodesPerAxis + row) * MatrixNodesPerAxis + column;
  }

  constexpr int getMirrorIndex(const int child, const int row, const int column) {
    return getIndex(SubdivisionFactor - 1 - child, MatrixNodesPerAxis - 1 - row, MatrixNodesPerAxis - 1 - column);
  }

  double getCubicValue(const double x) { return 1.0 + 2.0 * x - 3.0 * x * x + 4.0 * x * x * x; }

  using Setup = exahype2::dg::unittests::TransferSetup;

  using ProjectionRule = exahype2::dg::ProjectionRule;
  using ProjectionItem = exahype2::dg::ProjectionItem;

  constexpr int InputDOFsPerAxis  = 3;
  constexpr int OutputDOFsPerAxis = 4;
  constexpr int ValuesPerDOF      = 2;

  using ProjectionMatrix = std::array<double, static_cast<std::size_t>(InputDOFsPerAxis* OutputDOFsPerAxis)>;

  ProjectionMatrix getMirrorSymmetricProjection() {
    const auto getTerm = [](const int inputDOF, const int outputDOF) {
      return 0.13 * (inputDOF + 1) * (outputDOF + 2) + 0.07 / (inputDOF + outputDOF + 3);
    };
    ProjectionMatrix matrix{};
    for (int inputDOF = 0; inputDOF < InputDOFsPerAxis; inputDOF++) {
      for (int outputDOF = 0; outputDOF < OutputDOFsPerAxis; outputDOF++) {
        matrix[static_cast<std::size_t>(inputDOF * OutputDOFsPerAxis + outputDOF)] =
          getTerm(inputDOF, outputDOF) + getTerm(InputDOFsPerAxis - 1 - inputDOF, OutputDOFsPerAxis - 1 - outputDOF);
      }
    }
    return matrix;
  }

  template <int Dimensions>
  int getMovedValue(const int value, const int dofsPerAxis, const int firstAxis, const int secondAxis) {
    const int entry = value % ValuesPerDOF;
    int       rest  = value / ValuesPerDOF;
    int       index[Dimensions];
    for (int axis = 0; axis < Dimensions; axis++) {
      index[axis] = rest % dofsPerAxis;
      rest /= dofsPerAxis;
    }
    // Reads a negative second axis as a reflection of the first axis, because a swap needs two axes.
    if (secondAxis < 0) {
      index[firstAxis] = dofsPerAxis - 1 - index[firstAxis];
    } else {
      std::swap(index[firstAxis], index[secondAxis]);
    }
    int moved = 0;
    for (int axis = Dimensions - 1; axis >= 0; axis--) {
      moved = moved * dofsPerAxis + index[axis];
    }
    return moved * ValuesPerDOF + entry;
  }

  template <int Dimensions>
  std::vector<double> getProjectionInput() {
    std::vector<double> input(static_cast<std::size_t>(peano4::power(InputDOFsPerAxis, Dimensions) * ValuesPerDOF));
    for (std::size_t value = 0; value < input.size(); value++) {
      input[value] = 1.0 + 0.37 * static_cast<double>(value % 11) - 0.05 * static_cast<double>(value);
    }
    return input;
  }

  template <int Dimensions, ProjectionRule Rule>
  std::vector<double> project(const std::vector<double>& input) {
    const ProjectionMatrix matrix = getMirrorSymmetricProjection();
    std::vector<double> output(static_cast<std::size_t>(peano4::power(OutputDOFsPerAxis, Dimensions) * ValuesPerDOF));
    exahype2::dg::projectTensorProduct<Dimensions, InputDOFsPerAxis, OutputDOFsPerAxis, ValuesPerDOF, Rule>(
      input.data(),
      output.data(),
      matrix.data()
    );
    return output;
  }

  template <int Dimensions, ProjectionRule Rule>
  int countSwappedProjectionMismatches() {
    const std::vector<double> input              = getProjectionInput<Dimensions>();
    const std::vector<double> output             = project<Dimensions, Rule>(input);
    int                       numberOfMismatches = 0;
    for (int firstAxis = 0; firstAxis < Dimensions; firstAxis++) {
      for (int secondAxis = firstAxis + 1; secondAxis < Dimensions; secondAxis++) {
        std::vector<double> swappedInput(input.size());
        for (int value = 0; value < static_cast<int>(input.size()); value++) {
          swappedInput[getMovedValue<Dimensions>(value, InputDOFsPerAxis, firstAxis, secondAxis)] = input[value];
        }
        const std::vector<double> swappedOutput = project<Dimensions, Rule>(swappedInput);
        for (int value = 0; value < static_cast<int>(output.size()); value++) {
          const int movedValue = getMovedValue<Dimensions>(value, OutputDOFsPerAxis, firstAxis, secondAxis);
          if (swappedOutput[movedValue] != output[value]) {
            numberOfMismatches++;
          }
        }
      }
    }
    return numberOfMismatches;
  }

  template <int Dimensions, ProjectionRule Rule>
  int countReflectedProjectionMismatches() {
    const std::vector<double> input              = getProjectionInput<Dimensions>();
    const std::vector<double> output             = project<Dimensions, Rule>(input);
    int                       numberOfMismatches = 0;
    for (int axis = 0; axis < Dimensions; axis++) {
      std::vector<double> reflectedInput(input.size());
      for (int value = 0; value < static_cast<int>(input.size()); value++) {
        const double sign = value % ValuesPerDOF == 1 ? -1.0 : 1.0;
        reflectedInput[getMovedValue<Dimensions>(value, InputDOFsPerAxis, axis, -1)] = sign * input[value];
      }
      const std::vector<double> reflectedOutput = project<Dimensions, Rule>(reflectedInput);
      for (int value = 0; value < static_cast<int>(output.size()); value++) {
        const double sign = value % ValuesPerDOF == 1 ? -1.0 : 1.0;
        if (reflectedOutput[getMovedValue<Dimensions>(value, OutputDOFsPerAxis, axis, -1)] != sign * output[value]) {
          numberOfMismatches++;
        }
      }
    }
    return numberOfMismatches;
  }

  template <int Dimensions, ProjectionRule StageRule, ProjectionItem StageItem>
  int countSplitProjectionMismatches() {
    constexpr int NumberOfScratchValues = exahype2::dg::getNumberOfScratchValuesOfTensorProduct<
      Dimensions,
      InputDOFsPerAxis,
      OutputDOFsPerAxis,
      ValuesPerDOF
    >();
    const ProjectionMatrix    matrix = getMirrorSymmetricProjection();
    const std::vector<double> input  = getProjectionInput<Dimensions>();
    const std::vector<double> output = project<Dimensions, StageRule>(input);
    const auto                weights =
      exahype2::dg::getProjectionWeightsOfDOFPairs<InputDOFsPerAxis, OutputDOFsPerAxis>(matrix.data());
    int numberOfMismatches = 0;
    for (const int numberOfThreads : {1, 2, 3, 7, 32}) {
      std::vector<double> scratch(NumberOfScratchValues);
      std::vector<double> splitOutput(output.size());
      for (int stage = 0; stage < exahype2::dg::getNumberOfStagesOfTensorProduct<Dimensions>(); stage++) {
        for (int thread = numberOfThreads - 1; thread >= 0; thread--) {
          exahype2::dg::projectTensorProductStage<
            Dimensions,
            InputDOFsPerAxis,
            OutputDOFsPerAxis,
            ValuesPerDOF,
            StageRule,
            StageItem
          >(stage, input.data(), splitOutput.data(), matrix.data(), weights, scratch.data(), thread, numberOfThreads);
        }
      }
      for (std::size_t value = 0; value < output.size(); value++) {
        if (splitOutput[value] != output[value]) {
          numberOfMismatches++;
        }
      }
    }
    return numberOfMismatches;
  }

  template <int NumberOfNodes>
  int countReflectedDerivativeMismatches(const double* const operatorMatrix) {
    int numberOfMismatches = 0;
    for (const double sign : {1.0, -1.0}) {
      double values[NumberOfNodes * NumberOfEntries];
      double reflected[NumberOfNodes * NumberOfEntries];
      for (int node = 0; node < NumberOfNodes; node++) {
        const int mirroredNode = NumberOfNodes - 1 - node;
        for (int entry = 0; entry < NumberOfEntries; entry++) {
          values[node * NumberOfEntries + entry]            = 0.1 * (1 + 3 * node) - 0.7 * entry + 0.013 * node * node;
          reflected[mirroredNode * NumberOfEntries + entry] = sign * values[node * NumberOfEntries + entry];
        }
      }

      const auto derivativeWeights = exahype2::dg::getDerivativeWeightsOfNodePairs<NumberOfNodes>(operatorMatrix);
      double     derivative[NumberOfNodes * NumberOfEntries];
      double     reflectedDerivative[NumberOfNodes * NumberOfEntries];
      exahype2::dg::differentiateAlongAxis<NumberOfEntries, NumberOfNodes, true, double, double>(
        derivative,
        NumberOfEntries,
        values,
        NumberOfEntries,
        derivativeWeights,
        0.5
      );
      exahype2::dg::differentiateAlongAxis<NumberOfEntries, NumberOfNodes, true, double, double>(
        reflectedDerivative,
        NumberOfEntries,
        reflected,
        NumberOfEntries,
        derivativeWeights,
        0.5
      );
      for (int node = 0; node < NumberOfNodes; node++) {
        const int mirroredNode = NumberOfNodes - 1 - node;
        for (int entry = 0; entry < NumberOfEntries; entry++) {
          if (
            reflectedDerivative[mirroredNode * NumberOfEntries + entry]
            != -sign * derivative[node * NumberOfEntries + entry]
          ) {
            numberOfMismatches++;
          }
        }
      }
    }
    return numberOfMismatches;
  }

  template <int NumberOfNodes>
  int countReflectedFaceMismatches(const double* const leftCoefficients, const double* const rightCoefficients) {
    constexpr int ValuesPerNode      = 2;
    constexpr int NumberOfCellNodes  = exahype2::dg::getNodesPerCell(NumberOfNodes);
    constexpr int NumberOfFaceNodes  = exahype2::dg::getNodesPerFace(NumberOfNodes);
    constexpr int ReflectedAxis      = 0;
    int           numberOfMismatches = 0;
    for (const double sign : {1.0, -1.0}) {
      double field[NumberOfCellNodes * ValuesPerNode];
      double reflected[NumberOfCellNodes * ValuesPerNode];
      for (int cellNode = 0; cellNode < NumberOfCellNodes; cellNode++) {
        auto mirroredNode           = peano4::dDelinearised(cellNode, NumberOfNodes);
        mirroredNode(ReflectedAxis) = NumberOfNodes - 1 - mirroredNode(ReflectedAxis);
        const int mirroredCellNode  = peano4::dLinearised(mirroredNode, NumberOfNodes);
        for (int value = 0; value < ValuesPerNode; value++) {
          field[cellNode * ValuesPerNode + value] = 0.1 * (1 + cellNode) - 0.7 * value + 0.013 * cellNode * cellNode;
          reflected[mirroredCellNode * ValuesPerNode + value] = sign * field[cellNode * ValuesPerNode + value];
        }
      }

      double lowerFace[NumberOfFaceNodes * ValuesPerNode];
      double upperFace[NumberOfFaceNodes * ValuesPerNode];
      double lowerFaceOfReflected[NumberOfFaceNodes * ValuesPerNode];
      double upperFaceOfReflected[NumberOfFaceNodes * ValuesPerNode];
      exahype2::dg::extrapolateNodalFieldToFacePair<
        NumberOfNodes,
        ValuesPerNode,
        ValuesPerNode,
        double,
        double,
        double
      >(lowerFace, upperFace, field, leftCoefficients, rightCoefficients, ReflectedAxis);
      exahype2::dg::extrapolateNodalFieldToFacePair<
        NumberOfNodes,
        ValuesPerNode,
        ValuesPerNode,
        double,
        double,
        double
      >(lowerFaceOfReflected, upperFaceOfReflected, reflected, leftCoefficients, rightCoefficients, ReflectedAxis);
      for (int entry = 0; entry < NumberOfFaceNodes * ValuesPerNode; entry++) {
        if (lowerFaceOfReflected[entry] != sign * upperFace[entry]) {
          numberOfMismatches++;
        }
        if (upperFaceOfReflected[entry] != sign * lowerFace[entry]) {
          numberOfMismatches++;
        }
      }
    }
    return numberOfMismatches;
  }

  template <int NumberOfNodes>
  int countMirroredBasisFunctionMismatches() {
    // Derives each lower node as one minus an upper node, so the lower nodes mirror the upper nodes exactly.
    double nodes[NumberOfNodes];
    for (int node = NumberOfNodes / 2; node < NumberOfNodes; node++) {
      nodes[node] = 0.5 + 0.07 * (node - NumberOfNodes / 2) + 0.031 * (node + 1);
    }
    if constexpr (NumberOfNodes % 2 == 1) {
      nodes[NumberOfNodes / 2] = 0.5;
    }
    for (int node = 0; node < NumberOfNodes / 2; node++) {
      nodes[node] = 1.0 - nodes[NumberOfNodes - 1 - node];
    }

    int numberOfMismatches = 0;
    for (const double offsetFromCentre : {0.0, 0.1, 0.123, 0.29, 0.37, 0.5}) {
      for (int basisFunction = 0; basisFunction < NumberOfNodes; basisFunction++) {
        const int mirroredFunction = NumberOfNodes - 1 - basisFunction;
        if (
          exahype2::dg::getLagrangeBasisFunction<NumberOfNodes>(nodes, basisFunction, offsetFromCentre)
          != exahype2::dg::getLagrangeBasisFunction<NumberOfNodes>(nodes, mirroredFunction, -offsetFromCentre)
        ) {
          numberOfMismatches++;
        }
      }
    }
    return numberOfMismatches;
  }

  void interpolateEveryNode(
    const double* const coarseCell,
    double* const       fineCell,
    const double* const interpolationMatrix,
    const int           childPosition
  ) {
    double referencesAndBounds[exahype2::dg::ReferenceAndBoundValuesPerCell<Setup::ValuesPerNode>];
    for (int value = 0; value < Setup::ValuesPerNode; value++) {
      exahype2::dg::computeReferenceAndBoundOfParent<Setup::NodesPerAxis, Setup::ValuesPerNode>(
        coarseCell,
        interpolationMatrix,
        value,
        referencesAndBounds
      );
    }
    for (int fineNode = 0; fineNode < Setup::NodesPerCell; fineNode++) {
      exahype2::dg::interpolateNode<Setup::NodesPerAxis, Setup::ValuesPerNode>(
        coarseCell,
        fineCell,
        interpolationMatrix,
        referencesAndBounds,
        childPosition,
        fineNode
      );
    }
  }

  void restrictEveryNode(
    const double* const fineCells[peano4::ChildrenPerCell],
    double* const       coarseCell,
    const double* const restrictionMatrix
  ) {
    double referencesAndBounds[exahype2::dg::ReferenceAndBoundValuesPerCell<Setup::ValuesPerNode>];
    for (int value = 0; value < Setup::ValuesPerNode; value++) {
      exahype2::dg::computeReferenceAndBoundOfChildren<Setup::NodesPerAxis, Setup::ValuesPerNode>(
        fineCells,
        restrictionMatrix,
        value,
        referencesAndBounds
      );
    }
    for (int coarseNode = 0; coarseNode < Setup::NodesPerCell; coarseNode++) {
      exahype2::dg::restrictNode<Setup::NodesPerAxis, Setup::ValuesPerNode>(
        fineCells,
        coarseCell,
        restrictionMatrix,
        referencesAndBounds,
        coarseNode
      );
    }
  }

  constexpr int ValuesPerDispatchedNode = 2 * PEANO_WITH_SIMDLEN;

  template <int NumberOfNodes>
  struct DifferentiateLine final {
    const double* values{nullptr};
    const double* derivativeOperator{nullptr};
    double*       derivatives{nullptr};

    INLINE_METHOD GPU_CALLABLE_METHOD void operator()(const int line) const {
      exahype2::dg::differentiateAlongAxis<ValuesPerDispatchedNode, NumberOfNodes, true, double, double>(
        derivatives + line * NumberOfNodes * ValuesPerDispatchedNode,
        ValuesPerDispatchedNode,
        values + line * NumberOfNodes * ValuesPerDispatchedNode,
        ValuesPerDispatchedNode,
        exahype2::dg::getDerivativeWeightsOfNodePairs<NumberOfNodes>(derivativeOperator),
        1.5,
        0.25
      );
    }
  };

  template <int NumberOfNodes>
  std::pair<std::vector<double>, std::vector<double>> getDerivativesOfDispatchAndHost() {
    constexpr int       NumberOfLines = 64;
    std::vector<double> values(NumberOfLines * NumberOfNodes * ValuesPerDispatchedNode);
    for (std::size_t value = 0; value < values.size(); value++) {
      values[value] = 0.001 * static_cast<double>(value % 97) - 0.04;
    }
    std::vector<double> derivativeOperator(NumberOfNodes * NumberOfNodes);
    for (std::size_t entry = 0; entry < derivativeOperator.size(); entry++) {
      derivativeOperator[entry] = 0.01 * static_cast<double>(entry % 13) - 0.06;
    }

    tarch::accelerator::Buffer<double> deviceValues(tarch::MemoryLocation::Device);
    tarch::accelerator::Buffer<double> deviceOperator(tarch::MemoryLocation::Device);
    tarch::accelerator::Buffer<double> deviceDerivatives(tarch::MemoryLocation::Device);
    deviceValues.setValues(values);
    deviceOperator.setValues(derivativeOperator);
    deviceDerivatives.setValues(std::vector<double>(values.size(), 0.0));
    tarch::accelerator::parallelFor(
      tarch::accelerator::Range(NumberOfLines),
      DifferentiateLine<NumberOfNodes>{deviceValues.getData(), deviceOperator.getData(), deviceDerivatives.getData()}
    );

    std::vector<double>                    hostDerivatives(values.size(), 0.0);
    const DifferentiateLine<NumberOfNodes> differentiateOnHost{
      values.data(),
      derivativeOperator.data(),
      hostDerivatives.data()
    };
    for (int line = 0; line < NumberOfLines; line++) {
      differentiateOnHost(line);
    }
    return {deviceDerivatives.getValues(), hostDerivatives};
  }
} // namespace

UNIT_TEST("A cell stores one node per combination of the axis nodes and a face one per tangential combination") {
  GIVEN("The number of node combinations that a loop over the nodes along every axis visits") {
    int numberOfVisitedNodes = 0;
    peano4::dForEach(NodesPerAxis, [&]([[maybe_unused]] const tarch::la::Vector<DIMENSIONS, int>& node) {
      numberOfVisitedNodes++;
    });

    WHEN("The test counts the nodes of a cell and of a face") {
      const int nodesPerCell = exahype2::dg::getNodesPerCell(NodesPerAxis);
      const int nodesPerFace = exahype2::dg::getNodesPerFace(NodesPerAxis);

      THEN("A cell stores every combination and a face the combinations over the nodes per axis") {
        VALIDATE_EQUALS(nodesPerCell, numberOfVisitedNodes);
        VALIDATE_EQUALS(nodesPerFace, numberOfVisitedNodes / NodesPerAxis);
      }
    }
  }
}

UNIT_TEST("A number pads to the next multiple of the vector width") {
  GIVEN("The numbers zero and one, the vector width and the number one above it") {
    THEN("They pad to zero, to one width, to one width and to two widths") {
      VALIDATE_EQUALS(exahype2::dg::getPaddedNumberOf(0), 0);
      VALIDATE_EQUALS(exahype2::dg::getPaddedNumberOf(1), PEANO_WITH_SIMDLEN);
      VALIDATE_EQUALS(exahype2::dg::getPaddedNumberOf(PEANO_WITH_SIMDLEN), PEANO_WITH_SIMDLEN);
      VALIDATE_EQUALS(exahype2::dg::getPaddedNumberOf(PEANO_WITH_SIMDLEN + 1), 2 * PEANO_WITH_SIMDLEN);
    }
  }
}

UNIT_TEST("A default-constructed table bundle stores null pointers and every field keeps the table that it receives") {
  GIVEN("A default-constructed bundle of double tables and one of float tables") {
    const exahype2::dg::BasisTables<double> emptyTables;
    const exahype2::dg::BasisTables<float>  narrowTables;

    THEN("Every table of the double bundle and the quadrature points of the float bundle are null pointers") {
      VALIDATE_EQUALS(emptyTables.quadraturePoints, static_cast<const double*>(nullptr));
      VALIDATE_EQUALS(emptyTables.quadratureWeights, static_cast<const double*>(nullptr));
      VALIDATE_EQUALS(emptyTables.inverseQuadratureWeights, static_cast<const double*>(nullptr));
      VALIDATE_EQUALS(emptyTables.cellQuadratureWeights, static_cast<const double*>(nullptr));
      VALIDATE_EQUALS(emptyTables.inverseCellQuadratureWeights, static_cast<const double*>(nullptr));
      VALIDATE_EQUALS(emptyTables.stiffnessOperator, static_cast<const double*>(nullptr));
      VALIDATE_EQUALS(emptyTables.stiffnessOperatorTransposed, static_cast<const double*>(nullptr));
      VALIDATE_EQUALS(emptyTables.derivativeOperator, static_cast<const double*>(nullptr));
      VALIDATE_EQUALS(emptyTables.inversePicardOperator, static_cast<const double*>(nullptr));
      VALIDATE_EQUALS(emptyTables.leftFaceCoefficients, static_cast<const double*>(nullptr));
      VALIDATE_EQUALS(emptyTables.rightFaceCoefficients, static_cast<const double*>(nullptr));
      VALIDATE_EQUALS(narrowTables.quadraturePoints, static_cast<const float*>(nullptr));
    }
  }

  GIVEN("Stub storage of eleven tables and a bundle of double tables") {
    constexpr int                     NumberOfTables             = 11;
    static constexpr double           StubTables[NumberOfTables] = {};
    exahype2::dg::BasisTables<double> tables;

    WHEN("Every field of the bundle takes its own stub table") {
      tables.quadraturePoints             = StubTables + 0;
      tables.quadratureWeights            = StubTables + 1;
      tables.inverseQuadratureWeights     = StubTables + 2;
      tables.cellQuadratureWeights        = StubTables + 3;
      tables.inverseCellQuadratureWeights = StubTables + 4;
      tables.stiffnessOperator            = StubTables + 5;
      tables.stiffnessOperatorTransposed  = StubTables + 6;
      tables.derivativeOperator           = StubTables + 7;
      tables.inversePicardOperator        = StubTables + 8;
      tables.leftFaceCoefficients         = StubTables + 9;
      tables.rightFaceCoefficients        = StubTables + 10;

      THEN("Every field keeps its stub table") {
        VALIDATE_EQUALS(tables.quadraturePoints, StubTables + 0);
        VALIDATE_EQUALS(tables.quadratureWeights, StubTables + 1);
        VALIDATE_EQUALS(tables.inverseQuadratureWeights, StubTables + 2);
        VALIDATE_EQUALS(tables.cellQuadratureWeights, StubTables + 3);
        VALIDATE_EQUALS(tables.inverseCellQuadratureWeights, StubTables + 4);
        VALIDATE_EQUALS(tables.stiffnessOperator, StubTables + 5);
        VALIDATE_EQUALS(tables.stiffnessOperatorTransposed, StubTables + 6);
        VALIDATE_EQUALS(tables.derivativeOperator, StubTables + 7);
        VALIDATE_EQUALS(tables.inversePicardOperator, StubTables + 8);
        VALIDATE_EQUALS(tables.leftFaceCoefficients, StubTables + 9);
        VALIDATE_EQUALS(tables.rightFaceCoefficients, StubTables + 10);
      }
    }
  }
}

UNIT_TEST("A reference node maps onto the cell offset plus the node's fraction of the cell size") {
  GIVEN("A cell, a node index that differs per axis and node tables in double and in float precision") {
    static constexpr float             NarrowPoints[] = {0.25F, 0.5F, 0.75F};
    const auto                         cellCentre     = getRampOverAxes(0.4, 0.2);
    const auto                         cellSize       = getRampOverAxes(0.2, 0.2);
    tarch::la::Vector<DIMENSIONS, int> index;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      index(axis) = (2 * axis) % 3;
    }

    WHEN("The test reads the quadrature point of the node index from both tables") {
      const auto position       = exahype2::dg::getQuadraturePoint(cellCentre, cellSize, index, QuadraturePointsP2);
      const auto narrowPosition = exahype2::dg::getQuadraturePoint(cellCentre, cellSize, index, NarrowPoints);

      THEN("Every coordinate is the offset plus the node times the cell size, with the float node widened to double") {
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          const double expected = cellCentre(axis) + (QuadraturePointsP2[index(axis)] - 0.5) * cellSize(axis);
          VALIDATE_NUMERICAL_EQUALS(position(axis), expected, axis);
        }
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          const double expected =
            cellCentre(axis) + (static_cast<double>(NarrowPoints[index(axis)]) - 0.5) * cellSize(axis);
          VALIDATE_NUMERICAL_EQUALS(narrowPosition(axis), expected, axis);
        }
      }
    }
  }
}

UNIT_TEST("Every node receives the weight of the cell volume divided by the number of nodes") {
  GIVEN("A cell of size two around the point one and a buffer of three values at each of its nodes") {
    static constexpr tarch::la::Vector<DIMENSIONS, double> CellCentre(1.0);
    static constexpr tarch::la::Vector<DIMENSIONS, double> CellSize(WalkCellSize);
    std::array<double, WalkValuesPerCell>                  values{};

    WHEN("The loop over the nodes records the arguments of every visit") {
      std::vector<int>                                   indexOfVisit;
      std::vector<std::ptrdiff_t>                        offsetOfVisit;
      std::vector<tarch::la::Vector<DIMENSIONS, double>> positionOfVisit;
      std::vector<tarch::la::Vector<DIMENSIONS, double>> cellSizeOfVisit;
      std::vector<double>                                weightOfVisit;
      exahype2::dg::forEachNode<WalkNodesPerAxis, WalkValuesPerNode>(
        CellCentre,
        CellSize,
        WalkPoints,
        WalkWeights,
        values.data(),
        [&](double* const value, const auto& x, const auto& h, const double weight, const int index) {
          indexOfVisit.push_back(index);
          offsetOfVisit.push_back(value - values.data());
          positionOfVisit.push_back(x);
          cellSizeOfVisit.push_back(h);
          weightOfVisit.push_back(weight);
        }
      );
      const auto numberOfVisits = static_cast<int>(indexOfVisit.size());

      THEN("The loop visits every node once in index order with its values, position, cell size and weight") {
        VALIDATE_EQUALS(numberOfVisits, WalkNodesPerCell);
        const double cellVolume = std::pow(WalkCellSize, DIMENSIONS);
        for (int visit = 0; visit < numberOfVisits; visit++) {
          const int index = indexOfVisit[visit];
          VALIDATE_EQUALS(index, visit);
          VALIDATE_EQUALS(offsetOfVisit[visit], static_cast<std::ptrdiff_t>(index) * WalkValuesPerNode);
          int remainingIndex = index;
          for (int axis = 0; axis < DIMENSIONS; axis++) {
            VALIDATE_NUMERICAL_EQUALS(
              positionOfVisit[visit](axis),
              0.5 + (remainingIndex % WalkNodesPerAxis) * 1.0,
              index,
              axis
            );
            VALIDATE_NUMERICAL_EQUALS(cellSizeOfVisit[visit](axis), WalkCellSize, index, axis);
            remainingIndex /= WalkNodesPerAxis;
          }
          VALIDATE_NUMERICAL_EQUALS(weightOfVisit[visit], cellVolume / WalkNodesPerCell);
        }
      }
    }
  }
}

UNIT_TEST("The loop over the nodes passes a single-precision buffer to the functor as a pointer into that buffer") {
  GIVEN("A cell of size two around the point one and a float buffer of three values per node counting from zero") {
    static constexpr tarch::la::Vector<DIMENSIONS, double> CellCentre(1.0);
    static constexpr tarch::la::Vector<DIMENSIONS, double> CellSize(WalkCellSize);
    std::array<float, WalkValuesPerCell>                   values{};
    for (std::size_t entry = 0; entry < WalkValuesPerCell; entry++) {
      values[entry] = static_cast<float>(entry);
    }
    const float* const constValues = values.data();

    WHEN("The loop over the read-only buffer records the first value of every node and sums the last ones") {
      std::vector<int>    indexOfVisit;
      std::vector<double> firstValueOfVisit;
      double              sum = 0.0;
      exahype2::dg::forEachNode<WalkNodesPerAxis, WalkValuesPerNode>(
        CellCentre,
        CellSize,
        WalkPoints,
        WalkWeights,
        constValues,
        [&](
          const float* const            value,
          [[maybe_unused]] const auto&  x,
          [[maybe_unused]] const auto&  h,
          [[maybe_unused]] const double weight,
          const int                     index
        ) {
          indexOfVisit.push_back(index);
          firstValueOfVisit.push_back(static_cast<double>(value[0]));
          sum += value[WalkValuesPerNode - 1];
        }
      );

      THEN("Every visit reads the first value of its own node and the last values sum to their total") {
        for (std::size_t visit = 0; visit < indexOfVisit.size(); visit++) {
          const auto expected = static_cast<double>(indexOfVisit[visit] * WalkValuesPerNode);
          VALIDATE_NUMERICAL_EQUALS(firstValueOfVisit[visit], expected);
        }
        double expected = 0.0;
        for (int node = 0; node < WalkNodesPerCell; node++) {
          expected += node * WalkValuesPerNode + WalkValuesPerNode - 1;
        }
        VALIDATE_NUMERICAL_EQUALS(sum, expected);
      }
    }
  }
}

UNIT_TEST("A polynomial of order one returns the affine field it interpolates at every point of the cell") {
  GIVEN("A cell, the values of an affine field at its nodes of order one and the position of its first node") {
    constexpr int                                          Order = 1;
    static constexpr tarch::la::Vector<DIMENSIONS, double> CellSize(0.2);
    const auto                                             cellCentre = getRampOverAxes(0.4, 0.2);

    double values[exahype2::dg::getNodesPerCell(Order + 1)];
    fillAffineNodalValues(cellCentre, CellSize, Order, QuadraturePointsP1, values);

    auto firstNode = cellCentre - 0.5 * CellSize;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      firstNode(axis) += QuadraturePointsP1[0] * CellSize(axis);
    }

    WHEN("The test evaluates the polynomial at the first node and at the cell centre") {
      const double valueAtFirstNode =
        exahype2::dg::evaluatePolynomial(cellCentre, CellSize, Order, QuadraturePointsP1, 1, values, firstNode, 0);
      const double valueAtCentre =
        exahype2::dg::evaluatePolynomial(cellCentre, CellSize, Order, QuadraturePointsP1, 1, values, cellCentre, 0);

      THEN("Both values equal the affine field at their position") {
        VALIDATE_NUMERICAL_EQUALS(valueAtFirstNode, getAffineField(firstNode), Order);
        VALIDATE_NUMERICAL_EQUALS(valueAtCentre, getAffineField(cellCentre), Order);
      }
    }
  }
}

UNIT_TEST("A polynomial of order two returns the affine field it interpolates at every point of the cell") {
  GIVEN("A cell, the values of an affine field at its nodes of order two and the position of its first node") {
    constexpr int                                          Order = 2;
    static constexpr tarch::la::Vector<DIMENSIONS, double> CellSize(0.2);
    const auto                                             cellCentre = getRampOverAxes(0.4, 0.2);

    double values[exahype2::dg::getNodesPerCell(Order + 1)];
    fillAffineNodalValues(cellCentre, CellSize, Order, QuadraturePointsP2, values);

    auto firstNode = cellCentre - 0.5 * CellSize;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      firstNode(axis) += QuadraturePointsP2[0] * CellSize(axis);
    }

    WHEN("The test evaluates the polynomial at the first node and at the cell centre") {
      const double valueAtFirstNode =
        exahype2::dg::evaluatePolynomial(cellCentre, CellSize, Order, QuadraturePointsP2, 1, values, firstNode, 0);
      const double valueAtCentre =
        exahype2::dg::evaluatePolynomial(cellCentre, CellSize, Order, QuadraturePointsP2, 1, values, cellCentre, 0);

      THEN("Both values equal the affine field at their position") {
        VALIDATE_NUMERICAL_EQUALS(valueAtFirstNode, getAffineField(firstNode), Order);
        VALIDATE_NUMERICAL_EQUALS(valueAtCentre, getAffineField(cellCentre), Order);
      }
    }
  }
}

UNIT_TEST("The references and bounds of the transfer terms follow the value ranges of their entries") {
  GIVEN("Two arrays of three float nodes with two values, their negations and arrays with a constant entry") {
    constexpr int          ValuesPerNode                              = 2;
    constexpr int          NodesPerArray                              = 3;
    constexpr double       MaxWeight                                  = 0.25;
    static constexpr float First[NodesPerArray * ValuesPerNode]       = {4.0F, -1.0F, 2.5F, 7.0F, 3.0F, 0.5F};
    static constexpr float Second[NodesPerArray * ValuesPerNode]      = {0.1F, 1.0F, 5.0F, 2.0F, 3.0F, 0.3F};
    static constexpr float Negated[NodesPerArray * ValuesPerNode]     = {-3.0F, -0.3F, -5.0F, -2.0F, -0.1F, -1.0F};
    static constexpr float NegatedRest[NodesPerArray * ValuesPerNode] = {-3.0F, -0.5F, -2.5F, -7.0F, -4.0F, 1.0F};
    static constexpr float OneEntry[NodesPerArray * ValuesPerNode]    = {2.0F, -1.0F, 2.0F, 6.0F, 2.0F, 0.5F};
    static constexpr const float* Arrays[2]                           = {First, Second};
    static constexpr const float* NegatedArrays[2]                    = {Negated, NegatedRest};
    double                        reference[ValuesPerNode]            = {};
    double                        bound[ValuesPerNode]                = {};
    bool                          varies[ValuesPerNode]               = {};

    WHEN("The references and bounds of both arrays and of their negations take the maximum weight 0.25") {
      double negatedReference[ValuesPerNode] = {};
      double negatedBound[ValuesPerNode]     = {};
      bool   negatedVaries[ValuesPerNode]    = {};
      exahype2::dg::computeReferencesAndBoundsOfTransferTerms<ValuesPerNode>(
        reference,
        bound,
        varies,
        Arrays,
        2,
        NodesPerArray,
        MaxWeight
      );
      exahype2::dg::computeReferencesAndBoundsOfTransferTerms<ValuesPerNode>(
        negatedReference,
        negatedBound,
        negatedVaries,
        NegatedArrays,
        2,
        NodesPerArray,
        MaxWeight
      );

      THEN("Every reference is the midpoint of the value range of its entry and both entries vary") {
        VALIDATE_EQUALS(reference[0], 0.5 * (static_cast<double>(0.1F) + 5.0));
        VALIDATE_EQUALS(reference[1], 0.5 * (-1.0 + 7.0));
        VALIDATE(varies[0] and varies[1]);
      }

      THEN("Every bound is the larger of the magnitude of its reference and the weighted width of its range") {
        VALIDATE_EQUALS(bound[0], 0.5 * (static_cast<double>(0.1F) + 5.0));
        VALIDATE_EQUALS(bound[1], 3.0);
      }

      THEN("The negated nodes negate the references and keep the bounds") {
        VALIDATE_EQUALS(negatedReference[0], -reference[0]);
        VALIDATE_EQUALS(negatedReference[1], -reference[1]);
        VALIDATE_EQUALS(negatedBound[0], bound[0]);
        VALIDATE_EQUALS(negatedBound[1], bound[1]);
        VALIDATE(negatedVaries[0] and negatedVaries[1]);
      }
    }

    WHEN("The references and bounds of the first node of the second array take the weight four") {
      static constexpr const float* ConstantArrays[1] = {Second};
      exahype2::dg::computeReferencesAndBoundsOfTransferTerms<ValuesPerNode>(
        reference,
        bound,
        varies,
        ConstantArrays,
        1,
        1,
        4.0
      );

      THEN("The first reference and bound are the first value of the node and every entry is constant") {
        VALIDATE_EQUALS(reference[0], static_cast<double>(0.1F));
        VALIDATE_EQUALS(bound[0], static_cast<double>(0.1F));
        VALIDATE(not varies[0] and not varies[1]);
      }
    }

    WHEN("The references and bounds of three nodes with a constant first entry take the weight four") {
      static constexpr const float* OneEntryArrays[1] = {OneEntry};
      exahype2::dg::computeReferencesAndBoundsOfTransferTerms<ValuesPerNode>(
        reference,
        bound,
        varies,
        OneEntryArrays,
        1,
        NodesPerArray,
        4.0
      );

      THEN("The first reference is the constant and only the second entry varies") {
        VALIDATE_EQUALS(reference[0], 2.0);
        VALIDATE(not varies[0] and varies[1]);
      }
    }
  }
}

UNIT_TEST("The maximum product of entries is the power of the maximum magnitude among the entries") {
  GIVEN("A matrix of the entries 0.5, -1.5, 0.25 and 1") {
    static constexpr double Matrix[4] = {0.5, -1.5, 0.25, 1.0};

    THEN("The maximum products of zero, one and three entries are one, 1.5 and the cube of 1.5") {
      VALIDATE_EQUALS(exahype2::dg::getMaxProductOfEntries<0>(Matrix, 4), 1.0);
      VALIDATE_EQUALS(exahype2::dg::getMaxProductOfEntries<1>(Matrix, 4), 1.5);
      VALIDATE_EQUALS(exahype2::dg::getMaxProductOfEntries<3>(Matrix, 4), 1.5 * 1.5 * 1.5);
    }
  }
}

UNIT_TEST("The operator along an axis sums the products of the source values and the operator entries") {
  GIVEN("Distinct values at two source nodes and distinct operator entries for four target nodes") {
    double values[NumberOfSourceNodes * NumberOfEntries];
    double operatorMatrix[NumberOfTargetNodes * NumberOfSourceNodes];
    fillOperands(values, operatorMatrix);

    WHEN("The operator overwrites a zero result with its product") {
      double result[NumberOfTargetNodes * NumberOfEntries] = {};
      exahype2::dg::applyOperatorAlongAxis<
        NumberOfEntries,
        NumberOfTargetNodes,
        NumberOfSourceNodes,
        NumberOfEntries,
        NumberOfSourceNodes,
        NumberOfEntries,
        true,
        double,
        double
      >(result, values, operatorMatrix, 1.0);

      THEN("Every target entry is the sum over the source nodes of the value times the operator entry") {
        for (int targetNode = 0; targetNode < NumberOfTargetNodes; targetNode++) {
          for (int entry = 0; entry < NumberOfEntries; entry++) {
            double expected = 0.0;
            for (int sourceNode = 0; sourceNode < NumberOfSourceNodes; sourceNode++) {
              expected += values[sourceNode * NumberOfEntries + entry]
                * operatorMatrix[targetNode * NumberOfSourceNodes + sourceNode];
            }
            VALIDATE_NUMERICAL_EQUALS(result[targetNode * NumberOfEntries + entry], expected);
          }
        }
      }
    }
  }
}

UNIT_TEST("The operator along an axis adds its product to the result or overwrites the result") {
  GIVEN("Distinct values and operator entries and two results of five plus the entry index") {
    double values[NumberOfSourceNodes * NumberOfEntries];
    double operatorMatrix[NumberOfTargetNodes * NumberOfSourceNodes];
    fillOperands(values, operatorMatrix);

    double accumulated[NumberOfTargetNodes * NumberOfEntries];
    double overwritten[NumberOfTargetNodes * NumberOfEntries];
    for (int entry = 0; entry < NumberOfTargetNodes * NumberOfEntries; entry++) {
      accumulated[entry] = 5.0 + entry;
      overwritten[entry] = 5.0 + entry;
    }

    WHEN("The operator adds its product to the first result and overwrites the second result") {
      exahype2::dg::applyOperatorAlongAxis<
        NumberOfEntries,
        NumberOfTargetNodes,
        NumberOfSourceNodes,
        NumberOfEntries,
        NumberOfSourceNodes,
        NumberOfEntries,
        false,
        double,
        double
      >(accumulated, values, operatorMatrix, 1.0);
      exahype2::dg::applyOperatorAlongAxis<
        NumberOfEntries,
        NumberOfTargetNodes,
        NumberOfSourceNodes,
        NumberOfEntries,
        NumberOfSourceNodes,
        NumberOfEntries,
        true,
        double,
        double
      >(overwritten, values, operatorMatrix, 1.0);

      THEN("The first result exceeds the second one by its former value") {
        for (int entry = 0; entry < NumberOfTargetNodes * NumberOfEntries; entry++) {
          VALIDATE_NUMERICAL_EQUALS(accumulated[entry], overwritten[entry] + 5.0 + entry);
        }
      }
    }
  }
}

UNIT_TEST("The scaling of the operator along an axis multiplies every product") {
  GIVEN("Distinct values and operator entries") {
    double values[NumberOfSourceNodes * NumberOfEntries];
    double operatorMatrix[NumberOfTargetNodes * NumberOfSourceNodes];
    fillOperands(values, operatorMatrix);

    WHEN("The operator overwrites two zero results with its product under the scalings one and minus three") {
      double unscaled[NumberOfTargetNodes * NumberOfEntries] = {};
      double scaled[NumberOfTargetNodes * NumberOfEntries]   = {};
      exahype2::dg::applyOperatorAlongAxis<
        NumberOfEntries,
        NumberOfTargetNodes,
        NumberOfSourceNodes,
        NumberOfEntries,
        NumberOfSourceNodes,
        NumberOfEntries,
        true,
        double,
        double
      >(unscaled, values, operatorMatrix, 1.0);
      exahype2::dg::applyOperatorAlongAxis<
        NumberOfEntries,
        NumberOfTargetNodes,
        NumberOfSourceNodes,
        NumberOfEntries,
        NumberOfSourceNodes,
        NumberOfEntries,
        true,
        double,
        double
      >(scaled, values, operatorMatrix, -3.0);

      THEN("Every scaled entry is minus three times its unscaled entry") {
        for (int entry = 0; entry < NumberOfTargetNodes * NumberOfEntries; entry++) {
          VALIDATE_NUMERICAL_EQUALS(scaled[entry], -3.0 * unscaled[entry]);
        }
      }
    }
  }
}

UNIT_TEST("The strides of the operator along an axis address the entries of every node and skip the padding") {
  GIVEN("Values, operator entries and a result with padding behind every node, the result filled with seven") {
    constexpr int ValueStride    = NumberOfEntries + 2;
    constexpr int OperatorStride = NumberOfSourceNodes + 1;
    constexpr int ResultStride   = NumberOfEntries + 3;

    double values[NumberOfSourceNodes * ValueStride]            = {};
    double operatorMatrix[NumberOfTargetNodes * OperatorStride] = {};
    for (int sourceNode = 0; sourceNode < NumberOfSourceNodes; sourceNode++) {
      for (int entry = 0; entry < NumberOfEntries; entry++) {
        values[sourceNode * ValueStride + entry] = 1.0 + 0.25 * (sourceNode * NumberOfEntries + entry);
      }
    }
    for (int targetNode = 0; targetNode < NumberOfTargetNodes; targetNode++) {
      for (int sourceNode = 0; sourceNode < NumberOfSourceNodes; sourceNode++) {
        operatorMatrix[targetNode * OperatorStride + sourceNode] =
          2.0 - 0.125 * (targetNode * NumberOfSourceNodes + sourceNode);
      }
    }

    double result[NumberOfTargetNodes * ResultStride];
    for (int entry = 0; entry < NumberOfTargetNodes * ResultStride; entry++) {
      result[entry] = 7.0;
    }

    WHEN("The operator overwrites the result with its product") {
      exahype2::dg::applyOperatorAlongAxis<
        NumberOfEntries,
        NumberOfTargetNodes,
        NumberOfSourceNodes,
        ValueStride,
        OperatorStride,
        ResultStride,
        true,
        double,
        double
      >(result, values, operatorMatrix, 1.0);

      THEN("Every target entry is the sum of its products and the padding between two result nodes keeps seven") {
        for (int targetNode = 0; targetNode < NumberOfTargetNodes; targetNode++) {
          for (int entry = 0; entry < NumberOfEntries; entry++) {
            double expected = 0.0;
            for (int sourceNode = 0; sourceNode < NumberOfSourceNodes; sourceNode++) {
              expected +=
                values[sourceNode * ValueStride + entry] * operatorMatrix[targetNode * OperatorStride + sourceNode];
            }
            VALIDATE_NUMERICAL_EQUALS(result[targetNode * ResultStride + entry], expected);
          }
          for (int entry = NumberOfEntries; entry < ResultStride; entry++) {
            VALIDATE_NUMERICAL_EQUALS(result[targetNode * ResultStride + entry], 7.0);
          }
        }
      }
    }
  }
}

UNIT_TEST("The operator along an axis rounds the product of doubles once into a float result") {
  GIVEN("A double value and operator entry whose product a float cannot represent and a float result of zero") {
    constexpr double        Operand           = 1.0 + 1.0 / 1048576.0;
    static constexpr double Values[1]         = {Operand};
    static constexpr double OperatorMatrix[1] = {Operand};
    float                   result[1]         = {0.0F};

    WHEN("The operator adds its product to the float result in double precision") {
      exahype2::dg::applyOperatorAlongAxis<1, 1, 1, 1, 1, 1, false, float, double>(result, Values, OperatorMatrix, 1.0);

      THEN("The result is the double product rounded to float") {
        constexpr auto Expected = static_cast<double>(static_cast<float>(Operand * Operand));
        VALIDATE_NUMERICAL_EQUALS(static_cast<double>(result[0]), Expected);
      }
    }
  }
}

UNIT_TEST("The half sum and the half difference of the weights of a mirror node pair recombine to both weights") {
  GIVEN("The derivative operator and its weights of the mirror node pairs") {
    const DerivativeOperator derivativeOperator;
    const auto               derivativeWeights =
      exahype2::dg::getDerivativeWeightsOfNodePairs<NodesPerAxis>(derivativeOperator.entries);

    THEN("The sum weight plus and minus the difference weight returns the operator entries of both nodes") {
      for (int row = 0; row < NodesPerAxis; row++) {
        for (int pair = 0; pair < NodesPerAxis / 2; pair++) {
          VALIDATE_NUMERICAL_EQUALS(
            derivativeWeights.sumWeights[row][pair] + derivativeWeights.differenceWeights[row][pair],
            derivativeOperator.entries[row * NodesPerAxis + pair],
            row,
            pair
          );
          VALIDATE_NUMERICAL_EQUALS(
            derivativeWeights.sumWeights[row][pair] - derivativeWeights.differenceWeights[row][pair],
            derivativeOperator.entries[row * NodesPerAxis + NodesPerAxis - 1 - pair],
            row,
            pair
          );
        }
      }
    }
  }
}

UNIT_TEST("The derivative of a constant line is zero bitwise") {
  GIVEN("The derivative operator, a line of constants without an exact binary representation and a result of sevens") {
    const DerivativeOperator derivativeOperator;

    double values[NodesPerAxis * NumberOfEntries];
    for (int node = 0; node < NodesPerAxis; node++) {
      for (int entry = 0; entry < NumberOfEntries; entry++) {
        values[node * NumberOfEntries + entry] = 1.0 / 3.0 + 0.1 * entry;
      }
    }

    double result[NodesPerAxis * NumberOfEntries];
    for (int entry = 0; entry < NodesPerAxis * NumberOfEntries; entry++) {
      result[entry] = 7.0;
    }

    WHEN("The derivative of the line under the scalings 3.7 and one over 0.3 overwrites the result") {
      exahype2::dg::differentiateAlongAxis<NumberOfEntries, NodesPerAxis, true, double, double>(
        result,
        NumberOfEntries,
        values,
        NumberOfEntries,
        exahype2::dg::getDerivativeWeightsOfNodePairs<NodesPerAxis>(derivativeOperator.entries),
        3.7,
        1.0 / 0.3
      );

      THEN("Every entry of the result is zero") {
        for (int entry = 0; entry < NodesPerAxis * NumberOfEntries; entry++) {
          VALIDATE_EQUALS(result[entry], 0.0, entry);
        }
      }
    }
  }
}

UNIT_TEST("The derivative along an axis acts on the differences from the centre node") {
  GIVEN("A falling line, its differences from its centre node and two results counting up from five") {
    const DerivativeOperator derivativeOperator;
    constexpr int            CentreNode = NodesPerAxis / 2;

    double values[NodesPerAxis * NumberOfEntries];
    for (int node = 0; node < NodesPerAxis; node++) {
      for (int entry = 0; entry < NumberOfEntries; entry++) {
        values[node * NumberOfEntries + entry] = 2.0 + entry - (1.5 + entry) * QuadraturePoints[node];
      }
    }
    double differences[NodesPerAxis * NumberOfEntries];
    for (int node = 0; node < NodesPerAxis; node++) {
      for (int entry = 0; entry < NumberOfEntries; entry++) {
        differences[node * NumberOfEntries + entry] =
          values[node * NumberOfEntries + entry] - values[CentreNode * NumberOfEntries + entry];
      }
    }

    double accumulated[NodesPerAxis * NumberOfEntries];
    double expected[NodesPerAxis * NumberOfEntries];
    for (int entry = 0; entry < NodesPerAxis * NumberOfEntries; entry++) {
      accumulated[entry] = 5.0 + entry;
      expected[entry]    = 5.0 + entry;
    }

    WHEN("The derivative of the line and the operator on the differences add to the results with the scaling 0.25") {
      exahype2::dg::differentiateAlongAxis<NumberOfEntries, NodesPerAxis, false, double, double>(
        accumulated,
        NumberOfEntries,
        values,
        NumberOfEntries,
        exahype2::dg::getDerivativeWeightsOfNodePairs<NodesPerAxis>(derivativeOperator.entries),
        0.25
      );
      exahype2::dg::applyOperatorAlongAxis<
        NumberOfEntries,
        NodesPerAxis,
        NodesPerAxis,
        NumberOfEntries,
        NodesPerAxis,
        NumberOfEntries,
        false,
        double,
        double
      >(expected, differences, derivativeOperator.entries, 0.25);

      THEN("Both results agree bitwise and change by the slope of the line times the scaling") {
        for (int node = 0; node < NodesPerAxis; node++) {
          for (int entry = 0; entry < NumberOfEntries; entry++) {
            VALIDATE_EQUALS(
              accumulated[node * NumberOfEntries + entry],
              expected[node * NumberOfEntries + entry],
              node,
              entry
            );
            VALIDATE_NUMERICAL_EQUALS(
              accumulated[node * NumberOfEntries + entry],
              5.0 + node * NumberOfEntries + entry - 0.25 * (1.5 + entry),
              node,
              entry
            );
          }
        }
      }
    }
  }
}

UNIT_TEST("A derivative that overwrites or accumulates into its own line returns the bits of one into another buffer") {
  GIVEN("The weights of the derivative operator and a line whose values are not dyadic") {
    const DerivativeOperator derivativeOperator;
    const auto               derivativeWeights =
      exahype2::dg::getDerivativeWeightsOfNodePairs<NodesPerAxis>(derivativeOperator.entries);
    double values[NodesPerAxis * NumberOfEntries];
    for (int node = 0; node < NodesPerAxis; node++) {
      for (int entry = 0; entry < NumberOfEntries; entry++) {
        values[node * NumberOfEntries + entry] = 1.0 / 7.0 * (1 + entry) + 0.3 * node * node - 0.1 * entry * node;
      }
    }

    WHEN("The derivative overwrites and accumulates into another buffer and into the line itself") {
      double overwritten[NodesPerAxis * NumberOfEntries] = {};
      double accumulated[NodesPerAxis * NumberOfEntries];
      double overwrittenInPlace[NodesPerAxis * NumberOfEntries];
      double accumulatedInPlace[NodesPerAxis * NumberOfEntries];
      std::copy(std::begin(values), std::end(values), std::begin(accumulated));
      std::copy(std::begin(values), std::end(values), std::begin(overwrittenInPlace));
      std::copy(std::begin(values), std::end(values), std::begin(accumulatedInPlace));
      exahype2::dg::differentiateAlongAxis<NumberOfEntries, NodesPerAxis, true, double, double>(
        overwritten,
        NumberOfEntries,
        values,
        NumberOfEntries,
        derivativeWeights,
        2.5
      );
      exahype2::dg::differentiateAlongAxis<NumberOfEntries, NodesPerAxis, false, double, double>(
        accumulated,
        NumberOfEntries,
        values,
        NumberOfEntries,
        derivativeWeights,
        2.5
      );
      exahype2::dg::differentiateAlongAxis<NumberOfEntries, NodesPerAxis, true, double, double>(
        overwrittenInPlace,
        NumberOfEntries,
        overwrittenInPlace,
        NumberOfEntries,
        derivativeWeights,
        2.5
      );
      exahype2::dg::differentiateAlongAxis<NumberOfEntries, NodesPerAxis, false, double, double>(
        accumulatedInPlace,
        NumberOfEntries,
        accumulatedInPlace,
        NumberOfEntries,
        derivativeWeights,
        2.5
      );

      THEN("The derivatives in place have the bits of the derivatives into another buffer") {
        for (int entry = 0; entry < NodesPerAxis * NumberOfEntries; entry++) {
          VALIDATE_EQUALS(overwrittenInPlace[entry], overwritten[entry], entry);
          VALIDATE_EQUALS(accumulatedInPlace[entry], accumulated[entry], entry);
        }
      }
    }
  }
}

UNIT_TEST("The derivative of a reflected line is the reflected derivative with the opposite sign change bitwise") {
  GIVEN("Derivative operators of two to five nodes that the reflection of their rows and columns negates") {
    static constexpr double TwoNodeOperator[4]   = {-1.1, 1.1, -1.1, 1.1};
    static constexpr double ThreeNodeOperator[9] = {-1.7, 2.3, -0.6, -0.45, 0.0, 0.45, 0.6, -2.3, 1.7};
    static constexpr double FourNodeOperator[16] =
      {-2.7, 3.9, -1.7, 0.5, -0.8, -0.3, 1.4, -0.3, 0.3, -1.4, 0.3, 0.8, -0.5, 1.7, -3.9, 2.7};
    static constexpr double FiveNodeOperator[25] = {-5.1, 6.9, -2.9, 1.3,  -0.2, -1.2, -0.6, 2.4, -0.8,
                                                    0.2,  0.4, -1.3, 0.0,  1.3,  -0.4, -0.2, 0.8, -2.4,
                                                    0.6,  1.2, 0.2,  -1.3, 2.9,  -6.9, 5.1};

    WHEN("Every operator differentiates a line and the line reflected with and without its sign swapped") {
      const int numberOfTwoNodeMismatches   = countReflectedDerivativeMismatches<2>(TwoNodeOperator);
      const int numberOfThreeNodeMismatches = countReflectedDerivativeMismatches<3>(ThreeNodeOperator);
      const int numberOfFourNodeMismatches  = countReflectedDerivativeMismatches<4>(FourNodeOperator);
      const int numberOfFiveNodeMismatches  = countReflectedDerivativeMismatches<5>(FiveNodeOperator);

      THEN("Every entry of every reflected derivative is the negated or kept entry of the derivative bitwise") {
        VALIDATE_EQUALS(numberOfTwoNodeMismatches, 0);
        VALIDATE_EQUALS(numberOfThreeNodeMismatches, 0);
        VALIDATE_EQUALS(numberOfFourNodeMismatches, 0);
        VALIDATE_EQUALS(numberOfFiveNodeMismatches, 0);
      }
    }
  }
}

UNIT_TEST("A dispatch differentiates lines of eight and sixteen nodes like the host") {
  GIVEN("Sixty-four lines of eight nodes and sixty-four lines of sixteen nodes") {
    WHEN("A dispatch and the host differentiate every line") {
      const auto [eightNodeDispatch, eightNodeHost]     = getDerivativesOfDispatchAndHost<8>();
      const auto [sixteenNodeDispatch, sixteenNodeHost] = getDerivativesOfDispatchAndHost<16>();

      THEN("The derivatives of the dispatch equal the derivatives of the host") {
        VALIDATE_NUMERICAL_BUFFERS_EQUALS(eightNodeDispatch, eightNodeHost);
        VALIDATE_NUMERICAL_BUFFERS_EQUALS(sixteenNodeDispatch, sixteenNodeHost);
      }
    }
  }
}

UNIT_TEST("The nodal gradients of a linear state are its physical slopes") {
  GIVEN("A cell whose size differs per axis and a state whose values grow with their own slope along every axis") {
    const DerivativeOperator derivativeOperator;
    const auto               cellSize = getCellSize();

    double cellState[NodesPerCell * NumberOfData];
    for (int cellNode = 0; cellNode < NodesPerCell; cellNode++) {
      const auto nodeIndex = peano4::dDelinearised(cellNode, NodesPerAxis);
      for (int value = 0; value < NumberOfData; value++) {
        double entry = 1.0 + value;
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          entry += (2.0 + value + axis) * QuadraturePoints[nodeIndex(axis)];
        }
        cellState[cellNode * NumberOfData + value] = entry;
      }
    }

    WHEN("The test computes the nodal gradients") {
      double gradients[DIMENSIONS * GradientValuesPerAxis];
      exahype2::dg::computeNodalGradients<NodesPerAxis, NumberOfData, double, double>(
        gradients,
        cellState,
        derivativeOperator.entries,
        cellSize
      );

      THEN("Every gradient is the slope over the reference interval divided by the cell size along its axis") {
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          for (int cellNode = 0; cellNode < NodesPerCell; cellNode++) {
            for (int value = 0; value < NumberOfData; value++) {
              const double expected = (2.0 + value + axis) / cellSize(axis);
              VALIDATE_NUMERICAL_EQUALS(
                gradients[axis * GradientValuesPerAxis + cellNode * NumberOfData + value],
                expected,
                axis,
                cellNode,
                value
              );
            }
          }
        }
      }
    }
  }
}

UNIT_TEST("Each block of the nodal gradients stores the derivative along its own axis") {
  GIVEN("A cell whose size differs per axis and, per axis, a state that is quadratic along that axis alone") {
    const DerivativeOperator derivativeOperator;
    const auto               cellSize = getCellSize();

    double cellStates[DIMENSIONS][NodesPerCell * NumberOfData];
    for (int varyingAxis = 0; varyingAxis < DIMENSIONS; varyingAxis++) {
      for (int cellNode = 0; cellNode < NodesPerCell; cellNode++) {
        const double reference = QuadraturePoints[peano4::dDelinearised(cellNode, NodesPerAxis)(varyingAxis)];
        for (int value = 0; value < NumberOfData; value++) {
          cellStates[varyingAxis][cellNode * NumberOfData + value] = 3.0 * reference * reference;
        }
      }
    }

    WHEN("The test computes the nodal gradients of every state") {
      double gradients[DIMENSIONS][DIMENSIONS * GradientValuesPerAxis];
      for (int varyingAxis = 0; varyingAxis < DIMENSIONS; varyingAxis++) {
        exahype2::dg::computeNodalGradients<NodesPerAxis, NumberOfData, double, double>(
          gradients[varyingAxis],
          cellStates[varyingAxis],
          derivativeOperator.entries,
          cellSize
        );
      }

      THEN("The block of the varying axis contains the derivative over the cell size and every other block zero") {
        for (int varyingAxis = 0; varyingAxis < DIMENSIONS; varyingAxis++) {
          for (int axis = 0; axis < DIMENSIONS; axis++) {
            for (int cellNode = 0; cellNode < NodesPerCell; cellNode++) {
              const double reference = QuadraturePoints[peano4::dDelinearised(cellNode, NodesPerAxis)(varyingAxis)];
              const double expected  = axis == varyingAxis ? 6.0 * reference / cellSize(axis) : 0.0;
              for (int value = 0; value < NumberOfData; value++) {
                VALIDATE_NUMERICAL_EQUALS(
                  gradients[varyingAxis][axis * GradientValuesPerAxis + cellNode * NumberOfData + value],
                  expected,
                  varyingAxis,
                  axis,
                  cellNode
                );
              }
            }
          }
        }
      }
    }
  }
}

UNIT_TEST("The gradient of a state in float storage evaluates in double precision") {
  GIVEN("A cell whose size differs per axis and a float state that grows with the slope two along the first axis") {
    const DerivativeOperator derivativeOperator;
    const auto               cellSize = getCellSize();

    float cellState[NodesPerCell * NumberOfData];
    for (int cellNode = 0; cellNode < NodesPerCell; cellNode++) {
      const double reference = QuadraturePoints[peano4::dDelinearised(cellNode, NodesPerAxis)(0)];
      for (int value = 0; value < NumberOfData; value++) {
        cellState[cellNode * NumberOfData + value] = static_cast<float>(0.5 + 2.0 * reference);
      }
    }

    WHEN("The test computes the nodal gradients of the float state in double precision") {
      double gradients[DIMENSIONS * GradientValuesPerAxis];
      exahype2::dg::computeNodalGradients<NodesPerAxis, NumberOfData, float, double>(
        gradients,
        cellState,
        derivativeOperator.entries,
        cellSize
      );

      THEN("The first block contains the double-precision derivative of the float state and every other block zero") {
        for (int cellNode = 0; cellNode < NodesPerCell; cellNode++) {
          tarch::la::Vector<DIMENSIONS, int> nodeIndex = peano4::dDelinearised(cellNode, NodesPerAxis);
          const int                          lineNode  = nodeIndex(0);
          for (int value = 0; value < NumberOfData; value++) {
            double derivative = 0.0;
            for (int node = 0; node < NodesPerAxis; node++) {
              nodeIndex(0)       = node;
              const double state = cellState[peano4::dLinearised(nodeIndex, NodesPerAxis) * NumberOfData + value];
              derivative += derivativeOperator.entries[lineNode * NodesPerAxis + node] * state / cellSize(0);
            }
            for (int axis = 0; axis < DIMENSIONS; axis++) {
              const double gradient = gradients[axis * GradientValuesPerAxis + cellNode * NumberOfData + value];
              const double expected = axis == 0 ? derivative : 0.0;
              VALIDATE_NUMERICAL_EQUALS(gradient, expected, axis, cellNode);
            }
          }
        }
      }
    }
  }
}

UNIT_TEST("The nodal gradients of a constant state are zero bitwise") {
  GIVEN("A cell whose size differs per axis and a constant state without an exact binary representation") {
    const DerivativeOperator derivativeOperator;
    const auto               cellSize = getCellSize();

    double cellState[NodesPerCell * NumberOfData];
    for (int cellNode = 0; cellNode < NodesPerCell; cellNode++) {
      for (int value = 0; value < NumberOfData; value++) {
        cellState[cellNode * NumberOfData + value] = 1.0 / 3.0 + 0.1 * value;
      }
    }

    WHEN("The test computes the nodal gradients") {
      double gradients[DIMENSIONS * GradientValuesPerAxis];
      exahype2::dg::computeNodalGradients<NodesPerAxis, NumberOfData, double, double>(
        gradients,
        cellState,
        derivativeOperator.entries,
        cellSize
      );

      THEN("Every gradient is zero") {
        for (int entry = 0; entry < DIMENSIONS * GradientValuesPerAxis; entry++) {
          VALIDATE_EQUALS(gradients[entry], 0.0, entry);
        }
      }
    }
  }
}

UNIT_TEST("A flux that is linear along its own axis differentiates to its constant physical slope") {
  GIVEN("The inverse size of a cell and a padded flux whose unknowns grow along the axis of their block") {
    const DerivativeOperator derivativeOperator;
    const auto               cellSize = getCellSize();

    tarch::la::Vector<DIMENSIONS, double> inverseCellSize;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      inverseCellSize(axis) = 1.0 / cellSize(axis);
    }

    double flux[DIMENSIONS * FluxValuesPerAxis] = {};
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      for (int cellNode = 0; cellNode < NodesPerCell; cellNode++) {
        const double reference = QuadraturePoints[peano4::dDelinearised(cellNode, NodesPerAxis)(axis)];
        for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
          flux[axis * FluxValuesPerAxis + cellNode * PaddedCell::PaddedNumberOfUnknowns + unknown] =
            1.0 + unknown + 3.0 * (1.0 + axis) * reference;
        }
      }
    }

    WHEN("The test differentiates the flux in place") {
      exahype2::dg::differentiateFluxInPlace<Order2Layout>(flux, derivativeOperator.entries, inverseCellSize);

      THEN("Every unknown equals its slope times the inverse cell size and every padding entry equals zero") {
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          for (int cellNode = 0; cellNode < NodesPerCell; cellNode++) {
            const int base = axis * FluxValuesPerAxis + cellNode * PaddedCell::PaddedNumberOfUnknowns;
            for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
              VALIDATE_NUMERICAL_EQUALS(
                flux[base + unknown],
                3.0 * (1.0 + axis) * inverseCellSize(axis),
                axis,
                cellNode,
                unknown
              );
            }
            for (int unknown = NumberOfUnknowns; unknown < PaddedCell::PaddedNumberOfUnknowns; unknown++) {
              VALIDATE_NUMERICAL_EQUALS(flux[base + unknown], 0.0, axis, cellNode, unknown);
            }
          }
        }
      }
    }
  }
}

UNIT_TEST("A flux that is constant along every axis differentiates to zeros bitwise") {
  GIVEN("The inverse size of a cell and a padded flux of constants without an exact binary representation") {
    const DerivativeOperator derivativeOperator;
    const auto               cellSize = getCellSize();

    tarch::la::Vector<DIMENSIONS, double> inverseCellSize;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      inverseCellSize(axis) = 1.0 / cellSize(axis);
    }

    double flux[DIMENSIONS * FluxValuesPerAxis] = {};
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      for (int cellNode = 0; cellNode < NodesPerCell; cellNode++) {
        for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
          flux[axis * FluxValuesPerAxis + cellNode * PaddedCell::PaddedNumberOfUnknowns + unknown] =
            1.0 / 3.0 + 0.1 * unknown;
        }
      }
    }

    WHEN("The test differentiates the flux in place") {
      exahype2::dg::differentiateFluxInPlace<Order2Layout>(flux, derivativeOperator.entries, inverseCellSize);

      THEN("Every entry of the flux is zero") {
        for (int entry = 0; entry < DIMENSIONS * FluxValuesPerAxis; entry++) {
          VALIDATE_EQUALS(flux[entry], 0.0, entry);
        }
      }
    }
  }
}

UNIT_TEST("Two calls over alternate lines differentiate the flux bitwise like one call over all lines") {
  GIVEN("The inverse size of a cell and two copies of a padded flux that varies per axis, node and unknown") {
    const DerivativeOperator derivativeOperator;
    const auto               cellSize = getCellSize();

    tarch::la::Vector<DIMENSIONS, double> inverseCellSize;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      inverseCellSize(axis) = 1.0 / cellSize(axis);
    }

    double wholeFlux[DIMENSIONS * FluxValuesPerAxis] = {};
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      for (int cellNode = 0; cellNode < NodesPerCell; cellNode++) {
        for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
          wholeFlux[axis * FluxValuesPerAxis + cellNode * PaddedCell::PaddedNumberOfUnknowns + unknown] =
            1.0 / 7.0 * (1 + axis) + 0.3 * cellNode * cellNode - 0.1 * unknown;
        }
      }
    }
    double alternateFlux[DIMENSIONS * FluxValuesPerAxis];
    std::copy(std::begin(wholeFlux), std::end(wholeFlux), std::begin(alternateFlux));

    WHEN("One call differentiates the first copy and two calls over alternate lines differentiate the second") {
      exahype2::dg::differentiateFluxInPlace<Order2Layout>(wholeFlux, derivativeOperator.entries, inverseCellSize);
      for (int firstItem = 0; firstItem < 2; firstItem++) {
        exahype2::dg::differentiateFluxInPlace<Order2Layout>(
          alternateFlux,
          derivativeOperator.entries,
          inverseCellSize,
          firstItem,
          2
        );
      }

      THEN("Both copies store the same bits") {
        for (int entry = 0; entry < DIMENSIONS * FluxValuesPerAxis; entry++) {
          VALIDATE_EQUALS(alternateFlux[entry], wholeFlux[entry], entry);
        }
      }
    }
  }
}

UNIT_TEST(
  "The extrapolation with a padded node stride reads the entries of every node and skips the lanes behind them"
) {
  GIVEN("A field with 1000 in the lanes behind the entries of every node, averaging coefficients and faces of nines") {
    double field[NodesPerCell * NodeStride];
    for (int cellNode = 0; cellNode < NodesPerCell; cellNode++) {
      for (int lane = 0; lane < NodeStride; lane++) {
        field[cellNode * NodeStride + lane] = (lane < NumberOfData) ? (1.0 + cellNode + 0.25 * lane) : 1000.0;
      }
    }

    double coefficients[NodesPerAxis];
    for (int node = 0; node < NodesPerAxis; node++) {
      coefficients[node] = 1.0 / NodesPerAxis;
    }

    double lowerFaces[DIMENSIONS][NodesPerFace * NumberOfData];
    double upperFaces[DIMENSIONS][NodesPerFace * NumberOfData];
    for (int normal = 0; normal < DIMENSIONS; normal++) {
      for (int entry = 0; entry < NodesPerFace * NumberOfData; entry++) {
        lowerFaces[normal][entry] = 9.0;
        upperFaces[normal][entry] = 9.0;
      }
    }

    WHEN("The test extrapolates the field to the face pair of every normal") {
      for (int normal = 0; normal < DIMENSIONS; normal++) {
        exahype2::dg::extrapolateNodalFieldToFacePair<NodesPerAxis, NumberOfData, NodeStride, double, double, double>(
          lowerFaces[normal],
          upperFaces[normal],
          field,
          coefficients,
          coefficients,
          normal
        );
      }

      THEN("Both faces contain the average of the entries along the line of every face node") {
        for (int normal = 0; normal < DIMENSIONS; normal++) {
          for (int faceNode = 0; faceNode < NodesPerFace; faceNode++) {
            for (int entry = 0; entry < NumberOfData; entry++) {
              double expected = 0.0;
              for (int lineNode = 0; lineNode < NodesPerAxis; lineNode++) {
                const int cellNode = getCellNodeInAxisOrder(normal, faceNode, lineNode);
                expected += field[cellNode * NodeStride + entry] / NodesPerAxis;
              }
              VALIDATE_NUMERICAL_EQUALS(
                lowerFaces[normal][faceNode * NumberOfData + entry],
                expected,
                normal,
                faceNode,
                entry
              );
              VALIDATE_NUMERICAL_EQUALS(
                upperFaces[normal][faceNode * NumberOfData + entry],
                expected,
                normal,
                faceNode,
                entry
              );
            }
          }
        }
      }
    }
  }
}

UNIT_TEST("The lower and the upper face use their own coefficients") {
  GIVEN("A field that grows with the entry index and the values of the basis functions at both ends of the interval") {
    double field[NodesPerCell * NumberOfData];
    for (int entry = 0; entry < NodesPerCell * NumberOfData; entry++) {
      field[entry] = 1.0 + 0.5 * entry;
    }

    const EndCoefficients coefficients;
    const double* const   leftCoefficients  = coefficients.left;
    const double* const   rightCoefficients = coefficients.right;

    WHEN("The test extrapolates the field to the face pair of every normal") {
      double lowerFaces[DIMENSIONS][NodesPerFace * NumberOfData] = {};
      double upperFaces[DIMENSIONS][NodesPerFace * NumberOfData] = {};
      for (int normal = 0; normal < DIMENSIONS; normal++) {
        exahype2::dg::extrapolateNodalFieldToFacePair<NodesPerAxis, NumberOfData, NumberOfData, double, double, double>(
          lowerFaces[normal],
          upperFaces[normal],
          field,
          leftCoefficients,
          rightCoefficients,
          normal
        );
      }

      THEN("The lower face stores the sum with the left coefficients and the upper face the sum with the right ones") {
        for (int normal = 0; normal < DIMENSIONS; normal++) {
          for (int faceNode = 0; faceNode < NodesPerFace; faceNode++) {
            for (int entry = 0; entry < NumberOfData; entry++) {
              double expectedLower = 0.0;
              double expectedUpper = 0.0;
              for (int lineNode = 0; lineNode < NodesPerAxis; lineNode++) {
                const int    cellNode = getCellNodeInAxisOrder(normal, faceNode, lineNode);
                const double value    = field[cellNode * NumberOfData + entry];
                expectedLower += value * leftCoefficients[lineNode];
                expectedUpper += value * rightCoefficients[lineNode];
              }
              VALIDATE_NUMERICAL_EQUALS(
                lowerFaces[normal][faceNode * NumberOfData + entry],
                expectedLower,
                normal,
                faceNode,
                entry
              );
              VALIDATE_NUMERICAL_EQUALS(
                upperFaces[normal][faceNode * NumberOfData + entry],
                expectedUpper,
                normal,
                faceNode,
                entry
              );
            }
          }
        }
      }
    }
  }
}

UNIT_TEST("The faces of a reflected field are the swapped faces of the field with the same sign change bitwise") {
  GIVEN("Coefficients of two to five nodes whose right ones are the reflected left ones and sum to one") {
    static constexpr double TwoNodeLeft[2]    = {0.7, 0.3};
    static constexpr double TwoNodeRight[2]   = {0.3, 0.7};
    static constexpr double ThreeNodeLeft[3]  = {0.77, 0.46, -0.23};
    static constexpr double ThreeNodeRight[3] = {-0.23, 0.46, 0.77};
    static constexpr double FourNodeLeft[4]   = {1.1, -0.3, 0.27, -0.07};
    static constexpr double FourNodeRight[4]  = {-0.07, 0.27, -0.3, 1.1};
    static constexpr double FiveNodeLeft[5]   = {1.3, -0.6, 0.45, -0.2, 0.05};
    static constexpr double FiveNodeRight[5]  = {0.05, -0.2, 0.45, -0.6, 1.3};

    WHEN("Every pair of coefficients extrapolates a field and the field reflected with and without its sign swapped") {
      const int numberOfTwoNodeMismatches   = countReflectedFaceMismatches<2>(TwoNodeLeft, TwoNodeRight);
      const int numberOfThreeNodeMismatches = countReflectedFaceMismatches<3>(ThreeNodeLeft, ThreeNodeRight);
      const int numberOfFourNodeMismatches  = countReflectedFaceMismatches<4>(FourNodeLeft, FourNodeRight);
      const int numberOfFiveNodeMismatches  = countReflectedFaceMismatches<5>(FiveNodeLeft, FiveNodeRight);

      THEN("The lower face of every reflected field is the upper face of the field and the other way round") {
        VALIDATE_EQUALS(numberOfTwoNodeMismatches, 0);
        VALIDATE_EQUALS(numberOfThreeNodeMismatches, 0);
        VALIDATE_EQUALS(numberOfFourNodeMismatches, 0);
        VALIDATE_EQUALS(numberOfFiveNodeMismatches, 0);
      }
    }
  }
}

UNIT_TEST("The face nodes run with the lowest tangential axis fastest") {
  GIVEN("A field with its own value at every cell node and unit coefficient vectors, the right one mirrored") {
    double field[NodesPerCell * NumberOfData];
    for (int cellNode = 0; cellNode < NodesPerCell; cellNode++) {
      for (int entry = 0; entry < NumberOfData; entry++) {
        field[cellNode * NumberOfData + entry] = 1.0 + cellNode + 0.125 * entry;
      }
    }

    double leftCoefficients[NodesPerAxis][NodesPerAxis]  = {};
    double rightCoefficients[NodesPerAxis][NodesPerAxis] = {};
    for (int markedNode = 0; markedNode < NodesPerAxis; markedNode++) {
      leftCoefficients[markedNode][markedNode]                     = 1.0;
      rightCoefficients[markedNode][NodesPerAxis - 1 - markedNode] = 1.0;
    }

    WHEN("The test extrapolates the field to both faces per normal with the coefficients of every marked node") {
      double lowerFaces[DIMENSIONS][NodesPerAxis][NodesPerFace * NumberOfData] = {};
      double upperFaces[DIMENSIONS][NodesPerAxis][NodesPerFace * NumberOfData] = {};
      for (int normal = 0; normal < DIMENSIONS; normal++) {
        for (int markedNode = 0; markedNode < NodesPerAxis; markedNode++) {
          exahype2::dg::extrapolateNodalFieldToFacePair<
            NodesPerAxis,
            NumberOfData,
            NumberOfData,
            double,
            double,
            double
          >(lowerFaces[normal][markedNode],
            upperFaces[normal][markedNode],
            field,
            leftCoefficients[markedNode],
            rightCoefficients[markedNode],
            normal);
        }
      }

      THEN("Every face node equals the value of the cell node at the marked position of its line") {
        for (int normal = 0; normal < DIMENSIONS; normal++) {
          for (int markedNode = 0; markedNode < NodesPerAxis; markedNode++) {
            for (int faceNode = 0; faceNode < NodesPerFace; faceNode++) {
              const int lowerCellNode = getCellNodeInAxisOrder(normal, faceNode, markedNode);
              const int upperCellNode = getCellNodeInAxisOrder(normal, faceNode, NodesPerAxis - 1 - markedNode);
              for (int entry = 0; entry < NumberOfData; entry++) {
                VALIDATE_NUMERICAL_EQUALS(
                  lowerFaces[normal][markedNode][faceNode * NumberOfData + entry],
                  field[lowerCellNode * NumberOfData + entry],
                  normal,
                  markedNode,
                  faceNode
                );
                VALIDATE_NUMERICAL_EQUALS(
                  upperFaces[normal][markedNode][faceNode * NumberOfData + entry],
                  field[upperCellNode * NumberOfData + entry],
                  normal,
                  markedNode,
                  faceNode
                );
              }
            }
          }
        }
      }
    }
  }
}

UNIT_TEST("The extrapolation of a float field accumulates the faces in double precision") {
  GIVEN("Per normal, a float field with 1024 at the first node of every line and 1/16384 at the other nodes") {
    // Picks half the small value as half the distance between half the large value and its float neighbour, so a sum in
    // float drops it and a sum in double keeps it.
    constexpr double LargeValue = 1024.0;
    constexpr double SmallValue = 0.00006103515625;

    float fields[DIMENSIONS][NodesPerCell * NumberOfData];
    for (int normal = 0; normal < DIMENSIONS; normal++) {
      for (int faceNode = 0; faceNode < NodesPerFace; faceNode++) {
        for (int lineNode = 0; lineNode < NodesPerAxis; lineNode++) {
          const int  cellNode = getCellNodeInAxisOrder(normal, faceNode, lineNode);
          const auto value    = static_cast<float>((lineNode == 0) ? LargeValue : SmallValue);
          for (int entry = 0; entry < NumberOfData; entry++) {
            fields[normal][cellNode * NumberOfData + entry] = value;
          }
        }
      }
    }

    WHEN("The test extrapolates every field with the weight one half on the first node and on one other node") {
      static constexpr double LeftCoefficients[NodesPerAxis]                      = {0.5, 0.5, 0.0};
      static constexpr double RightCoefficients[NodesPerAxis]                     = {0.5, 0.0, 0.5};
      double                  lowerFaces[DIMENSIONS][NodesPerFace * NumberOfData] = {};
      double                  upperFaces[DIMENSIONS][NodesPerFace * NumberOfData] = {};
      for (int normal = 0; normal < DIMENSIONS; normal++) {
        exahype2::dg::extrapolateNodalFieldToFacePair<NodesPerAxis, NumberOfData, NumberOfData, float, double, double>(
          lowerFaces[normal],
          upperFaces[normal],
          fields[normal],
          LeftCoefficients,
          RightCoefficients,
          normal
        );
      }

      THEN("Every face node equals half the large value plus half the small value") {
        constexpr double Expected = 0.5 * LargeValue + 0.5 * SmallValue;
        for (int normal = 0; normal < DIMENSIONS; normal++) {
          for (int entry = 0; entry < NodesPerFace * NumberOfData; entry++) {
            VALIDATE_EQUALS(lowerFaces[normal][entry], Expected, normal, entry);
            VALIDATE_EQUALS(upperFaces[normal][entry], Expected, normal, entry);
          }
        }
      }
    }
  }
}

UNIT_TEST("Threads that divide the items of the face extrapolation write the faces of the paired extrapolation") {
  GIVEN("A field per normal that rises with its entry index and the values of the basis at both ends") {
    constexpr int NumberOfThreads   = 3;
    constexpr int NormalStride      = NodesPerCell * NumberOfData;
    constexpr int ValuesPerHalfFace = NodesPerFace * NumberOfData;
    double        field[DIMENSIONS * NormalStride];
    for (int entry = 0; entry < DIMENSIONS * NormalStride; entry++) {
      field[entry] = 1.0 + 0.5 * entry + 0.01 * entry * entry;
    }
    const EndCoefficients coefficients;

    WHEN("The paired extrapolation writes both faces of every normal and three threads write every face") {
      double pairedFaces[peano4::FacesPerCell][ValuesPerHalfFace] = {};
      for (int normal = 0; normal < DIMENSIONS; normal++) {
        exahype2::dg::extrapolateNodalFieldToFacePair<NodesPerAxis, NumberOfData, NumberOfData, double, double, double>(
          pairedFaces[normal],
          pairedFaces[normal + DIMENSIONS],
          field + normal * NormalStride,
          coefficients.left,
          coefficients.right,
          normal
        );
      }
      double  faceValues[peano4::FacesPerCell][ValuesPerHalfFace] = {};
      double* faceHalves[peano4::FacesPerCell];
      for (int faceNumber = 0; faceNumber < peano4::FacesPerCell; faceNumber++) {
        faceHalves[faceNumber] = faceValues[faceNumber];
      }
      for (int thread = 0; thread < NumberOfThreads; thread++) {
        exahype2::dg::extrapolateNodalFieldToFaces<
          NodesPerAxis,
          NumberOfData,
          NumberOfData,
          NormalStride,
          double,
          double,
          double
        >(faceHalves, field, coefficients.left, coefficients.right, thread, NumberOfThreads);
      }

      THEN("The threads write the bits of the paired extrapolation into every face") {
        for (int faceNumber = 0; faceNumber < peano4::FacesPerCell; faceNumber++) {
          for (int entry = 0; entry < ValuesPerHalfFace; entry++) {
            VALIDATE_EQUALS(faceValues[faceNumber][entry], pairedFaces[faceNumber][entry], faceNumber, entry);
          }
        }
      }
    }
  }
}

UNIT_TEST("Line i of an axis runs through face node i of the faces normal to the axis") {
  GIVEN("The nodes of every line of every axis in the order of the axis") {
    THEN("The first node of every line plus the stride of its axis runs through the cell nodes of that line") {
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        for (int line = 0; line < NodesPerFace; line++) {
          for (int lineNode = 0; lineNode < NodesPerAxis; lineNode++) {
            VALIDATE_EQUALS(
              exahype2::dg::getFirstNodeOfLine(NodesPerAxis, axis, line)
                + lineNode * exahype2::dg::getNodeStrideOfAxis(NodesPerAxis, axis),
              getCellNodeInAxisOrder(axis, line, lineNode),
              axis,
              line,
              lineNode
            );
          }
        }
      }
    }
  }
}

UNIT_TEST("The tensor-product projection with the identity leaves 1D data unchanged") {
  GIVEN("The identity of two nodes and a 1D field of two values at each of two nodes") {
    constexpr int                          DOFsPerAxis = 2;
    static constexpr std::array<double, 4> Identity{1.0, 0.0, 0.0, 1.0};
    static constexpr std::array<double, 4> Input{1.0, 2.0, 3.0, 4.0};

    WHEN("The test projects the field with the identity") {
      std::array<double, 4> output{};
      exahype2::dg::projectTensorProduct<1, DOFsPerAxis, DOFsPerAxis, 2, ProjectionRule::PairedProducts>(
        Input.data(),
        output.data(),
        Identity.data()
      );

      THEN("Every output entry equals its input entry") {
        for (std::size_t index = 0; index < Input.size(); index++) {
          VALIDATE_NUMERICAL_EQUALS(output[index], Input[index]);
        }
      }
    }
  }
}

UNIT_TEST("The tensor-product projection with the identity leaves 2D data unchanged") {
  GIVEN("The identity of two nodes and a 2D field of one value at each of four nodes") {
    constexpr int                          DOFsPerAxis = 2;
    static constexpr std::array<double, 4> Identity{1.0, 0.0, 0.0, 1.0};
    static constexpr std::array<double, 4> Input{1.0, 2.0, 3.0, 4.0};

    WHEN("The test projects the field with the identity") {
      std::array<double, 4> output{};
      exahype2::dg::projectTensorProduct<2, DOFsPerAxis, DOFsPerAxis, 1, ProjectionRule::PairedProducts>(
        Input.data(),
        output.data(),
        Identity.data()
      );

      THEN("Every output entry equals its input entry") {
        for (std::size_t index = 0; index < Input.size(); index++) {
          VALIDATE_NUMERICAL_EQUALS(output[index], Input[index]);
        }
      }
    }
  }
}

UNIT_TEST("The tensor-product projection with the identity leaves 3D data unchanged") {
  GIVEN("The identity of two nodes and a 3D field of one value at each of eight nodes") {
    constexpr int                          DOFsPerAxis = 2;
    static constexpr std::array<double, 4> Identity{1.0, 0.0, 0.0, 1.0};
    static constexpr std::array<double, 8> Input{1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0};

    WHEN("The test projects the field with the identity") {
      std::array<double, 8> output{};
      exahype2::dg::projectTensorProduct<3, DOFsPerAxis, DOFsPerAxis, 1, ProjectionRule::PairedProducts>(
        Input.data(),
        output.data(),
        Identity.data()
      );

      THEN("Every output entry equals its input entry") {
        for (std::size_t index = 0; index < Input.size(); index++) {
          VALIDATE_NUMERICAL_EQUALS(output[index], Input[index]);
        }
      }
    }
  }
}

UNIT_TEST("The tensor-product projection with a matrix whose columns sum to one preserves a constant field") {
  GIVEN("A matrix of two nodes whose columns sum to one and a 2D field of seven at every node") {
    constexpr int                          DOFsPerAxis = 2;
    constexpr double                       Constant    = 7.0;
    static constexpr std::array<double, 4> ColumnStochasticMatrix{0.25, 0.75, 0.75, 0.25};
    static constexpr std::array<double, 4> Input{Constant, Constant, Constant, Constant};

    WHEN("The paired products and the butterfly project the field with the matrix") {
      std::array<double, 4> pairedOutput{};
      std::array<double, 4> butterflyOutput{};
      exahype2::dg::projectTensorProduct<2, DOFsPerAxis, DOFsPerAxis, 1, ProjectionRule::PairedProducts>(
        Input.data(),
        pairedOutput.data(),
        ColumnStochasticMatrix.data()
      );
      exahype2::dg::projectTensorProduct<2, DOFsPerAxis, DOFsPerAxis, 1, ProjectionRule::Butterfly>(
        Input.data(),
        butterflyOutput.data(),
        ColumnStochasticMatrix.data()
      );

      THEN("Every output entry of both rules is seven") {
        for (std::size_t index = 0; index < Input.size(); index++) {
          VALIDATE_NUMERICAL_EQUALS(pairedOutput[index], Constant, index);
          VALIDATE_NUMERICAL_EQUALS(butterflyOutput[index], Constant, index);
        }
      }
    }
  }
}

UNIT_TEST("The projection of a field with two swapped axes is the projection with these axes swapped bitwise") {
  GIVEN("A mirror-symmetric projection from three onto four nodes per axis and fields that are not dyadic") {
    WHEN("Both projection rules project every field in 2D and 3D and the field with every pair of axes swapped") {
      const int numberOfPairedMismatchesIn2D    = countSwappedProjectionMismatches<2, ProjectionRule::PairedProducts>();
      const int numberOfPairedMismatchesIn3D    = countSwappedProjectionMismatches<3, ProjectionRule::PairedProducts>();
      const int numberOfButterflyMismatchesIn2D = countSwappedProjectionMismatches<2, ProjectionRule::Butterfly>();
      const int numberOfButterflyMismatchesIn3D = countSwappedProjectionMismatches<3, ProjectionRule::Butterfly>();

      THEN("Every value of the swapped projection has the bits of its value of the projection") {
        VALIDATE_EQUALS(numberOfPairedMismatchesIn2D, 0);
        VALIDATE_EQUALS(numberOfPairedMismatchesIn3D, 0);
        VALIDATE_EQUALS(numberOfButterflyMismatchesIn2D, 0);
        VALIDATE_EQUALS(numberOfButterflyMismatchesIn3D, 0);
      }
    }
  }
}

UNIT_TEST("The projection of a reflected field with a negated second value is the reflected, negated projection") {
  GIVEN("A mirror-symmetric projection from three onto four nodes per axis and fields that are not dyadic") {
    WHEN("Both projection rules project every field in 2D and 3D and the field reflected along every axis") {
      const int numberOfPairedMismatchesIn2D = countReflectedProjectionMismatches<2, ProjectionRule::PairedProducts>();
      const int numberOfPairedMismatchesIn3D = countReflectedProjectionMismatches<3, ProjectionRule::PairedProducts>();
      const int numberOfButterflyMismatchesIn2D = countReflectedProjectionMismatches<2, ProjectionRule::Butterfly>();
      const int numberOfButterflyMismatchesIn3D = countReflectedProjectionMismatches<3, ProjectionRule::Butterfly>();

      THEN("Every value of the reflected projection has the bits of its value of the projection, the second negated") {
        VALIDATE_EQUALS(numberOfPairedMismatchesIn2D, 0);
        VALIDATE_EQUALS(numberOfPairedMismatchesIn3D, 0);
        VALIDATE_EQUALS(numberOfButterflyMismatchesIn2D, 0);
        VALIDATE_EQUALS(numberOfButterflyMismatchesIn3D, 0);
      }
    }
  }
}

UNIT_TEST("Both projection rules return the same projection up to rounding in 2D and 3D") {
  GIVEN("A mirror-symmetric projection from three onto four nodes per axis and fields that are not dyadic") {
    const std::vector<double> inputIn2D = getProjectionInput<2>();
    const std::vector<double> inputIn3D = getProjectionInput<3>();

    WHEN("The paired products and the butterfly project both fields") {
      const std::vector<double> pairedIn2D    = project<2, ProjectionRule::PairedProducts>(inputIn2D);
      const std::vector<double> butterflyIn2D = project<2, ProjectionRule::Butterfly>(inputIn2D);
      const std::vector<double> pairedIn3D    = project<3, ProjectionRule::PairedProducts>(inputIn3D);
      const std::vector<double> butterflyIn3D = project<3, ProjectionRule::Butterfly>(inputIn3D);

      THEN("The butterfly returns the paired products within rounding") {
        VALIDATE_NUMERICAL_BUFFERS_EQUALS(butterflyIn2D, pairedIn2D);
        VALIDATE_NUMERICAL_BUFFERS_EQUALS(butterflyIn3D, pairedIn3D);
      }
    }
  }
}

UNIT_TEST("Every split of the lines or of the values of each stage among threads projects the bits of one thread") {
  GIVEN("A mirror-symmetric projection from three onto four nodes per axis and fields that are not dyadic") {
    WHEN("1, 2, 3, 7 and 32 threads split every stage of both rules in 2D and 3D by lines and by values of lines") {
      const int numberOfMismatches[8] = {
        countSplitProjectionMismatches<2, ProjectionRule::PairedProducts, ProjectionItem::Line>(),
        countSplitProjectionMismatches<3, ProjectionRule::PairedProducts, ProjectionItem::Line>(),
        countSplitProjectionMismatches<2, ProjectionRule::Butterfly, ProjectionItem::Line>(),
        countSplitProjectionMismatches<3, ProjectionRule::Butterfly, ProjectionItem::Line>(),
        countSplitProjectionMismatches<2, ProjectionRule::PairedProducts, ProjectionItem::ValueOfLine>(),
        countSplitProjectionMismatches<3, ProjectionRule::PairedProducts, ProjectionItem::ValueOfLine>(),
        countSplitProjectionMismatches<2, ProjectionRule::Butterfly, ProjectionItem::ValueOfLine>(),
        countSplitProjectionMismatches<3, ProjectionRule::Butterfly, ProjectionItem::ValueOfLine>()
      };

      THEN("Every split writes the bits of one thread") {
        for (int split = 0; split < 8; split++) {
          VALIDATE_EQUALS(numberOfMismatches[split], 0, split);
        }
      }
    }
  }
}

UNIT_TEST("Every Lagrange basis function is one at its own node and zero at the others and the basis sums to one") {
  GIVEN("The point 0.3 inside the unit interval, 0.2 below its centre") {
    constexpr double Point = 0.3;

    WHEN("The test evaluates every basis function of the four Gauss-Legendre nodes at every node and at the point") {
      double valueAtNode[MatrixNodesPerAxis][MatrixNodesPerAxis];
      double partitionOfUnity = 0.0;
      for (int basisFunction = 0; basisFunction < MatrixNodesPerAxis; basisFunction++) {
        for (int node = 0; node < MatrixNodesPerAxis; node++) {
          valueAtNode[basisFunction][node] = exahype2::dg::getLagrangeBasisFunction<MatrixNodesPerAxis>(
            MatrixNodes,
            basisFunction,
            MatrixNodes[node] - 0.5
          );
        }
        partitionOfUnity +=
          exahype2::dg::getLagrangeBasisFunction<MatrixNodesPerAxis>(MatrixNodes, basisFunction, Point - 0.5);
      }

      THEN("Each function is one at its own node and zero at the others and all values at the point sum to one") {
        for (int basisFunction = 0; basisFunction < MatrixNodesPerAxis; basisFunction++) {
          for (int node = 0; node < MatrixNodesPerAxis; node++) {
            const double value    = valueAtNode[basisFunction][node];
            const double expected = node == basisFunction ? 1.0 : 0.0;
            VALIDATE_NUMERICAL_EQUALS(value, expected, basisFunction, node);
          }
        }
        VALIDATE_NUMERICAL_EQUALS(partitionOfUnity, 1.0);
      }
    }
  }
}

UNIT_TEST("The Lagrange basis functions reproduce a linear function of the offset from the centre of the interval") {
  GIVEN("Nine offsets from -0.5 to 0.5 from the centre of the unit interval") {
    WHEN("The basis functions of the four Gauss-Legendre nodes weight the node offsets at every offset") {
      double linear[9] = {};
      for (int sample = 0; sample <= 8; sample++) {
        const double offsetFromCentre = 0.125 * sample - 0.5;
        for (int basisFunction = 0; basisFunction < MatrixNodesPerAxis; basisFunction++) {
          linear[sample] +=
            exahype2::dg::getLagrangeBasisFunction<MatrixNodesPerAxis>(MatrixNodes, basisFunction, offsetFromCentre)
            * (MatrixNodes[basisFunction] - 0.5);
        }
      }

      THEN("Every weighted sum returns its offset") {
        for (int sample = 0; sample <= 8; sample++) {
          const double offsetFromCentre = 0.125 * sample - 0.5;
          VALIDATE_NUMERICAL_EQUALS(linear[sample], offsetFromCentre, sample);
        }
      }
    }
  }
}

UNIT_TEST("On nodes that mirror exactly at one half, the mirror basis function at the negated offset keeps the bits") {
  GIVEN("Two to five nodes whose lower half is one minus the upper half and six offsets from the centre") {
    WHEN("Every basis function takes every offset and its mirror function takes the negated offset") {
      const int numberOfTwoNodeMismatches   = countMirroredBasisFunctionMismatches<2>();
      const int numberOfThreeNodeMismatches = countMirroredBasisFunctionMismatches<3>();
      const int numberOfFourNodeMismatches  = countMirroredBasisFunctionMismatches<4>();
      const int numberOfFiveNodeMismatches  = countMirroredBasisFunctionMismatches<5>();

      THEN("Both return the same bits for every number of nodes") {
        VALIDATE_EQUALS(numberOfTwoNodeMismatches, 0);
        VALIDATE_EQUALS(numberOfThreeNodeMismatches, 0);
        VALIDATE_EQUALS(numberOfFourNodeMismatches, 0);
        VALIDATE_EQUALS(numberOfFiveNodeMismatches, 0);
      }
    }
  }
}

UNIT_TEST("The interpolation matrices evaluate the coarse polynomial at the child nodes") {
  GIVEN("A cubic polynomial at the four coarse nodes") {
    double coarseValues[MatrixNodesPerAxis];
    for (int coarse = 0; coarse < MatrixNodesPerAxis; coarse++) {
      coarseValues[coarse] = getCubicValue(MatrixNodes[coarse]);
    }

    WHEN("The interpolation matrix of every child multiplies the coarse values") {
      double interpolated[SubdivisionFactor][MatrixNodesPerAxis] = {};
      for (int child = 0; child < SubdivisionFactor; child++) {
        for (int fine = 0; fine < MatrixNodesPerAxis; fine++) {
          for (int coarse = 0; coarse < MatrixNodesPerAxis; coarse++) {
            interpolated[child][fine] += Interpolation[getIndex(child, fine, coarse)] * coarseValues[coarse];
          }
        }
      }

      THEN("Every fine value is the cubic at the position of its fine node within the coarse cell") {
        for (int child = 0; child < SubdivisionFactor; child++) {
          for (int fine = 0; fine < MatrixNodesPerAxis; fine++) {
            const double fineNode = (MatrixNodes[fine] + child) / SubdivisionFactor;
            VALIDATE_NUMERICAL_EQUALS(interpolated[child][fine], getCubicValue(fineNode), child, fine);
          }
        }
      }
    }
  }
}

UNIT_TEST("The restriction matrices are the interpolation matrices transposed and divided by the subdivision factor") {
  GIVEN("The interpolation and the restriction matrices of the four Gauss-Legendre nodes") {
    THEN("Every restriction entry equals the transposed interpolation entry over the subdivision factor") {
      for (int child = 0; child < SubdivisionFactor; child++) {
        for (int coarse = 0; coarse < MatrixNodesPerAxis; coarse++) {
          for (int fine = 0; fine < MatrixNodesPerAxis; fine++) {
            VALIDATE_NUMERICAL_EQUALS(
              Restriction[getIndex(child, coarse, fine)],
              Interpolation[getIndex(child, fine, coarse)] / SubdivisionFactor,
              child,
              coarse,
              fine
            );
          }
        }
      }
    }
  }
}

UNIT_TEST("The weighted restriction of children that all store the constant one yields one at every coarse node") {
  GIVEN("Children that store the constant one at every fine node") {
    constexpr double FineValue = 1.0;

    WHEN("The weighted restriction matrices of every child restrict the fine values onto every coarse node") {
      double restricted[MatrixNodesPerAxis] = {};
      for (int coarse = 0; coarse < MatrixNodesPerAxis; coarse++) {
        for (int child = 0; child < SubdivisionFactor; child++) {
          for (int fine = 0; fine < MatrixNodesPerAxis; fine++) {
            restricted[coarse] += WeightedRestriction[getIndex(child, coarse, fine)] * FineValue;
          }
        }
      }

      THEN("Every coarse node equals one") {
        for (int coarse = 0; coarse < MatrixNodesPerAxis; coarse++) {
          VALIDATE_NUMERICAL_EQUALS(restricted[coarse], 1.0, coarse);
        }
      }
    }
  }
}

UNIT_TEST("The interpolation and both restriction matrices are mirror-symmetric to the last bit") {
  GIVEN("The interpolation, the restriction and the weighted restriction matrices of the four Gauss-Legendre nodes") {
    THEN("Every entry equals the entry of the mirrored child, row and column bitwise") {
      for (int child = 0; child < SubdivisionFactor; child++) {
        for (int row = 0; row < MatrixNodesPerAxis; row++) {
          for (int column = 0; column < MatrixNodesPerAxis; column++) {
            VALIDATE_EQUALS(
              Interpolation[getIndex(child, row, column)],
              Interpolation[getMirrorIndex(child, row, column)],
              child
            );
            VALIDATE_EQUALS(
              Restriction[getIndex(child, row, column)],
              Restriction[getMirrorIndex(child, row, column)],
              child
            );
            VALIDATE_EQUALS(
              WeightedRestriction[getIndex(child, row, column)],
              WeightedRestriction[getMirrorIndex(child, row, column)],
              child
            );
          }
        }
      }
    }
  }
}

UNIT_TEST("Averaging the mirror pairs keeps symmetric entries and replaces an asymmetric pair by its mean") {
  GIVEN("A copy of the interpolation matrices and zero matrices with one and three at two mirrored corners") {
    auto matrices = Interpolation;

    exahype2::dg::AMRMatrices<MatrixNodesPerAxis> perturbed{};
    perturbed[getIndex(0, 0, 0)]                                                               = 1.0;
    perturbed[getIndex(SubdivisionFactor - 1, MatrixNodesPerAxis - 1, MatrixNodesPerAxis - 1)] = 3.0;

    WHEN("The test averages the mirror pairs of both") {
      exahype2::dg::averageMirrorPairs<MatrixNodesPerAxis>(matrices);
      exahype2::dg::averageMirrorPairs<MatrixNodesPerAxis>(perturbed);

      THEN("The copy keeps every entry of the interpolation matrices and both corners equal two") {
        VALIDATE(matrices == Interpolation);
        VALIDATE_EQUALS(perturbed[getIndex(0, 0, 0)], 2.0);
        VALIDATE_EQUALS(
          perturbed[getIndex(SubdivisionFactor - 1, MatrixNodesPerAxis - 1, MatrixNodesPerAxis - 1)],
          2.0
        );
      }
    }
  }
}

UNIT_TEST("The transpose per child swaps the node indices and returns the matrices when applied twice") {
  GIVEN("The weighted restriction matrices of the four Gauss-Legendre nodes") {
    WHEN("The test transposes the matrices per child once and twice") {
      const auto transposed      = exahype2::dg::transposePerChild<MatrixNodesPerAxis>(WeightedRestriction);
      const auto transposedTwice = exahype2::dg::transposePerChild<MatrixNodesPerAxis>(transposed);

      THEN("The transpose swaps the row and the column of every child and the second transpose restores them") {
        for (int child = 0; child < SubdivisionFactor; child++) {
          for (int row = 0; row < MatrixNodesPerAxis; row++) {
            for (int column = 0; column < MatrixNodesPerAxis; column++) {
              VALIDATE_EQUALS(
                transposed[getIndex(child, column, row)],
                WeightedRestriction[getIndex(child, row, column)],
                child,
                row,
                column
              );
            }
          }
        }
        VALIDATE(transposedTwice == WeightedRestriction);
      }
    }
  }
}

UNIT_TEST("The matrices of order zero copy the value into every child and average the children") {
  GIVEN("One node at the centre of the unit interval with the weight one") {
    constexpr double Node{0.5};
    constexpr double Weight{1.0};

    WHEN("The test builds the interpolation, the restriction and the weighted restriction matrices of this node") {
      const auto interpolation = exahype2::dg::getInterpolationMatrix<1>(&Node);
      const auto restriction   = exahype2::dg::getRestrictionMatrix<1>(&Node);
      const auto weighted      = exahype2::dg::getWeightedRestrictionMatrix<1>(&Node, &Weight);

      THEN("The interpolation equals one and both restrictions equal one over the subdivision factor per child") {
        for (int child = 0; child < SubdivisionFactor; child++) {
          VALIDATE_EQUALS(interpolation[child], 1.0);
          VALIDATE_EQUALS(restriction[child], 1.0 / SubdivisionFactor);
          VALIDATE_EQUALS(weighted[child], 1.0 / SubdivisionFactor);
        }
      }
    }
  }
}

UNIT_TEST("Every subface takes the coarse face values at its own node positions") {
  GIVEN("The transfer operators and a coarse face with a linear profile") {
    const exahype2::dg::unittests::TransferOperators operators;
    double                                           coarseFace[Setup::NodesPerFace * Setup::ValuesPerNode];
    exahype2::dg::unittests::fillLinearTransferProfile<Setup::NodesPerFace>(coarseFace, DIMENSIONS - 1, -1);

    WHEN("The test interpolates the coarse face onto every subface") {
      double fineFaces[peano4::SubfacesPerFace][Setup::NodesPerFace * Setup::ValuesPerNode];
      for (int subface = 0; subface < peano4::SubfacesPerFace; subface++) {
        exahype2::dg::interpolateFace<Setup::NodesPerAxis, Setup::ValuesPerNode>(
          coarseFace,
          fineFaces[subface],
          operators.interpolationMatrix.data(),
          subface
        );
      }

      THEN("Every subface contains the linear profile at the positions of its nodes") {
        for (int subface = 0; subface < peano4::SubfacesPerFace; subface++) {
          for (int node = 0; node < Setup::NodesPerFace; node++) {
            double coordinates[DIMENSIONS];
            exahype2::dg::unittests::setTransferCoordinatesOf(coordinates, DIMENSIONS - 1, node, subface);
            for (int value = 0; value < Setup::ValuesPerNode; value++) {
              VALIDATE_NUMERICAL_EQUALS(
                fineFaces[subface][node * Setup::ValuesPerNode + value],
                exahype2::dg::unittests::getLinearTransferProfile(coordinates, DIMENSIONS - 1, value),
                subface,
                node,
                value
              );
            }
          }
        }
      }
    }
  }
}

UNIT_TEST("Every child takes the coarse state at its own node positions") {
  GIVEN("The transfer operators and a coarse cell with a linear state") {
    const exahype2::dg::unittests::TransferOperators operators;
    double                                           coarseCell[Setup::NodesPerCell * Setup::ValuesPerNode];
    exahype2::dg::unittests::fillLinearTransferProfile<Setup::NodesPerCell>(coarseCell, DIMENSIONS, -1);

    WHEN("The test interpolates the coarse cell onto every child") {
      double fineCells[Setup::ChildrenPerCell][Setup::NodesPerCell * Setup::ValuesPerNode] = {};
      for (int child = 0; child < Setup::ChildrenPerCell; child++) {
        interpolateEveryNode(coarseCell, fineCells[child], operators.interpolationMatrix.data(), child);
      }

      THEN("Every child contains the linear state at the positions of its nodes") {
        for (int child = 0; child < Setup::ChildrenPerCell; child++) {
          for (int node = 0; node < Setup::NodesPerCell; node++) {
            double coordinates[DIMENSIONS];
            exahype2::dg::unittests::setTransferCoordinatesOf(coordinates, DIMENSIONS, node, child);
            for (int value = 0; value < Setup::ValuesPerNode; value++) {
              VALIDATE_NUMERICAL_EQUALS(
                fineCells[child][node * Setup::ValuesPerNode + value],
                exahype2::dg::unittests::getLinearTransferProfile(coordinates, DIMENSIONS, value),
                child,
                node,
                value
              );
            }
          }
        }
      }
    }
  }
}

UNIT_TEST("The interpolation of a constant face and a constant cell returns their bits on every subface and child") {
  GIVEN("The transfer operators, a constant coarse face and a constant coarse cell") {
    const exahype2::dg::unittests::TransferOperators operators;
    double                                           coarseFace[Setup::NodesPerFace * Setup::ValuesPerNode];
    double                                           coarseCell[Setup::NodesPerCell * Setup::ValuesPerNode];
    exahype2::dg::unittests::fillTransferConstant<Setup::NodesPerFace>(coarseFace);
    exahype2::dg::unittests::fillTransferConstant<Setup::NodesPerCell>(coarseCell);

    WHEN("The test interpolates the face onto every subface and the cell onto every child") {
      double fineFaces[peano4::SubfacesPerFace][Setup::NodesPerFace * Setup::ValuesPerNode];
      double fineCells[Setup::ChildrenPerCell][Setup::NodesPerCell * Setup::ValuesPerNode] = {};
      for (int subface = 0; subface < peano4::SubfacesPerFace; subface++) {
        exahype2::dg::interpolateFace<Setup::NodesPerAxis, Setup::ValuesPerNode>(
          coarseFace,
          fineFaces[subface],
          operators.interpolationMatrix.data(),
          subface
        );
      }
      for (int child = 0; child < Setup::ChildrenPerCell; child++) {
        interpolateEveryNode(coarseCell, fineCells[child], operators.interpolationMatrix.data(), child);
      }

      THEN("Every subface and every child contains the constant of every value bitwise") {
        for (int subface = 0; subface < peano4::SubfacesPerFace; subface++) {
          for (int node = 0; node < Setup::NodesPerFace; node++) {
            for (int value = 0; value < Setup::ValuesPerNode; value++) {
              VALIDATE_EQUALS(
                fineFaces[subface][node * Setup::ValuesPerNode + value],
                exahype2::dg::unittests::getTransferConstantOf(value),
                subface,
                node,
                value
              );
            }
          }
        }
        for (int child = 0; child < Setup::ChildrenPerCell; child++) {
          for (int node = 0; node < Setup::NodesPerCell; node++) {
            for (int value = 0; value < Setup::ValuesPerNode; value++) {
              VALIDATE_EQUALS(
                fineCells[child][node * Setup::ValuesPerNode + value],
                exahype2::dg::unittests::getTransferConstantOf(value),
                child,
                node,
                value
              );
            }
          }
        }
      }
    }
  }
}

UNIT_TEST("The coarse face takes the values the subfaces represent at its own node positions") {
  GIVEN("The transfer operators and subfaces with a linear profile over the coarse face") {
    const exahype2::dg::unittests::TransferOperators operators;

    double        fineFaces[peano4::SubfacesPerFace][Setup::NodesPerFace * Setup::ValuesPerNode];
    const double* fineFacePointers[peano4::SubfacesPerFace];
    for (int subface = 0; subface < peano4::SubfacesPerFace; subface++) {
      exahype2::dg::unittests::fillLinearTransferProfile<Setup::NodesPerFace>(
        fineFaces[subface],
        DIMENSIONS - 1,
        subface
      );
      fineFacePointers[subface] = fineFaces[subface];
    }

    WHEN("The test restricts the subfaces onto the coarse face") {
      double coarseFace[Setup::NodesPerFace * Setup::ValuesPerNode];
      exahype2::dg::restrictFace<Setup::NodesPerAxis, Setup::ValuesPerNode>(
        fineFacePointers,
        coarseFace,
        operators.restrictionMatrix.data()
      );

      THEN("The coarse face contains the linear profile at the positions of its nodes") {
        for (int node = 0; node < Setup::NodesPerFace; node++) {
          double coordinates[DIMENSIONS];
          exahype2::dg::unittests::setTransferCoordinatesOf(coordinates, DIMENSIONS - 1, node, -1);
          for (int value = 0; value < Setup::ValuesPerNode; value++) {
            VALIDATE_NUMERICAL_EQUALS(
              coarseFace[node * Setup::ValuesPerNode + value],
              exahype2::dg::unittests::getLinearTransferProfile(coordinates, DIMENSIONS - 1, value),
              node,
              value
            );
          }
        }
      }
    }
  }
}

UNIT_TEST("The coarse cell takes the state the children represent at its own node positions") {
  GIVEN("The transfer operators and children with a linear state over the coarse cell") {
    const exahype2::dg::unittests::TransferOperators operators;

    double        fineCells[Setup::ChildrenPerCell][Setup::NodesPerCell * Setup::ValuesPerNode];
    const double* fineCellPointers[Setup::ChildrenPerCell];
    for (int child = 0; child < Setup::ChildrenPerCell; child++) {
      exahype2::dg::unittests::fillLinearTransferProfile<Setup::NodesPerCell>(fineCells[child], DIMENSIONS, child);
      fineCellPointers[child] = fineCells[child];
    }

    WHEN("The test restricts the children onto the coarse cell") {
      double coarseCell[Setup::NodesPerCell * Setup::ValuesPerNode];
      restrictEveryNode(fineCellPointers, coarseCell, operators.restrictionMatrix.data());

      THEN("The coarse cell contains the linear state at the positions of its nodes") {
        for (int node = 0; node < Setup::NodesPerCell; node++) {
          double coordinates[DIMENSIONS];
          exahype2::dg::unittests::setTransferCoordinatesOf(coordinates, DIMENSIONS, node, -1);
          for (int value = 0; value < Setup::ValuesPerNode; value++) {
            VALIDATE_NUMERICAL_EQUALS(
              coarseCell[node * Setup::ValuesPerNode + value],
              exahype2::dg::unittests::getLinearTransferProfile(coordinates, DIMENSIONS, value),
              node,
              value
            );
          }
        }
      }
    }
  }
}

UNIT_TEST("The restriction and the interpolation of a negated field return the negated field bitwise") {
  GIVEN("The transfer operators, subfaces and children that are not dyadic and their negations") {
    constexpr int                                    ValuesPerHalfFace = Setup::NodesPerFace * Setup::ValuesPerNode;
    constexpr int                                    ValuesPerCell     = Setup::NodesPerCell * Setup::ValuesPerNode;
    const exahype2::dg::unittests::TransferOperators operators;
    double                                           fineFaces[peano4::SubfacesPerFace][ValuesPerHalfFace];
    double                                           negatedFineFaces[peano4::SubfacesPerFace][ValuesPerHalfFace];
    double                                           fineCells[Setup::ChildrenPerCell][ValuesPerCell];
    double                                           negatedFineCells[Setup::ChildrenPerCell][ValuesPerCell];
    const double*                                    fineFacePointers[peano4::SubfacesPerFace];
    const double*                                    negatedFineFacePointers[peano4::SubfacesPerFace];
    const double*                                    fineCellPointers[Setup::ChildrenPerCell];
    const double*                                    negatedFineCellPointers[Setup::ChildrenPerCell];
    for (int subface = 0; subface < peano4::SubfacesPerFace; subface++) {
      for (int entry = 0; entry < ValuesPerHalfFace; entry++) {
        fineFaces[subface][entry]        = 0.3 + 0.37 * ((subface * ValuesPerHalfFace + entry) % 7) - 0.11 * subface;
        negatedFineFaces[subface][entry] = -fineFaces[subface][entry];
      }
      fineFacePointers[subface]        = fineFaces[subface];
      negatedFineFacePointers[subface] = negatedFineFaces[subface];
    }
    for (int child = 0; child < Setup::ChildrenPerCell; child++) {
      for (int entry = 0; entry < ValuesPerCell; entry++) {
        fineCells[child][entry]        = 0.3 + 0.37 * ((child * ValuesPerCell + entry) % 11) - 0.07 * child;
        negatedFineCells[child][entry] = -fineCells[child][entry];
      }
      fineCellPointers[child]        = fineCells[child];
      negatedFineCellPointers[child] = negatedFineCells[child];
    }

    WHEN("Both fields restrict onto a coarse face and cell and these interpolate onto the second subface and child") {
      double coarseFace[ValuesPerHalfFace];
      double negatedCoarseFace[ValuesPerHalfFace];
      double coarseCell[ValuesPerCell];
      double negatedCoarseCell[ValuesPerCell];
      exahype2::dg::restrictFace<Setup::NodesPerAxis, Setup::ValuesPerNode>(
        fineFacePointers,
        coarseFace,
        operators.restrictionMatrix.data()
      );
      exahype2::dg::restrictFace<Setup::NodesPerAxis, Setup::ValuesPerNode>(
        negatedFineFacePointers,
        negatedCoarseFace,
        operators.restrictionMatrix.data()
      );
      restrictEveryNode(fineCellPointers, coarseCell, operators.restrictionMatrix.data());
      restrictEveryNode(negatedFineCellPointers, negatedCoarseCell, operators.restrictionMatrix.data());
      double fineFace[ValuesPerHalfFace];
      double negatedFineFace[ValuesPerHalfFace];
      double fineCell[ValuesPerCell];
      double negatedFineCell[ValuesPerCell];
      exahype2::dg::interpolateFace<Setup::NodesPerAxis, Setup::ValuesPerNode>(
        coarseFace,
        fineFace,
        operators.interpolationMatrix.data(),
        1
      );
      exahype2::dg::interpolateFace<Setup::NodesPerAxis, Setup::ValuesPerNode>(
        negatedCoarseFace,
        negatedFineFace,
        operators.interpolationMatrix.data(),
        1
      );
      interpolateEveryNode(coarseCell, fineCell, operators.interpolationMatrix.data(), 1);
      interpolateEveryNode(negatedCoarseCell, negatedFineCell, operators.interpolationMatrix.data(), 1);

      THEN("Every restricted and every interpolated value of the negated field is the negated value bitwise") {
        for (int entry = 0; entry < ValuesPerHalfFace; entry++) {
          VALIDATE_EQUALS(negatedCoarseFace[entry], -coarseFace[entry], entry);
          VALIDATE_EQUALS(negatedFineFace[entry], -fineFace[entry], entry);
        }
        for (int entry = 0; entry < ValuesPerCell; entry++) {
          VALIDATE_EQUALS(negatedCoarseCell[entry], -coarseCell[entry], entry);
          VALIDATE_EQUALS(negatedFineCell[entry], -fineCell[entry], entry);
        }
      }
    }
  }
}

UNIT_TEST("The restriction of constant subfaces and children returns their bits on the coarse face and cell") {
  GIVEN("The transfer operators, a constant fine face for every subface and a constant cell for every child") {
    const exahype2::dg::unittests::TransferOperators operators;
    double                                           fineFace[Setup::NodesPerFace * Setup::ValuesPerNode];
    double                                           fineCell[Setup::NodesPerCell * Setup::ValuesPerNode];
    exahype2::dg::unittests::fillTransferConstant<Setup::NodesPerFace>(fineFace);
    exahype2::dg::unittests::fillTransferConstant<Setup::NodesPerCell>(fineCell);
    const double* fineFacePointers[peano4::SubfacesPerFace];
    const double* fineCellPointers[Setup::ChildrenPerCell];
    for (int subface = 0; subface < peano4::SubfacesPerFace; subface++) {
      fineFacePointers[subface] = fineFace;
    }
    for (int child = 0; child < Setup::ChildrenPerCell; child++) {
      fineCellPointers[child] = fineCell;
    }

    WHEN("The test restricts the subfaces onto the coarse face and the children onto the coarse cell") {
      double coarseFace[Setup::NodesPerFace * Setup::ValuesPerNode];
      double coarseCell[Setup::NodesPerCell * Setup::ValuesPerNode];
      exahype2::dg::restrictFace<Setup::NodesPerAxis, Setup::ValuesPerNode>(
        fineFacePointers,
        coarseFace,
        operators.restrictionMatrix.data()
      );
      restrictEveryNode(fineCellPointers, coarseCell, operators.restrictionMatrix.data());

      THEN("The coarse face and the coarse cell contain the constant of every value bitwise") {
        for (int node = 0; node < Setup::NodesPerFace; node++) {
          for (int value = 0; value < Setup::ValuesPerNode; value++) {
            VALIDATE_EQUALS(
              coarseFace[node * Setup::ValuesPerNode + value],
              exahype2::dg::unittests::getTransferConstantOf(value),
              node,
              value
            );
          }
        }
        for (int node = 0; node < Setup::NodesPerCell; node++) {
          for (int value = 0; value < Setup::ValuesPerNode; value++) {
            VALIDATE_EQUALS(
              coarseCell[node * Setup::ValuesPerNode + value],
              exahype2::dg::unittests::getTransferConstantOf(value),
              node,
              value
            );
          }
        }
      }
    }
  }
}
