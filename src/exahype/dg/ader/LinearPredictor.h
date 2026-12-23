// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "exahype/dg/Basis.h"
#include "exahype/dg/ader/TeamWorkers.h"
#include "exahype/terms/CellPredicate.h"
#include "exahype/terms/Flux.h"
#include "exahype/terms/MaterialParameters.h"
#include "exahype/terms/NonconservativeProduct.h"
#include "exahype/terms/PointSource.h"
#include "exahype/terms/RiemannSolver.h"
#include "exahype/terms/SourceTerm.h"
#include "peano/Constants.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/la/Vector.h"

namespace exahype::dg::ader {
  template <typename Derived, typename ComputePrecision>
  class LinearPredictor;
} // namespace exahype::dg::ader

TARGET_DECLARE
/**
 * The Cauchy-Kovalewski space-time predictor of a linear system. The threads of one cell split its
 * nodes and lines. Every buffer uses the padded strides of exahype::dg::PaddedLayout.
 */
template <typename Derived, typename ComputePrecision>
class exahype::dg::ader::LinearPredictor final {
public:
  using CellLayout = exahype::dg::PaddedLayout<Derived>;
  using Tables     = exahype::dg::BasisTables<ComputePrecision>;

  static constexpr bool EvaluateFlux = exahype::terms::HasFlux<Derived, ComputePrecision>;
  static constexpr bool EvaluateNonconservativeProduct =
    exahype::terms::HasNonconservativeProduct<Derived, ComputePrecision>;
  static constexpr bool EvaluateSource             = exahype::terms::HasSourceTerm<Derived, ComputePrecision>;
  static constexpr bool EvaluateMaterialParameters = exahype::terms::HasMaterialParameters<Derived, ComputePrecision>;
  static constexpr bool EvaluatePointSources       = exahype::terms::HasPointSource<Derived, ComputePrecision>;
  // Point sources enter through the time-averaged flux.
  static constexpr bool AccumulatesFlux   = EvaluateFlux or EvaluateNonconservativeProduct or EvaluatePointSources;
  static constexpr bool AccumulatesSource = EvaluateSource;
  // A Riemann solver of Derived or of a coupling partner reads the face fluxes of the predictor.
  // Only a solver with a cell predicate has a coupling partner.
  static constexpr bool WritesFaceFluxes =
    exahype::terms::HasRiemannSolver<Derived, ComputePrecision> or exahype::terms::HasCellPredicate<Derived>;

  struct Scratch final {
    static constexpr int StateSize             = CellLayout::PaddedNumberOfData * CellLayout::NodesPerCell;
    static constexpr int TimeAveragedStateSize = CellLayout::PaddedNumberOfData * CellLayout::NodesPerCell;
    static constexpr int FluxSize        = DIMENSIONS * CellLayout::NodesPerCell * CellLayout::PaddedNumberOfUnknowns;
    static constexpr int PointSourceSize = EvaluatePointSources
      ? CellLayout::NodesPerAxis * CellLayout::NodesPerCell * CellLayout::PaddedNumberOfUnknowns
      : 0;

    static constexpr int StateOffset             = 0;
    static constexpr int TimeAveragedStateOffset = StateOffset + StateSize;
    static constexpr int FluxOffset              = TimeAveragedStateOffset + TimeAveragedStateSize;
    static constexpr int PointSourceOffset       = FluxOffset + FluxSize;
    static constexpr int Size                    = PointSourceOffset + PointSourceSize;
  };

