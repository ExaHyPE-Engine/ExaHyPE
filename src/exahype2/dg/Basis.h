// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "peano4/CellConnectivity.h"
#include "peano4/Constants.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/la/Vector.h"

/**
 * @file
 * Defines the nodal Lagrange basis of a discontinuous Galerkin cell on tensor-product quadrature
 * points.
 */
TARGET_DECLARE
namespace exahype2::dg {
  template <typename Derived>
  struct PaddedLayout;

  template <typename Precision>
  struct BasisTables;

  template <int NodesPerAxis, typename ComputePrecision>
  struct DerivativeWeightsOfNodePairs;

  template <int InputDOFsPerAxis, int OutputDOFsPerAxis, typename Value>
  struct ProjectionWeightsOfDOFPairs;

  constexpr int getNodesPerFace(const int nodesPerAxis) { return peano4::power(nodesPerAxis, DIMENSIONS - 1); }

  constexpr int getNodesPerCell(const int nodesPerAxis) { return peano4::power(nodesPerAxis, DIMENSIONS); }

  constexpr int getNodeStrideOfAxis(const int nodesPerAxis, const int axis) {
    return peano4::power(nodesPerAxis, axis);
  }

  constexpr int getFirstNodeOfLine(const int nodesPerAxis, const int axis, const int line) {
    const int stride = exahype2::dg::getNodeStrideOfAxis(nodesPerAxis, axis);
    return (line / stride) * stride * nodesPerAxis + line % stride;
  }

  constexpr int getPaddedNumberOf(const int number) {
    return ((number + PEANO_WITH_SIMDLEN - 1) / PEANO_WITH_SIMDLEN) * PEANO_WITH_SIMDLEN;
  }

  template <typename QuadraturePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD tarch::la::Vector<DIMENSIONS, double> getQuadraturePoint(
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    const tarch::la::Vector<DIMENSIONS, int>&    index,
    const QuadraturePrecision* NOALIAS           quadraturePoints
  );

  template <int NodesPerAxis, typename QuadraturePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr double getLagrangeBasisFunction(
    const QuadraturePrecision* quadraturePoints,
    int                        basisFunction,
    double                     offsetFromCentre
  );

  template <int NodesPerAxis, int ValuesPerNode, typename Precision, typename QuadraturePrecision, typename Functor>
  INLINE_METHOD constexpr void forEachNode(
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    const QuadraturePrecision*                   quadraturePoints,
    const QuadraturePrecision*                   quadratureWeights,
    Precision*                                   values,
    Functor&&                                    functor
  );

  template <typename StoragePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr StoragePrecision evaluatePolynomial(
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    int                                          order,
    const double* NOALIAS                        quadraturePoints,
    int                                          valuesPerNode,
    const StoragePrecision* NOALIAS              values,
    const tarch::la::Vector<DIMENSIONS, double>& position,
    int                                          unknown
  );

  template <int ValuesPerNode, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD void computeReferencesAndBoundsOfTransferTerms(
    double (&reference)[ValuesPerNode],
    double (&bound)[ValuesPerNode],
    bool (&varies)[ValuesPerNode],
    const T* const NOALIAS arrays[],
    int                    numberOfArrays,
    int                    nodesPerArray,
    double                 maxWeight
  );

  INLINE_METHOD GPU_CALLABLE_METHOD void computeReferenceAndBound(
    double  minValue,
    double  maxValue,
    double  maxWeight,
    double& reference,
    double& bound,
    bool&   varies
  );

  template <int NumberOfFactors>
  INLINE_METHOD GPU_CALLABLE_METHOD double getMaxProductOfEntries(const double* NOALIAS matrix, int numberOfEntries);

  template <
    int  NumberOfEntries,
    int  NumberOfTargetNodes,
    int  NumberOfSourceNodes,
    int  ValueStride,
    int  OperatorStride,
    int  ResultStride,
    bool OverwriteResult,
    typename ResultPrecision,
    typename ComputePrecision,
    typename... Scalings
  >
  INLINE_METHOD GPU_CALLABLE_METHOD void applyOperatorAlongAxis(
    ResultPrecision* NOALIAS        result,
    const ComputePrecision* NOALIAS values,
    const ComputePrecision* NOALIAS operatorMatrix,
    const Scalings... scalings
  );

