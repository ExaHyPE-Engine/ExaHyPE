// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/la/Vector.h"

TARGET_DECLARE
template <int Size, typename Scalar>
std::string toString(const tarch::la::Vector<Size, Scalar>& vector);

namespace tarch::la {
  template <int Size, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar norm1(const tarch::la::Vector<Size, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar norm1(const tarch::la::Vector<2, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar norm1(const tarch::la::Vector<3, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar norm1(const tarch::la::Vector<4, Scalar>& vector);

  template <int Size, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar norm2(const tarch::la::Vector<Size, Scalar>& vector);

  template <int Size, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar norm2Squared(const tarch::la::Vector<Size, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar norm2Squared(const tarch::la::Vector<2, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar norm2Squared(const tarch::la::Vector<3, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar norm2Squared(const tarch::la::Vector<4, Scalar>& vector);

  template <int Size, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar normMax(const tarch::la::Vector<Size, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar normMax(const tarch::la::Vector<2, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar normMax(const tarch::la::Vector<3, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar normMax(const tarch::la::Vector<4, Scalar>& vector);

  template <int Size, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD tarch::la::Vector<Size, Scalar> abs(const tarch::la::Vector<Size, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD tarch::la::Vector<2, Scalar> abs(const tarch::la::Vector<2, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD tarch::la::Vector<3, Scalar> abs(const tarch::la::Vector<3, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD tarch::la::Vector<4, Scalar> abs(const tarch::la::Vector<4, Scalar>& vector);

  template <int Size, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar sum(const tarch::la::Vector<Size, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar sum(const tarch::la::Vector<2, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar sum(const tarch::la::Vector<3, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar sum(const tarch::la::Vector<4, Scalar>& vector);

  template <int Size, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar volume(const tarch::la::Vector<Size, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar volume(const tarch::la::Vector<2, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar volume(const tarch::la::Vector<3, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar volume(const tarch::la::Vector<4, Scalar>& vector);

  template <int Size, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD bool allEntriesAreTheSame(const tarch::la::Vector<Size, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD bool allEntriesAreTheSame(const tarch::la::Vector<2, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD bool allEntriesAreTheSame(const tarch::la::Vector<3, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD bool allEntriesAreTheSame(const tarch::la::Vector<4, Scalar>& vector);

  template <int Size, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar average(const tarch::la::Vector<Size, Scalar>& vector);

  template <int Size, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD int indexMax(const tarch::la::Vector<Size, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD int indexMax(const tarch::la::Vector<2, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD int indexMax(const tarch::la::Vector<3, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD int indexMax(const tarch::la::Vector<4, Scalar>& vector);

  template <int Size, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD int indexMin(const tarch::la::Vector<Size, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD int indexMin(const tarch::la::Vector<2, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD int indexMin(const tarch::la::Vector<3, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD int indexMin(const tarch::la::Vector<4, Scalar>& vector);

  template <int Size, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar max(const tarch::la::Vector<Size, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar max(const tarch::la::Vector<2, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar max(const tarch::la::Vector<3, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar max(const tarch::la::Vector<4, Scalar>& vector);

  template <int Size, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar maxAbs(const tarch::la::Vector<Size, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar maxAbs(const tarch::la::Vector<2, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar maxAbs(const tarch::la::Vector<3, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar maxAbs(const tarch::la::Vector<4, Scalar>& vector);

  template <int Size, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar min(const tarch::la::Vector<Size, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar min(const tarch::la::Vector<2, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar min(const tarch::la::Vector<3, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD Scalar min(const tarch::la::Vector<4, Scalar>& vector);

  template <int Size, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD tarch::la::Vector<Size, Scalar> invertEntries(
    const tarch::la::Vector<Size, Scalar>& vector
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD tarch::la::Vector<2, Scalar> invertEntries(
    const tarch::la::Vector<2, Scalar>& vector
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD tarch::la::Vector<3, Scalar> invertEntries(
    const tarch::la::Vector<3, Scalar>& vector
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD tarch::la::Vector<4, Scalar> invertEntries(
    const tarch::la::Vector<4, Scalar>& vector
  );

  template <int Size, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD bool contains(const tarch::la::Vector<Size, Scalar>& vector, const Scalar& value);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD bool contains(const tarch::la::Vector<2, Scalar>& vector, const Scalar& value);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD bool contains(const tarch::la::Vector<3, Scalar>& vector, const Scalar& value);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD bool contains(const tarch::la::Vector<4, Scalar>& vector, const Scalar& value);

  template <int Size, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD int count(const tarch::la::Vector<Size, Scalar>& vector, const Scalar& value);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD int count(const tarch::la::Vector<2, Scalar>& vector, const Scalar& value);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD int count(const tarch::la::Vector<3, Scalar>& vector, const Scalar& value);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD int count(const tarch::la::Vector<4, Scalar>& vector, const Scalar& value);

  template <int Size, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD tarch::la::Vector<Size, Scalar> floor(
    const tarch::la::Vector<Size, Scalar>& vector
  );

  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD tarch::la::Vector<2, Scalar> floor(const tarch::la::Vector<2, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD tarch::la::Vector<3, Scalar> floor(const tarch::la::Vector<3, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD tarch::la::Vector<4, Scalar> floor(const tarch::la::Vector<4, Scalar>& vector);

  template <int Size, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD int isEntryNaN(const tarch::la::Vector<Size, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD int isEntryNaN(const tarch::la::Vector<2, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD int isEntryNaN(const tarch::la::Vector<3, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD int isEntryNaN(const tarch::la::Vector<4, Scalar>& vector);

  template <int Size, typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD int isEntryFinite(const tarch::la::Vector<Size, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD int isEntryFinite(const tarch::la::Vector<2, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD int isEntryFinite(const tarch::la::Vector<3, Scalar>& vector);
  template <typename Scalar>
  INLINE_METHOD GPU_CALLABLE_METHOD int isEntryFinite(const tarch::la::Vector<4, Scalar>& vector);
} // namespace tarch::la

template <int Size, typename Scalar>
INLINE_METHOD std::ostream& operator<<(std::ostream& os, const tarch::la::Vector<Size, Scalar>& vector);
TARGET_DECLARE_END

#include "tarch/la/VectorOperations.cpph"
