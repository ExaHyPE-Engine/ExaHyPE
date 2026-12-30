// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "exahype2/dg/ader/Predictor.h"

#include "peano4/CellConnectivity.h"
#include "peano4/Constants.h"
#include "peano4/Loop.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/la/Vector.h"
#include "tarch/testing/UnitTest.h"
#include "unittests/exahype2/dg/KernelTestData.h"
#include "unittests/exahype2/dg/ader/KernelTestData.h"

namespace {
  using Tables            = exahype2::dg::unittests::BasisTableSet;
  using CellLayout        = exahype2::dg::ader::unittests::KernelTestSetup::CellLayout;
  using RuntimeParameters = exahype2::dg::ader::unittests::RuntimeParameters;

  constexpr int    NodesPerAxis            = CellLayout::NodesPerAxis;
  constexpr int    NumberOfUnknowns        = CellLayout::NumberOfUnknowns;
  constexpr int    NumberOfData            = CellLayout::NumberOfData;
  constexpr int    StateValuesPerCell      = CellLayout::NodesPerCell * NumberOfData;
  constexpr int    FluxValuesPerAxis       = CellLayout::NodesPerCell * NumberOfUnknowns;
  constexpr int    PaddedFluxValuesPerAxis = CellLayout::NodesPerCell * CellLayout::PaddedNumberOfUnknowns;
  constexpr double TimeStamp               = 0.5;
  constexpr double TimeStepSize            = 0.25;
  constexpr double Slope                   = 0.5;
  constexpr double DomainSize              = peano4::power(peano4::SubdivisionFactor, 3);
  constexpr double DomainOffset            = -DomainSize / peano4::SubdivisionFactor;

  constexpr double FluxSpeed               = 0.5;
  constexpr double DiffusionSpeed          = 0.25;
  constexpr double ProductSpeed            = 0.75;
  constexpr double SourceStrength          = 1.5;
  constexpr double DiffusiveSourceStrength = 0.5;
  constexpr double DivergingSpeed          = 1.0e30;
  constexpr double LinearFluxSpeed         = 0.5;
  constexpr double LinearProductSpeed      = 0.25;
  constexpr double LinearSourceRate        = 0.75;
  constexpr double ConstantSourceValue     = 4.0;

  constexpr double NonlinearSourceAverage = SourceStrength + (DiffusiveSourceStrength - ProductSpeed) * Slope;
  constexpr double NonlinearStateRate     = -FluxSpeed * Slope + NonlinearSourceAverage;
  constexpr double LinearTransportSpeed   = LinearFluxSpeed + LinearProductSpeed;

  struct NonlinearStub : exahype2::dg::ader::unittests::StubLayout {
    static constexpr bool   IsLinear                = false;
    static constexpr double PicardResidualTolerance = 1.0e-8;
  };

  struct LinearStub : exahype2::dg::ader::unittests::StubLayout {
    static constexpr bool IsLinear = true;
  };

  struct InertNonlinearSolver final : NonlinearStub {};

  struct TermSolver final : NonlinearStub {
    static INLINE_METHOD GPU_CALLABLE_METHOD void flux(
      const double* NOALIAS const                                   state,
      const double* const NOALIAS                                   stateGradients[DIMENSIONS],
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& position,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellSize,
      [[maybe_unused]] const double                                 timeStamp,
      [[maybe_unused]] const double                                 timeStepSize,
      const int                                                     normal,
      double* NOALIAS const                                         values,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
        values[unknown] +=
          FluxSpeed * (1.0 + normal) * state[unknown] + DiffusionSpeed * stateGradients[normal][unknown];
      }
    }

