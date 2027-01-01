// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/la/Matrix.h"
#include "tarch/la/Vector.h"

TARGET_DECLARE
namespace tarch::la {
  template <int Rows, int Cols, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr Scalar sum(const tarch::la::Matrix<Rows, Cols, Scalar>& matrix);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr Scalar sum(const tarch::la::Matrix<2, 2, Scalar>& matrix);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr Scalar sum(const tarch::la::Matrix<3, 3, Scalar>& matrix);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr Scalar sum(const tarch::la::Matrix<4, 4, Scalar>& matrix);

  template <int Rows, int Cols, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Matrix<Cols, Rows, Scalar> transpose(
    const tarch::la::Matrix<Rows, Cols, Scalar>& matrix
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Matrix<2, 2, Scalar> transpose(
    const tarch::la::Matrix<2, 2, Scalar>& matrix
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Matrix<3, 3, Scalar> transpose(
    const tarch::la::Matrix<3, 3, Scalar>& matrix
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Matrix<4, 4, Scalar> transpose(
    const tarch::la::Matrix<4, 4, Scalar>& matrix
  );

  template <int Rows, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Matrix<Rows, Rows, Scalar> identity();

  template <int Rows, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Vector<Rows, Scalar> getDiagonal(
    const tarch::la::Matrix<Rows, Rows, Scalar>& matrix
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Vector<2, Scalar> getDiagonal(
    const tarch::la::Matrix<2, 2, Scalar>& matrix
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Vector<3, Scalar> getDiagonal(
    const tarch::la::Matrix<3, 3, Scalar>& matrix
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Vector<4, Scalar> getDiagonal(
    const tarch::la::Matrix<4, 4, Scalar>& matrix
  );

  template <int Rows, int Cols, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Vector<Cols, Scalar> getRow(
    const tarch::la::Matrix<Rows, Cols, Scalar>& matrix,
    int                                          rowIndex
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Vector<2, Scalar> getRow(
    const tarch::la::Matrix<2, 2, Scalar>& matrix,
    int                                    rowIndex
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Vector<3, Scalar> getRow(
    const tarch::la::Matrix<3, 3, Scalar>& matrix,
    int                                    rowIndex
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Vector<4, Scalar> getRow(
    const tarch::la::Matrix<4, 4, Scalar>& matrix,
    int                                    rowIndex
  );

  template <int Rows, int Cols, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Vector<Rows, Scalar> getColumn(
    const tarch::la::Matrix<Rows, Cols, Scalar>& matrix,
    int                                          colIndex
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Vector<2, Scalar> getColumn(
    const tarch::la::Matrix<2, 2, Scalar>& matrix,
    int                                    colIndex
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Vector<3, Scalar> getColumn(
    const tarch::la::Matrix<3, 3, Scalar>& matrix,
    int                                    colIndex
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Vector<4, Scalar> getColumn(
    const tarch::la::Matrix<4, 4, Scalar>& matrix,
    int                                    colIndex
  );

  template <int Rows, int Cols, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Matrix<Rows, Cols, Scalar> invertEntries(
    const tarch::la::Matrix<Rows, Cols, Scalar>& matrix
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Matrix<2, 2, Scalar> invertEntries(
    const tarch::la::Matrix<2, 2, Scalar>& matrix
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Matrix<3, 3, Scalar> invertEntries(
    const tarch::la::Matrix<3, 3, Scalar>& matrix
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Matrix<4, 4, Scalar> invertEntries(
    const tarch::la::Matrix<4, 4, Scalar>& matrix
  );

  template <int Rows, int Cols, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar frobeniusNorm(const tarch::la::Matrix<Rows, Cols, Scalar>& matrix);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar frobeniusNorm(const tarch::la::Matrix<2, 2, Scalar>& matrix);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar frobeniusNorm(const tarch::la::Matrix<3, 3, Scalar>& matrix);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar frobeniusNorm(const tarch::la::Matrix<4, 4, Scalar>& matrix);

  template <int Rows, int Cols, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar elementMax(const tarch::la::Matrix<Rows, Cols, Scalar>& matrix);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar elementMax(const tarch::la::Matrix<2, 2, Scalar>& matrix);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar elementMax(const tarch::la::Matrix<3, 3, Scalar>& matrix);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar elementMax(const tarch::la::Matrix<4, 4, Scalar>& matrix);

  template <int Rows, int Cols, typename Scalar>
  INLINE_METHOD std::ostream& operator<<(std::ostream& os, const tarch::la::Matrix<Rows, Cols, Scalar>& matrix);
} // namespace tarch::la
TARGET_DECLARE_END

#include "tarch/la/MatrixOperations.cpph"
