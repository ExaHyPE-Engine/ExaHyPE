// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "NetCDFFieldSampler.h"

#ifdef PEANO_WITH_NETCDF

#include "tarch/Assertions.h"
#include "tarch/Termination.h"
#include "tarch/instrumentation/Debug.h"
#include "tarch/la/ScalarOperations.h"

namespace {
  template <typename FieldDescription>
  std::string coordinateKeysToString(const FieldDescription& fieldDescription) {
    std::string result;
    for (const auto& key : fieldDescription.key) {
      if (not result.empty()) {
        result += ", ";
      }
      result += key;
    }
    return result;
  }
} // namespace

template <int FieldDimensions>
std::array<std::string, FieldDimensions>
tarch::reader::NetCDFFieldSampler<FieldDimensions>::getDefaultCoordinateKeys() {
  if constexpr (FieldDimensions == 3) {
    return {"x", "y", "z"};
  } else {
    return {"x", "y"};
  }
}

template <int FieldDimensions>
tarch::reader::NetCDFFieldSampler<FieldDimensions>::NetCDFFieldSampler(std::initializer_list<FieldDescription> fields) {
  for (const auto& field : fields) {
    parseFieldFile(field);
  }
}

template <int FieldDimensions>
tarch::reader::NetCDFFieldSampler<FieldDimensions>::NetCDFFieldSampler(
  std::initializer_list<FieldDescription>           fields,
  const tarch::la::Vector<FieldDimensions, double>& lengthOfSimulationDomain,
  const tarch::la::Vector<FieldDimensions, double>& offsetOfSimulationDomain
) :
  _lengthOfSimulationDomain(lengthOfSimulationDomain),
  _offsetOfSimulationDomain(offsetOfSimulationDomain) {
  for (const auto& field : fields) {
    parseFieldFile(field);
  }
}

template <int FieldDimensions>
tarch::reader::NetCDFFieldSampler<FieldDimensions>::NetCDFFieldSampler(const std::vector<FieldDescription>& fields) {
  for (const auto& field : fields) {
    parseFieldFile(field);
  }
}

template <int FieldDimensions>
tarch::reader::NetCDFFieldSampler<FieldDimensions>::NetCDFFieldSampler(
  const std::vector<FieldDescription>&              fields,
  const tarch::la::Vector<FieldDimensions, double>& lengthOfSimulationDomain,
  const tarch::la::Vector<FieldDimensions, double>& offsetOfSimulationDomain
) :
  _lengthOfSimulationDomain(lengthOfSimulationDomain),
  _offsetOfSimulationDomain(offsetOfSimulationDomain) {
  for (const auto& field : fields) {
    parseFieldFile(field);
  }
}

template <int FieldDimensions>
void
tarch::reader::NetCDFFieldSampler<FieldDimensions>::parseFieldFile(const FieldDescription& fieldDescription) {
  LOG_DEBUG(
    "Parsing the NetCDF field " << fieldDescription.name << " from " << fieldDescription.filePath << " with the keys ("
                                << fieldDescription.valueKey << ", " << coordinateKeysToString(fieldDescription) << ")"
  );

  if (fieldDescription.name.empty()) {
    tarch::terminateWithError(
      "Terminated because the name of the NetCDF field from the file '" + fieldDescription.filePath
      + "' is empty. Give every NetCDF field a name"
    );
  }
  if (_fields.find(fieldDescription.name) != _fields.end()) {
    tarch::terminateWithError(
      "Terminated because the NetCDF field \"" + fieldDescription.name
      + "\" occurs more than once in the configuration. List the field once"
    );
  }
  for (int i = 0; i < FieldDimensions; i++) {
    if (fieldDescription.key[i].empty()) {
      tarch::terminateWithError(
        "Terminated because the coordinate key " + std::to_string(i) + " of the NetCDF field \"" + fieldDescription.name
        + "\" is empty. Give the key a name"
      );
    }
    // Rejects a value key that equals a coordinate key, because the default value key z is the conventional name of the
    // third coordinate.
    if (fieldDescription.key[i] == fieldDescription.valueKey) {
      tarch::terminateWithError(
        "Terminated because the value key \"" + fieldDescription.valueKey + "\" of the NetCDF field \""
        + fieldDescription.name
        + "\" equals one of its coordinate keys. Choose a value key that differs from the coordinate keys"
      );
    }
  }

  const int ncid = _netCDFFileReader.open(fieldDescription.filePath);
  if (ncid == -1) {
    tarch::terminateWithError("Terminated because the file '" + fieldDescription.filePath + "' cannot be opened");
  }

  Field field;

  for (int i = 0; i < FieldDimensions; i++) {
    field.length[i] = _netCDFFileReader.getDimension(ncid, fieldDescription.key[i].c_str());
    if (field.length[i] == 0) {
      tarch::terminateWithError(
        "Terminated because the dimension \"" + fieldDescription.key[i] + "\" cannot be read from the file '"
        + fieldDescription.filePath + "'"
      );
    }

    {
      std::vector<double> coordinates(field.length[i], 0.0);
      if (_netCDFFileReader.readVariable(ncid, fieldDescription.key[i].c_str(), coordinates.data()) == -1) {
        tarch::terminateWithError(
          "Terminated because the coordinates \"" + fieldDescription.key[i] + "\" cannot be read from the file '"
          + fieldDescription.filePath + "'"
        );
      }
      field.firstElement[i] = coordinates.front();
      field.lastElement[i]  = coordinates.back();
    }

    field.lengthOfSimulationDomain[i] = _lengthOfSimulationDomain.has_value()
      ? (*_lengthOfSimulationDomain)[i]
      : field.lastElement[i] - field.firstElement[i];
    field.offsetOfSimulationDomain[i] =
      _offsetOfSimulationDomain.has_value() ? (*_offsetOfSimulationDomain)[i] : field.firstElement[i];
  }

  std::size_t numberOfValues = 1;
  for (int i = 0; i < FieldDimensions; i++) {
    numberOfValues *= field.length[i];
  }
  field.values.resize(numberOfValues, 0.0);
  if (_netCDFFileReader.readVariable(ncid, fieldDescription.valueKey.c_str(), field.values.data()) == -1) {
    tarch::terminateWithError(
      "Terminated because the values of the NetCDF field \"" + fieldDescription.name
      + "\" cannot be read from the file '" + fieldDescription.filePath + "'"
    );
  }

  if (_netCDFFileReader.close(ncid) == -1) {
    tarch::terminateWithError("Terminated because the file '" + fieldDescription.filePath + "' cannot be closed");
  }

  _fields.emplace(fieldDescription.name, std::move(field));
}

