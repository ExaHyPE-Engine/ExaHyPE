// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "exahype2/TimeStepping.h"
#include "exahype2/dg/Basis.h"
#include "exahype2/dg/Kernels.h"
#include "exahype2/fv/HaloPool.h"
#include "exahype2/fv/Patch.h"
#include "exahype2/fv/Kernels.h"
#include "exahype2/terms/Forward.h"
#include "exahype2/terms/SubcellRiemannSolver.h"
#include "peano4/CellConnectivity.h"
#include "peano4/Constants.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/Span.h"
#include "tarch/accelerator/ChunkedMemoryPool.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/accelerator/MemoryLocation.h"
#include "tarch/accelerator/ParallelFor.h"
#include "tarch/accelerator/ParallelReduce.h"
#include "tarch/accelerator/Reducer.h"
#include "tarch/la/Vector.h"

namespace exahype2::dg::limiting {
  template <typename Derived, typename ComputePrecision>
  class SubcellScheme;

  /**
   * Returns whether a subgrid of Derived applies the flux of the Galerkin step on its faces to
   * Galerkin cells. Without Derived::GalerkinFluxCoupling it does.
   */
  template <typename Derived>
  constexpr bool couplesGalerkinFlux() {
    if constexpr (requires { Derived::GalerkinFluxCoupling; }) {
      return Derived::GalerkinFluxCoupling;
    } else {
      return true;
    }
  }

  template <typename Derived, typename StoragePrecision, typename ComputePrecision>
  struct ProjectSubgridsOntoFaces;

  template <typename Derived, typename StoragePrecision, typename ComputePrecision>
  struct ApplySubgridBoundaryConditions;

  template <typename Derived, typename StoragePrecision, typename ComputePrecision>
  struct ProjectRecomputedSubgrids;

  template <typename Derived, typename StoragePrecision, typename ComputePrecision>
  struct ProjectNodesOntoSubgrids;

  template <typename StoragePrecision, typename ComputePrecision>
  struct SubcellRegion;

  /**
   * Stands for the halo exchange that a subcell stepper receives: a callable that takes the work
   * on the local or the remote cells.
   */
  struct HaloExchangeArchetype final {
    template <typename Work>
    void operator()(const Work& workOnCells) const;
  };

  /**
   * A subcell stepper advances the subgrids of the recomputing cells of
   * exahype2::dg::limiting::SubcellLimiter. It rebuilds its pools for a cell connectivity,
   * releases them, reports their bytes and advances a SubcellRegion by one time step while
   * exchangeHalo passes the subgrid halo halves.
   */
  template <typename Stepper, typename StoragePrecision, typename ComputePrecision, typename RuntimeParameters>
  concept SubcellStepper = requires(
    Stepper                                                  stepper,
    const Stepper                                            constStepper,
    const peano4::CellConnectivity&                          cellConnectivity,
    const SubcellRegion<StoragePrecision, ComputePrecision>& region,
    const HaloExchangeArchetype&                             exchangeHalo,
    double                                                   timeStamp,
    double                                                   timeStepSize,
    const RuntimeParameters&                                 parameters
  ) {
    stepper.rebuild(cellConnectivity);
    stepper.release();
    { constStepper.getAllocatedBytes() } -> std::same_as<tarch::AllocatedBytes>;
    stepper.advance(cellConnectivity, region, exchangeHalo, timeStamp, timeStepSize, parameters);
  };
} // namespace exahype2::dg::limiting

namespace exahype2::dg::limiting {
  template <bool HasCornerHalos, int SubcellsPerFace, int HaloSize, int NumberOfData>
  struct UniformSubcellHaloLayout {};

  template <int SubcellsPerFace, int HaloSize, int NumberOfData>
  struct UniformSubcellHaloLayout<false, SubcellsPerFace, HaloSize, NumberOfData> {
    static constexpr int HaloValuesPerFace = 2 * HaloSize * SubcellsPerFace * NumberOfData;
  };
} // namespace exahype2::dg::limiting

