// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "SnapshotDatabase.h"

#include "tarch/Assertions.h"
#include "tarch/instrumentation/Error.h"

tarch::database::SnapshotDatabase::SnapshotDatabase(const double timeDelta) :
  _timeDelta(timeDelta) {}

tarch::database::SnapshotDatabase::Snapshot::Snapshot(const double timeStamp, const int valuesPerSnapshot) :
  timeStamp(timeStamp),
  data(valuesPerSnapshot, 0.0) {}

std::string
tarch::database::SnapshotDatabase::getOutputFileName() const {
  return _fileName + ".csv";
}

void
tarch::database::SnapshotDatabase::dumpCSVFile() {
  const std::scoped_lock lock(_mutex);

  if (not hasUnwrittenSnapshots()) {
    return;
  }

  const bool                  writeHeaderNow = not _csvHeaderWritten;
  const std::string           fileName       = getOutputFileName();
  const std::filesystem::path outputPath(fileName);
  if (writeHeaderNow and outputPath.has_parent_path()) {
    std::error_code directoryError;
    std::filesystem::create_directories(outputPath.parent_path(), directoryError);
    if (directoryError) {
      LOG_ERROR("Cannot create the directory " << outputPath.parent_path() << " (" << directoryError.message() << ")");
      return;
    }
  }

  std::ofstream file(fileName, writeHeaderNow ? std::ios::trunc : std::ios::app);
  if (not file.is_open()) {
    LOG_ERROR("Cannot open the file '" << fileName << "'");
    return;
  }

  prepareOutputStream(file);
  if (writeHeaderNow) {
    writeHeader(file);
  }
  writeUnwrittenSnapshots(file);
  file.flush();

  if (file.good()) {
    _csvHeaderWritten = true;
  } else {
    LOG_ERROR("Cannot write the file '" << fileName << "'");
    resetWriteTracking();
    _csvHeaderWritten = false;
  }
}

void
tarch::database::SnapshotDatabase::clear(const bool lockMutex) {
  std::unique_lock<std::mutex> lock(_mutex, std::defer_lock);

  if (lockMutex) {
    lock.lock();
  }

  clearStorage();
  resetWriteTracking();
  _csvHeaderWritten = false;
}

void
tarch::database::SnapshotDatabase::setOutputFileName(const std::string& fileName) {
  const std::scoped_lock lock(_mutex);
  _fileName         = fileName;
  _csvHeaderWritten = false;
  resetWriteTracking();
}

void
tarch::database::SnapshotDatabase::setOutputPrecision(const int precision) {
  const std::scoped_lock lock(_mutex);
  _precision = precision;
}

void
tarch::database::SnapshotDatabase::setTimeDeltaBetweenTwoSnapshots(const double value) {
  ASSERTION(value >= 0.0);
  const std::scoped_lock lock(_mutex);
  _timeDelta = value;
}

void
tarch::database::SnapshotDatabase::setSnapshotRule(const tarch::database::SnapshotRule rule) {
  const std::scoped_lock lock(_mutex);
  _snapshotRule = rule;
}
