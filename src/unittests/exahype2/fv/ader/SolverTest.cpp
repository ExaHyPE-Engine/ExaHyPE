// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "exahype2/Limits.h"
#include "exahype2/RefinementCommand.h"
#include "exahype2/RefinementRequests.h"
#include "exahype2/TimeStepping.h"
#include "exahype2/fv/ader/Solver.h"
#include "exahype2/fv/reconstruction/Constant.h"
#include "exahype2/fv/reconstruction/WENO.h"
#include "exahype2/fv/reconstruction/weno/NonlinearWeights.h"
#include "peano4/Constants.h"
#include "peano4/Loop.h"
#include "peano4/CellConnectivity.h"
#include "peano4/Regrid.h"
#include "peano4/Spacetree.h"
#include "unittests/peano4/TestGrids.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/Termination.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/accelerator/ParallelReduce.h"
#include "tarch/accelerator/Range.h"
#include "tarch/accelerator/Reducer.h"
#include "tarch/la/Vector.h"
#include "tarch/mpi/Collectives.h"
#include "tarch/mpi/Rank.h"
#include "tarch/mpi/ReductionRecord.h"
#include "tarch/testing/UnitTest.h"

namespace {
  TARGET_DECLARE
  constexpr double TimeStepFactor = 0.5;
  constexpr double Pi             = 3.14159265358979323846;

  struct RuntimeParameters final {};

  /**
   * The advection velocity along an axis.
   */
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr double getVelocity(const int axis) { return 1.0 / (1 << axis); }

