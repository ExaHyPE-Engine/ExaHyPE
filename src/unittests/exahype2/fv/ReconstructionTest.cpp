// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include <vector>

#include "exahype2/TimeStepping.h"
#include "exahype2/fv/GaussLegendreBasis.h"
#include "exahype2/fv/Patch.h"
#include "exahype2/fv/ader/Scheme.h"
#include "exahype2/fv/limiter/SlopeLimiter.h"
#include "exahype2/fv/reconstruction/Constant.h"
#include "exahype2/fv/reconstruction/LimitedLinear.h"
#include "exahype2/fv/reconstruction/WENO.h"
#include "exahype2/fv/singlestep/PatchUpdate.h"
#include "tarch/testing/UnitTest.h"

namespace {
  struct RuntimeParameters final {};

  struct HaloOnly final {
    static constexpr int HaloSize = 1;
  };

  struct StatefulHalo final {
    static constexpr int HaloSize = 1;
    int                  state{0};
  };

  struct NoHalo final {};

  struct AdaptiveRusanovSolver {
    using RuntimeParameters = ::RuntimeParameters;

    static constexpr int                          PatchSize                  = 4;
    static constexpr int                          NumberOfUnknowns           = 2;
    static constexpr int                          NumberOfAuxiliaryVariables = 1;
    static constexpr exahype2::TimeStepping::Rule TimeSteppingRule           = exahype2::TimeStepping::Rule::Adaptive;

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
    static double maxEigenvalue(
      const double*                                Q,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      double                                       t,
      double                                       dt,
      int                                          normal,
      const RuntimeParameters&                     parameters
    );
  };

  struct AdaptiveRiemannSolver : AdaptiveRusanovSolver {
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
    static bool supportsHighOrderReconstruction(
      const double*                                Q,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      const RuntimeParameters&                     parameters
    );
    static int reconstructionWeightsOf(int entry);
  };

  struct AdaptiveCompleteSolver final : AdaptiveRiemannSolver {
    static void diffusiveSourceTerm(
      const double*                                Q,
      const double*                                gradientQ,
      const tarch::la::Vector<DIMENSIONS, double>& x,
      const tarch::la::Vector<DIMENSIONS, double>& h,
      double                                       t,
      double                                       dt,
      double*                                      S,
      const RuntimeParameters&                     parameters
    );
  };

  template <typename StoragePrecision>
  struct SelfContainedPolynomial final {
    using Basis = exahype2::fv::GaussLegendreBasis<3>;

    static constexpr int HaloSize = 1;

    template <int NumberOfVolumesPerAxis, int NumberOfData>
    static constexpr int PatchScratchSize = 0;

    template <typename Derived>
    GPU_CALLABLE_METHOD static void reconstructPatch(
      const StoragePrecision*                      patch,
      const StoragePrecision* NOALIAS const*,
      const tarch::la::Vector<DIMENSIONS, double>&,
      const tarch::la::Vector<DIMENSIONS, double>&,
      double*                                      nodalStates,
      double*,
      const exahype2::dg::ader::TeamWorkers&       workers,
      const typename Derived::RuntimeParameters&,
      const StoragePrecision* const*
    ) {
      constexpr int Entries = Derived::NumberOfUnknowns + Derived::NumberOfAuxiliaryVariables;
      constexpr int Nodes   = peano4::power(Basis::NumberOfNodes, DIMENSIONS);
      constexpr int Volumes = peano4::power(Derived::PatchSize, DIMENSIONS);
      for (int volume = workers.teamThread; volume < Volumes; volume += workers.teamThreads) {
        for (int node = 0; node < Nodes; node++) {
          for (int entry = 0; entry < Entries; entry++) {
            nodalStates[(volume * Nodes + node) * Entries + entry] = patch[volume * Entries + entry];
          }
        }
      }
    }
  };

  using DoublePolynomial        = SelfContainedPolynomial<double>;
  using FloatToDoublePolynomial = SelfContainedPolynomial<float>;

  struct FloatToDoubleAderSolver final : AdaptiveRusanovSolver {
    using Reconstruction = FloatToDoublePolynomial;
  };
} // namespace

