// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "exahype2/dg/Basis.h"
#include "peano4/Constants.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/la/Vector.h"

namespace exahype2::dg::ader::unittests {
  struct RuntimeParameters;
  struct StubLayout;
  struct RiemannSolverTerm;
  struct KernelTestSetup;
  struct StubSolver;
} // namespace exahype2::dg::ader::unittests

struct exahype2::dg::ader::unittests::RuntimeParameters final {};

TARGET_DECLARE
struct exahype2::dg::ader::unittests::StubLayout {
  using RuntimeParameters = exahype2::dg::ader::unittests::RuntimeParameters;

  static constexpr int  DGOrder                    = 2;
  static constexpr int  NumberOfUnknowns           = 2;
  static constexpr int  NumberOfAuxiliaryVariables = 1;
  static constexpr bool PeriodicBoundaries[DIMENSIONS]{};
};
TARGET_DECLARE_END

TARGET_DECLARE
struct exahype2::dg::ader::unittests::RiemannSolverTerm {
  static INLINE_METHOD GPU_CALLABLE_METHOD double solveRiemannProblem(
    [[maybe_unused]] const double* const                                     QL,
    [[maybe_unused]] const double* const                                     QR,
    [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>&            x,
    [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>&            h,
    [[maybe_unused]] const double                                            t,
    [[maybe_unused]] const double                                            dt,
    [[maybe_unused]] const int                                               normal,
    [[maybe_unused]] const bool                                              isBoundaryFace,
    [[maybe_unused]] const int                                               faceIndex,
    [[maybe_unused]] double* const                                           FL,
    [[maybe_unused]] double* const                                           FR,
    [[maybe_unused]] const exahype2::dg::ader::unittests::RuntimeParameters& parameters
  ) {
    return 0.0;
  }
};
TARGET_DECLARE_END

TARGET_DECLARE
struct exahype2::dg::ader::unittests::KernelTestSetup final {
  static constexpr int    NumberOfUnknowns           = StubLayout::NumberOfUnknowns;
  static constexpr int    NumberOfAuxiliaryVariables = StubLayout::NumberOfAuxiliaryVariables;
  static constexpr int    NumberOfCells              = 8;
  static constexpr int    NumberOfPointSources       = 2;
  static constexpr double TimeStamp                  = 0.75;
  static constexpr double TimeStepSize               = 0.01;
  static constexpr double PicardTolerance            = 1.0e-10;
  static constexpr double FluxSpeed                  = 0.5;
  static constexpr double DiffusionSpeed             = 0.05;
  static constexpr double ProductSpeed               = 0.25;
  static constexpr double SourceStrength             = 0.5;
  static constexpr double DiffusiveSourceStrength    = 0.1;

  using CellLayout = exahype2::dg::PaddedLayout<StubLayout>;

  static constexpr int StateValuesPerCell      = CellLayout::NodesPerCell * CellLayout::NumberOfData;
  static constexpr int StateValuesPerHalfFace  = CellLayout::NodesPerFace * CellLayout::NumberOfData;
  static constexpr int FluxValuesPerHalfFace   = CellLayout::NodesPerFace * NumberOfUnknowns;
  static constexpr int NumberOfStateValues     = NumberOfCells * StateValuesPerCell;
  static constexpr int NumberOfFaceStateValues = NumberOfCells * peano4::FacesPerCell * StateValuesPerHalfFace;
  static constexpr int NumberOfFaceFluxValues  = NumberOfCells * peano4::FacesPerCell * FluxValuesPerHalfFace;
  static constexpr int NumberOfCoordinates     = NumberOfPointSources * DIMENSIONS;
  static constexpr int NumberOfSourceIndices   = NumberOfCells * NumberOfPointSources;
};
TARGET_DECLARE_END

TARGET_DECLARE
struct exahype2::dg::ader::unittests::StubSolver final : exahype2::dg::ader::unittests::StubLayout {
  static INLINE_METHOD GPU_CALLABLE_METHOD void flux(
    const double* NOALIAS                        state,
    const tarch::la::Vector<DIMENSIONS, double>& position,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    int                                          normal,
    double* NOALIAS                              values,
    const RuntimeParameters&                     parameters
  );

  static INLINE_METHOD GPU_CALLABLE_METHOD void flux(
    const double* NOALIAS                        state,
    const double* const NOALIAS                  stateGradients[DIMENSIONS],
    const tarch::la::Vector<DIMENSIONS, double>& position,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    int                                          normal,
    double* NOALIAS                              values,
    const RuntimeParameters&                     parameters
  );

  static INLINE_METHOD GPU_CALLABLE_METHOD void nonconservativeProduct(
    const double* NOALIAS                        state,
    const double* NOALIAS                        stateGradient,
    const tarch::la::Vector<DIMENSIONS, double>& position,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    int                                          normal,
    double* NOALIAS                              values,
    const RuntimeParameters&                     parameters
  );

  static INLINE_METHOD GPU_CALLABLE_METHOD void sourceTerm(
    const double* NOALIAS                        state,
    const tarch::la::Vector<DIMENSIONS, double>& position,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    double* NOALIAS                              values,
    const RuntimeParameters&                     parameters
  );

  static INLINE_METHOD GPU_CALLABLE_METHOD void diffusiveSourceTerm(
    const double* NOALIAS                        state,
    const double* NOALIAS                        stateGradient,
    const tarch::la::Vector<DIMENSIONS, double>& position,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    double* NOALIAS                              values,
    const RuntimeParameters&                     parameters
  );

  static INLINE_METHOD GPU_CALLABLE_METHOD void multiplyMaterialParameterMatrix(
    const double* NOALIAS                        state,
    const tarch::la::Vector<DIMENSIONS, double>& position,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    int                                          normal,
    double* NOALIAS                              values,
    const RuntimeParameters&                     parameters
  );

  static INLINE_METHOD GPU_CALLABLE_METHOD void pointSource(
    const double* NOALIAS    state,
    const double* NOALIAS    nodePosition,
    double                   timeStamp,
    double                   timeStepSize,
    double* NOALIAS          forceVector,
    int                      pointSource,
    const RuntimeParameters& parameters
  );
};
TARGET_DECLARE_END

#include "unittests/exahype2/dg/ader/KernelTestData.cpph"
