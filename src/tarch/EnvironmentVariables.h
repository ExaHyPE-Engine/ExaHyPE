// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

namespace tarch {
  std::optional<std::string> getEnvironmentVariable(const char* name);
  void setEnvironmentVariable(const char* name, const char* value);
  void removeEnvironmentVariable(const char* name);
} // namespace tarch
