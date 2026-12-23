// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "exahype/RefinementRequests.h"
#include "exahype/dg/Basis.h"
#include "exahype/dg/Kernels.h"
#include "exahype/dg/Solver.h"
#include "exahype/dg/ader/Corrector.h"
#include "exahype/dg/ader/Predictor.h"
#include "exahype/plotter/PatchPlotter.h"
#include "exahype/terms/BoundaryConditions.h"
#include "exahype/terms/InitialCondition.h"
#include "exahype/terms/RefinementCriterion.h"
#include "peano/CellConnectivity.h"
#include "peano/Regrid.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/Buffer.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/accelerator/MemoryLocation.h"
#include "tarch/plotter/Format.h"

namespace tarch::mpi {
  class ReductionRecord;
} // namespace tarch::mpi

namespace exahype::dg::ader {
  template <typename Derived, typename StoragePrecision, typename ComputePrecision, typename Limiter>
  class Solver;

  /**
   * The Limiter argument of a solver without a limiter.
   */
  struct NoLimiter final {};

  INLINE_METHOD constexpr double getCFLFactor(int order);

  template <typename SolverType, typename Storage, typename Compute>
  concept SolverConcept = exahype::terms::HasInitialCondition<SolverType, Storage>
    and exahype::terms::HasBoundaryConditionsWhereNeeded<SolverType, Compute>
    and exahype::terms::HasRefinementCriterion<SolverType, Storage> and requires {
          { SolverType::DGOrder } -> std::convertible_to<int>;
          { SolverType::NumberOfUnknowns } -> std::convertible_to<int>;
          { SolverType::NumberOfAuxiliaryVariables } -> std::convertible_to<int>;
          { SolverType::PeriodicBoundaries[0] } -> std::convertible_to<bool>;
        };
} // namespace exahype::dg::ader

/**
 * The ADER-DG solver family. Derived also declares NumberOfPointSources. Limiter is void or the
 * subcell limiter that checks every corrected cell and recomputes the rejected ones.
 */
TARGET_DECLARE
template <typename Derived, typename StoragePrecision, typename ComputePrecision, typename Limiter>
class exahype::dg::ader::Solver : public exahype::dg::Solver<Derived, StoragePrecision, ComputePrecision> {
public:
  using Base = exahype::dg::Solver<Derived, StoragePrecision, ComputePrecision>;

  template <typename Precision, typename Generated = Derived>
  using Quadrature = typename Generated::template Quadrature<Precision>;
  template <typename Precision, typename Generated = Derived>
  using DGMatrices = typename Generated::template DGMatrices<Precision>;

  using Base::NodesPerAxis;
  using Base::NodesPerFace;
  using Base::NumberOfData;
  using Base::UsesAdaptiveTimeStepping;

  static constexpr double PNPM       = exahype::dg::ader::getCFLFactor(Derived::DGOrder);
  static constexpr bool   HasLimiter = not std::is_void_v<Limiter>;

  using LimiterType = std::conditional_t<HasLimiter, Limiter, exahype::dg::ader::NoLimiter>;

  static constexpr double PicardResidualTolerance = 1e-7;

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

  INLINE_METHOD Solver(
    double                                          timeStepFactor,
    const std::string&                              name,
    const std::vector<exahype::plotter::DataField>& plottedFields,
    double                                          relaxationParameter,
    double                                          differencesScaling
  );

  template <typename RuntimeParameters>
  INLINE_METHOD void allocate(const peano::CellConnectivity& cellConnectivity, const RuntimeParameters& parameters);

  template <typename RuntimeParameters>
  INLINE_METHOD void initialise(
    const peano::CellConnectivity& cellConnectivity,
    exahype::RefinementRequests&   requests,
    const RuntimeParameters&       parameters
  );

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

  template <typename RuntimeParameters>
  INLINE_METHOD void plot(
    const peano::CellConnectivity& cellConnectivity,
    tarch::plotter::Format         format,
    const std::string&             outputDirectory,
    const RuntimeParameters&       parameters
  );

  INLINE_METHOD void release();
  INLINE_METHOD void addLocalValuesToGlobalReduction(tarch::mpi::ReductionRecord& record);
  INLINE_METHOD void readValuesFromGlobalReduction(const tarch::mpi::ReductionRecord& record);

  [[nodiscard]] INLINE_METHOD tarch::AllocatedBytes getAllocatedBytes() const;
  [[nodiscard]] INLINE_METHOD double getTimeStepSizeFromCFL() const;
  [[nodiscard]] INLINE_METHOD double getFixedTimeStepSize() const;
  [[nodiscard]] INLINE_METHOD const LimiterType& getLimiter() const;
  [[nodiscard]] INLINE_METHOD int getNumberOfTroubledCells() const;

