// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "exahype2/dg/ader/LinearPredictor.h"

#include "exahype2/dg/Basis.h"
#include "exahype2/dg/ader/TeamWorkers.h"
#include "peano4/CellConnectivity.h"
#include "peano4/Constants.h"
#include "peano4/Loop.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/accelerator/ParallelFor.h"
#include "tarch/accelerator/Range.h"
#include "tarch/la/Vector.h"
#include "tarch/testing/UnitTest.h"
#include "unittests/exahype2/dg/KernelTestData.h"
#include "unittests/exahype2/dg/ader/KernelTestData.h"

namespace {
  using Setup             = exahype2::dg::ader::unittests::KernelTestSetup;
  using Tables            = exahype2::dg::unittests::BasisTableSet;
  using StubLayout        = exahype2::dg::ader::unittests::StubLayout;
  using RiemannSolverTerm = exahype2::dg::ader::unittests::RiemannSolverTerm;
  using RuntimeParameters = exahype2::dg::ader::unittests::RuntimeParameters;
  using CellLayout        = Setup::CellLayout;

  template <typename Solver>
  using Predictor = exahype2::dg::ader::LinearPredictor<Solver, double>;

  TARGET_DECLARE
  constexpr int NodesPerAxis              = CellLayout::NodesPerAxis;
  constexpr int NumberOfUnknowns          = CellLayout::NumberOfUnknowns;
  constexpr int NumberOfData              = CellLayout::NumberOfData;
  constexpr int NumberOfPointSources      = 2;
  constexpr int NumberOfSelectableSources = 3;
  constexpr int StateStride               = CellLayout::PaddedNumberOfData;
  constexpr int PaddedNumberOfUnknowns    = CellLayout::PaddedNumberOfUnknowns;
  constexpr int FluxValuesPerAxis         = CellLayout::NodesPerCell * PaddedNumberOfUnknowns;
  constexpr int StateValuesPerCell        = CellLayout::NodesPerCell * NumberOfData;

  constexpr double TimeStamp    = 0.5;
  constexpr double TimeStepSize = 0.25;
  constexpr double Slope        = 3.0;
  constexpr double MarkerValue  = 7.0;
  constexpr double SourceRate   = 3.0;

  constexpr double ProfileSlope         = 0.5;
  constexpr double LinearFluxSpeed      = 0.5;
  constexpr double LinearProductSpeed   = 0.25;
  constexpr double LinearTransportSpeed = LinearFluxSpeed + LinearProductSpeed;
  constexpr double LinearSourceRate     = 0.75;

  constexpr double DomainSize   = peano4::power(peano4::SubdivisionFactor, 3);
  constexpr double DomainOffset = -DomainSize / peano4::SubdivisionFactor;

  static_assert(NodesPerAxis > 2, "Expected a last Taylor coefficient of order two or higher");

