// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "tarch/plotter/FileWriter.h"

#include "tarch/testing/UnitTest.h"

UNIT_TEST("Every time stamp reads back as the same double") {
  GIVEN("Seven time stamps from zero to a million, among them a third, two a quarter apart and 1e-300") {
    static constexpr std::array<double, 7>
      TimeStamps{0.0, 0.1, 1.0 / 3.0, 1000000.25, 1000000.5, 1.0e-300, 12345.678901234567};

    WHEN("The test writes every time stamp as an exact text") {
      std::vector<std::string> texts;
      for (const double timeStamp : TimeStamps) {
        texts.push_back(tarch::plotter::getExactTimeStamp(timeStamp));
      }

      THEN("Every text reads back as its time stamp, 0.1 reads 0.1 and the two texts a quarter apart differ") {
        for (std::size_t index = 0; index < TimeStamps.size(); index++) {
          VALIDATE_EQUALS(std::stod(texts[index]), TimeStamps[index], texts[index]);
        }
        VALIDATE_EQUALS(texts[1], std::string("0.1"));
        VALIDATE(texts[3] != texts[4], texts[3], texts[4]);
      }
    }
  }
}