  template <int NodesPerAxis, typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr exahype2::dg::DerivativeWeightsOfNodePairs<NodesPerAxis, ComputePrecision>
  getDerivativeWeightsOfNodePairs(const ComputePrecision* NOALIAS derivativeOperator);

  template <int InputDOFsPerAxis, int OutputDOFsPerAxis, typename Value>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr exahype2::dg::ProjectionWeightsOfDOFPairs<
    InputDOFsPerAxis,
    OutputDOFsPerAxis,
    Value
  >
  getProjectionWeightsOfDOFPairs(const Value* NOALIAS matrix);

  template <
    int  NumberOfEntries,
    int  NodesPerAxis,
    bool OverwriteResult,
    typename ResultPrecision,
    typename ComputePrecision,
    typename... Scalings
  >
  INLINE_METHOD GPU_CALLABLE_METHOD void differentiateAlongAxis(
    ResultPrecision*                                                                  result,
    int                                                                               resultStride,
    const ComputePrecision*                                                           values,
    int                                                                               valueStride,
    const exahype2::dg::DerivativeWeightsOfNodePairs<NodesPerAxis, ComputePrecision>& derivativeWeights,
    const Scalings... scalings
  );

  template <int NodesPerAxis, int ValuesPerNode, typename StoragePrecision, typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD void computeNodalGradients(
    ComputePrecision* NOALIAS                    gradients,
    const StoragePrecision* NOALIAS              cellState,
    const ComputePrecision* NOALIAS              derivativeOperator,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize
  );

  template <
    int NodesPerAxis,
    int NumberOfEntries,
    int NodeStride,
    typename FieldPrecision,
    typename FacePrecision,
    typename CoefficientPrecision
  >
  INLINE_METHOD GPU_CALLABLE_METHOD void extrapolateLineToFacePair(
    FacePrecision* NOALIAS              lowerFace,
    FacePrecision* NOALIAS              upperFace,
    const FieldPrecision* NOALIAS       field,
    const CoefficientPrecision* NOALIAS leftFaceCoefficients,
    const CoefficientPrecision* NOALIAS rightFaceCoefficients,
    int                                 normal,
    int                                 faceNode
  );

  template <
    int NodesPerAxis,
    int NumberOfEntries,
    int NodeStride,
    typename FieldPrecision,
    typename FacePrecision,
    typename CoefficientPrecision
  >
  INLINE_METHOD GPU_CALLABLE_METHOD void extrapolateNodalFieldToFacePair(
    FacePrecision* NOALIAS              lowerFace,
    FacePrecision* NOALIAS              upperFace,
    const FieldPrecision* NOALIAS       field,
    const CoefficientPrecision* NOALIAS leftFaceCoefficients,
    const CoefficientPrecision* NOALIAS rightFaceCoefficients,
    int                                 normal
  );

  template <
    int NodesPerAxis,
    int NumberOfEntries,
    int NodeStride,
    int NormalStride,
    typename FieldPrecision,
    typename FacePrecision,
    typename CoefficientPrecision
  >
  INLINE_METHOD GPU_CALLABLE_METHOD void extrapolateNodalFieldToFaces(
    FacePrecision* const NOALIAS        faceHalves[peano4::FacesPerCell],
    const FieldPrecision* NOALIAS       field,
    const CoefficientPrecision* NOALIAS leftFaceCoefficients,
    const CoefficientPrecision* NOALIAS rightFaceCoefficients,
    int                                 firstItem,
    int                                 itemStride
  );

  /**
   * Selects products rounded one by one, which copy values bitwise under an identity matrix, or a butterfly, which
   * multiplies half as often but needs a mirror-symmetric matrix.
   */
  enum class ProjectionRule { PairedProducts, Butterfly };

  enum class ProjectionItem { Line, ValueOfLine };

  template <
    int                          Dimensions,
    int                          InputDOFsPerAxis,
    int                          OutputDOFsPerAxis,
    int                          ValuesPerDOF,
    exahype2::dg::ProjectionRule Rule,
    exahype2::dg::ProjectionItem Item,
    int                          ProjectedAxes,
    int                          Axis,
    typename Value,
    typename Combine
  >
  INLINE_METHOD GPU_CALLABLE_METHOD void projectLinesAlongAxis(
    const Value* NOALIAS                                                                         source,
    const Value* NOALIAS                                                                         matrix,
    const exahype2::dg::ProjectionWeightsOfDOFPairs<InputDOFsPerAxis, OutputDOFsPerAxis, Value>& weights,
    const Combine&                                                                               combine,
    int                                                                                          firstItem,
    int                                                                                          itemStride
  );