  struct FluxTerm {
    static INLINE_METHOD GPU_CALLABLE_METHOD void flux(
      const double* NOALIAS const                                   state,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellSize,
      [[maybe_unused]] const double                                 timeStamp,
      [[maybe_unused]] const double                                 timeStepSize,
      const int                                                     normal,
      double* NOALIAS const                                         fluxValues,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
        fluxValues[unknown] = (1.0 + normal) * state[unknown];
      }
    }
  };

  /**
   * Evaluates the same flux in every Taylor step, because the predictor leaves the auxiliary variables unchanged.
   */
  struct AuxiliaryFluxTerm {
    static INLINE_METHOD GPU_CALLABLE_METHOD void flux(
      const double* NOALIAS const                                   state,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellSize,
      [[maybe_unused]] const double                                 timeStamp,
      [[maybe_unused]] const double                                 timeStepSize,
      const int                                                     normal,
      double* NOALIAS const                                         fluxValues,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
        fluxValues[unknown] = (1.0 + normal) * state[NumberOfUnknowns];
      }
    }
  };

  struct ProductTerm {
    static INLINE_METHOD GPU_CALLABLE_METHOD void nonconservativeProduct(
      [[maybe_unused]] const double* NOALIAS const                  state,
      const double* NOALIAS const                                   stateGradient,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellSize,
      [[maybe_unused]] const double                                 timeStamp,
      [[maybe_unused]] const double                                 timeStepSize,
      const int                                                     normal,
      double* NOALIAS const                                         productValues,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
        productValues[unknown] += (1.0 + normal) * stateGradient[unknown];
      }
    }
  };

  struct MaterialTerm {
    static INLINE_METHOD GPU_CALLABLE_METHOD void multiplyMaterialParameterMatrix(
      [[maybe_unused]] const double* NOALIAS const                  state,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellSize,
      [[maybe_unused]] const double                                 timeStamp,
      [[maybe_unused]] const double                                 timeStepSize,
      const int                                                     normal,
      double* NOALIAS const                                         values,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
        values[unknown] *= 2.0 + normal;
      }
    }
  };

  struct SourceTerm {
    static INLINE_METHOD GPU_CALLABLE_METHOD void sourceTerm(
      const double* NOALIAS const                                   state,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
      [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellSize,
      [[maybe_unused]] const double                                 timeStamp,
      [[maybe_unused]] const double                                 timeStepSize,
      double* NOALIAS const                                         sourceValues,
      [[maybe_unused]] const RuntimeParameters&                     parameters
    ) {
      for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
        sourceValues[unknown] += SourceRate * state[unknown];
      }
    }
  };

  INLINE_METHOD GPU_CALLABLE_METHOD double getPointSourceForce(
    const int    unknown,
    const int    pointSource,
    const double nodeTimeStamp,
    const double stateValue
  ) {
    return 1.0 + unknown + pointSource + nodeTimeStamp + stateValue;
  }

  struct PointSourceTerm {
    static INLINE_METHOD GPU_CALLABLE_METHOD void pointSource(
      const double* NOALIAS const                  state,
      [[maybe_unused]] const double* NOALIAS const nodePosition,
      const double                                 timeStamp,
      [[maybe_unused]] const double                timeStepSize,
      double* NOALIAS const                        forceVector,
      const int                                    pointSource,
      [[maybe_unused]] const RuntimeParameters&    parameters
    ) {
      for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
        forceVector[unknown] = getPointSourceForce(unknown, pointSource, timeStamp, state[unknown]);
      }
    }
  };

  struct InertSolver final : StubLayout {};
  struct SourceSolver final : StubLayout, SourceTerm {};
  struct FluxSolver final : StubLayout, FluxTerm {};
  struct FluxMaterialSolver final : StubLayout, FluxTerm, MaterialTerm {};
  struct ProductSolver final : StubLayout, ProductTerm, RiemannSolverTerm {};
  struct AuxiliaryFluxSolver final : StubLayout, AuxiliaryFluxTerm {};
  struct AuxiliaryFluxSourceSolver final : StubLayout, AuxiliaryFluxTerm, SourceTerm {};
  struct MarkerSolver final : StubLayout, FluxTerm, ProductTerm, MaterialTerm, SourceTerm {};
  struct PointSourceSolver final : StubLayout, PointSourceTerm {};
  struct AuxiliaryFluxPointSourceSolver final : StubLayout, AuxiliaryFluxTerm, PointSourceTerm {};
  struct FullSolver final : StubLayout, FluxTerm, ProductTerm, MaterialTerm, SourceTerm, PointSourceTerm {};

  struct ProfileSolver final : StubLayout, RiemannSolverTerm {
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

  struct PeriodicPointSourceSolver final : StubLayout, PointSourceTerm {
    static constexpr bool PeriodicBoundaries[DIMENSIONS]{true};
  };
  TARGET_DECLARE_END

  using InertScratch                    = Predictor<InertSolver>::Scratch;
  using SourceScratch                   = Predictor<SourceSolver>::Scratch;
  using FluxScratch                     = Predictor<FluxSolver>::Scratch;
  using FluxMaterialScratch             = Predictor<FluxMaterialSolver>::Scratch;
  using ProductScratch                  = Predictor<ProductSolver>::Scratch;
  using AuxiliaryFluxScratch            = Predictor<AuxiliaryFluxSolver>::Scratch;
  using AuxiliaryFluxSourceScratch      = Predictor<AuxiliaryFluxSourceSolver>::Scratch;
  using MarkerScratch                   = Predictor<MarkerSolver>::Scratch;
  using PointSourceScratch              = Predictor<PointSourceSolver>::Scratch;
  using AuxiliaryFluxPointSourceScratch = Predictor<AuxiliaryFluxPointSourceSolver>::Scratch;
  using FullScratch                     = Predictor<FullSolver>::Scratch;
  using ProfileScratch                  = Predictor<ProfileSolver>::Scratch;
  using StubScratch                     = Predictor<exahype2::dg::ader::unittests::StubSolver>::Scratch;

  static_assert(FullScratch::StateSize == StateStride * CellLayout::NodesPerCell);
  static_assert(FullScratch::TimeAveragedStateSize == StateStride * CellLayout::NodesPerCell);
  static_assert(FullScratch::FluxSize == DIMENSIONS * FluxValuesPerAxis);
  static_assert(FullScratch::PointSourceSize == NodesPerAxis * CellLayout::NodesPerCell * PaddedNumberOfUnknowns);

  static_assert(FullScratch::StateOffset == 0);
  static_assert(FullScratch::TimeAveragedStateOffset == FullScratch::StateOffset + FullScratch::StateSize);
  static_assert(FullScratch::FluxOffset == FullScratch::TimeAveragedStateOffset + FullScratch::TimeAveragedStateSize);
  static_assert(FullScratch::PointSourceOffset == FullScratch::FluxOffset + FullScratch::FluxSize);
  static_assert(FullScratch::Size == FullScratch::PointSourceOffset + FullScratch::PointSourceSize);

  static_assert(Predictor<FullSolver>::EvaluateFlux);
  static_assert(Predictor<FullSolver>::EvaluateNonconservativeProduct);
  static_assert(Predictor<FullSolver>::EvaluateSource);
  static_assert(Predictor<FullSolver>::EvaluateMaterialParameters);
  static_assert(Predictor<FullSolver>::EvaluatePointSources);
  static_assert(Predictor<FullSolver>::AccumulatesFlux);
  static_assert(Predictor<FullSolver>::AccumulatesSource);

  static_assert(not Predictor<InertSolver>::EvaluateFlux);
  static_assert(not Predictor<InertSolver>::AccumulatesFlux);
  static_assert(not Predictor<InertSolver>::AccumulatesSource);
  static_assert(InertScratch::PointSourceSize == 0);
  static_assert(InertScratch::Size < FullScratch::Size);
  static_assert(InertScratch::Size == InertScratch::PointSourceOffset);

  constexpr tarch::la::Vector<DIMENSIONS, double> CellCentre(1.0);
  constexpr tarch::la::Vector<DIMENSIONS, double> UnitCellCentre(0.5);
  constexpr tarch::la::Vector<DIMENSIONS, double> UnitCellSize(1.0);

  tarch::la::Vector<DIMENSIONS, double> getCellSize() {
    tarch::la::Vector<DIMENSIONS, double> cellSize;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      cellSize(axis) = 0.5 + 0.25 * axis;
    }
    return cellSize;
  }

  tarch::la::Vector<DIMENSIONS, double> getInverseCellSize() {
    tarch::la::Vector<DIMENSIONS, double> inverseCellSize;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      inverseCellSize(axis) = 1.0 / (0.5 + 0.25 * axis);
    }
    return inverseCellSize;
  }

  double getCellVolume() {
    const auto cellSize   = getCellSize();
    double     cellVolume = 1.0;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      cellVolume *= cellSize(axis);
    }
    return cellVolume;
  }

  double getVaryingStateEntry(const int cellNode, const int value) { return 1.0 + 0.125 * (cellNode + value); }

  void fillVaryingCellState(double (&cellState)[StateValuesPerCell]) {
    for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
      for (int value = 0; value < NumberOfData; value++) {
        cellState[cellNode * NumberOfData + value] = getVaryingStateEntry(cellNode, value);
      }
    }
  }

  double getPaddedEntry(const double (&cellState)[StateValuesPerCell], const int cellNode, const int lane) {
    return (lane < NumberOfData) ? cellState[cellNode * NumberOfData + lane] : 0.0;
  }

  /**
   * Sums the distances of a node from the lower corner of the cell over the axes, so the derivative along every axis is
   * one.
   */
  double getCoordinateSum(const Tables& tables, const int cellNode) {
    const auto nodeIndex     = peano4::dDelinearised(cellNode, NodesPerAxis);
    const auto cellSize      = getCellSize();
    double     coordinateSum = 0.0;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      coordinateSum += cellSize(axis) * tables.quadraturePoints[nodeIndex(axis)];
    }
    return coordinateSum;
  }

  void fillCellStateWithCoordinateSum(const Tables& tables, double (&cellState)[StateValuesPerCell]) {
    fillVaryingCellState(cellState);
    for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
      cellState[cellNode * NumberOfData + NumberOfUnknowns] = getCoordinateSum(tables, cellNode);
    }
  }

  void fillCellStateLinearAlongAxis(
    const Tables& tables,
    double (&cellState)[StateValuesPerCell],
    const int markedAxis
  ) {
    for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
      const double reference = tables.quadraturePoints[peano4::dDelinearised(cellNode, NodesPerAxis)(markedAxis)];
      for (int value = 0; value < NumberOfData; value++) {
        cellState[cellNode * NumberOfData + value] = 1.0 + value + Slope * reference;
      }
    }
  }

  double getReferenceCoordinate(const int pointSource, const int axis) {
    return (pointSource == 0) ? 0.2 + 0.1 * axis : 0.7 - 0.15 * axis;
  }

  double getNodeTimeStamp(const Tables& tables, const int timeNode) {
    return TimeStamp + TimeStepSize * tables.quadraturePoints[timeNode];
  }

  struct PointSourceTable final {
    double locations[NumberOfSelectableSources][DIMENSIONS]{};

    void place(const int pointSource, const tarch::la::Vector<DIMENSIONS, double>& location) {
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        locations[pointSource][axis] = location(axis);
      }
    }

    void placeInsideCell() {
      const auto cellSize = getCellSize();
      for (int pointSource = 0; pointSource < NumberOfPointSources; pointSource++) {
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          locations[pointSource][axis] =
            CellCentre(axis) + cellSize(axis) * (getReferenceCoordinate(pointSource, axis) - 0.5);
        }
      }
    }

    [[nodiscard]] const double* getData() const { return &locations[0][0]; }
  };

  struct Selection final {
    int    numberOfPointSources{0};
    int    indices[NumberOfSelectableSources]{-1, -1, -1};
    double fractions[NumberOfSelectableSources]{-1.0, -1.0, -1.0};
  };

  template <typename Solver = StubLayout>
  Selection select(
    const PointSourceTable&                      table,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    const tarch::la::Vector<DIMENSIONS, double>& domainOffset = tarch::la::Vector<DIMENSIONS, double>(DomainOffset),
    const tarch::la::Vector<DIMENSIONS, double>& domainSize   = tarch::la::Vector<DIMENSIONS, double>(DomainSize)
  ) {
    Selection selection;
    selection.numberOfPointSources = Predictor<Solver>::selectPointSources(
      selection.indices,
      selection.fractions,
      table.getData(),
      cellCentre,
      cellSize,
      domainOffset,
      domainSize
    );
    return selection;
  }

  int selectInUnitCell(const PointSourceTable& table, int (&pointSourceIndices)[NumberOfSelectableSources]) {
    const Selection selection = select(table, UnitCellCentre, UnitCellSize);
    for (int entry = 0; entry < NumberOfSelectableSources; entry++) {
      pointSourceIndices[entry] = selection.indices[entry];
    }
    return selection.numberOfPointSources;
  }

  double getFractionInCellOfUnitSize(
    const tarch::la::Vector<DIMENSIONS, double>& location,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre
  ) {
    PointSourceTable table;
    table.place(0, location);
    table.place(1, tarch::la::Vector<DIMENSIONS, double>(100.0));
    table.place(2, tarch::la::Vector<DIMENSIONS, double>(100.0));
    const Selection selection = select(table, cellCentre, UnitCellSize);
    return selection.numberOfPointSources == 1 ? selection.fractions[0] : 0.0;
  }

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

  double getBaseValue(const int value) { return 1.0 + 0.25 * value; }

  double getLinearCellStateEntry(const Tables& tables, const int cellNode, const int value, const double cellSize) {
    return getBaseValue(value)
      + ProfileSlope * cellSize * tables.quadraturePoints[peano4::dDelinearised(cellNode, NodesPerAxis)(0)];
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
      coefficients.slope[0][unknown]  = ProfileSlope;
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

  double getLastTaylorCoefficient(const double cellValue, const double sourceRate, const double increment) {
    double coefficient = cellValue;
    for (int order = 1; order < NodesPerAxis; order++) {
      coefficient = sourceRate * coefficient + increment;
    }
    return coefficient;
  }

  double getTimeAverageOfTaylorSeries(const double zerothCoefficient, const double sourceRate, const double increment) {
    double coefficient = zerothCoefficient;
    double factor      = 1.0;
    double average     = 0.0;
    for (int order = 0; order < NodesPerAxis; order++) {
      average += factor * coefficient;
      coefficient = sourceRate * coefficient + increment;
      factor *= TimeStepSize / (order + 2);
    }
    return average;
  }

  template <typename Solver>
  void predict(
    const Tables&       tables,
    const double* const cellState,
    FaceBuffers&        faces,
    double* const       scratch,
    const int* const    pointSourceIndices   = nullptr,
    const int           numberOfPointSources = 0,
    const double* const pointSourceLocations = nullptr,
    const double        pointSourceFraction  = 1.0
  ) {
    const double pointSourceFractions[NumberOfSelectableSources] = {
      pointSourceFraction,
      pointSourceFraction,
      pointSourceFraction
    };
    Predictor<Solver>::predict(
      faces.stateHalves,
      faces.fluxHalves,
      cellState,
      scratch,
      pointSourceIndices,
      pointSourceFractions,
      numberOfPointSources,
      pointSourceLocations,
      tables.getView(),
      CellCentre,
      getCellSize(),
      TimeStamp,
      TimeStepSize,
      RuntimeParameters{}
    );
  }

  template <typename Solver>
  std::vector<double> getTermsOf(const Tables& tables, const double* const timeAveragedState) {
    const auto          cellSize        = getCellSize();
    const auto          inverseCellSize = getInverseCellSize();
    std::vector<double> terms(DIMENSIONS * FluxValuesPerAxis, 0.0);
    if constexpr (Predictor<Solver>::EvaluateFlux) {
      for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          Solver::flux(
            timeAveragedState + cellNode * StateStride,
            CellCentre,
            cellSize,
            TimeStamp,
            TimeStepSize,
            axis,
            terms.data() + axis * FluxValuesPerAxis + cellNode * PaddedNumberOfUnknowns,
            RuntimeParameters{}
          );
        }
      }
      exahype2::dg::differentiateFluxInPlace<Solver>(terms.data(), tables.derivativeOperator.data(), inverseCellSize);
    }
    if constexpr (Predictor<Solver>::EvaluateNonconservativeProduct) {
      std::vector<double> gradient(DIMENSIONS * FluxValuesPerAxis, 0.0);
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          for (int lane = 0; lane < PaddedNumberOfUnknowns; lane++) {
            gradient[axis * FluxValuesPerAxis + cellNode * PaddedNumberOfUnknowns + lane] =
              timeAveragedState[cellNode * StateStride + lane];
          }
        }
      }
      exahype2::dg::differentiateFluxInPlace<Solver>(
        gradient.data(),
        tables.derivativeOperator.data(),
        inverseCellSize
      );
      for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          double productValues[PaddedNumberOfUnknowns] = {};
          Solver::nonconservativeProduct(
            timeAveragedState + cellNode * StateStride,
            gradient.data() + axis * FluxValuesPerAxis + cellNode * PaddedNumberOfUnknowns,
            CellCentre,
            cellSize,
            TimeStamp,
            TimeStepSize,
            axis,
            productValues,
            RuntimeParameters{}
          );
          for (int lane = 0; lane < PaddedNumberOfUnknowns; lane++) {
            terms[axis * FluxValuesPerAxis + cellNode * PaddedNumberOfUnknowns + lane] += productValues[lane];
          }
        }
      }
    }
    if constexpr (Predictor<Solver>::EvaluateMaterialParameters) {
      for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          Solver::multiplyMaterialParameterMatrix(
            timeAveragedState + cellNode * StateStride,
            CellCentre,
            cellSize,
            TimeStamp,
            TimeStepSize,
            axis,
            terms.data() + axis * FluxValuesPerAxis + cellNode * PaddedNumberOfUnknowns,
            RuntimeParameters{}
          );
        }
      }
    }
    return terms;
  }

  int getSampleIndex(const int timeNode, const int cellNode, const int lane) {
    return (timeNode * CellLayout::NodesPerCell + cellNode) * PaddedNumberOfUnknowns + lane;
  }

  /**
   * Returns the basis value of a node at the point source for a prediction of one point source on a cell state of
   * zeros, because it divides the sample by the force of exactly this prediction.
   */
  double getBasisValueOfSample(const Tables& tables, const std::vector<double>& scratch, const int cellNode) {
    const double sample = scratch[PointSourceScratch::PointSourceOffset + getSampleIndex(0, cellNode, 0)];
    const double force  = getPointSourceForce(0, 0, getNodeTimeStamp(tables, 0), 0.0);
    return sample * getCellVolume() / (tables.inverseCellQuadratureWeights[cellNode] * force);
  }

  double getSampleOf(
    const Tables& tables,
    const double (&cellState)[StateValuesPerCell],
    const int (&pointSourceIndices)[NumberOfPointSources],
    const double nodeTimeStamp,
    const int    cellNode,
    const int    lane
  ) {
    const auto nodeIndex = peano4::dDelinearised(cellNode, NodesPerAxis);
    double     sample    = 0.0;
    if (lane < NumberOfUnknowns) {
      for (int entry = 0; entry < NumberOfPointSources; entry++) {
        const int pointSource = pointSourceIndices[entry];
        double    spread      = 1.0;
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          spread *= exahype2::dg::getLagrangeBasisFunction<NodesPerAxis>(
            tables.quadraturePoints.data(),
            nodeIndex(axis),
            getReferenceCoordinate(pointSource, axis) - 0.5
          );
        }
        const double stateValue = cellState[cellNode * NumberOfData + lane];
        sample += spread * tables.inverseCellQuadratureWeights[cellNode] / getCellVolume()
          * getPointSourceForce(lane, pointSource, nodeTimeStamp, stateValue);
      }
    }
    return sample;
  }

  double getSampleDerivativeOf(
    const Tables& tables,
    const double (&cellState)[StateValuesPerCell],
    const int (&pointSourceIndices)[NumberOfPointSources],
    const int order,
    const int cellNode,
    const int lane
  ) {
    const double start = getSampleOf(tables, cellState, pointSourceIndices, TimeStamp, cellNode, lane);
    if (order == 0) {
      return start;
    }
    if (order == 1) {
      // Takes the difference over one time unit, because the forces are linear in time.
      return getSampleOf(tables, cellState, pointSourceIndices, TimeStamp + 1.0, cellNode, lane) - start;
    }
    return 0.0;
  }

  std::vector<double> getPointSourceLocations(const exahype2::dg::unittests::CellChain& geometry) {
    constexpr int SourceZeroCell = 1;
    constexpr int SourceOneCell  = 4;
    constexpr int ZeroOffset     = SourceZeroCell * DIMENSIONS;
    constexpr int OneOffset      = SourceOneCell * DIMENSIONS;

    std::vector<double> locations(Setup::NumberOfCoordinates);
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      locations[axis]              = geometry.cellCentres[ZeroOffset + axis];
      locations[DIMENSIONS + axis] = geometry.cellCentres[OneOffset + axis];
    }
    locations[DIMENSIONS] += 0.5 * geometry.cellSizes[OneOffset];
    return locations;
  }

  TARGET_DECLARE
  INLINE_METHOD GPU_CALLABLE_METHOD void collectFacePointers(
    const int     cell,
    double* const faceStates,
    double* const faceFluxes,
    double* (&stateHalves)[peano4::FacesPerCell],
    double* (&fluxHalves)[peano4::FacesPerCell]
  ) {
    for (int faceNumber = 0; faceNumber < peano4::FacesPerCell; faceNumber++) {
      const int slot          = cell * peano4::FacesPerCell + faceNumber;
      const int stateOffset   = slot * Setup::StateValuesPerHalfFace;
      const int fluxOffset    = slot * Setup::FluxValuesPerHalfFace;
      stateHalves[faceNumber] = faceStates + stateOffset;
      fluxHalves[faceNumber]  = faceFluxes + fluxOffset;
    }
  }

  struct SelectPointSourcesOfCell final {
    const double* locations{nullptr};
    const double* cellCentres{nullptr};
    const double* cellSizes{nullptr};
    int*          indices{nullptr};
    double*       fractions{nullptr};
    int*          numberOfPointSourcesOfCell{nullptr};
    double        domainOffset{DomainOffset};
    double        domainSize{DomainSize};

    INLINE_METHOD GPU_CALLABLE_METHOD void operator()(const int cell) const {
      const int coordinateOffset = cell * DIMENSIONS;
      const int indexOffset      = cell * Setup::NumberOfPointSources;
      int       pointSourceIndices[Setup::NumberOfPointSources];
      double    pointSourceFractions[Setup::NumberOfPointSources];
      for (int entry = 0; entry < Setup::NumberOfPointSources; entry++) {
        pointSourceIndices[entry]   = -1;
        pointSourceFractions[entry] = 0.0;
      }
      numberOfPointSourcesOfCell[cell] = Predictor<exahype2::dg::ader::unittests::StubSolver>::selectPointSources(
        pointSourceIndices,
        pointSourceFractions,
        locations,
        tarch::la::Vector<DIMENSIONS, double>(cellCentres + coordinateOffset),
        tarch::la::Vector<DIMENSIONS, double>(cellSizes + coordinateOffset),
        tarch::la::Vector<DIMENSIONS, double>(domainOffset),
        tarch::la::Vector<DIMENSIONS, double>(domainSize)
      );
      for (int entry = 0; entry < Setup::NumberOfPointSources; entry++) {
        indices[indexOffset + entry]   = pointSourceIndices[entry];
        fractions[indexOffset + entry] = pointSourceFractions[entry];
      }
    }
  };

  template <typename StoragePrecision>
  struct LinearPredictorOfCell final {
    exahype2::dg::BasisTables<double> tables{};
    const double*                     locations{nullptr};
    StoragePrecision*                 cellStates{nullptr};
    double*                           faceStates{nullptr};
    double*                           faceFluxes{nullptr};
    double*                           scratch{nullptr};
    const double*                     cellCentres{nullptr};
    const double*                     cellSizes{nullptr};
    int                               threadsPerCell{1};
    double                            domainOffset{DomainOffset};
    double                            domainSize{DomainSize};

    INLINE_METHOD GPU_CALLABLE_METHOD void operator()(
      const int                            team,
      const tarch::accelerator::TeamHandle handle
    ) const {
      exahype2::dg::ader::TeamWorkers workers = exahype2::dg::ader::getWorkers(handle, threadsPerCell);
      const int                       cell    = team * workers.groupsPerTeam + workers.group;
      workers.hasCell                         = workers.hasCell and cell < Setup::NumberOfCells;
      const int pointed                       = workers.hasCell ? cell : 0;
      double*   stateHalves[peano4::FacesPerCell];
      double*   fluxHalves[peano4::FacesPerCell];
      collectFacePointers(pointed, faceStates, faceFluxes, stateHalves, fluxHalves);
      const int                                   coordinateOffset = pointed * DIMENSIONS;
      const tarch::la::Vector<DIMENSIONS, double> cellCentre(cellCentres + coordinateOffset);
      const tarch::la::Vector<DIMENSIONS, double> cellSize(cellSizes + coordinateOffset);
      const int                                   stateOffset   = pointed * Setup::StateValuesPerCell;
      const int                                   scratchOffset = pointed * StubScratch::Size;
      int                                         pointSourceIndices[Setup::NumberOfPointSources];
      double                                      pointSourceFractions[Setup::NumberOfPointSources];
      const int numberOfPointSources = Predictor<exahype2::dg::ader::unittests::StubSolver>::selectPointSources(
        pointSourceIndices,
        pointSourceFractions,
        locations,
        cellCentre,
        cellSize,
        tarch::la::Vector<DIMENSIONS, double>(domainOffset),
        tarch::la::Vector<DIMENSIONS, double>(domainSize)
      );
      // Calls the predictor also without a cell, because the other threads of the team wait at its barriers.
      Predictor<exahype2::dg::ader::unittests::StubSolver>::predict(
        stateHalves,
        fluxHalves,
        cellStates + stateOffset,
        scratch + scratchOffset,
        pointSourceIndices,
        pointSourceFractions,
        numberOfPointSources,
        locations,
        tables,
        cellCentre,
        cellSize,
        Setup::TimeStamp,
        Setup::TimeStepSize,
        RuntimeParameters{},
        workers
      );
    }
  };
  TARGET_DECLARE_END

  void selectPointSourcesOfEveryCell(
    const exahype2::dg::unittests::CellChain& geometry,
    const std::vector<double>&                locations,
    std::vector<int>&                         indices,
    std::vector<double>&                      fractions,
    std::vector<int>&                         numberOfPointSourcesOfCell
  ) {
    const exahype2::dg::unittests::DeviceBuffer<double> deviceLocations(locations);
    const exahype2::dg::unittests::DeviceBuffer<double> deviceCellCentres(geometry.cellCentres);
    const exahype2::dg::unittests::DeviceBuffer<double> deviceCellSizes(geometry.cellSizes);
    const exahype2::dg::unittests::DeviceBuffer<int>    deviceIndices(indices);
    const exahype2::dg::unittests::DeviceBuffer<double> deviceFractions(fractions);
    const exahype2::dg::unittests::DeviceBuffer<int>    numberOfPointSourcesOnDevice(numberOfPointSourcesOfCell);

    tarch::accelerator::parallelFor(
      tarch::accelerator::Range(Setup::NumberOfCells),
      SelectPointSourcesOfCell{
        deviceLocations.getData(),
        deviceCellCentres.getData(),
        deviceCellSizes.getData(),
        deviceIndices.getData(),
        deviceFractions.getData(),
        numberOfPointSourcesOnDevice.getData()
      }
    );

    deviceIndices.copyBack(indices);
    deviceFractions.copyBack(fractions);
    numberOfPointSourcesOnDevice.copyBack(numberOfPointSourcesOfCell);
  }

  template <typename StoragePrecision>
  void predictOnDevice(
    const Tables&                             tables,
    const exahype2::dg::unittests::CellChain& geometry,
    const std::vector<double>&                locations,
    std::vector<StoragePrecision>&            cellStates,
    std::vector<double>&                      faceStates,
    std::vector<double>&                      faceFluxes
  ) {
    const exahype2::dg::unittests::DeviceBasisTables deviceTables(tables);
    const std::vector<double> scratch(static_cast<std::size_t>(Setup::NumberOfCells) * StubScratch::Size, 0.0);

    const exahype2::dg::unittests::DeviceBuffer<double>           deviceLocations(locations);
    const exahype2::dg::unittests::DeviceBuffer<StoragePrecision> deviceCellStates(cellStates);
    const exahype2::dg::unittests::DeviceBuffer<double>           deviceFaceStates(faceStates);
    const exahype2::dg::unittests::DeviceBuffer<double>           deviceFaceFluxes(faceFluxes);
    const exahype2::dg::unittests::DeviceBuffer<double>           deviceScratch(scratch);
    const exahype2::dg::unittests::DeviceBuffer<double>           deviceCellCentres(geometry.cellCentres);
    const exahype2::dg::unittests::DeviceBuffer<double>           deviceCellSizes(geometry.cellSizes);

    const int threadsPerTeam = tarch::accelerator::getThreadsPerTeam(CellLayout::NodesPerCell);
    const int threadsPerCell = std::min(CellLayout::NodesPerCell, threadsPerTeam);
    const int cellsPerTeam   = threadsPerTeam / threadsPerCell;
    tarch::accelerator::parallelFor(
      tarch::accelerator::TeamRange((Setup::NumberOfCells + cellsPerTeam - 1) / cellsPerTeam, threadsPerTeam, 0),
      LinearPredictorOfCell<StoragePrecision>{
        deviceTables.getView(),
        deviceLocations.getData(),
        deviceCellStates.getData(),
        deviceFaceStates.getData(),
        deviceFaceFluxes.getData(),
        deviceScratch.getData(),
        deviceCellCentres.getData(),
        deviceCellSizes.getData(),
        threadsPerCell
      }
    );

    deviceCellStates.copyBack(cellStates);
    deviceFaceStates.copyBack(faceStates);
    deviceFaceFluxes.copyBack(faceFluxes);
  }

  void predictOnHost(
    const Tables&                             tables,
    const exahype2::dg::unittests::CellChain& geometry,
    const std::vector<double>&                locations,
    std::vector<double>&                      cellStates,
    std::vector<double>&                      faceStates,
    std::vector<double>&                      faceFluxes
  ) {
    std::vector<double> scratch(static_cast<std::size_t>(Setup::NumberOfCells) * StubScratch::Size, 0.0);
    const exahype2::dg::BasisTables<double> hostTables = tables.getView();
    for (int cell = 0; cell < Setup::NumberOfCells; cell++) {
      double* stateHalves[peano4::FacesPerCell];
      double* fluxHalves[peano4::FacesPerCell];
      collectFacePointers(cell, faceStates.data(), faceFluxes.data(), stateHalves, fluxHalves);
      const int                                   coordinateOffset = cell * DIMENSIONS;
      const tarch::la::Vector<DIMENSIONS, double> cellCentre(geometry.cellCentres.data() + coordinateOffset);
      const tarch::la::Vector<DIMENSIONS, double> cellSize(geometry.cellSizes.data() + coordinateOffset);
      const int                                   stateOffset   = cell * Setup::StateValuesPerCell;
      const int                                   scratchOffset = cell * StubScratch::Size;
      int                                         pointSourceIndices[Setup::NumberOfPointSources];
      double                                      pointSourceFractions[Setup::NumberOfPointSources];
      const int numberOfPointSources = Predictor<exahype2::dg::ader::unittests::StubSolver>::selectPointSources(
        pointSourceIndices,
        pointSourceFractions,
        locations.data(),
        cellCentre,
        cellSize,
        tarch::la::Vector<DIMENSIONS, double>(DomainOffset),
        tarch::la::Vector<DIMENSIONS, double>(DomainSize)
      );
      Predictor<exahype2::dg::ader::unittests::StubSolver>::predict(
        stateHalves,
        fluxHalves,
        cellStates.data() + stateOffset,
        scratch.data() + scratchOffset,
        pointSourceIndices,
        pointSourceFractions,
        numberOfPointSources,
        locations.data(),
        hostTables,
        cellCentre,
        cellSize,
        Setup::TimeStamp,
        Setup::TimeStepSize,
        RuntimeParameters{}
      );
    }
  }
} // namespace

