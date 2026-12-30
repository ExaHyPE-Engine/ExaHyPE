// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

namespace exahype2 {
  struct Limits;
} // namespace exahype2

struct exahype2::Limits final {
  double endTime{std::numeric_limits<double>::max()};
  double minAdmissibleCellSize{0.0};
  double maxAdmissibleCellSize{std::numeric_limits<double>::max()};
  double maxAdmissibleMeshSize{std::numeric_limits<double>::max()};
};
