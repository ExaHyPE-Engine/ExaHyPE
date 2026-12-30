// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "exahype2/dg/rk/Solver.h"

#include "exahype2/Limits.h"
#include "exahype2/RefinementCommand.h"
#include "exahype2/RefinementRequests.h"
#include "exahype2/dg/Basis.h"
#include "peano4/CellConnectivity.h"
#include "peano4/Constants.h"
#include "peano4/Loop.h"
#include "peano4/RefinementRequest.h"
#include "peano4/Regrid.h"
#include "peano4/Spacetree.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/Termination.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/accelerator/MemoryLocation.h"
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
#include "unittests/peano4/TestGrids.h"

namespace {
  TARGET_DECLARE
  constexpr int    SubdivisionFactor    = peano4::SubdivisionFactor;
  constexpr int    Depth                = peano4::unittests::DepthWithCoarseCellsBesideTheCentreBlock;
  constexpr int    CellsPerAxis         = peano4::power(SubdivisionFactor, Depth);
  constexpr int    NumberOfRegularCells = peano4::power(CellsPerAxis, DIMENSIONS);
  constexpr double CoarseCellSize       = 1.0 / CellsPerAxis;
  constexpr int    Order                = 1;
  constexpr int    RungeKuttaOrder      = 2;
  constexpr int    NodesPerAxis         = Order + 1;
  constexpr int    NodesPerCell         = exahype2::dg::getNodesPerCell(NodesPerAxis);
  constexpr double TimeStepFactor       = 0.5;
  constexpr double FixedTimeStepSize    = TimeStepFactor / (RungeKuttaOrder * RungeKuttaOrder);
  TARGET_DECLARE_END

  const double     NodePositions[NodesPerAxis] = {0.5 - 0.5 / std::sqrt(3.0), 0.5 + 0.5 / std::sqrt(3.0)};
  constexpr double NodeWeights[NodesPerAxis]   = {0.5, 0.5};

  double getBasisValue(const double x, const int node) {
    double result = 1.0;
    for (int other = 0; other < NodesPerAxis; other++) {
      if (other != node) {
        result *= (x - NodePositions[other]) / (NodePositions[node] - NodePositions[other]);
      }
    }
    return result;
  }

  double getBasisDerivative(const int node) {
    const int other = 1 - node;
    return 1.0 / (NodePositions[node] - NodePositions[other]);
  }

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