UNIT_TEST("A system without terms starts the time average from the cell state and clears the flux of every step") {
  GIVEN("Basis tables, a varying cell state and a scratch block filled with a marker value") {
    const Tables tables;
    double       cellState[StateValuesPerCell];
    for (int entry = 0; entry < StateValuesPerCell; entry++) {
      cellState[entry] = 1.0 + 0.125 * entry;
    }
    std::vector<double> scratch(InertScratch::Size, MarkerValue);

    WHEN("The predictor of a system without terms runs") {
      FaceBuffers faces;
      predict<InertSolver>(tables, cellState, faces, scratch.data());
      const double* const timeAveragedState = scratch.data() + InertScratch::TimeAveragedStateOffset;
      const double* const flux              = scratch.data() + InertScratch::FluxOffset;

      THEN("The time-averaged state stores the cell state and a zero in every padding lane") {
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          for (int value = 0; value < NumberOfData; value++) {
            VALIDATE_NUMERICAL_EQUALS(
              timeAveragedState[cellNode * StateStride + value],
              cellState[cellNode * NumberOfData + value],
              cellNode,
              value
            );
          }
          for (int value = NumberOfData; value < StateStride; value++) {
            VALIDATE_NUMERICAL_EQUALS(timeAveragedState[cellNode * StateStride + value], 0.0, cellNode, value);
          }
        }
      }

      THEN("Every entry of the flux equals zero") {
        for (int entry = 0; entry < DIMENSIONS * FluxValuesPerAxis; entry++) {
          VALIDATE_NUMERICAL_EQUALS(flux[entry], 0.0, entry);
        }
      }
    }
  }
}

