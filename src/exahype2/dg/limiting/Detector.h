// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "exahype2/dg/Basis.h"
#include "exahype2/dg/Kernels.h"
#include "exahype2/dg/limiting/SubcellScheme.h"
#include "peano4/CellConnectivity.h"
#include "peano4/Constants.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/Span.h"
#include "tarch/accelerator/ChunkedMemoryPool.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/accelerator/Device.h"
#include "tarch/accelerator/ParallelFor.h"
#include "tarch/la/Vector.h"

namespace exahype2::dg::limiting {
  template <typename Derived, typename ComputePrecision>
  class Detector;

  template <typename Derived, typename StoragePrecision, typename ComputePrecision>
  struct ReduceSampledExtrema;

  template <typename Derived, typename StoragePrecision, typename ComputePrecision>
  struct OpenInitialStatuses;

  template <typename Derived, typename StoragePrecision, typename ComputePrecision>
  struct ClearFaces;

  template <typename Derived, typename StoragePrecision, typename ComputePrecision>
  struct WriteExtremaOntoFaces;

  template <typename Derived, typename StoragePrecision, typename ComputePrecision>
  struct OpenStep;

  template <typename Derived, typename StoragePrecision, typename ComputePrecision>
  struct ReduceReferenceExtrema;

  template <typename Derived, typename StoragePrecision, typename ComputePrecision>
  struct MergeNeighbourExtrema;

  struct JudgedCells;

  template <typename Derived, typename StoragePrecision, typename ComputePrecision>
  struct JudgeCandidates;

  template <typename Derived, typename ComputePrecision>
  struct SpreadStatuses;

  struct WriteStatusesOntoFaces;

  struct SubcellSchemeStatistics;

  struct SubcellSchemeStatisticsReduction;

  INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getFirstCellOfBlock(int block, int numberOfBlocks, int numberOfCells);

  struct CountCellsOnSubcellScheme;

  struct ListCellsOnSubcellScheme;

  struct InterpolateStatusHalves;

  struct RestrictStatusHalves;

  template <typename Derived, typename StoragePrecision, typename ComputePrecision>
  struct InterpolateExtremaHalves;

  template <typename Derived, typename StoragePrecision, typename ComputePrecision>
  struct RestrictExtremaHalves;

  struct StatusTransfer;
} // namespace exahype2::dg::limiting

TARGET_DECLARE
template <typename Derived, typename ComputePrecision>
class exahype2::dg::limiting::Detector final {
public:
  using Scheme = exahype2::dg::limiting::SubcellScheme<Derived, ComputePrecision>;

  static constexpr int  NumberOfObservables      = Derived::NumberOfObservables;
  static constexpr bool UsesMaximumPrinciple     = NumberOfObservables > 0;
  static constexpr int  ExtremaPerCell           = UsesMaximumPrinciple ? 2 * NumberOfObservables : 2;
  static constexpr int  ExtremaSetsPerHalfFace   = DIMENSIONS == 2 ? 2 : 4;
  static constexpr int  ExtremaValuesPerHalfFace = ExtremaSetsPerHalfFace * ExtremaPerCell;
  static constexpr int  ExtremaValuesPerFace     = 2 * ExtremaValuesPerHalfFace;
  static constexpr int  StatusValuesPerFace      = 2;
  static constexpr int  MaxSamplesPerAxis =
    Scheme::SubcellsPerAxis > Scheme::NodesPerAxis ? Scheme::SubcellsPerAxis : Scheme::NodesPerAxis;
  static constexpr int MaxNumberOfSampleValues    = peano4::power(MaxSamplesPerAxis, DIMENSIONS) * Scheme::NumberOfData;
  static constexpr int ScratchValuesPerProjection = MaxNumberOfSampleValues
    + exahype2::dg::getNumberOfScratchValuesOfTensorProduct<
                                                      DIMENSIONS,
                                                      Scheme::NodesPerAxis,
                                                      MaxSamplesPerAxis,
                                                      Scheme::NumberOfData
    >();
  static constexpr int CellsPerBatch = tarch::accelerator::ThreadsPerWarp;

