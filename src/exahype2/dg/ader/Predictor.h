// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "exahype2/dg/Basis.h"
#include "exahype2/dg/ader/LinearPredictor.h"
#include "exahype2/dg/ader/NonlinearPredictor.h"
#include "exahype2/dg/ader/TeamWorkers.h"
#include "peano4/CellConnectivity.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/Span.h"
#include "tarch/accelerator/ChunkedMemoryPool.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/accelerator/ParallelFor.h"
#include "tarch/la/Vector.h"

namespace exahype2::dg::ader {
  template <typename Derived, typename ComputePrecision>
  class Predictor;

  struct PredictionStatistics;

  template <typename Derived, typename StoragePrecision, typename ComputePrecision, typename DivergenceMarks>
  struct PredictCells;
} // namespace exahype2::dg::ader

TARGET_DECLARE
template <typename Derived, typename ComputePrecision>
class exahype2::dg::ader::Predictor final {
public:
  using CellLayout = exahype2::dg::PaddedLayout<Derived>;
  using Tables     = exahype2::dg::BasisTables<ComputePrecision>;
  using Linear     = exahype2::dg::ader::LinearPredictor<Derived, ComputePrecision>;
  using Nonlinear  = exahype2::dg::ader::NonlinearPredictor<Derived, ComputePrecision>;

  static constexpr int ScratchSize = Derived::IsLinear ? Linear::Scratch::Size : Nonlinear::Scratch::Size;

  static constexpr bool WritesFaceFluxes = not Derived::IsLinear or Linear::WritesFaceFluxes;

  [[nodiscard]] static INLINE_METHOD int getThreadsPerTeam();
  [[nodiscard]] static INLINE_METHOD int getThreadsPerCell();
  [[nodiscard]] static INLINE_METHOD int getNumberOfTeams(int numberOfCells);
  [[nodiscard]] static INLINE_METHOD int getNumberOfScratchChunks(int numberOfCells);
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getTeamScratchBytes(int threadsPerTeam);

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD int predict(
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    const tarch::la::Vector<DIMENSIONS, double>& domainOffset,
    const tarch::la::Vector<DIMENSIONS, double>& domainSize,
    ComputePrecision* const*                     stateHalves,
    ComputePrecision* const*                     fluxHalves,
    StoragePrecision* NOALIAS                    cellState,
    const double* NOALIAS                        pointSourceLocations,
    ComputePrecision* NOALIAS                    scratch,
    const Tables&                                tables,
    double                                       timeStamp,
    double                                       timeStepSize,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD int predictInTeam(
    const exahype2::dg::ader::TeamWorkers&       workers,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    const tarch::la::Vector<DIMENSIONS, double>& domainOffset,
    const tarch::la::Vector<DIMENSIONS, double>& domainSize,
    ComputePrecision* const*                     stateHalves,
    ComputePrecision* const*                     fluxHalves,
    StoragePrecision* NOALIAS                    cellState,
    const double* NOALIAS                        pointSourceLocations,
    ComputePrecision* NOALIAS                    scratch,
    const Tables&                                tables,
    double                                       timeStamp,
    double                                       timeStepSize,
    const typename Derived::RuntimeParameters&   parameters
  );

private:
  template <bool AccumulatesFlux, bool AccumulatesSource, typename StoragePrecision, typename SourceOfNode>
  static INLINE_METHOD GPU_CALLABLE_METHOD void subtractTimeAveragedVolumeIntegral(
    StoragePrecision* NOALIAS              cellState,
    ComputePrecision* NOALIAS              timeAveragedFlux,
    const SourceOfNode&                    sourceOfNode,
    double                                 timeStepSize,
    const exahype2::dg::ader::TeamWorkers& workers = exahype2::dg::ader::TeamWorkers{}
  );
};

struct exahype2::dg::ader::PredictionStatistics final {
  using ValueType = exahype2::dg::ader::PredictionStatistics;

  int numberOfDivergedCells{0};
  int numberOfUnconvergedCells{0};
  int firstDivergedCell{-1};

  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD constexpr ValueType identity();
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD constexpr ValueType combine(ValueType left, ValueType right);
};

template <typename Derived, typename StoragePrecision, typename ComputePrecision, typename DivergenceMarks>
struct exahype2::dg::ader::PredictCells final {
  using Kernel     = exahype2::dg::ader::Predictor<Derived, ComputePrecision>;
  using CellLayout = typename Kernel::CellLayout;

  static constexpr bool HasLimiter = not std::is_empty_v<DivergenceMarks>;

  using CellPool  = tarch::accelerator::ChunkedMemoryPool<StoragePrecision>;
  using StatePool = tarch::accelerator::ChunkedMemoryPool<ComputePrecision>;
  using FluxPool  = tarch::accelerator::ChunkedMemoryPool<ComputePrecision>;

  peano4::CellConnectivity                    cellConnectivity{};
  tarch::Span<const int>                      cells{};
  int                                         numberOfTeams{1};
  int                                         threadsPerCell{1};
  typename CellPool::View                     solution{};
  typename StatePool::View                    faceStates{};
  typename FluxPool::View                     faceFluxes{};
  DivergenceMarks                             divergenceMarks{};
  exahype2::dg::BasisTables<ComputePrecision> tables{};
  const double*                               pointSourceLocations{nullptr};
  double                                      timeStamp{0.0};
  double                                      timeStepSize{0.0};
  ComputePrecision*                           scratch{nullptr};
  typename Derived::RuntimeParameters         parameters{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(
    int                                       entry,
    tarch::accelerator::TeamHandle            team,
    exahype2::dg::ader::PredictionStatistics& accumulator
  ) const;
};
TARGET_DECLARE_END

#include "exahype2/dg/ader/Predictor.cpph"