UNIT_TEST("After the prediction the flux stores the terms of the time-averaged state") {
  GIVEN("Basis tables and a varying cell state") {
    const Tables tables;
    double       cellState[StateValuesPerCell];
    for (int entry = 0; entry < StateValuesPerCell; entry++) {
      cellState[entry] = 1.0 + 0.125 * entry;
    }

    WHEN("The predictor of a flux, a product, a material parameter matrix and a source runs") {
      FaceBuffers         faces;
      std::vector<double> scratch(MarkerScratch::Size, 0.0);
      predict<MarkerSolver>(tables, cellState, faces, scratch.data());
      const double* const timeAveragedState = scratch.data() + MarkerScratch::TimeAveragedStateOffset;
      const double* const flux              = scratch.data() + MarkerScratch::FluxOffset;

      THEN("Every entry of the flux equals the terms evaluated at the time-averaged state") {
        const std::vector<double> terms = getTermsOf<MarkerSolver>(tables, timeAveragedState);
        for (int entry = 0; entry < DIMENSIONS * FluxValuesPerAxis; entry++) {
          VALIDATE_NUMERICAL_EQUALS(flux[entry], terms[entry], entry);
        }
      }
    }
  }
}

UNIT_TEST("A linear source overwrites the unknowns of every Taylor coefficient and grows their time average") {
  GIVEN("Basis tables and a varying cell state") {
    const Tables tables;
    double       cellState[StateValuesPerCell];
    fillVaryingCellState(cellState);

    WHEN("The predictor of a source that triples the state runs") {
      FaceBuffers         faces;
      std::vector<double> scratch(SourceScratch::Size, 0.0);
      predict<SourceSolver>(tables, cellState, faces, scratch.data());
      const double* const lastCoefficient   = scratch.data() + SourceScratch::StateOffset;
      const double* const timeAveragedState = scratch.data() + SourceScratch::TimeAveragedStateOffset;

      THEN("Every Taylor step overwrites the unknowns alone with their source") {
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
            VALIDATE_NUMERICAL_EQUALS(
              lastCoefficient[cellNode * StateStride + unknown],
              getLastTaylorCoefficient(getVaryingStateEntry(cellNode, unknown), SourceRate, 0.0),
              cellNode,
              unknown
            );
          }
          for (int value = NumberOfUnknowns; value < StateStride; value++) {
            VALIDATE_NUMERICAL_EQUALS(
              lastCoefficient[cellNode * StateStride + value],
              getPaddedEntry(cellState, cellNode, value),
              cellNode,
              value
            );
          }
        }
      }

      THEN("The time average scales the unknowns alone by the Taylor series of the source") {
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
            VALIDATE_NUMERICAL_EQUALS(
              timeAveragedState[cellNode * StateStride + unknown],
              getTimeAverageOfTaylorSeries(getVaryingStateEntry(cellNode, unknown), SourceRate, 0.0),
              cellNode,
              unknown
            );
          }
          for (int value = NumberOfUnknowns; value < StateStride; value++) {
            VALIDATE_NUMERICAL_EQUALS(
              timeAveragedState[cellNode * StateStride + value],
              getPaddedEntry(cellState, cellNode, value),
              cellNode,
              value
            );
          }
        }
      }
    }
  }
}

UNIT_TEST("The next Taylor coefficient is the source minus the flux divergence or the negated divergence alone") {
  GIVEN("Basis tables and a cell state whose auxiliary variable sums the node coordinates") {
    const Tables tables;
    double       cellState[StateValuesPerCell];
    fillCellStateWithCoordinateSum(tables, cellState);

    WHEN("The predictors of a flux of the auxiliary variable with and without a source that triples the state run") {
      FaceBuffers         facesWithSource;
      std::vector<double> scratchWithSource(AuxiliaryFluxSourceScratch::Size, 0.0);
      predict<AuxiliaryFluxSourceSolver>(tables, cellState, facesWithSource, scratchWithSource.data());
      FaceBuffers         facesWithoutSource;
      std::vector<double> scratchWithoutSource(AuxiliaryFluxScratch::Size, 0.0);
      predict<AuxiliaryFluxSolver>(tables, cellState, facesWithoutSource, scratchWithoutSource.data());
      const double* const withSource    = scratchWithSource.data() + AuxiliaryFluxSourceScratch::StateOffset;
      const double* const withoutSource = scratchWithoutSource.data() + AuxiliaryFluxScratch::StateOffset;

      THEN("Every Taylor step applies the source to the unknowns alone and subtracts the flux divergence") {
        double fluxDivergence = 0.0;
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          fluxDivergence += 1.0 + axis;
        }
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
            const int    entry   = cellNode * StateStride + unknown;
            const double initial = cellState[cellNode * NumberOfData + unknown];
            VALIDATE_NUMERICAL_EQUALS(
              withSource[entry],
              getLastTaylorCoefficient(initial, SourceRate, -fluxDivergence),
              cellNode,
              unknown
            );
            VALIDATE_NUMERICAL_EQUALS(withoutSource[entry], -fluxDivergence, cellNode, unknown);
          }
          for (int value = NumberOfUnknowns; value < StateStride; value++) {
            const int    entry   = cellNode * StateStride + value;
            const double initial = getPaddedEntry(cellState, cellNode, value);
            VALIDATE_NUMERICAL_EQUALS(withSource[entry], initial, cellNode, value);
            VALIDATE_NUMERICAL_EQUALS(withoutSource[entry], initial, cellNode, value);
          }
        }
      }
    }
  }
}

UNIT_TEST("The flux of every node and axis reaches the block of that axis") {
  GIVEN("Basis tables and a varying cell state") {
    const Tables tables;
    double       cellState[StateValuesPerCell];
    fillVaryingCellState(cellState);

    WHEN("The predictor of a flux that scales the state by one plus the axis number runs") {
      FaceBuffers         faces;
      std::vector<double> scratch(FluxScratch::Size, 0.0);
      predict<FluxSolver>(tables, cellState, faces, scratch.data());
      const double* const timeAveragedState = scratch.data() + FluxScratch::TimeAveragedStateOffset;
      const double* const flux              = scratch.data() + FluxScratch::FluxOffset;

      THEN("Every node and axis stores its differentiated flux of the time-averaged state and zero padding lanes") {
        const std::vector<double> differentiatedFlux = getTermsOf<FluxSolver>(tables, timeAveragedState);
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
            const int base = axis * FluxValuesPerAxis + cellNode * PaddedNumberOfUnknowns;
            for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
              VALIDATE_NUMERICAL_EQUALS(
                flux[base + unknown],
                differentiatedFlux[base + unknown],
                axis,
                cellNode,
                unknown
              );
            }
            for (int unknown = NumberOfUnknowns; unknown < PaddedNumberOfUnknowns; unknown++) {
              VALIDATE_NUMERICAL_EQUALS(flux[base + unknown], 0.0, axis, cellNode, unknown);
            }
          }
        }
      }
    }
  }
}

UNIT_TEST("A constant state adds an exactly zero nonconservative product") {
  GIVEN("Basis tables and a cell state of four thirds in every entry") {
    const Tables tables;
    // Uses four thirds, because it rounds in binary and an inexact cancellation leaves a nonzero product.
    double cellState[StateValuesPerCell];
    for (int entry = 0; entry < StateValuesPerCell; entry++) {
      cellState[entry] = 4.0 / 3.0;
    }

    WHEN("The predictor of a product that scales the gradient by one plus the axis number runs") {
      FaceBuffers         faces;
      std::vector<double> scratch(ProductScratch::Size, 0.0);
      predict<ProductSolver>(tables, cellState, faces, scratch.data());
      const double* const flux = scratch.data() + ProductScratch::FluxOffset;

      THEN("Every entry of the flux equals zero bitwise") {
        for (int entry = 0; entry < DIMENSIONS * FluxValuesPerAxis; entry++) {
          VALIDATE_EQUALS(flux[entry], 0.0, entry);
        }
      }
    }
  }
}

UNIT_TEST("A state that is linear along one axis adds the product of its exact slope to the flux of that axis alone") {
  GIVEN("Basis tables and for every axis a cell state that is linear along that axis with the slope three") {
    const Tables tables;
    double       cellStateAlongAxis[DIMENSIONS][StateValuesPerCell];
    for (int markedAxis = 0; markedAxis < DIMENSIONS; markedAxis++) {
      fillCellStateLinearAlongAxis(tables, cellStateAlongAxis[markedAxis], markedAxis);
    }

    WHEN("The predictor of a product that scales the gradient by one plus the axis number runs on every state") {
      std::vector<std::vector<double>> scratchOfMarkedAxis(DIMENSIONS, std::vector<double>(ProductScratch::Size, 0.0));
      for (int markedAxis = 0; markedAxis < DIMENSIONS; markedAxis++) {
        FaceBuffers faces;
        predict<ProductSolver>(tables, cellStateAlongAxis[markedAxis], faces, scratchOfMarkedAxis[markedAxis].data());
      }

      THEN(
        "The axis of the slope stores one plus its number times the physical slope and every other entry stores zero"
      ) {
        const auto inverseCellSize = getInverseCellSize();
        for (int markedAxis = 0; markedAxis < DIMENSIONS; markedAxis++) {
          const double* const flux = scratchOfMarkedAxis[markedAxis].data() + ProductScratch::FluxOffset;
          for (int axis = 0; axis < DIMENSIONS; axis++) {
            const double expected = (axis == markedAxis) ? (1.0 + axis) * Slope * inverseCellSize(axis) : 0.0;
            for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
              const int base = axis * FluxValuesPerAxis + cellNode * PaddedNumberOfUnknowns;
              for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
                VALIDATE_NUMERICAL_EQUALS(flux[base + unknown], expected, markedAxis, axis, cellNode);
              }
              for (int unknown = NumberOfUnknowns; unknown < PaddedNumberOfUnknowns; unknown++) {
                VALIDATE_NUMERICAL_EQUALS(flux[base + unknown], 0.0, markedAxis, axis, cellNode);
              }
            }
          }
        }
      }
    }
  }
}