    static INLINE_METHOD GPU_CALLABLE_METHOD void sourceTerm(
      [[maybe_unused]] const double* NOALIAS const                  state,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& position,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellSize,
      [[maybe_unused]] const double                                 timeStamp,
      [[maybe_unused]] const double                                 timeStepSize,
      double* NOALIAS const                                         values,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
        values[unknown] += SourceStrength;
      }
    }

    static INLINE_METHOD GPU_CALLABLE_METHOD void diffusiveSourceTerm(
      [[maybe_unused]] const double* NOALIAS const                  state,
      const double* NOALIAS const                                   stateGradient,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& position,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellSize,
      [[maybe_unused]] const double                                 timeStamp,
      [[maybe_unused]] const double                                 timeStepSize,
      double* NOALIAS const                                         values,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
        double sumOverAxes = 0.0;
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          sumOverAxes += stateGradient[axis * NumberOfUnknowns + unknown];
        }
        values[unknown] += DiffusiveSourceStrength * sumOverAxes;
      }
    }

    static INLINE_METHOD GPU_CALLABLE_METHOD void nonconservativeProduct(
      [[maybe_unused]] const double* NOALIAS const                  state,
      const double* NOALIAS const                                   stateGradient,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& position,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellSize,
      [[maybe_unused]] const double                                 timeStamp,
      [[maybe_unused]] const double                                 timeStepSize,
      const int                                                     normal,
      double* NOALIAS const                                         values,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
        values[unknown] += ProductSpeed * (1.0 + normal) * stateGradient[unknown];
      }
    }
  };

  struct DivergingSolver final : NonlinearStub {
    static INLINE_METHOD GPU_CALLABLE_METHOD void flux(
      const double* NOALIAS const                                   state,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& position,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellSize,
      [[maybe_unused]] const double                                 timeStamp,
      [[maybe_unused]] const double                                 timeStepSize,
      [[maybe_unused]] const int                                    normal,
      double* NOALIAS const                                         values,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
        values[unknown] = DivergingSpeed * state[unknown];
      }
    }
  };

  struct CoordinateFlux {
    static INLINE_METHOD GPU_CALLABLE_METHOD void flux(
      [[maybe_unused]] const double* NOALIAS const                  state,
      const tarch::la::Vector<DIMENSIONS, double>&                  position,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellSize,
      [[maybe_unused]] const double                                 timeStamp,
      [[maybe_unused]] const double                                 timeStepSize,
      const int                                                     normal,
      double* NOALIAS const                                         values,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
        values[unknown] += (1.0 + normal) * position(normal);
      }
    }
  };

  struct ConstantSource {
    static INLINE_METHOD GPU_CALLABLE_METHOD void sourceTerm(
      [[maybe_unused]] const double* NOALIAS const                  state,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& position,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellSize,
      [[maybe_unused]] const double                                 timeStamp,
      [[maybe_unused]] const double                                 timeStepSize,
      double* NOALIAS const                                         values,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
        values[unknown] += ConstantSourceValue;
      }
    }
  };

  struct CoordinateFluxSourceSolver final : NonlinearStub, CoordinateFlux, ConstantSource {};
  struct ConstantSourceSolver final : NonlinearStub, ConstantSource {};
  struct CoordinateFluxSolver final : NonlinearStub, CoordinateFlux {};

  struct InertLinearSolver final : LinearStub {};

  struct LinearTransportTerms {
    static INLINE_METHOD GPU_CALLABLE_METHOD void flux(
      const double* NOALIAS const                                   state,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& position,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellSize,
      [[maybe_unused]] const double                                 timeStamp,
      [[maybe_unused]] const double                                 timeStepSize,
      const int                                                     normal,
      double* NOALIAS const                                         values,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
        values[unknown] = LinearFluxSpeed * (1.0 + normal) * state[unknown];
      }
    }

    static INLINE_METHOD GPU_CALLABLE_METHOD void nonconservativeProduct(
      [[maybe_unused]] const double* NOALIAS const                  state,
      const double* NOALIAS const                                   stateGradient,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& position,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellSize,
      [[maybe_unused]] const double                                 timeStamp,
      [[maybe_unused]] const double                                 timeStepSize,
      const int                                                     normal,
      double* NOALIAS const                                         values,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
        values[unknown] += LinearProductSpeed * (1.0 + normal) * stateGradient[unknown];
      }
    }
  };

  struct TransportSolver final : LinearStub, LinearTransportTerms {};

  struct SourceTransportSolver final : LinearStub, LinearTransportTerms {
    static INLINE_METHOD GPU_CALLABLE_METHOD void sourceTerm(
      const double* NOALIAS const                                   state,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& position,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellSize,
      [[maybe_unused]] const double                                 timeStamp,
      [[maybe_unused]] const double                                 timeStepSize,
      double* NOALIAS const                                         values,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
        values[unknown] += LinearSourceRate * state[unknown];
      }
    }
  };

  struct PointSourceSolver final : LinearStub {
    static constexpr int NumberOfPointSources = 1;

    static INLINE_METHOD GPU_CALLABLE_METHOD void pointSource(
      [[maybe_unused]] const double* NOALIAS const state,
      [[maybe_unused]] const double* NOALIAS const nodePosition,
      const double                                 timeStamp,
      [[maybe_unused]] const double                timeStepSize,
      double* NOALIAS const                        forceVector,
      [[maybe_unused]] const int                   pointSource,
      [[maybe_unused]] const RuntimeParameters&    parameters
    ) {
      for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
        forceVector[unknown] = 1.0 + unknown + timeStamp;
      }
    }
  };

  using InertScratch           = exahype2::dg::ader::Predictor<InertNonlinearSolver, double>::Nonlinear::Scratch;
  using TermScratch            = exahype2::dg::ader::Predictor<TermSolver, double>::Nonlinear::Scratch;
  using DivergingScratch       = exahype2::dg::ader::Predictor<DivergingSolver, double>::Nonlinear::Scratch;
  using InertLinearScratch     = exahype2::dg::ader::Predictor<InertLinearSolver, double>::Linear::Scratch;
  using TransportScratch       = exahype2::dg::ader::Predictor<TransportSolver, double>::Linear::Scratch;
  using SourceTransportScratch = exahype2::dg::ader::Predictor<SourceTransportSolver, double>::Linear::Scratch;

  struct FaceBuffers final {
    double  state[peano4::FacesPerCell][CellLayout::NodesPerFace * NumberOfData]{};
    double  flux[peano4::FacesPerCell][CellLayout::NodesPerFace * NumberOfUnknowns]{};
    double* stateHalves[peano4::FacesPerCell]{};
    double* fluxHalves[peano4::FacesPerCell]{};

    FaceBuffers() {
      for (int faceNumber = 0; faceNumber < peano4::FacesPerCell; faceNumber++) {
        stateHalves[faceNumber] = state[faceNumber];
        fluxHalves[faceNumber]  = flux[faceNumber];
      }
    }

    FaceBuffers(const FaceBuffers& other)            = delete;
    FaceBuffers(FaceBuffers&& other)                 = delete;
    FaceBuffers& operator=(const FaceBuffers& other) = delete;
    FaceBuffers& operator=(FaceBuffers&& other)      = delete;
    ~FaceBuffers()                                   = default;
  };

  int getCellNodeOnFace(const int normal, const int faceNode, const int lineNode) {
    auto nodeIndex    = peano4::dDelinearisedExclusive(faceNode, NodesPerAxis, normal);
    nodeIndex(normal) = lineNode;
    return peano4::dLinearised(nodeIndex, NodesPerAxis);
  }

  tarch::la::Vector<DIMENSIONS, double> getCellSize() {
    tarch::la::Vector<DIMENSIONS, double> cellSize;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      cellSize(axis) = 0.5 + 0.25 * axis;
    }
    return cellSize;
  }

  double getBaseValue(const int value) { return 1.0 + 0.25 * value; }

  double getVaryingCellStateEntry(const int cellNode, const int value) { return 1.0 + 0.125 * (cellNode + value); }

  void fillVaryingCellState(double (&cellState)[StateValuesPerCell]) {
    for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
      for (int value = 0; value < NumberOfData; value++) {
        cellState[cellNode * NumberOfData + value] = getVaryingCellStateEntry(cellNode, value);
      }
    }
  }

  double getLinearCellStateEntry(const Tables& tables, const int cellNode, const int value, const double cellSize) {
    return getBaseValue(value)
      + Slope * cellSize * tables.quadraturePoints[peano4::dDelinearised(cellNode, NodesPerAxis)(0)];
  }

  void fillLinearCellState(const Tables& tables, double (&cellState)[StateValuesPerCell], const double cellSize) {
    for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
      for (int value = 0; value < NumberOfData; value++) {
        cellState[cellNode * NumberOfData + value] = getLinearCellStateEntry(tables, cellNode, value, cellSize);
      }
    }
  }

  struct TaylorCoefficients final {
    double offset[NodesPerAxis][NumberOfUnknowns]{};
    double slope[NodesPerAxis][NumberOfUnknowns]{};
    double factor[NodesPerAxis]{};
  };

  TaylorCoefficients getTaylorCoefficients(const double transportSpeed, const double sourceRate) {
    TaylorCoefficients coefficients;
    coefficients.factor[0] = 1.0;
    for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
      coefficients.offset[0][unknown] = getBaseValue(unknown);
      coefficients.slope[0][unknown]  = Slope;
    }
    double factor = 1.0;
    for (int order = 1; order < NodesPerAxis; order++) {
      factor *= TimeStepSize / (order + 1);
      coefficients.factor[order] = factor;
      for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
        coefficients.offset[order][unknown] = sourceRate * coefficients.offset[order - 1][unknown]
          - transportSpeed * coefficients.slope[order - 1][unknown];
        coefficients.slope[order][unknown] = sourceRate * coefficients.slope[order - 1][unknown];
      }
    }
    return coefficients;
  }

  template <typename Derived>
  int predict(
    const Tables& tables,
    FaceBuffers&  faces,
    double (&cellState)[StateValuesPerCell],
    double* const       scratch,
    const double* const pointSourceLocations = nullptr
  ) {
    static constexpr tarch::la::Vector<DIMENSIONS, double> CellCentre(1.0);
    return exahype2::dg::ader::Predictor<Derived, double>::predict(
      CellCentre,
      getCellSize(),
      tarch::la::Vector<DIMENSIONS, double>(DomainOffset),
      tarch::la::Vector<DIMENSIONS, double>(DomainSize),
      faces.stateHalves,
      faces.fluxHalves,
      cellState,
      pointSourceLocations,
      scratch,
      tables.getView(),
      TimeStamp,
      TimeStepSize,
      RuntimeParameters{}
    );
  }

  template <typename Derived>
  void predictCellState(
    const Tables& tables,
    double (&cellState)[StateValuesPerCell],
    const double* const pointSourceLocations = nullptr
  ) {
    FaceBuffers         faces;
    std::vector<double> scratch(exahype2::dg::ader::Predictor<Derived, double>::ScratchSize, 0.0);
    predict<Derived>(tables, faces, cellState, scratch.data(), pointSourceLocations);
  }

  void validateFaceStates(const double* const* const stateHalves, const double* const expectedState) {
    const Tables tables;
    for (int normal = 0; normal < DIMENSIONS; normal++) {
      for (int faceNode = 0; faceNode < CellLayout::NodesPerFace; faceNode++) {
        for (int value = 0; value < NumberOfData; value++) {
          double lower = 0.0;
          double upper = 0.0;
          for (int lineNode = 0; lineNode < NodesPerAxis; lineNode++) {
            const double nodeValue =
              expectedState[getCellNodeOnFace(normal, faceNode, lineNode) * NumberOfData + value];
            lower += tables.leftFaceCoefficients[lineNode] * nodeValue;
            upper += tables.rightFaceCoefficients[lineNode] * nodeValue;
          }
          const int entry = faceNode * NumberOfData + value;
          VALIDATE_NUMERICAL_EQUALS(stateHalves[normal][entry], lower, normal, faceNode, value);
          VALIDATE_NUMERICAL_EQUALS(stateHalves[normal + DIMENSIONS][entry], upper, normal, faceNode, value);
        }
      }
    }
  }

  void validateFaceFluxes(const double* const* const fluxHalves, const double* const expectedFlux) {
    const Tables tables;
    for (int normal = 0; normal < DIMENSIONS; normal++) {
      for (int faceNode = 0; faceNode < CellLayout::NodesPerFace; faceNode++) {
        for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
          double lower = 0.0;
          double upper = 0.0;
          for (int lineNode = 0; lineNode < NodesPerAxis; lineNode++) {
            const int    cellNode  = getCellNodeOnFace(normal, faceNode, lineNode);
            const double nodeValue = expectedFlux[normal * FluxValuesPerAxis + cellNode * NumberOfUnknowns + unknown];
            lower += tables.leftFaceCoefficients[lineNode] * nodeValue;
            upper += tables.rightFaceCoefficients[lineNode] * nodeValue;
          }
          const int entry = faceNode * NumberOfUnknowns + unknown;
          VALIDATE_NUMERICAL_EQUALS(fluxHalves[normal][entry], lower, normal, faceNode, unknown);
          VALIDATE_NUMERICAL_EQUALS(fluxHalves[normal + DIMENSIONS][entry], upper, normal, faceNode, unknown);
        }
      }
    }
  }
} // namespace