  template <int Dimensions, int InputDOFsPerAxis, int OutputDOFsPerAxis, int ValuesPerDOF>
  INLINE_METHOD constexpr int getNumberOfScratchValuesOfTensorProduct();

  template <int Dimensions>
  INLINE_METHOD constexpr int getNumberOfStagesOfTensorProduct();

  template <
    int                          Dimensions,
    int                          InputDOFsPerAxis,
    int                          OutputDOFsPerAxis,
    int                          ValuesPerDOF,
    exahype2::dg::ProjectionRule Rule,
    exahype2::dg::ProjectionItem Item,
    typename Value
  >
  INLINE_METHOD GPU_CALLABLE_METHOD void projectTensorProductStage(
    int                                                                                          stage,
    const Value* NOALIAS                                                                         input,
    Value* NOALIAS                                                                               output,
    const Value* NOALIAS                                                                         matrix,
    const exahype2::dg::ProjectionWeightsOfDOFPairs<InputDOFsPerAxis, OutputDOFsPerAxis, Value>& weights,
    Value* NOALIAS                                                                               scratch,
    int                                                                                          firstItem,
    int                                                                                          itemStride
  );

  template <
    int                          Dimensions,
    int                          InputDOFsPerAxis,
    int                          OutputDOFsPerAxis,
    int                          ValuesPerDOF,
    exahype2::dg::ProjectionRule Rule,
    typename Value
  >
  INLINE_METHOD GPU_CALLABLE_METHOD void projectTensorProduct(const Value* input, Value* output, const Value* matrix);

  template <typename Derived, typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD void differentiateFluxInPlace(
    ComputePrecision* NOALIAS                              flux,
    const ComputePrecision* NOALIAS                        derivativeOperator,
    const tarch::la::Vector<DIMENSIONS, ComputePrecision>& inverseCellSize,
    int                                                    firstItem  = 0,
    int                                                    itemStride = 1
  );
} // namespace exahype2::dg

template <typename Derived>
struct exahype2::dg::PaddedLayout final {
  static constexpr int NodesPerAxis           = Derived::DGOrder + 1;
  static constexpr int NumberOfUnknowns       = Derived::NumberOfUnknowns;
  static constexpr int NumberOfData           = NumberOfUnknowns + Derived::NumberOfAuxiliaryVariables;
  static constexpr int PaddedNumberOfUnknowns = exahype2::dg::getPaddedNumberOf(NumberOfUnknowns);
  static constexpr int PaddedNumberOfData     = exahype2::dg::getPaddedNumberOf(NumberOfData);
  static constexpr int NodesPerAxisIn3D       = (DIMENSIONS == 3) ? NodesPerAxis : 1;
  static constexpr int NodesPerFace           = NodesPerAxis * NodesPerAxisIn3D;
  static constexpr int NodesPerCell           = NodesPerFace * NodesPerAxis;
  static constexpr int SpaceTimeNodesPerCell  = NodesPerCell * NodesPerAxis;
};

template <int NodesPerAxis, typename ComputePrecision>
struct exahype2::dg::DerivativeWeightsOfNodePairs final {
  static constexpr int NumberOfPairs     = NodesPerAxis / 2;
  static constexpr int NumberOfPairSlots = NumberOfPairs > 0 ? NumberOfPairs : 1;

  ComputePrecision sumWeights[NodesPerAxis][NumberOfPairSlots]{};
  ComputePrecision differenceWeights[NodesPerAxis][NumberOfPairSlots]{};
};

template <int InputDOFsPerAxis, int OutputDOFsPerAxis, typename Value>
struct exahype2::dg::ProjectionWeightsOfDOFPairs final {
  static constexpr int NumberOfPairs     = InputDOFsPerAxis / 2;
  static constexpr int NumberOfPairSlots = NumberOfPairs > 0 ? NumberOfPairs : 1;
  static constexpr int NumberOfLowerDOFs = (OutputDOFsPerAxis + 1) / 2;

  Value sumWeights[NumberOfPairSlots][NumberOfLowerDOFs]{};
  Value differenceWeights[NumberOfPairSlots][NumberOfLowerDOFs]{};
};