  /**
   * The average of 1 + Amplitude sin(2 pi (x_0 + ... + x_d)) over the box of size h around x at time t
   * of an advection with getVelocity(). Amplitude zero gives a uniform state.
   */
  template <bool Smooth>
  INLINE_METHOD GPU_CALLABLE_METHOD double getAverage(
    const tarch::la::Vector<DIMENSIONS, double>& x,
    const tarch::la::Vector<DIMENSIONS, double>& h,
    const double                                 t
  ) {
    if constexpr (not Smooth) {
      return 1.0;
    } else {
      double phase  = 0.0;
      double factor = 1.0;
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        phase += x(axis) - getVelocity(axis) * t;
        factor *= std::sin(Pi * h(axis)) / (Pi * h(axis));
      }
      return 1.0 + 0.5 * std::sin(2.0 * Pi * phase) * factor;
    }
  }
  TARGET_DECLARE_END

  /**
   * Linear advection of one unknown with getVelocity() under ADER-WENO of order Order on patches of
   * Volumes volumes per axis.
   */
  template <int Order, int Volumes, bool Smooth>
  struct AdvectionSolver final : exahype2::fv::ader::Solver<AdvectionSolver<Order, Volumes, Smooth>, double, double> {
    using Base = exahype2::fv::ader::Solver<AdvectionSolver<Order, Volumes, Smooth>, double, double>;

    static constexpr int PatchSize                  = Volumes;
    static constexpr int NumberOfUnknowns           = 1;
    static constexpr int NumberOfAuxiliaryVariables = 0;

    using Reconstruction    = exahype2::fv::reconstruction::WENO<Order, exahype2::fv::reconstruction::weno::JiangShu<8>>;
    using RuntimeParameters = ::RuntimeParameters;

    static constexpr exahype2::TimeStepping::Rule TimeSteppingRule = exahype2::TimeStepping::Rule::Adaptive;

    AdvectionSolver() :
      Base(TimeStepFactor, "Advection", {{"q", 1}}) {}

    static INLINE_METHOD GPU_CALLABLE_METHOD void initialCondition(
      double* const                                Q,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      const RuntimeParameters&                     parameters
    ) {
      Q[0] = getAverage<Smooth>(x, h, 0.0);
    }

    static INLINE_METHOD GPU_CALLABLE_METHOD void boundaryConditions(
      const double* const                                           inside,
      double* const                                                 outside,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& x,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& h,
      [[maybe_unused]] const double                                 t,
      [[maybe_unused]] const int                                    normal,
      const RuntimeParameters&                                      parameters
    ) {
      outside[0] = inside[0];
    }

    static INLINE_METHOD GPU_CALLABLE_METHOD exahype2::RefinementCommand refinementCriterion(
      [[maybe_unused]] const double* const                          Q,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& x,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& h,
      [[maybe_unused]] const double                                 t,
      const RuntimeParameters&                                      parameters
    ) {
      return exahype2::RefinementCommand::Keep;
    }

    template <typename P>
    static INLINE_METHOD GPU_CALLABLE_METHOD double maxEigenvalue(
      [[maybe_unused]] const P* const                               Q,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& x,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& h,
      [[maybe_unused]] const double                                 t,
      [[maybe_unused]] const double                                 dt,
      const int                                                     normal,
      const RuntimeParameters&                                      parameters
    ) {
      return getVelocity(normal);
    }

    template <typename P>
    static INLINE_METHOD GPU_CALLABLE_METHOD void flux(
      const P* const                                                Q,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& x,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& h,
      [[maybe_unused]] const double                                 t,
      [[maybe_unused]] const double                                 dt,
      const int                                                     normal,
      P* const                                                      F,
      const RuntimeParameters&                                      parameters
    ) {
      F[0] = static_cast<P>(getVelocity(normal)) * Q[0];
    }
  };

  TARGET_DECLARE
  /**
   * Adds the integral of the unknown over the patch of one cell to the accumulator, or with Error the
   * integral of its distance to the exact average at timeStamp.
   */
  template <typename Solver, bool Smooth, bool Error>
  struct IntegrateOverCells final {
    peano4::CellConnectivity                    cellConnectivity{};
    typename Solver::Patches::ConstView solution{};
    double                               timeStamp{0.0};

    INLINE_METHOD GPU_CALLABLE_METHOD void operator()(const int entry, double& accumulator) const {
      constexpr int Volumes = Solver::PatchSize;
      const int     cell    = cellConnectivity.getCells()[entry];
      const auto    centre  = cellConnectivity.getCellCentre(cell);
      const auto    width   = cellConnectivity.getCellWidth(cell);
      const auto    size    = exahype2::fv::getVolumeSize(width, Volumes);
      double        volume  = 1.0;
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        volume *= size(axis);
      }
      const double* const patch = solution.getChunk(cell);
      for (int linear = 0; linear < peano4::power(Volumes, DIMENSIONS); linear++) {
        const auto   index = peano4::dDelinearised(linear, Volumes);
        const double value = patch[linear];
        if constexpr (Error) {
          const auto x = exahype2::fv::getVolumeCentre(centre, width, Volumes, index);
          accumulator += std::abs(value - getAverage<Smooth>(x, size, timeStamp)) * volume;
        } else {
          accumulator += value * volume;
        }
      }
    }
  };
  TARGET_DECLARE_END

  template <typename Solver, bool Smooth, bool Error>
  double integrate(const Solver& solver, const peano4::CellConnectivity& cellConnectivity) {
    double result = 0.0;
    tarch::accelerator::parallelReduce(
      tarch::accelerator::Range(cellConnectivity.getCells().size),
      IntegrateOverCells<Solver, Smooth, Error>{
        cellConnectivity.onDevice(),
        solver.getSolution().getView(),
        solver.getTimeStepping().getTimeStamp()
      },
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

  exahype2::Limits getLimits(const double terminalTime) {
    exahype2::Limits limits;
    limits.terminalTime           = terminalTime;
    limits.minAdmissiblePatchSize = 0.0;
    limits.maxAdmissiblePatchSize = 1.0;
    return limits;
  }

  const peano4::CellConnectivity& buildPeriodicGrid(const int depth) {
    peano4::unittests::buildRegularGrid(depth, std::bitset<DIMENSIONS>((1ULL << DIMENSIONS) - 1));
    return peano4::Spacetree::getInstance().getCellConnectivity();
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

  template <typename Solver>
  void startOn(Solver& solver, const peano4::CellConnectivity& cellConnectivity, const double terminalTime) {
    solver.setLimits(getLimits(terminalTime));
    solver.allocate(cellConnectivity, RuntimeParameters{});
    exahype2::RefinementRequests requests;
    requests.clear(cellConnectivity.getNumberOfSlots());
    solver.initialise(cellConnectivity, requests, RuntimeParameters{});
    finishStep(solver);
  }

  template <typename Solver>
  void advance(Solver& solver, const peano4::CellConnectivity& cellConnectivity, const int steps) {
    exahype2::RefinementRequests requests;
    for (int step = 0; step < steps; step++) {
      requests.clear(cellConnectivity.getNumberOfSlots());
      solver.performTimeStep(cellConnectivity, requests, RuntimeParameters{});
      finishStep(solver);
    }
  }

  /**
   * Returns the L1 error of smooth advection of order Order on patches of Volumes volumes per axis on
   * the periodic regular grid of depth after the time endTime.
   */
  template <int Order, int Volumes>
  double getAdvectionError(const int depth, const double endTime) {
    using Solver          = AdvectionSolver<Order, Volumes, true>;
    const auto& cellConnectivity = buildPeriodicGrid(depth);
    Solver      solver;
    startOn(solver, cellConnectivity, endTime);
    exahype2::RefinementRequests requests;
    for (int step = 0; step < 100000 and solver.getTimeStepping().getTimeStamp() < endTime; step++) {
      requests.clear(cellConnectivity.getNumberOfSlots());
      solver.performTimeStep(cellConnectivity, requests, RuntimeParameters{});
      finishStep(solver);
    }
    const double error = integrate<Solver, true, true>(solver, cellConnectivity);
    solver.release();
    return error;
  }
} // namespace

UNIT_TEST("A uniform state stays uniform") {
  using Solver          = AdvectionSolver<2, 4, false>;
  const auto& cellConnectivity = buildPeriodicGrid(2);
  Solver      solver;
  startOn(solver, cellConnectivity, 1.0);
  advance(solver, cellConnectivity, 4);
  const double error = integrate<Solver, false, true>(solver, cellConnectivity);
  VALIDATE(error < 1.0e-12, error);
  VALIDATE(solver.getTimeStepping().getTimeStamp() > 0.0);
  solver.release();
}

UNIT_TEST("Periodic advection conserves mass") {
  using Solver          = AdvectionSolver<3, 6, true>;
  const auto& cellConnectivity = buildPeriodicGrid(2);
  Solver      solver;
  startOn(solver, cellConnectivity, 1.0);
  const double massBefore = integrate<Solver, true, false>(solver, cellConnectivity);
  advance(solver, cellConnectivity, 4);
  const double massAfter = integrate<Solver, true, false>(solver, cellConnectivity);
  VALIDATE(std::abs(massAfter - massBefore) <= 1.0e-12 * std::abs(massBefore), massBefore, massAfter);
  solver.release();
}

/**
 * The coarse cells beside a refined block add the restricted fluxes of the fine faces, so the
 * total mass stays.
 */
UNIT_TEST("A level jump conserves mass") {
  using Solver          = AdvectionSolver<2, 4, true>;
  constexpr int Depth   = peano4::unittests::DepthWithCoarseCellsBesideTheCentreBlock;
  const auto&   initial = buildPeriodicGrid(Depth);
  Solver        solver;
  startOn(solver, initial, 1.0);
  advance(solver, initial, 1);

  auto& spacetree = peano4::Spacetree::getInstance();
  spacetree.markPersistentDataLive();
  peano4::Regrid regrid;
  if (not spacetree.regrid({peano4::unittests::getRefinementOfCentreCell(Depth)}, regrid)) {
    tarch::terminateWithError("The regrid of the test grid must change the grid.");
  }
  const auto&                  cellConnectivity = spacetree.getCellConnectivity();
  exahype2::RefinementRequests requests;
  requests.clear(cellConnectivity.getNumberOfSlots());
  solver.regrid(cellConnectivity, regrid, requests, RuntimeParameters{});
  spacetree.finishRegrid();
  finishStep(solver);
  VALIDATE(cellConnectivity.getMaximumLevel() > cellConnectivity.getMinimumLevel());

  const double massBefore = integrate<Solver, true, false>(solver, cellConnectivity);
  advance(solver, cellConnectivity, 4);
  const double massAfter = integrate<Solver, true, false>(solver, cellConnectivity);
  VALIDATE(std::abs(massAfter - massBefore) <= 1.0e-12 * std::abs(massBefore), massBefore, massAfter);
  solver.release();
}

/**
 * The predictor lifts the order in time to the order of the reconstruction, so a refinement by the
 * subdivision factor shrinks the error by about its power order + 1.
 */
UNIT_TEST("Smooth advection converges at high order") {
#if DIMENSIONS == 2
  constexpr double EndTime = 0.12;
  const double     factor  = std::log(static_cast<double>(peano4::SubdivisionFactor));

  const double secondOrderCoarseError = getAdvectionError<2, 8>(1, EndTime);
  const double secondOrderFineError   = getAdvectionError<2, 8>(2, EndTime);
  const double secondOrder            = std::log(secondOrderCoarseError / secondOrderFineError) / factor;
  VALIDATE(secondOrder > 2.7, secondOrderCoarseError, secondOrderFineError, secondOrder);

  const double thirdOrderCoarseError = getAdvectionError<3, 8>(1, EndTime);
  const double thirdOrderFineError   = getAdvectionError<3, 8>(2, EndTime);
  const double thirdOrder            = std::log(thirdOrderCoarseError / thirdOrderFineError) / factor;
  VALIDATE(thirdOrder > 3.7, thirdOrderCoarseError, thirdOrderFineError, thirdOrder);
#endif
}

UNIT_TEST("Release frees every pool") {
  using Solver          = AdvectionSolver<2, 4, true>;
  const auto& cellConnectivity = buildPeriodicGrid(1);
  Solver      solver;
  VALIDATE_EQUALS(solver.getAllocatedBytes().getTotal(), std::size_t{0});
  startOn(solver, cellConnectivity, 1.0);
  advance(solver, cellConnectivity, 1);
  VALIDATE(solver.getAllocatedBytes().getTotal() > solver.getSolution().getAllocatedBytes().getTotal());
  solver.release();
  VALIDATE_EQUALS(solver.getAllocatedBytes().getTotal(), std::size_t{0});
}

namespace {
  /**
   * ADER-WENO advection solver with a configurable a-posteriori fallback reconstruction and a
   * strict admissibility check that triggers the fallback on the first half of the domain.
   */
  template <int Order, int Volumes, typename Fallback, bool RejectCorner>
  struct FallbackAdvectionSolver final
    : exahype2::fv::ader::Solver<FallbackAdvectionSolver<Order, Volumes, Fallback, RejectCorner>, double, double> {
    using Base =
      exahype2::fv::ader::Solver<FallbackAdvectionSolver<Order, Volumes, Fallback, RejectCorner>, double, double>;

    static constexpr int PatchSize                  = Volumes;
    static constexpr int NumberOfUnknowns           = 1;
    static constexpr int NumberOfAuxiliaryVariables = 0;

    static constexpr int    NumberOfObservables    = 1;
    static constexpr double DmpRelaxationParameter = 1.0e-4;
    static constexpr double DmpDifferencesScaling  = 1.0e-3;

    using Reconstruction         = exahype2::fv::reconstruction::WENO<Order, exahype2::fv::reconstruction::weno::JiangShu<8>>;
    using FallbackReconstruction = Fallback;
    using RuntimeParameters      = ::RuntimeParameters;

    static constexpr exahype2::TimeStepping::Rule TimeSteppingRule = exahype2::TimeStepping::Rule::Adaptive;

    FallbackAdvectionSolver() :
      Base(TimeStepFactor, "FallbackAdvection", {{"q", 1}}) {}

    static INLINE_METHOD GPU_CALLABLE_METHOD void initialCondition(
      double* const                                Q,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      const RuntimeParameters&
    ) {
      Q[0] = getAverage<true>(x, h, 0.0);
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
      outside[0] = inside[0] > 0.25 ? inside[0] : std::numeric_limits<double>::quiet_NaN();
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

    template <typename P>
    static INLINE_METHOD GPU_CALLABLE_METHOD double maxEigenvalue(
      const P*,
      const tarch::la::Vector<DIMENSIONS, double>&,
      const tarch::la::Vector<DIMENSIONS, double>&,
      double,
      double,
      const int normal,
      const RuntimeParameters&
    ) {
      return getVelocity(normal);
    }

    template <typename P>
    static INLINE_METHOD GPU_CALLABLE_METHOD void flux(
      const P* const Q,
      const tarch::la::Vector<DIMENSIONS, double>&,
      const tarch::la::Vector<DIMENSIONS, double>&,
      double,
      double,
      const int normal,
      P* const  F,
      const RuntimeParameters&
    ) {
      F[0] = static_cast<P>(getVelocity(normal)) * Q[0];
    }

    template <typename P>
    static INLINE_METHOD GPU_CALLABLE_METHOD void mapDmpObservables(
      P* const       observables,
      const P* const Q,
      const RuntimeParameters&
    ) {
      observables[0] = Q[0];
    }

    template <typename P>
    static INLINE_METHOD GPU_CALLABLE_METHOD bool isPhysicallyAdmissible(
      const P* const                               Q,
      const int                                    numberOfStates,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>&,
      const RuntimeParameters&
    ) {
      for (int state = 0; state < numberOfStates; state++) {
        if (not std::isfinite(Q[state]) or Q[state] <= static_cast<P>(0.25)) {
          return false;
        }
      }
      if constexpr (RejectCorner) {
        return x(0) > 0.35;
      } else {
        return true;
      }
    }
  };
} // namespace

UNIT_TEST("Non-periodic domain boundaries fill corner halos through boundary conditions and support minimal patches") {
  peano4::unittests::buildRegularGrid(2, std::bitset<DIMENSIONS>(0));
  const auto& cellConnectivity = peano4::Spacetree::getInstance().getCellConnectivity();

  {
    using Solver = AdvectionSolver<2, 2, false>;
    Solver solver;
    startOn(solver, cellConnectivity, 1.0);
    advance(solver, cellConnectivity, 3);
    const double error = integrate<Solver, false, true>(solver, cellConnectivity);
    VALIDATE(error < 1.0e-12, error);
    solver.release();
  }
  {
    using Solver = AdvectionSolver<3, 3, false>;
    Solver solver;
    startOn(solver, cellConnectivity, 1.0);
    advance(solver, cellConnectivity, 3);
    const double error = integrate<Solver, false, true>(solver, cellConnectivity);
    VALIDATE(error < 1.0e-12, error);
    solver.release();
  }
}

UNIT_TEST("ADER-WENO fallback schemes run on extended halos and conserve mass") {
  const auto& periodicConnectivity = buildPeriodicGrid(2);
  {
    using Solver = FallbackAdvectionSolver<2, 4, exahype2::fv::reconstruction::Constant, true>;
    Solver solver;
    startOn(solver, periodicConnectivity, 1.0);
    const double massBefore = integrate<Solver, true, false>(solver, periodicConnectivity);
    advance(solver, periodicConnectivity, 2);
    const double massAfter = integrate<Solver, true, false>(solver, periodicConnectivity);
    VALIDATE(solver.getNumberOfTroubledCells() > 0, solver.getNumberOfTroubledCells());
    VALIDATE(std::abs(massAfter - massBefore) <= 1.0e-12 * std::abs(massBefore), massBefore, massAfter);
    solver.release();
  }
  {
    using Solver = FallbackAdvectionSolver<3, 3, exahype2::fv::reconstruction::Constant, true>;
    Solver solver;
    startOn(solver, periodicConnectivity, 1.0);
    const double massBefore = integrate<Solver, true, false>(solver, periodicConnectivity);
    advance(solver, periodicConnectivity, 2);
    const double massAfter = integrate<Solver, true, false>(solver, periodicConnectivity);
    VALIDATE(solver.getNumberOfTroubledCells() > 0, solver.getNumberOfTroubledCells());
    VALIDATE(std::abs(massAfter - massBefore) <= 1.0e-12 * std::abs(massBefore), massBefore, massAfter);
    solver.release();
  }
}

namespace {
  template <int Order, int Volumes>
  struct MixedPeriodicPhysicalSolver final
    : exahype2::fv::ader::Solver<MixedPeriodicPhysicalSolver<Order, Volumes>, double, double> {
    using Base = exahype2::fv::ader::Solver<MixedPeriodicPhysicalSolver<Order, Volumes>, double, double>;

    static constexpr int PatchSize                  = Volumes;
    static constexpr int NumberOfUnknowns           = 1;
    static constexpr int NumberOfAuxiliaryVariables = 1;

    using Reconstruction    = exahype2::fv::reconstruction::WENO<Order, exahype2::fv::reconstruction::weno::JiangShu<8>>;
    using RuntimeParameters = ::RuntimeParameters;

    static constexpr exahype2::TimeStepping::Rule TimeSteppingRule = exahype2::TimeStepping::Rule::Adaptive;

    MixedPeriodicPhysicalSolver() :
      Base(TimeStepFactor, "MixedPeriodicPhysical", {{"q", 1}, {"xcoord", 1}}) {}

    static INLINE_METHOD GPU_CALLABLE_METHOD double exactState(const double x0) {
      constexpr double TwoPi = 2.0 * std::numbers::pi;
      return 2.0 + 0.5 * std::sin(TwoPi * x0);
    }

    static INLINE_METHOD GPU_CALLABLE_METHOD void initialCondition(
      double* const                                Q,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>&,
      const RuntimeParameters&
    ) {
      Q[0] = exactState(x(0));
      Q[1] = x(0);
    }

    static INLINE_METHOD GPU_CALLABLE_METHOD void boundaryConditions(
      const double* const                          inside,
      double* const                                outside,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>&,
      double,
      int,
      const RuntimeParameters&
    ) {
      // Axis 0 is periodic on [0, 1). Any unwrapped tangential coordinate x(0) falls outside [0, 1)
      // or disagrees with the auxiliary coordinate stored in inside[1] from the wrapped neighbour.
      if (x(0) < 0.0 or x(0) >= 1.0 or std::abs(inside[1] - x(0)) > 1.0e-12) {
        outside[0] = std::numeric_limits<double>::quiet_NaN();
        outside[1] = std::numeric_limits<double>::quiet_NaN();
        return;
      }
      outside[0] = exactState(x(0));
      outside[1] = x(0);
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

    template <typename P>
    static INLINE_METHOD GPU_CALLABLE_METHOD double maxEigenvalue(
      const P*,
      const tarch::la::Vector<DIMENSIONS, double>&,
      const tarch::la::Vector<DIMENSIONS, double>&,
      double,
      double,
      const int normal,
      const RuntimeParameters&
    ) {
      return normal == 1 ? 1.0 : 0.0;
    }

    template <typename P>
    static INLINE_METHOD GPU_CALLABLE_METHOD void flux(
      const P* const Q,
      const tarch::la::Vector<DIMENSIONS, double>&,
      const tarch::la::Vector<DIMENSIONS, double>&,
      double,
      double,
      const int normal,
      P* const  F,
      const RuntimeParameters&
    ) {
      F[0] = normal == 1 ? Q[0] : static_cast<P>(0.0);
    }
  };

  struct CoordinateRecordingPatchSolver final {
    static constexpr int PatchSize                  = 4;
    static constexpr int NumberOfUnknowns           = DIMENSIONS;
    static constexpr int NumberOfAuxiliaryVariables = 0;

    using Reconstruction    = exahype2::fv::reconstruction::WENO<2, exahype2::fv::reconstruction::weno::JiangShu<8>>;
    using RuntimeParameters = ::RuntimeParameters;

    static constexpr exahype2::TimeStepping::Rule TimeSteppingRule = exahype2::TimeStepping::Rule::Fixed;

    static INLINE_METHOD GPU_CALLABLE_METHOD void boundaryConditions(
      const double*,
      double* const                                outside,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>&,
      double,
      int,
      const RuntimeParameters&
    ) {
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        outside[axis] = x(axis);
      }
    }
  };
  TARGET_DECLARE
  template <typename Solver>
  struct MeasureMixedBoundaryError final {
    peano4::CellConnectivity            cellConnectivity{};
    typename Solver::Patches::ConstView solution{};

    INLINE_METHOD GPU_CALLABLE_METHOD void operator()(const int entry, double& accumulator) const {
      constexpr int Volumes      = Solver::PatchSize;
      constexpr int NumberOfData = Solver::NumberOfUnknowns + Solver::NumberOfAuxiliaryVariables;
      const int     cell         = cellConnectivity.getCells()[entry];
      const auto    centre       = cellConnectivity.getCellCentre(cell);
      const auto    width        = cellConnectivity.getCellWidth(cell);
      const double* const patch  = solution.getChunk(cell);
      for (int linear = 0; linear < peano4::power(Volumes, DIMENSIONS); linear++) {
        const auto   index    = peano4::dDelinearised(linear, Volumes);
        const auto   x        = exahype2::fv::getVolumeCentre(centre, width, Volumes, index);
        const double qValue   = patch[linear * NumberOfData];
        const double xStored  = patch[linear * NumberOfData + 1];
        const double qError   = std::isfinite(qValue) ? std::abs(qValue - Solver::exactState(x(0))) : 1.0e9;
        const double auxError = std::isfinite(xStored) ? std::abs(xStored - x(0)) : 1.0e9;
        accumulator           = std::max(accumulator, std::max(qError, auxError));
      }
    }
  };
  TARGET_DECLARE_END
} // namespace

UNIT_TEST("Mixed periodic and physical boundaries wrap periodic tangential coordinates before calling boundary conditions") {
  // Direct kernel check on a shifted domain [0.25, 1.25]^D periodic only along axis 0.
  {
    using Patch = exahype2::fv::Patch<CoordinateRecordingPatchSolver, double>;
    static_assert(not Patch::ReportEigenvalues);
    const tarch::la::Vector<DIMENSIONS, double> domainOffset(0.25);
    const tarch::la::Vector<DIMENSIONS, double> domainWidth(1.0);
    const tarch::la::Vector<DIMENSIONS, double> cellSize(1.0 / 3.0);
    const tarch::la::Vector<DIMENSIONS, double> cellCentre  = domainOffset + 0.5 * cellSize;
    const double                                volumeWidth = cellSize(0) / Patch::PatchSize;

    const int           normal          = 1;
    const int           faceNumber      = normal; // lower physical y-face of the lower-left cell
    const int           volumesPerLayer = Patch::getVolumesPerLayer(normal);
    std::vector<double> wrappedFace(Patch::getValuesPerFace(normal), -99.0);
    std::vector<double> unwrappedFace(Patch::getValuesPerFace(normal), -99.0);

    for (int tangential = 0; tangential < volumesPerLayer; tangential++) {
      Patch::applyBoundaryConditions(
        wrappedFace.data(),
        cellCentre,
        cellSize,
        0.0,
        faceNumber,
        tangential,
        ::RuntimeParameters{},
        1, // axis 0 periodic
        domainOffset,
        domainWidth
      );
      Patch::applyBoundaryConditions(
        unwrappedFace.data(),
        cellCentre,
        cellSize,
        0.0,
        faceNumber,
        tangential,
        ::RuntimeParameters{},
        0, // no periodic axes
        domainOffset,
        domainWidth
      );
    }

    // Lower-left tangential extension at x-index -1: unwrapped is 0.25 - 0.5 * h, wrapped is 1.25 - 0.5 * h.
    tarch::la::Vector<DIMENSIONS, int> outsideVolume(0);
    outsideVolume(0)      = -1;
    outsideVolume(normal) = Patch::HaloSize - 1;
    const int index =
      exahype2::fv::getFaceVolumeIndex(outsideVolume, Patch::PatchSize, Patch::HaloSize, normal, Patch::HaloExtension)
      * Patch::NumberOfData;
    VALIDATE_NUMERICAL_EQUALS(unwrappedFace[index], 0.25 - 0.5 * volumeWidth);
    VALIDATE_NUMERICAL_EQUALS(wrappedFace[index], 1.25 - 0.5 * volumeWidth);
    VALIDATE_NUMERICAL_EQUALS(wrappedFace[index + 1], 0.25);
  }

  // End-to-end ADER-WENO solver check on a grid periodic in x and physical in y (and z in 3D).
  std::bitset<DIMENSIONS> periodicInXOnly(0);
  periodicInXOnly.set(0);
  constexpr int depth = peano4::SubdivisionFactor >= 3 ? 2 : 3;
  peano4::unittests::buildRegularGrid(depth, periodicInXOnly);
  const auto& cellConnectivity = peano4::Spacetree::getInstance().getCellConnectivity();

  const auto runMixedSolver = [&](auto tag) {
    using Solver = decltype(tag);
    Solver solver;
    startOn(solver, cellConnectivity, 1.0);
    advance(solver, cellConnectivity, 3);
    double localMaxError = 0.0;
    tarch::accelerator::parallelReduce(
      tarch::accelerator::Range(cellConnectivity.getCells().size),
      MeasureMixedBoundaryError<Solver>{cellConnectivity.onDevice(), solver.getSolution().getView()},
      tarch::accelerator::Max<double>{localMaxError}
    );
    double globalMaxError = 0.0;
    tarch::mpi::allreduce(
      &localMaxError,
      &globalMaxError,
      1,
      MPI_DOUBLE,
      MPI_MAX,
      tarch::mpi::Rank::getInstance().getCommunicator()
    );
    VALIDATE(globalMaxError < 1.0e-3, globalMaxError);
    solver.release();
  };

  runMixedSolver(MixedPeriodicPhysicalSolver<2, 4>{});
  runMixedSolver(MixedPeriodicPhysicalSolver<3, 4>{});
}

UNIT_TEST("Split HaloPool resolves face chunk addresses on the host even for device pools") {
  peano4::unittests::buildRegularGrid(1);
  const auto& cellConnectivity = peano4::Spacetree::getInstance().getCellConnectivity();

  std::array<int, DIMENSIONS> chunkSizes{};
  for (int axis = 0; axis < DIMENSIONS; axis++) {
    chunkSizes[static_cast<std::size_t>(axis)] = 4 + 2 * axis;
  }
  exahype2::fv::HaloPool<double> halo(chunkSizes, true, tarch::MemoryLocation::Device);
  halo.reserve(cellConnectivity);

  for (int face = 0; face < cellConnectivity.getNumberOfFaces(); face++) {
    const int           normal    = cellConnectivity.getFaceNormal(face);
    const int           axisIndex = cellConnectivity.getFaceAxisIndex(face);
    const double* const expected  = halo.getAxisPool(normal).getChunk(axisIndex);
    VALIDATE_EQUALS(halo.getChunk(face), expected, face, normal, axisIndex);
    VALIDATE_EQUALS(std::as_const(halo).getChunk(face), expected, face, normal, axisIndex);
  }
  halo.release();
}