UNIT_TEST("A nonlinear system without terms keeps the cell state, copies it to the faces and converges in one sweep") {
  GIVEN("Basis tables and a varying cell state") {
    const Tables tables;
    double       cellState[StateValuesPerCell];
    fillVaryingCellState(cellState);

    WHEN("The predictor of a nonlinear system without terms runs") {
      FaceBuffers faces;
      double      scratch[InertScratch::Size] = {};
      const int   numberOfSweeps              = predict<InertNonlinearSolver>(tables, faces, cellState, scratch);

      THEN("One sweep converges and the cell state and its time average keep every value bitwise") {
        VALIDATE_EQUALS(numberOfSweeps, 1);
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          for (int value = 0; value < NumberOfData; value++) {
            VALIDATE_EQUALS(
              cellState[cellNode * NumberOfData + value],
              getVaryingCellStateEntry(cellNode, value),
              cellNode,
              value
            );
            VALIDATE_EQUALS(
              scratch[InertScratch::TimeAveragedStateOffset + cellNode * CellLayout::PaddedNumberOfData + value],
              getVaryingCellStateEntry(cellNode, value),
              cellNode,
              value
            );
          }
        }
      }

      THEN("Every face stores the extrapolated cell state and a zero flux") {
        validateFaceStates(faces.stateHalves, cellState);
        for (int faceNumber = 0; faceNumber < peano4::FacesPerCell; faceNumber++) {
          for (int entry = 0; entry < CellLayout::NodesPerFace * NumberOfUnknowns; entry++) {
            VALIDATE_NUMERICAL_EQUALS(faces.flux[faceNumber][entry], 0.0, faceNumber, entry);
          }
        }
      }
    }
  }
}

