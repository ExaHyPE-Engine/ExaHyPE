// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "exahype2/dg/limiting/SubcellLimiter.h"

#include "exahype2/Limits.h"
#include "exahype2/RefinementCommand.h"
#include "exahype2/RefinementRequests.h"
#include "exahype2/TimeStepping.h"
#include "exahype2/dg/Basis.h"
#include "exahype2/dg/ader/Solver.h"
#include "exahype2/dg/limiting/LimiterStatus.h"
#include "exahype2/dg/limiting/SubcellScheme.h"
#include "exahype2/fv/Patch.h"
#include "exahype2/fv/ader/SubcellStep.h"
#include "exahype2/fv/reconstruction/Constant.h"
#include "exahype2/fv/reconstruction/WENO.h"
#include "exahype2/fv/reconstruction/weno/NonlinearWeights.h"
#include "exahype2/fv/singlestep/SubcellStep.h"
#include "peano4/CellConnectivity.h"
#include "peano4/Constants.h"
#include "peano4/Spacetree.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/ChunkedMemoryPool.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/accelerator/MemoryLocation.h"
#include "tarch/accelerator/ParallelFor.h"
#include "tarch/accelerator/ParallelReduce.h"
#include "tarch/accelerator/Range.h"
#include "tarch/accelerator/Reducer.h"
#include "tarch/accelerator/accelerator.h"
#include "tarch/la/Vector.h"
#include "tarch/mpi/Collectives.h"
#include "tarch/mpi/Rank.h"
#include "tarch/mpi/ReductionRecord.h"
#include "tarch/plotter/Format.h"
#include "tarch/testing/UnitTest.h"
#include "unittests/exahype2/dg/limiting/LimiterTestData.h"
#include "unittests/peano4/TestGrids.h"
#include "unittests/tarch/accelerator/ChunkedMemoryPoolTestData.h"

namespace {
  TARGET_DECLARE
  constexpr int SubdivisionFactor = peano4::SubdivisionFactor;
  /**
   * The smallest depth whose regular grid has at least three cells per axis.
   */
  constexpr int    Depth              = SubdivisionFactor >= 3 ? 1 : 2;
  constexpr int    CellsPerAxis       = peano4::power(SubdivisionFactor, Depth);
  constexpr int    RegularCells       = peano4::power(CellsPerAxis, DIMENSIONS);
  constexpr double CoarseWidth        = 1.0 / CellsPerAxis;
  constexpr int    Order              = 1;
  constexpr int    NodesPerAxis       = Order + 1;
  constexpr int    SubcellsPerAxis    = 2 * Order + 1;
  constexpr auto   EntriesPerOperator = static_cast<std::size_t>(NodesPerAxis) * NodesPerAxis;
  constexpr double TimeStepFactor     = 0.5;
  constexpr double ConstantState      = 1.0;
  TARGET_DECLARE_END

  const double QuadratureNodes[NodesPerAxis]   = {0.5 - 0.5 / std::sqrt(3.0), 0.5 + 0.5 / std::sqrt(3.0)};
  const double QuadratureWeights[NodesPerAxis] = {0.5, 0.5};

  double getBasisValue(const double x, const int node) {
    const int other = 1 - node;
    return (x - QuadratureNodes[other]) / (QuadratureNodes[node] - QuadratureNodes[other]);
  }

  double getBasisDerivative(const int node) {
    const int other = 1 - node;
    return 1.0 / (QuadratureNodes[node] - QuadratureNodes[other]);
  }

  /**
   * Returns a new device table with the values converted to Precision.
   */
  template <typename Precision>
  Precision* getTableOf(const std::vector<double>& values) {
    std::vector<Precision> converted(values.size());
    for (std::size_t entry = 0; entry < values.size(); entry++) {
      converted[entry] = static_cast<Precision>(values[entry]);
    }
    auto* const table = tarch::allocateMemory<Precision>(values.size(), tarch::MemoryLocation::Device);
    tarch::copyTo(table, converted.data(), converted.size(), tarch::MemoryLocation::Device);
    return table;
  }

  template <typename Precision>
  void dropTable(Precision*& table) {
    tarch::freeMemory(table, tarch::MemoryLocation::Device);
    table = nullptr;
  }

  std::vector<double> getTensorProduct(const std::vector<double>& entries, const int dimensions) {
    std::vector<double> result{1.0};
    for (int dimension = 0; dimension < dimensions; dimension++) {
      std::vector<double> next;
      for (const double left : result) {
        for (const double right : entries) {
          next.push_back(left * right);
        }
      }
      result = next;
    }
    return result;
  }

  /**
   * The Gauss-Legendre quadrature tables of order one in the layout of the generated tables.
   */
  template <typename Precision>
  class Quadrature final {
  public:
    static void initialise() {
      const std::vector<double> weights(QuadratureWeights, QuadratureWeights + NodesPerAxis);
      std::vector<double>       inverseWeights;
      inverseWeights.reserve(weights.size());
      for (const double weight : weights) {
        inverseWeights.push_back(1.0 / weight);
      }
      std::vector<double> inverseCellWeights;
      for (const double weight : getTensorProduct(weights, DIMENSIONS)) {
        inverseCellWeights.push_back(1.0 / weight);
      }
      QuadraturePoints1D             = getTableOf<Precision>({QuadratureNodes, QuadratureNodes + NodesPerAxis});
      QuadratureWeights1D            = getTableOf<Precision>(weights);
      InverseQuadratureWeights1D     = getTableOf<Precision>(inverseWeights);
      QuadratureWeightsOnFace        = getTableOf<Precision>(getTensorProduct(weights, DIMENSIONS - 1));
      QuadratureWeightsInCell        = getTableOf<Precision>(getTensorProduct(weights, DIMENSIONS));
      InverseQuadratureWeightsInCell = getTableOf<Precision>(inverseCellWeights);
    }

    static void deallocate() {
      dropTable(QuadraturePoints1D);
      dropTable(QuadratureWeights1D);
      dropTable(InverseQuadratureWeights1D);
      dropTable(QuadratureWeightsOnFace);
      dropTable(QuadratureWeightsInCell);
      dropTable(InverseQuadratureWeightsInCell);
    }

    inline static Precision* QuadraturePoints1D             = nullptr;
    inline static Precision* QuadratureWeights1D            = nullptr;
    inline static Precision* InverseQuadratureWeights1D     = nullptr;
    inline static Precision* QuadratureWeightsOnFace        = nullptr;
    inline static Precision* QuadratureWeightsInCell        = nullptr;
    inline static Precision* InverseQuadratureWeightsInCell = nullptr;
  };

  /**
   * The Gauss-Legendre operators of order one in the layout of the generated tables.
   */
  template <typename Precision>
  class DGMatrices final {
  public:
    static auto getPlotMatrix1D() {
      return exahype2::dg::getEquidistantInterpolationMatrix1D<NodesPerAxis, std::max(2 * NodesPerAxis - 1, 2)>(QuadratureNodes);
    }

    static void initialise() {
      std::vector<double> stiffness(EntriesPerOperator);
      std::vector<double> stiffnessTransposed(EntriesPerOperator);
      std::vector<double> derivative(EntriesPerOperator);
      std::vector<double> picard(EntriesPerOperator);
      std::vector<double> left(NodesPerAxis);
      std::vector<double> right(NodesPerAxis);
      for (int row = 0; row < NodesPerAxis; row++) {
        left[static_cast<std::size_t>(row)]  = getBasisValue(0.0, row);
        right[static_cast<std::size_t>(row)] = getBasisValue(1.0, row);
        for (int column = 0; column < NodesPerAxis; column++) {
          const auto   entry                   = static_cast<std::size_t>(row) * NodesPerAxis + column;
          const auto   transposedEntry         = static_cast<std::size_t>(column) * NodesPerAxis + row;
          const double value                   = QuadratureWeights[column] * getBasisDerivative(row);
          stiffness[entry]                     = value;
          stiffnessTransposed[transposedEntry] = value;
          derivative[entry]                    = getBasisDerivative(column);
          picard[entry]                        = getBasisValue(1.0, row) * getBasisValue(1.0, column) - value;
        }
      }
      // The Picard operator of two nodes inverts in closed form.
      const double              determinant = picard[0] * picard[3] - picard[1] * picard[2];
      const std::vector<double> inversePicard{
        picard[3] / determinant,
        -picard[1] / determinant,
        -picard[2] / determinant,
        picard[0] / determinant
      };
      const auto prolongation = exahype2::dg::transposePerChild<NodesPerAxis>(
        exahype2::dg::getInterpolationMatrix1D<NodesPerAxis>(QuadratureNodes)
      );
      const auto restriction = exahype2::dg::transposePerChild<NodesPerAxis>(
        exahype2::dg::getWeightedRestrictionMatrix1D<NodesPerAxis>(QuadratureNodes, QuadratureWeights)
      );
      StiffnessOperator1D           = getTableOf<Precision>(stiffness);
      StiffnessOperatorTransposed1D = getTableOf<Precision>(stiffnessTransposed);
      DerivativeOperator1D          = getTableOf<Precision>(derivative);
      InversePicardOperator1D       = getTableOf<Precision>(inversePicard);
      BasisFunctionValuesLeft1D     = getTableOf<Precision>(left);
      BasisFunctionValuesRight1D    = getTableOf<Precision>(right);
      ProlongationMatrix1D          = getTableOf<Precision>({prolongation.begin(), prolongation.end()});
      WeightedRestrictionMatrix1D   = getTableOf<Precision>({restriction.begin(), restriction.end()});
    }

