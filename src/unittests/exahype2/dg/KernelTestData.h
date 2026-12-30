// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "exahype2/dg/Basis.h"
#include "peano4/Constants.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/accelerator/MemoryLocation.h"
#include "tarch/accelerator/accelerator.h"
#include "tarch/la/Vector.h"

namespace exahype2::dg::unittests {
  struct KernelTestSetup;
  struct RuntimeParameters;
  struct StubSolver;
  struct DeviceDeleter;
  template <typename T>
  class DeviceBuffer;
  struct KernelOperators;
  struct BasisTableSet;
  class DeviceBasisTables;
  struct CellChain;

  std::vector<double> getRamp(std::size_t numberOfValues, double offset, double increment);

  TARGET_DECLARE
  INLINE_METHOD GPU_CALLABLE_METHOD tarch::la::Vector<DIMENSIONS, double> getFaceCentreOf(
    int           cell,
    int           faceNumber,
    const double* cellCentres,
    const double* cellSizes
  );
  TARGET_DECLARE_END
} // namespace exahype2::dg::unittests

TARGET_DECLARE
struct exahype2::dg::unittests::KernelTestSetup final {
  static constexpr int    NumberOfStages             = 3;
  static constexpr int    Stage                      = 1;
  static constexpr int    NodesPerAxis               = 3;
  static constexpr int    NumberOfUnknowns           = 2;
  static constexpr int    NumberOfAuxiliaryVariables = 1;
  static constexpr int    NumberOfData               = NumberOfUnknowns + NumberOfAuxiliaryVariables;
  static constexpr int    NodesPerFace               = NodesPerAxis * ((DIMENSIONS == 3) ? NodesPerAxis : 1);
  static constexpr int    NodesPerCell               = NodesPerFace * NodesPerAxis;
  static constexpr int    StateValuesPerCell         = NodesPerCell * NumberOfData;
  static constexpr int    EstimateValuesPerStage     = NodesPerCell * NumberOfUnknowns;
  static constexpr int    EstimateValuesPerCell      = NumberOfStages * EstimateValuesPerStage;
  static constexpr int    StageOffset                = Stage * EstimateValuesPerStage;
  static constexpr int    StateValuesPerHalfFace     = NodesPerFace * NumberOfData;
  static constexpr int    FluxValuesPerHalfFace      = NodesPerFace * NumberOfUnknowns;
  static constexpr int    StateValuesPerFace         = 2 * StateValuesPerHalfFace;
  static constexpr int    FluxValuesPerFace          = 2 * FluxValuesPerHalfFace;
  static constexpr int    NumberOfCells              = 8;
  static constexpr int    NumberOfStateValues        = NumberOfCells * StateValuesPerCell;
  static constexpr int    NumberOfEstimateValues     = NumberOfCells * EstimateValuesPerCell;
  static constexpr int    EntriesPerOperator         = NodesPerAxis * NodesPerAxis;
  static constexpr int    NumberOfCoordinates        = NumberOfCells * DIMENSIONS;
  static constexpr int    NumberOfFaceIndices        = NumberOfCells * peano4::FacesPerCell;
  static constexpr double TimeStamp                  = 0.75;
  static constexpr double TimeStepSize               = 0.125;
};
TARGET_DECLARE_END

TARGET_DECLARE
struct exahype2::dg::unittests::RuntimeParameters final {};

/**
 * Evaluates terms that depend on the state and the normal, so a wrong offset changes the result.
 */
struct exahype2::dg::unittests::StubSolver final {
  using RuntimeParameters = exahype2::dg::unittests::RuntimeParameters;

  static constexpr int DGOrder                    = KernelTestSetup::NodesPerAxis - 1;
  static constexpr int NumberOfUnknowns           = KernelTestSetup::NumberOfUnknowns;
  static constexpr int NumberOfAuxiliaryVariables = KernelTestSetup::NumberOfAuxiliaryVariables;

  static INLINE_METHOD GPU_CALLABLE_METHOD void boundaryConditions(
    const double* NOALIAS                        insideState,
    double* NOALIAS                              outsideState,
    const tarch::la::Vector<DIMENSIONS, double>& position,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    int                                          normal,
    const RuntimeParameters&                     parameters
  );

  static INLINE_METHOD GPU_CALLABLE_METHOD double maxEigenvalue(
    const double* NOALIAS                        state,
    const tarch::la::Vector<DIMENSIONS, double>& position,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    int                                          normal,
    const RuntimeParameters&                     parameters
  );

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

  static INLINE_METHOD GPU_CALLABLE_METHOD void sourceTerm(
    const double* NOALIAS                        state,
    const tarch::la::Vector<DIMENSIONS, double>& position,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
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

  static INLINE_METHOD GPU_CALLABLE_METHOD void multiplyMaterialParameterMatrix(
    const double* NOALIAS                        state,
    const tarch::la::Vector<DIMENSIONS, double>& faceCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    int                                          normal,
    double* NOALIAS                              values,
    const RuntimeParameters&                     parameters
  );
};
TARGET_DECLARE_END

struct exahype2::dg::unittests::DeviceDeleter final {
  void operator()(void* data) const;
};

template <typename T>
class exahype2::dg::unittests::DeviceBuffer final {
public:
  INLINE_METHOD explicit DeviceBuffer(const std::vector<T>& hostData);
  DeviceBuffer(const DeviceBuffer& other)            = delete;
  DeviceBuffer(DeviceBuffer&& other)                 = delete;
  DeviceBuffer& operator=(const DeviceBuffer& other) = delete;
  DeviceBuffer& operator=(DeviceBuffer&& other)      = delete;
  ~DeviceBuffer()                                    = default;

