// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

namespace exahype::terms {
  template <typename SolverType>
  concept InitialisesPatches = requires {
    { SolverType::InitialisesPatches } -> std::convertible_to<bool>;
  } and static_cast<bool>(SolverType::InitialisesPatches);
} // namespace exahype::terms