UNIT_TEST("The material parameter matrix multiplies the unknowns of every node and axis and leaves the padding lanes") {
  GIVEN("Basis tables and a varying cell state") {
    const Tables tables;
    double       cellState[StateValuesPerCell];
    fillVaryingCellState(cellState);

    WHEN("The predictor of a flux and of a material parameter matrix that scales it by two plus the axis number runs") {
      FaceBuffers         faces;
      std::vector<double> scratch(FluxMaterialScratch::Size, 0.0);
      predict<FluxMaterialSolver>(tables, cellState, faces, scratch.data());
      const double* const timeAveragedState = scratch.data() + FluxMaterialScratch::TimeAveragedStateOffset;
      const double* const flux              = scratch.data() + FluxMaterialScratch::FluxOffset;

      THEN("Every node and axis stores two plus the axis number times its differentiated flux and zero padding lanes") {
        const std::vector<double> differentiatedFlux = getTermsOf<FluxSolver>(tables, timeAveragedState);
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
            const int base = axis * FluxValuesPerAxis + cellNode * PaddedNumberOfUnknowns;
            for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
              VALIDATE_NUMERICAL_EQUALS(
                flux[base + unknown],
                (2.0 + axis) * differentiatedFlux[base + unknown],
                axis,
                cellNode,
                unknown
              );
            }
            for (int unknown = NumberOfUnknowns; unknown < PaddedNumberOfUnknowns; unknown++) {
              VALIDATE_NUMERICAL_EQUALS(
                flux[base + unknown],
                differentiatedFlux[base + unknown],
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

UNIT_TEST("A point source inside the cell increases the number of point sources by one and writes its table index") {
  GIVEN("The unit cell, a point source at its centre and two point sources far outside") {
    PointSourceTable table;
    table.place(0, UnitCellCentre);
    table.place(1, tarch::la::Vector<DIMENSIONS, double>(5.0));
    table.place(2, tarch::la::Vector<DIMENSIONS, double>(-5.0));

    WHEN("The unit cell selects its point sources") {
      int       pointSourceIndices[NumberOfSelectableSources] = {-1, -1, -1};
      const int numberOfPointSources                          = selectInUnitCell(table, pointSourceIndices);

      THEN("The number of point sources is one and the first index is the point source at the centre") {
        VALIDATE_EQUALS(numberOfPointSources, 1);
        VALIDATE_EQUALS(pointSourceIndices[0], 0);
        VALIDATE_EQUALS(pointSourceIndices[1], -1);
        VALIDATE_EQUALS(pointSourceIndices[2], -1);
      }
    }
  }
}

UNIT_TEST("A point source that leaves the cell along one axis keeps the number of point sources and every index") {
  GIVEN("A point source outside the unit cell along its last axis alone and two outside along every axis") {
    tarch::la::Vector<DIMENSIONS, double> beyondTheLastAxis(UnitCellCentre);
    beyondTheLastAxis(DIMENSIONS - 1) = 1.5;
    PointSourceTable table;
    table.place(0, beyondTheLastAxis);
    table.place(1, tarch::la::Vector<DIMENSIONS, double>(-0.5));
    table.place(2, tarch::la::Vector<DIMENSIONS, double>(5.0));

    WHEN("The unit cell selects its point sources") {
      int       pointSourceIndices[NumberOfSelectableSources] = {-1, -1, -1};
      const int numberOfPointSources                          = selectInUnitCell(table, pointSourceIndices);

      THEN("The number of point sources is zero and every index stays unset") {
        VALIDATE_EQUALS(numberOfPointSources, 0);
        for (int entry = 0; entry < NumberOfSelectableSources; entry++) {
          VALIDATE_EQUALS(pointSourceIndices[entry], -1, entry);
        }
      }
    }
  }
}

UNIT_TEST("The fractions of the cells around a point source on their faces add up to one") {
  GIVEN("Point sources on the faces of the unit cell along zero, one and up to all of its axes") {
    tarch::la::Vector<DIMENSIONS, double> locations[DIMENSIONS + 1];
    for (int axesOnFace = 0; axesOnFace <= DIMENSIONS; axesOnFace++) {
      locations[axesOnFace] = UnitCellCentre;
      for (int axis = 0; axis < axesOnFace; axis++) {
        locations[axesOnFace](axis) = 1.0;
      }
    }

    WHEN("The unit cell and the cells around it select each point source in turn") {
      double fractionOfUnitCell[DIMENSIONS + 1];
      double sumOfFractions[DIMENSIONS + 1]          = {};
      int    numberOfCellsWithSource[DIMENSIONS + 1] = {};
      for (int axesOnFace = 0; axesOnFace <= DIMENSIONS; axesOnFace++) {
        fractionOfUnitCell[axesOnFace] = getFractionInCellOfUnitSize(locations[axesOnFace], UnitCellCentre);
        peano4::dForEach(peano4::CellsPerAxisOfNeighbourhood, [&](const tarch::la::Vector<DIMENSIONS, int>& neighbour) {
          tarch::la::Vector<DIMENSIONS, double> cellCentre;
          for (int axis = 0; axis < DIMENSIONS; axis++) {
            cellCentre(axis) = neighbour(axis) - 0.5;
          }
          const double fraction = getFractionInCellOfUnitSize(locations[axesOnFace], cellCentre);
          sumOfFractions[axesOnFace] += fraction;
          numberOfCellsWithSource[axesOnFace] += fraction > 0.0 ? 1 : 0;
        });
      }

      THEN("Every axis with the source on a face doubles the cells that list it and halves their fraction") {
        for (int axesOnFace = 0; axesOnFace <= DIMENSIONS; axesOnFace++) {
          VALIDATE_EQUALS(fractionOfUnitCell[axesOnFace], std::pow(0.5, axesOnFace), axesOnFace);
          VALIDATE_EQUALS(numberOfCellsWithSource[axesOnFace], peano4::power(2, axesOnFace), axesOnFace);
          VALIDATE_EQUALS(sumOfFractions[axesOnFace], 1.0, axesOnFace);
        }
      }
    }
  }
}

UNIT_TEST("Two cells that touch in one corner both list a point source on it with one half per axis") {
  GIVEN("Point sources at the lower and at the upper corner of the unit cell and one far outside") {
    PointSourceTable table;
    table.place(0, tarch::la::Vector<DIMENSIONS, double>(0.0));
    table.place(1, tarch::la::Vector<DIMENSIONS, double>(1.0));
    table.place(2, tarch::la::Vector<DIMENSIONS, double>(5.0));

    WHEN("The unit cell and the cell beyond its upper corner select their point sources") {
      const Selection lower = select(table, UnitCellCentre, UnitCellSize);
      const Selection upper = select(table, tarch::la::Vector<DIMENSIONS, double>(1.5), UnitCellSize);

      THEN("The unit cell lists both corners, the cell beyond lists the upper corner, each with one half per axis") {
        const double fractionOfCorner = std::pow(0.5, DIMENSIONS);
        VALIDATE_EQUALS(lower.numberOfPointSources, 2);
        VALIDATE_EQUALS(lower.indices[0], 0);
        VALIDATE_EQUALS(lower.indices[1], 1);
        VALIDATE_EQUALS(lower.fractions[0], fractionOfCorner);
        VALIDATE_EQUALS(lower.fractions[1], fractionOfCorner);
        VALIDATE_EQUALS(upper.numberOfPointSources, 1);
        VALIDATE_EQUALS(upper.indices[0], 1);
        VALIDATE_EQUALS(upper.fractions[0], fractionOfCorner);
      }
    }
  }
}

UNIT_TEST("A cell face on the domain boundary keeps a point source on it whole") {
  GIVEN(
    "Point sources on a lower boundary face, on the upper domain corner and on a boundary face next to an inner face"
  ) {
    tarch::la::Vector<DIMENSIONS, double> onLowerBoundary(0.5);
    onLowerBoundary(0) = DomainOffset;
    tarch::la::Vector<DIMENSIONS, double> onBoundaryAndInnerFace(DomainOffset);
    onBoundaryAndInnerFace(DIMENSIONS - 1) = 2.0;
    PointSourceTable table;
    table.place(0, onLowerBoundary);
    table.place(1, tarch::la::Vector<DIMENSIONS, double>(DomainOffset + DomainSize));
    table.place(2, onBoundaryAndInnerFace);

    tarch::la::Vector<DIMENSIONS, double> besideLowerBoundary(0.5);
    besideLowerBoundary(0) = DomainOffset + 0.5;
    tarch::la::Vector<DIMENSIONS, double> belowInnerFace(DomainOffset + 0.5);
    belowInnerFace(DIMENSIONS - 1) = 1.5;
    tarch::la::Vector<DIMENSIONS, double> aboveInnerFace(DomainOffset + 0.5);
    aboveInnerFace(DIMENSIONS - 1) = 2.5;

    WHEN("The cells that touch the point sources select them") {
      const Selection atLowerBoundary = select(table, besideLowerBoundary, UnitCellSize);
      const Selection atUpperCorner =
        select(table, tarch::la::Vector<DIMENSIONS, double>(DomainOffset + DomainSize - 0.5), UnitCellSize);
      const Selection below = select(table, belowInnerFace, UnitCellSize);
      const Selection above = select(table, aboveInnerFace, UnitCellSize);

      THEN("The boundary faces keep the point sources whole and the inner face halves the third one") {
        VALIDATE_EQUALS(atLowerBoundary.numberOfPointSources, 1);
        VALIDATE_EQUALS(atLowerBoundary.indices[0], 0);
        VALIDATE_EQUALS(atLowerBoundary.fractions[0], 1.0);
        VALIDATE_EQUALS(atUpperCorner.numberOfPointSources, 1);
        VALIDATE_EQUALS(atUpperCorner.indices[0], 1);
        VALIDATE_EQUALS(atUpperCorner.fractions[0], 1.0);
        VALIDATE_EQUALS(below.numberOfPointSources, 1);
        VALIDATE_EQUALS(below.indices[0], 2);
        VALIDATE_EQUALS(below.fractions[0], 0.5);
        VALIDATE_EQUALS(above.numberOfPointSources, 1);
        VALIDATE_EQUALS(above.indices[0], 2);
        VALIDATE_EQUALS(above.fractions[0], 0.5);
      }
    }
  }
}

UNIT_TEST("A cell on the domain boundary keeps a point source whole that lies one bit inside the domain") {
  GIVEN("A domain with a wall at both ends of axis zero and point sources one bit away from either wall") {
    static constexpr tarch::la::Vector<DIMENSIONS, double> SmallDomainOffset(0.0);
    static constexpr tarch::la::Vector<DIMENSIONS, double> SmallDomainSize(peano4::SubdivisionFactor);
    tarch::la::Vector<DIMENSIONS, double>                  lastCentre(UnitCellCentre);
    lastCentre(0) = peano4::SubdivisionFactor - 0.5;
    tarch::la::Vector<DIMENSIONS, double> besideLowerWall(UnitCellCentre);
    besideLowerWall(0) = std::nextafter(0.0, 1.0);
    tarch::la::Vector<DIMENSIONS, double> besideUpperWall(UnitCellCentre);
    besideUpperWall(0) = std::nextafter(static_cast<double>(peano4::SubdivisionFactor), 0.0);
    PointSourceTable table;
    table.place(0, besideLowerWall);
    table.place(1, besideUpperWall);
    table.place(2, tarch::la::Vector<DIMENSIONS, double>(100.0));

    WHEN("The first and the last cell along axis zero select the point sources") {
      const Selection first = select(table, UnitCellCentre, UnitCellSize, SmallDomainOffset, SmallDomainSize);
      const Selection last  = select(table, lastCentre, UnitCellSize, SmallDomainOffset, SmallDomainSize);

      THEN("Each cell takes the whole point source beside its wall") {
        VALIDATE_EQUALS(first.numberOfPointSources, 1);
        VALIDATE_EQUALS(first.indices[0], 0);
        VALIDATE_EQUALS(first.fractions[0], 1.0);
        VALIDATE_EQUALS(last.numberOfPointSources, 1);
        VALIDATE_EQUALS(last.indices[0], 1);
        VALIDATE_EQUALS(last.fractions[0], 1.0);
      }
    }
  }
}

UNIT_TEST("The cells at both ends of a periodic axis each take half of a point source on its boundary") {
  GIVEN("A domain that is periodic along axis zero alone and point sources on both of its ends and on a wall") {
    tarch::la::Vector<DIMENSIONS, double> onLowerEnd(0.5);
    onLowerEnd(0) = DomainOffset;
    tarch::la::Vector<DIMENSIONS, double> onUpperEnd(0.5);
    onUpperEnd(0) = DomainOffset + DomainSize;
    tarch::la::Vector<DIMENSIONS, double> onWall(DomainOffset + 0.5);
    onWall(DIMENSIONS - 1) = DomainOffset;
    PointSourceTable table;
    table.place(0, onLowerEnd);
    table.place(1, onUpperEnd);
    table.place(2, onWall);

    tarch::la::Vector<DIMENSIONS, double> firstCentre(0.5);
    firstCentre(0) = DomainOffset + 0.5;
    tarch::la::Vector<DIMENSIONS, double> secondCentre(0.5);
    secondCentre(0) = DomainOffset + 1.5;
    tarch::la::Vector<DIMENSIONS, double> lastCentre(0.5);
    lastCentre(0) = DomainOffset + DomainSize - 0.5;

    WHEN("The first two cells and the last cell along axis zero and the cell at the wall select the point sources") {
      const Selection first  = select<PeriodicPointSourceSolver>(table, firstCentre, UnitCellSize);
      const Selection second = select<PeriodicPointSourceSolver>(table, secondCentre, UnitCellSize);
      const Selection last   = select<PeriodicPointSourceSolver>(table, lastCentre, UnitCellSize);
      const Selection atWall = select<PeriodicPointSourceSolver>(
        table,
        tarch::la::Vector<DIMENSIONS, double>(DomainOffset + 0.5),
        UnitCellSize
      );

      THEN("The first and the last cell take half of both sources on the ends and the wall keeps its source whole") {
        for (const Selection& atEnd : {first, last}) {
          VALIDATE_EQUALS(atEnd.numberOfPointSources, 2);
          VALIDATE_EQUALS(atEnd.indices[0], 0);
          VALIDATE_EQUALS(atEnd.indices[1], 1);
          VALIDATE_EQUALS(atEnd.fractions[0], 0.5);
          VALIDATE_EQUALS(atEnd.fractions[1], 0.5);
        }
        VALIDATE_EQUALS(second.numberOfPointSources, 0);
        VALIDATE_EQUALS(atWall.numberOfPointSources, 1);
        VALIDATE_EQUALS(atWall.indices[0], 2);
        VALIDATE_EQUALS(atWall.fractions[0], 1.0);
      }
    }
  }
}

UNIT_TEST("A cell evaluates a point source from the other end of a periodic axis on its own boundary face") {
  GIVEN("Basis tables, a cell state of zeros, a point source on the upper face of the cell and one far below it") {
    static constexpr double               CellState[StateValuesPerCell] = {};
    static constexpr int                  PointSourceIndices[]          = {0};
    const Tables                          tables;
    tarch::la::Vector<DIMENSIONS, double> onUpperFace(CellCentre);
    onUpperFace(0) += 0.5 * getCellSize()(0);
    tarch::la::Vector<DIMENSIONS, double> farBelow = onUpperFace;
    farBelow(0) -= 4.0 * getCellSize()(0);
    PointSourceTable faceTable;
    faceTable.place(0, onUpperFace);
    PointSourceTable farTable;
    farTable.place(0, farBelow);

    WHEN("A solver that is periodic along axis zero and one with walls predict the cell with either point source") {
      FaceBuffers         expectedFaces;
      std::vector<double> expectedScratch(PointSourceScratch::Size, 0.0);
      predict<PeriodicPointSourceSolver>(
        tables,
        CellState,
        expectedFaces,
        expectedScratch.data(),
        PointSourceIndices,
        1,
        faceTable.getData()
      );
      FaceBuffers         periodicFaces;
      std::vector<double> periodicScratch(PointSourceScratch::Size, 0.0);
      predict<PeriodicPointSourceSolver>(
        tables,
        CellState,
        periodicFaces,
        periodicScratch.data(),
        PointSourceIndices,
        1,
        farTable.getData()
      );
      FaceBuffers         wallFaces;
      std::vector<double> wallScratch(PointSourceScratch::Size, 0.0);
      predict<PointSourceSolver>(
        tables,
        CellState,
        wallFaces,
        wallScratch.data(),
        PointSourceIndices,
        1,
        farTable.getData()
      );

      THEN("The periodic solver gives the samples of the source on the face and the solver with walls gives others") {
        double maxSample     = 0.0;
        double maxDifference = 0.0;
        for (int entry = 0; entry < PointSourceScratch::PointSourceSize; entry++) {
          const double expectedSample = expectedScratch[PointSourceScratch::PointSourceOffset + entry];
          VALIDATE_EQUALS(periodicScratch[PointSourceScratch::PointSourceOffset + entry], expectedSample, entry);
          maxSample     = std::max(maxSample, std::abs(expectedSample));
          maxDifference = std::max(
            maxDifference,
            std::abs(wallScratch[PointSourceScratch::PointSourceOffset + entry] - expectedSample)
          );
        }
        VALIDATE(maxSample > 0.0);
        VALIDATE(maxDifference > 0.0);
      }
    }
  }
}

UNIT_TEST("The fractions of the cells of a level jump add up to one for a point source on a fine corner") {
  GIVEN("The unit cell, the cells of the next level beyond its upper face along axis zero and a point source there") {
    static constexpr tarch::la::Vector<DIMENSIONS, double> FineSize(1.0 / peano4::SubdivisionFactor);
    tarch::la::Vector<DIMENSIONS, double>                  location(0.5 * FineSize);
    location(0) = 1.0;
    location(1) = FineSize(1);
    PointSourceTable table;
    table.place(0, location);
    table.place(1, tarch::la::Vector<DIMENSIONS, double>(100.0));
    table.place(2, tarch::la::Vector<DIMENSIONS, double>(100.0));

    tarch::la::Vector<DIMENSIONS, double> centreBelow(0.5 * FineSize);
    centreBelow(0) = 1.0 + 0.5 * FineSize(0);
    tarch::la::Vector<DIMENSIONS, double> centreAbove(centreBelow);
    centreAbove(1) = 1.5 * FineSize(1);

    WHEN("The coarse cell and the fine cells below and above the point source select it") {
      const Selection coarse    = select(table, UnitCellCentre, UnitCellSize);
      const Selection fineBelow = select(table, centreBelow, FineSize);
      const Selection fineAbove = select(table, centreAbove, FineSize);

      THEN("The coarse cell takes one half and each fine cell one quarter") {
        VALIDATE_EQUALS(coarse.numberOfPointSources, 1);
        VALIDATE_EQUALS(coarse.fractions[0], 0.5);
        VALIDATE_EQUALS(fineBelow.numberOfPointSources, 1);
        VALIDATE_EQUALS(fineBelow.fractions[0], 0.25);
        VALIDATE_EQUALS(fineAbove.numberOfPointSources, 1);
        VALIDATE_EQUALS(fineAbove.fractions[0], 0.25);
      }
    }
  }
}

UNIT_TEST("Two cells that place their common face one bit apart both take half of a point source on it") {
  GIVEN("A point source on the face between two cells, the upper one moved by one bit away from it and towards it") {
    // Starts the domain at the origin, because subtracting the offset of the other tests would round the bit away.
    static constexpr tarch::la::Vector<DIMENSIONS, double> SmallDomainOffset(0.0);
    static constexpr tarch::la::Vector<DIMENSIONS, double> SmallDomainSize(peano4::SubdivisionFactor);
    tarch::la::Vector<DIMENSIONS, double>                  location(UnitCellCentre);
    location(0) = 1.0;
    tarch::la::Vector<DIMENSIONS, double> upperCentreWithGap(UnitCellCentre);
    upperCentreWithGap(0) = std::nextafter(1.5, 2.0);
    tarch::la::Vector<DIMENSIONS, double> upperCentreWithOverlap(UnitCellCentre);
    upperCentreWithOverlap(0) = std::nextafter(1.5, 1.0);
    PointSourceTable table;
    table.place(0, location);
    table.place(1, tarch::la::Vector<DIMENSIONS, double>(100.0));
    table.place(2, tarch::la::Vector<DIMENSIONS, double>(100.0));

    WHEN("The lower cell and the upper cell at both positions select the point source") {
      const Selection lower = select(table, UnitCellCentre, UnitCellSize, SmallDomainOffset, SmallDomainSize);
      const Selection upperWithGap =
        select(table, upperCentreWithGap, UnitCellSize, SmallDomainOffset, SmallDomainSize);
      const Selection upperWithOverlap =
        select(table, upperCentreWithOverlap, UnitCellSize, SmallDomainOffset, SmallDomainSize);

      THEN("Every cell takes one half") {
        VALIDATE_EQUALS(lower.numberOfPointSources, 1);
        VALIDATE_EQUALS(lower.fractions[0], 0.5);
        VALIDATE_EQUALS(upperWithGap.numberOfPointSources, 1);
        VALIDATE_EQUALS(upperWithGap.fractions[0], 0.5);
        VALIDATE_EQUALS(upperWithOverlap.numberOfPointSources, 1);
        VALIDATE_EQUALS(upperWithOverlap.fractions[0], 0.5);
      }
    }
  }
}

UNIT_TEST("The predictor multiplies the force of a point source by the fraction of the cell") {
  GIVEN("Basis tables, a cell state of zeros and a point source inside the cell") {
    static constexpr double CellState[StateValuesPerCell] = {};
    static constexpr int    PointSourceIndices[]          = {0};
    const Tables            tables;
    PointSourceTable        table;
    table.placeInsideCell();

    WHEN("The predictor runs with the whole point source and with a quarter of it") {
      FaceBuffers         fullFaces;
      std::vector<double> fullScratch(PointSourceScratch::Size, 0.0);
      predict<PointSourceSolver>(
        tables,
        CellState,
        fullFaces,
        fullScratch.data(),
        PointSourceIndices,
        1,
        table.getData()
      );
      FaceBuffers         quarterFaces;
      std::vector<double> quarterScratch(PointSourceScratch::Size, 0.0);
      predict<PointSourceSolver>(
        tables,
        CellState,
        quarterFaces,
        quarterScratch.data(),
        PointSourceIndices,
        1,
        table.getData(),
        0.25
      );

      THEN("Every sample of the quarter is a quarter of the sample of the whole source and some sample is not zero") {
        double maxSample = 0.0;
        for (int entry = 0; entry < PointSourceScratch::PointSourceSize; entry++) {
          const double fullSample    = fullScratch[PointSourceScratch::PointSourceOffset + entry];
          const double quarterSample = quarterScratch[PointSourceScratch::PointSourceOffset + entry];
          VALIDATE_EQUALS(quarterSample, 0.25 * fullSample, entry);
          maxSample = std::max(maxSample, std::abs(fullSample));
        }
        VALIDATE(maxSample > 0.0);
      }
    }
  }
}

UNIT_TEST("The indices follow the order of the point source table of the solver") {
  GIVEN("Point sources at one quarter, far outside and at three quarters of the unit cell") {
    PointSourceTable table;
    table.place(0, tarch::la::Vector<DIMENSIONS, double>(0.25));
    table.place(1, tarch::la::Vector<DIMENSIONS, double>(5.0));
    table.place(2, tarch::la::Vector<DIMENSIONS, double>(0.75));

    WHEN("The unit cell selects its point sources") {
      int       pointSourceIndices[NumberOfSelectableSources] = {-1, -1, -1};
      const int numberOfPointSources                          = selectInUnitCell(table, pointSourceIndices);

      THEN("The number of point sources is two and the indices list the first and the last one in table order") {
        VALIDATE_EQUALS(numberOfPointSources, 2);
        VALIDATE_EQUALS(pointSourceIndices[0], 0);
        VALIDATE_EQUALS(pointSourceIndices[1], 2);
        VALIDATE_EQUALS(pointSourceIndices[2], -1);
      }
    }
  }
}

UNIT_TEST("The basis function of a node returns one at that node and zero at every other node") {
  GIVEN("Basis tables and a cell state of zeros") {
    static constexpr double CellState[StateValuesPerCell] = {};
    static constexpr int    PointSourceIndices[]          = {0};
    const Tables            tables;

    WHEN("A point source sits at every node in turn and the predictor spreads its force over the cell") {
      std::vector<double> basisValues(static_cast<std::size_t>(CellLayout::NodesPerCell) * CellLayout::NodesPerCell);
      for (int sourceNode = 0; sourceNode < CellLayout::NodesPerCell; sourceNode++) {
        PointSourceTable table;
        table.place(
          0,
          exahype2::dg::getQuadraturePoint(
            CellCentre,
            getCellSize(),
            peano4::dDelinearised(sourceNode, NodesPerAxis),
            tables.quadraturePoints.data()
          )
        );
        FaceBuffers         faces;
        std::vector<double> scratch(PointSourceScratch::Size, 0.0);
        predict<PointSourceSolver>(tables, CellState, faces, scratch.data(), PointSourceIndices, 1, table.getData());
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          basisValues[sourceNode * CellLayout::NodesPerCell + cellNode] =
            getBasisValueOfSample(tables, scratch, cellNode);
        }
      }

      THEN("The basis functions of every node give one at the node of the point source and zero elsewhere") {
        for (int sourceNode = 0; sourceNode < CellLayout::NodesPerCell; sourceNode++) {
          for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
            const double expected = (cellNode == sourceNode) ? 1.0 : 0.0;
            VALIDATE_NUMERICAL_EQUALS(
              basisValues[sourceNode * CellLayout::NodesPerCell + cellNode],
              expected,
              sourceNode,
              cellNode
            );
          }
        }
      }
    }
  }
}

UNIT_TEST("The basis functions sum to one and, weighted with the node coordinates, return the point of evaluation") {
  GIVEN("Basis tables, a cell state of zeros and nine points from zero to one on the diagonal of the reference cell") {
    constexpr int           NumberOfPoints                = 9;
    constexpr double        PointSpacing                  = 0.125;
    static constexpr double CellState[StateValuesPerCell] = {};
    static constexpr int    PointSourceIndices[]          = {0};
    const Tables            tables;

    WHEN("A point source sits at every point in turn and the predictor spreads its force over the cell") {
      const auto cellSize = getCellSize();
      double     basisSums[NumberOfPoints]{};
      double     coordinateSums[NumberOfPoints][DIMENSIONS]{};
      for (int point = 0; point < NumberOfPoints; point++) {
        tarch::la::Vector<DIMENSIONS, double> location;
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          location(axis) = CellCentre(axis) + cellSize(axis) * (PointSpacing * point - 0.5);
        }
        PointSourceTable table;
        table.place(0, location);
        FaceBuffers         faces;
        std::vector<double> scratch(PointSourceScratch::Size, 0.0);
        predict<PointSourceSolver>(tables, CellState, faces, scratch.data(), PointSourceIndices, 1, table.getData());
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          const double basisValue = getBasisValueOfSample(tables, scratch, cellNode);
          const auto   nodeIndex  = peano4::dDelinearised(cellNode, NodesPerAxis);
          basisSums[point] += basisValue;
          for (int axis = 0; axis < DIMENSIONS; axis++) {
            coordinateSums[point][axis] += basisValue * tables.quadraturePoints[nodeIndex(axis)];
          }
        }
      }

      THEN("The basis functions sum to one and their sum weighted with the node coordinates gives the point") {
        for (int point = 0; point < NumberOfPoints; point++) {
          VALIDATE_NUMERICAL_EQUALS(basisSums[point], 1.0, point);
          for (int axis = 0; axis < DIMENSIONS; axis++) {
            VALIDATE_NUMERICAL_EQUALS(coordinateSums[point][axis], PointSpacing * point, point, axis);
          }
        }
      }
    }
  }
}

UNIT_TEST("An empty list of point sources keeps the time averages of the cell state") {
  GIVEN("Basis tables, a varying cell state, two point sources inside the cell and samples preset to nine") {
    static constexpr int PointSourceIndices[NumberOfPointSources] = {0, 1};
    const Tables         tables;
    double               cellState[StateValuesPerCell];
    fillVaryingCellState(cellState);
    PointSourceTable table;
    table.placeInsideCell();
    std::vector<double> scratch(PointSourceScratch::Size, 0.0);
    for (int entry = 0; entry < PointSourceScratch::PointSourceSize; entry++) {
      scratch[PointSourceScratch::PointSourceOffset + entry] = 9.0;
    }

    WHEN("The predictor of the point sources runs with an empty list") {
      FaceBuffers faces;
      predict<PointSourceSolver>(tables, cellState, faces, scratch.data(), PointSourceIndices, 0, table.getData());
      const double* const timeAveragedState = scratch.data() + PointSourceScratch::TimeAveragedStateOffset;
      const double* const flux              = scratch.data() + PointSourceScratch::FluxOffset;

      THEN("The time-averaged state stores the padded cell state and the flux stores zeros") {
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          for (int value = 0; value < StateStride; value++) {
            VALIDATE_NUMERICAL_EQUALS(
              timeAveragedState[cellNode * StateStride + value],
              getPaddedEntry(cellState, cellNode, value),
              cellNode,
              value
            );
          }
        }
        for (int entry = 0; entry < DIMENSIONS * FluxValuesPerAxis; entry++) {
          VALIDATE_NUMERICAL_EQUALS(flux[entry], 0.0, entry);
        }
      }
    }
  }
}

