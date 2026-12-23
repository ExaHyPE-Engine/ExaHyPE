// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "exahype/ErrorMeasurement.h"
#include "exahype/Limits.h"
#include "exahype/RefinementRequests.h"
#include "exahype/RefinementVotes.h"
#include "exahype/TimeStepping.h"
#include "exahype/dg/Basis.h"
#include "exahype/dg/Kernels.h"
#include "exahype/plotter/FacePlotter.h"
#include "exahype/plotter/PatchPlotter.h"
#include "exahype/terms/DiffusiveFlux.h"
#include "exahype/terms/DiffusiveSourceTerm.h"
#include "exahype/terms/Flux.h"
#include "exahype/terms/MaterialParameters.h"
#include "exahype/terms/NonconservativeProduct.h"
#include "exahype/terms/SourceTerm.h"
#include "peano/CellConnectivity.h"
#include "peano/HaloExchange.h"
#include "peano/MigrationExchange.h"
#include "peano/Regrid.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/Span.h"
#include "tarch/accelerator/Buffer.h"
#include "tarch/accelerator/ChunkedMemoryPool.h"
#include "tarch/accelerator/MemoryLocation.h"
#include "tarch/plotter/Format.h"

namespace tarch::mpi {
  class ReductionRecord;
} // namespace tarch::mpi

namespace exahype::dg {
  template <typename Derived, typename StoragePrecision, typename ComputePrecision>
  class Solver;
} // namespace exahype::dg

/**
 * The base of the discontinuous Galerkin solver families. A solver family defines
 * getTimeStepSizeFromCFL() and getFixedTimeStepSize(). StoragePrecision is the type of the nodal
 * values and ComputePrecision the type of the face data and the kernels.
 */
template <typename Derived, typename StoragePrecision, typename ComputePrecision>
class exahype::dg::Solver {
public:
  static constexpr int  NodesPerAxis             = Derived::DGOrder + 1;
  static constexpr int  NodesPerCell             = exahype::dg::getNodesPerCell(NodesPerAxis);
  static constexpr int  NodesPerFace             = exahype::dg::getNodesPerFace(NodesPerAxis);
  static constexpr int  PointsPerCell            = NodesPerCell;
  static constexpr int  NumberOfData             = Derived::NumberOfUnknowns + Derived::NumberOfAuxiliaryVariables;
  static constexpr int  ValuesPerCell            = NodesPerCell * NumberOfData;
  static constexpr int  StateValuesPerFace       = 2 * NodesPerFace * NumberOfData;
  static constexpr int  FluxValuesPerFace        = 2 * NodesPerFace * Derived::NumberOfUnknowns;
  static constexpr bool UsesAdaptiveTimeStepping = Derived::TimeSteppingRule == exahype::TimeStepping::Rule::Adaptive;

  template <typename Precision, typename Generated = Derived>
  using Quadrature = typename Generated::template Quadrature<Precision>;
  template <typename Precision, typename Generated = Derived>
  using DGMatrices = typename Generated::template DGMatrices<Precision>;