    static void deallocate() {
      dropTable(StiffnessOperator1D);
      dropTable(StiffnessOperatorTransposed1D);
      dropTable(DerivativeOperator1D);
      dropTable(InversePicardOperator1D);
      dropTable(BasisFunctionValuesLeft1D);
      dropTable(BasisFunctionValuesRight1D);
      dropTable(ProlongationMatrix1D);
      dropTable(WeightedRestrictionMatrix1D);
    }

    inline static Precision* StiffnessOperator1D           = nullptr;
    inline static Precision* StiffnessOperatorTransposed1D = nullptr;
    inline static Precision* DerivativeOperator1D          = nullptr;
    inline static Precision* InversePicardOperator1D       = nullptr;
    inline static Precision* BasisFunctionValuesLeft1D     = nullptr;
    inline static Precision* BasisFunctionValuesRight1D    = nullptr;
    inline static Precision* ProlongationMatrix1D          = nullptr;
    inline static Precision* WeightedRestrictionMatrix1D   = nullptr;
  };

  /**
   * The projection tables of exahype2::dg::limiting::unittests::SubcellProjections on the device.
   */
  template <typename Precision>
  class SubcellProjection final {
  public:
    static void initialise() {
      static_assert(
        NodesPerAxis == exahype2::dg::limiting::unittests::StubLayout::NodesPerAxis
          and SubcellsPerAxis == exahype2::dg::limiting::unittests::StubLayout::SubcellsPerAxis,
        "The subcell limiter test and the limiter test data use the same polynomial order."
      );
      const exahype2::dg::limiting::unittests::SubcellProjections projections{};
      QuadraturePoints1D = getTableOf<Precision>(projections.quadraturePoints);
      NodesToSubcells1D  = getTableOf<Precision>(projections.nodesToSubcells);
      SubcellsToNodes1D  = getTableOf<Precision>(projections.subcellsToNodes);
      NodesToLobatto1D   = getTableOf<Precision>(projections.nodesToLobatto);
    }

    static void deallocate() {
      dropTable(QuadraturePoints1D);
      dropTable(NodesToSubcells1D);
      dropTable(SubcellsToNodes1D);
      dropTable(NodesToLobatto1D);
    }

    inline static Precision* QuadraturePoints1D = nullptr;
    inline static Precision* NodesToSubcells1D  = nullptr;
    inline static Precision* SubcellsToNodes1D  = nullptr;
    inline static Precision* NodesToLobatto1D   = nullptr;
  };

  template <typename Solver>
  using SolverOf =
    exahype2::dg::ader::Solver<Solver, double, double, exahype2::dg::limiting::SubcellLimiter<Solver, double, double, exahype2::fv::singlestep::SubcellStep>>;

  /**
   * The PDE terms of every test solver. A constant state stays constant under these terms.
   */
  struct CommonTerms {
    struct RuntimeParameters final {};

    static INLINE_METHOD GPU_CALLABLE_METHOD void initialCondition(
      double* const                                                 Q,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& x,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& h,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      Q[0] = ConstantState;
    }

    static INLINE_METHOD GPU_CALLABLE_METHOD void boundaryConditions(
      const double* const                                           inside,
      double* const                                                 outside,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& x,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& h,
      [[maybe_unused]] const double                                 t,
      [[maybe_unused]] const int                                    normal,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      outside[0] = inside[0];
    }

    static INLINE_METHOD GPU_CALLABLE_METHOD exahype2::RefinementCommand refinementCriterion(
      [[maybe_unused]] const double* const                          Q,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& x,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& h,
      [[maybe_unused]] const double                                 t,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      return exahype2::RefinementCommand::Keep;
    }

    static INLINE_METHOD GPU_CALLABLE_METHOD double maxEigenvalue(
      [[maybe_unused]] const double* const                          Q,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& x,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& h,
      [[maybe_unused]] const double                                 t,
      [[maybe_unused]] const double                                 dt,
      [[maybe_unused]] const int                                    normal,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      return 0.0;
    }

    static INLINE_METHOD GPU_CALLABLE_METHOD void flux(
      [[maybe_unused]] const double* const                          Q,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& x,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& h,
      [[maybe_unused]] const double                                 t,
      [[maybe_unused]] const double                                 dt,
      [[maybe_unused]] const int                                    normal,
      double* const                                                 F,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      F[0] = 0.0;
    }
  };

  using RuntimeParameters = CommonTerms::RuntimeParameters;

  struct AcceptingSolver final : SolverOf<AcceptingSolver>, CommonTerms {
    static constexpr int  DGOrder                    = ::Order;
    static constexpr int  NumberOfUnknowns           = 1;
    static constexpr int  NumberOfAuxiliaryVariables = 0;
    static constexpr bool IsLinear                   = false;
    static constexpr int  NumberOfPointSources       = 0;
    static constexpr int  NumberOfObservables        = 0;
    static constexpr int  PatchSize                  = ::SubcellsPerAxis;

    static constexpr exahype2::TimeStepping::Rule TimeSteppingRule = exahype2::TimeStepping::Rule::Fixed;

    using Reconstruction         = exahype2::fv::reconstruction::Constant;
    using FallbackReconstruction = void;

    template <typename Precision>
    using Quadrature = ::Quadrature<Precision>;
    template <typename Precision>
    using DGMatrices = ::DGMatrices<Precision>;
    template <typename Precision>
    using SubcellProjection = ::SubcellProjection<Precision>;

    AcceptingSolver() :
      SolverOf<AcceptingSolver>(TimeStepFactor, "AcceptingSolver", {{"q", 1}}, 0.0, 0.0) {}

    static INLINE_METHOD GPU_CALLABLE_METHOD bool isPhysicallyAdmissible(
      [[maybe_unused]] const double* const                          Q,
      [[maybe_unused]] const int                                    numberOfStates,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& x,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& h,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      return true;
    }
  };

  struct RejectingSolver final : SolverOf<RejectingSolver>, CommonTerms {
    static constexpr int  DGOrder                    = ::Order;
    static constexpr int  NumberOfUnknowns           = 1;
    static constexpr int  NumberOfAuxiliaryVariables = 0;
    static constexpr bool IsLinear                   = false;
    static constexpr int  NumberOfPointSources       = 0;
    static constexpr int  NumberOfObservables        = 0;
    static constexpr int  PatchSize                  = ::SubcellsPerAxis;

    static constexpr exahype2::TimeStepping::Rule TimeSteppingRule = exahype2::TimeStepping::Rule::Fixed;

    using Reconstruction         = exahype2::fv::reconstruction::Constant;
    using FallbackReconstruction = void;

    template <typename Precision>
    using Quadrature = ::Quadrature<Precision>;
    template <typename Precision>
    using DGMatrices = ::DGMatrices<Precision>;
    template <typename Precision>
    using SubcellProjection = ::SubcellProjection<Precision>;

    RejectingSolver() :
      SolverOf<RejectingSolver>(TimeStepFactor, "RejectingSolver", {{"q", 1}}, 0.0, 0.0) {}

