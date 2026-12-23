// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "exahype/dg/Basis.h"
#include "exahype/dg/ader/LinearPredictor.h"
#include "exahype/dg/ader/NonlinearPredictor.h"
#include "exahype/dg/ader/TeamWorkers.h"
#include "peano/CellConnectivity.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/Span.h"
#include "tarch/accelerator/ChunkedMemoryPool.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/accelerator/ParallelFor.h"
#include "tarch/la/Vector.h"

namespace exahype::dg::ader {
  template <typename Derived, typename ComputePrecision>
  class Predictor;

  struct PredictionCounts;

  template <typename Derived, typename StoragePrecision, typename ComputePrecision, typename DivergenceMarks>
  struct PredictCells;
} // namespace exahype::dg::ader

TARGET_DECLARE
/**
 * The predictor phase of one cell of an ADER-DG solver. Derived::IsLinear selects LinearPredictor
 * or NonlinearPredictor.
 */
template <typename Derived, typename ComputePrecision>
class exahype::dg::ader::Predictor final {
public:
  using CellLayout = exahype::dg::PaddedLayout<Derived>;
  using Tables     = exahype::dg::BasisTables<ComputePrecision>;
  using Linear     = exahype::dg::ader::LinearPredictor<Derived, ComputePrecision>;
  using Nonlinear  = exahype::dg::ader::NonlinearPredictor<Derived, ComputePrecision>;

  static constexpr int ScratchSize = Derived::IsLinear ? Linear::Scratch::Size : Nonlinear::Scratch::Size;

  /**
   * True if predict() writes the face fluxes.
   */
  static constexpr bool WritesFaceFluxes = not Derived::IsLinear or Linear::WritesFaceFluxes;

  [[nodiscard]] static INLINE_METHOD int getTeamThreads();
  [[nodiscard]] static INLINE_METHOD int getThreadsPerCell();
  [[nodiscard]] static INLINE_METHOD int getNumberOfTeams(int cells);
  [[nodiscard]] static INLINE_METHOD int getNumberOfScratchChunks(int cells);
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD int getTeamScratchBytes(int teamThreads);

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD int predict(
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    ComputePrecision* const*                     faceStates,
    ComputePrecision* const*                     faceFluxes,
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
    const exahype::dg::ader::TeamWorkers&       workers,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    ComputePrecision* const*                     faceStates,
    ComputePrecision* const*                     faceFluxes,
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
    const exahype::dg::ader::TeamWorkers& workers = exahype::dg::ader::TeamWorkers{}
  );
};

/**
 * The numbers of cells of one predictor sweep whose Picard iteration diverged or stopped at its
 * sweep limit, and the smallest slot of a diverged cell. firstDivergedCell is -1 without a diverged
 * cell.
 */
struct exahype::dg::ader::PredictionCounts final {
  using ValueType = exahype::dg::ader::PredictionCounts;

  int divergedCells{0};
  int unconvergedCells{0};
  int firstDivergedCell{-1};

  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD ValueType identity();
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD ValueType combine(ValueType left, ValueType right);
};

/**
 * Runs the predictor of every listed cell on teams with threadsPerCell threads per cell. With a
 * limiter, DivergenceMarks is its status view and a cell whose Picard iteration diverged or
 * stopped at its sweep limit marks itself there. Without a limiter, DivergenceMarks is an empty
 * type and the reduction counts those cells.
 */
template <typename Derived, typename StoragePrecision, typename ComputePrecision, typename DivergenceMarks>
struct exahype::dg::ader::PredictCells final {
  using Kernel     = exahype::dg::ader::Predictor<Derived, ComputePrecision>;
  using CellLayout = typename Kernel::CellLayout;

  static constexpr bool HasLimiter = not std::is_empty_v<DivergenceMarks>;

  using CellPool  = tarch::accelerator::ChunkedMemoryPool<StoragePrecision>;
  using StatePool = tarch::accelerator::ChunkedMemoryPool<ComputePrecision>;
  using FluxPool  = tarch::accelerator::ChunkedMemoryPool<ComputePrecision>;

  peano::CellConnectivity                    cellConnectivity{};
  tarch::Span<const int>                     cells{};
  int                                        numberOfTeams{1};
  int                                        threadsPerCell{1};
  typename CellPool::View                    solution{};
  typename StatePool::View                   faceStates{};
  typename FluxPool::View                    faceFluxes{};
  DivergenceMarks                            divergenceMarks{};
  exahype::dg::BasisTables<ComputePrecision> tables{};
  const double*                              pointSourceLocations{nullptr};
  double                                     timeStamp{0.0};
  double                                     timeStepSize{0.0};
  ComputePrecision*                          scratch{nullptr};
  typename Derived::RuntimeParameters        parameters{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(
    int                                   entry,
    tarch::accelerator::TeamHandle        team,
    exahype::dg::ader::PredictionCounts& accumulator
  ) const;
};
TARGET_DECLARE_END

#include "exahype/dg/ader/Predictor.cpph"
