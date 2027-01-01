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
tarch::reader::NetCDFFieldSampler<FieldDimensions>::NetCDFFieldSampler(
  const std::initializer_list<FieldDescription> fields
) {
  for (const auto& field : fields) {
    parseFieldFile(field);
  }
}

template <int FieldDimensions>
tarch::reader::NetCDFFieldSampler<FieldDimensions>::NetCDFFieldSampler(
  const std::initializer_list<FieldDescription>     fields,
  const tarch::la::Vector<FieldDimensions, double>& domainSize,
  const tarch::la::Vector<FieldDimensions, double>& domainOffset
) :
  _domainSize(domainSize),
  _domainOffset(domainOffset) {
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
  const tarch::la::Vector<FieldDimensions, double>& domainSize,
  const tarch::la::Vector<FieldDimensions, double>& domainOffset
) :
  _domainSize(domainSize),
  _domainOffset(domainOffset) {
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
  for (int axis = 0; axis < FieldDimensions; axis++) {
    if (fieldDescription.key[axis].empty()) {
      tarch::terminateWithError(
        "Terminated because the coordinate key " + std::to_string(axis) + " of the NetCDF field \""
        + fieldDescription.name + "\" is empty. Give the key a name"
      );
    }
    // Rejects a value key that equals a coordinate key, because the default value key z is the conventional name of the
    // third coordinate.
    if (fieldDescription.key[axis] == fieldDescription.valueKey) {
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

  for (int axis = 0; axis < FieldDimensions; axis++) {
    field.valuesPerAxis[axis] = _netCDFFileReader.getDimension(ncid, fieldDescription.key[axis].c_str());
    if (field.valuesPerAxis[axis] == 0) {
      tarch::terminateWithError(
        "Terminated because the dimension \"" + fieldDescription.key[axis] + "\" cannot be read from the file '"
        + fieldDescription.filePath + "'"
      );
    }

    {
      std::vector<double> coordinates(field.valuesPerAxis[axis], 0.0);
      if (_netCDFFileReader.readVariable(ncid, fieldDescription.key[axis].c_str(), coordinates.data()) == -1) {
        tarch::terminateWithError(
          "Terminated because the coordinates \"" + fieldDescription.key[axis] + "\" cannot be read from the file '"
          + fieldDescription.filePath + "'"
        );
      }
      field.firstCoordinates[axis] = coordinates.front();
      field.lastCoordinates[axis]  = coordinates.back();
    }

    field.domainSize[axis] =
      _domainSize.has_value() ? (*_domainSize)[axis] : field.lastCoordinates[axis] - field.firstCoordinates[axis];
    field.domainOffset[axis] = _domainOffset.has_value() ? (*_domainOffset)[axis] : field.firstCoordinates[axis];
  }

  std::size_t numberOfValues = 1;
  for (int axis = 0; axis < FieldDimensions; axis++) {
    numberOfValues *= field.valuesPerAxis[axis];
  }
  field.values.resize(numberOfValues, 0.0);
  // Expects the first coordinate to run fastest in the file, because any other order gives wrong values without an
  // error.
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
  for (int axis = 0; axis < FieldDimensions; axis++) {
    ASSERTION(std::isfinite(position[axis]), fieldName, axis, position[axis]);
    positionInCDFRange[axis] = transformSimulationCoordinateToCDFRange(
      position[axis],
      field.domainSize[axis],
      field.firstCoordinates[axis],
      field.lastCoordinates[axis],
      field.domainOffset[axis]
    );
    if (not isCoordinateInRange(positionInCDFRange[axis], field.firstCoordinates[axis], field.lastCoordinates[axis])) {
      return 0.0;
    }
  }

  return field.values[transformIndexCDFRangeToArray(
    positionInCDFRange,
    field.firstCoordinates,
    field.lastCoordinates,
    field.valuesPerAxis
  )];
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

  for (int axis = 0; axis < FieldDimensions; axis++) {
    ASSERTION(std::isfinite(position[axis]), fieldName, axis, position[axis]);
    const double coordinate = transformSimulationCoordinateToCDFRange(
      position[axis],
      field.domainSize[axis],
      field.firstCoordinates[axis],
      field.lastCoordinates[axis],
      field.domainOffset[axis]
    );
    if (not isCoordinateInRange(coordinate, field.firstCoordinates[axis], field.lastCoordinates[axis])) {
      return 0.0;
    }

    // Computes the continuous index from the coordinate alone, because the axes are equidistant between their first and
    // last stored coordinate.
    double continuousIndex = 0.0;
    if (
      field.valuesPerAxis[axis] > 1 and not tarch::la::equals(field.firstCoordinates[axis], field.lastCoordinates[axis])
    ) {
      continuousIndex =
        ((coordinate - field.firstCoordinates[axis]) / (field.lastCoordinates[axis] - field.firstCoordinates[axis]))
        * static_cast<double>(field.valuesPerAxis[axis] - 1);
      continuousIndex = std::clamp(continuousIndex, 0.0, static_cast<double>(field.valuesPerAxis[axis] - 1));
    }

    lowerIndex[axis] = static_cast<std::size_t>(std::floor(continuousIndex));
    upperIndex[axis] = std::min(lowerIndex[axis] + 1, field.valuesPerAxis[axis] - 1);
    fraction[axis]   = continuousIndex - static_cast<double>(lowerIndex[axis]);
  }

  // Blends the 2^d surrounding grid points with the first coordinate running fastest, because the stored array orders
  // them that way.
  double result = 0.0;
  for (int corner = 0; corner < (1 << FieldDimensions); corner++) {
    double      weight    = 1.0;
    std::size_t flatIndex = 0;
    for (int axis = FieldDimensions - 1; axis >= 0; axis--) {
      const bool takeUpper = ((corner >> axis) & 1) == 1;
      weight *= takeUpper ? fraction[axis] : 1.0 - fraction[axis];
      flatIndex = flatIndex * field.valuesPerAxis[axis] + (takeUpper ? upperIndex[axis] : lowerIndex[axis]);
    }
    result += weight * field.values[flatIndex];
  }

  return result;
}

/**
 * Tells a position outside the file apart from a stored zero, because sampling returns zero for both.
 */
template <int FieldDimensions>
bool
tarch::reader::NetCDFFieldSampler<FieldDimensions>::covers(
  const std::string&                               fieldName,
  const tarch::la::Vector<FieldDimensions, double> position
) const {
  const Field& field = getField(fieldName);
  for (int axis = 0; axis < FieldDimensions; axis++) {
    ASSERTION(std::isfinite(position[axis]), fieldName, axis, position[axis]);
    const double coordinate = transformSimulationCoordinateToCDFRange(
      position[axis],
      field.domainSize[axis],
      field.firstCoordinates[axis],
      field.lastCoordinates[axis],
      field.domainOffset[axis]
    );
    if (not isCoordinateInRange(coordinate, field.firstCoordinates[axis], field.lastCoordinates[axis])) {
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
  const double domainSize,
  const double firstCoordinate,
  const double lastCoordinate,
  const double domainOffset
) {
  const double domainEnd = domainSize + domainOffset;
  if (domainEnd == domainOffset) {
    return coordinate - domainOffset + firstCoordinate;
  }

  const double slope     = ((lastCoordinate - firstCoordinate) / (domainEnd - domainOffset));
  const double intercept = firstCoordinate - slope * domainOffset;

  return slope * coordinate + intercept;
}

template <int FieldDimensions>
std::size_t
tarch::reader::NetCDFFieldSampler<FieldDimensions>::transformIndexCDFRangeToArray(
  const tarch::la::Vector<FieldDimensions, double>      positionInCDFRange,
  const tarch::la::Vector<FieldDimensions, double>      firstCoordinates,
  const tarch::la::Vector<FieldDimensions, double>      lastCoordinates,
  const tarch::la::Vector<FieldDimensions, std::size_t> valuesPerAxis
) {
  const auto computeIndex = [](
                              const double      coordinate,
                              const double      firstCoordinate,
                              const double      lastCoordinate,
                              const std::size_t numberOfValues
                            ) -> std::size_t {
    if (numberOfValues <= 1 or tarch::la::equals(firstCoordinate, lastCoordinate)) {
      return 0;
    }

    const double index = ((coordinate - firstCoordinate) / (lastCoordinate - firstCoordinate)) * (numberOfValues - 1);
    return static_cast<std::size_t>(
      std::clamp(static_cast<long long>(std::floor(index)), 0LL, static_cast<long long>(numberOfValues - 1))
    );
  };

  // Uses a 64-bit flat index, so it covers a 3D field with more than 2^31 entries.
  std::size_t index  = 0;
  std::size_t stride = 1;
  for (int axis = 0; axis < FieldDimensions; axis++) {
    index += stride
      * computeIndex(positionInCDFRange[axis], firstCoordinates[axis], lastCoordinates[axis], valuesPerAxis[axis]);
    stride *= valuesPerAxis[axis];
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