    static INLINE_METHOD GPU_CALLABLE_METHOD bool isPhysicallyAdmissible(
      [[maybe_unused]] const double* const                          Q,
      [[maybe_unused]] const int                                    numberOfStates,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& x,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& h,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      return false;
    }
  };

  /**
   * A solver that rejects the candidate of the cell at the origin corner of the domain.
   */
  struct CornerSolver final : SolverOf<CornerSolver>, CommonTerms {
    static constexpr int  DGOrder                    = ::Order;
    static constexpr int  NumberOfUnknowns           = 1;
    static constexpr int  NumberOfAuxiliaryVariables = 0;
    static constexpr bool IsLinear                   = false;
    static constexpr int  NumberOfPointSources       = 0;
    static constexpr int  NumberOfObservables        = 0;
    static constexpr int  PatchSize                  = ::SubcellsPerAxis;

    static constexpr exahype2::TimeStepping::Rule TimeSteppingRule = exahype2::TimeStepping::Rule::Fixed;

    using Reconstruction         = exahype2::fv::reconstruction::Constant;
    using FallbackReconstruction = void;

    template <typename Precision>
    using Quadrature = ::Quadrature<Precision>;
    template <typename Precision>
    using DGMatrices = ::DGMatrices<Precision>;
    template <typename Precision>
    using SubcellProjection = ::SubcellProjection<Precision>;

    CornerSolver() :
      SolverOf<CornerSolver>(TimeStepFactor, "CornerSolver", {{"q", 1}}, 0.0, 0.0) {}

    static INLINE_METHOD GPU_CALLABLE_METHOD bool isPhysicallyAdmissible(
      [[maybe_unused]] const double* const                          Q,
      [[maybe_unused]] const int                                    numberOfStates,
      const tarch::la::Vector<DIMENSIONS, double>&                  x,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& h,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        if (x(axis) > CoarseWidth) {
          return true;
        }
      }
      return false;
    }
  };

  const peano4::CellConnectivity& buildGrid() {
    peano4::unittests::buildRegularGrid(Depth);
    return peano4::Spacetree::getInstance().getCellConnectivity();
  }

  exahype2::Limits getLimitsOfTheDomain() {
    exahype2::Limits limits;
    limits.terminalTime           = 1.0;
    limits.minAdmissiblePatchSize = 0.0;
    limits.maxAdmissiblePatchSize = 1.0;
    limits.maxAdmissibleMeshWidth = CoarseWidth;
    return limits;
  }

  TARGET_DECLARE
  /**
   * Increments the accumulator for every node of one cell that differs from the constant state.
   */
  template <typename Pool>
  struct CountMismatchesAgainstTheConstantState final {
    static constexpr int NodesInCell = exahype2::dg::getNodesPerCell(NodesPerAxis);

    peano4::CellConnectivity cellConnectivity{};
    typename Pool::ConstView solution{};
    double                   tolerance{0.0};

    INLINE_METHOD GPU_CALLABLE_METHOD void operator()(const int entry, int& accumulator) const {
      const double* const values = solution.getChunk(cellConnectivity.getCells()[entry]);
      for (int node = 0; node < NodesInCell; node++) {
        if (std::abs(values[node] - ConstantState) > tolerance) {
          accumulator++;
        }
      }
    }
  };
  TARGET_DECLARE_END

  /**
   * Counts the nodes of every cell whose value differs from the constant by more than tolerance.
   */
  template <typename Solver>
  int getNumberOfMismatches(
    const Solver&                   solver,
    const peano4::CellConnectivity& cellConnectivity,
    const double                    tolerance
  ) {
    int result = 0;
    tarch::accelerator::parallelReduce(
      tarch::accelerator::Range(cellConnectivity.getCells().size),
      CountMismatchesAgainstTheConstantState<typename Solver::CellPool>{
        cellConnectivity.onDevice(),
        solver.getSolution().getView(),
        tolerance
      },
      tarch::accelerator::Sum<int>{result}
    );
    return result;
  }

  /**
   * Reduces the values of solver over all ranks in the one allreduce that ends a step of a run.
   */
  template <typename Solver>
  void finishStep(Solver& solver) {
    tarch::mpi::ReductionRecord record;
    solver.addLocalValuesToGlobalReduction(record);
    record.allreduce(tarch::mpi::Rank::getInstance().getCommunicator());
    solver.readValuesFromGlobalReduction(record);
  }

  /**
   * Initialises solver on the regular grid, runs steps time steps and returns the cell
   * connectivity of this rank.
   */
  template <typename Solver>
  const peano4::CellConnectivity& advance(Solver& solver, const int steps) {
    const auto& cellConnectivity = buildGrid();
    solver.setLimits(getLimitsOfTheDomain());
    solver.allocate(cellConnectivity, RuntimeParameters{});
    exahype2::RefinementRequests requests;
    requests.clear(cellConnectivity.getNumberOfSlots());
    solver.initialise(cellConnectivity, requests, RuntimeParameters{});
    finishStep(solver);
    for (int step = 0; step < steps; step++) {
      requests.clear(cellConnectivity.getNumberOfSlots());
      solver.performTimeStep(cellConnectivity, requests, RuntimeParameters{});
      finishStep(solver);
    }
    return cellConnectivity;
  }
} // namespace

UNIT_TEST("An accepted free stream stays on the Galerkin scheme bitwise") {
  GIVEN("A solver that accepts every candidate") {
    AcceptingSolver solver;

    WHEN("The solver runs its initialisation and two time steps on a regular grid over every rank") {
      const auto& cellConnectivity = advance(solver, 2);
      const int   mismatches = peano4::unittests::getGlobalSumOf(getNumberOfMismatches(solver, cellConnectivity, 0.0));
      const int   cells      = peano4::unittests::getGlobalSumOf(cellConnectivity.getCells().size);

      THEN("Every node keeps the constant bitwise, every cell stays regular and the time stamp is TimeStepFactor") {
        VALIDATE_EQUALS(mismatches, 0);
        VALIDATE_EQUALS(cells, RegularCells);
        VALIDATE_EQUALS(solver.getLimiter().getNumberOfTroubledCells(), 0);
        VALIDATE_EQUALS(solver.getLimiter().getGlobalNumberOfTroubledCells(), 0);
        VALIDATE_EQUALS(solver.getLimiter().getNumberOfRecomputedCells(), 0);
        VALIDATE_EQUALS(solver.getLimiter().getNumberOfCellsOnSubcellScheme(), 0);
        VALIDATE_NUMERICAL_EQUALS(solver.getTimeStepping().getTimeStamp(), TimeStepFactor);
      }
    }
    solver.release();
  }
}

UNIT_TEST("A rejected free stream recomputes every cell on the subcell scheme and keeps the constant") {
  GIVEN("A solver that rejects every candidate") {
    RejectingSolver solver;

    WHEN("The solver runs its initialisation and two time steps on a regular grid over every rank") {
      const auto& cellConnectivity = advance(solver, 2);
      const int   cellsOfThisRank  = cellConnectivity.getCells().size;
      const int   cells            = peano4::unittests::getGlobalSumOf(cellsOfThisRank);
      const int   mismatches       = peano4::unittests::getGlobalSumOf(
        getNumberOfMismatches(solver, cellConnectivity, tarch::testing::NumericalTolerance)
      );

      THEN("The subgrids keep the constant and every cell turns troubled and stays on the subcell scheme") {
        VALIDATE_EQUALS(mismatches, 0);
        VALIDATE_EQUALS(solver.getLimiter().getGlobalNumberOfTroubledCells(), cells);
        VALIDATE_EQUALS(solver.getLimiter().getNumberOfTroubledCells(), cellsOfThisRank);
        VALIDATE_EQUALS(solver.getLimiter().getNumberOfRecomputedCells(), cellsOfThisRank);
        VALIDATE_EQUALS(solver.getLimiter().getNumberOfCellsOnSubcellScheme(), cellsOfThisRank);
      }
    }
    solver.release();
  }
}

