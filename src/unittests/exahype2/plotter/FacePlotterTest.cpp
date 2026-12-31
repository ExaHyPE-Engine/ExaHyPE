// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "exahype2/plotter/FacePlotter.h"

#include "peano4/CellConnectivity.h"
#include "peano4/Constants.h"
#include "peano4/Spacetree.h"
#include "tarch/accelerator/ChunkedMemoryPool.h"
#include "tarch/accelerator/MemoryLocation.h"
#include "tarch/la/Vector.h"
#include "tarch/mpi/Collectives.h"
#include "tarch/mpi/Rank.h"
#include "tarch/plotter/Format.h"
#include "tarch/testing/UnitTest.h"
#include "unittests/peano4/TestGrids.h"
#include "unittests/tarch/plotter/Meshes.h"

namespace {
  constexpr int Depth         = 1;
  constexpr int NodesPerAxis  = 3;
  constexpr int ValuesPerNode = 2;
  constexpr int NodesPerFace  = peano4::power(NodesPerAxis, DIMENSIONS - 1);
  constexpr int ValuesPerFace = 2 * NodesPerFace * ValuesPerNode;
  constexpr int CellsPerFace  = peano4::power(NodesPerAxis - 1, DIMENSIONS - 1);
  constexpr int CellsPerAxis  = peano4::SubdivisionFactor;

  constexpr double QuadraturePoints[NodesPerAxis] = {0.0, 0.5, 1.0};

  std::string getFileContent(const std::filesystem::path& path) {
    const std::ifstream stream(path);
    std::stringstream   buffer;
    buffer << stream.rdbuf();
    return buffer.str();
  }

  /**
   * Deletes the output directory on the global master once every rank has read its file back.
   */
  void deleteOutputDirectory(const std::string& outputDirectory) {
    tarch::mpi::barrier(tarch::mpi::Rank::getInstance().getCommunicator());
    if (tarch::mpi::Rank::getInstance().isGlobalMaster()) {
      std::filesystem::remove_all(outputDirectory);
    }
  }
} // namespace

