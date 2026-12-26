// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "Meshes.h"

#include "tarch/Assertions.h"
#include "tarch/plotter/CellTypes.h"
#include "tarch/plotter/Mesh.h"

#ifdef PEANO_WITH_HDF5
#include <hdf5.h>
#endif

/**
 * Appends numberOfSquares quadrangles of unit size with their lower left corners at x, x + 2, x + 4
 * and so forth on the axis y = 0.
 */
void
tarch::plotter::unittests::appendUnitSquares(tarch::plotter::Mesh& mesh, const double x, const int numberOfSquares) {
  ASSERTION(numberOfSquares >= 0, numberOfSquares);
  for (int square = 0; square < numberOfSquares; square++) {
    const double       left       = x + 2.0 * square;
    const std::int32_t firstPoint = static_cast<std::int32_t>(mesh.pointsXYZ.size() / 3);
    mesh.pointsXYZ.insert(
      mesh.pointsXYZ.end(),
      {left, 0.0, 0.0, left + 1.0, 0.0, 0.0, left + 1.0, 1.0, 0.0, left, 1.0, 0.0}
    );
    for (int corner = 0; corner < 4; corner++) {
      mesh.connectivity.push_back(firstPoint + corner);
    }
    mesh.offsets.push_back(static_cast<std::int32_t>(mesh.connectivity.size()));
    mesh.types.push_back(static_cast<std::uint8_t>(tarch::plotter::CellType::Quadrangle));
  }
}

/**
 * Appends one hexahedron of unit size with its lower corner at x on the axis. The bottom face comes
 * first and the top face follows in the same orientation.
 */
void
tarch::plotter::unittests::appendUnitCube(tarch::plotter::Mesh& mesh, const double x) {
  const std::int32_t firstPoint = static_cast<std::int32_t>(mesh.pointsXYZ.size() / 3);
  mesh.pointsXYZ.insert(mesh.pointsXYZ.end(), {x, 0, 0, x + 1, 0, 0, x + 1, 1, 0, x, 1, 0,
                                               x, 0, 1, x + 1, 0, 1, x + 1, 1, 1, x, 1, 1});
  for (int corner = 0; corner < 8; corner++) {
    mesh.connectivity.push_back(firstPoint + corner);
  }
  mesh.offsets.push_back(static_cast<std::int32_t>(mesh.connectivity.size()));
  mesh.types.push_back(static_cast<std::uint8_t>(tarch::plotter::CellType::Hexahedron));
}

#ifdef PEANO_WITH_HDF5
std::vector<double>
tarch::plotter::unittests::readVTKHDFField(const std::string& fileName, const std::string& field) {
  const hid_t         file      = H5Fopen(fileName.c_str(), H5F_ACC_RDONLY, H5P_DEFAULT);
  const hid_t         dataset   = H5Dopen(file, ("/VTKHDF/" + field).c_str(), H5P_DEFAULT);
  const hid_t         dataSpace = H5Dget_space(dataset);
  std::vector<double> values(static_cast<std::size_t>(H5Sget_simple_extent_npoints(dataSpace)));
  H5Dread(dataset, H5T_NATIVE_DOUBLE, H5S_ALL, H5S_ALL, H5P_DEFAULT, values.data());
  H5Sclose(dataSpace);
  H5Dclose(dataset);
  H5Fclose(file);
  return values;
}
#endif