UNIT_TEST("One troubled cell spreads two rings of neighbours onto the subcell scheme") {
  static_assert(CellsPerAxis >= 3, "The test needs at least three cells per axis.");
  GIVEN("A solver that rejects the candidate of the cell at the origin corner of the domain") {
    CornerSolver solver;

    WHEN("The solver runs its initialisation and one time step on a regular grid over every rank") {
      const auto& cellConnectivity = advance(solver, 1);
      const int   mismatches       = peano4::unittests::getGlobalSumOf(
        getNumberOfMismatches(solver, cellConnectivity, tarch::testing::NumericalTolerance)
      );
      const int troubled   = peano4::unittests::getGlobalSumOf(solver.getLimiter().getNumberOfTroubledCells());
      const int recomputed = peano4::unittests::getGlobalSumOf(solver.getLimiter().getNumberOfRecomputedCells());
      const int subcell    = peano4::unittests::getGlobalSumOf(solver.getLimiter().getNumberOfCellsOnSubcellScheme());

      THEN("The corner cell turns troubled, one cell per axis limited and one per axis and pair of axes halo") {
        VALIDATE_EQUALS(mismatches, 0);
        VALIDATE_EQUALS(troubled, 1);
        VALIDATE_EQUALS(solver.getLimiter().getGlobalNumberOfTroubledCells(), 1);
        VALIDATE_EQUALS(recomputed - troubled, DIMENSIONS);
        VALIDATE_EQUALS(subcell - recomputed, DIMENSIONS * (DIMENSIONS + 1) / 2);
      }
    }
    solver.release();
  }
}

UNIT_TEST("The subgrid boundary conditions fill the boundary faces of the cells on the subcell scheme only") {
  GIVEN("A regular grid, a halo of ones in lower and twos in upper face halves and every other cell limited") {
    using Scheme                      = exahype2::dg::limiting::SubcellScheme<CornerSolver, double>;
    constexpr int    ValuesPerHalf    = Scheme::HaloValuesPerFace / 2;
    constexpr double LowerHalfValue   = 1.0;
    constexpr double UpperHalfValue   = 2.0;
    constexpr int    StatusEntryIndex = static_cast<int>(exahype2::dg::limiting::StatusEntry::Status);
    const auto&      cellConnectivity = buildGrid();

    tarch::accelerator::ChunkedMemoryPool<double> halo(Scheme::HaloValuesPerFace, tarch::MemoryLocation::Device);
    halo.reserve(cellConnectivity.getNumberOfFaces());
    std::vector<double> haloOnHost = tarch::accelerator::unittests::getChunksOf(halo);
    const auto          paddedFace = static_cast<std::size_t>(halo.getPaddedChunkSize());
    for (int face = 0; face < cellConnectivity.getNumberOfFaces(); face++) {
      for (int value = 0; value < Scheme::HaloValuesPerFace; value++) {
        haloOnHost[static_cast<std::size_t>(face) * paddedFace + static_cast<std::size_t>(value)] =
          value < ValuesPerHalf ? LowerHalfValue : UpperHalfValue;
      }
    }
    tarch::accelerator::unittests::setChunksOf(halo, haloOnHost);

    tarch::accelerator::ChunkedMemoryPool<int> statuses(exahype2::dg::limiting::NumberOfStatusEntries);
    statuses.reserve(cellConnectivity.getNumberOfSlots());
    std::vector<int> statusesOnHost = tarch::accelerator::unittests::getChunksOf(statuses);
    const auto       paddedStatus   = static_cast<std::size_t>(statuses.getPaddedChunkSize());
    const auto       cells          = cellConnectivity.getCells();
    for (int entry = 0; entry < cells.size; entry++) {
      statusesOnHost[static_cast<std::size_t>(cells[entry]) * paddedStatus + StatusEntryIndex] = static_cast<int>(
        entry % 2 == 0 ? exahype2::dg::limiting::LimiterStatus::Limited : exahype2::dg::limiting::LimiterStatus::Regular
      );
    }
    tarch::accelerator::unittests::setChunksOf(statuses, statusesOnHost);

    WHEN("The subgrid boundary conditions run on the local boundary faces") {
      const auto boundaryFaces =
        cellConnectivity.onDevice().getFaces(peano4::Adjacency::Local, peano4::FaceKind::Boundary);
      tarch::accelerator::parallelFor(
        tarch::accelerator::Range(boundaryFaces.size * exahype2::fv::Patch<CornerSolver, double>::VolumesPerLayer),
        exahype2::dg::limiting::ApplySubgridBoundaryConditions<CornerSolver, double, double>{
          {cellConnectivity.onDevice(), boundaryFaces, exahype2::fv::HaloView<double>{halo.getView()}, 0.0},
          std::as_const(statuses).getView()
        }
      );
      const std::vector<double> filledHalo = tarch::accelerator::unittests::getChunksOf(halo);

      THEN("The outer half of a face takes the inner value beside a limited cell and keeps its value otherwise") {
        for (const int face : cellConnectivity.getFaces(peano4::Adjacency::Local, peano4::FaceKind::Boundary)) {
          const int  lowerCell = cellConnectivity.getFaceCell(face, 0);
          const int  slot      = lowerCell >= 0 ? lowerCell : cellConnectivity.getFaceCell(face, 1);
          const bool onScheme  = statusesOnHost[static_cast<std::size_t>(slot) * paddedStatus + StatusEntryIndex]
            != static_cast<int>(exahype2::dg::limiting::LimiterStatus::Regular);
          const int  outerHalf = lowerCell >= 0 ? 1 : 0;
          const auto firstOuter =
            static_cast<std::size_t>(face) * paddedFace + static_cast<std::size_t>(outerHalf * ValuesPerHalf);
          const double innerValue = lowerCell >= 0 ? LowerHalfValue : UpperHalfValue;
          const double outerValue = lowerCell >= 0 ? UpperHalfValue : LowerHalfValue;
          VALIDATE_EQUALS(filledHalo[firstOuter], onScheme ? innerValue : outerValue, face, onScheme);
        }
      }
    }
  }
}

UNIT_TEST("A plot of cells on the subcell scheme writes every file and allocates host copies only with a GPU backend") {
  GIVEN("A solver that rejects every candidate after one time step on a regular grid over every rank") {
    RejectingSolver   solver;
    const auto&       cellConnectivity = advance(solver, 1);
    const auto&       rank             = tarch::mpi::Rank::getInstance();
    const std::string outputDirectory =
      (tarch::testing::getWritableTestDirectory() / "SubcellLimiterPlotTest").string() + "/";
    const std::string           vtuName = "RejectingSolver-0_000000-rank-" + std::to_string(rank.getRank()) + ".vtu";
    const std::filesystem::path vtuPath = std::filesystem::path(outputDirectory) / "patch" / vtuName;
    std::filesystem::create_directories(outputDirectory + "patch/");

    WHEN("The solver plots its cells and every rank looks for its file") {
      const tarch::AllocatedBytes bytesBeforeThePlot = solver.getAllocatedBytes();
      solver.plot(cellConnectivity, tarch::plotter::Format::VTU, outputDirectory, RuntimeParameters{});
      const tarch::AllocatedBytes bytesAfterThePlot = solver.getAllocatedBytes();
      const bool                  fileExists        = std::filesystem::exists(vtuPath);
      tarch::mpi::barrier(rank.getCommunicator());
      if (rank.isGlobalMaster()) {
        std::filesystem::remove_all(outputDirectory);
      }

      THEN("Every cell lies on the subcell scheme, the file exists and the host bytes grow for device data only") {
        const auto& solution = solver.getSolution();
        VALIDATE_EQUALS(solver.getLimiter().getNumberOfCellsOnSubcellScheme(), cellConnectivity.getCells().size);
        VALIDATE(fileExists, vtuPath.string());
        if (solution.isHostAccessible()) {
          VALIDATE_EQUALS(bytesAfterThePlot.host, bytesBeforeThePlot.host);
        } else {
          VALIDATE(bytesAfterThePlot.host > bytesBeforeThePlot.host + solution.getAllocatedBytes().device);
        }
        VALIDATE_EQUALS(bytesAfterThePlot.device, bytesBeforeThePlot.device);
      }
    }
    solver.release();
  }
}