  [[nodiscard]] INLINE_METHOD T* getData() const;
  INLINE_METHOD void copyBack(std::vector<T>& target) const;

private:
  const std::size_t                       _numberOfValues;
  const std::unique_ptr<T, DeviceDeleter> _data;
};

/**
 * Stores operator tables with distinct, non-symmetric entries, so an index mix-up does not cancel out.
 */
struct exahype2::dg::unittests::KernelOperators final {
  std::vector<double> quadraturePoints             = std::vector<double>(KernelTestSetup::NodesPerAxis);
  std::vector<double> leftFaceCoefficients         = std::vector<double>(KernelTestSetup::NodesPerAxis);
  std::vector<double> rightFaceCoefficients        = std::vector<double>(KernelTestSetup::NodesPerAxis);
  std::vector<double> derivativeOperator           = std::vector<double>(KernelTestSetup::EntriesPerOperator);
  std::vector<double> faceQuadratureWeights        = std::vector<double>(KernelTestSetup::NodesPerFace);
  std::vector<double> inverseCellQuadratureWeights = std::vector<double>(KernelTestSetup::NodesPerCell);

  KernelOperators();
};

struct exahype2::dg::unittests::BasisTableSet final {
  std::vector<double> quadraturePoints             = std::vector<double>(KernelTestSetup::NodesPerAxis);
  std::vector<double> quadratureWeights            = std::vector<double>(KernelTestSetup::NodesPerAxis);
  std::vector<double> inverseQuadratureWeights     = std::vector<double>(KernelTestSetup::NodesPerAxis);
  std::vector<double> cellQuadratureWeights        = std::vector<double>(KernelTestSetup::NodesPerCell);
  std::vector<double> inverseCellQuadratureWeights = std::vector<double>(KernelTestSetup::NodesPerCell);
  std::vector<double> stiffnessOperator            = std::vector<double>(KernelTestSetup::EntriesPerOperator);
  std::vector<double> stiffnessOperatorTransposed  = std::vector<double>(KernelTestSetup::EntriesPerOperator);
  std::vector<double> derivativeOperator           = std::vector<double>(KernelTestSetup::EntriesPerOperator);
  std::vector<double> inversePicardOperator        = std::vector<double>(KernelTestSetup::EntriesPerOperator);
  std::vector<double> leftFaceCoefficients         = std::vector<double>(KernelTestSetup::NodesPerAxis);
  std::vector<double> rightFaceCoefficients        = std::vector<double>(KernelTestSetup::NodesPerAxis);

  BasisTableSet();

  [[nodiscard]] exahype2::dg::BasisTables<double> getView() const;
};

class exahype2::dg::unittests::DeviceBasisTables final {
public:
  explicit DeviceBasisTables(const BasisTableSet& tables);
  DeviceBasisTables(const DeviceBasisTables& other)            = delete;
  DeviceBasisTables(DeviceBasisTables&& other)                 = delete;
  DeviceBasisTables& operator=(const DeviceBasisTables& other) = delete;
  DeviceBasisTables& operator=(DeviceBasisTables&& other)      = delete;
  ~DeviceBasisTables()                                         = default;

  [[nodiscard]] exahype2::dg::BasisTables<double> getView() const;

private:
  const DeviceBuffer<double> _quadraturePoints;
  const DeviceBuffer<double> _quadratureWeights;
  const DeviceBuffer<double> _inverseQuadratureWeights;
  const DeviceBuffer<double> _cellQuadratureWeights;
  const DeviceBuffer<double> _inverseCellQuadratureWeights;
  const DeviceBuffer<double> _stiffnessOperator;
  const DeviceBuffer<double> _stiffnessOperatorTransposed;
  const DeviceBuffer<double> _derivativeOperator;
  const DeviceBuffer<double> _inversePicardOperator;
  const DeviceBuffer<double> _leftFaceCoefficients;
  const DeviceBuffer<double> _rightFaceCoefficients;
};

struct exahype2::dg::unittests::CellChain final {
  std::vector<double>        cellCentres = std::vector<double>(KernelTestSetup::NumberOfCoordinates);
  std::vector<double>        cellSizes   = std::vector<double>(KernelTestSetup::NumberOfCoordinates);
  std::vector<std::uint64_t> faceIndices = std::vector<std::uint64_t>(KernelTestSetup::NumberOfFaceIndices);
  std::vector<std::uint64_t> workFaceIndices{};
  std::vector<std::uint8_t>  workFaceNumbers{};
  std::vector<std::uint64_t> workCellIndices{};
  int                        numberOfUniqueFaces{0};

  CellChain();

  [[nodiscard]] int getNumberOfWorkFaces() const;
  [[nodiscard]] int getNumberOfFaceStateValues() const;
  [[nodiscard]] int getNumberOfFaceFluxValues() const;
};

#include "unittests/exahype2/dg/KernelTestData.cpph"
