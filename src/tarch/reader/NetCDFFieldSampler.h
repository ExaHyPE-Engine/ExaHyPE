// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#ifdef PEANO_WITH_NETCDF

#include "tarch/la/Vector.h"
#include "tarch/reader/NetCDFFileReader.h"

namespace tarch::reader {
  template <int FieldDimensions>
  class NetCDFFieldSampler;
} // namespace tarch::reader

/**
 * Samples the fields of NetCDF files, such as a bathymetry, at any position of the domain.
 */
template <int FieldDimensions = 2>
class tarch::reader::NetCDFFieldSampler final {
  static_assert(FieldDimensions == 2 or FieldDimensions == 3, "Expected 2D or 3D fields for the NetCDF reader");

public:
  struct FieldDescription final {
    std::string                              name{};
    std::string                              filePath{};
    std::string                              valueKey{"z"};
    std::array<std::string, FieldDimensions> key{getDefaultCoordinateKeys()};
  };

  explicit NetCDFFieldSampler(std::initializer_list<FieldDescription> fields);
  explicit NetCDFFieldSampler(const std::vector<FieldDescription>& fields);

  NetCDFFieldSampler(
    std::initializer_list<FieldDescription>           fields,
    const tarch::la::Vector<FieldDimensions, double>& domainSize,
    const tarch::la::Vector<FieldDimensions, double>& domainOffset
  );

  NetCDFFieldSampler(
    const std::vector<FieldDescription>&              fields,
    const tarch::la::Vector<FieldDimensions, double>& domainSize,
    const tarch::la::Vector<FieldDimensions, double>& domainOffset
  );

  NetCDFFieldSampler(const NetCDFFieldSampler& other)            = delete;
  NetCDFFieldSampler(NetCDFFieldSampler&& other)                 = delete;
  NetCDFFieldSampler& operator=(const NetCDFFieldSampler& other) = delete;
  NetCDFFieldSampler& operator=(NetCDFFieldSampler&& other)      = delete;
  ~NetCDFFieldSampler()                                          = default;

  double samplePiecewiseConstant(
    const std::string&                         fieldName,
    tarch::la::Vector<FieldDimensions, double> position
  ) const;

  double sampleBilinear(const std::string& fieldName, tarch::la::Vector<FieldDimensions, double> position) const;
  [[nodiscard]] bool covers(const std::string& fieldName, tarch::la::Vector<FieldDimensions, double> position) const;

private:
  struct Field final {
    std::vector<double>                             values{};
    tarch::la::Vector<FieldDimensions, std::size_t> valuesPerAxis{
      tarch::la::Vector<FieldDimensions, std::size_t>(std::size_t(0))
    };
    tarch::la::Vector<FieldDimensions, double> firstCoordinates{tarch::la::Vector<FieldDimensions, double>(0.0)};
    tarch::la::Vector<FieldDimensions, double> lastCoordinates{tarch::la::Vector<FieldDimensions, double>(0.0)};
    tarch::la::Vector<FieldDimensions, double> domainSize{tarch::la::Vector<FieldDimensions, double>(0.0)};
    tarch::la::Vector<FieldDimensions, double> domainOffset{tarch::la::Vector<FieldDimensions, double>(0.0)};
  };

  tarch::reader::NetCDFFileReader        _netCDFFileReader{};
  std::unordered_map<std::string, Field> _fields{};

  std::optional<tarch::la::Vector<FieldDimensions, double>> _domainSize{};
  std::optional<tarch::la::Vector<FieldDimensions, double>> _domainOffset{};

  static std::array<std::string, FieldDimensions> getDefaultCoordinateKeys();

  void parseFieldFile(const FieldDescription& fieldDescription);
  [[nodiscard]] const Field& getField(const std::string& fieldName) const;

  static double transformSimulationCoordinateToCDFRange(
    double coordinate,
    double domainSize,
    double firstCoordinate,
    double lastCoordinate,
    double domainOffset
  );

  static std::size_t transformIndexCDFRangeToArray(
    tarch::la::Vector<FieldDimensions, double>      positionInCDFRange,
    tarch::la::Vector<FieldDimensions, double>      firstCoordinates,
    tarch::la::Vector<FieldDimensions, double>      lastCoordinates,
    tarch::la::Vector<FieldDimensions, std::size_t> valuesPerAxis
  );

  static bool isCoordinateInRange(double coordinate, double firstCoordinate, double lastCoordinate);
};

#endif