UNIT_TEST("The nonlinear predictor changes a linear profile by the exact amount of its terms") {
  GIVEN("Basis tables and a cell whose state is linear along the first axis") {
    const Tables tables;
    const auto   cellSize = getCellSize();
    double       cellState[StateValuesPerCell];
    fillLinearCellState(tables, cellState, cellSize(0));

    WHEN("The predictor of a flux, a product, a source and a diffusive source runs") {
      FaceBuffers faces;
      double      scratch[TermScratch::Size] = {};
      const int   numberOfSweeps             = predict<TermSolver>(tables, faces, cellState, scratch);

      THEN("The first sweep reaches the solution and the second one confirms it") {
        VALIDATE_EQUALS(numberOfSweeps, 2);
      }

      THEN("The time-averaged source and the faces store the time averages of the moved profile") {
        double averagedState[StateValuesPerCell];
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          for (int value = 0; value < NumberOfData; value++) {
            const double moved = (value < NumberOfUnknowns) ? 0.5 * TimeStepSize * NonlinearStateRate : 0.0;
            averagedState[cellNode * NumberOfData + value] =
              getLinearCellStateEntry(tables, cellNode, value, cellSize(0)) + moved;
          }
        }
        double averagedFlux[DIMENSIONS * FluxValuesPerAxis];
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
            for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
              const double diffusion = (axis == 0) ? DiffusionSpeed * Slope : 0.0;
              averagedFlux[axis * FluxValuesPerAxis + cellNode * NumberOfUnknowns + unknown] =
                FluxSpeed * (1.0 + axis) * averagedState[cellNode * NumberOfData + unknown] + diffusion;
            }
          }
        }

        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
            VALIDATE_NUMERICAL_EQUALS(
              scratch[TermScratch::TimeAveragedSourceOffset + cellNode * CellLayout::PaddedNumberOfUnknowns + unknown],
              NonlinearSourceAverage,
              cellNode,
              unknown
            );
          }
        }
        validateFaceStates(faces.stateHalves, averagedState);
        validateFaceFluxes(faces.fluxHalves, averagedFlux);
      }

      THEN("The volume integral moves the unknowns alone by the time step times the rate of the profile") {
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
            VALIDATE_NUMERICAL_EQUALS(
              cellState[cellNode * NumberOfData + unknown],
              getLinearCellStateEntry(tables, cellNode, unknown, cellSize(0)) + TimeStepSize * NonlinearStateRate,
              cellNode,
              unknown
            );
          }
          for (int value = NumberOfUnknowns; value < NumberOfData; value++) {
            VALIDATE_NUMERICAL_EQUALS(
              cellState[cellNode * NumberOfData + value],
              getLinearCellStateEntry(tables, cellNode, value, cellSize(0)),
              cellNode,
              value
            );
          }
        }
      }
    }
  }
}