UNIT_TEST("The point sources inside a cell reach the samples, the Taylor coefficients and the time-averaged state") {
  GIVEN("Basis tables, a cell state, two point sources inside the cell listed backwards and samples preset to nine") {
    static constexpr int PointSourceIndices[NumberOfPointSources] = {1, 0};
    const Tables         tables;
    double               cellState[StateValuesPerCell];
    for (int entry = 0; entry < StateValuesPerCell; entry++) {
      cellState[entry] = 0.5 + 0.01 * entry;
    }
    PointSourceTable table;
    table.placeInsideCell();
    std::vector<double> scratch(PointSourceScratch::Size, 0.0);
    for (int entry = 0; entry < PointSourceScratch::PointSourceSize; entry++) {
      scratch[PointSourceScratch::PointSourceOffset + entry] = 9.0;
    }

    WHEN("The predictor of both point sources runs") {
      FaceBuffers faces;
      predict<PointSourceSolver>(
        tables,
        cellState,
        faces,
        scratch.data(),
        PointSourceIndices,
        NumberOfPointSources,
        table.getData()
      );
      const double* const samples           = scratch.data() + PointSourceScratch::PointSourceOffset;
      const double* const lastCoefficient   = scratch.data() + PointSourceScratch::StateOffset;
      const double* const timeAveragedState = scratch.data() + PointSourceScratch::TimeAveragedStateOffset;

      THEN("A node receives the force of every source times its basis functions over its weight and the volume") {
        for (int timeNode = 0; timeNode < NodesPerAxis; timeNode++) {
          const double nodeTimeStamp = getNodeTimeStamp(tables, timeNode);
          for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
            for (int lane = 0; lane < PaddedNumberOfUnknowns; lane++) {
              VALIDATE_NUMERICAL_EQUALS(
                samples[getSampleIndex(timeNode, cellNode, lane)],
                getSampleOf(tables, cellState, PointSourceIndices, nodeTimeStamp, cellNode, lane),
                timeNode,
                cellNode,
                lane
              );
            }
          }
        }
      }

      THEN("The last Taylor coefficient equals the time derivative of the samples of its order") {
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
            VALIDATE_NUMERICAL_EQUALS(
              lastCoefficient[cellNode * StateStride + unknown],
              getSampleDerivativeOf(tables, cellState, PointSourceIndices, NodesPerAxis - 2, cellNode, unknown),
              cellNode,
              unknown
            );
          }
          for (int value = NumberOfUnknowns; value < StateStride; value++) {
            VALIDATE_NUMERICAL_EQUALS(
              lastCoefficient[cellNode * StateStride + value],
              getPaddedEntry(cellState, cellNode, value),
              cellNode,
              value
            );
          }
        }
      }

      THEN("The time-averaged state is the cell state plus the time average of the integrated samples") {
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
            double integralAverage = 0.0;
            double factor          = TimeStepSize / 2.0;
            for (int order = 0; order < NodesPerAxis - 1; order++) {
              integralAverage +=
                factor * getSampleDerivativeOf(tables, cellState, PointSourceIndices, order, cellNode, unknown);
              factor *= TimeStepSize / (order + 3);
            }
            VALIDATE_NUMERICAL_EQUALS(
              timeAveragedState[cellNode * StateStride + unknown],
              cellState[cellNode * NumberOfData + unknown] + integralAverage,
              cellNode,
              unknown
            );
          }
          for (int value = NumberOfUnknowns; value < StateStride; value++) {
            VALIDATE_NUMERICAL_EQUALS(
              timeAveragedState[cellNode * StateStride + value],
              getPaddedEntry(cellState, cellNode, value),
              cellNode,
              value
            );
          }
        }
      }
    }
  }
}