UNIT_TEST("A release frees every pool that the allocation reserved, the pools of the limiter included") {
  GIVEN("A solver that accepts every candidate and a regular grid") {
    const auto&     cellConnectivity = buildGrid();
    AcceptingSolver solver;
    solver.setLimits(getLimitsOfTheDomain());
    const std::size_t bytesBeforeTheAllocation = solver.getAllocatedBytes().getTotal();

    WHEN("The solver allocates its pools on the grid and releases them") {
      solver.allocate(cellConnectivity, RuntimeParameters{});
      const std::size_t bytesAfterTheAllocation        = solver.getAllocatedBytes().getTotal();
      const std::size_t limiterBytesAfterTheAllocation = solver.getLimiter().getAllocatedBytes().getTotal();
      solver.release();

      THEN("The solver and its limiter occupy bytes between the allocation and the release only") {
        VALIDATE_EQUALS(bytesBeforeTheAllocation, std::size_t{0});
        VALIDATE(bytesAfterTheAllocation > 0);
        VALIDATE(limiterBytesAfterTheAllocation > 0);
        VALIDATE_EQUALS(solver.getAllocatedBytes().getTotal(), std::size_t{0});
      }
    }
  }
}

namespace {
  /**
   * Overwrites every entry of table and its point mirror with their mean, as the generator of the
   * projection tables does. The butterfly projections of the limiter require that symmetry.
   */
  void averageMirrorPairs(std::vector<double>& table, const int rows, const int columns) {
    for (int row = 0; row < rows; row++) {
      for (int column = 0; column < columns; column++) {
        const std::size_t entry  = static_cast<std::size_t>(row) * columns + column;
        const std::size_t mirror = static_cast<std::size_t>(rows - 1 - row) * columns + (columns - 1 - column);
        const double      mean   = 0.5 * (table[entry] + table[mirror]);
        table[entry]             = mean;
        table[mirror]            = mean;
      }
    }
  }

  /**
   * The projection tables between the two Gauss-Legendre nodes and Subcells subcells per axis. The
   * projection onto the nodes is the L2 projection of the subcell averages and keeps the cell mean.
   */
  template <typename Precision, int Subcells>
  class ConservativeSubcellProjection final {
  public:
    static void initialise() {
      std::vector<double> nodesToSubcells(static_cast<std::size_t>(NodesPerAxis) * Subcells);
      std::vector<double> subcellsToNodes(static_cast<std::size_t>(Subcells) * NodesPerAxis);
      std::vector<double> nodesToLobatto(EntriesPerOperator);
      for (int node = 0; node < NodesPerAxis; node++) {
        for (int subcell = 0; subcell < Subcells; subcell++) {
          const double valueAtCentre = getBasisValue((subcell + 0.5) / Subcells, node);
          nodesToSubcells[static_cast<std::size_t>(node) * Subcells + subcell] = valueAtCentre;
          subcellsToNodes[static_cast<std::size_t>(subcell) * NodesPerAxis + node] =
            valueAtCentre / (Subcells * QuadratureWeights[node]);
        }
        nodesToLobatto[static_cast<std::size_t>(node) * NodesPerAxis]     = getBasisValue(0.0, node);
        nodesToLobatto[static_cast<std::size_t>(node) * NodesPerAxis + 1] = getBasisValue(1.0, node);
      }
      averageMirrorPairs(nodesToSubcells, NodesPerAxis, Subcells);
      averageMirrorPairs(subcellsToNodes, Subcells, NodesPerAxis);
      averageMirrorPairs(nodesToLobatto, NodesPerAxis, NodesPerAxis);
      QuadraturePoints1D = getTableOf<Precision>({QuadratureNodes, QuadratureNodes + NodesPerAxis});
      NodesToSubcells1D  = getTableOf<Precision>(nodesToSubcells);
      SubcellsToNodes1D  = getTableOf<Precision>(subcellsToNodes);
      NodesToLobatto1D   = getTableOf<Precision>(nodesToLobatto);
    }

    static void deallocate() {
      dropTable(QuadraturePoints1D);
      dropTable(NodesToSubcells1D);
      dropTable(SubcellsToNodes1D);
      dropTable(NodesToLobatto1D);
    }

    inline static Precision* QuadraturePoints1D = nullptr;
    inline static Precision* NodesToSubcells1D  = nullptr;
    inline static Precision* SubcellsToNodes1D  = nullptr;
    inline static Precision* NodesToLobatto1D   = nullptr;
  };

  TARGET_DECLARE
  constexpr double Pi = 3.14159265358979323846;
  constexpr int    CellsPerAxisBesideCentre =
    peano4::power(peano4::SubdivisionFactor, peano4::unittests::DepthWithCoarseCellsBesideTheCentreBlock);

  /**
   * The advection velocity along an axis.
   */
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr double getVelocity(const int axis) { return 1.0 / (1 << axis); }
  TARGET_DECLARE_END
} // namespace

namespace exahype2::dg::limiting::unittests {
  TARGET_DECLARE
  struct AdvectionParameters final {
    bool   rejects{false};
    double rejectedX{0.5};
    double rejectedOther{0.5};
  };
  TARGET_DECLARE_END

  /**
   * Linear advection of one unknown with getVelocity() on the periodic unit square or cube, limited
   * with Stepper on Subcells subcells per axis with Reconstruct. When parameters.rejects holds, the
   * solver rejects the candidate of the cell at (parameters.rejectedX, 0.5, ...) and accepts every
   * other one.
   */
  template <template <typename, typename, typename> class Stepper, int Subcells, typename Reconstruct>
  struct AdvectionSolver final
    : exahype2::dg::ader::Solver<
        AdvectionSolver<Stepper, Subcells, Reconstruct>,
        double,
        double,
        exahype2::dg::limiting::
          SubcellLimiter<AdvectionSolver<Stepper, Subcells, Reconstruct>, double, double, Stepper>> {
    using Base = exahype2::dg::ader::Solver<
      AdvectionSolver<Stepper, Subcells, Reconstruct>,
      double,
      double,
      exahype2::dg::limiting::SubcellLimiter<AdvectionSolver<Stepper, Subcells, Reconstruct>, double, double, Stepper>>;
    using RuntimeParameters = AdvectionParameters;

    static constexpr int    DGOrder                    = ::Order;
    static constexpr int    NumberOfUnknowns           = 1;
    static constexpr int    NumberOfAuxiliaryVariables = 0;
    static constexpr bool   IsLinear                   = false;
    static constexpr int    NumberOfPointSources       = 0;
    static constexpr int    NumberOfObservables        = 0;
    static constexpr double DmpRelaxationParameter     = 0.0;
    static constexpr double DmpDifferencesScaling      = 0.0;
    static constexpr int    PatchSize                  = Subcells;

    static constexpr exahype2::TimeStepping::Rule TimeSteppingRule = exahype2::TimeStepping::Rule::Adaptive;

    using Reconstruction         = Reconstruct;
    using FallbackReconstruction = void;

    template <typename Precision>
    using Quadrature = ::Quadrature<Precision>;
    template <typename Precision>
    using DGMatrices = ::DGMatrices<Precision>;
    template <typename Precision>
    using SubcellProjection = ::ConservativeSubcellProjection<Precision, Subcells>;

    AdvectionSolver() :
      Base(TimeStepFactor, "AdvectionSolver", {{"q", 1}}, 0.0, 0.0) {}

    static INLINE_METHOD GPU_CALLABLE_METHOD void initialCondition(
      double* const                                                 Q,
      const tarch::la::Vector<DIMENSIONS, double>&                  x,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& h,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      double phase = 0.0;
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        phase += x(axis);
      }
      Q[0] = 1.0 + 0.5 * std::sin(2.0 * Pi * phase);
    }

    static INLINE_METHOD GPU_CALLABLE_METHOD void boundaryConditions(
      const double* const                                           inside,
      double* const                                                 outside,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& x,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& h,
      [[maybe_unused]] const double                                 t,
      [[maybe_unused]] const int                                    normal,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      outside[0] = inside[0];
    }

    static INLINE_METHOD GPU_CALLABLE_METHOD exahype2::RefinementCommand refinementCriterion(
      [[maybe_unused]] const double* const                          Q,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& x,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& h,
      [[maybe_unused]] const double                                 t,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      return exahype2::RefinementCommand::Keep;
    }

    template <typename Precision>
    static INLINE_METHOD GPU_CALLABLE_METHOD double maxEigenvalue(
      [[maybe_unused]] const Precision* const                       Q,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& x,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& h,
      [[maybe_unused]] const double                                 t,
      [[maybe_unused]] const double                                 dt,
      const int                                                     normal,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      return getVelocity(normal);
    }

