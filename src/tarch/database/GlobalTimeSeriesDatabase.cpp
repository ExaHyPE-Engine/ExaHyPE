// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "GlobalTimeSeriesDatabase.h"

#include "tarch/Assertions.h"
#include "tarch/la/ScalarOperations.h"

tarch::database::GlobalTimeSeriesDatabase::GlobalTimeSeriesDatabase(const double timeDelta) :
  SnapshotDatabase(timeDelta) {}

tarch::database::GlobalTimeSeriesDatabase::~GlobalTimeSeriesDatabase() { clear(); }

void
tarch::database::GlobalTimeSeriesDatabase::writeRow(std::ostream& file, const Snapshot& snapshot) const {
  file << snapshot.timeStamp;
  for (const double value : snapshot.data) {
    file << ", " << value;
  }
  file << std::endl;
}

void
tarch::database::GlobalTimeSeriesDatabase::prepareOutputStream(std::ostream& file) const {
  file << std::scientific;
  if (_precision > 0) {
    file.precision(_precision);
  }
}

void
tarch::database::GlobalTimeSeriesDatabase::writeHeader(std::ostream& file) const {
  file << "t, " << _dataName << std::endl;
}

bool
tarch::database::GlobalTimeSeriesDatabase::hasUnwrittenSnapshots() const {
  return static_cast<int>(_data.size()) > _numberOfWrittenSnapshots;
}

void
tarch::database::GlobalTimeSeriesDatabase::writeUnwrittenSnapshots(std::ostream& file) {
  const int numberOfSnapshots          = static_cast<int>(_data.size());
  const int numberOfUnwrittenSnapshots = numberOfSnapshots - _numberOfWrittenSnapshots;
  // Writes the unwritten rows in reverse, because the list stores the newest row first.
  std::vector<const Snapshot*> unwrittenSnapshots;
  unwrittenSnapshots.reserve(numberOfUnwrittenSnapshots);
  auto snapshot = _data.begin();
  for (int snapshotNumber = 0; snapshotNumber < numberOfUnwrittenSnapshots; snapshotNumber++) {
    unwrittenSnapshots.push_back(&(*snapshot));
    ++snapshot;
  }
  for (auto snapshotToWrite = unwrittenSnapshots.rbegin(); snapshotToWrite != unwrittenSnapshots.rend();
       ++snapshotToWrite) {
    writeRow(file, **snapshotToWrite);
  }
  _numberOfWrittenSnapshots = numberOfSnapshots;
}

void
tarch::database::GlobalTimeSeriesDatabase::clearStorage() {
  _data.clear();
}

void
tarch::database::GlobalTimeSeriesDatabase::resetWriteTracking() {
  _numberOfWrittenSnapshots = 0;
}

void
tarch::database::GlobalTimeSeriesDatabase::setDataName(const std::string& dataName) {
  _dataName = dataName;
}

tarch::database::SnapshotDatabase::AddSnapshotAction
tarch::database::GlobalTimeSeriesDatabase::getAction(const double timeStamp) const {
  if (_data.empty()) {
    return AddSnapshotAction::Append;
  } else if (_snapshotRule == tarch::database::SnapshotRule::EveryLaterTimeStamp) {
    return tarch::la::greater(timeStamp, _data.front().timeStamp) ? AddSnapshotAction::Append
                                                                  : AddSnapshotAction::Ignore;
  } else if (tarch::la::equals(_data.front().timeStamp, timeStamp)) {
    return AddSnapshotAction::Replace;
  } else if (timeStamp - _data.front().timeStamp >= _timeDelta and _timeDelta >= 0.0) {
    return AddSnapshotAction::Append;
  } else {
    return AddSnapshotAction::Ignore;
  }
}

bool
tarch::database::GlobalTimeSeriesDatabase::isSnapshotDue(const double timeStamp) {
  const std::scoped_lock lock(_mutex);
  return getAction(timeStamp) != AddSnapshotAction::Ignore;
}

void
tarch::database::GlobalTimeSeriesDatabase::addGlobalSnapshot(
  const double        timeStamp,
  const int           valuesPerSnapshot,
  const double* const data
) {
  ASSERTION(data != nullptr);
  ASSERTION(valuesPerSnapshot > 0, valuesPerSnapshot);
  {
    const std::scoped_lock lock(_mutex);
    ASSERTION(_valuesPerSnapshot == valuesPerSnapshot or _data.empty());
    _valuesPerSnapshot = std::max(_valuesPerSnapshot, valuesPerSnapshot);
    switch (getAction(timeStamp)) {
    case AddSnapshotAction::Ignore:
      break;
    case AddSnapshotAction::Append:
      _data.push_front(Snapshot(timeStamp, _valuesPerSnapshot));
      std::copy_n(data, _valuesPerSnapshot, _data.front().data.begin());
      break;
    case AddSnapshotAction::Replace:
      std::copy_n(data, _valuesPerSnapshot, _data.front().data.begin());
      if (not hasUnwrittenSnapshots()) {
        resetWriteTracking();
        _csvHeaderWritten = false;
      }
      break;
    }
  }

  if (not _fileName.empty()) {
    dumpCSVFile();
  }
}
