// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "EnvironmentVariables.h"

std::optional<std::string>
tarch::getEnvironmentVariable(const char* const name) {
#if defined(_WIN32)
  char*       value  = nullptr;
  std::size_t length = 0;
  if (_dupenv_s(&value, &length, name) != 0 or value == nullptr) {
    return std::nullopt;
  }
  const std::unique_ptr<char, decltype(&std::free)> copy(value, &std::free);
  return std::string(value);
#else
  const char* const value = std::getenv(name); // NOLINT(concurrency-mt-unsafe)
  if (value == nullptr) {
    return std::nullopt;
  }
  return std::string(value);
#endif
}

void
tarch::setEnvironmentVariable(const char* const name, const char* const value) {
#if defined(_WIN32)
  _putenv_s(name, value);
#else
  setenv(name, value, 1); // NOLINT(concurrency-mt-unsafe)
#endif
}

void
tarch::removeEnvironmentVariable(const char* const name) {
#if defined(_WIN32)
  // Passes an empty value, because it removes the variable on Windows.
  _putenv_s(name, "");
#else
  unsetenv(name); // NOLINT(concurrency-mt-unsafe)
#endif
}
