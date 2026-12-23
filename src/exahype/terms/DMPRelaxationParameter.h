// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

namespace exahype::terms {
  template <typename SolverType, typename Precision>
  concept HasDMPRelaxationParameter = requires(
    const int                                     observable,
    const Precision                               specifiedRelaxationParameter,
    const typename SolverType::RuntimeParameters& parameters
  ) {
    {
      SolverType::dmpRelaxationParameter(observable, specifiedRelaxationParameter, parameters)
    } -> std::same_as<Precision>;
  };
} // namespace exahype::terms
