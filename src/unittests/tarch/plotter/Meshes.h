// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

namespace tarch::plotter {
  struct Mesh;
} // namespace tarch::plotter

namespace tarch::plotter::unittests {
  void appendUnitSquares(tarch::plotter::Mesh& mesh, double x, int numberOfSquares);
  void appendUnitCube(tarch::plotter::Mesh& mesh, double x);
} // namespace tarch::plotter::unittests
