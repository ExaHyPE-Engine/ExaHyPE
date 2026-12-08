// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "NumberParsing.h"

/**
 * Returns the double of the whole text, or std::nullopt for any other text and out-of-range numbers.
 */
std::optional<double>
tarch::reader::parseDouble(const std::string_view text) {
#ifdef __cpp_lib_to_chars
  const char* const begin  = text.data();
  const char* const end    = begin + text.size();
  auto              result = 0.0;
  const auto        parsed = std::from_chars(begin, end, result);
  if (parsed.ec != std::errc{} or parsed.ptr != end) {
    return std::nullopt;
  }
  return result;
#else
  if (text.starts_with('+')) {
    return std::nullopt;
  }
  std::istringstream stream{std::string(text)};
  stream.imbue(std::locale::classic());
  auto        result = 0.0;
  std::fenv_t environment{};
  std::feholdexcept(&environment);
  stream >> std::noskipws >> result;
  std::fesetenv(&environment);
  if (stream.fail() or stream.peek() != std::istringstream::traits_type::eof()) {
    return std::nullopt;
  }
  return result;
#endif
}
