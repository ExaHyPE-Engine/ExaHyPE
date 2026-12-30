// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "exahype2/RefinementRequests.h"
#include "peano4/RefinementRequest.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/MemoryLocation.h"
#include "tarch/plotter/Format.h"

namespace peano4 {
  class CellConnectivity;
  struct Regrid;
} // namespace peano4

namespace tarch::mpi {
  class ReductionRecord;
} // namespace tarch::mpi

/**
 * @namespace exahype2
 *
 * Contains the solver families, the solver repository, the time stepping, the refinement votes and
 * the error measurement.
 */
namespace exahype2 {
  template <typename RuntimeParameters, typename... Solvers>
  class SolverRepository;
} // namespace exahype2

/**
 * Runs each step of the time loop on all solvers of a project and merges their refinement requests.
 */
template <typename RuntimeParameters, typename... Solvers>
class exahype2::SolverRepository final {
public:
  INLINE_METHOD explicit SolverRepository(Solvers&... solvers);

  SolverRepository(const SolverRepository& other)            = delete;
  SolverRepository(SolverRepository&& other)                 = delete;
  SolverRepository& operator=(const SolverRepository& other) = delete;
  SolverRepository& operator=(SolverRepository&& other)      = delete;
  ~SolverRepository()                                        = default;

  INLINE_METHOD void setParameters(const RuntimeParameters& parameters);

  [[nodiscard]] INLINE_METHOD double getMinTimeStamp() const;
  [[nodiscard]] INLINE_METHOD double getMaxTimeStamp() const;

  [[nodiscard]] INLINE_METHOD std::uint64_t getNumberOfSolverCells(
    const peano4::CellConnectivity& cellConnectivity
  ) const;

  [[nodiscard]] INLINE_METHOD std::uint64_t getNumberOfCellDOFs(const peano4::CellConnectivity& cellConnectivity) const;

  INLINE_METHOD void startSimulation();
  INLINE_METHOD void finishSimulation();
  INLINE_METHOD void allocate(const peano4::CellConnectivity& cellConnectivity);
  [[nodiscard]] INLINE_METHOD tarch::AllocatedBytes getAllocatedBytes() const;
  INLINE_METHOD void requestRefinementForGridConstruction(const peano4::CellConnectivity& cellConnectivity);
  INLINE_METHOD void initialise(const peano4::CellConnectivity& cellConnectivity);
  INLINE_METHOD void performTimeStep(const peano4::CellConnectivity& cellConnectivity);
  INLINE_METHOD void regrid(const peano4::CellConnectivity& cellConnectivity, const peano4::Regrid& regrid);

  INLINE_METHOD void plotVolumes(
    const peano4::CellConnectivity& cellConnectivity,
    tarch::plotter::Format          format,
    const std::string&              outputDirectory
  );

  INLINE_METHOD void plotFaces(
    const peano4::CellConnectivity& cellConnectivity,
    tarch::plotter::Format          format,
    const std::string&              outputDirectory
  );

  INLINE_METHOD void plotParticles(tarch::plotter::Format format, const std::string& outputDirectory);

  INLINE_METHOD void recordLastTimeStamp(const peano4::CellConnectivity& cellConnectivity);
  INLINE_METHOD void addLocalValuesToGlobalReduction(tarch::mpi::ReductionRecord& record);
  INLINE_METHOD void readValuesFromGlobalReduction(const tarch::mpi::ReductionRecord& record);

  [[nodiscard]] INLINE_METHOD const std::vector<peano4::RefinementRequest>& getRefinementRequests() const;

private:
  template <typename Operation>
  INLINE_METHOD void forEachSolver(const Operation& operation);

  template <typename Operation>
  INLINE_METHOD void forEachSolver(const Operation& operation) const;

  INLINE_METHOD void commitRefinementRequests(const peano4::CellConnectivity& cellConnectivity);
  INLINE_METHOD void deleteEraseRequestsOfRepeatedRefinements();

  template <typename Solver>
  [[nodiscard]] static INLINE_METHOD int getNumberOfCellsOf(
    const Solver&                   solver,
    const peano4::CellConnectivity& cellConnectivity
  );

  std::tuple<Solvers&...> _solvers;

  RuntimeParameters _parameters{};

  exahype2::RefinementRequests _refinementRequests{};

  std::vector<peano4::RefinementRequest> _requestsOfTheRun{};
  std::vector<peano4::RefinementRequest> _refinementsOfTheRegrid{};

  std::vector<peano4::RefinementRequest> _localRequests{};
  bool                                   _localRequestsPending{false};
  int                                    _numberOfRequestsSlot{0};
};

#include "exahype2/SolverRepository.cpph"