    template <typename Precision>
    static INLINE_METHOD GPU_CALLABLE_METHOD void flux(
      const Precision* const                                        Q,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& x,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& h,
      [[maybe_unused]] const double                                 t,
      [[maybe_unused]] const double                                 dt,
      const int                                                     normal,
      Precision* const                                              F,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      F[0] = static_cast<Precision>(getVelocity(normal)) * Q[0];
    }

    template <typename Precision>
    static INLINE_METHOD GPU_CALLABLE_METHOD bool isPhysicallyAdmissible(
      [[maybe_unused]] const Precision* const                       Q,
      [[maybe_unused]] const int                                    numberOfStates,
      const tarch::la::Vector<DIMENSIONS, double>&                  x,
      const tarch::la::Vector<DIMENSIONS, double>&                  h,
      const RuntimeParameters&                                      parameters
    ) {
      if (not parameters.rejects) {
        return true;
      }
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        const double target = axis == 0 ? parameters.rejectedX : parameters.rejectedOther;
        if (std::abs(x(axis) - target) > 0.25 * h(axis)) {
          return true;
        }
      }
      return false;
    }
  };
} // namespace exahype2::dg::limiting::unittests

namespace {
  using AdvectionParameters = exahype2::dg::limiting::unittests::AdvectionParameters;

  using GodunovAdvectionSolver = exahype2::dg::limiting::unittests::AdvectionSolver<
    exahype2::fv::singlestep::SubcellStep,
    ::SubcellsPerAxis,
    exahype2::fv::reconstruction::Constant>;

  using WENOAdvectionSolver = exahype2::dg::limiting::unittests::AdvectionSolver<
    exahype2::fv::ader::SubcellStep,
    4,
    exahype2::fv::reconstruction::WENO<2, exahype2::fv::reconstruction::weno::JiangShu<8>>>;

  TARGET_DECLARE
  /**
   * Adds the integral of the unknown over one cell to the accumulator.
   */
  template <typename Pool>
  struct IntegrateOverCells final {
    static constexpr int NodesInCell = exahype2::dg::getNodesPerCell(NodesPerAxis);

    peano4::CellConnectivity cellConnectivity{};
    typename Pool::ConstView solution{};

    INLINE_METHOD GPU_CALLABLE_METHOD void operator()(const int entry, double& accumulator) const {
      const int           cell   = cellConnectivity.getCells()[entry];
      const auto          width  = cellConnectivity.getCellWidth(cell);
      const double* const values = solution.getChunk(cell);
      double              volume = 1.0;
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        volume *= width(axis);
      }
      // Both Gauss-Legendre weights are one half.
      for (int node = 0; node < NodesInCell; node++) {
        accumulator += volume / NodesInCell * values[node];
      }
    }
  };
  TARGET_DECLARE_END

  /**
   * Returns the integral of the unknown over the cells of every rank.
   */
  template <typename Solver>
  double getMass(const Solver& solver, const peano4::CellConnectivity& cellConnectivity) {
    double result = 0.0;
    tarch::accelerator::parallelReduce(
      tarch::accelerator::Range(cellConnectivity.getCells().size),
      IntegrateOverCells<typename Solver::CellPool>{cellConnectivity.onDevice(), solver.getSolution().getView()},
      tarch::accelerator::Sum<double>{result}
    );
    double globalResult = 0.0;
    tarch::mpi::allreduce(
      &result,
      &globalResult,
      1,
      MPI_DOUBLE,
      MPI_SUM,
      tarch::mpi::Rank::getInstance().getCommunicator()
    );
    return globalResult;
  }

  /**
   * The masses before and after one limited step, its time step size and the cell counts of the
   * limiter, summed over the ranks.
   */
  struct StepResult final {
    double massBefore{0.0};
    double massAfter{0.0};
    double timeStepSize{0.0};
    int    cells{0};
    int    troubled{0};
    int    recomputed{0};
    int    onSubcellScheme{0};
  };

  /**
   * Initialises Solver on the periodic grid of depth, with the centre cell refined once when
   * refinesCentre holds, advances Galerkin steps until the time stamp is positive so the limited
   * step projects from the Galerkin solution rather than the sampled initial condition, then runs
   * one limited step rejecting the cell at (rejectedX, rejectedOther, ...) and returns the step
   * result.
   */
  template <typename Solver>
  StepResult runLimitedStep(
    const int    depth,
    const bool   refinesCentre,
    const double rejectedX     = 0.5,
    const double rejectedOther = 0.5
  ) {
    peano4::unittests::buildRegularGrid(depth, std::bitset<DIMENSIONS>((1ULL << DIMENSIONS) - 1));
    if (refinesCentre) {
      peano4::unittests::refineGrid({peano4::unittests::getRefinementOfCentreCell(depth)});
    }
    const auto& cellConnectivity  = peano4::Spacetree::getInstance().getCellConnectivity();
    auto        limits            = getLimitsOfTheDomain();
    limits.maxAdmissibleMeshWidth = 1.0;
    const AdvectionParameters galerkinParameters{false, rejectedX, rejectedOther};
    const AdvectionParameters limitedParameters{true, rejectedX, rejectedOther};
    Solver                    solver;
    solver.setLimits(limits);
    solver.allocate(cellConnectivity, galerkinParameters);
    exahype2::RefinementRequests requests;
    requests.clear(cellConnectivity.getNumberOfSlots());
    solver.initialise(cellConnectivity, requests, galerkinParameters);
    finishStep(solver);
    while (solver.getTimeStepping().getTimeStamp() <= 0.0) {
      requests.clear(cellConnectivity.getNumberOfSlots());
      solver.performTimeStep(cellConnectivity, requests, galerkinParameters);
      finishStep(solver);
    }
    const double massBefore = getMass(solver, cellConnectivity);
    requests.clear(cellConnectivity.getNumberOfSlots());
    solver.performTimeStep(cellConnectivity, requests, limitedParameters);
    finishStep(solver);
    const double massAfter = getMass(solver, cellConnectivity);
    StepResult   result{
      massBefore,
      massAfter,
      solver.getTimeStepping().getTimeStepSizeOfLastStep(),
      peano4::unittests::getGlobalSumOf(cellConnectivity.getCells().size),
      solver.getLimiter().getGlobalNumberOfTroubledCells(),
      peano4::unittests::getGlobalSumOf(solver.getLimiter().getNumberOfRecomputedCells()),
      peano4::unittests::getGlobalSumOf(solver.getLimiter().getNumberOfCellsOnSubcellScheme())
    };
    solver.release();
    return result;
  }

  /**
   * Returns the lower coordinate along each axis of the block that getRefinementOfCentreCell()
   * refines on DepthWithCoarseCellsBesideTheCentreBlock.
   */
  double getRefinedBlockLowerEdge() {
    const int centreIndex = CellsPerAxisBesideCentre / 2;
    const int ringRadius  = (peano4::unittests::getNumberOfCellsPerAxisRefinedAroundTheCentre() - 1) / 2;
    return static_cast<double>(centreIndex - ringRadius) / CellsPerAxisBesideCentre;
  }

  /**
   * Returns the centre coordinate of the coarse centre cell (lattice index CellsPerAxisBesideCentre / 2)
   * on DepthWithCoarseCellsBesideTheCentreBlock.
   */
  double getCoarseCentreCellCoordinate() {
    return (static_cast<double>(CellsPerAxisBesideCentre / 2) + 0.5) / CellsPerAxisBesideCentre;
  }

  /**
   * Returns the centre coordinate of a fine cell inside the coarse centre cell on
   * DepthWithCoarseCellsBesideTheCentreBlock.
   */
  double getFineCentreCellCoordinate() {
    constexpr int FineCellsPerAxis = CellsPerAxisBesideCentre * peano4::SubdivisionFactor;
    const int     fineIndex        = (CellsPerAxisBesideCentre / 2) * peano4::SubdivisionFactor + peano4::SubdivisionFactor / 2;
    return (static_cast<double>(fineIndex) + 0.5) / FineCellsPerAxis;
  }
} // namespace

