// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "tarch/EnvironmentVariables.h"

#include "tarch/testing/UnitTest.h"

namespace {
  constexpr const char* VariableName = "PEANO_ENVIRONMENT_VARIABLES_TEST";
} // namespace

UNIT_TEST("An environment variable returns its latest value") {
  GIVEN("An unset variable") {
    tarch::removeEnvironmentVariable(VariableName);

    WHEN("The process sets the variable twice") {
      tarch::setEnvironmentVariable(VariableName, "first value");
      const std::string firstValue = tarch::getEnvironmentVariable(VariableName).value_or("unset");
      tarch::setEnvironmentVariable(VariableName, "second value");
      const std::string secondValue = tarch::getEnvironmentVariable(VariableName).value_or("unset");
      tarch::removeEnvironmentVariable(VariableName);

      THEN("Each read returns the latest value") {
        VALIDATE_EQUALS(firstValue, std::string("first value"));
        VALIDATE_EQUALS(secondValue, std::string("second value"));
      }
    }
  }
}

UNIT_TEST("A removed environment variable reads as unset") {
  GIVEN("A set variable") {
    tarch::setEnvironmentVariable(VariableName, "value");

    WHEN("The process removes the variable") {
      tarch::removeEnvironmentVariable(VariableName);
      const bool stillSet = tarch::getEnvironmentVariable(VariableName).has_value();

      THEN("A read returns std::nullopt") { VALIDATE(not stillSet); }
    }
  }
}
