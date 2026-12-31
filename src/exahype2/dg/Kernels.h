// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "exahype2/ErrorMeasurement.h"
#include "exahype2/dg/Basis.h"
#include "peano4/CellConnectivity.h"
#include "peano4/Constants.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/Span.h"
#include "tarch/accelerator/ChunkedMemoryPool.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/la/Vector.h"

/**
 * @file
 * Defines the kernels that the ADER-DG and the Runge-Kutta DG solvers both use.
 */
TARGET_DECLARE
namespace exahype2::dg {
  struct MaxEigenvalueStatistics;

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getOwnHalf(int faceNumber);

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getCorrectionHalf(
    const peano4::CellConnectivity& cellConnectivity,
    int                             face,
    int                             faceNumber
  );

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getBoundaryFaceNumber(
    const peano4::CellConnectivity& cellConnectivity,
    int                             face
  );

  template <typename Derived, typename StoragePrecision, typename QuadraturePrecision>
  INLINE_METHOD void initialiseNodes(
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    const QuadraturePrecision*                   quadraturePoints,
    const QuadraturePrecision*                   quadratureWeights,
    StoragePrecision*                            nodes,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <typename Derived, typename CellPrecision, typename FacePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD void extrapolateStateToFaces(
    FacePrecision* const NOALIAS stateHalves[peano4::FacesPerCell],
    const CellPrecision* NOALIAS cellState,
    const FacePrecision* NOALIAS leftFaceCoefficients,
    const FacePrecision* NOALIAS rightFaceCoefficients
  );

  template <typename Derived, typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD void evaluateNodalFluxes(
    ComputePrecision* NOALIAS                    nodalFluxes,
    const ComputePrecision* NOALIAS              cellState,
    const ComputePrecision* NOALIAS              quadraturePoints,
    const ComputePrecision* NOALIAS              derivativeOperator,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <typename Derived, typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD void extrapolateFluxToFaces(
    ComputePrecision* const NOALIAS fluxHalves[peano4::FacesPerCell],
    const ComputePrecision* NOALIAS nodalFluxes,
    const ComputePrecision* NOALIAS leftFaceCoefficients,
    const ComputePrecision* NOALIAS rightFaceCoefficients
  );

  template <typename Derived, typename StoragePrecision, typename ComputePrecision>
  struct ProjectSolutionOntoFaces;

  template <typename Derived, typename StoragePrecision, typename ComputePrecision>
  struct ProjectSolutionOntoPlane;

  template <typename Derived, typename ComputePrecision>
  struct InterpolateFaceStateHalves;

  template <typename Derived, typename ComputePrecision>
  struct InterpolateFaceHalves;

  template <typename Derived, typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD void applyBoundaryConditions(
    ComputePrecision* NOALIAS                    faceState,
    const ComputePrecision* NOALIAS              quadraturePoints,
    const tarch::la::Vector<DIMENSIONS, double>& faceCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    int                                          faceNumber,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <typename Derived, typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD void evaluateFluxOnFace(
    ComputePrecision* NOALIAS                    fluxHalf,
    const ComputePrecision* NOALIAS              leftState,
    const ComputePrecision* NOALIAS              rightState,
    int                                          side,
    const ComputePrecision* NOALIAS              quadraturePoints,
    const tarch::la::Vector<DIMENSIONS, double>& faceCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    int                                          normal,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <typename Derived, typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD void solveRiemannProblem(
    ComputePrecision* NOALIAS                    leftFlux,
    ComputePrecision* NOALIAS                    rightFlux,
    const ComputePrecision* NOALIAS              leftState,
    const ComputePrecision* NOALIAS              rightState,
    const ComputePrecision* NOALIAS              faceQuadratureWeights,
    const tarch::la::Vector<DIMENSIONS, double>& faceCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    int                                          normal,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <typename Derived, typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD void solveLinearRiemannProblem(
    ComputePrecision* NOALIAS                    leftFlux,
    ComputePrecision* NOALIAS                    rightFlux,
    const ComputePrecision* NOALIAS              leftState,
    const ComputePrecision* NOALIAS              rightState,
    const ComputePrecision* NOALIAS              faceQuadratureWeights,
    const tarch::la::Vector<DIMENSIONS, double>& faceCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    int                                          normal,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <int NodesPerAxis, int Lanes, typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD void addWeightedValuesOfLine(
    ComputePrecision* NOALIAS       sum,
    const ComputePrecision* NOALIAS weightedValues,
    int                             firstNode,
    int                             nodeStride
  );

  template <int NodesPerAxis, int NumberOfData, typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD void computeMeanOfFace(
    ComputePrecision* NOALIAS       mean,
    const ComputePrecision* NOALIAS state,
    const ComputePrecision* NOALIAS faceQuadratureWeights
  );

  template <typename Derived, typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD void summariseRiemannFace(
    ComputePrecision* NOALIAS                    faceSummary,
    const ComputePrecision* NOALIAS              leftState,
    const ComputePrecision* NOALIAS              rightState,
    const ComputePrecision* NOALIAS              faceQuadratureWeights,
    const tarch::la::Vector<DIMENSIONS, double>& faceCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    int                                          normal,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <typename Derived, bool Linear, typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD void solveRiemannProblemAtNode(
    int                                          faceNode,
    const ComputePrecision* NOALIAS              faceSummary,
    ComputePrecision* NOALIAS                    leftFlux,
    ComputePrecision* NOALIAS                    rightFlux,
    const ComputePrecision* NOALIAS              leftState,
    const ComputePrecision* NOALIAS              rightState,
    const tarch::la::Vector<DIMENSIONS, double>& faceCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    int                                          normal,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <typename Derived, typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD void solveRiemannProblemOnHalves(
    ComputePrecision* NOALIAS                    leftFlux,
    ComputePrecision* NOALIAS                    rightFlux,
    const ComputePrecision* NOALIAS              leftState,
    const ComputePrecision* NOALIAS              rightState,
    const ComputePrecision* NOALIAS              faceQuadratureWeights,
    const tarch::la::Vector<DIMENSIONS, double>& faceCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    int                                          normal,
    bool                                         isBoundary,
    int                                          faceNumber,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <typename Derived, typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD void solveRiemannProblemOnFace(
    ComputePrecision* NOALIAS                    faceState,
    ComputePrecision* NOALIAS                    faceFlux,
    const ComputePrecision* NOALIAS              quadraturePoints,
    const ComputePrecision* NOALIAS              faceQuadratureWeights,
    const tarch::la::Vector<DIMENSIONS, double>& faceCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    int                                          normal,
    int                                          boundaryFaceNumber,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <typename Derived, typename ComputePrecision>
  struct ApplyBoundaryConditions;

  template <typename Derived, typename ComputePrecision>
  struct SolveRiemannProblems;

  template <typename Derived, typename ComputePrecision>
  struct RestrictFluxHalves;

  template <typename Derived, typename ComputePrecision>
  struct RestrictStateHalves;

  template <typename Operation>
  struct ForLevelJumpOnPlane;

  template <typename Operation>
  struct ForOwnedLevelJump;

  template <typename Derived, typename StoragePrecision, typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD void addFaceIntegral(
    StoragePrecision* NOALIAS       nodeUpdate,
    int                             cellNode,
    const ComputePrecision* NOALIAS fluxHalf,
    const ComputePrecision* NOALIAS faceQuadratureWeights,
    const ComputePrecision* NOALIAS inverseCellQuadratureWeights,
    const ComputePrecision* NOALIAS leftFaceCoefficients,
    const ComputePrecision* NOALIAS rightFaceCoefficients,
    int                             normal,
    int                             orientation,
    double                          inverseCellSizeAlongNormal,
    double                          timeStepSize
  );

  template <typename Derived, int ValuesPerNode, typename StoragePrecision, typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD void addFaceIntegralsOfNode(
    StoragePrecision* NOALIAS       cellValues,
    int                             node,
    const ComputePrecision* const   fluxHalves[peano4::FacesPerCell],
    const ComputePrecision* NOALIAS faceQuadratureWeights,
    const ComputePrecision* NOALIAS inverseCellQuadratureWeights,
    const ComputePrecision* NOALIAS leftFaceCoefficients,
    const ComputePrecision* NOALIAS rightFaceCoefficients,
    const double                    inverseCellSize[DIMENSIONS],
    double                          timeStepSize
  );

  template <typename Derived, int ValuesPerNode, typename StoragePrecision, typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD void addFaceIntegrals(
    StoragePrecision* NOALIAS                    cellValues,
    const ComputePrecision* const                fluxHalves[peano4::FacesPerCell],
    const ComputePrecision* NOALIAS              faceQuadratureWeights,
    const ComputePrecision* NOALIAS              inverseCellQuadratureWeights,
    const ComputePrecision* NOALIAS              leftFaceCoefficients,
    const ComputePrecision* NOALIAS              rightFaceCoefficients,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStepSize
  );

  template <typename Derived, typename Precision>
  INLINE_METHOD GPU_CALLABLE_METHOD exahype2::dg::MaxEigenvalueStatistics getMaxEigenvaluesOfNode(
    int                                          cellNode,
    const Precision* NOALIAS                     cellState,
    const Precision* NOALIAS                     quadraturePoints,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <typename Derived, typename Precision>
  INLINE_METHOD GPU_CALLABLE_METHOD exahype2::dg::MaxEigenvalueStatistics reduceMaxEigenvalues(
    const Precision* NOALIAS                     cellState,
    const Precision* NOALIAS                     quadraturePoints,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <typename Derived, bool ReportEigenvalues, typename StoragePrecision>
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD exahype2::dg::MaxEigenvalueStatistics finishCell(
    StoragePrecision*                            updated,
    const StoragePrecision*                      quadraturePoints,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <typename Derived, typename StoragePrecision>
  struct MeasureNodeEigenvalues;

  template <typename Derived, typename StoragePrecision>
  struct MeasureNodeErrors;

  template <typename Derived, typename StoragePrecision>
  struct CellTransfer;

  template <typename Derived, typename PartnerDerived, typename PartnerPrecision, typename ComputePrecision>
  struct CopyPartnerFaceHalves;
} // namespace exahype2::dg

struct exahype2::dg::MaxEigenvalueStatistics final {
  using ValueType = exahype2::dg::MaxEigenvalueStatistics;

  double maxPhysicalEigenvalue{0.0};
  double maxScaledEigenvalue{0.0};

  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD constexpr ValueType identity();
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD constexpr ValueType combine(ValueType left, ValueType right);

  template <int Dimensions, typename EigenvalueEvaluator>
  INLINE_METHOD GPU_CALLABLE_METHOD void accumulate(
    const tarch::la::Vector<Dimensions, double>& cellSize,
    EigenvalueEvaluator&&                        evaluateEigenvalue
  );
};

template <typename Derived, typename StoragePrecision, typename ComputePrecision>
struct exahype2::dg::ProjectSolutionOntoFaces final {
  static constexpr int NodesPerAxis = Derived::DGOrder + 1;
  static constexpr int NumberOfData = Derived::NumberOfUnknowns + Derived::NumberOfAuxiliaryVariables;

  using CellPool  = tarch::accelerator::ChunkedMemoryPool<StoragePrecision>;
  using StatePool = tarch::accelerator::ChunkedMemoryPool<ComputePrecision>;

  peano4::CellConnectivity     cellConnectivity{};
  tarch::Span<const int>       cells{};
  typename CellPool::ConstView solution{};
  typename StatePool::View     faceStates{};
  const ComputePrecision*      leftFaceCoefficients{nullptr};
  const ComputePrecision*      rightFaceCoefficients{nullptr};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int entry) const;
};

template <typename Derived, typename StoragePrecision, typename ComputePrecision>
struct exahype2::dg::ProjectSolutionOntoPlane final {
  static constexpr int NodesPerAxis = Derived::DGOrder + 1;
  static constexpr int NumberOfData = Derived::NumberOfUnknowns + Derived::NumberOfAuxiliaryVariables;

  using CellPool  = tarch::accelerator::ChunkedMemoryPool<StoragePrecision>;
  using StatePool = tarch::accelerator::ChunkedMemoryPool<ComputePrecision>;

  peano4::CellConnectivity     cellConnectivity{};
  tarch::Span<const int>       cells{};
  typename CellPool::ConstView solution{};
  typename StatePool::View     faceStates{};
  const ComputePrecision*      leftFaceCoefficients{nullptr};
  const ComputePrecision*      rightFaceCoefficients{nullptr};
  int                          normal{0};
  double                       position{0.0};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int entry) const;
};

template <typename Derived, typename ComputePrecision>
struct exahype2::dg::InterpolateFaceStateHalves final {
  static constexpr int NodesPerAxis = Derived::DGOrder + 1;
  static constexpr int NumberOfData = Derived::NumberOfUnknowns + Derived::NumberOfAuxiliaryVariables;

  using StatePool = tarch::accelerator::ChunkedMemoryPool<ComputePrecision>;

  typename StatePool::View faceStates{};
  const double*            interpolationMatrix{nullptr};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(const peano4::LevelJump& levelJump) const;
};

template <typename Derived, typename ComputePrecision>
struct exahype2::dg::InterpolateFaceHalves final {
  static constexpr int NodesPerAxis     = Derived::DGOrder + 1;
  static constexpr int NumberOfUnknowns = Derived::NumberOfUnknowns;
  static constexpr int NumberOfData     = NumberOfUnknowns + Derived::NumberOfAuxiliaryVariables;

  using StatePool = tarch::accelerator::ChunkedMemoryPool<ComputePrecision>;
  using FluxPool  = tarch::accelerator::ChunkedMemoryPool<ComputePrecision>;

  typename StatePool::View faceStates{};
  typename FluxPool::View  faceFluxes{};
  const double*            interpolationMatrix{nullptr};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(const peano4::LevelJump& levelJump) const;
};

template <typename Derived, typename ComputePrecision>
struct exahype2::dg::ApplyBoundaryConditions final {
  using StatePool = tarch::accelerator::ChunkedMemoryPool<ComputePrecision>;

  peano4::CellConnectivity            cellConnectivity{};
  tarch::Span<const int>              faces{};
  typename StatePool::View            faceStates{};
  const ComputePrecision*             quadraturePoints{nullptr};
  double                              timeStamp{0.0};
  typename Derived::RuntimeParameters parameters{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int entry) const;
};

template <typename Derived, typename ComputePrecision>
struct exahype2::dg::SolveRiemannProblems final {
  using StatePool = tarch::accelerator::ChunkedMemoryPool<ComputePrecision>;
  using FluxPool  = tarch::accelerator::ChunkedMemoryPool<ComputePrecision>;

  peano4::CellConnectivity            cellConnectivity{};
  tarch::Span<const int>              faces{};
  typename StatePool::View            faceStates{};
  typename FluxPool::View             faceFluxes{};
  const ComputePrecision*             quadraturePoints{nullptr};
  const ComputePrecision*             faceQuadratureWeights{nullptr};
  double                              timeStamp{0.0};
  double                              timeStepSize{0.0};
  typename Derived::RuntimeParameters parameters{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int entry) const;
};

template <typename Derived, typename ComputePrecision>
struct exahype2::dg::RestrictFluxHalves final {
  static constexpr int NodesPerAxis     = Derived::DGOrder + 1;
  static constexpr int NumberOfUnknowns = Derived::NumberOfUnknowns;

  using FluxPool = tarch::accelerator::ChunkedMemoryPool<ComputePrecision>;

  peano4::CellConnectivity cellConnectivity{};
  typename FluxPool::View  faceFluxes{};
  const double*            restrictionMatrix{nullptr};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(const peano4::LevelJump& levelJump) const;
};

template <typename Derived, typename ComputePrecision>
struct exahype2::dg::RestrictStateHalves final {
  static constexpr int NodesPerAxis = Derived::DGOrder + 1;
  static constexpr int NumberOfData = Derived::NumberOfUnknowns + Derived::NumberOfAuxiliaryVariables;

  using StatePool = tarch::accelerator::ChunkedMemoryPool<ComputePrecision>;

  typename StatePool::View faceStates{};
  const double*            restrictionMatrix{nullptr};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(const peano4::LevelJump& levelJump) const;
};

template <typename Operation>
struct exahype2::dg::ForLevelJumpOnPlane final {
  peano4::CellConnectivity cellConnectivity{};
  int                      normal{0};
  double                   position{0.0};
  Operation                operation{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(const peano4::LevelJump& levelJump) const;
};

template <typename Operation>
struct exahype2::dg::ForOwnedLevelJump final {
  tarch::Span<const char> ownsCoarseSideOfFace{};
  Operation               operation{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(const peano4::LevelJump& levelJump) const;
};

template <typename Derived, typename StoragePrecision>
struct exahype2::dg::MeasureNodeEigenvalues final {
  using CellPool = tarch::accelerator::ChunkedMemoryPool<StoragePrecision>;

  peano4::CellConnectivity            cellConnectivity{};
  tarch::Span<const int>              cells{};
  typename CellPool::ConstView        solution{};
  const StoragePrecision*             quadraturePoints{nullptr};
  double                              timeStamp{0.0};
  typename Derived::RuntimeParameters parameters{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(
    int                                    entry,
    exahype2::dg::MaxEigenvalueStatistics& accumulator
  ) const;
};

template <typename Derived, typename StoragePrecision>
struct exahype2::dg::MeasureNodeErrors final {
  static constexpr int NodesPerAxis               = Derived::DGOrder + 1;
  static constexpr int NumberOfUnknowns           = Derived::NumberOfUnknowns;
  static constexpr int NumberOfAuxiliaryVariables = Derived::NumberOfAuxiliaryVariables;
  static constexpr int NumberOfData               = NumberOfUnknowns + NumberOfAuxiliaryVariables;
  static constexpr int NumberOfNorms              = exahype2::ErrorMeasurement::NumberOfNorms;

  using CellPool = tarch::accelerator::ChunkedMemoryPool<StoragePrecision>;

  peano4::CellConnectivity            cellConnectivity{};
  tarch::Span<const int>              cells{};
  typename CellPool::ConstView        solution{};
  const StoragePrecision*             quadraturePoints{nullptr};
  const StoragePrecision*             quadratureWeights{nullptr};
  double*                             errorsPerCell{nullptr};
  double                              timeStamp{0.0};
  double                              timeStepSize{0.0};
  typename Derived::RuntimeParameters parameters{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int entry) const;
};

template <typename Derived, typename StoragePrecision>
struct exahype2::dg::CellTransfer final {
  static constexpr int NodesPerAxis             = Derived::DGOrder + 1;
  static constexpr int NumberOfData             = Derived::NumberOfUnknowns + Derived::NumberOfAuxiliaryVariables;
  static constexpr int WorkItemsPerChunk        = exahype2::dg::getNodesPerCell(NodesPerAxis);
  static constexpr int PreparedValuesPerChunk   = exahype2::dg::ReferenceAndBoundValuesPerCell<NumberOfData>;
  static constexpr int PreparationItemsPerChunk = NumberOfData;

  using CellPool = tarch::accelerator::ChunkedMemoryPool<StoragePrecision>;

  typename CellPool::ConstView source{};
  const double*                interpolationMatrix{nullptr};
  const double*                restrictionMatrix{nullptr};

  INLINE_METHOD GPU_CALLABLE_METHOD void prepareInterpolation(int parentSlot, double* prepared, int itemOfChunk) const;

  INLINE_METHOD GPU_CALLABLE_METHOD void prepareRestriction(
    const int* childSlots,
    double*    prepared,
    int        itemOfChunk
  ) const;

  INLINE_METHOD GPU_CALLABLE_METHOD void copy(int slot, StoragePrecision* target, int itemOfChunk) const;

  INLINE_METHOD GPU_CALLABLE_METHOD void interpolateFromParent(
    int               parentSlot,
    StoragePrecision* target,
    int               childPosition,
    int               itemOfChunk,
    const double*     prepared
  ) const;

  INLINE_METHOD GPU_CALLABLE_METHOD void restrictFromChildren(
    const int*        childSlots,
    StoragePrecision* target,
    int               itemOfChunk,
    const double*     prepared
  ) const;
};

template <typename Derived, typename PartnerDerived, typename PartnerPrecision, typename ComputePrecision>
struct exahype2::dg::CopyPartnerFaceHalves final {
  static constexpr int PartnerNodesPerAxis = PartnerDerived::DGOrder + 1;
  static constexpr int NodesPerAxis        = Derived::DGOrder + 1;
  static constexpr int NumberOfUnknowns    = Derived::NumberOfUnknowns;
  static constexpr int NumberOfData        = NumberOfUnknowns + Derived::NumberOfAuxiliaryVariables;

  using PartnerStatePool = tarch::accelerator::ChunkedMemoryPool<PartnerPrecision>;
  using PartnerFluxPool  = tarch::accelerator::ChunkedMemoryPool<PartnerPrecision>;
  using StatePool        = tarch::accelerator::ChunkedMemoryPool<ComputePrecision>;
  using FluxPool         = tarch::accelerator::ChunkedMemoryPool<ComputePrecision>;

  const int*                           couplingFaces{nullptr};
  typename PartnerStatePool::ConstView partnerFaceStates{};
  typename PartnerFluxPool::ConstView  partnerFaceFluxes{};
  typename StatePool::View             faceStates{};
  typename FluxPool::View              faceFluxes{};
  const ComputePrecision*              matrix{nullptr};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int entry) const;
};
TARGET_DECLARE_END

#include "exahype2/dg/Kernels.cpph"
