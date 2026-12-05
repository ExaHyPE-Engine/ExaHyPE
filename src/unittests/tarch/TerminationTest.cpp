// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "tarch/Termination.h"

#include "tarch/testing/UnitTest.h"

UNIT_TEST("The description of an exception contains its message and reports an unknown type or a missing exception") {
  GIVEN("A runtime error with a message, an integer thrown as an exception and an empty exception pointer") {
    const std::exception_ptr runtimeError = std::make_exception_ptr(std::runtime_error("The file is missing."));
    const std::exception_ptr integer      = std::make_exception_ptr(42);
    const std::exception_ptr empty;

    WHEN("The function describes the three exceptions") {
      const std::string descriptionOfRuntimeError = tarch::getDescriptionOfException(runtimeError);
      const std::string descriptionOfInteger      = tarch::getDescriptionOfException(integer);
      const std::string descriptionOfEmpty        = tarch::getDescriptionOfException(empty);

      THEN("The first description ends with the message and the other two report their case") {
        VALIDATE_EQUALS(
          descriptionOfRuntimeError,
          std::string("An uncaught exception ends the program: The file is missing.")
        );
        VALIDATE_EQUALS(
          descriptionOfInteger,
          std::string("An uncaught exception of an unknown type ends the program.")
        );
        VALIDATE_EQUALS(descriptionOfEmpty, std::string("std::terminate() ends the program without an exception."));
      }
    }
  }
}

UNIT_TEST("A second installation keeps the terminate handler that tarch::init() installed") {
  GIVEN("The terminate handler of the running test program") {
    const std::terminate_handler handlerOfInit = std::get_terminate();

    WHEN("The test installs the terminate handler again") {
      tarch::installTerminateHandler();

      THEN("The terminate handler is unchanged") { VALIDATE(std::get_terminate() == handlerOfInit); }
    }
  }
}
