// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "VolumePlotter.h"

exahype2::plotter::VolumePlotter::VolumePlotter(
  std::string                               fileName,
  std::vector<exahype2::plotter::DataField> fields
) :
  _fileName(std::move(fileName)),
  _fields(std::move(fields)) {
  ASSERTION(not _fileName.empty());
  for ([[maybe_unused]] const auto& field : _fields) {
    ASSERTION(field.numberOfComponents > 0, field.name, field.numberOfComponents);
  }
}

std::vector<exahype2::plotter::VolumePlotter::PatchCorner>
exahype2::plotter::VolumePlotter::classifyCorners(const int cornersPerAxis) {
  ASSERTION(cornersPerAxis > 1, cornersPerAxis);
  std::vector<PatchCorner> result(static_cast<std::size_t>(peano4::power(cornersPerAxis, DIMENSIONS)));
  int                      numberOfFaceCorners     = 0;
  int                      numberOfInteriorCorners = 0;
  for (std::size_t corner = 0; corner < result.size(); corner++) {
    const auto cornerIndex = peano4::dDelinearised(static_cast<int>(corner), cornersPerAxis);
    bool       onFace      = false;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      const int step = cornerIndex(axis);
      onFace         = onFace or step == 0 or step == cornersPerAxis - 1;
    }
    if (onFace) {
      result[corner] = {true, numberOfFaceCorners};
      numberOfFaceCorners++;
    } else {
      result[corner] = {false, numberOfInteriorCorners};
      numberOfInteriorCorners++;
    }
  }
  ASSERTION(
    numberOfInteriorCorners == peano4::power(cornersPerAxis - 2, DIMENSIONS),
    numberOfInteriorCorners,
    cornersPerAxis
  );
  return result;
}

std::uint64_t
exahype2::plotter::VolumePlotter::hashLatticeKey(const std::array<std::int64_t, DIMENSIONS>& key) {
  constexpr std::uint64_t GoldenRatio = 0x9E3779B97F4A7C15ULL;
  std::uint64_t           result      = 0;
  for (const std::int64_t coordinate : key) {
    result ^= static_cast<std::uint64_t>(coordinate) + GoldenRatio + (result << 6) + (result >> 2);
  }
  result ^= result >> 30;
  result *= 0xBF58476D1CE4E5B9ULL;
  result ^= result >> 27;
  result *= 0x94D049BB133111EBULL;
  result ^= result >> 31;
  return result;
}

tarch::plotter::Mesh
exahype2::plotter::VolumePlotter::createMesh(
  const std::size_t numberOfMeshCells,
  const std::size_t numberOfPoints,
  const bool        writesPointData,
  const bool        writesStatus
) const {
  using Values = tarch::plotter::MeshArray<double>;
  tarch::plotter::Mesh mesh;
  mesh.pointsXYZ.resize(numberOfPoints * 3);
  mesh.connectivity.resize(numberOfMeshCells * peano4::VerticesPerCell);
  mesh.offsets.resize(numberOfMeshCells);
  mesh.types.resize(numberOfMeshCells);
  for (const auto& field : _fields) {
    auto&      fields           = writesPointData ? mesh.pointFields : mesh.cellFields;
    const auto numberOfEntities = writesPointData ? numberOfPoints : numberOfMeshCells;
    fields.push_back({field.name, field.numberOfComponents, Values(numberOfEntities * field.numberOfComponents)});
  }
  mesh.cellFields.push_back({"RefinementLevel", 1, Values(numberOfMeshCells)});
  mesh.cellFields.push_back({"Subdomain", 1, Values(numberOfMeshCells)});
  // Stores the curve index as a floating-point number, so a plot file in single precision rounds an index above 2^24.
  mesh.cellFields.push_back({"CurveIndex", 1, Values(numberOfMeshCells)});
  if (writesStatus) {
    mesh.cellFields.push_back({"LimiterStatus", 1, Values(numberOfMeshCells)});
  }
  return mesh;
}

/**
 * Writes collectively, so a rank that skips the call stalls the others.
 */
void
exahype2::plotter::VolumePlotter::write(
  const tarch::plotter::Mesh&  mesh,
  const double                 timeStamp,
  const tarch::plotter::Format format,
  const std::string&           outputDirectory
) {
  if (_fileWriter == nullptr) {
    _fileWriter = tarch::plotter::createFileWriter(format);
  }
  ASSERTION(_fileWriter->getFormat() == format);
  _fileWriter->write(mesh, outputDirectory + OutputSubdirectory, _fileName, timeStamp);
}
