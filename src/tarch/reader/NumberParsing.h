// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

namespace tarch::reader {
  [[nodiscard]] std::optional<double> parseDouble(std::string_view text);
} // namespace tarch::reader