UNIT_TEST("A limited step of the single-step stepper conserves the mass of a periodic advection") {
  constexpr int Depth       = peano4::unittests::DepthWithCoarseCellsBesideTheCentreBlock;
  const double  centreCoord = getCoarseCentreCellCoordinate();
  GIVEN("A Godunov-limited advection that rejects the centre cell of a periodic regular grid") {
    WHEN("The solver runs a limited step after advancing past t = 0") {
      const auto result = runLimitedStep<GodunovAdvectionSolver>(Depth, false, centreCoord, centreCoord);

      THEN("Troubled, limited, halo and regular cells coexist and the total mass stays to rounding") {
        VALIDATE(result.timeStepSize > 0.0, result.timeStepSize);
        VALIDATE_EQUALS(result.troubled, 1);
        VALIDATE(result.recomputed > result.troubled, result.recomputed);
        VALIDATE(result.onSubcellScheme > result.recomputed, result.onSubcellScheme);
        VALIDATE(result.cells > result.onSubcellScheme, result.cells);
        VALIDATE(
          std::abs(result.massAfter - result.massBefore) <= 1.0e-12 * std::abs(result.massBefore),
          result.massBefore,
          result.massAfter
        );
      }
    }
  }
}

UNIT_TEST("A limited step of the ADER-WENO stepper conserves the mass of a periodic advection") {
  constexpr int Depth       = peano4::unittests::DepthWithCoarseCellsBesideTheCentreBlock;
  const double  centreCoord = getCoarseCentreCellCoordinate();
  GIVEN("An ADER-WENO-limited advection that rejects the centre cell of a periodic regular grid") {
    WHEN("The solver runs a limited step after advancing past t = 0") {
      const auto result = runLimitedStep<WENOAdvectionSolver>(Depth, false, centreCoord, centreCoord);

      THEN("Troubled, limited, halo and regular cells coexist and the total mass stays to rounding") {
        VALIDATE(result.timeStepSize > 0.0, result.timeStepSize);
        VALIDATE_EQUALS(result.troubled, 1);
        VALIDATE(result.recomputed > result.troubled, result.recomputed);
        VALIDATE(result.onSubcellScheme > result.recomputed, result.onSubcellScheme);
        VALIDATE(result.cells > result.onSubcellScheme, result.cells);
        VALIDATE(
          std::abs(result.massAfter - result.massBefore) <= 1.0e-12 * std::abs(result.massBefore),
          result.massBefore,
          result.massAfter
        );
      }
    }
  }
}

UNIT_TEST(
  "A limited step conserves the mass across a level jump where fine cells recompute beside Galerkin coarse cells"
) {
  constexpr int    Depth     = peano4::unittests::DepthWithCoarseCellsBesideTheCentreBlock;
  constexpr double FineWidth = 1.0 / (CellsPerAxisBesideCentre * peano4::SubdivisionFactor);
  // Reject the second fine cell inside the refined block so its Limited neighbour borders the coarse cell.
  const double rejectedX     = getRefinedBlockLowerEdge() + 1.5 * FineWidth;
  const double rejectedOther = getFineCentreCellCoordinate();
  GIVEN("A periodic grid whose centre block is refined and a solver that rejects a fine cell one cell from the jump") {
    WHEN("The Godunov limiter runs a limited step") {
      const auto result = runLimitedStep<GodunovAdvectionSolver>(Depth, true, rejectedX, rejectedOther);

      THEN("The total mass stays to rounding") {
        VALIDATE(result.timeStepSize > 0.0, result.timeStepSize);
        VALIDATE_EQUALS(result.troubled, 1);
        VALIDATE(result.recomputed > result.troubled, result.recomputed);
        VALIDATE(result.onSubcellScheme > result.recomputed, result.onSubcellScheme);
        VALIDATE(result.cells > result.onSubcellScheme, result.cells, result.onSubcellScheme);
        VALIDATE(
          std::abs(result.massAfter - result.massBefore) <= 1.0e-12 * std::abs(result.massBefore),
          result.massBefore,
          result.massAfter
        );
      }
    }
    WHEN("The ADER-WENO limiter runs a limited step") {
      const auto result = runLimitedStep<WENOAdvectionSolver>(Depth, true, rejectedX, rejectedOther);

      THEN("The total mass stays to rounding") {
        VALIDATE(result.timeStepSize > 0.0, result.timeStepSize);
        VALIDATE_EQUALS(result.troubled, 1);
        VALIDATE(result.recomputed > result.troubled, result.recomputed);
        VALIDATE(result.onSubcellScheme > result.recomputed, result.onSubcellScheme);
        VALIDATE(result.cells > result.onSubcellScheme, result.cells, result.onSubcellScheme);
        VALIDATE(
          std::abs(result.massAfter - result.massBefore) <= 1.0e-12 * std::abs(result.massBefore),
          result.massBefore,
          result.massAfter
        );
      }
    }
  }
}

UNIT_TEST(
  "A limited step conserves the mass across a level jump where a coarse cell recomputes beside Galerkin fine cells"
) {
  constexpr int    Depth              = peano4::unittests::DepthWithCoarseCellsBesideTheCentreBlock;
  constexpr double CoarseWidthOnDepth = 1.0 / CellsPerAxisBesideCentre;
  // Reject the coarse cell one cell outside the refined block so its Limited neighbour borders the fine cells.
  const double rejectedX     = getRefinedBlockLowerEdge() - 1.5 * CoarseWidthOnDepth;
  const double rejectedOther = getCoarseCentreCellCoordinate();
  // On Peano (9 cells/axis, 4 coarse outside the 5-cell refined block), only the +x Limited neighbour touches
  // the refined block. On Hilbert (8 cells/axis, 3 coarse outside), both +x and -x Limited neighbours do.
  constexpr int NumberOfRefinedSides  = peano4::SubdivisionFactor >= 3 ? 1 : 2;
  constexpr int CoarseCrossNeighbours = peano4::power(3, DIMENSIONS - 1);
  constexpr int ExpectedOnSubcellScheme =
    1 + 2 * DIMENSIONS + 2 * DIMENSIONS * DIMENSIONS + NumberOfRefinedSides * (peano4::SubfacesPerFace - 1);
  constexpr int ExpectedOnSubcellSchemeWithCornerHalos =
    (3 + 2 * DIMENSIONS + NumberOfRefinedSides * (peano4::SubfacesPerFace - 1)) * CoarseCrossNeighbours;
  GIVEN(
    "A periodic grid whose centre block is refined and a solver that rejects a coarse cell one cell from the jump"
  ) {
    WHEN("The Godunov limiter runs a limited step") {
      const auto result = runLimitedStep<GodunovAdvectionSolver>(Depth, true, rejectedX, rejectedOther);

      THEN("The coarse limited cell touches fine halo cells and the total mass stays to rounding") {
        VALIDATE(result.timeStepSize > 0.0, result.timeStepSize);
        VALIDATE_EQUALS(result.troubled, 1);
        VALIDATE_EQUALS(result.recomputed, 1 + 2 * DIMENSIONS);
        VALIDATE_EQUALS(result.onSubcellScheme, ExpectedOnSubcellScheme);
        VALIDATE(result.cells > result.onSubcellScheme, result.cells, result.onSubcellScheme);
        VALIDATE(
          std::abs(result.massAfter - result.massBefore) <= 1.0e-12 * std::abs(result.massBefore),
          result.massBefore,
          result.massAfter
        );
      }
    }
    WHEN("The ADER-WENO limiter runs a limited step") {
      const auto result = runLimitedStep<WENOAdvectionSolver>(Depth, true, rejectedX, rejectedOther);

      THEN("The coarse limited cell touches fine halo cells and the total mass stays to rounding") {
        VALIDATE(result.timeStepSize > 0.0, result.timeStepSize);
        VALIDATE_EQUALS(result.troubled, 1);
        VALIDATE_EQUALS(result.recomputed, 1 + 2 * DIMENSIONS);
        VALIDATE_EQUALS(result.onSubcellScheme, ExpectedOnSubcellSchemeWithCornerHalos);
        VALIDATE(result.cells > result.onSubcellScheme, result.cells, result.onSubcellScheme);
        VALIDATE(
          std::abs(result.massAfter - result.massBefore) <= 1.0e-12 * std::abs(result.massBefore),
          result.massBefore,
          result.massAfter
        );
      }
    }
  }
}

