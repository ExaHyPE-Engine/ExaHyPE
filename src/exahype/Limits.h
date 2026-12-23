// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

namespace exahype {
  struct Limits;
} // namespace exahype

/**
 * Time and mesh bounds of one solver. A fixed time step size scales with the smallest mesh width
 * divided by maxAdmissibleMeshWidth.
 */
struct exahype::Limits final {
  double terminalTime{std::numeric_limits<double>::max()};
  double minAdmissiblePatchSize{0.0};
  double maxAdmissiblePatchSize{std::numeric_limits<double>::max()};
  double maxAdmissibleMeshWidth{std::numeric_limits<double>::max()};
};
