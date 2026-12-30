// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "exahype2/RefinementCommand.h"
#include "exahype2/dg/ader/Solver.h"
#include "exahype2/dg/rk/Solver.h"
#include "exahype2/fv/Solver.h"
#include "exahype2/terms/AnalyticalSolution.h"
#include "exahype2/terms/BoundaryConditions.h"
#include "exahype2/terms/CellPredicate.h"
#include "exahype2/terms/DMPObservables.h"
#include "exahype2/terms/DMPRelaxationParameter.h"
#include "exahype2/terms/DiffusiveFlux.h"
#include "exahype2/terms/DiffusiveSourceTerm.h"
#include "exahype2/terms/FacePredicate.h"
#include "exahype2/terms/Flux.h"
#include "exahype2/terms/InitialCondition.h"
#include "exahype2/terms/InitialisesCells.h"
#include "exahype2/terms/LimitedDifference.h"
#include "exahype2/terms/MaterialParameters.h"
#include "exahype2/terms/MaxEigenvalue.h"
#include "exahype2/terms/MeasuredUnknowns.h"
#include "exahype2/terms/NonconservativeProduct.h"
#include "exahype2/terms/ParticleAnalyticalSolution.h"
#include "exahype2/terms/PhysicalAdmissibility.h"
#include "exahype2/terms/PointSource.h"
#include "exahype2/terms/PointSourceLocations.h"
#include "exahype2/terms/PostprocessUpdatedCell.h"
#include "exahype2/terms/Reconstruction.h"
#include "exahype2/terms/RefinementCriterion.h"
#include "exahype2/terms/RiemannSolver.h"
#include "exahype2/terms/SourceTerm.h"
#include "exahype2/terms/SubcellRiemannSolver.h"
#include "tarch/la/Vector.h"

namespace exahype2::terms::unittests {
  struct Tracer final {};

  struct RuntimeParameters final {};

  struct Complete {
    using RuntimeParameters = exahype2::terms::unittests::RuntimeParameters;

    static void initialCondition(
      double*                                      Q,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      const RuntimeParameters&                     parameters
    );

    static void boundaryConditions(
      const double*                                inside,
      double*                                      outside,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      double                                       t,
      int                                          normal,
      const RuntimeParameters&                     parameters
    );

    static exahype2::RefinementCommand refinementCriterion(
      const double*                                Q,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      double                                       t,
      const RuntimeParameters&                     parameters
    );

    static double maxEigenvalue(
      const double*                                Q,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      double                                       t,
      double                                       dt,
      int                                          normal,
      const RuntimeParameters&                     parameters
    );

    static void flux(
      const double*                                Q,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      double                                       t,
      double                                       dt,
      int                                          normal,
      double*                                      F,
      const RuntimeParameters&                     parameters
    );

    static void flux(
      const double*                                Q,
      const double* const                          gradient[DIMENSIONS],
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      double                                       t,
      double                                       dt,
      int                                          normal,
      double*                                      F,
      const RuntimeParameters&                     parameters
    );

    static void nonconservativeProduct(
      const double*                                Q,
      const double*                                deltaQ,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      double                                       t,
      double                                       dt,
      int                                          normal,
      double*                                      BTimesDeltaQ,
      const RuntimeParameters&                     parameters
    );

    static void sourceTerm(
      const double*                                Q,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      double                                       t,
      double                                       dt,
      double*                                      S,
      const RuntimeParameters&                     parameters
    );

    static void diffusiveSourceTerm(
      const double*                                Q,
      const double*                                deltaQ,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      double                                       t,
      double                                       dt,
      double*                                      S,
      const RuntimeParameters&                     parameters
    );

    static double solveRiemannProblem(
      const double*                                QL,
      const double*                                QR,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      double                                       t,
      double                                       dt,
      int                                          normal,
      bool                                         isBoundaryFace,
      int                                          faceIndex,
      double*                                      FL,
      double*                                      FR,
      const RuntimeParameters&                     parameters
    );

    static double solveSubcellRiemannProblem(
      const double*                                QL,
      const double*                                QR,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      double                                       t,
      double                                       dt,
      int                                          normal,
      bool                                         isBoundaryFace,
      int                                          faceIndex,
      double*                                      FL,
      double*                                      FR,
      const RuntimeParameters&                     parameters
    );

    static void multiplyMaterialParameterMatrix(
      const double*                                Q,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      double                                       t,
      double                                       dt,
      int                                          normal,
      double*                                      rhs,
      const RuntimeParameters&                     parameters
    );

    static void pointSource(
      const double*            Q,
      const double*            x,
      double                   t,
      double                   dt,
      double*                  forceVector,
      int                      n,
      const RuntimeParameters& parameters
    );

    static void initPointSourceLocations(double location[2][DIMENSIONS], const RuntimeParameters& parameters);

    static double limitedDifference(
      const double*                                QL,
      const double*                                Q,
      const double*                                QR,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      int                                          normal,
      int                                          unknown,
      const RuntimeParameters&                     parameters
    );

