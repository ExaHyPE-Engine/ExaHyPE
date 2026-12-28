// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "NetCDFFileReader.h"

#ifdef PEANO_WITH_NETCDF

#include <netcdf.h>

/**
 * Returns the id of the opened netCDF file, or -1 on failure.
 */
int
tarch::reader::NetCDFFileReader::open(const std::string& filename) {
  int ncid = -1;
  if (nc_open(filename.c_str(), NC_NOWRITE, &ncid) != NC_NOERR) {
    return -1;
  }
  return ncid;
}

int
tarch::reader::NetCDFFileReader::close(const int ncid) {
  if (nc_close(ncid) != NC_NOERR) {
    return -1;
  }
  return 0;
}

/**
 * Returns the length of the dimension key, or 0 on failure.
 */
std::size_t
tarch::reader::NetCDFFileReader::getDimension(const int ncid, const char* const key) {
  int         dimensionId = -1;
  std::size_t length      = 0;
  if (nc_inq_dimid(ncid, key, &dimensionId) != NC_NOERR) {
    return 0;
  }
  if (nc_inq_dimlen(ncid, dimensionId, &length) != NC_NOERR) {
    return 0;
  }
  return length;
}

/**
 * Returns -1 for a variable of another shape, because its values would overrun the array or leave a part of it unset.
 */
int
tarch::reader::NetCDFFileReader::readVariable(
  const int                ncid,
  const char* const        key,
  std::vector<std::size_t> shape,
  double* const            values
) {
  int variableId         = -1;
  int numberOfDimensions = 0;
  int dimensionIds[NC_MAX_VAR_DIMS];
  if (nc_inq_varid(ncid, key, &variableId) != NC_NOERR) {
    return -1;
  }
  if (nc_inq_var(ncid, variableId, nullptr, nullptr, &numberOfDimensions, dimensionIds, nullptr) != NC_NOERR) {
    return -1;
  }
  std::vector<std::size_t> storedShape(static_cast<std::size_t>(numberOfDimensions));
  for (std::size_t dimension = 0; dimension < storedShape.size(); dimension++) {
    if (nc_inq_dimlen(ncid, dimensionIds[dimension], &storedShape[dimension]) != NC_NOERR) {
      return -1;
    }
  }
  // Ignores dimensions of length one, because many files add one for a single point in time.
  std::erase(storedShape, std::size_t{1});
  std::erase(shape, std::size_t{1});
  if (storedShape != shape or nc_get_var_double(ncid, variableId, values) != NC_NOERR) {
    return -1;
  }
  return 0;
}

#endif
