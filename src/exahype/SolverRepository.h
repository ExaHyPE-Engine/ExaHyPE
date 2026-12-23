// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "exahype/RefinementRequests.h"
#include "peano/RefinementRequest.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/MemoryLocation.h"
#include "tarch/plotter/Format.h"

namespace peano {
  class CellConnectivity;
  struct Regrid;
} // namespace peano

namespace tarch::mpi {
  class ReductionRecord;
} // namespace tarch::mpi

namespace exahype {
  template <typename RuntimeParameters, typename... Solvers>
  class SolverRepository;
} // namespace exahype

/**
 * Runs every phase on every solver and passes the runtime parameters to each. Every solver outlives
 * the repository. A phase that votes merges the votes of all solvers into one list of refinement
 * requests.
 */
template <typename RuntimeParameters, typename... Solvers>
class exahype::SolverRepository final {
public:
  INLINE_METHOD explicit SolverRepository(Solvers&... solvers);

  SolverRepository(const SolverRepository&)            = delete;
  SolverRepository(SolverRepository&&)                 = delete;
  SolverRepository& operator=(const SolverRepository&) = delete;
  SolverRepository& operator=(SolverRepository&&)      = delete;
  ~SolverRepository()                                  = default;

  INLINE_METHOD void setParameters(const RuntimeParameters& parameters);

  [[nodiscard]] INLINE_METHOD double getMinTimeStamp() const;
  [[nodiscard]] INLINE_METHOD double getMaxTimeStamp() const;

  [[nodiscard]] INLINE_METHOD std::uint64_t getNumberOfSolverCells(
    const peano::CellConnectivity& cellConnectivity
  ) const;

  [[nodiscard]] INLINE_METHOD std::uint64_t getNumberOfCellDOFs(const peano::CellConnectivity& cellConnectivity) const;

  INLINE_METHOD void startSimulation();
  INLINE_METHOD void finishSimulation();
  INLINE_METHOD void allocate(const peano::CellConnectivity& cellConnectivity);
  [[nodiscard]] INLINE_METHOD tarch::AllocatedBytes getAllocatedBytes() const;
  INLINE_METHOD void requestRefinementForGridConstruction(const peano::CellConnectivity& cellConnectivity);
  INLINE_METHOD void initialise(const peano::CellConnectivity& cellConnectivity);
  INLINE_METHOD void performTimeStep(const peano::CellConnectivity& cellConnectivity);
  INLINE_METHOD void regrid(const peano::CellConnectivity& cellConnectivity, const peano::Regrid& regrid);

  INLINE_METHOD void plot(
    const peano::CellConnectivity& cellConnectivity,
    tarch::plotter::Format         format,
    const std::string&             outputDirectory
  );

  INLINE_METHOD void recordLastTimeStamp(const peano::CellConnectivity& cellConnectivity);
  INLINE_METHOD void addLocalValuesToGlobalReduction(tarch::mpi::ReductionRecord& record);
  INLINE_METHOD void readValuesFromGlobalReduction(const tarch::mpi::ReductionRecord& record);

  [[nodiscard]] INLINE_METHOD const std::vector<peano::RefinementRequest>& getRefinementRequests() const;

private:
  template <typename Operation>
  INLINE_METHOD void forEachSolver(const Operation& operation);

  template <typename Operation>
  INLINE_METHOD void forEachSolver(const Operation& operation) const;

  INLINE_METHOD void commitRefinementRequests(const peano::CellConnectivity& cellConnectivity);
  INLINE_METHOD void deleteEraseRequestsOfRepeatedRefinements();

  template <typename Solver>
  [[nodiscard]] static INLINE_METHOD int getNumberOfCellsOf(
    const Solver&                  solver,
    const peano::CellConnectivity& cellConnectivity
  );

  std::tuple<Solvers&...> _solvers;

  RuntimeParameters _parameters{};

  exahype::RefinementRequests _refinementRequests{};

  std::vector<peano::RefinementRequest> _requestsOfTheRun{};
  std::vector<peano::RefinementRequest> _refinementsOfTheRegrid{};

  std::vector<peano::RefinementRequest> _localRequests{};
  bool                                  _localRequestsPending{false};
  int                                   _numberOfRequestsSlot{0};
};

#include "exahype/SolverRepository.cpph"
