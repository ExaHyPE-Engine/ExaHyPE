// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "tarch/instrumentation/FileSink.h"

#include "tarch/mpi/Collectives.h"
#include "tarch/mpi/Rank.h"
#include "tarch/testing/UnitTest.h"

#include <mpi.h>

UNIT_TEST("The log file contains the lines of the global master and one line of every other rank") {
  GIVEN("The file sink and the name of a log file in the test directory") {
    const auto&       rank          = tarch::mpi::Rank::getInstance();
    const int         numberOfRanks = rank.getNumberOfRanks();
    const MPI_Comm    communicator  = rank.getCommunicator();
    const std::string fileName      = (tarch::testing::getWritableTestDirectory() / "FileSinkTest.log").string();
    auto&             sink          = tarch::instrumentation::FileSink::getInstance();

    WHEN("The global master opens the file and writes two lines and then every other rank opens it and writes one") {
      if (rank.isGlobalMaster()) {
        sink.setOutputFile(fileName, true);
        sink.write("first line of the global master\n");
        sink.write("second line of the global master\n");
        sink.close();
      }
      tarch::mpi::barrier(communicator);
      if (not rank.isGlobalMaster()) {
        sink.setOutputFile(fileName, false);
        sink.write("line of rank " + std::to_string(rank.getRank()) + "\n");
        sink.close();
      }
      tarch::mpi::barrier(communicator);

      std::vector<std::string> lines;
      if (rank.isGlobalMaster()) {
        std::ifstream file(fileName);
        for (std::string line; std::getline(file, line);) {
          lines.push_back(line);
        }
        file.close();
        std::filesystem::remove(fileName);
      }
      sink.setOutputFile("", false);

      THEN("The file starts with the two lines of the global master and contains the line of every other rank once") {
        if (rank.isGlobalMaster()) {
          VALIDATE_EQUALS(lines.size(), static_cast<std::size_t>(numberOfRanks) + 1);
          VALIDATE_EQUALS(lines[0], std::string("first line of the global master"));
          VALIDATE_EQUALS(lines[1], std::string("second line of the global master"));
          for (int otherRank = 1; otherRank < numberOfRanks; otherRank++) {
            VALIDATE_EQUALS(std::ranges::count(lines, "line of rank " + std::to_string(otherRank)), 1, otherRank);
          }
        }
      }
    }
  }
}
