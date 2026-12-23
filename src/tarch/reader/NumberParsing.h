// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

namespace tarch::reader {
  [[nodiscard]] std::optional<double> parseDouble(std::string_view text);
} // namespace tarch::reader
