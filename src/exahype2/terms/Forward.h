// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "exahype2/terms/BoundaryConditions.h"
#include "exahype2/terms/DiffusiveSourceTerm.h"
#include "exahype2/terms/DmpObservables.h"
#include "exahype2/terms/DmpRelaxationParameter.h"
#include "exahype2/terms/Flux.h"
#include "exahype2/terms/MaxEigenvalue.h"
#include "exahype2/terms/NonconservativeProduct.h"
#include "exahype2/terms/PhysicalAdmissibility.h"
#include "exahype2/terms/ReconstructionSupport.h"
#include "exahype2/terms/ReconstructionWeights.h"
#include "exahype2/terms/RiemannSolver.h"
#include "exahype2/terms/SourceTerm.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/la/Vector.h"

namespace exahype2::terms {
  template <typename Derived>
  struct Forward;
} // namespace exahype2::terms

TARGET_DECLARE
/**
 * Forwards PDE terms of Derived under the same names, each constrained to exist only when Derived
 * provides it. Adaptors inherit privately or protectedly from Forward and expose the subset of
 * terms they need via using-declarations.
 */
template <typename Derived>
struct exahype2::terms::Forward {
  template <typename Precision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void boundaryConditions(
    const Precision*                             inside,
    Precision*                                   outside,
    const tarch::la::Vector<DIMENSIONS, double>& x,
    const tarch::la::Vector<DIMENSIONS, double>& h,
    double                                       t,
    int                                          normal,
    const typename Derived::RuntimeParameters&   parameters
  )
    requires exahype2::terms::HasBoundaryConditions<Derived, Precision>
  {
    Derived::boundaryConditions(inside, outside, x, h, t, normal, parameters);
  }

  template <typename Precision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void flux(
    const Precision*                             Q,
    const tarch::la::Vector<DIMENSIONS, double>& x,
    const tarch::la::Vector<DIMENSIONS, double>& h,
    double                                       t,
    double                                       dt,
    int                                          normal,
    Precision*                                   F,
    const typename Derived::RuntimeParameters&   parameters
  )
    requires exahype2::terms::HasFlux<Derived, Precision>
  {
    Derived::flux(Q, x, h, t, dt, normal, F, parameters);
  }

  template <typename Precision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void nonconservativeProduct(
    const Precision*                             Q,
    const Precision*                             deltaQ,
    const tarch::la::Vector<DIMENSIONS, double>& x,
    const tarch::la::Vector<DIMENSIONS, double>& h,
    double                                       t,
    double                                       dt,
    int                                          normal,
    Precision*                                   BTimesDeltaQ,
    const typename Derived::RuntimeParameters&   parameters
  )
    requires exahype2::terms::HasNonconservativeProduct<Derived, Precision>
  {
    Derived::nonconservativeProduct(Q, deltaQ, x, h, t, dt, normal, BTimesDeltaQ, parameters);
  }

  template <typename Precision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void sourceTerm(
    const Precision*                             Q,
    const tarch::la::Vector<DIMENSIONS, double>& x,
    const tarch::la::Vector<DIMENSIONS, double>& h,
    double                                       t,
    double                                       dt,
    Precision*                                   S,
    const typename Derived::RuntimeParameters&   parameters
  )
    requires exahype2::terms::HasSourceTerm<Derived, Precision>
  {
    Derived::sourceTerm(Q, x, h, t, dt, S, parameters);
  }

  template <typename Precision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void diffusiveSourceTerm(
    const Precision*                             Q,
    const Precision*                             deltaQ,
    const tarch::la::Vector<DIMENSIONS, double>& x,
    const tarch::la::Vector<DIMENSIONS, double>& h,
    double                                       t,
    double                                       dt,
    Precision*                                   S,
    const typename Derived::RuntimeParameters&   parameters
  )
    requires exahype2::terms::HasDiffusiveSourceTerm<Derived, Precision>
  {
    Derived::diffusiveSourceTerm(Q, deltaQ, x, h, t, dt, S, parameters);
  }

  template <typename Precision>
  static INLINE_METHOD GPU_CALLABLE_METHOD double maxEigenvalue(
    const Precision*                             Q,
    const tarch::la::Vector<DIMENSIONS, double>& x,
    const tarch::la::Vector<DIMENSIONS, double>& h,
    double                                       t,
    double                                       dt,
    int                                          normal,
    const typename Derived::RuntimeParameters&   parameters
  )
    requires exahype2::terms::HasMaxEigenvalue<Derived, Precision>
  {
    return Derived::maxEigenvalue(Q, x, h, t, dt, normal, parameters);
  }

  template <typename Precision>
  static INLINE_METHOD GPU_CALLABLE_METHOD double solveRiemannProblem(
    const Precision*                             QL,
    const Precision*                             QR,
    const tarch::la::Vector<DIMENSIONS, double>& x,
    const tarch::la::Vector<DIMENSIONS, double>& h,
    double                                       t,
    double                                       dt,
    int                                          normal,
    bool                                         isBoundaryFace,
    int                                          faceIndex,
    Precision*                                   FL,
    Precision*                                   FR,
    const typename Derived::RuntimeParameters&   parameters
  )
    requires exahype2::terms::HasRiemannSolver<Derived, Precision>
  {
    return Derived::solveRiemannProblem(QL, QR, x, h, t, dt, normal, isBoundaryFace, faceIndex, FL, FR, parameters);
  }

  template <typename Precision>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD bool isPhysicallyAdmissible(
    const Precision*                             Q,
    int                                          numberOfStates,
    const tarch::la::Vector<DIMENSIONS, double>& x,
    const tarch::la::Vector<DIMENSIONS, double>& h,
    const typename Derived::RuntimeParameters&   parameters
  )
    requires exahype2::terms::HasPhysicalAdmissibility<Derived, Precision>
  {
    return Derived::isPhysicallyAdmissible(Q, numberOfStates, x, h, parameters);
  }

  template <typename Precision>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD bool supportsHighOrderReconstruction(
    const Precision*                             Q,
    const tarch::la::Vector<DIMENSIONS, double>& x,
    const tarch::la::Vector<DIMENSIONS, double>& h,
    const typename Derived::RuntimeParameters&   parameters
  )
    requires exahype2::terms::HasReconstructionSupport<Derived, Precision>
  {
    return Derived::supportsHighOrderReconstruction(Q, x, h, parameters);
  }

  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD int reconstructionWeightsOf(int entry)
    requires exahype2::terms::HasReconstructionWeights<Derived>
  {
    return Derived::reconstructionWeightsOf(entry);
  }

  template <typename Precision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void mapDmpObservables(
    Precision* const NOALIAS                     observables,
    const Precision* const NOALIAS               Q,
    const typename Derived::RuntimeParameters&   parameters
  )
    requires exahype2::terms::HasDmpObservables<Derived, Precision>
  {
    Derived::mapDmpObservables(observables, Q, parameters);
  }

  template <typename Precision>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD Precision dmpRelaxationParameter(
    int                                          observable,
    Precision                                    specifiedRelaxationParameter,
    const typename Derived::RuntimeParameters&   parameters
  )
    requires exahype2::terms::HasDmpRelaxationParameter<Derived, Precision>
  {
    return Derived::dmpRelaxationParameter(observable, specifiedRelaxationParameter, parameters);
  }
};
TARGET_DECLARE_END