UNIT_TEST("The faces of a plane plot once each with their nodes, both halves of every field, the level and the rank") {
  GIVEN("A regular grid over every rank, values on both sides of every face and a plotter that selects one plane") {
    const int rank = tarch::mpi::Rank::getInstance().getRank();
    peano4::unittests::buildRegularGrid(Depth);
    const auto& cellConnectivity = peano4::Spacetree::getInstance().getCellConnectivity();

    tarch::accelerator::ChunkedMemoryPool<double> values(ValuesPerFace, tarch::MemoryLocation::Heap);
    values.reserve(cellConnectivity.getNumberOfFaces());
    for (int face = 0; face < cellConnectivity.getNumberOfFaces(); face++) {
      double* const halves = values.getChunk(face);
      for (int value = 0; value < ValuesPerFace; value++) {
        halves[value] = 100.0 * face + value;
      }
    }

    constexpr double Plane                = 1.0 / CellsPerAxis;
    int              numberOfPlottedFaces = 0;
    const auto       onPlane              = [&](
                                              const tarch::la::Vector<DIMENSIONS, double>&                  faceCentre,
                                              [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellSize,
                                              const int                                                     normal
                                            ) {
      const bool selected = normal == 0 and std::abs(faceCentre(0) - Plane) < 1.0e-12;
      if (selected) {
        numberOfPlottedFaces++;
      }
      return selected;
    };

    const std::string outputDirectory =
      (tarch::testing::getWritableTestDirectory() / "FacePlotterTestPlane").string() + "/";
    std::filesystem::create_directories(outputDirectory + "face/");
    exahype2::plotter::FacePlotter plotter("FacePlotterTestPlane", {{"q", 1}, {"r", 1}});
    const std::filesystem::path    vtuPath = std::filesystem::path(outputDirectory) / "face"
      / ("FacePlotterTestPlane-0_250000-rank-" + std::to_string(rank) + ".vtu");

    WHEN("The plotter writes the faces of the plane at the time one quarter and every rank reads its file back") {
      plotter.plotNodes<NodesPerAxis, ValuesPerNode, double>(
        cellConnectivity,
        values,
        QuadraturePoints,
        0.25,
        tarch::plotter::Format::VTU,
        outputDirectory,
        onPlane
      );
      const int         globalNumberOfPlottedFaces = peano4::unittests::getGlobalSumOf(numberOfPlottedFaces);
      const bool        fileExists                 = std::filesystem::exists(vtuPath);
      const std::string content                    = getFileContent(vtuPath);
      deleteOutputDirectory(outputDirectory);

      THEN("The ranks plot each face of the plane once and the file contains its cells, its points and every field") {
        VALIDATE_EQUALS(globalNumberOfPlottedFaces, peano4::power(CellsPerAxis, DIMENSIONS - 1));
        VALIDATE(fileExists, vtuPath.string());
        VALIDATE(
          content.find("NumberOfCells=\"" + std::to_string(numberOfPlottedFaces * CellsPerFace) + "\"")
            != std::string::npos,
          vtuPath.string()
        );
        VALIDATE(
          content.find("NumberOfPoints=\"" + std::to_string(numberOfPlottedFaces * NodesPerFace) + "\"")
            != std::string::npos,
          vtuPath.string()
        );
        VALIDATE(content.find("Name=\"qL\"") != std::string::npos);
        VALIDATE(content.find("Name=\"qR\"") != std::string::npos);
        VALIDATE(content.find("Name=\"rL\"") != std::string::npos);
        VALIDATE(content.find("Name=\"rR\"") != std::string::npos);
        VALIDATE(content.find("Name=\"RefinementLevel\"") != std::string::npos);
        VALIDATE(content.find("Name=\"Subdomain\"") != std::string::npos);
      }
    }
  }
}

UNIT_TEST("A face with one node per axis plots as one cell with the node at every face corner") {
  GIVEN("A regular grid over every rank, the values of one node on both sides of every face and a face plotter") {
    const int rank = tarch::mpi::Rank::getInstance().getRank();
    peano4::unittests::buildRegularGrid(Depth);
    const auto& cellConnectivity = peano4::Spacetree::getInstance().getCellConnectivity();

    tarch::accelerator::ChunkedMemoryPool<double> values(2 * ValuesPerNode, tarch::MemoryLocation::Heap);
    values.reserve(cellConnectivity.getNumberOfFaces());
    for (int face = 0; face < cellConnectivity.getNumberOfFaces(); face++) {
      double* const halves = values.getChunk(face);
      for (int value = 0; value < 2 * ValuesPerNode; value++) {
        halves[value] = 100.0 * face + value;
      }
    }

    constexpr std::array<double, 1> SingleQuadraturePoint{0.5};
    int                             numberOfPlottedFaces = 0;
    const auto normalZero = [&](
                              [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& faceCentre,
                              [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellSize,
                              const int                                                     normal
                            ) {
      numberOfPlottedFaces += normal == 0 ? 1 : 0;
      return normal == 0;
    };

    const std::string outputDirectory =
      (tarch::testing::getWritableTestDirectory() / "FacePlotterTestSingleNode").string() + "/";
    std::filesystem::create_directories(outputDirectory + "face/");
    exahype2::plotter::FacePlotter plotter("FacePlotterTestSingleNode", {{"q", 1}, {"r", 1}});
    const std::filesystem::path    vtuPath = std::filesystem::path(outputDirectory) / "face"
      / ("FacePlotterTestSingleNode-0_250000-rank-" + std::to_string(rank) + ".vtu");

    WHEN("The plotter writes the faces of the normal zero at the time one quarter and every rank reads its file") {
      plotter.plotNodes<1, ValuesPerNode, double>(
        cellConnectivity,
        values,
        SingleQuadraturePoint.data(),
        0.25,
        tarch::plotter::Format::VTU,
        outputDirectory,
        normalZero
      );
      const bool        fileExists = std::filesystem::exists(vtuPath);
      const std::string content    = getFileContent(vtuPath);
      deleteOutputDirectory(outputDirectory);

      THEN("The file contains a cell per face and a point per face corner") {
        VALIDATE(fileExists, vtuPath.string());
        VALIDATE(
          content.find("NumberOfCells=\"" + std::to_string(numberOfPlottedFaces) + "\"") != std::string::npos,
          vtuPath.string()
        );
        VALIDATE(
          content.find(
            "NumberOfPoints=\"" + std::to_string(numberOfPlottedFaces * peano4::power(2, DIMENSIONS - 1)) + "\""
          ) != std::string::npos,
          vtuPath.string()
        );
      }
    }
  }
}

#ifdef PEANO_WITH_HDF5
UNIT_TEST("A face of volumes plots a cell per volume with the two layers that touch the face") {
  GIVEN("A regular grid over every rank and two layers of volumes on both sides of every face") {
    constexpr int VolumesPerAxis  = 2;
    constexpr int HaloSize        = 2;
    constexpr int VolumesPerLayer = peano4::power(VolumesPerAxis, DIMENSIONS - 1);
    constexpr int VolumesPerFace  = 2 * HaloSize * VolumesPerLayer;
    peano4::unittests::buildRegularGrid(Depth);
    const auto& cellConnectivity = peano4::Spacetree::getInstance().getCellConnectivity();

    tarch::accelerator::ChunkedMemoryPool<double> values(VolumesPerFace, tarch::MemoryLocation::Heap);
    values.reserve(cellConnectivity.getNumberOfFaces());
    for (int face = 0; face < values.getCapacity(); face++) {
      std::iota(values.getChunk(face), values.getChunk(face) + VolumesPerFace, 0.0);
    }

    const std::string outputDirectory =
      (tarch::testing::getWritableTestDirectory() / "FacePlotterTestVolumes").string() + "/";
    exahype2::plotter::FacePlotter plotter("FacePlotterTestVolumes", {{"q", 1}});

    WHEN("The plotter writes the volumes of every face and the global master reads the file back") {
      plotter.plotFaces<VolumesPerAxis, HaloSize, 1, double>(
        cellConnectivity,
        values,
        0.5,
        tarch::plotter::Format::VTKHDF,
        outputDirectory,
        [](
          [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& faceCentre,
          [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellSize,
          [[maybe_unused]] const int                                    normal
        ) { return true; }
      );
      std::vector<double> lower;
      std::vector<double> upper;
      if (tarch::mpi::Rank::getInstance().isGlobalMaster()) {
        const std::string fileName = outputDirectory + "face/FacePlotterTestVolumes.vtkhdf";
        lower                      = tarch::plotter::unittests::readVTKHDFField(fileName, "CellData/qL");
        upper                      = tarch::plotter::unittests::readVTKHDFField(fileName, "CellData/qR");
      }
      deleteOutputDirectory(outputDirectory);

      THEN("The lower side stores the second layer and the upper side the third one") {
        if (tarch::mpi::Rank::getInstance().isGlobalMaster()) {
          constexpr int NumberOfFaces = DIMENSIONS * (CellsPerAxis + 1) * peano4::power(CellsPerAxis, DIMENSIONS - 1);
          VALIDATE_EQUALS(lower.size(), static_cast<std::size_t>(NumberOfFaces * VolumesPerLayer));
          VALIDATE_EQUALS(upper.size(), lower.size());
          for (std::size_t cell = 0; cell < lower.size(); cell++) {
            const int volume = static_cast<int>(cell) % VolumesPerLayer;
            VALIDATE_EQUALS(static_cast<int>(lower[cell]), VolumesPerLayer + volume, cell);
            VALIDATE_EQUALS(static_cast<int>(upper[cell]), 2 * VolumesPerLayer + volume, cell);
          }
        }
      }
    }
  }
}
#endif

UNIT_TEST("Exactly one rank writes every interior, boundary and hanging face of a grid with level jumps") {
  GIVEN("A grid over every rank refined around its centre, the faces the ranks own and a plotter of every face") {
    constexpr int AdaptiveDepth = peano4::unittests::DepthWithCoarseCellsBesideTheCentreBlock;
    peano4::unittests::buildRegularGrid(AdaptiveDepth);
    peano4::unittests::refineGrid({peano4::unittests::getRefinementOfCentreCell(AdaptiveDepth)});
    const auto& cellConnectivity = peano4::Spacetree::getInstance().getCellConnectivity();

    int numberOfStoredFaces = 0;
    for (const auto adjacency : {peano4::Adjacency::Local, peano4::Adjacency::Remote}) {
      for (const auto kind : {peano4::FaceKind::Interior, peano4::FaceKind::Boundary, peano4::FaceKind::Hanging}) {
        numberOfStoredFaces += cellConnectivity.getFaces(adjacency, kind).size;
      }
    }
    const int numberOfExchangedFaces =
      cellConnectivity.getFaces(peano4::Adjacency::Remote, peano4::FaceKind::Interior).size;
    const int globalNumberOfExchangedFaces = peano4::unittests::getGlobalSumOf(numberOfExchangedFaces);
    const int globalNumberOfStoredFaces    = peano4::unittests::getGlobalSumOf(numberOfStoredFaces);

    tarch::accelerator::ChunkedMemoryPool<double> values(ValuesPerFace, tarch::MemoryLocation::Heap);
    values.reserve(cellConnectivity.getNumberOfFaces());
    for (int face = 0; face < values.getCapacity(); face++) {
      std::fill_n(values.getChunk(face), ValuesPerFace, 0.0);
    }
    int        numberOfPlottedFaces = 0;
    const auto countFace            = [&numberOfPlottedFaces](
                                        [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& faceCentre,
                                        [[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double>& cellSize,
                                        [[maybe_unused]] const int                                    normal
                                      ) {
      numberOfPlottedFaces++;
      return true;
    };

    const std::string outputDirectory =
      (tarch::testing::getWritableTestDirectory() / "FacePlotterTestLevelJumps").string() + "/";
    std::filesystem::create_directories(outputDirectory + "face/");
    exahype2::plotter::FacePlotter plotter("FacePlotterTestLevelJumps", {{"q", 1}, {"r", 1}});

    WHEN("The plotter writes every face at the time one half") {
      plotter.plotNodes<NodesPerAxis, ValuesPerNode, double>(
        cellConnectivity,
        values,
        QuadraturePoints,
        0.5,
        tarch::plotter::Format::VTU,
        outputDirectory,
        countFace
      );
      const int globalNumberOfPlottedFaces = peano4::unittests::getGlobalSumOf(numberOfPlottedFaces);
      deleteOutputDirectory(outputDirectory);

      THEN("The ranks write every face they own once and a face on a rank boundary on one of its two ranks") {
        VALIDATE_EQUALS(globalNumberOfExchangedFaces % 2, 0);
        VALIDATE_EQUALS(globalNumberOfPlottedFaces, globalNumberOfStoredFaces - globalNumberOfExchangedFaces / 2);
      }
    }
  }
}