UNIT_TEST("A flux that drives the iterate past the divergence bound reports a diverged cell") {
  GIVEN("Basis tables and a cell whose state is linear along the first axis") {
    const Tables tables;
    const auto   cellSize = getCellSize();
    double       cellState[StateValuesPerCell];
    fillLinearCellState(tables, cellState, cellSize(0));

    WHEN("The predictor of a flux that scales the state by 1e30 runs") {
      FaceBuffers faces;
      double      scratch[DivergingScratch::Size] = {};
      const int   outcome                         = predict<DivergingSolver>(tables, faces, cellState, scratch);

      THEN("The outcome marks the Picard iteration as diverged") {
        VALIDATE_EQUALS(outcome, exahype2::dg::ader::DivergedPicardIteration);
      }
    }
  }
}

UNIT_TEST(
  "The identity of the prediction statistics contains zero cells and combining two statistics adds their numbers and "
  "keeps the smaller slot of a diverged cell"
) {
  using Statistics = exahype2::dg::ader::PredictionStatistics;

  WHEN("The test takes the identity of the prediction statistics") {
    const Statistics identity = Statistics::identity();

    THEN("The identity counts zero diverged and zero unconverged cells and stores the slot -1") {
      VALIDATE_EQUALS(identity.numberOfDivergedCells, 0);
      VALIDATE_EQUALS(identity.numberOfUnconvergedCells, 0);
      VALIDATE_EQUALS(identity.firstDivergedCell, -1);
    }
  }

  GIVEN(
    "The statistics of one diverged cell in slot 7 and two unconverged cells and of three diverged cells in slot 5 "
    "and four unconverged cells"
  ) {
    static constexpr Statistics First{1, 2, 7};
    static constexpr Statistics Second{3, 4, 5};

    WHEN("The two statistics combine") {
      const Statistics combined = Statistics::combine(First, Second);

      THEN("The combination counts four diverged and six unconverged cells and the slot 5") {
        VALIDATE_EQUALS(combined.numberOfDivergedCells, 4);
        VALIDATE_EQUALS(combined.numberOfUnconvergedCells, 6);
        VALIDATE_EQUALS(combined.firstDivergedCell, 5);
      }
    }
  }

  GIVEN("The statistics of one diverged cell in slot 9 and the statistics of cells that did not diverge") {
    static constexpr Statistics Diverged{1, 0, 9};
    static constexpr Statistics WithoutDivergence{0, 0, -1};
    static constexpr Statistics Unconverged{0, 1, -1};

    WHEN("The statistics combine in both orders and those without a diverged cell combine with each other") {
      const int divergedFirst   = Statistics::combine(Diverged, WithoutDivergence).firstDivergedCell;
      const int divergedSecond  = Statistics::combine(WithoutDivergence, Diverged).firstDivergedCell;
      const int neitherDiverged = Statistics::combine(Unconverged, Unconverged).firstDivergedCell;

      THEN("A combination with the diverged cell returns the slot 9 and a combination without it the slot -1") {
        VALIDATE_EQUALS(divergedFirst, 9);
        VALIDATE_EQUALS(divergedSecond, 9);
        VALIDATE_EQUALS(neitherDiverged, -1);
      }
    }
  }
}