UNIT_TEST("Every finite-volume reconstruction satisfies HaloStencil and only the concept of its solver family") {
  GIVEN("Constant, LimitedLinear, WENO, a halo-only stencil, a stateful stencil and a type without HaloSize") {
    using Constant      = exahype2::fv::reconstruction::Constant;
    using LimitedLinear = exahype2::fv::reconstruction::LimitedLinear<exahype2::fv::limiter::Minmod>;
    using WENO          = exahype2::fv::reconstruction::WENO<2, exahype2::fv::reconstruction::weno::JiangShu<8>>;

    THEN("Only empty types with HaloSize satisfy HaloStencil") {
      VALIDATE_EQUALS((exahype2::fv::HaloStencil<Constant>), true);
      VALIDATE_EQUALS((exahype2::fv::HaloStencil<LimitedLinear>), true);
      VALIDATE_EQUALS((exahype2::fv::HaloStencil<WENO>), true);
      VALIDATE_EQUALS((exahype2::fv::HaloStencil<HaloOnly>), true);
      VALIDATE_EQUALS((exahype2::fv::HaloStencil<StatefulHalo>), false);
      VALIDATE_EQUALS((exahype2::fv::HaloStencil<NoHalo>), false);
    }

    THEN("Only Constant and LimitedLinear satisfy VolumeReconstruction") {
      VALIDATE_EQUALS(
        (exahype2::fv::singlestep::VolumeReconstruction<Constant, AdaptiveCompleteSolver, double, double>),
        true
      );
      VALIDATE_EQUALS(
        (exahype2::fv::singlestep::VolumeReconstruction<LimitedLinear, AdaptiveRiemannSolver, double, double>),
        true
      );
      VALIDATE_EQUALS(
        (exahype2::fv::singlestep::VolumeReconstruction<Constant, AdaptiveRusanovSolver, double, double>),
        true
      );
      VALIDATE_EQUALS(
        (exahype2::fv::singlestep::VolumeReconstruction<LimitedLinear, AdaptiveRusanovSolver, double, double>),
        true
      );
      VALIDATE_EQUALS(
        (exahype2::fv::singlestep::VolumeReconstruction<Constant, AdaptiveRusanovSolver, float, double>),
        true
      );
      VALIDATE_EQUALS(
        (exahype2::fv::singlestep::VolumeReconstruction<LimitedLinear, AdaptiveRusanovSolver, float, double>),
        true
      );
      VALIDATE_EQUALS(
        (exahype2::fv::singlestep::VolumeReconstruction<WENO, AdaptiveCompleteSolver, double, double>),
        false
      );
      VALIDATE_EQUALS(
        (exahype2::fv::singlestep::VolumeReconstruction<HaloOnly, AdaptiveCompleteSolver, double, double>),
        false
      );
      VALIDATE_EQUALS(
        (exahype2::fv::singlestep::VolumeReconstruction<NoHalo, AdaptiveCompleteSolver, double, double>),
        false
      );
    }

    THEN("WENO satisfies PolynomialReconstruction with and without reconstruction weights") {
      VALIDATE_EQUALS(
        (exahype2::fv::ader::PolynomialReconstruction<WENO, AdaptiveCompleteSolver, double, double>),
        true
      );
      VALIDATE_EQUALS(
        (exahype2::fv::ader::PolynomialReconstruction<WENO, AdaptiveRusanovSolver, double, double>),
        true
      );
      VALIDATE_EQUALS(
        (exahype2::fv::ader::PolynomialReconstruction<WENO, AdaptiveRusanovSolver, float, double>),
        true
      );
      VALIDATE_EQUALS(
        (exahype2::fv::ader::PolynomialReconstruction<Constant, AdaptiveCompleteSolver, double, double>),
        false
      );
      VALIDATE_EQUALS(
        (exahype2::fv::ader::PolynomialReconstruction<LimitedLinear, AdaptiveCompleteSolver, double, double>),
        false
      );
      VALIDATE_EQUALS(
        (exahype2::fv::ader::PolynomialReconstruction<HaloOnly, AdaptiveCompleteSolver, double, double>),
        false
      );
      VALIDATE_EQUALS(
        (exahype2::fv::ader::PolynomialReconstruction<NoHalo, AdaptiveCompleteSolver, double, double>),
        false
      );
    }

    THEN("A self-contained policy satisfies PolynomialReconstruction with its configured storage precision") {
      VALIDATE_EQUALS(
        (exahype2::fv::ader::PolynomialReconstruction<DoublePolynomial, AdaptiveRusanovSolver, double, double>),
        true
      );
      VALIDATE_EQUALS(
        (exahype2::fv::ader::PolynomialReconstruction<DoublePolynomial, AdaptiveCompleteSolver, double, double>),
        true
      );
      VALIDATE_EQUALS(
        (exahype2::fv::ader::PolynomialReconstruction<FloatToDoublePolynomial, FloatToDoubleAderSolver, float, double>),
        true
      );
      VALIDATE_EQUALS(
        (exahype2::fv::ader::PolynomialReconstruction<FloatToDoublePolynomial, FloatToDoubleAderSolver, double, double>),
        false
      );

      using Scheme = exahype2::fv::ader::Scheme<FloatToDoubleAderSolver, double>;
      std::vector<float>  patch(Scheme::VolumesPerPatch * Scheme::NumberOfData);
      std::vector<double> scratch(Scheme::PatchScratchSize);
      for (int i = 0; i < static_cast<int>(patch.size()); i++) {
        patch[i] = static_cast<float>(i + 1);
      }
      const float* halo[peano4::FacesPerCell]{};
      Scheme::reconstructPatch(patch.data(), halo, {}, {}, scratch.data(), {}, {});
      for (int volume = 0; volume < Scheme::VolumesPerPatch; volume++) {
        for (int i = 0; i < Scheme::NodalStateSize; i++) {
          VALIDATE_EQUALS(
            scratch[Scheme::NodalStatesOffset + volume * Scheme::NodalStateSize + i],
            patch[volume * Scheme::NumberOfData + i % Scheme::NumberOfData]
          );
        }
      }
    }
  }
}
