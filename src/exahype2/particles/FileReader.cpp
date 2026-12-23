// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "FileReader.h"

#include "tarch/Assertions.h"
#include "tarch/Termination.h"
#include "tarch/instrumentation/Info.h"

void
exahype2::particles::FileReader::readDatFile(const std::string& filename, const double scale) {
  ASSERTION(not filename.empty());
  ASSERTION(std::isfinite(scale), scale);
  std::fstream input(filename, std::ios::in);
  if (not input) {
    tarch::terminateWithError("Terminated because the file '" + filename + "' cannot be opened");
  }

  std::string line;
  int         lineNumber = 0;
  while (std::getline(input, line)) {
    lineNumber++;
    if (line.find_first_not_of(" \t\r") == std::string::npos) {
      continue;
    }
    std::stringstream                     currentLine(line);
    tarch::la::Vector<DIMENSIONS, double> newEntry{};
    for (int dimension = 0; dimension < DIMENSIONS; dimension++) {
      if (not(currentLine >> newEntry(dimension))) {
        tarch::terminateWithError(
          "Terminated because line " + std::to_string(lineNumber) + " of the file '" + filename + "' contains '" + line
          + "'. Write " + std::to_string(DIMENSIONS) + " numbers per line, one coordinate per axis"
        );
      }
      newEntry(dimension) *= scale;
      ASSERTION(std::isfinite(newEntry(dimension)), lineNumber, dimension, newEntry(dimension));
    }
    std::string trailingValue;
    if (currentLine >> trailingValue) {
      tarch::terminateWithError(
        "Terminated because line " + std::to_string(lineNumber) + " of the file '" + filename + "' contains '" + line
        + "'. Write " + std::to_string(DIMENSIONS) + " numbers per line, one coordinate per axis"
      );
    }
    _data.push_back(newEntry);
  }
  LOG_INFO("Read " << _data.size() << " particle positions from the file '" << filename << "'");
}

bool
exahype2::particles::FileReader::empty() const {
  return _data.empty();
}

std::list<tarch::la::Vector<DIMENSIONS, double>>
exahype2::particles::FileReader::getParticlesWithinVoxel(
  const tarch::la::Vector<DIMENSIONS, double>& x,
  const tarch::la::Vector<DIMENSIONS, double>& h,
  const bool                                   remove
) {
  for (int dimension = 0; dimension < DIMENSIONS; dimension++) {
    ASSERTION(std::isfinite(x(dimension)), dimension, x);
    ASSERTION(std::isfinite(h(dimension)), dimension, h);
    ASSERTION(h(dimension) > 0.0, dimension, h);
  }
  std::list<tarch::la::Vector<DIMENSIONS, double>> result;

  auto particlePosition = _data.begin();
  while (particlePosition != _data.end()) {
    bool overlaps = true;
    for (int dimension = 0; dimension < DIMENSIONS; dimension++) {
      overlaps =
        overlaps and tarch::la::smallerEquals(x(dimension) - h(dimension) / 2.0, (*particlePosition)(dimension));
      overlaps =
        overlaps and tarch::la::greaterEquals(x(dimension) + h(dimension) / 2.0, (*particlePosition)(dimension));
    }
    if (overlaps) {
      result.push_back(*particlePosition);
      if (remove) {
        particlePosition = _data.erase(particlePosition);
      } else {
        particlePosition++;
      }
    } else {
      particlePosition++;
    }
  }
  return result;
}