UNIT_TEST("A predictor launch runs at least one team and at most one team per group of cells that a team advances") {
  using Kernel = exahype2::dg::ader::Predictor<InertNonlinearSolver, double>;

  GIVEN("The threads of a predictor team, the threads per cell and the groups of cells of one team") {
    const int threadsPerTeam = Kernel::getThreadsPerTeam();
    const int threadsPerCell = Kernel::getThreadsPerCell();
    const int groupsPerTeam  = threadsPerTeam / threadsPerCell;

    WHEN("The predictor counts its teams and its scratch chunks for 1, 7 and 4096 cells") {
      static constexpr int NumbersOfCells[3]  = {1, 7, 4096};
      int                  numbersOfTeams[3]  = {};
      int                  numbersOfChunks[3] = {};
      for (int entry = 0; entry < 3; entry++) {
        numbersOfTeams[entry]  = Kernel::getNumberOfTeams(NumbersOfCells[entry]);
        numbersOfChunks[entry] = Kernel::getNumberOfScratchChunks(NumbersOfCells[entry]);
      }

      THEN("A cell runs on one to all threads of a team and every launch stays within its team and chunk bounds") {
        VALIDATE(threadsPerCell >= 1 and threadsPerCell <= threadsPerTeam, threadsPerCell, threadsPerTeam);
        VALIDATE(threadsPerCell <= Kernel::CellLayout::NodesPerCell, threadsPerCell);
        for (int entry = 0; entry < 3; entry++) {
          const int numberOfCells  = NumbersOfCells[entry];
          const int numberOfTeams  = numbersOfTeams[entry];
          const int numberOfChunks = numbersOfChunks[entry];
          VALIDATE(numberOfTeams >= 1 and numberOfTeams <= numberOfCells, numberOfTeams, numberOfCells);
          VALIDATE(
            numberOfTeams <= (numberOfCells + groupsPerTeam - 1) / groupsPerTeam,
            numberOfTeams,
            numberOfCells,
            groupsPerTeam
          );
          VALIDATE(
            numberOfChunks >= groupsPerTeam and numberOfChunks % groupsPerTeam == 0,
            numberOfChunks,
            groupsPerTeam,
            numberOfCells
          );
        }
      }
    }
  }
}