template <typename Precision>
struct exahype2::dg::BasisTables final {
  const Precision* quadraturePoints{nullptr};
  const Precision* quadratureWeights{nullptr};
  const Precision* inverseQuadratureWeights{nullptr};
  const Precision* cellQuadratureWeights{nullptr};
  const Precision* inverseCellQuadratureWeights{nullptr};
  const Precision* stiffnessOperator{nullptr};
  const Precision* stiffnessOperatorTransposed{nullptr};
  const Precision* derivativeOperator{nullptr};
  const Precision* inversePicardOperator{nullptr};
  const Precision* leftFaceCoefficients{nullptr};
  const Precision* rightFaceCoefficients{nullptr};
};
TARGET_DECLARE_END

namespace exahype2::dg {
  template <int NodesPerAxis>
  using AMRMatrices =
    std::array<double, static_cast<std::size_t>(peano4::SubdivisionFactor * NodesPerAxis * NodesPerAxis)>;

  template <int NodesPerAxis>
  INLINE_METHOD constexpr exahype2::dg::AMRMatrices<NodesPerAxis> getInterpolationMatrix(
    const double* quadraturePoints
  );

  template <int NodesPerAxis>
  INLINE_METHOD constexpr exahype2::dg::AMRMatrices<NodesPerAxis> getRestrictionMatrix(const double* quadraturePoints);

  template <int NodesPerAxis>
  INLINE_METHOD constexpr exahype2::dg::AMRMatrices<NodesPerAxis> getWeightedRestrictionMatrix(
    const double* quadraturePoints,
    const double* quadratureWeights
  );

  template <int NodesPerAxis>
  INLINE_METHOD constexpr void averageMirrorPairs(exahype2::dg::AMRMatrices<NodesPerAxis>& matrices);

  template <int NodesPerAxis>
  INLINE_METHOD constexpr exahype2::dg::AMRMatrices<NodesPerAxis> transposePerChild(
    const exahype2::dg::AMRMatrices<NodesPerAxis>& matrices
  );
} // namespace exahype2::dg

TARGET_DECLARE
namespace exahype2::dg {
  template <int NodesPerAxis, int ValuesPerNode, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD void interpolateFace(
    const T* NOALIAS      coarseFace,
    T* NOALIAS            fineFace,
    const double* NOALIAS interpolationMatrix,
    int                   subface
  );

  template <int ValuesPerNode>
  inline constexpr int ReferenceAndBoundValuesPerCell = 3 * ValuesPerNode;

  template <int ValuesPerNode, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD void storeReferenceAndBoundOfTransferTerm(
    const T* const NOALIAS arrays[],
    int                    numberOfArrays,
    int                    nodesPerArray,
    double                 maxWeight,
    int                    value,
    double* NOALIAS        referencesAndBounds
  );

  template <int NodesPerAxis, int ValuesPerNode, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD void computeReferenceAndBoundOfParent(
    const T* NOALIAS      coarseCell,
    const double* NOALIAS interpolationMatrix,
    int                   value,
    double* NOALIAS       referencesAndBounds
  );

  template <int NodesPerAxis, int ValuesPerNode, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD void computeReferenceAndBoundOfChildren(
    const T* const NOALIAS fineCells[peano4::ChildrenPerCell],
    const double* NOALIAS  restrictionMatrix,
    int                    value,
    double* NOALIAS        referencesAndBounds
  );

  template <int NodesPerAxis, int ValuesPerNode, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD void interpolateNode(
    const T* NOALIAS      coarseCell,
    T* NOALIAS            fineCell,
    const double* NOALIAS interpolationMatrix,
    const double* NOALIAS referencesAndBounds,
    int                   childPosition,
    int                   fineNode
  );

  template <int NodesPerAxis, int ValuesPerNode, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD void restrictFace(
    const T* const NOALIAS fineFaces[peano4::SubfacesPerFace],
    T* NOALIAS             coarseFace,
    const double* NOALIAS  restrictionMatrix
  );

  template <int NodesPerAxis, int ValuesPerNode, typename T>
  INLINE_METHOD GPU_CALLABLE_METHOD void restrictNode(
    const T* const NOALIAS fineCells[peano4::ChildrenPerCell],
    T* NOALIAS             coarseCell,
    const double* NOALIAS  restrictionMatrix,
    const double* NOALIAS  referencesAndBounds,
    int                    coarseNode
  );
} // namespace exahype2::dg
TARGET_DECLARE_END

#include "exahype2/dg/Basis.cpph"
