// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/la/Matrix.h"

TARGET_DECLARE
namespace tarch::la {
  template <int Rows, int Cols, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Matrix<Rows, Cols, Scalar>& operator*=(
    tarch::la::Matrix<Rows, Cols, Scalar>& matrix,
    const Scalar&                          scalar
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Matrix<2, 2, Scalar>& operator*=(
    tarch::la::Matrix<2, 2, Scalar>& matrix,
    const Scalar&                    scalar
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Matrix<3, 3, Scalar>& operator*=(
    tarch::la::Matrix<3, 3, Scalar>& matrix,
    const Scalar&                    scalar
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Matrix<4, 4, Scalar>& operator*=(
    tarch::la::Matrix<4, 4, Scalar>& matrix,
    const Scalar&                    scalar
  );

  template <int Rows, int Cols, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Matrix<Rows, Cols, Scalar> operator*(
    const tarch::la::Matrix<Rows, Cols, Scalar>& matrix,
    const Scalar&                                scalar
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Matrix<2, 2, Scalar> operator*(
    const tarch::la::Matrix<2, 2, Scalar>& matrix,
    const Scalar&                          scalar
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Matrix<3, 3, Scalar> operator*(
    const tarch::la::Matrix<3, 3, Scalar>& matrix,
    const Scalar&                          scalar
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Matrix<4, 4, Scalar> operator*(
    const tarch::la::Matrix<4, 4, Scalar>& matrix,
    const Scalar&                          scalar
  );

  template <int Rows, int Cols, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Matrix<Rows, Cols, Scalar> operator*(
    const Scalar&                                scalar,
    const tarch::la::Matrix<Rows, Cols, Scalar>& matrix
  );
} // namespace tarch::la
TARGET_DECLARE_END

#include "tarch/la/MatrixScalarOperations.cpph"
