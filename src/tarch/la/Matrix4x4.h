// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

TARGET_DECLARE
template <typename Scalar>
class alignas(16) tarch::la::Matrix<4, 4, Scalar> final {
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
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Matrix<4, 4, NewScalarType> convertScalar() const;

  INLINE_METHOD GPU_CALLABLE_METHOD constexpr Scalar* getData();
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr const Scalar* getData() const;

private:
  Scalar _values[16]{};
};
TARGET_DECLARE_END

#include "tarch/la/Matrix4x4.cpph"