    static void reconstruct(
      const double*                                QL,
      const double*                                Q,
      const double*                                QR,
      const double*                                limitedDifferences,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      int                                          normal,
      int                                          unknown,
      double&                                      reconstructedMinus,
      double&                                      reconstructedPlus,
      const RuntimeParameters&                     parameters
    );

    static bool isPhysicallyAdmissible(
      const double*                                Q,
      int                                          numberOfStates,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      const RuntimeParameters&                     parameters
    );

    static void mapDMPObservables(double* observables, const double* Q, const RuntimeParameters& parameters);

    static double dmpRelaxationParameter(
      int                      observable,
      double                   specifiedRelaxationParameter,
      const RuntimeParameters& parameters
    );

    static void analyticalSolution(
      const tarch::la::Vector<DIMENSIONS, double>& x,
      double                                       t,
      double                                       dt,
      const double*                                Q,
      double*                                      solution,
      const RuntimeParameters&                     parameters
    );

    static void analyticalSolution(
      exahype2::terms::unittests::Tracer* particle,
      double                              t,
      double                              dt,
      double*                             solution,
      const RuntimeParameters&            parameters
    );

    static constexpr std::array<int, 2> MeasuredUnknowns{0, 1};

    static void postprocessUpdatedCell(
      double*                                      Q,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      double                                       t,
      double                                       dt,
      const RuntimeParameters&                     parameters
    );

    static bool ownsCell(
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      const RuntimeParameters&                     parameters
    );

    static bool plotsFace(
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      int                                          normal,
      const RuntimeParameters&                     parameters
    );

    static constexpr bool InitialisesCells = true;
  };

  struct FiniteVolumeSolver final : exahype2::terms::unittests::Complete {
    static constexpr int                     VolumesPerAxis             = 4;
    static constexpr int                     NumberOfUnknowns           = 2;
    static constexpr int                     NumberOfAuxiliaryVariables = 1;
    static constexpr std::bitset<DIMENSIONS> PeriodicBoundaries{};
  };

  struct ADERDGSolver final : exahype2::terms::unittests::Complete {
    static constexpr int                     DGOrder                    = 3;
    static constexpr int                     NumberOfUnknowns           = 2;
    static constexpr int                     NumberOfAuxiliaryVariables = 1;
    static constexpr std::bitset<DIMENSIONS> PeriodicBoundaries{};
  };

  struct RungeKuttaDGSolver final : exahype2::terms::unittests::Complete {
    static constexpr int                     DGOrder                    = 3;
    static constexpr int                     RungeKuttaOrder            = 2;
    static constexpr int                     NumberOfUnknowns           = 2;
    static constexpr int                     NumberOfAuxiliaryVariables = 1;
    static constexpr std::bitset<DIMENSIONS> PeriodicBoundaries{};
  };

  template <unsigned long long PeriodicAxes>
  struct FiniteVolumeSolverWithoutBoundaryConditions final {
    using RuntimeParameters = exahype2::terms::unittests::RuntimeParameters;

    static void initialCondition(
      double*                                      Q,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      const RuntimeParameters&                     parameters
    );

    static exahype2::RefinementCommand refinementCriterion(
      const double*                                Q,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      double                                       t,
      const RuntimeParameters&                     parameters
    );

    static constexpr int                     VolumesPerAxis             = 4;
    static constexpr int                     NumberOfUnknowns           = 2;
    static constexpr int                     NumberOfAuxiliaryVariables = 1;
    static constexpr std::bitset<DIMENSIONS> PeriodicBoundaries{PeriodicAxes};
  };

  struct Defective final {
    using RuntimeParameters = exahype2::terms::unittests::RuntimeParameters;

    void flux(
      const double*                                Q,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      double                                       t,
      double                                       dt,
      int                                          normal,
      double*                                      F,
      const RuntimeParameters&                     parameters
    );

    static void maxEigenvalue(
      const double*                                Q,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      double                                       t,
      double                                       dt,
      int                                          normal,
      const RuntimeParameters&                     parameters
    );

    static void sourceTerm(
      const double*                                Q,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      double                                       t,
      double                                       dt,
      double*                                      S,
      const RuntimeParameters&                     parameters
    );

    static void solveRiemannProblem(
      double*                                      FL,
      double*                                      FR,
      const double*                                QL,
      const double*                                QR,
      double                                       t,
      double                                       dt,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      int                                          normal,
      bool                                         isBoundaryFace,
      int                                          faceIndex,
      const RuntimeParameters&                     parameters
    );

    static exahype2::RefinementCommand refinementCriterion(
      const double*                                Q,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      double                                       t
    );
  };
} // namespace exahype2::terms::unittests

namespace {
  using Tracer             = exahype2::terms::unittests::Tracer;
  using Complete           = exahype2::terms::unittests::Complete;
  using FiniteVolumeSolver = exahype2::terms::unittests::FiniteVolumeSolver;
  using ADERDGSolver       = exahype2::terms::unittests::ADERDGSolver;
  using RungeKuttaDGSolver = exahype2::terms::unittests::RungeKuttaDGSolver;
  using Defective          = exahype2::terms::unittests::Defective;

