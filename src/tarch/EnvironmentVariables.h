// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

namespace tarch {
  std::optional<std::string> getEnvironmentVariable(const char* name);
  void setEnvironmentVariable(const char* name, const char* value);
  void removeEnvironmentVariable(const char* name);
} // namespace tarch
