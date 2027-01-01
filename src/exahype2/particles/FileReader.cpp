// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "FileReader.h"

#include "tarch/Assertions.h"
#include "tarch/Termination.h"
#include "tarch/instrumentation/Info.h"

void
exahype2::particles::FileReader::readDatFile(const std::string& fileName, const double scale) {
  ASSERTION(not fileName.empty());
  ASSERTION(std::isfinite(scale), scale);
  std::fstream input(fileName, std::ios::in);
  if (not input) {
    tarch::terminateWithError("Terminated because the file '" + fileName + "' cannot be opened");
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
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      if (not(currentLine >> newEntry(axis))) {
        tarch::terminateWithError(
          "Terminated because line " + std::to_string(lineNumber) + " of the file '" + fileName + "' contains '" + line
          + "'. Write " + std::to_string(DIMENSIONS) + " numbers per line, one coordinate per axis"
        );
      }
      newEntry(axis) *= scale;
      ASSERTION(std::isfinite(newEntry(axis)), lineNumber, axis, newEntry(axis));
    }
    std::string trailingValue;
    if (currentLine >> trailingValue) {
      tarch::terminateWithError(
        "Terminated because line " + std::to_string(lineNumber) + " of the file '" + fileName + "' contains '" + line
        + "'. Write " + std::to_string(DIMENSIONS) + " numbers per line, one coordinate per axis"
      );
    }
    _data.push_back(newEntry);
  }
  LOG_INFO("Read " << _data.size() << " particle positions from the file '" << fileName << "'");
}

bool
exahype2::particles::FileReader::empty() const {
  return _data.empty();
}

std::list<tarch::la::Vector<DIMENSIONS, double>>
exahype2::particles::FileReader::getParticlesWithinVoxel(
  const tarch::la::Vector<DIMENSIONS, double>& voxelCentre,
  const tarch::la::Vector<DIMENSIONS, double>& voxelSize,
  const bool                                   remove
) {
  for (int axis = 0; axis < DIMENSIONS; axis++) {
    ASSERTION(std::isfinite(voxelCentre(axis)), axis, voxelCentre);
    ASSERTION(std::isfinite(voxelSize(axis)), axis, voxelSize);
    ASSERTION(voxelSize(axis) > 0.0, axis, voxelSize);
  }
  std::list<tarch::la::Vector<DIMENSIONS, double>> result;

  auto particlePosition = _data.begin();
  while (particlePosition != _data.end()) {
    bool overlaps = true;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      overlaps =
        overlaps and tarch::la::smallerEquals(voxelCentre(axis) - voxelSize(axis) / 2.0, (*particlePosition)(axis));
      overlaps =
        overlaps and tarch::la::greaterEquals(voxelCentre(axis) + voxelSize(axis) / 2.0, (*particlePosition)(axis));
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
