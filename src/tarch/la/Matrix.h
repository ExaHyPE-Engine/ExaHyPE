// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/Assertions.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/la/ScalarOperations.h"

TARGET_DECLARE
namespace tarch::la {
  template <int Rows, int Cols, typename Scalar>
  class Matrix;

  template <int Rows, int Cols, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD tarch::la::Matrix<Rows, Cols, Scalar> buildMatrix(const Scalar* values);
} // namespace tarch::la

/**
 * Stores a small matrix of a fixed size in row-major order, on the CPU and on the GPU.
 */
template <int Rows, int Cols, typename Scalar>
class tarch::la::Matrix final {
public:
  Matrix() = default;
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr Matrix(const Scalar& initialValue);
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr Matrix(std::initializer_list<Scalar> values);

  INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getNumberOfRows() const;
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getNumberOfColumns() const;
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getSize() const;
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr Scalar& operator()(int rowIndex, int colIndex);
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr const Scalar& operator()(int rowIndex, int colIndex) const;

  INLINE_METHOD std::string toString() const;

  template <typename NewScalarType>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Matrix<Rows, Cols, NewScalarType> convertScalar() const;

  INLINE_METHOD GPU_CALLABLE_METHOD constexpr Scalar* getData();
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr const Scalar* getData() const;

private:
  Scalar _values[Rows * Cols]{};
};
TARGET_DECLARE_END

#include "tarch/la/Matrix.cpph"
#include "tarch/la/Matrix2x2.h"
#include "tarch/la/Matrix3x3.h"
#include "tarch/la/Matrix4x4.h"
#include "tarch/la/MatrixMatrixOperations.h"
#include "tarch/la/MatrixOperations.h"
#include "tarch/la/MatrixScalarOperations.h"
#include "tarch/la/MatrixVectorOperations.h"