namespace exahype2::dg::limiting::unittests {
  struct PositiveBoundaryWENOAdvectionSolver final
    : exahype2::dg::ader::Solver<
        PositiveBoundaryWENOAdvectionSolver,
        double,
        double,
        exahype2::dg::limiting::
          SubcellLimiter<PositiveBoundaryWENOAdvectionSolver, double, double, exahype2::fv::ader::SubcellStep>> {
    using Base = exahype2::dg::ader::Solver<
      PositiveBoundaryWENOAdvectionSolver,
      double,
      double,
      exahype2::dg::limiting::
        SubcellLimiter<PositiveBoundaryWENOAdvectionSolver, double, double, exahype2::fv::ader::SubcellStep>>;
    using RuntimeParameters = AdvectionParameters;

    static constexpr int    DGOrder                    = ::Order;
    static constexpr int    NumberOfUnknowns           = 1;
    static constexpr int    NumberOfAuxiliaryVariables = 0;
    static constexpr bool   IsLinear                   = false;
    static constexpr int    NumberOfPointSources       = 0;
    static constexpr int    NumberOfObservables        = 0;
    static constexpr double DmpRelaxationParameter     = 0.0;
    static constexpr double DmpDifferencesScaling      = 0.0;
    static constexpr int    PatchSize                  = 4;

    static constexpr exahype2::TimeStepping::Rule TimeSteppingRule = exahype2::TimeStepping::Rule::Adaptive;

    using Reconstruction         = exahype2::fv::reconstruction::WENO<2, exahype2::fv::reconstruction::weno::JiangShu<8>>;
    using FallbackReconstruction = void;

    template <typename Precision>
    using Quadrature = ::Quadrature<Precision>;
    template <typename Precision>
    using DGMatrices = ::DGMatrices<Precision>;
    template <typename Precision>
    using SubcellProjection = ::ConservativeSubcellProjection<Precision, PatchSize>;

    PositiveBoundaryWENOAdvectionSolver() :
      Base(TimeStepFactor, "PositiveBoundaryWENOAdvectionSolver", {{"q", 1}}, 0.0, 0.0) {}

    static INLINE_METHOD GPU_CALLABLE_METHOD void initialCondition(
      double* const Q,
      const tarch::la::Vector<DIMENSIONS, double>&,
      const tarch::la::Vector<DIMENSIONS, double>&,
      const RuntimeParameters&
    ) {
      Q[0] = 2.0;
    }

    static INLINE_METHOD GPU_CALLABLE_METHOD void boundaryConditions(
      const double* const inside,
      double* const       outside,
      const tarch::la::Vector<DIMENSIONS, double>&,
      const tarch::la::Vector<DIMENSIONS, double>&,
      double,
      int,
      const RuntimeParameters&
    ) {
      // Produces NaN if ever called on a zeroed halo outside the valid projected neighborhood.
      outside[0] = inside[0] > 0.5 ? inside[0] : std::numeric_limits<double>::quiet_NaN();
    }

    static INLINE_METHOD GPU_CALLABLE_METHOD exahype2::RefinementCommand refinementCriterion(
      const double*,
      const tarch::la::Vector<DIMENSIONS, double>&,
      const tarch::la::Vector<DIMENSIONS, double>&,
      double,
      const RuntimeParameters&
    ) {
      return exahype2::RefinementCommand::Keep;
    }

    template <typename Precision>
    static INLINE_METHOD GPU_CALLABLE_METHOD double maxEigenvalue(
      const Precision*,
      const tarch::la::Vector<DIMENSIONS, double>&,
      const tarch::la::Vector<DIMENSIONS, double>&,
      double,
      double,
      const int normal,
      const RuntimeParameters&
    ) {
      return getVelocity(normal);
    }

    template <typename Precision>
    static INLINE_METHOD GPU_CALLABLE_METHOD void flux(
      const Precision* const Q,
      const tarch::la::Vector<DIMENSIONS, double>&,
      const tarch::la::Vector<DIMENSIONS, double>&,
      double,
      double,
      const int        normal,
      Precision* const F,
      const RuntimeParameters&
    ) {
      F[0] = static_cast<Precision>(getVelocity(normal)) * Q[0];
    }

    template <typename Precision>
    static INLINE_METHOD GPU_CALLABLE_METHOD bool isPhysicallyAdmissible(
      const Precision* const                       Q,
      const int                                    numberOfStates,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      const RuntimeParameters&                     parameters
    ) {
      for (int state = 0; state < numberOfStates; state++) {
        if (not std::isfinite(Q[state]) or Q[state] <= static_cast<Precision>(0.5)) {
          return false;
        }
      }
      if (not parameters.rejects) {
        return true;
      }
      bool matches = true;
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        matches = matches and std::abs(x(axis) - parameters.rejectedX) < 0.25 * h(axis);
      }
      return not matches;
    }
  };
} // namespace exahype2::dg::limiting::unittests

UNIT_TEST(
  "The ADER-WENO subcell limiter fills non-periodic domain corners without evaluating boundary conditions on unprojected halo cells"
) {
  GIVEN("A non-periodic regular grid and an ADER-WENO subcell limiter rejecting the corner cell") {
    constexpr int Depth = 2;
    peano4::unittests::buildRegularGrid(Depth, std::bitset<DIMENSIONS>(0));
    const auto&  cellConnectivity = peano4::Spacetree::getInstance().getCellConnectivity();
    const double cellWidth        = 1.0 / peano4::power(peano4::SubdivisionFactor, Depth);
    auto         limits           = getLimitsOfTheDomain();
    limits.maxAdmissibleMeshWidth = 1.0;

    exahype2::dg::limiting::unittests::PositiveBoundaryWENOAdvectionSolver solver;
    solver.setLimits(limits);
    solver.allocate(cellConnectivity, AdvectionParameters{false, 0.5 * cellWidth});
    exahype2::RefinementRequests requests;
    requests.clear(cellConnectivity.getNumberOfSlots());
    solver.initialise(cellConnectivity, requests, AdvectionParameters{false, 0.5 * cellWidth});
    finishStep(solver);
    while (solver.getTimeStepping().getTimeStamp() <= 0.0) {
      requests.clear(cellConnectivity.getNumberOfSlots());
      solver.performTimeStep(cellConnectivity, requests, AdvectionParameters{false, 0.5 * cellWidth});
      finishStep(solver);
    }

    WHEN("The solver runs a limited step rejecting the lower domain corner cell") {
      const double massBefore = getMass(solver, cellConnectivity);
      requests.clear(cellConnectivity.getNumberOfSlots());
      solver.performTimeStep(cellConnectivity, requests, AdvectionParameters{true, 0.5 * cellWidth});
      finishStep(solver);
      const double massAfter = getMass(solver, cellConnectivity);

      THEN("The step completes with finite states, preserves the uniform state and evaluates boundary conditions safely") {
        VALIDATE_EQUALS(solver.getLimiter().getGlobalNumberOfTroubledCells(), 1);
        VALIDATE(std::isfinite(massAfter), massAfter);
        VALIDATE(std::abs(massAfter - massBefore) <= 1.0e-12 * std::abs(massBefore), massBefore, massAfter);
      }
    }
    solver.release();
  }
}

namespace {
  template <typename T>
  concept HasHaloValuesPerFace = requires { T::HaloValuesPerFace; };
} // namespace

UNIT_TEST("SubcellScheme exposes HaloValuesPerFace only for uniform halo layouts") {
  using UniformScheme = exahype2::dg::limiting::SubcellScheme<GodunovAdvectionSolver, double>;
  using WenoScheme = exahype2::dg::limiting::SubcellScheme<
    exahype2::dg::limiting::unittests::PositiveBoundaryWENOAdvectionSolver,
    double>;

  static_assert(not UniformScheme::HasCornerHalos);
  static_assert(HasHaloValuesPerFace<UniformScheme>);
  static_assert(WenoScheme::HasCornerHalos);
  static_assert(not HasHaloValuesPerFace<WenoScheme>);

  for (int axis = 0; axis < DIMENSIONS; axis++) {
    VALIDATE_EQUALS(UniformScheme::getHaloValuesPerFace(axis), UniformScheme::HaloValuesPerFace, axis);
    const auto byAxis = WenoScheme::getHaloValuesPerFaceByAxis();
    VALIDATE_EQUALS(WenoScheme::getHaloValuesPerFace(axis), byAxis[static_cast<std::size_t>(axis)], axis);
  }
  VALIDATE(WenoScheme::getHaloValuesPerFace(1) > WenoScheme::getHaloValuesPerFace(0));
}