TARGET_DECLARE
/**
 * SubcellScheme runs the finite-volume scheme on the subgrid of one cell of Derived with PatchSize
 * subcells per axis.
 */
template <typename Derived, typename ComputePrecision>
class exahype2::dg::limiting::SubcellScheme final
  : public exahype2::dg::limiting::UniformSubcellHaloLayout<
      exahype2::fv::Patch<Derived, ComputePrecision>::HasCornerHalos,
      peano4::power(Derived::PatchSize, DIMENSIONS - 1),
      Derived::Reconstruction::HaloSize,
      Derived::NumberOfUnknowns + Derived::NumberOfAuxiliaryVariables> {
public:
  using Subgrid = exahype2::fv::Patch<Derived, ComputePrecision>;

  static constexpr int NodesPerAxis               = Derived::DGOrder + 1;
  static constexpr int SubcellsPerAxis            = Derived::PatchSize;
  static constexpr int NumberOfUnknowns           = Derived::NumberOfUnknowns;
  static constexpr int NumberOfAuxiliaryVariables = Derived::NumberOfAuxiliaryVariables;
  static constexpr int NumberOfData               = NumberOfUnknowns + NumberOfAuxiliaryVariables;
  static constexpr int  HaloSize                   = Derived::Reconstruction::HaloSize;
  static constexpr bool HasCornerHalos             = Subgrid::HasCornerHalos;
  static constexpr int  HaloExtension              = Subgrid::HaloExtension;
  static constexpr int  NodesPerCell               = exahype2::dg::getNodesPerCell(NodesPerAxis);
  static constexpr int  SubcellsPerCell            = peano4::power(SubcellsPerAxis, DIMENSIONS);
  static constexpr int  SubcellsPerFace            = peano4::power(SubcellsPerAxis, DIMENSIONS - 1);
  static constexpr int  ValuesPerCell              = NodesPerCell * NumberOfData;
  static constexpr int  SubcellValuesPerCell       = SubcellsPerCell * NumberOfData;
  static constexpr int  AppliedFluxValuesPerFace   = 2 * exahype2::dg::getNodesPerFace(NodesPerAxis) * NumberOfUnknowns;
  static constexpr int  NodeProjectionScratchValues =
    exahype2::dg::getScratchValuesOfTensorProduct<DIMENSIONS, SubcellsPerAxis, NodesPerAxis, NumberOfData>();
  static constexpr int  SubcellProjectionScratchValues =
    exahype2::dg::getScratchValuesOfTensorProduct<DIMENSIONS, NodesPerAxis, SubcellsPerAxis, NumberOfData>();
  static constexpr int  ProjectionScratchValues = NodeProjectionScratchValues > SubcellProjectionScratchValues
    ? NodeProjectionScratchValues
    : SubcellProjectionScratchValues;
  static constexpr bool ReportEigenvalues = Derived::TimeSteppingRule == exahype2::TimeStepping::Rule::Adaptive;

  [[nodiscard]] static constexpr INLINE_METHOD GPU_CALLABLE_METHOD int getHaloValuesPerFace(const int normal) noexcept {
    return Subgrid::getValuesPerFace(normal);
  }

  [[nodiscard]] static constexpr INLINE_METHOD std::array<int, DIMENSIONS> getHaloValuesPerFaceByAxis() {
    return Subgrid::getValuesPerFaceByAxis();
  }

  [[nodiscard]] static INLINE_METHOD int getTeamThreads();

  template <typename StoragePrecision>
  static INLINE_METHOD void sampleInitialCondition(
    StoragePrecision* NOALIAS                    subcells,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void projectNodesOntoSubcells(
    const StoragePrecision* NOALIAS nodes,
    StoragePrecision* NOALIAS       subcells,
    const StoragePrecision* NOALIAS nodesToSubcells
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void projectNodesOntoSubcellsInTeam(
    tarch::accelerator::TeamHandle  team,
    const StoragePrecision* NOALIAS nodes,
    StoragePrecision* NOALIAS       subcells,
    const StoragePrecision* NOALIAS nodesToSubcells,
    StoragePrecision* NOALIAS       scratch
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void projectSubgridOntoFaces(
    const int* NOALIAS              status,
    StoragePrecision* NOALIAS       subcells,
    const StoragePrecision* NOALIAS previousSolution,
    StoragePrecision* const         haloHalves[peano4::FacesPerCell],
    const StoragePrecision* NOALIAS nodesToSubcells,
    bool                            subcellsStoreInitialCondition,
    int                             normal = -1
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void projectSubgridOntoFacesInTeam(
    tarch::accelerator::TeamHandle  team,
    const int* NOALIAS              status,
    StoragePrecision* NOALIAS       subcells,
    const StoragePrecision* NOALIAS previousSolution,
    StoragePrecision* const         haloHalves[peano4::FacesPerCell],
    const StoragePrecision* NOALIAS nodesToSubcells,
    bool                            subcellsStoreInitialCondition,
    StoragePrecision* NOALIAS       scratch,
    int                             normal = -1
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD exahype2::dg::MaxEigenvalueStatistics projectRecomputedSubgrid(
    StoragePrecision* NOALIAS                    nodes,
    const StoragePrecision* NOALIAS              subcells,
    const StoragePrecision* NOALIAS              subcellsToNodes,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD exahype2::dg::MaxEigenvalueStatistics projectRecomputedSubgridInTeam(
    tarch::accelerator::TeamHandle               team,
    StoragePrecision* NOALIAS                    nodes,
    const StoragePrecision* NOALIAS              subcells,
    const StoragePrecision* NOALIAS              subcellsToNodes,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    StoragePrecision* NOALIAS                    scratch,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD exahype2::dg::MaxEigenvalueStatistics
  reduceMaxEigenvaluesOfSubcell(
    const StoragePrecision* NOALIAS              subcells,
    int                                          subcell,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD exahype2::dg::MaxEigenvalueStatistics reduceMaxEigenvalues(
    const StoragePrecision* NOALIAS              subcells,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <typename Reconstruct>
  struct SubgridSolver;

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void projectSubgridOntoFacesWithThreadsOfTeam(
    tarch::accelerator::TeamHandle  team,
    const int* NOALIAS              status,
    StoragePrecision* NOALIAS       subcells,
    const StoragePrecision* NOALIAS previousSolution,
    StoragePrecision* const         haloHalves[peano4::FacesPerCell],
    const StoragePrecision* NOALIAS nodesToSubcells,
    bool                            subcellsStoreInitialCondition,
    StoragePrecision* NOALIAS       scratch,
    int                             normal = -1
  );

  template <typename StoragePrecision, typename Functor>
  static INLINE_METHOD constexpr void forEachSubcell(
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    StoragePrecision*                            values,
    Functor&&                                    functor
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void projectSubcellsOntoNodes(
    const StoragePrecision* NOALIAS subcells,
    StoragePrecision* NOALIAS       nodes,
    const StoragePrecision* NOALIAS subcellsToNodes
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void projectSubcellsOntoNodesInTeam(
    tarch::accelerator::TeamHandle  team,
    const StoragePrecision* NOALIAS subcells,
    StoragePrecision* NOALIAS       nodes,
    const StoragePrecision* NOALIAS subcellsToNodes,
    StoragePrecision* NOALIAS       scratch
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void projectSubcellsOntoNodes(
    const StoragePrecision* NOALIAS                                                                   subcells,
    StoragePrecision* NOALIAS                                                                         nodes,
    const StoragePrecision* NOALIAS                                                                   subcellsToNodes,
    const exahype2::dg::ProjectionWeightsOfDofPairs<SubcellsPerAxis, NodesPerAxis, StoragePrecision>& weights,
    StoragePrecision* NOALIAS                                                                         scratch,
    int                                                                                               stage,
    int                                                                                               firstItem,
    int                                                                                               itemStride
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void projectNodesOntoSubcells(
    const StoragePrecision* NOALIAS                                                                   nodes,
    StoragePrecision* NOALIAS                                                                         subcells,
    const StoragePrecision* NOALIAS                                                                   nodesToSubcells,
    const exahype2::dg::ProjectionWeightsOfDofPairs<NodesPerAxis, SubcellsPerAxis, StoragePrecision>& weights,
    StoragePrecision* NOALIAS                                                                         scratch,
    int                                                                                               stage,
    int                                                                                               firstItem,
    int                                                                                               itemStride
  );
};

/**
 * Derived in the form the finite-volume schemes of the subgrid read. With the fixed time step rule,
 * the update computes no wave speeds. solveRiemannProblem() calls the subcell Riemann solver of
 * Derived, and every other term calls the term of Derived with the same name.
 */
template <typename Derived, typename ComputePrecision>
template <typename Reconstruct>
struct exahype2::dg::limiting::SubcellScheme<Derived, ComputePrecision>::SubgridSolver
  : protected exahype2::terms::Forward<Derived> {
protected:
  using ForwardTerms = exahype2::terms::Forward<Derived>;

public:
  static constexpr int PatchSize                  = Derived::PatchSize;
  static constexpr int NumberOfUnknowns           = Derived::NumberOfUnknowns;
  static constexpr int NumberOfAuxiliaryVariables = Derived::NumberOfAuxiliaryVariables;

  static constexpr exahype2::TimeStepping::Rule TimeSteppingRule = exahype2::TimeStepping::Rule::Fixed;

  using Reconstruction    = Reconstruct;
  using RuntimeParameters = typename Derived::RuntimeParameters;

  using ForwardTerms::boundaryConditions;
  using ForwardTerms::diffusiveSourceTerm;
  using ForwardTerms::flux;
  using ForwardTerms::isPhysicallyAdmissible;
  using ForwardTerms::maxEigenvalue;
  using ForwardTerms::nonconservativeProduct;
  using ForwardTerms::sourceTerm;

  template <typename Precision>
  static INLINE_METHOD GPU_CALLABLE_METHOD double solveRiemannProblem(
    const Precision*                             QL,
    const Precision*                             QR,
    const tarch::la::Vector<DIMENSIONS, double>& x,
    const tarch::la::Vector<DIMENSIONS, double>& h,
    double                                       t,
    double                                       dt,
    int                                          normal,
    bool                                         isBoundaryFace,
    int                                          faceIndex,
    Precision*                                   FL,
    Precision*                                   FR,
    const RuntimeParameters&                     parameters
  )
    requires exahype2::terms::HasSubcellRiemannSolver<Derived, Precision>;
};

/**
 * Writes the subgrid of every listed cell onto its own halo halves. A cell that enters the
 * subcell scheme after the first step first takes the projection of its previous solution. The
 * projection stages lie in the scratch chunk of the work item.
 */
template <typename Derived, typename StoragePrecision, typename ComputePrecision>
struct exahype2::dg::limiting::ProjectSubgridsOntoFaces final {
  using Kernel     = exahype2::dg::limiting::SubcellScheme<Derived, ComputePrecision>;
  using CellPool   = tarch::accelerator::ChunkedMemoryPool<StoragePrecision>;
  using StatusPool = tarch::accelerator::ChunkedMemoryPool<int>;

  peano4::CellConnectivity                 cellConnectivity{};
  tarch::Span<const int>                   cells{};
  typename CellPool::ConstView             previousSolution{};
  typename CellPool::View                  subcells{};
  exahype2::fv::HaloView<StoragePrecision> halo{};
  typename StatusPool::ConstView           statuses{};
  const StoragePrecision*                  nodesToSubcells{nullptr};
  bool                                     subcellsStoreInitialCondition{false};
  StoragePrecision*                        scratch{nullptr};
  int                                      normal{-1};
  const int*                               maxProjectedAxis{nullptr};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int entry, tarch::accelerator::TeamHandle team) const;
};

/**
 * Fills the outer halo half of every listed boundary face beside a cell that is not Regular. Only
 * these cells write their subgrid onto their faces in this step. The launch runs one thread per
 * volume of a layer of every listed face.
 */
template <typename Derived, typename StoragePrecision, typename ComputePrecision>
struct exahype2::dg::limiting::ApplySubgridBoundaryConditions final {
  using Kernel     = exahype2::dg::limiting::SubcellScheme<Derived, ComputePrecision>;
  using StatusPool = tarch::accelerator::ChunkedMemoryPool<int>;

  exahype2::fv::ApplyBoundaryConditions<Derived, StoragePrecision, ComputePrecision> boundaryConditions{};
  typename StatusPool::ConstView                                                     statuses{};
  const int*                                                                         maxProjectedAxis{nullptr};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int entry) const;
};

/**
 * Projects the advanced subgrid of every listed cell onto its nodes and reduces the wave speeds of
 * the subgrids. The stages of the projection lie in the scratch chunk of the work item.
 */
template <typename Derived, typename StoragePrecision, typename ComputePrecision>
struct exahype2::dg::limiting::ProjectRecomputedSubgrids final {
  using Kernel   = exahype2::dg::limiting::SubcellScheme<Derived, ComputePrecision>;
  using CellPool = tarch::accelerator::ChunkedMemoryPool<StoragePrecision>;

  peano4::CellConnectivity            cellConnectivity{};
  tarch::Span<const int>              cells{};
  typename CellPool::View             nodes{};
  typename CellPool::ConstView        subcells{};
  const StoragePrecision*             subcellsToNodes{nullptr};
  double                              timeStamp{0.0};
  double                              timeStepSize{0.0};
  StoragePrecision*                   scratch{nullptr};
  typename Derived::RuntimeParameters parameters{};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(
    int                                    entry,
    tarch::accelerator::TeamHandle         team,
    exahype2::dg::MaxEigenvalueStatistics& accumulator
  ) const;
};

/**
 * The cells a subcell step advances, the local cells first, and the data it reads. A face status
 * half of at least Limited marks a side that recomputes. appliedFluxes holds on every face the
 * numerical flux of the Galerkin step that each side applies, the lower side first, and stays empty
 * without the coupling to the Galerkin flux.
 */
template <typename StoragePrecision, typename ComputePrecision>
struct exahype2::dg::limiting::SubcellRegion final {
  tarch::Span<const int>                                                      cells{};
  int                                                                         localCells{0};
  typename tarch::accelerator::ChunkedMemoryPool<StoragePrecision>::View      subcells{};
  exahype2::fv::HaloView<const StoragePrecision>                              halo{};
  tarch::accelerator::ChunkedMemoryPool<int>::ConstView                       faceStatuses{};
  typename tarch::accelerator::ChunkedMemoryPool<ComputePrecision>::ConstView appliedFluxes{};

  [[nodiscard]] INLINE_METHOD tarch::Span<const int> getCells(peano4::Adjacency adjacency) const;
};

/**
 * Writes the projection of the nodes of every listed cell on the Galerkin scheme into its subgrid.
 * Team entry projects the cells entry, entry + numberOfTeams and so on. The stages of the projection
 * lie in the scratch chunk of the team.
 */
template <typename Derived, typename StoragePrecision, typename ComputePrecision>
struct exahype2::dg::limiting::ProjectNodesOntoSubgrids final {
  using Kernel     = exahype2::dg::limiting::SubcellScheme<Derived, ComputePrecision>;
  using CellPool   = tarch::accelerator::ChunkedMemoryPool<StoragePrecision>;
  using StatusPool = tarch::accelerator::ChunkedMemoryPool<int>;

  tarch::Span<const int>         cells{};
  int                            numberOfTeams{1};
  typename CellPool::ConstView   nodes{};
  typename CellPool::View        subcells{};
  typename StatusPool::ConstView statuses{};
  const StoragePrecision*        nodesToSubcells{nullptr};
  StoragePrecision*              scratch{nullptr};

  INLINE_METHOD GPU_CALLABLE_METHOD void operator()(int entry, tarch::accelerator::TeamHandle team) const;
};
TARGET_DECLARE_END

#include "exahype2/dg/limiting/SubcellScheme.cpph"