template <int FieldDimensions>
double
tarch::reader::NetCDFFieldSampler<FieldDimensions>::samplePiecewiseConstant(
  const std::string&                               fieldName,
  const tarch::la::Vector<FieldDimensions, double> position
) const {
  const Field& field = getField(fieldName);

  tarch::la::Vector<FieldDimensions, double> positionInCDFRange;
  for (int i = 0; i < FieldDimensions; i++) {
    ASSERTION(std::isfinite(position[i]), fieldName, i, position[i]);
    positionInCDFRange[i] = transformSimulationCoordinateToCDFRange(
      position[i],
      field.lengthOfSimulationDomain[i],
      field.firstElement[i],
      field.lastElement[i],
      field.offsetOfSimulationDomain[i]
    );
    if (not isCoordinateInRange(positionInCDFRange[i], field.firstElement[i], field.lastElement[i])) {
      return 0.0;
    }
  }

  return field
    .values[transformIndexCDFRangeToArray(positionInCDFRange, field.firstElement, field.lastElement, field.length)];
}

template <int FieldDimensions>
double
tarch::reader::NetCDFFieldSampler<FieldDimensions>::sampleBilinear(
  const std::string&                               fieldName,
  const tarch::la::Vector<FieldDimensions, double> position
) const {
  const Field& field = getField(fieldName);

  tarch::la::Vector<FieldDimensions, std::size_t> lowerIndex(std::size_t(0));
  tarch::la::Vector<FieldDimensions, std::size_t> upperIndex(std::size_t(0));
  tarch::la::Vector<FieldDimensions, double> fraction(0.0);

  for (int i = 0; i < FieldDimensions; i++) {
    ASSERTION(std::isfinite(position[i]), fieldName, i, position[i]);
    const double coordinate = transformSimulationCoordinateToCDFRange(
      position[i],
      field.lengthOfSimulationDomain[i],
      field.firstElement[i],
      field.lastElement[i],
      field.offsetOfSimulationDomain[i]
    );
    if (not isCoordinateInRange(coordinate, field.firstElement[i], field.lastElement[i])) {
      return 0.0;
    }

    // Computes the continuous index from the coordinate alone, because the axes are equidistant between their first and
    // last stored coordinate.
    double continuousIndex = 0.0;
    if (field.length[i] > 1 and not tarch::la::equals(field.firstElement[i], field.lastElement[i])) {
      continuousIndex = ((coordinate - field.firstElement[i]) / (field.lastElement[i] - field.firstElement[i]))
        * static_cast<double>(field.length[i] - 1);
      continuousIndex = std::clamp(continuousIndex, 0.0, static_cast<double>(field.length[i] - 1));
    }

    lowerIndex[i] = static_cast<std::size_t>(std::floor(continuousIndex));
    upperIndex[i] = std::min(lowerIndex[i] + 1, field.length[i] - 1);
    fraction[i]   = continuousIndex - static_cast<double>(lowerIndex[i]);
  }

  // Blends the 2^d surrounding grid points with the first coordinate running fastest, because the stored array orders
  // them that way.
  double result = 0.0;
  for (int corner = 0; corner < (1 << FieldDimensions); corner++) {
    double      weight    = 1.0;
    std::size_t flatIndex = 0;
    for (int i = FieldDimensions - 1; i >= 0; i--) {
      const bool takeUpper = ((corner >> i) & 1) == 1;
      weight *= takeUpper ? fraction[i] : 1.0 - fraction[i];
      flatIndex = flatIndex * field.length[i] + (takeUpper ? upperIndex[i] : lowerIndex[i]);
    }
    result += weight * field.values[flatIndex];
  }

  return result;
}