  using DerivedType = Derived;
  using CellPool    = tarch::accelerator::ChunkedMemoryPool<StoragePrecision>;
  using StatePool   = tarch::accelerator::ChunkedMemoryPool<ComputePrecision>;
  using FluxPool    = tarch::accelerator::ChunkedMemoryPool<ComputePrecision>;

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
  INLINE_METHOD void requestRefinementForGridConstruction(
    const peano::CellConnectivity& cellConnectivity,
    exahype::RefinementRequests&   requests,
    const RuntimeParameters&       parameters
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

  template <typename RuntimeParameters>
  INLINE_METHOD void recordLastTimeStamp(
    const peano::CellConnectivity& cellConnectivity,
    const RuntimeParameters&       parameters
  );

  INLINE_METHOD void release();
  INLINE_METHOD void addLocalValuesToGlobalReduction(tarch::mpi::ReductionRecord& record);
  INLINE_METHOD void readValuesFromGlobalReduction(const tarch::mpi::ReductionRecord& record);

  INLINE_METHOD void setLimits(const exahype::Limits& limits);
  INLINE_METHOD void openErrorMeasurement(const std::string& fileName, double timeDeltaBetweenSnapshots);
  [[nodiscard]] INLINE_METHOD const exahype::TimeStepping& getTimeStepping() const;
  [[nodiscard]] INLINE_METHOD const CellPool& getSolution() const;
  [[nodiscard]] INLINE_METHOD const StatePool& getFaceStates() const;
  [[nodiscard]] INLINE_METHOD const FluxPool& getFaceFluxes() const;
  [[nodiscard]] INLINE_METHOD tarch::AllocatedBytes getAllocatedBytes() const;
  [[nodiscard]] INLINE_METHOD int getNumberOfDOFs() const;
  [[nodiscard]] INLINE_METHOD int getNumberOfCells(const peano::CellConnectivity& cellConnectivity) const;

protected:
  static constexpr bool EvaluateDiffusiveFlux = exahype::terms::HasDiffusiveFlux<Derived, ComputePrecision>;
  static constexpr bool EvaluateFlux = exahype::terms::HasFlux<Derived, ComputePrecision> or EvaluateDiffusiveFlux;
  static constexpr bool EvaluateNonconservativeProduct =
    exahype::terms::HasNonconservativeProduct<Derived, ComputePrecision>;
  static constexpr bool EvaluateSource             = exahype::terms::HasSourceTerm<Derived, ComputePrecision>;
  static constexpr bool EvaluateDiffusiveSource    = exahype::terms::HasDiffusiveSourceTerm<Derived, ComputePrecision>;
  static constexpr bool EvaluateMaterialParameters = exahype::terms::HasMaterialParameters<Derived, ComputePrecision>;

  using InterpolateHalves      = exahype::dg::InterpolateFaceHalves<Derived, ComputePrecision>;
  using InterpolateStateHalves = exahype::dg::InterpolateFaceStateHalves<Derived, ComputePrecision>;
  using RestrictFluxes         = exahype::dg::RestrictFluxHalves<Derived, ComputePrecision>;
  using RestrictStates         = exahype::dg::RestrictStateHalves<Derived, ComputePrecision>;

  [[nodiscard]] INLINE_METHOD tarch::Span<const int> getCells(const peano::CellConnectivity& cellConnectivity) const;

  [[nodiscard]] INLINE_METHOD tarch::Span<const int> getCells(
    const peano::CellConnectivity& cellConnectivity,
    peano::Adjacency               adjacency
  ) const;

  [[nodiscard]] INLINE_METHOD tarch::Span<const int> getCellsOnHost(
    const peano::CellConnectivity& cellConnectivity
  ) const;

  [[nodiscard]] INLINE_METHOD tarch::Span<const int> getRiemannFaces(
    const peano::CellConnectivity& cellConnectivity,
    peano::Adjacency               adjacency
  ) const;

  template <typename Operation>
  INLINE_METHOD void interpolateCoarseFaces(
    const peano::CellConnectivity& cellConnectivity,
    peano::Adjacency               adjacency,
    const Operation&               operation
  ) const;

  template <typename Operation>
  INLINE_METHOD void restrictFineFaces(
    const peano::CellConnectivity& cellConnectivity,
    peano::Adjacency               adjacency,
    const Operation&               operation
  ) const;

  [[nodiscard]] INLINE_METHOD const CellPool& downloadSolution();
  [[nodiscard]] INLINE_METHOD const StatePool& downloadFaceStates();

  template <typename RuntimeParameters>
  INLINE_METHOD void projectSolutionOntoFaces(
    const peano::CellConnectivity& cellConnectivity,
    const RuntimeParameters&       parameters
  );

  INLINE_METHOD void projectSolutionOntoPlane(
    const peano::CellConnectivity& cellConnectivity,
    int                            normal,
    double                         position
  );

  template <typename RuntimeParameters>
  INLINE_METHOD void solveRiemannProblems(
    const peano::CellConnectivity& cellConnectivity,
    peano::Adjacency               adjacency,
    double                         timeStamp,
    double                         timeStepSize,
    const RuntimeParameters&       parameters
  );

  INLINE_METHOD void closeTimeStep(double timeStepSize, const exahype::dg::MaxEigenvalueStatistics& statistics);

  template <typename RuntimeParameters>
  INLINE_METHOD void measureError(const peano::CellConnectivity& cellConnectivity, const RuntimeParameters& parameters);

  template <typename RuntimeParameters>
  INLINE_METHOD void voteOnRefinement(
    const peano::CellConnectivity& cellConnectivity,
    exahype::RefinementRequests&   requests,
    const RuntimeParameters&       parameters
  );

  template <typename RuntimeParameters>
  INLINE_METHOD void plotFaces(
    const peano::CellConnectivity& cellConnectivity,
    tarch::plotter::Format         format,
    const std::string&             outputDirectory,
    const RuntimeParameters&       parameters
  );

  exahype::TimeStepping _timeStepping;

  CellPool  _solution{ValuesPerCell};
  StatePool _faceStates{StateValuesPerFace};
  FluxPool  _faceFluxes{FluxValuesPerFace};

  peano::HaloExchange<ComputePrecision> _stateExchange{_faceStates};
  peano::HaloExchange<ComputePrecision> _fluxExchange{_faceFluxes};
  peano::HaloExchange<ComputePrecision> _restrictedFluxExchange{_faceFluxes, peano::FaceKind::Coarse};

  exahype::plotter::PatchPlotter _plotter;

  std::vector<double> _nodePositionsOnHost{};
  std::vector<double> _nodeWeightsOnHost{};

private:
  template <typename RuntimeParameters>
  INLINE_METHOD void rebuildOwnership(
    const peano::CellConnectivity& cellConnectivity,
    const RuntimeParameters&       parameters
  );

  INLINE_METHOD void measureMeshWidths(const peano::CellConnectivity& cellConnectivity);

  peano::MigrationExchange<StoragePrecision> _migration{_solution.getLocation()};

  exahype::RefinementVotes _votes{};
  bool                     _meshChangedSinceLastTimeStep{false};

  tarch::accelerator::Buffer<int> _ownedCells{tarch::MemoryLocation::Device};
  std::vector<int>                _ownedCellsOnHost{};
  int                             _numberOfLocalOwnedCells{0};

  tarch::accelerator::Buffer<int> _ownedRiemannFaces{tarch::MemoryLocation::Device};
  int                             _numberOfLocalOwnedRiemannFaces{0};

  tarch::accelerator::Buffer<char> _ownsCoarseSideOfFace{tarch::MemoryLocation::Device};

  exahype::ErrorMeasurement _errorMeasurement{};

  CellPool                                     _solutionOnHost{ValuesPerCell, tarch::MemoryLocation::Heap};
  StatePool                                    _faceStatesOnHost{StateValuesPerFace, tarch::MemoryLocation::Heap};
  std::optional<exahype::plotter::FacePlotter> _facePlotter{};
};

#include "exahype/dg/Solver.cpph"