UNIT_TEST("A linear system without terms keeps the cell state, copies it to the faces and writes zero face fluxes") {
  GIVEN("Basis tables and a varying cell state") {
    const Tables tables;
    double       cellState[StateValuesPerCell];
    fillVaryingCellState(cellState);

    WHEN("The predictor of a linear system without terms runs") {
      FaceBuffers faces;
      double      scratch[InertLinearScratch::Size] = {};
      const int   numberOfSweeps                    = predict<InertLinearSolver>(tables, faces, cellState, scratch);

      THEN("The outcome is zero and the cell state keeps every value") {
        VALIDATE_EQUALS(numberOfSweeps, 0);
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          for (int value = 0; value < NumberOfData; value++) {
            VALIDATE_NUMERICAL_EQUALS(
              cellState[cellNode * NumberOfData + value],
              getVaryingCellStateEntry(cellNode, value),
              cellNode,
              value
            );
          }
        }
      }

      THEN("Every face stores the extrapolated cell state and a zero flux") {
        validateFaceStates(faces.stateHalves, cellState);
        for (int faceNumber = 0; faceNumber < peano4::FacesPerCell; faceNumber++) {
          for (int entry = 0; entry < CellLayout::NodesPerFace * NumberOfUnknowns; entry++) {
            VALIDATE_NUMERICAL_EQUALS(faces.flux[faceNumber][entry], 0.0, faceNumber, entry);
          }
        }
      }
    }
  }
}

UNIT_TEST("The linear predictor translates a linear profile by the flux and the product times the time step size") {
  GIVEN("Basis tables and a cell whose state is linear along the first axis") {
    const Tables tables;
    const auto   cellSize = getCellSize();
    double       cellState[StateValuesPerCell];
    fillLinearCellState(tables, cellState, cellSize(0));

    WHEN("The predictor of a flux and a product that transport every unknown runs") {
      FaceBuffers faces;
      double      scratch[TransportScratch::Size] = {};
      predict<TransportSolver>(tables, faces, cellState, scratch);

      THEN("The cell state drops by the time step times the transport speed times the slope in the unknowns alone") {
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
            const double expected = getLinearCellStateEntry(tables, cellNode, unknown, cellSize(0))
              - TimeStepSize * LinearTransportSpeed * Slope;
            VALIDATE_NUMERICAL_EQUALS(cellState[cellNode * NumberOfData + unknown], expected, cellNode, unknown);
          }
          for (int value = NumberOfUnknowns; value < NumberOfData; value++) {
            VALIDATE_NUMERICAL_EQUALS(
              cellState[cellNode * NumberOfData + value],
              getLinearCellStateEntry(tables, cellNode, value, cellSize(0)),
              cellNode,
              value
            );
          }
        }
      }

      THEN("The flux of the time-averaged state is the transport speed times the slope along the first axis alone") {
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
            for (int axis = 0; axis < DIMENSIONS; axis++) {
              const double expected = (axis == 0) ? LinearTransportSpeed * Slope : 0.0;
              VALIDATE_NUMERICAL_EQUALS(
                scratch
                  [TransportScratch::FluxOffset + axis * PaddedFluxValuesPerAxis
                   + cellNode * CellLayout::PaddedNumberOfUnknowns + unknown],
                expected,
                axis,
                cellNode,
                unknown
              );
            }
          }
        }
      }
    }
  }
}

UNIT_TEST("The Taylor recursion of a linear flux, product and source reproduces the time derivatives of the system") {
  GIVEN("Basis tables and a cell whose state is linear along the first axis") {
    const Tables tables;
    const auto   cellSize = getCellSize();
    double       cellState[StateValuesPerCell];
    fillLinearCellState(tables, cellState, cellSize(0));

    WHEN("The predictor of a transporting flux and product and of a linear source runs") {
      FaceBuffers faces;
      double      scratch[SourceTransportScratch::Size] = {};
      predict<SourceTransportSolver>(tables, faces, cellState, scratch);

      THEN("The time averages and the updated cell state follow the Taylor series of the system") {
        const TaylorCoefficients coefficients = getTaylorCoefficients(LinearTransportSpeed, LinearSourceRate);

        double averagedState[CellLayout::NodesPerCell * NumberOfUnknowns];
        double averagedFlux[NumberOfUnknowns] = {};
        for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
          for (int order = 0; order < NodesPerAxis; order++) {
            averagedFlux[unknown] +=
              coefficients.factor[order] * LinearTransportSpeed * coefficients.slope[order][unknown];
          }
        }
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          const double reference = tables.quadraturePoints[peano4::dDelinearised(cellNode, NodesPerAxis)(0)];
          for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
            double average = 0.0;
            for (int order = 0; order < NodesPerAxis; order++) {
              average += coefficients.factor[order]
                * (coefficients.offset[order][unknown] + coefficients.slope[order][unknown] * cellSize(0) * reference);
            }
            averagedState[cellNode * NumberOfUnknowns + unknown] = average;
          }
        }

        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
            const double average = averagedState[cellNode * NumberOfUnknowns + unknown];
            VALIDATE_NUMERICAL_EQUALS(
              scratch
                [SourceTransportScratch::TimeAveragedStateOffset + cellNode * CellLayout::PaddedNumberOfData + unknown],
              average,
              cellNode,
              unknown
            );
            for (int axis = 0; axis < DIMENSIONS; axis++) {
              const double expectedFlux = (axis == 0) ? averagedFlux[unknown] : 0.0;
              VALIDATE_NUMERICAL_EQUALS(
                scratch
                  [SourceTransportScratch::FluxOffset + axis * PaddedFluxValuesPerAxis
                   + cellNode * CellLayout::PaddedNumberOfUnknowns + unknown],
                expectedFlux,
                axis,
                cellNode,
                unknown
              );
            }
            const double expectedState = getLinearCellStateEntry(tables, cellNode, unknown, cellSize(0))
              + TimeStepSize * (LinearSourceRate * average - averagedFlux[unknown]);
            VALIDATE_NUMERICAL_EQUALS(cellState[cellNode * NumberOfData + unknown], expectedState, cellNode, unknown);
          }
        }
      }
    }
  }
}

