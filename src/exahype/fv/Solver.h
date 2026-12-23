// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "exahype/ErrorMeasurement.h"
#include "exahype/Limits.h"
#include "exahype/RefinementRequests.h"
#include "exahype/RefinementVotes.h"
#include "exahype/TimeStepping.h"
#include "exahype/fv/FiniteVolumeScheme.h"
#include "exahype/plotter/PatchPlotter.h"
#include "exahype/terms/BoundaryConditions.h"
#include "exahype/terms/InitialCondition.h"
#include "exahype/terms/RefinementCriterion.h"
#include "peano/CellConnectivity.h"
#include "peano/HaloExchange.h"
#include "peano/MigrationExchange.h"
#include "peano/Regrid.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/ChunkedMemoryPool.h"
#include "tarch/accelerator/MemoryLocation.h"
#include "tarch/plotter/Format.h"

namespace tarch::mpi {
  class ReductionRecord;
} // namespace tarch::mpi

namespace exahype::fv {
  template <typename Derived, typename StoragePrecision, typename ComputePrecision>
  class Solver;

  template <typename SolverType, typename Storage>
  concept SolverConcept = exahype::terms::HasInitialCondition<SolverType, Storage>
    and exahype::terms::HasBoundaryConditionsWhereNeeded<SolverType, Storage>
    and exahype::terms::HasRefinementCriterion<SolverType, Storage> and requires {
          { SolverType::PatchSize } -> std::convertible_to<int>;
          { SolverType::NumberOfUnknowns } -> std::convertible_to<int>;
          { SolverType::NumberOfAuxiliaryVariables } -> std::convertible_to<int>;
          { SolverType::PeriodicBoundaries[0] } -> std::convertible_to<bool>;
        };
} // namespace exahype::fv

/**
 * Finite-volume solver on the cells of one rank, with the patch layout, the schemes and the PDE terms as
 * static members of Derived. StoragePrecision is the type of the patches and faces and
 * ComputePrecision the type the kernels compute in. Patches exchange data only through the face
 * pool and every patch writes its own half of each face.
 */
template <typename Derived, typename StoragePrecision, typename ComputePrecision>
class exahype::fv::Solver {
public:
  using FiniteVolumeScheme = exahype::fv::FiniteVolumeScheme<Derived, ComputePrecision>;
  using Patches            = tarch::accelerator::ChunkedMemoryPool<StoragePrecision>;
  using Faces              = tarch::accelerator::ChunkedMemoryPool<StoragePrecision>;

  static constexpr int PointsPerCell = FiniteVolumeScheme::VolumesPerPatch;

  Solver()                         = delete;
  Solver(const Solver&)            = delete;
  Solver(Solver&&)                 = delete;
  Solver& operator=(const Solver&) = delete;
  Solver& operator=(Solver&&)      = delete;
  ~Solver()                        = default;

  INLINE_METHOD Solver(double timeStepFactor, std::string name, std::vector<exahype::plotter::DataField> plottedFields);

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
  [[nodiscard]] INLINE_METHOD const Patches& getSolution() const;
  [[nodiscard]] INLINE_METHOD tarch::AllocatedBytes getAllocatedBytes() const;
  [[nodiscard]] INLINE_METHOD int getNumberOfDOFs() const;

private:
  template <typename RuntimeParameters>
  INLINE_METHOD void applyBoundaryConditions(
    const peano::CellConnectivity& cellConnectivity,
    const RuntimeParameters&       parameters
  );

  INLINE_METHOD void projectOntoFaces(const peano::CellConnectivity& cellConnectivity);

  template <typename RuntimeParameters>
  [[nodiscard]] INLINE_METHOD double updatePatches(
    const peano::CellConnectivity& cellConnectivity,
    peano::Adjacency               adjacency,
    double                         timeStepSize,
    const RuntimeParameters&       parameters
  );

  template <typename RuntimeParameters>
  [[nodiscard]] INLINE_METHOD double measureMaxEigenvalue(
    const peano::CellConnectivity& cellConnectivity,
    const RuntimeParameters&       parameters
  );

  template <typename RuntimeParameters>
  INLINE_METHOD void measureError(const peano::CellConnectivity& cellConnectivity, const RuntimeParameters& parameters);

  INLINE_METHOD void measureMeshWidths(const peano::CellConnectivity& cellConnectivity);
  INLINE_METHOD void proposeTimeStepSize(double maxEigenvalue);
  [[nodiscard]] INLINE_METHOD double getTimeStepSizeFromCFL() const;
  [[nodiscard]] INLINE_METHOD double getFixedTimeStepSize() const;

  Patches _solution{FiniteVolumeScheme::ValuesPerPatch};
  Faces   _halo{FiniteVolumeScheme::ValuesPerFace};

  peano::HaloExchange<StoragePrecision>      _haloExchange{_halo};
  peano::MigrationExchange<StoragePrecision> _migration{_solution.getLocation()};

  exahype::TimeStepping    _timeStepping;
  exahype::RefinementVotes _votes{};
  bool                     _meshChangedSinceLastTimeStep{false};

  exahype::ErrorMeasurement      _errorMeasurement{};
  exahype::plotter::PatchPlotter _plotter;
  Patches                        _solutionOnHost{FiniteVolumeScheme::ValuesPerPatch, tarch::MemoryLocation::Heap};
};

#include "exahype/fv/Solver.cpph"