UNIT_TEST("A time step of size zero keeps the cell state as the time average of a cell with point sources") {
  GIVEN("Basis tables, a cell state and two point sources inside the cell") {
    static constexpr int    PointSourceIndices[NumberOfPointSources]   = {0, 1};
    static constexpr double PointSourceFractions[NumberOfPointSources] = {1.0, 1.0};
    const Tables            tables;
    double                  cellState[StateValuesPerCell];
    for (int entry = 0; entry < StateValuesPerCell; entry++) {
      cellState[entry] = 0.5 + 0.01 * entry;
    }
    PointSourceTable table;
    table.placeInsideCell();
    std::vector<double> scratch(PointSourceScratch::Size, 0.0);

    WHEN("The predictor of both point sources runs with a time step of size zero") {
      FaceBuffers faces;
      Predictor<PointSourceSolver>::predict(
        faces.stateHalves,
        faces.fluxHalves,
        cellState,
        scratch.data(),
        PointSourceIndices,
        PointSourceFractions,
        NumberOfPointSources,
        table.getData(),
        tables.getView(),
        CellCentre,
        getCellSize(),
        TimeStamp,
        0.0,
        RuntimeParameters{}
      );
      const double* const lastCoefficient   = scratch.data() + PointSourceScratch::StateOffset;
      const double* const timeAveragedState = scratch.data() + PointSourceScratch::TimeAveragedStateOffset;

      THEN("The time-averaged state stores the padded cell state") {
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          for (int value = 0; value < StateStride; value++) {
            VALIDATE_NUMERICAL_EQUALS(
              timeAveragedState[cellNode * StateStride + value],
              getPaddedEntry(cellState, cellNode, value),
              cellNode,
              value
            );
          }
        }
      }

      THEN("The unknowns of the last Taylor coefficient are zero") {
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
            VALIDATE_NUMERICAL_EQUALS(lastCoefficient[cellNode * StateStride + unknown], 0.0, cellNode, unknown);
          }
        }
      }
    }
  }
}

UNIT_TEST("Every axis of the time-averaged flux loses the same time integral divided by the number of axes") {
  GIVEN("Basis tables, a cell state whose auxiliary variable sums the node coordinates and two inner point sources") {
    static constexpr int PointSourceIndices[NumberOfPointSources] = {0, 1};
    const Tables         tables;
    double               cellState[StateValuesPerCell];
    fillCellStateWithCoordinateSum(tables, cellState);
    PointSourceTable table;
    table.placeInsideCell();

    WHEN("The predictor of a flux of the auxiliary variable and of both point sources runs") {
      FaceBuffers         faces;
      std::vector<double> scratch(AuxiliaryFluxPointSourceScratch::Size, 0.0);
      predict<AuxiliaryFluxPointSourceSolver>(
        tables,
        cellState,
        faces,
        scratch.data(),
        PointSourceIndices,
        NumberOfPointSources,
        table.getData()
      );
      const double* const samples = scratch.data() + AuxiliaryFluxPointSourceScratch::PointSourceOffset;
      const double* const flux    = scratch.data() + AuxiliaryFluxPointSourceScratch::FluxOffset;

      THEN("Every axis equals one plus its number minus the time integral of the samples split over the axes") {
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          for (int lane = 0; lane < PaddedNumberOfUnknowns; lane++) {
            double timeAverage = 0.0;
            for (int timeNode = 0; timeNode < NodesPerAxis; timeNode++) {
              timeAverage +=
                tables.quadratureWeights[timeNode] / DIMENSIONS * samples[getSampleIndex(timeNode, cellNode, lane)];
            }
            for (int axis = 0; axis < DIMENSIONS; axis++) {
              const double fluxOfTheTerm = (lane < NumberOfUnknowns) ? 1.0 + axis : 0.0;
              VALIDATE_NUMERICAL_EQUALS(
                flux[axis * FluxValuesPerAxis + cellNode * PaddedNumberOfUnknowns + lane],
                fluxOfTheTerm - timeAverage,
                axis,
                cellNode,
                lane
              );
            }
          }
        }
      }
    }
  }
}

UNIT_TEST("The predictor writes the time averages of the Taylor series of a linear profile and keeps the cell state") {
  GIVEN("Basis tables and a cell whose state is linear along the first axis") {
    const Tables tables;
    const auto   cellSize = getCellSize();
    double       cellState[StateValuesPerCell];
    for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
      for (int value = 0; value < NumberOfData; value++) {
        cellState[cellNode * NumberOfData + value] = getLinearCellStateEntry(tables, cellNode, value, cellSize(0));
      }
    }

    WHEN("The predictor of a transporting flux and product and of a growing source runs") {
      FaceBuffers         faces;
      std::vector<double> scratch(ProfileScratch::Size, 0.0);
      predict<ProfileSolver>(tables, cellState, faces, scratch.data());
      const double* const timeAveragedState = scratch.data() + ProfileScratch::TimeAveragedStateOffset;
      const double* const flux              = scratch.data() + ProfileScratch::FluxOffset;

      THEN("The cell state keeps every value bitwise") {
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          for (int value = 0; value < NumberOfData; value++) {
            VALIDATE_EQUALS(
              cellState[cellNode * NumberOfData + value],
              getLinearCellStateEntry(tables, cellNode, value, cellSize(0)),
              cellNode,
              value
            );
          }
        }
      }

      THEN("The scratch stores the time averages and the faces store the extrapolated averages and their fluxes") {
        const TaylorCoefficients coefficients = getTaylorCoefficients(LinearTransportSpeed, LinearSourceRate);

        double averagedFlux[NumberOfUnknowns] = {};
        for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
          for (int order = 0; order < NodesPerAxis; order++) {
            averagedFlux[unknown] +=
              coefficients.factor[order] * LinearTransportSpeed * coefficients.slope[order][unknown];
          }
        }

        double averagedState[StateValuesPerCell];
        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          const double reference = tables.quadraturePoints[peano4::dDelinearised(cellNode, NodesPerAxis)(0)];
          for (int value = 0; value < NumberOfData; value++) {
            double average = getLinearCellStateEntry(tables, cellNode, value, cellSize(0));
            if (value < NumberOfUnknowns) {
              average = 0.0;
              for (int order = 0; order < NodesPerAxis; order++) {
                average += coefficients.factor[order]
                  * (coefficients.offset[order][value] + coefficients.slope[order][value] * cellSize(0) * reference);
              }
            }
            averagedState[cellNode * NumberOfData + value] = average;
          }
        }

        for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
          for (int value = 0; value < NumberOfData; value++) {
            VALIDATE_NUMERICAL_EQUALS(
              timeAveragedState[cellNode * StateStride + value],
              averagedState[cellNode * NumberOfData + value],
              cellNode,
              value
            );
          }
          for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
            for (int axis = 0; axis < DIMENSIONS; axis++) {
              const double expectedFlux = (axis == 0) ? averagedFlux[unknown] : 0.0;
              VALIDATE_NUMERICAL_EQUALS(
                flux[axis * FluxValuesPerAxis + cellNode * PaddedNumberOfUnknowns + unknown],
                expectedFlux,
                axis,
                cellNode,
                unknown
              );
            }
          }
        }

        for (int normal = 0; normal < DIMENSIONS; normal++) {
          const double fluxSpeed = LinearFluxSpeed * (1.0 + normal);
          for (int faceNode = 0; faceNode < CellLayout::NodesPerFace; faceNode++) {
            double lower[NumberOfData] = {};
            double upper[NumberOfData] = {};
            for (int value = 0; value < NumberOfData; value++) {
              for (int lineNode = 0; lineNode < NodesPerAxis; lineNode++) {
                const double nodeValue =
                  averagedState[getCellNodeOnFace(normal, faceNode, lineNode) * NumberOfData + value];
                lower[value] += tables.leftFaceCoefficients[lineNode] * nodeValue;
                upper[value] += tables.rightFaceCoefficients[lineNode] * nodeValue;
              }
              const int entry = faceNode * NumberOfData + value;
              VALIDATE_NUMERICAL_EQUALS(faces.state[normal][entry], lower[value], normal, faceNode, value);
              VALIDATE_NUMERICAL_EQUALS(faces.state[normal + DIMENSIONS][entry], upper[value], normal, faceNode, value);
            }
            for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
              const int entry = faceNode * NumberOfUnknowns + unknown;
              VALIDATE_NUMERICAL_EQUALS(
                faces.flux[normal][entry],
                fluxSpeed * lower[unknown],
                normal,
                faceNode,
                unknown
              );
              VALIDATE_NUMERICAL_EQUALS(
                faces.flux[normal + DIMENSIONS][entry],
                fluxSpeed * upper[unknown],
                normal,
                faceNode,
                unknown
              );
            }
          }
        }
      }
    }
  }
}