  template <typename Partner>
  INLINE_METHOD void coupleWith(
    Partner&                   partner,
    const std::vector<double>& fromPartnerMatrix,
    const std::vector<double>& toPartnerMatrix
  );

private:
  template <typename PartnerDerived, typename PartnerStorage, typename PartnerCompute, typename PartnerLimiter>
  friend class exahype::dg::ader::Solver;

  using LimiterSlot = std::conditional_t<HasLimiter, std::optional<Limiter>, exahype::dg::ader::NoLimiter>;

  using Predictor = exahype::dg::ader::Predictor<Derived, ComputePrecision>;
  using Corrector = exahype::dg::ader::Corrector<Derived, StoragePrecision, ComputePrecision>;
  template <bool ReportEigenvalues>
  using CorrectorCells =
    exahype::dg::ader::CorrectCells<Derived, ReportEigenvalues, StoragePrecision, ComputePrecision>;

  [[nodiscard]] static INLINE_METHOD exahype::dg::BasisTables<ComputePrecision> getBasisTables();

  struct CoupledTimeStep;

  template <typename RuntimeParameters>
  INLINE_METHOD void predict(
    const peano::CellConnectivity& cellConnectivity,
    peano::Adjacency               adjacency,
    double                         timeStepSize,
    const RuntimeParameters&       parameters
  );

  template <typename DivergenceMarks, typename RuntimeParameters>
  [[nodiscard]] INLINE_METHOD exahype::dg::ader::PredictionCounts predictCells(
    const peano::CellConnectivity& cellConnectivity,
    peano::Adjacency               adjacency,
    double                         timeStepSize,
    const DivergenceMarks&         divergenceMarks,
    const RuntimeParameters&       parameters
  );

  INLINE_METHOD void interpolatePredictedHalves(
    const peano::CellConnectivity& cellConnectivity,
    peano::Adjacency               adjacency
  );

  template <typename RuntimeParameters>
  [[nodiscard]] INLINE_METHOD exahype::dg::MaxEigenvalueStatistics correct(
    const peano::CellConnectivity& cellConnectivity,
    peano::Adjacency               adjacency,
    double                         timeStepSize,
    const RuntimeParameters&       parameters
  );

  INLINE_METHOD void setCouplingMatrix(const std::vector<double>& fromPartnerMatrix);
  INLINE_METHOD void leaveTimeStepsToPartner();

  template <typename Partner>
  INLINE_METHOD void copyFaceHalvesFromPartner(
    const peano::CellConnectivity& cellConnectivity,
    const Partner&                 partner,
    peano::Adjacency               adjacency
  );

  template <typename RuntimeParameters>
  INLINE_METHOD void rebuildCouplingFaces(
    const peano::CellConnectivity& cellConnectivity,
    const RuntimeParameters&       parameters
  );

  INLINE_METHOD void reservePredictorScratch(const peano::CellConnectivity& cellConnectivity);

  tarch::accelerator::Buffer<double> _pointSourceLocations{tarch::MemoryLocation::Device};

  tarch::accelerator::Buffer<ComputePrecision> _predictorScratch{tarch::MemoryLocation::Device};

  int _unconvergedPredictions{0};
  int _unconvergedPredictionsSlot{0};

  LimiterSlot _limiter{};

  std::unique_ptr<CoupledTimeStep> _coupledTimeStep{};
  bool                             _drivenByPartner{false};

  tarch::accelerator::Buffer<int> _couplingFaces{tarch::MemoryLocation::Device};
  int                             _numberOfCouplingFaces{0};
  int                             _numberOfLocalCouplingFaces{0};

  tarch::accelerator::Buffer<ComputePrecision> _couplingMatrix{tarch::MemoryLocation::Device};
};

/**
 * Runs one time step of a solver and of its coupling partner. Only the member functions of Solver
 * instantiate this type. Derived is complete in these functions.
 */
template <typename Derived, typename StoragePrecision, typename ComputePrecision, typename Limiter>
struct exahype::dg::ader::Solver<Derived, StoragePrecision, ComputePrecision, Limiter>::CoupledTimeStep final {
  std::function<
    void(const peano::CellConnectivity&, exahype::RefinementRequests&, const typename Derived::RuntimeParameters&)
  >
    run{};
};
TARGET_DECLARE_END

#include "exahype/dg/ader/Solver.cpph"