  template <unsigned long long PeriodicAxes>
  using FiniteVolumeSolverWithoutBoundaryConditions =
    exahype2::terms::unittests::FiniteVolumeSolverWithoutBoundaryConditions<PeriodicAxes>;

  using PeriodicAlongEveryAxis    = FiniteVolumeSolverWithoutBoundaryConditions<(1ULL << DIMENSIONS) - 1>;
  using PeriodicAlongTheFirstAxis = FiniteVolumeSolverWithoutBoundaryConditions<1ULL>;
  using PeriodicAlongNoAxis       = FiniteVolumeSolverWithoutBoundaryConditions<0ULL>;
} // namespace

static_assert(exahype2::terms::HasInitialCondition<Complete, double>);
static_assert(exahype2::terms::HasBoundaryConditions<Complete, double>);
static_assert(exahype2::terms::HasRefinementCriterion<Complete, double>);
static_assert(exahype2::terms::HasMaxEigenvalue<Complete, double>);
static_assert(exahype2::terms::HasFlux<Complete, double>);
static_assert(exahype2::terms::HasDiffusiveFlux<Complete, double>);
static_assert(exahype2::terms::HasNonconservativeProduct<Complete, double>);
static_assert(exahype2::terms::HasSourceTerm<Complete, double>);
static_assert(exahype2::terms::HasDiffusiveSourceTerm<Complete, double>);
static_assert(exahype2::terms::HasRiemannSolver<Complete, double>);
static_assert(exahype2::terms::HasSubcellRiemannSolver<Complete, double>);
static_assert(exahype2::terms::HasMaterialParameters<Complete, double>);
static_assert(exahype2::terms::HasPointSource<Complete, double>);
static_assert(exahype2::terms::HasPointSourceLocations<Complete, 2>);
static_assert(exahype2::terms::HasLimitedDifference<Complete, double>);
static_assert(exahype2::terms::HasReconstruction<Complete, double>);
static_assert(exahype2::terms::HasPhysicalAdmissibility<Complete, double>);
static_assert(exahype2::terms::HasDMPObservables<Complete, double>);
static_assert(exahype2::terms::HasDMPRelaxationParameter<Complete, double>);
static_assert(exahype2::terms::HasAnalyticalSolution<Complete>);
static_assert(exahype2::terms::HasMeasuredUnknowns<Complete>);
static_assert(exahype2::terms::HasPostprocessUpdatedCell<Complete, double>);
static_assert(exahype2::terms::HasParticleAnalyticalSolution<Complete, Tracer>);
static_assert(exahype2::terms::HasCellPredicate<Complete>);
static_assert(exahype2::terms::HasFacePredicate<Complete>);
static_assert(exahype2::terms::InitialisesCells<Complete>);

static_assert(not exahype2::terms::HasFlux<Complete, float>);
static_assert(not exahype2::terms::HasRiemannSolver<Complete, float>);
static_assert(not exahype2::terms::HasPostprocessUpdatedCell<Complete, float>);

static_assert(not exahype2::terms::HasFlux<Defective, double>);
static_assert(not exahype2::terms::HasMaxEigenvalue<Defective, double>);
static_assert(not exahype2::terms::HasSourceTerm<Defective, double>);
static_assert(not exahype2::terms::HasRiemannSolver<Defective, double>);
static_assert(not exahype2::terms::HasSubcellRiemannSolver<Defective, double>);
static_assert(not exahype2::terms::HasInitialCondition<Defective, double>);
static_assert(not exahype2::terms::HasMeasuredUnknowns<Defective>);
static_assert(not exahype2::terms::HasPostprocessUpdatedCell<Defective, double>);
static_assert(not exahype2::terms::HasCellPredicate<Defective>);
static_assert(not exahype2::terms::HasFacePredicate<Defective>);
static_assert(not exahype2::terms::InitialisesCells<Defective>);
static_assert(not exahype2::terms::HasRefinementCriterion<Defective, double>);

static_assert(exahype2::fv::SolverConcept<FiniteVolumeSolver, double>);
static_assert(exahype2::dg::ader::SolverConcept<ADERDGSolver, double, double>);
static_assert(exahype2::dg::rk::SolverConcept<RungeKuttaDGSolver, double, double>);

static_assert(not exahype2::fv::SolverConcept<Complete, double>);
static_assert(not exahype2::dg::ader::SolverConcept<Complete, double, double>);
static_assert(not exahype2::dg::rk::SolverConcept<ADERDGSolver, double, double>);
static_assert(not exahype2::dg::ader::SolverConcept<ADERDGSolver, double, float>);

static_assert(exahype2::terms::IsPeriodicAlongEveryAxis<PeriodicAlongEveryAxis>);
static_assert(not exahype2::terms::IsPeriodicAlongEveryAxis<PeriodicAlongTheFirstAxis>);
static_assert(not exahype2::terms::IsPeriodicAlongEveryAxis<PeriodicAlongNoAxis>);
static_assert(exahype2::fv::SolverConcept<PeriodicAlongEveryAxis, double>);
static_assert(not exahype2::fv::SolverConcept<PeriodicAlongTheFirstAxis, double>);
static_assert(not exahype2::fv::SolverConcept<PeriodicAlongNoAxis, double>);