UNIT_TEST("The volume integral subtracts the flux divergence and adds the source, both times the time step size") {
  GIVEN("Basis tables and three copies of a varying cell state") {
    const Tables tables;
    double       withBothTerms[StateValuesPerCell];
    double       withoutFlux[StateValuesPerCell];
    double       withoutSource[StateValuesPerCell];
    fillVaryingCellState(withBothTerms);
    fillVaryingCellState(withoutFlux);
    fillVaryingCellState(withoutSource);

    WHEN("The predictors run for a flux growing with the coordinates and a constant source and for each term alone") {
      predictCellState<CoordinateFluxSourceSolver>(tables, withBothTerms);
      predictCellState<ConstantSourceSolver>(tables, withoutFlux);
      predictCellState<CoordinateFluxSolver>(tables, withoutSource);

      THEN("The unknowns alone gain the time step times the source minus the divergence of the flux") {
        double fluxDivergence = 0.0;
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          fluxDivergence += 1.0 + axis;
        }
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
            const int    entry   = cellNode * NumberOfData + unknown;
            const double initial = getVaryingCellStateEntry(cellNode, unknown);
            VALIDATE_NUMERICAL_EQUALS(
              withBothTerms[entry],
              initial + TimeStepSize * (ConstantSourceValue - fluxDivergence),
              cellNode,
              unknown
            );
            VALIDATE_NUMERICAL_EQUALS(
              withoutFlux[entry],
              initial + TimeStepSize * ConstantSourceValue,
              cellNode,
              unknown
            );
            VALIDATE_NUMERICAL_EQUALS(withoutSource[entry], initial - TimeStepSize * fluxDivergence, cellNode, unknown);
          }
          for (int value = NumberOfUnknowns; value < NumberOfData; value++) {
            const int entry = cellNode * NumberOfData + value;
            VALIDATE_NUMERICAL_EQUALS(withBothTerms[entry], getVaryingCellStateEntry(cellNode, value), cellNode, value);
          }
        }
      }
    }
  }
}

UNIT_TEST("The volume integral adds the time step size times the time-averaged force of a point source") {
  GIVEN("Basis tables, a varying cell state and a point source inside the cell of a solver without flux and product") {
    const Tables tables;
    double       cellState[StateValuesPerCell];
    fillVaryingCellState(cellState);
    const auto cellSize   = getCellSize();
    double     cellVolume = 1.0;
    double     location[DIMENSIONS];
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      cellVolume *= cellSize(axis);
      location[axis] = 1.0 + cellSize(axis) * (0.2 + 0.25 * axis - 0.5);
    }

    WHEN("The predictor of the point source runs") {
      predictCellState<PointSourceSolver>(tables, cellState, location);

      THEN("The cell integral of every unknown grows by the time step size times the force in the middle of the step") {
        for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
          double growth = 0.0;
          for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
            const auto index  = peano4::dDelinearised(cellNode, NodesPerAxis);
            double     weight = cellVolume;
            for (int axis = 0; axis < DIMENSIONS; axis++) {
              weight *= tables.quadratureWeights[index(axis)];
            }
            growth +=
              weight * (cellState[cellNode * NumberOfData + unknown] - getVaryingCellStateEntry(cellNode, unknown));
          }
          VALIDATE_NUMERICAL_EQUALS(growth, TimeStepSize * (1.0 + unknown + TimeStamp + 0.5 * TimeStepSize), unknown);
        }
      }

      THEN("The auxiliary variable of every node keeps its value") {
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          for (int value = NumberOfUnknowns; value < NumberOfData; value++) {
            VALIDATE_NUMERICAL_EQUALS(
              cellState[cellNode * NumberOfData + value],
              getVaryingCellStateEntry(cellNode, value),
              cellNode,
              value
            );
          }
        }
      }
    }
  }
}
