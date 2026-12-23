// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "tarch/reader/NumberParsing.h"

#include "tarch/testing/UnitTest.h"

UNIT_TEST("A whole text in decimal notation parses to the double of the same literal") {
  GIVEN("A fraction, a negative number with an exponent and the largest double") {
    WHEN("The parser converts each text") {
      const auto fraction      = tarch::reader::parseDouble("0.1");
      const auto withExponent  = tarch::reader::parseDouble("-2.25e3");
      const auto largestDouble = tarch::reader::parseDouble("1.7976931348623157e308");

      THEN("Each result equals the double of the literal") {
        VALIDATE(fraction.has_value());
        VALIDATE(withExponent.has_value());
        VALIDATE(largestDouble.has_value());
        VALIDATE_EQUALS(*fraction, 0.1);
        VALIDATE_EQUALS(*withExponent, -2250.0);
        VALIDATE_EQUALS(*largestDouble, std::numeric_limits<double>::max());
      }
    }
  }
}

UNIT_TEST("The parser rejects text around a number, a leading plus sign and numbers beyond the range of a double") {
  GIVEN("Empty text, whitespace around a number, a plus sign, a cut exponent, a word and out-of-range numbers") {
    const std::array<std::string, 10> texts = {"", " 1", "1 ", "+1", "1e", "-", "one", "1e309", "-1e309", "1e-400"};

    WHEN("The parser converts each text") {
      std::array<bool, texts.size()> parsed{};
      for (std::size_t i = 0; i < texts.size(); ++i) {
        parsed[i] = tarch::reader::parseDouble(texts[i]).has_value();
      }

      THEN("The parser returns an empty result for each text") {
        for (std::size_t i = 0; i < texts.size(); ++i) {
          VALIDATE(not parsed[i], texts[i]);
        }
      }
    }
  }
}
