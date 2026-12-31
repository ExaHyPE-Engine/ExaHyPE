// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "CSVReader.h"

#include "tarch/Termination.h"

tarch::reader::CSVReader::CSVReader(const std::string& filePath, const int numberOfSkippedLines) {
  std::ifstream csvFile(filePath);
  if (not csvFile.is_open()) {
    tarch::terminateWithError("Terminated because the file '" + filePath + "' cannot be opened");
  }

  std::string line;
  int         lineNumber = 0;
  while (std::getline(csvFile, line)) {
    lineNumber++;
    if (lineNumber > numberOfSkippedLines) {
      _rows.push_back(line);
    }
  }
}

const std::string&
tarch::reader::CSVReader::getRow(const int rowIndex) const {
  if (rowIndex < 0 or rowIndex >= getNumberOfRows()) {
    tarch::terminateWithError(
      "Terminated because the row " + std::to_string(rowIndex) + " lies outside the "
      + std::to_string(getNumberOfRows()) + " rows of the CSV file. Choose one of these rows"
    );
  }
  return _rows[static_cast<std::size_t>(rowIndex)];
}

int
tarch::reader::CSVReader::getNumberOfRows() const {
  return static_cast<int>(_rows.size());
}