UNIT_TEST("A solver without flux gets zero face fluxes") {
  GIVEN("Basis tables, a cell whose state is linear along the first axis and face fluxes of a marker value") {
    const Tables tables;
    const auto   cellSize = getCellSize();
    double       cellState[StateValuesPerCell];
    for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
      for (int value = 0; value < NumberOfData; value++) {
        cellState[cellNode * NumberOfData + value] = getLinearCellStateEntry(tables, cellNode, value, cellSize(0));
      }
    }
    FaceBuffers faces;
    for (int faceNumber = 0; faceNumber < peano4::FacesPerCell; faceNumber++) {
      for (int entry = 0; entry < CellLayout::NodesPerFace * NumberOfUnknowns; entry++) {
        faces.flux[faceNumber][entry] = MarkerValue;
      }
    }

    WHEN("The predictor of a solver with a nonconservative product and without flux runs") {
      std::vector<double> scratch(ProductScratch::Size, 0.0);
      predict<ProductSolver>(tables, cellState, faces, scratch.data());

      THEN("The predictor evaluates only the product and every face flux is zero") {
        VALIDATE(not Predictor<ProductSolver>::EvaluateFlux);
        VALIDATE(Predictor<ProductSolver>::EvaluateNonconservativeProduct);
        for (int faceNumber = 0; faceNumber < peano4::FacesPerCell; faceNumber++) {
          for (int entry = 0; entry < CellLayout::NodesPerFace * NumberOfUnknowns; entry++) {
            VALIDATE_EQUALS(faces.flux[faceNumber][entry], 0.0, faceNumber, entry);
          }
        }
      }
    }
  }
}

UNIT_TEST("A solver without a Riemann solver leaves the face fluxes as they are") {
  GIVEN("Basis tables, a cell whose state is linear along the first axis and face fluxes of a marker value") {
    const Tables tables;
    const auto   cellSize = getCellSize();
    double       cellState[StateValuesPerCell];
    for (int cellNode = 0; cellNode < CellLayout::NodesPerCell; cellNode++) {
      for (int value = 0; value < NumberOfData; value++) {
        cellState[cellNode * NumberOfData + value] = getLinearCellStateEntry(tables, cellNode, value, cellSize(0));
      }
    }
    FaceBuffers faces;
    for (int faceNumber = 0; faceNumber < peano4::FacesPerCell; faceNumber++) {
      for (int entry = 0; entry < CellLayout::NodesPerFace * NumberOfUnknowns; entry++) {
        faces.flux[faceNumber][entry] = MarkerValue;
      }
    }

    WHEN("The predictor of a solver with a flux and without a Riemann solver runs") {
      std::vector<double> scratch(MarkerScratch::Size, 0.0);
      predict<MarkerSolver>(tables, cellState, faces, scratch.data());

      THEN("The predictor evaluates the flux, skips the face fluxes and every face flux keeps the marker value") {
        VALIDATE(Predictor<MarkerSolver>::EvaluateFlux);
        VALIDATE(not Predictor<MarkerSolver>::WritesFaceFluxes);
        for (int faceNumber = 0; faceNumber < peano4::FacesPerCell; faceNumber++) {
          for (int entry = 0; entry < CellLayout::NodesPerFace * NumberOfUnknowns; entry++) {
            VALIDATE_EQUALS(faces.flux[faceNumber][entry], MarkerValue, faceNumber, entry);
          }
        }
      }
    }
  }
}

UNIT_TEST("The point source selection of every cell of a device range reproduces the serial host loop") {
  GIVEN("A chain of cells, a point source at the centre of cell one and one on the right face of cell four") {
    const exahype2::dg::unittests::CellChain geometry;
    const std::vector<double>                locations = getPointSourceLocations(geometry);

    WHEN("Every cell selects its point sources on the device and in a serial host loop") {
      std::vector<int>    deviceIndicesResult(Setup::NumberOfSourceIndices, -1);
      std::vector<double> deviceFractionsResult(Setup::NumberOfSourceIndices, -1.0);
      std::vector<int>    numberOfPointSourcesOnDevice(Setup::NumberOfCells, -1);
      selectPointSourcesOfEveryCell(
        geometry,
        locations,
        deviceIndicesResult,
        deviceFractionsResult,
        numberOfPointSourcesOnDevice
      );

      std::vector<int>    hostIndices(Setup::NumberOfSourceIndices, -1);
      std::vector<double> hostFractions(Setup::NumberOfSourceIndices, -1.0);
      std::vector<int>    numberOfPointSourcesOnHost(Setup::NumberOfCells, -1);
      int                 numberOfSelectedPointSources = 0;
      for (int cell = 0; cell < Setup::NumberOfCells; cell++) {
        const int                                   coordinateOffset = cell * DIMENSIONS;
        const tarch::la::Vector<DIMENSIONS, double> cellCentre(geometry.cellCentres.data() + coordinateOffset);
        const tarch::la::Vector<DIMENSIONS, double> cellSize(geometry.cellSizes.data() + coordinateOffset);
        int                                         pointSourceIndices[Setup::NumberOfPointSources];
        double                                      pointSourceFractions[Setup::NumberOfPointSources];
        for (int entry = 0; entry < Setup::NumberOfPointSources; entry++) {
          pointSourceIndices[entry]   = -1;
          pointSourceFractions[entry] = 0.0;
        }
        numberOfPointSourcesOnHost[cell] = Predictor<exahype2::dg::ader::unittests::StubSolver>::selectPointSources(
          pointSourceIndices,
          pointSourceFractions,
          locations.data(),
          cellCentre,
          cellSize,
          tarch::la::Vector<DIMENSIONS, double>(DomainOffset),
          tarch::la::Vector<DIMENSIONS, double>(DomainSize)
        );
        numberOfSelectedPointSources += numberOfPointSourcesOnHost[cell];
        for (int entry = 0; entry < Setup::NumberOfPointSources; entry++) {
          hostIndices[cell * Setup::NumberOfPointSources + entry]   = pointSourceIndices[entry];
          hostFractions[cell * Setup::NumberOfPointSources + entry] = pointSourceFractions[entry];
        }
      }

      THEN("Every cell lists the point sources and fractions of the host loop, which selects both point sources") {
        for (int cell = 0; cell < Setup::NumberOfCells; cell++) {
          VALIDATE_EQUALS(numberOfPointSourcesOnDevice[cell], numberOfPointSourcesOnHost[cell], cell);
          const int indexOffset = cell * Setup::NumberOfPointSources;
          for (int entry = 0; entry < Setup::NumberOfPointSources; entry++) {
            VALIDATE_EQUALS(deviceIndicesResult[indexOffset + entry], hostIndices[indexOffset + entry], cell, entry);
          }
        }
        VALIDATE_NUMERICAL_BUFFERS_EQUALS(deviceFractionsResult, hostFractions);
        VALIDATE_EQUALS(numberOfSelectedPointSources, Setup::NumberOfPointSources);
      }
    }
  }
}

UNIT_TEST("The predictor of every cell of a device range reproduces the serial host loop") {
  GIVEN("Basis tables, a chain of cells with a ramp of cell states, two point sources and zeroed face buffers") {
    const Tables                             tables;
    const exahype2::dg::unittests::CellChain geometry;
    const std::vector<double>                locations = getPointSourceLocations(geometry);
    const std::vector<double> cellStates = exahype2::dg::unittests::getRamp(Setup::NumberOfStateValues, 0.5, 0.002);
    const std::vector<double> faceStates(Setup::NumberOfFaceStateValues, 0.0);
    const std::vector<double> faceFluxes(Setup::NumberOfFaceFluxValues, 0.0);

    WHEN("Every cell runs the predictor on the device and in a serial host loop") {
      std::vector<double> deviceCellResult      = cellStates;
      std::vector<double> deviceFaceStateResult = faceStates;
      std::vector<double> deviceFaceFluxResult  = faceFluxes;
      predictOnDevice(tables, geometry, locations, deviceCellResult, deviceFaceStateResult, deviceFaceFluxResult);

      std::vector<double> hostCellStates = cellStates;
      std::vector<double> hostFaceStates = faceStates;
      std::vector<double> hostFaceFluxes = faceFluxes;
      predictOnHost(tables, geometry, locations, hostCellStates, hostFaceStates, hostFaceFluxes);

      THEN("The device and the host agree in the cell states, the face states and the face fluxes") {
        VALIDATE_NUMERICAL_BUFFERS_EQUALS(deviceCellResult, hostCellStates);
        VALIDATE_NUMERICAL_BUFFERS_EQUALS(deviceFaceStateResult, hostFaceStates);
        VALIDATE_NUMERICAL_BUFFERS_EQUALS(deviceFaceFluxResult, hostFaceFluxes);
      }
    }

    WHEN("Every cell runs the predictor on the device with cell states in single precision and in a serial host loop") {
      const std::vector<float> narrowCellStates(cellStates.begin(), cellStates.end());
      std::vector<float>       deviceCellResult      = narrowCellStates;
      std::vector<double>      deviceFaceStateResult = faceStates;
      std::vector<double>      deviceFaceFluxResult  = faceFluxes;
      predictOnDevice(tables, geometry, locations, deviceCellResult, deviceFaceStateResult, deviceFaceFluxResult);
      const std::vector<double> deviceCellStates(deviceCellResult.begin(), deviceCellResult.end());

      std::vector<double> hostCellStates(narrowCellStates.begin(), narrowCellStates.end());
      std::vector<double> hostFaceStates = faceStates;
      std::vector<double> hostFaceFluxes = faceFluxes;
      predictOnHost(tables, geometry, locations, hostCellStates, hostFaceStates, hostFaceFluxes);

      THEN("The device and the host agree in the cell states, the face states and the face fluxes") {
        VALIDATE_NUMERICAL_BUFFERS_EQUALS(deviceCellStates, hostCellStates);
        VALIDATE_NUMERICAL_BUFFERS_EQUALS(deviceFaceStateResult, hostFaceStates);
        VALIDATE_NUMERICAL_BUFFERS_EQUALS(deviceFaceFluxResult, hostFaceFluxes);
      }
    }
  }
}