  template <int NumberOfPointSources>
  static INLINE_METHOD GPU_CALLABLE_METHOD int selectPointSources(
    int (&pointSourceIndices)[NumberOfPointSources],
    const double* NOALIAS                        pointSourceLocations,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void predict(
    ComputePrecision* const NOALIAS              faceStates[peano::FacesPerCell],
    ComputePrecision* const NOALIAS              faceFluxes[peano::FacesPerCell],
    const StoragePrecision* NOALIAS              cellState,
    ComputePrecision* NOALIAS                    scratch,
    const int* NOALIAS                           pointSourceIndices,
    int                                          numberOfPointSources,
    const double* NOALIAS                        pointSourceLocations,
    const Tables&                                tables,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    const typename Derived::RuntimeParameters&   parameters,
    const exahype::dg::ader::TeamWorkers&       workers = exahype::dg::ader::TeamWorkers{}
  );

private:
  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void initialiseState(
    ComputePrecision* NOALIAS              state,
    const StoragePrecision* NOALIAS        cellState,
    const exahype::dg::ader::TeamWorkers& workers = exahype::dg::ader::TeamWorkers{}
  );

  static INLINE_METHOD GPU_CALLABLE_METHOD void evaluatePointSources(
    ComputePrecision* NOALIAS                              pointSourceValues,
    const ComputePrecision* NOALIAS                        state,
    const int* NOALIAS                                     pointSourceIndices,
    int                                                    numberOfPointSources,
    const double* NOALIAS                                  pointSourceLocations,
    const ComputePrecision* NOALIAS                        quadraturePoints,
    const ComputePrecision* NOALIAS                        inverseCellQuadratureWeights,
    const tarch::la::Vector<DIMENSIONS, ComputePrecision>& inverseCellSize,
    const tarch::la::Vector<DIMENSIONS, double>&           cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>&           cellSize,
    double                                                 timeStamp,
    double                                                 timeStepSize,
    const typename Derived::RuntimeParameters&             parameters,
    const exahype::dg::ader::TeamWorkers&                 workers = exahype::dg::ader::TeamWorkers{}
  );

  static INLINE_METHOD GPU_CALLABLE_METHOD void seedTimeAveragedState(
    ComputePrecision* NOALIAS              timeAveragedState,
    const ComputePrecision* NOALIAS        state,
    const exahype::dg::ader::TeamWorkers& workers = exahype::dg::ader::TeamWorkers{}
  );

  static INLINE_METHOD GPU_CALLABLE_METHOD void clearFluxes(
    ComputePrecision* NOALIAS              flux,
    const exahype::dg::ader::TeamWorkers& workers = exahype::dg::ader::TeamWorkers{}
  );

  static INLINE_METHOD GPU_CALLABLE_METHOD void evaluateFlux(
    ComputePrecision* NOALIAS                    flux,
    const ComputePrecision* NOALIAS              state,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    const typename Derived::RuntimeParameters&   parameters,
    const exahype::dg::ader::TeamWorkers&       workers = exahype::dg::ader::TeamWorkers{}
  );

  static INLINE_METHOD GPU_CALLABLE_METHOD void addNonconservativeProduct(
    ComputePrecision* NOALIAS                              flux,
    const ComputePrecision* NOALIAS                        state,
    const ComputePrecision* NOALIAS                        derivativeOperator,
    const tarch::la::Vector<DIMENSIONS, ComputePrecision>& inverseCellSize,
    const tarch::la::Vector<DIMENSIONS, double>&           cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>&           cellSize,
    double                                                 timeStamp,
    double                                                 timeStepSize,
    const typename Derived::RuntimeParameters&             parameters,
    const exahype::dg::ader::TeamWorkers&                 workers = exahype::dg::ader::TeamWorkers{}
  );

  static INLINE_METHOD GPU_CALLABLE_METHOD void applyMaterialParameterMatrix(
    ComputePrecision* NOALIAS                    flux,
    const ComputePrecision* NOALIAS              state,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    const typename Derived::RuntimeParameters&   parameters,
    const exahype::dg::ader::TeamWorkers&       workers = exahype::dg::ader::TeamWorkers{}
  );

  static INLINE_METHOD GPU_CALLABLE_METHOD void overwriteStateWithLinearSource(
    ComputePrecision* NOALIAS                    state,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    const typename Derived::RuntimeParameters&   parameters,
    const exahype::dg::ader::TeamWorkers&       workers = exahype::dg::ader::TeamWorkers{}
  );

  static INLINE_METHOD GPU_CALLABLE_METHOD void addFluxesToTimeDerivative(
    ComputePrecision* NOALIAS              state,
    const ComputePrecision* NOALIAS        flux,
    const exahype::dg::ader::TeamWorkers& workers = exahype::dg::ader::TeamWorkers{}
  );

  static INLINE_METHOD GPU_CALLABLE_METHOD void addPointSourceDerivativeToState(
    ComputePrecision* NOALIAS              state,
    const ComputePrecision* NOALIAS        pointSourceValues,
    const ComputePrecision* NOALIAS        leftFaceCoefficients,
    const ComputePrecision* NOALIAS        derivativeOperator,
    int                                    order,
    double                                 timeStepSize,
    const exahype::dg::ader::TeamWorkers& workers = exahype::dg::ader::TeamWorkers{}
  );

  static INLINE_METHOD GPU_CALLABLE_METHOD void accumulateTimeAveragedState(
    ComputePrecision* NOALIAS              timeAveragedState,
    const ComputePrecision* NOALIAS        state,
    ComputePrecision                       timeAverageFactor,
    const exahype::dg::ader::TeamWorkers& workers = exahype::dg::ader::TeamWorkers{}
  );

  static INLINE_METHOD GPU_CALLABLE_METHOD void addPointSourcesToTimeAveragedFlux(
    ComputePrecision* NOALIAS              timeAveragedFlux,
    const ComputePrecision* NOALIAS        pointSourceValues,
    const ComputePrecision* NOALIAS        quadratureWeights,
    const exahype::dg::ader::TeamWorkers& workers = exahype::dg::ader::TeamWorkers{}
  );

  static INLINE_METHOD GPU_CALLABLE_METHOD void extrapolateToFaces(
    ComputePrecision* const NOALIAS        faceStates[peano::FacesPerCell],
    ComputePrecision* const NOALIAS        faceFluxes[peano::FacesPerCell],
    const ComputePrecision* NOALIAS        timeAveragedState,
    const Tables&                          tables,
    const exahype::dg::ader::TeamWorkers& workers = exahype::dg::ader::TeamWorkers{}
  );
};
TARGET_DECLARE_END

#include "exahype/dg/ader/LinearPredictor.cpph"