  [[nodiscard]] static INLINE_METHOD int getThreadsPerTeam();
  [[nodiscard]] static INLINE_METHOD int getNumberOfTeams(int numberOfWorkItems);
  [[nodiscard]] static INLINE_METHOD constexpr int getTeamScratchBytes();
  [[nodiscard]] static INLINE_METHOD constexpr int getScratchValuesPerTeam(int threadsPerTeam);
  [[nodiscard]] static INLINE_METHOD constexpr int getExtremaScratchValuesPerTeam(int threadsPerTeam);

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void openInitialStatusInTeam(
    tarch::accelerator::TeamHandle             team,
    int* NOALIAS                               status,
    const StoragePrecision* NOALIAS            nodes,
    const StoragePrecision* NOALIAS            sampledExtrema,
    const StoragePrecision* NOALIAS            nodesToLobatto,
    const StoragePrecision* NOALIAS            nodesToSubcells,
    StoragePrecision                           relaxationParameter,
    StoragePrecision                           differencesScaling,
    StoragePrecision* NOALIAS                  scratch,
    const typename Derived::RuntimeParameters& parameters
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void reduceSampledExtrema(
    StoragePrecision* NOALIAS                  extrema,
    const StoragePrecision* NOALIAS            subcells,
    const typename Derived::RuntimeParameters& parameters
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void openStep(
    int* NOALIAS                    status,
    const StoragePrecision* NOALIAS solution,
    StoragePrecision* NOALIAS       previousSolution
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void clearExtrema(StoragePrecision* NOALIAS extrema);

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void widenExtrema(
    StoragePrecision* NOALIAS       extrema,
    const StoragePrecision* NOALIAS other
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void reduceExtremaInTeam(
    tarch::accelerator::TeamHandle             team,
    StoragePrecision* NOALIAS                  extrema,
    const StoragePrecision* NOALIAS            nodes,
    const StoragePrecision* NOALIAS            nodesToLobatto,
    const StoragePrecision* NOALIAS            nodesToSubcells,
    StoragePrecision* NOALIAS                  scratch,
    const typename Derived::RuntimeParameters& parameters
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD exahype2::dg::MaxEigenvalueStatistics judgeCandidateInTeam(
    tarch::accelerator::TeamHandle               team,
    int* NOALIAS                                 status,
    int* const                                   ownStatusHalves[peano4::FacesPerCell],
    const StoragePrecision* NOALIAS              candidate,
    int                                          cellOfBatch,
    const StoragePrecision* NOALIAS              referenceExtrema,
    const StoragePrecision* NOALIAS              nodesToLobatto,
    const StoragePrecision* NOALIAS              nodesToSubcells,
    const StoragePrecision* NOALIAS              quadraturePoints,
    StoragePrecision                             relaxationParameter,
    StoragePrecision                             differencesScaling,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    StoragePrecision* NOALIAS                    candidateExtrema,
    StoragePrecision* NOALIAS                    scratch,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void projectCandidateOfBatchInTeam(
    tarch::accelerator::TeamHandle  team,
    const StoragePrecision* NOALIAS candidate,
    const StoragePrecision* NOALIAS nodesToSubcells,
    int                             cellOfBatch,
    StoragePrecision* NOALIAS       scratch
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void admitCandidateOfBatch(
    tarch::accelerator::TeamHandle               team,
    const StoragePrecision* NOALIAS              candidate,
    int                                          cellOfBatch,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    const StoragePrecision* NOALIAS              scratch,
    const typename Derived::RuntimeParameters&   parameters
  );

  static INLINE_METHOD GPU_CALLABLE_METHOD void spreadStatus(
    int* NOALIAS     status,
    const int* const neighbourStatusHalves[peano4::FacesPerCell]
  );

private:
  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void openInitialStatus(
    int* NOALIAS                               status,
    const StoragePrecision* NOALIAS            nodes,
    const StoragePrecision* NOALIAS            sampledExtrema,
    const StoragePrecision* NOALIAS            nodesToLobatto,
    const StoragePrecision* NOALIAS            nodesToSubcells,
    StoragePrecision                           relaxationParameter,
    StoragePrecision                           differencesScaling,
    const typename Derived::RuntimeParameters& parameters
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void openInitialStatusWithThreadsOfTeam(
    tarch::accelerator::TeamHandle             team,
    int* NOALIAS                               status,
    const StoragePrecision* NOALIAS            nodes,
    const StoragePrecision* NOALIAS            sampledExtrema,
    const StoragePrecision* NOALIAS            nodesToLobatto,
    const StoragePrecision* NOALIAS            nodesToSubcells,
    StoragePrecision                           relaxationParameter,
    StoragePrecision                           differencesScaling,
    StoragePrecision* NOALIAS                  scratch,
    const typename Derived::RuntimeParameters& parameters
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void reduceExtrema(
    StoragePrecision* NOALIAS                  extrema,
    const StoragePrecision* NOALIAS            nodes,
    const StoragePrecision* NOALIAS            nodesToLobatto,
    const StoragePrecision* NOALIAS            nodesToSubcells,
    const typename Derived::RuntimeParameters& parameters
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void reduceExtremaWithThreadsOfTeam(
    tarch::accelerator::TeamHandle             team,
    StoragePrecision* NOALIAS                  extrema,
    const StoragePrecision* NOALIAS            nodes,
    const StoragePrecision* NOALIAS            nodesToLobatto,
    const StoragePrecision* NOALIAS            nodesToSubcells,
    StoragePrecision* NOALIAS                  scratch,
    const typename Derived::RuntimeParameters& parameters
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD exahype2::dg::MaxEigenvalueStatistics judgeCandidate(
    int* NOALIAS                                 status,
    int* const                                   ownStatusHalves[peano4::FacesPerCell],
    const StoragePrecision* NOALIAS              candidate,
    const StoragePrecision* NOALIAS              referenceExtrema,
    const StoragePrecision* NOALIAS              nodesToLobatto,
    const StoragePrecision* NOALIAS              nodesToSubcells,
    const StoragePrecision* NOALIAS              quadraturePoints,
    StoragePrecision                             relaxationParameter,
    StoragePrecision                             differencesScaling,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    StoragePrecision* NOALIAS                    candidateExtrema,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD exahype2::dg::MaxEigenvalueStatistics judgeCandidateWithThreadsOfTeam(
    tarch::accelerator::TeamHandle               team,
    int* NOALIAS                                 status,
    int* const                                   ownStatusHalves[peano4::FacesPerCell],
    const StoragePrecision* NOALIAS              candidate,
    int                                          cellOfBatch,
    const StoragePrecision* NOALIAS              referenceExtrema,
    const StoragePrecision* NOALIAS              nodesToLobatto,
    const StoragePrecision* NOALIAS              quadraturePoints,
    StoragePrecision                             relaxationParameter,
    StoragePrecision                             differencesScaling,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    StoragePrecision* NOALIAS                    candidateExtrema,
    StoragePrecision* NOALIAS                    scratch,
    const typename Derived::RuntimeParameters&   parameters
  );

  static INLINE_METHOD GPU_CALLABLE_METHOD void writeInitialStatus(int* NOALIAS status, bool wasTroubled);

  template <typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD bool interpolantOscillates(
    const StoragePrecision* NOALIAS            nodes,
    const StoragePrecision* NOALIAS            sampledExtrema,
    const StoragePrecision* NOALIAS            nodesToLobatto,
    const StoragePrecision* NOALIAS            nodesToSubcells,
    StoragePrecision                           relaxationParameter,
    StoragePrecision                           differencesScaling,
    const typename Derived::RuntimeParameters& parameters
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void reduceObservableExtrema(
    StoragePrecision* NOALIAS                  extrema,
    const StoragePrecision* NOALIAS            states,
    int                                        numberOfStates,
    const typename Derived::RuntimeParameters& parameters
  );

  template <int SamplesPerAxis, typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void reduceProjectedObservableExtrema(
    StoragePrecision* NOALIAS                  extrema,
    const StoragePrecision* NOALIAS            nodes,
    const StoragePrecision* NOALIAS            samplingMatrix,
    const typename Derived::RuntimeParameters& parameters
  );

  template <int SamplesPerAxis, typename StoragePrecision, typename Visitor>
  static INLINE_METHOD GPU_CALLABLE_METHOD void forEachProjectedState(
    const StoragePrecision* NOALIAS nodes,
    const StoragePrecision* NOALIAS samplingMatrix,
    const Visitor&                  visitor
  );

  template <int SamplesPerAxis, typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void project(
    const StoragePrecision* NOALIAS nodes,
    const StoragePrecision* NOALIAS samplingMatrix,
    StoragePrecision* NOALIAS       samples
  );

  template <int SamplesPerAxis, typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void projectInTeam(
    tarch::accelerator::TeamHandle  team,
    const StoragePrecision* NOALIAS nodes,
    const StoragePrecision* NOALIAS samplingMatrix,
    StoragePrecision* NOALIAS       samples,
    StoragePrecision* NOALIAS       scratch
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void mergeExtremaOfTeam(
    tarch::accelerator::TeamHandle team,
    StoragePrecision* NOALIAS      extrema,
    StoragePrecision* NOALIAS      teamExtrema
  );

  template <typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD StoragePrecision mergeMinimum(
    StoragePrecision left,
    StoragePrecision right
  );

  template <typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD StoragePrecision mergeMaximum(
    StoragePrecision left,
    StoragePrecision right
  );

  template <typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD bool isPhysicallyAdmissible(
    const StoragePrecision* NOALIAS              nodes,
    const StoragePrecision* NOALIAS              subcells,
    const StoragePrecision* NOALIAS              lobattoSamples,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD bool isPhysicallyAdmissibleOnNodesAndSubcells(
    const StoragePrecision* NOALIAS              nodes,
    const StoragePrecision* NOALIAS              subcells,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD bool satisfiesMaximumPrinciple(
    const StoragePrecision* NOALIAS            candidate,
    const StoragePrecision* NOALIAS            candidateSubcells,
    const StoragePrecision* NOALIAS            referenceExtrema,
    const StoragePrecision* NOALIAS            lobattoSamples,
    StoragePrecision                           relaxationParameter,
    StoragePrecision                           differencesScaling,
    StoragePrecision* NOALIAS                  candidateExtrema,
    const typename Derived::RuntimeParameters& parameters
  );

  template <typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD bool satisfiesRelaxedMaximumPrinciple(
    const StoragePrecision* NOALIAS            candidateExtrema,
    const StoragePrecision* NOALIAS            referenceExtrema,
    StoragePrecision                           relaxationParameter,
    StoragePrecision                           differencesScaling,
    const typename Derived::RuntimeParameters& parameters
  );

  template <typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD StoragePrecision getRelaxationParameterOfObservable(
    int                                        observable,
    StoragePrecision                           relaxationParameter,
    const typename Derived::RuntimeParameters& parameters
  );

  template <typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD bool satisfiesDiscreteMaximumPrinciple(
    StoragePrecision candidateMinimum,
    StoragePrecision candidateMaximum,
    StoragePrecision referenceMinimum,
    StoragePrecision referenceMaximum,
    StoragePrecision relaxationParameter,
    StoragePrecision differencesScaling
  );

  template <typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD StoragePrecision quantiseObservableExtremum(
    StoragePrecision extremum
  );

  template <typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD exahype2::dg::MaxEigenvalueStatistics candidateEigenvalues(
    const StoragePrecision* NOALIAS              candidate,
    const StoragePrecision* NOALIAS              quadraturePoints,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    const typename Derived::RuntimeParameters&   parameters
  );
};

template <typename Derived, typename StoragePrecision, typename ComputePrecision>
struct exahype2::dg::limiting::ReduceSampledExtrema final {
  using Kernel   = exahype2::dg::limiting::Detector<Derived, ComputePrecision>;
  using CellPool = tarch::accelerator::ChunkedMemoryPool<StoragePrecision>;

  peano4::CellConnectivity            cellConnectivity{};
  typename CellPool::ConstView        subcells{};
  typename CellPool::View             referenceExtrema{};
  typename Derived::RuntimeParameters parameters{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int entry) const;
};

template <typename Derived, typename StoragePrecision, typename ComputePrecision>
struct exahype2::dg::limiting::OpenInitialStatuses final {
  using Kernel     = exahype2::dg::limiting::Detector<Derived, ComputePrecision>;
  using CellPool   = tarch::accelerator::ChunkedMemoryPool<StoragePrecision>;
  using StatusPool = tarch::accelerator::ChunkedMemoryPool<int>;

  peano4::CellConnectivity            cellConnectivity{};
  int                                 numberOfTeams{1};
  typename CellPool::ConstView        nodes{};
  typename CellPool::ConstView        sampledExtrema{};
  typename StatusPool::View           statuses{};
  const StoragePrecision*             nodesToLobatto{nullptr};
  const StoragePrecision*             nodesToSubcells{nullptr};
  StoragePrecision                    relaxationParameter{0};
  StoragePrecision                    differencesScaling{0};
  StoragePrecision*                   scratch{nullptr};
  int                                 scratchValuesPerTeam{0};
  typename Derived::RuntimeParameters parameters{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int entry, tarch::accelerator::TeamHandle team) const;
};

template <typename Derived, typename StoragePrecision, typename ComputePrecision>
struct exahype2::dg::limiting::ClearFaces final {
  using Kernel     = exahype2::dg::limiting::Detector<Derived, ComputePrecision>;
  using CellPool   = tarch::accelerator::ChunkedMemoryPool<StoragePrecision>;
  using StatusPool = tarch::accelerator::ChunkedMemoryPool<int>;

  typename StatusPool::View faceStatuses{};
  typename CellPool::View   extremaFaces{};
  typename CellPool::View   subcellHalo{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int face) const;
};

template <typename Derived, typename StoragePrecision, typename ComputePrecision>
struct exahype2::dg::limiting::WriteExtremaOntoFaces final {
  using Kernel   = exahype2::dg::limiting::Detector<Derived, ComputePrecision>;
  using CellPool = tarch::accelerator::ChunkedMemoryPool<StoragePrecision>;

  peano4::CellConnectivity     cellConnectivity{};
  typename CellPool::ConstView referenceExtrema{};
  typename CellPool::View      extremaFaces{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int entry) const;
  INLINE_METHOD GPU_CALLABLE_METHOD void writeCell(int slot) const;
};

template <typename Derived, typename StoragePrecision, typename ComputePrecision>
struct exahype2::dg::limiting::OpenStep final {
  using Kernel     = exahype2::dg::limiting::Detector<Derived, ComputePrecision>;
  using CellPool   = tarch::accelerator::ChunkedMemoryPool<StoragePrecision>;
  using StatusPool = tarch::accelerator::ChunkedMemoryPool<int>;

  peano4::CellConnectivity     cellConnectivity{};
  typename CellPool::ConstView solution{};
  typename CellPool::View      previousSolution{};
  typename StatusPool::View    statuses{};
  typename CellPool::ConstView referenceExtrema{};
  typename CellPool::View      extremaFaces{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int entry) const;
};

template <typename Derived, typename StoragePrecision, typename ComputePrecision>
struct exahype2::dg::limiting::ReduceReferenceExtrema final {
  using Kernel   = exahype2::dg::limiting::Detector<Derived, ComputePrecision>;
  using CellPool = tarch::accelerator::ChunkedMemoryPool<StoragePrecision>;

  tarch::Span<const int>              cells{};
  int                                 numberOfTeams{1};
  typename CellPool::ConstView        solution{};
  typename CellPool::View             referenceExtrema{};
  const StoragePrecision*             nodesToLobatto{nullptr};
  const StoragePrecision*             nodesToSubcells{nullptr};
  StoragePrecision*                   scratch{nullptr};
  int                                 scratchValuesPerTeam{0};
  typename Derived::RuntimeParameters parameters{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int entry, tarch::accelerator::TeamHandle team) const;
};

template <typename Derived, typename StoragePrecision, typename ComputePrecision>
struct exahype2::dg::limiting::MergeNeighbourExtrema final {
  using Kernel   = exahype2::dg::limiting::Detector<Derived, ComputePrecision>;
  using CellPool = tarch::accelerator::ChunkedMemoryPool<StoragePrecision>;

  peano4::CellConnectivity cellConnectivity{};
  tarch::Span<const int>   cells{};
  typename CellPool::View  referenceExtrema{};
  typename CellPool::View  extremaFaces{};
  int                      round{1};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int entry) const;

private:
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr StoragePrecision* getSet(
    int  slot,
    int  faceNumber,
    bool isOwnHalf,
    int  set
  ) const;

  INLINE_METHOD GPU_CALLABLE_METHOD void widenAlongAxis(StoragePrecision* extrema, int slot, int axis, int set) const;

  INLINE_METHOD GPU_CALLABLE_METHOD void writeAlongAxis(
    const StoragePrecision* extrema,
    int                     slot,
    int                     axis,
    int                     set
  ) const;
};

struct exahype2::dg::limiting::JudgedCells final {
  using ValueType = exahype2::dg::limiting::JudgedCells;

  exahype2::dg::MaxEigenvalueStatistics statistics{};
  int                                   numberOfRecomputedCells{0};
  int                                   numberOfTroubledCells{0};

  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD constexpr ValueType identity();
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD constexpr ValueType combine(ValueType left, ValueType right);
};

template <typename Derived, typename StoragePrecision, typename ComputePrecision>
struct exahype2::dg::limiting::JudgeCandidates final {
  using Kernel     = exahype2::dg::limiting::Detector<Derived, ComputePrecision>;
  using CellPool   = tarch::accelerator::ChunkedMemoryPool<StoragePrecision>;
  using StatusPool = tarch::accelerator::ChunkedMemoryPool<int>;

  peano4::CellConnectivity            cellConnectivity{};
  int                                 numberOfTeams{1};
  typename CellPool::ConstView        candidates{};
  typename StatusPool::View           statuses{};
  typename StatusPool::View           faceStatuses{};
  typename CellPool::View             referenceExtrema{};
  typename CellPool::ConstView        extremaFaces{};
  const StoragePrecision*             nodesToLobatto{nullptr};
  const StoragePrecision*             nodesToSubcells{nullptr};
  const StoragePrecision*             quadraturePoints{nullptr};
  StoragePrecision                    relaxationParameter{0};
  StoragePrecision                    differencesScaling{0};
  double                              timeStamp{0.0};
  double                              timeStepSize{0.0};
  StoragePrecision*                   scratch{nullptr};
  int                                 scratchValuesPerTeam{0};
  typename Derived::RuntimeParameters parameters{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(
    int                                  entry,
    tarch::accelerator::TeamHandle       team,
    exahype2::dg::limiting::JudgedCells& accumulator
  ) const;

private:
  INLINE_METHOD GPU_CALLABLE_METHOD void admitBatchWithThreadsOfTeam(
    tarch::accelerator::TeamHandle team,
    int                            firstCell,
    int                            numberOfCells,
    StoragePrecision*              chunk
  ) const;

  INLINE_METHOD GPU_CALLABLE_METHOD exahype2::dg::limiting::JudgedCells judgeCell(
    tarch::accelerator::TeamHandle team,
    int                            slot,
    int                            cellOfBatch,
    StoragePrecision*              chunk
  ) const;
};

template <typename Derived, typename ComputePrecision>
struct exahype2::dg::limiting::SpreadStatuses final {
  using Kernel     = exahype2::dg::limiting::Detector<Derived, ComputePrecision>;
  using StatusPool = tarch::accelerator::ChunkedMemoryPool<int>;

  peano4::CellConnectivity       cellConnectivity{};
  tarch::Span<const int>         cells{};
  typename StatusPool::View      statuses{};
  typename StatusPool::ConstView faceStatuses{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int entry) const;
};

struct exahype2::dg::limiting::WriteStatusesOntoFaces final {
  using StatusPool = tarch::accelerator::ChunkedMemoryPool<int>;

  peano4::CellConnectivity       cellConnectivity{};
  typename StatusPool::ConstView statuses{};
  typename StatusPool::View      faceStatuses{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int entry) const;
};

struct exahype2::dg::limiting::SubcellSchemeStatistics final {
  int numberOfCellsOnSubcellScheme{0};
  int numberOfRecomputedCells{0};
  int numberOfLocalRecomputedCells{0};
  int numberOfTroubledCells{0};
};

struct exahype2::dg::limiting::SubcellSchemeStatisticsReduction final {
  using ValueType = exahype2::dg::limiting::SubcellSchemeStatistics;

  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD constexpr ValueType identity();
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD constexpr ValueType combine(ValueType left, ValueType right);
};

struct exahype2::dg::limiting::CountCellsOnSubcellScheme final {
  using StatusPool = tarch::accelerator::ChunkedMemoryPool<int>;

  peano4::CellConnectivity                         cellConnectivity{};
  StatusPool::ConstView                            statuses{};
  int                                              numberOfBlocks{0};
  int                                              numberOfLocalCells{0};
  exahype2::dg::limiting::SubcellSchemeStatistics* statisticsOfBlocks{nullptr};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(
    int                                              block,
    exahype2::dg::limiting::SubcellSchemeStatistics& accumulator
  ) const;
};

struct exahype2::dg::limiting::ListCellsOnSubcellScheme final {
  using StatusPool = tarch::accelerator::ChunkedMemoryPool<int>;

  peano4::CellConnectivity                               cellConnectivity{};
  StatusPool::ConstView                                  statuses{};
  int                                                    numberOfBlocks{0};
  const exahype2::dg::limiting::SubcellSchemeStatistics* statisticsOfBlocks{nullptr};
  int*                                                   cellsOnSubcellScheme{nullptr};
  int*                                                   recomputedCells{nullptr};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int block) const;
};

struct exahype2::dg::limiting::InterpolateStatusHalves final {
  using StatusPool = tarch::accelerator::ChunkedMemoryPool<int>;

  StatusPool::View faceStatuses{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(const peano4::LevelJump& levelJump) const;
};

struct exahype2::dg::limiting::RestrictStatusHalves final {
  using StatusPool = tarch::accelerator::ChunkedMemoryPool<int>;

  StatusPool::View faceStatuses{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(const peano4::LevelJump& levelJump) const;
};

template <typename Derived, typename StoragePrecision, typename ComputePrecision>
struct exahype2::dg::limiting::InterpolateExtremaHalves final {
  using Kernel   = exahype2::dg::limiting::Detector<Derived, ComputePrecision>;
  using CellPool = tarch::accelerator::ChunkedMemoryPool<StoragePrecision>;

  typename CellPool::View extremaFaces{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(const peano4::LevelJump& levelJump) const;
};

template <typename Derived, typename StoragePrecision, typename ComputePrecision>
struct exahype2::dg::limiting::RestrictExtremaHalves final {
  using Kernel   = exahype2::dg::limiting::Detector<Derived, ComputePrecision>;
  using CellPool = tarch::accelerator::ChunkedMemoryPool<StoragePrecision>;

  typename CellPool::View extremaFaces{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(const peano4::LevelJump& levelJump) const;
};

struct exahype2::dg::limiting::StatusTransfer final {
  using StatusPool = tarch::accelerator::ChunkedMemoryPool<int>;

  static constexpr int WorkItemsPerChunk      = exahype2::dg::limiting::NumberOfStatusEntries;
  static constexpr int PreparedValuesPerChunk = 0;

  StatusPool::ConstView source{};

  INLINE_METHOD GPU_CALLABLE_METHOD void copy(int slot, int* target, int itemOfChunk) const;

  INLINE_METHOD GPU_CALLABLE_METHOD void interpolateFromParent(
    int           parentSlot,
    int*          target,
    int           childPosition,
    int           itemOfChunk,
    const double* prepared
  ) const;

  INLINE_METHOD GPU_CALLABLE_METHOD void restrictFromChildren(
    const int*    childSlots,
    int*          target,
    int           itemOfChunk,
    const double* prepared
  ) const;
};
TARGET_DECLARE_END

#include "exahype2/dg/limiting/Detector.cpph"
