// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "exahype/RefinementRequests.h"
#include "exahype/dg/Kernels.h"
#include "exahype/dg/Solver.h"
#include "exahype/dg/rk/Stages.h"
#include "exahype/plotter/PatchPlotter.h"
#include "exahype/terms/BoundaryConditions.h"
#include "exahype/terms/InitialCondition.h"
#include "exahype/terms/RefinementCriterion.h"
#include "peano/CellConnectivity.h"
#include "peano/Regrid.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/Buffer.h"
#include "tarch/accelerator/ChunkedMemoryPool.h"
#include "tarch/accelerator/MemoryLocation.h"

namespace exahype::dg::rk {
  template <typename Derived, typename StoragePrecision, typename ComputePrecision>
  class Solver;

  template <typename SolverType, typename Storage, typename Compute>
  concept SolverConcept = exahype::terms::HasInitialCondition<SolverType, Storage>
    and exahype::terms::HasBoundaryConditionsWhereNeeded<SolverType, Compute>
    and exahype::terms::HasRefinementCriterion<SolverType, Storage> and requires {
          { SolverType::DGOrder } -> std::convertible_to<int>;
          { SolverType::RungeKuttaOrder } -> std::convertible_to<int>;
          { SolverType::NumberOfUnknowns } -> std::convertible_to<int>;
          { SolverType::NumberOfAuxiliaryVariables } -> std::convertible_to<int>;
          { SolverType::PeriodicBoundaries[0] } -> std::convertible_to<bool>;
        };
} // namespace exahype::dg::rk

/**
 * The Runge-Kutta DG solver family. Every stage writes one estimate per cell and the new solution
 * adds the weighted estimates. Derived also declares RungeKuttaOrder.
 */
template <typename Derived, typename StoragePrecision, typename ComputePrecision>
class exahype::dg::rk::Solver : public exahype::dg::Solver<Derived, StoragePrecision, ComputePrecision> {
public:
  using Base = exahype::dg::Solver<Derived, StoragePrecision, ComputePrecision>;

  template <typename Precision, typename Generated = Derived>
  using Quadrature = typename Generated::template Quadrature<Precision>;
  template <typename Precision, typename Generated = Derived>
  using DGMatrices = typename Generated::template DGMatrices<Precision>;

  using Base::UsesAdaptiveTimeStepping;

  using EstimatePool = tarch::accelerator::ChunkedMemoryPool<ComputePrecision>;

  Solver()                               = delete;
  Solver(const Solver& other)            = delete;
  Solver(Solver&& other)                 = delete;
  Solver& operator=(const Solver& other) = delete;
  Solver& operator=(Solver&& other)      = delete;
  ~Solver()                              = default;

  INLINE_METHOD Solver(
    double                                          timeStepFactor,
    const std::string&                              name,
    const std::vector<exahype::plotter::DataField>& plottedFields
  );

  template <typename RuntimeParameters>
  INLINE_METHOD void allocate(const peano::CellConnectivity& cellConnectivity, const RuntimeParameters& parameters);

  template <typename RuntimeParameters>
  INLINE_METHOD void performTimeStep(
    const peano::CellConnectivity& cellConnectivity,
    exahype::RefinementRequests&   requests,
    const RuntimeParameters&       parameters
  );

  template <typename RuntimeParameters>
  INLINE_METHOD void regrid(
    const peano::CellConnectivity& cellConnectivity,
    const peano::Regrid&           regrid,
    exahype::RefinementRequests&   requests,
    const RuntimeParameters&       parameters
  );

  INLINE_METHOD void release();

  [[nodiscard]] INLINE_METHOD tarch::AllocatedBytes getAllocatedBytes() const;
  [[nodiscard]] INLINE_METHOD double getTimeStepSizeFromCFL() const;
  [[nodiscard]] INLINE_METHOD double getFixedTimeStepSize() const;
  [[nodiscard]] INLINE_METHOD const EstimatePool& getEstimates() const;

private:
  using Stage = exahype::dg::rk::Stage<Derived, ComputePrecision>;

  static constexpr int NumberOfRungeKuttaStages = Stage::Tableau::Stages;

  template <typename RuntimeParameters>
  INLINE_METHOD void openStage(
    const peano::CellConnectivity& cellConnectivity,
    peano::Adjacency               adjacency,
    int                            stage,
    double                         timeStepSize,
    const RuntimeParameters&       parameters
  );

  template <typename RuntimeParameters>
  [[nodiscard]] INLINE_METHOD exahype::dg::MaxEigenvalueStatistics combineFinalState(
    const peano::CellConnectivity& cellConnectivity,
    double                         timeStepSize,
    const RuntimeParameters&       parameters
  );

  INLINE_METHOD void reserveStageScratch(const peano::CellConnectivity& cellConnectivity);

  EstimatePool _estimates{Stage::EstimateValuesPerCell};

  tarch::accelerator::Buffer<ComputePrecision> _stageScratch{tarch::MemoryLocation::Device};
};

#include "exahype/dg/rk/Solver.cpph"