  std::vector<double> getTensorProduct(const std::vector<double>& entries, const int numberOfAxes) {
    std::vector<double> result{1.0};
    for (int axis = 0; axis < numberOfAxes; axis++) {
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

  template <typename Precision>
  class Quadrature final {
  public:
    static void initialise() {
      const std::vector<double> weights(NodeWeights, NodeWeights + NodesPerAxis);
      std::vector<double>       inverseWeights;
      inverseWeights.reserve(weights.size());
      for (const double weight : weights) {
        inverseWeights.push_back(1.0 / weight);
      }
      std::vector<double> inverseCellWeights;
      for (const double weight : getTensorProduct(weights, DIMENSIONS)) {
        inverseCellWeights.push_back(1.0 / weight);
      }
      QuadraturePoints               = getTableOf<Precision>({NodePositions, NodePositions + NodesPerAxis});
      QuadratureWeights              = getTableOf<Precision>(weights);
      InverseQuadratureWeights       = getTableOf<Precision>(inverseWeights);
      QuadratureWeightsOnFace        = getTableOf<Precision>(getTensorProduct(weights, DIMENSIONS - 1));
      QuadratureWeightsInCell        = getTableOf<Precision>(getTensorProduct(weights, DIMENSIONS));
      InverseQuadratureWeightsInCell = getTableOf<Precision>(inverseCellWeights);
    }

    static void deallocate() {
      dropTable(QuadraturePoints);
      dropTable(QuadratureWeights);
      dropTable(InverseQuadratureWeights);
      dropTable(QuadratureWeightsOnFace);
      dropTable(QuadratureWeightsInCell);
      dropTable(InverseQuadratureWeightsInCell);
    }

    inline static Precision* QuadraturePoints               = nullptr;
    inline static Precision* QuadratureWeights              = nullptr;
    inline static Precision* InverseQuadratureWeights       = nullptr;
    inline static Precision* QuadratureWeightsOnFace        = nullptr;
    inline static Precision* QuadratureWeightsInCell        = nullptr;
    inline static Precision* InverseQuadratureWeightsInCell = nullptr;
  };

  template <typename Precision>
  class DGMatrices final {
  public:
    static void initialise() {
      std::vector<double> derivative(static_cast<std::size_t>(NodesPerAxis) * NodesPerAxis);
      std::vector<double> left(NodesPerAxis);
      std::vector<double> right(NodesPerAxis);
      for (int row = 0; row < NodesPerAxis; row++) {
        left[static_cast<std::size_t>(row)]  = getBasisValue(0.0, row);
        right[static_cast<std::size_t>(row)] = getBasisValue(1.0, row);
        for (int column = 0; column < NodesPerAxis; column++) {
          derivative[static_cast<std::size_t>(row) * NodesPerAxis + column] = getBasisDerivative(column);
        }
      }
      const auto interpolation = exahype2::dg::transposePerChild<NodesPerAxis>(
        exahype2::dg::getInterpolationMatrix<NodesPerAxis>(NodePositions)
      );
      const auto restriction = exahype2::dg::transposePerChild<NodesPerAxis>(
        exahype2::dg::getWeightedRestrictionMatrix<NodesPerAxis>(NodePositions, NodeWeights)
      );
      DerivativeOperator        = getTableOf<Precision>(derivative);
      BasisFunctionValuesLeft   = getTableOf<Precision>(left);
      BasisFunctionValuesRight  = getTableOf<Precision>(right);
      InterpolationMatrix       = getTableOf<Precision>({interpolation.begin(), interpolation.end()});
      WeightedRestrictionMatrix = getTableOf<Precision>({restriction.begin(), restriction.end()});
    }

    static void deallocate() {
      dropTable(DerivativeOperator);
      dropTable(BasisFunctionValuesLeft);
      dropTable(BasisFunctionValuesRight);
      dropTable(InterpolationMatrix);
      dropTable(WeightedRestrictionMatrix);
    }

    inline static Precision* DerivativeOperator        = nullptr;
    inline static Precision* BasisFunctionValuesLeft   = nullptr;
    inline static Precision* BasisFunctionValuesRight  = nullptr;
    inline static Precision* InterpolationMatrix       = nullptr;
    inline static Precision* WeightedRestrictionMatrix = nullptr;
  };

  struct RuntimeParameters final {};

  template <typename Solver>
  struct CommonTerms {
    using RuntimeParameters = ::RuntimeParameters;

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

  struct FixedRuleTerms {
    static constexpr int                   DGOrder                    = ::Order;
    static constexpr int                   RungeKuttaOrder            = ::RungeKuttaOrder;
    static constexpr int                   NumberOfUnknowns           = 1;
    static constexpr int                   NumberOfAuxiliaryVariables = 0;
    [[maybe_unused]] static constexpr bool IsLinear                   = false;

    static constexpr exahype2::TimeStepping::Rule TimeSteppingRule = exahype2::TimeStepping::Rule::Fixed;
    static constexpr std::array<int, 1>           MeasuredUnknowns{0};

    static INLINE_METHOD GPU_CALLABLE_METHOD double getProfile(const tarch::la::Vector<DIMENSIONS, double>& x) {
      double value = 1.0;
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        value += (axis + 2.0) * x(axis);
      }
      return value;
    }

    static INLINE_METHOD GPU_CALLABLE_METHOD void initialCondition(
      double* const                                                 Q,
      const tarch::la::Vector<DIMENSIONS, double>&                  x,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& h,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      Q[0] = getProfile(x);
    }

    static INLINE_METHOD GPU_CALLABLE_METHOD void analyticalSolution(
      const tarch::la::Vector<DIMENSIONS, double>& x,
      [[maybe_unused]] const double                t,
      [[maybe_unused]] const double                dt,
      [[maybe_unused]] const double* const         Q,
      double* const                                solution,
      [[maybe_unused]] const RuntimeParameters&    parameters
    ) {
      solution[0] = getProfile(x);
    }
  };

  struct FixedRuleSolver final : exahype2::dg::rk::Solver<FixedRuleSolver, double, double>,
                                 CommonTerms<FixedRuleSolver>,
                                 FixedRuleTerms {
    template <typename Precision>
    using Quadrature = ::Quadrature<Precision>;
    template <typename Precision>
    using DGMatrices = ::DGMatrices<Precision>;

    FixedRuleSolver() :
      Solver(TimeStepFactor, "FixedRuleSolver", {{"q", 1}}) {}
  };

  struct FacePlottingFixedRuleSolver final : exahype2::dg::rk::Solver<FacePlottingFixedRuleSolver, double, double>,
                                             CommonTerms<FacePlottingFixedRuleSolver>,
                                             FixedRuleTerms {
    template <typename Precision>
    using Quadrature = ::Quadrature<Precision>;
    template <typename Precision>
    using DGMatrices = ::DGMatrices<Precision>;

    FacePlottingFixedRuleSolver() :
      Solver(TimeStepFactor, "FixedRuleSolver", {{"q", 1}}) {}

    static bool plotsFace(
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& x,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& h,
      [[maybe_unused]] const int                                    normal,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      return true;
    }
  };

  struct AdaptiveSolver final : exahype2::dg::rk::Solver<AdaptiveSolver, double, double>, CommonTerms<AdaptiveSolver> {
    static constexpr int                   DGOrder                    = ::Order;
    static constexpr int                   RungeKuttaOrder            = ::RungeKuttaOrder;
    static constexpr int                   NumberOfUnknowns           = 1;
    static constexpr int                   NumberOfAuxiliaryVariables = 0;
    [[maybe_unused]] static constexpr bool IsLinear                   = false;

    static constexpr exahype2::TimeStepping::Rule TimeSteppingRule = exahype2::TimeStepping::Rule::Adaptive;

    template <typename Precision>
    using Quadrature = ::Quadrature<Precision>;
    template <typename Precision>
    using DGMatrices = ::DGMatrices<Precision>;

    AdaptiveSolver() :
      Solver(TimeStepFactor, "AdaptiveSolver", {{"q", 1}}) {}

    static INLINE_METHOD GPU_CALLABLE_METHOD void initialCondition(
      double* const                                                 Q,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& x,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& h,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      Q[0] = 1.0;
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
      return 1.0;
    }
  };

  struct SourceSolver final : exahype2::dg::rk::Solver<SourceSolver, double, double>, CommonTerms<SourceSolver> {
    static constexpr int                   DGOrder                    = ::Order;
    static constexpr int                   RungeKuttaOrder            = ::RungeKuttaOrder;
    static constexpr int                   NumberOfUnknowns           = 1;
    static constexpr int                   NumberOfAuxiliaryVariables = 0;
    [[maybe_unused]] static constexpr bool IsLinear                   = false;

    static constexpr exahype2::TimeStepping::Rule TimeSteppingRule = exahype2::TimeStepping::Rule::Fixed;

    template <typename Precision>
    using Quadrature = ::Quadrature<Precision>;
    template <typename Precision>
    using DGMatrices = ::DGMatrices<Precision>;

    static constexpr double InitialValue = 1.0;

    SourceSolver() :
      Solver(TimeStepFactor, "SourceSolver", {{"q", 1}}) {}

    static INLINE_METHOD GPU_CALLABLE_METHOD void initialCondition(
      double* const                                                 Q,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& x,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& h,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      Q[0] = InitialValue;
    }

    static INLINE_METHOD GPU_CALLABLE_METHOD void sourceTerm(
      [[maybe_unused]] const double* const                          Q,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& x,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& h,
      [[maybe_unused]] const double                                 t,
      [[maybe_unused]] const double                                 dt,
      double* const                                                 S,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      S[0] = 1.0;
    }
  };

  const peano4::CellConnectivity& buildGrid() {
    peano4::unittests::buildRegularGrid(Depth);
    return peano4::Spacetree::getInstance().getCellConnectivity();
  }

  template <typename Solver>
  void finishStep(Solver& solver) {
    tarch::mpi::ReductionRecord record;
    solver.addLocalValuesToGlobalReduction(record);
    record.allreduce(tarch::mpi::Rank::getInstance().getCommunicator());
    solver.readValuesFromGlobalReduction(record);
  }

  template <typename Solver>
  void regridWithLiveData(
    Solver&                                       solver,
    const std::vector<peano4::RefinementRequest>& refinementRequests,
    exahype2::RefinementRequests&                 requests
  ) {
    auto&          spacetree = peano4::Spacetree::getInstance();
    peano4::Regrid regrid;
    if (not spacetree.regrid(refinementRequests, regrid)) {
      tarch::terminateWithError("Terminated because the regrid of the test grid left the grid unchanged");
    }
    const auto& cellConnectivity = spacetree.getCellConnectivity();
    requests.clear(cellConnectivity.getNumberOfSlots());
    solver.regrid(cellConnectivity, regrid, requests, RuntimeParameters{});
    spacetree.finishRegrid();
    finishStep(solver);
  }

  int getNumberOfCellsOfLevel(const peano4::CellConnectivity& cellConnectivity, const int level) {
    return cellConnectivity.getCells(peano4::Adjacency::Local, level).size
      + cellConnectivity.getCells(peano4::Adjacency::Remote, level).size;
  }

  exahype2::Limits getLimitsOfTheDomain() {
    exahype2::Limits limits;
    limits.endTime               = 1.0;
    limits.minAdmissibleCellSize = 0.0;
    limits.maxAdmissibleCellSize = 1.0;
    limits.maxAdmissibleMeshSize = CoarseCellSize;
    return limits;
  }

  std::vector<std::string> readLinesOf(const std::string& fileName) {
    std::vector<std::string> lines;
    std::ifstream            file(fileName);
    std::string              line;
    while (std::getline(file, line)) {
      lines.push_back(line);
    }
    return lines;
  }

  TARGET_DECLARE
  template <typename Pool, typename Expected>
  struct CountMismatchesAgainstExpected final {
    peano4::CellConnectivity cellConnectivity{};
    typename Pool::ConstView solution{};
    const double*            quadraturePoints{nullptr};
    Expected                 expected{};

    INLINE_METHOD GPU_CALLABLE_METHOD void operator()(const int entry, int& accumulator) const {
      const int                             cell = cellConnectivity.getCells()[entry];
      tarch::la::Vector<DIMENSIONS, double> cellCentre;
      tarch::la::Vector<DIMENSIONS, double> cellSize;
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        cellCentre(axis) = cellConnectivity.getCellCentre(cell, axis);
        cellSize(axis)   = cellConnectivity.getCellSize(cell, axis);
      }
      const double* const values = solution.getChunk(cell);
      peano4::dForEach(NodesPerAxis, [&](const tarch::la::Vector<DIMENSIONS, int>& node) {
        const auto   position = exahype2::dg::getQuadraturePoint(cellCentre, cellSize, node, quadraturePoints);
        const double value    = values[peano4::dLinearised(node, NodesPerAxis)];
        if (std::abs(value - expected(position)) > tarch::testing::NumericalTolerance) {
          accumulator++;
        }
      });
    }
  };
  TARGET_DECLARE_END

  template <typename Solver, typename Expected>
  int getNumberOfMismatches(
    const Solver&                   solver,
    const peano4::CellConnectivity& cellConnectivity,
    const Expected                  expected
  ) {
    int numberOfMismatches = 0;
    tarch::accelerator::parallelReduce(
      tarch::accelerator::Range(cellConnectivity.getCells().size),
      CountMismatchesAgainstExpected<typename Solver::CellPool, Expected>{
        cellConnectivity.onDevice(),
        solver.getSolution().getView(),
        Quadrature<double>::QuadraturePoints,
        expected
      },
      tarch::accelerator::Sum<int>{numberOfMismatches}
    );
    return numberOfMismatches;
  }

  struct LinearProfile final {
    GPU_CALLABLE_METHOD double operator()(const tarch::la::Vector<DIMENSIONS, double>& x) const {
      return FixedRuleSolver::getProfile(x);
    }
  };

  struct ConstantProfile final {
    double value{0.0};

    GPU_CALLABLE_METHOD double operator()([[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& x) const {
      return value;
    }
  };

  int getNumberOfMismatchesAgainstTheProfile(
    const FixedRuleSolver&          solver,
    const peano4::CellConnectivity& cellConnectivity
  ) {
    return getNumberOfMismatches(solver, cellConnectivity, LinearProfile{});
  }

  void validateTheEstimatesCoverEverySlot(
    const FixedRuleSolver&          solver,
    const peano4::CellConnectivity& cellConnectivity
  ) {
    VALIDATE(solver.getEstimates().getCapacity() >= cellConnectivity.getNumberOfSlots());
  }
} // namespace

UNIT_TEST("The initialisation writes the initial condition into every node") {
  GIVEN("A solver without flux and a regular grid over every rank") {
    const auto&                  cellConnectivity = buildGrid();
    FixedRuleSolver              solver;
    exahype2::RefinementRequests requests;

    WHEN("The solver votes on the grid construction with a maximum admissible size below the cell size") {
      auto constructionLimits                  = getLimitsOfTheDomain();
      constructionLimits.maxAdmissibleCellSize = CoarseCellSize / SubdivisionFactor;
      solver.setLimits(constructionLimits);
      requests.clear(cellConnectivity.getNumberOfSlots());
      solver.requestRefinementForGridConstruction(cellConnectivity, requests, RuntimeParameters{});
      const auto constructionRequests = requests.getRefinementRequests(cellConnectivity);

      THEN("Every cell requests its refinement") {
        VALIDATE_EQUALS(static_cast<int>(constructionRequests.size()), NumberOfRegularCells);
      }

      AND_WHEN("The solver allocates with the domain limits and initialises every cell with an erase request") {
        solver.setLimits(getLimitsOfTheDomain());
        solver.allocate(cellConnectivity, RuntimeParameters{});
        requests.clear(cellConnectivity.getNumberOfSlots());
        requests.merge(exahype2::RefinementCommand::Erase, cellConnectivity.getCells());
        solver.initialise(cellConnectivity, requests, RuntimeParameters{});
        finishStep(solver);
        const int  numberOfCells      = peano4::unittests::getGlobalSumOf(cellConnectivity.getCells().size);
        const auto refinementRequests = requests.getRefinementRequests(cellConnectivity);
        const int  numberOfMismatches =
          peano4::unittests::getGlobalSumOf(getNumberOfMismatchesAgainstTheProfile(solver, cellConnectivity));

        THEN("Every node stores the profile, the grid stays regular and the solver overrules every erase request") {
          VALIDATE_EQUALS(numberOfMismatches, 0);
          VALIDATE_EQUALS(solver.getNumberOfDOFs(), NodesPerCell);
          VALIDATE_EQUALS(numberOfCells, NumberOfRegularCells);
          VALIDATE_NUMERICAL_EQUALS(solver.getTimeStepping().getMinMeshSize(), CoarseCellSize);
          VALIDATE_NUMERICAL_EQUALS(solver.getTimeStepping().getMaxMeshSize(), CoarseCellSize);
          VALIDATE(refinementRequests.empty());
          VALIDATE(solver.getEstimates().getCapacity() >= cellConnectivity.getNumberOfSlots());
          VALIDATE(solver.getAllocatedBytes().getTotal() > 0);
        }
      }
    }
    solver.release();
  }
}

UNIT_TEST("A time step without flux keeps the solution and advances the time stamp") {
  GIVEN("A solver without flux initialised on a regular grid") {
    const auto&     cellConnectivity = buildGrid();
    FixedRuleSolver solver;
    solver.setLimits(getLimitsOfTheDomain());
    solver.allocate(cellConnectivity, RuntimeParameters{});
    exahype2::RefinementRequests requests;
    requests.clear(cellConnectivity.getNumberOfSlots());
    solver.initialise(cellConnectivity, requests, RuntimeParameters{});
    finishStep(solver);

    WHEN("The solver performs three time steps") {
      const double        firstStepSize = solver.getTimeStepping().getTimeStepSize();
      std::vector<int>    numberOfMismatchesOfStep;
      std::vector<double> timeStampOfStep;
      std::vector<double> sizeOfStep;
      std::vector<double> sizeOfNextStep;
      for (int step = 0; step < 3; step++) {
        requests.clear(cellConnectivity.getNumberOfSlots());
        solver.performTimeStep(cellConnectivity, requests, RuntimeParameters{});
        finishStep(solver);
        numberOfMismatchesOfStep.push_back(
          peano4::unittests::getGlobalSumOf(getNumberOfMismatchesAgainstTheProfile(solver, cellConnectivity))
        );
        timeStampOfStep.push_back(solver.getTimeStepping().getTimeStamp());
        sizeOfStep.push_back(solver.getTimeStepping().getTimeStepSizeOfLastStep());
        sizeOfNextStep.push_back(solver.getTimeStepping().getTimeStepSize());
      }
      const auto refinementRequests = requests.getRefinementRequests(cellConnectivity);

      THEN("Every node keeps its value and the refinement requests stay empty") {
        for (std::size_t step = 0; step < numberOfMismatchesOfStep.size(); step++) {
          VALIDATE_EQUALS(numberOfMismatchesOfStep[step], 0, step);
        }
        VALIDATE(refinementRequests.empty());
      }

      THEN("The time stamp advances by a first step of size zero and then by the fixed step size") {
        VALIDATE_NUMERICAL_EQUALS(firstStepSize, 0.0);
        for (std::size_t step = 0; step < timeStampOfStep.size(); step++) {
          VALIDATE_NUMERICAL_EQUALS(timeStampOfStep[step], static_cast<double>(step) * FixedTimeStepSize, step);
          VALIDATE_NUMERICAL_EQUALS(sizeOfStep[step], step == 0 ? 0.0 : FixedTimeStepSize, step);
          VALIDATE_NUMERICAL_EQUALS(sizeOfNextStep[step], FixedTimeStepSize, step);
        }
      }
    }
    solver.release();
  }
}

UNIT_TEST("Recording the last time stamp appends the row of that time stamp to the error file once") {
  GIVEN("A solver without flux that measures its error into a file, after its initialisation and three time steps") {
    constexpr double  TimeBetweenTwoRecords = 100.0;
    const auto&       cellConnectivity      = buildGrid();
    const std::string fileName       = (tarch::testing::getWritableTestDirectory() / "RKDGSolverTestError").string();
    const bool        isGlobalMaster = tarch::mpi::Rank::getInstance().isGlobalMaster();
    FixedRuleSolver   solver;
    solver.setLimits(getLimitsOfTheDomain());
    solver.openErrorMeasurement(fileName, TimeBetweenTwoRecords);
    solver.allocate(cellConnectivity, RuntimeParameters{});
    exahype2::RefinementRequests requests;
    requests.clear(cellConnectivity.getNumberOfSlots());
    solver.initialise(cellConnectivity, requests, RuntimeParameters{});
    finishStep(solver);
    for (int step = 0; step < 3; step++) {
      requests.clear(cellConnectivity.getNumberOfSlots());
      solver.performTimeStep(cellConnectivity, requests, RuntimeParameters{});
      finishStep(solver);
    }
    // Reads the error file on the global master alone, because that rank writes it.
    const std::size_t numberOfLinesBeforeTheRecord = isGlobalMaster ? readLinesOf(fileName + ".csv").size() : 0;

    WHEN("The solver records the last time stamp twice") {
      solver.recordLastTimeStamp(cellConnectivity, RuntimeParameters{});
      solver.recordLastTimeStamp(cellConnectivity, RuntimeParameters{});
      const auto lines = isGlobalMaster ? readLinesOf(fileName + ".csv") : std::vector<std::string>{};
      if (isGlobalMaster) {
        std::filesystem::remove(fileName + ".csv");
      }

      THEN("The file grows from the header and the initial row by the one row of the last time stamp") {
        if (isGlobalMaster) {
          VALIDATE_EQUALS(numberOfLinesBeforeTheRecord, std::size_t{2});
          VALIDATE_EQUALS(lines.size(), std::size_t{3});
          VALIDATE_NUMERICAL_EQUALS(std::stod(lines.back()), solver.getTimeStepping().getTimeStamp());
        }
      }
    }
    solver.release();
  }
}

UNIT_TEST("A unit source advances every node by the time step size") {
  GIVEN("A solver with a unit source initialised to a constant on a regular grid") {
    const auto&  cellConnectivity = buildGrid();
    SourceSolver solver;
    solver.setLimits(getLimitsOfTheDomain());
    solver.allocate(cellConnectivity, RuntimeParameters{});
    exahype2::RefinementRequests requests;
    requests.clear(cellConnectivity.getNumberOfSlots());
    solver.initialise(cellConnectivity, requests, RuntimeParameters{});
    finishStep(solver);

    WHEN("The solver performs three time steps") {
      std::vector<int> numberOfMismatchesOfStep;
      for (int step = 0; step < 3; step++) {
        requests.clear(cellConnectivity.getNumberOfSlots());
        solver.performTimeStep(cellConnectivity, requests, RuntimeParameters{});
        finishStep(solver);
        const double expectedValue = SourceSolver::InitialValue + solver.getTimeStepping().getTimeStamp();
        numberOfMismatchesOfStep.push_back(
          peano4::unittests::getGlobalSumOf(
            getNumberOfMismatches(solver, cellConnectivity, ConstantProfile{expectedValue})
          )
        );
      }

      THEN("Every node stores the initial value plus the time stamp and the time stamp ends at two step sizes") {
        for (std::size_t step = 0; step < numberOfMismatchesOfStep.size(); step++) {
          VALIDATE_EQUALS(numberOfMismatchesOfStep[step], 0, step);
        }
        VALIDATE_NUMERICAL_EQUALS(solver.getTimeStepping().getTimeStamp(), 2 * FixedTimeStepSize);
      }
    }
    solver.release();
  }
}

UNIT_TEST("The interpolation reproduces the linear profile on every child and the restriction returns it") {
  GIVEN("A solver without flux on a regular grid after one time step, with live solver data") {
    const auto&     cellConnectivity = buildGrid();
    FixedRuleSolver solver;
    solver.setLimits(getLimitsOfTheDomain());
    solver.allocate(cellConnectivity, RuntimeParameters{});
    exahype2::RefinementRequests requests;
    requests.clear(cellConnectivity.getNumberOfSlots());
    solver.initialise(cellConnectivity, requests, RuntimeParameters{});
    finishStep(solver);
    solver.performTimeStep(cellConnectivity, requests, RuntimeParameters{});
    finishStep(solver);
    const double coarseTimeStepSize = solver.getTimeStepping().getTimeStepSize();
    peano4::Spacetree::getInstance().markPersistentDataLive();

    WHEN("The cell in the centre refines") {
      regridWithLiveData(solver, {peano4::unittests::getRefinementOfCentreCell(Depth)}, requests);
      const int numberOfFineCells =
        peano4::unittests::getGlobalSumOf(getNumberOfCellsOfLevel(cellConnectivity, Depth + 1));
      const int numberOfMismatches =
        peano4::unittests::getGlobalSumOf(getNumberOfMismatchesAgainstTheProfile(solver, cellConnectivity));

      THEN(
        "Every fine node takes the profile, the stage estimates have room for every cell and the step size shrinks"
      ) {
        VALIDATE_NUMERICAL_EQUALS(solver.getTimeStepping().getTimeStepSize(), coarseTimeStepSize / SubdivisionFactor);
        VALIDATE(numberOfFineCells > 0);
        VALIDATE_EQUALS(numberOfMismatches, 0);
        validateTheEstimatesCoverEverySlot(solver, cellConnectivity);
        VALIDATE_NUMERICAL_EQUALS(solver.getTimeStepping().getMinMeshSize(), CoarseCellSize / SubdivisionFactor);
        VALIDATE_NUMERICAL_EQUALS(solver.getTimeStepping().getMaxMeshSize(), CoarseCellSize);
      }

      AND_WHEN("The solver performs a time step") {
        requests.clear(cellConnectivity.getNumberOfSlots());
        solver.performTimeStep(cellConnectivity, requests, RuntimeParameters{});
        finishStep(solver);
        const int numberOfMismatchesAfterTheStep =
          peano4::unittests::getGlobalSumOf(getNumberOfMismatchesAgainstTheProfile(solver, cellConnectivity));

        THEN("The step has the fine step size and keeps every value") {
          VALIDATE_NUMERICAL_EQUALS(
            solver.getTimeStepping().getTimeStepSizeOfLastStep(),
            coarseTimeStepSize / SubdivisionFactor
          );
          VALIDATE_EQUALS(numberOfMismatchesAfterTheStep, 0);
        }

        AND_WHEN("Every fine cell erases back") {
          regridWithLiveData(solver, peano4::unittests::getErasureOfEveryCell(Depth), requests);
          const int numberOfCells = peano4::unittests::getGlobalSumOf(cellConnectivity.getCells().size);
          const int numberOfMismatchesAfterTheErase =
            peano4::unittests::getGlobalSumOf(getNumberOfMismatchesAgainstTheProfile(solver, cellConnectivity));

          THEN("The restriction returns the coarse profile within rounding and the coarse step size") {
            VALIDATE_NUMERICAL_EQUALS(solver.getTimeStepping().getTimeStepSize(), coarseTimeStepSize);
            VALIDATE_EQUALS(numberOfMismatchesAfterTheErase, 0);
            VALIDATE_EQUALS(numberOfCells, NumberOfRegularCells);
            VALIDATE_EQUALS(cellConnectivity.getMaxLevel(), Depth);
          }
        }
      }
    }
    solver.release();
  }
}

UNIT_TEST("The first time step after a refinement takes the stability bound of the finer grid") {
  GIVEN("A solver with an adaptive time step size and the wave speed one on a regular grid after two time steps") {
    const auto&    cellConnectivity = buildGrid();
    AdaptiveSolver solver;
    solver.setLimits(getLimitsOfTheDomain());
    solver.allocate(cellConnectivity, RuntimeParameters{});
    exahype2::RefinementRequests requests;
    requests.clear(cellConnectivity.getNumberOfSlots());
    solver.initialise(cellConnectivity, requests, RuntimeParameters{});
    finishStep(solver);
    solver.performTimeStep(cellConnectivity, requests, RuntimeParameters{});
    finishStep(solver);
    requests.clear(cellConnectivity.getNumberOfSlots());
    solver.performTimeStep(cellConnectivity, requests, RuntimeParameters{});
    finishStep(solver);
    const double coarseTimeStepSize = solver.getTimeStepping().getTimeStepSize();
    peano4::Spacetree::getInstance().markPersistentDataLive();

    WHEN("The cell in the centre refines and the solver performs the next time step") {
      regridWithLiveData(solver, {peano4::unittests::getRefinementOfCentreCell(Depth)}, requests);
      requests.clear(cellConnectivity.getNumberOfSlots());
      solver.performTimeStep(cellConnectivity, requests, RuntimeParameters{});
      finishStep(solver);

      THEN("The step size shrinks by the subdivision factor") {
        VALIDATE_NUMERICAL_EQUALS(
          solver.getTimeStepping().getTimeStepSizeOfLastStep(),
          coarseTimeStepSize / SubdivisionFactor
        );
      }
    }
    solver.release();
  }
}

UNIT_TEST("A plot writes the node and the face file and allocates host copies only with a GPU backend") {
  GIVEN("A solver without flux that plots every face, initialised on a regular grid over every rank") {
    const auto&                 cellConnectivity = buildGrid();
    const auto&                 rank             = tarch::mpi::Rank::getInstance();
    FacePlottingFixedRuleSolver solver;
    solver.setLimits(getLimitsOfTheDomain());
    solver.allocate(cellConnectivity, RuntimeParameters{});
    exahype2::RefinementRequests requests;
    requests.clear(cellConnectivity.getNumberOfSlots());
    solver.initialise(cellConnectivity, requests, RuntimeParameters{});
    finishStep(solver);
    const std::string outputDirectory =
      (tarch::testing::getWritableTestDirectory() / "RKDGSolverTestNodesAndFaces").string() + "/";
    std::filesystem::create_directories(outputDirectory + "volume/");
    std::filesystem::create_directories(outputDirectory + "face/");

    WHEN("The solver plots its nodes and faces and every rank downloads the solution and the face states") {
      const tarch::AllocatedBytes bytesBeforeThePlot = solver.getAllocatedBytes();
      solver.plotVolumes(cellConnectivity, tarch::plotter::Format::VTU, outputDirectory, RuntimeParameters{});
      solver.plotFaces(cellConnectivity, tarch::plotter::Format::VTU, outputDirectory, RuntimeParameters{});
      const tarch::AllocatedBytes bytesAfterThePlot = solver.getAllocatedBytes();

      const auto&                            solution   = solver.getSolution();
      const auto&                            faceStates = solver.getFaceStates();
      FacePlottingFixedRuleSolver::CellPool  solutionCopy(solution.getChunkSize(), tarch::MemoryLocation::Heap);
      FacePlottingFixedRuleSolver::StatePool faceStatesCopy(faceStates.getChunkSize(), tarch::MemoryLocation::Heap);
      static_cast<void>(solution.download(solutionCopy));
      const auto&                 faceStatesOnHost = faceStates.download(faceStatesCopy);
      const std::string           vtuSuffix        = "-0_000000-rank-" + std::to_string(rank.getRank()) + ".vtu";
      const std::filesystem::path nodeVTUPath =
        std::filesystem::path(outputDirectory) / "volume" / ("FixedRuleSolver" + vtuSuffix);
      const std::filesystem::path faceVTUPath =
        std::filesystem::path(outputDirectory) / "face" / ("FixedRuleSolver-face" + vtuSuffix);
      const bool nodeFileExists = std::filesystem::exists(nodeVTUPath);
      const bool faceFileExists = std::filesystem::exists(faceVTUPath);
      tarch::mpi::barrier(rank.getCommunicator());
      if (rank.isGlobalMaster()) {
        std::filesystem::remove_all(outputDirectory);
      }

      THEN("Both files exist, the host bytes grow by the host copies and both halves of a boundary face agree") {
        VALIDATE_EQUALS(
          bytesAfterThePlot.host,
          bytesBeforeThePlot.host + solutionCopy.getAllocatedBytes().host + faceStatesCopy.getAllocatedBytes().host
        );
        VALIDATE_EQUALS(bytesAfterThePlot.device, bytesBeforeThePlot.device);
        VALIDATE(nodeFileExists, nodeVTUPath.string());
        VALIDATE(faceFileExists, faceVTUPath.string());
        constexpr int NodesPerFace = exahype2::dg::getNodesPerFace(NodesPerAxis);
        for (const int face : cellConnectivity.getFaces(peano4::Adjacency::Local, peano4::FaceKind::Boundary)) {
          const double* const halves = faceStatesOnHost.getChunk(face);
          for (int node = 0; node < NodesPerFace; node++) {
            VALIDATE_EQUALS(halves[node], halves[NodesPerFace + node], face, node);
          }
        }
      }
    }
    solver.release();
  }
}

UNIT_TEST("A release frees every pool that the allocation reserved") {
  GIVEN("A solver and a regular grid") {
    const auto&     cellConnectivity = buildGrid();
    FixedRuleSolver solver;
    solver.setLimits(getLimitsOfTheDomain());
    const std::size_t bytesBeforeTheAllocation = solver.getAllocatedBytes().getTotal();

    WHEN("The solver allocates its pools on the grid and releases them") {
      solver.allocate(cellConnectivity, RuntimeParameters{});
      const std::size_t bytesAfterTheAllocation = solver.getAllocatedBytes().getTotal();
      solver.release();

      THEN("The pools occupy bytes only between the allocation and the release") {
        VALIDATE_EQUALS(bytesBeforeTheAllocation, std::size_t{0});
        VALIDATE(bytesAfterTheAllocation > 0);
        VALIDATE_EQUALS(solver.getAllocatedBytes().getTotal(), std::size_t{0});
        VALIDATE_EQUALS(solver.getEstimates().getCapacity(), 0);
      }
    }
  }
}