template <int FieldDimensions>
bool
tarch::reader::NetCDFFieldSampler<FieldDimensions>::covers(
  const std::string&                               fieldName,
  const tarch::la::Vector<FieldDimensions, double> position
) const {
  const Field& field = getField(fieldName);
  for (int i = 0; i < FieldDimensions; i++) {
    ASSERTION(std::isfinite(position[i]), fieldName, i, position[i]);
    const double coordinate = transformSimulationCoordinateToCDFRange(
      position[i],
      field.lengthOfSimulationDomain[i],
      field.firstElement[i],
      field.lastElement[i],
      field.offsetOfSimulationDomain[i]
    );
    if (not isCoordinateInRange(coordinate, field.firstElement[i], field.lastElement[i])) {
      return false;
    }
  }
  return true;
}

template <int FieldDimensions>
const typename tarch::reader::NetCDFFieldSampler<FieldDimensions>::Field&
tarch::reader::NetCDFFieldSampler<FieldDimensions>::getField(const std::string& fieldName) const {
  const auto fieldIterator = _fields.find(fieldName);
  if (fieldIterator == _fields.end()) {
    tarch::terminateWithError("Terminated because the NetCDF field \"" + fieldName + "\" cannot be found");
  }
  return fieldIterator->second;
}

/**
 * Maps the domain linearly onto the coordinate range of the file, and by translation along an axis of length zero
 * because the slope would divide by zero.
 */
template <int FieldDimensions>
double
tarch::reader::NetCDFFieldSampler<FieldDimensions>::transformSimulationCoordinateToCDFRange(
  const double coordinate,
  const double lengthOfSimulationDomain,
  const double firstElement,
  const double lastElement,
  const double offsetOfSimulationDomain
) {
  const double endOfSimulationDomain = lengthOfSimulationDomain + offsetOfSimulationDomain;
  if (endOfSimulationDomain == offsetOfSimulationDomain) {
    return coordinate - offsetOfSimulationDomain + firstElement;
  }

  const double slope     = ((lastElement - firstElement) / (endOfSimulationDomain - offsetOfSimulationDomain));
  const double intercept = firstElement - slope * offsetOfSimulationDomain;

  return slope * coordinate + intercept;
}

template <int FieldDimensions>
std::size_t
tarch::reader::NetCDFFieldSampler<FieldDimensions>::transformIndexCDFRangeToArray(
  const tarch::la::Vector<FieldDimensions, double>      coordinatesInCDFMesh,
  const tarch::la::Vector<FieldDimensions, double>      firstCoordinatesInCDFMesh,
  const tarch::la::Vector<FieldDimensions, double>      lastCoordinatesInCDFMesh,
  const tarch::la::Vector<FieldDimensions, std::size_t> lengthOfDimensionsInCDFMesh
) {
  const auto computeIndex =
    [](const double coordinate, const double firstCoordinate, const double lastCoordinate, const std::size_t length)
    -> std::size_t {
    if (length <= 1 or tarch::la::equals(firstCoordinate, lastCoordinate)) {
      return 0;
    }

    const double index = ((coordinate - firstCoordinate) / (lastCoordinate - firstCoordinate)) * (length - 1);
    return static_cast<std::size_t>(
      std::clamp(static_cast<long long>(std::floor(index)), 0LL, static_cast<long long>(length - 1))
    );
  };

  // Uses a 64-bit flat index, so it covers a 3D field with more than 2^31 entries.
  std::size_t index  = 0;
  std::size_t length = 1;
  for (int i = 0; i < FieldDimensions; i++) {
    index += length
      * computeIndex(
               coordinatesInCDFMesh[i],
               firstCoordinatesInCDFMesh[i],
               lastCoordinatesInCDFMesh[i],
               lengthOfDimensionsInCDFMesh[i]
      );
    length *= lengthOfDimensionsInCDFMesh[i];
  }

  return index;
}

template <int FieldDimensions>
bool
tarch::reader::NetCDFFieldSampler<FieldDimensions>::isCoordinateInRange(
  const double coordinate,
  const double firstCoordinate,
  const double lastCoordinate
) {
  const auto [lower, upper] = std::minmax(firstCoordinate, lastCoordinate);
  return not tarch::la::smaller(coordinate, lower) and not tarch::la::greater(coordinate, upper);
}

template class tarch::reader::NetCDFFieldSampler<2>;
template class tarch::reader::NetCDFFieldSampler<3>;

#endif
