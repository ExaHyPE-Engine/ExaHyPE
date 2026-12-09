// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "exahype2/terms/Forward.h"
#include "tarch/accelerator/CompileTarget.h"

namespace exahype2::fv::ader {
  template <typename SolverType, typename Reconstruction, int Unknowns, int Auxiliary>
  struct PredictorTerms;
} // namespace exahype2::fv::ader

TARGET_DECLARE
/**
 * Presents the PDE terms of the finite-volume solver SolverType to the space-time predictor of
 * ADER-DG, which evolves the polynomial of degree DGOrder that Reconstruction yields per volume.
 * The finite-volume update reads only the faces and the source of a prediction, so the predictor
 * skips the derivative of the time-averaged flux.
 */
template <typename SolverType, typename Reconstruction, int Unknowns, int Auxiliary>
struct exahype2::fv::ader::PredictorTerms : private exahype2::terms::Forward<SolverType> {
private:
  using ForwardTerms = exahype2::terms::Forward<SolverType>;

public:
  static constexpr int DGOrder                    = Reconstruction::Basis::NumberOfNodes - 1;
  static constexpr int NumberOfUnknowns           = Unknowns;
  static constexpr int NumberOfAuxiliaryVariables = Auxiliary;

  static constexpr bool DifferentiatesTimeAveragedFlux = false;

  using RuntimeParameters = typename SolverType::RuntimeParameters;

  using ForwardTerms::diffusiveSourceTerm;
  using ForwardTerms::flux;
  using ForwardTerms::nonconservativeProduct;
  using ForwardTerms::sourceTerm;
};
TARGET_DECLARE_END
