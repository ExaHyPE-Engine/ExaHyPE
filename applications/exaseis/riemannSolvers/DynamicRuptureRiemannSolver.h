// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "ElasticRiemannSolver.h"

#include "tarch/accelerator/CompileTarget.h"
#include "tarch/la/Vector.h"

namespace applications::exaseis {
  struct FaultPlane;

  template <typename Value>
  INLINE_METHOD GPU_CALLABLE_METHOD Value getBoxcar(double coordinate, Value halfWidth);

  template <typename Shortcuts, typename Value>
  INLINE_METHOD GPU_CALLABLE_METHOD Value getFrictionalStrength(
    Value         normalStress,
    Value         slip,
    const Value*  Q,
    const double* x,
    double        t
  );

  template <typename Shortcuts, typename Value>
  INLINE_METHOD GPU_CALLABLE_METHOD void solveFaultInterface(
    const Value*                                                leftData,
    const Value*                                                rightData,
    const applications::exaseis::FaceNodeSide<Value>& left,
    const applications::exaseis::FaceNodeSide<Value>& right,
    double                                                      t,
    applications::exaseis::InterfaceValues<Value>&    leftInterface,
    applications::exaseis::InterfaceValues<Value>&    rightInterface
  );

  template <
    typename Shortcuts,
    typename Value,
    int NodesPerAxis,
    int NumberOfUnknowns,
    int NumberOfData,
    int FreeSurfaceFace
  >
  INLINE_METHOD GPU_CALLABLE_METHOD double solveDynamicRuptureRiemannProblem(
    const Value* QL,
    const Value* QR,
    double       t,
    int          normal,
    bool         isBoundaryFace,
    bool         isFaultFace,
    int          faceIndex,
    Value*       FL,
    Value*       FR
  );
} // namespace applications::exaseis

/**
 * The fault lies orthogonal to the axis normal at position along that axis, in mesh coordinates.
 */
struct applications::exaseis::FaultPlane final {
  int    normal{0};
  double position{0.0};

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD bool containsFace(
    const tarch::la::Vector<DIMENSIONS, double>& faceCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    int                                          faceNormal
  ) const;
};

#include "DynamicRuptureRiemannSolver.cpph"
