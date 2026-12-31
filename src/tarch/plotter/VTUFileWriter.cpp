// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "VTUFileWriter.h"

#include "tarch/Termination.h"
#include "tarch/mpi/Rank.h"

#ifdef PEANO_WITH_ZLIB
#include "tarch/accelerator/ParallelFor.h"
#include "tarch/accelerator/Range.h"

#include <zlib.h>
#endif

namespace {
  constexpr const char* ByteOrder = std::endian::native == std::endian::little ? "LittleEndian" : "BigEndian";

  struct AppendedArray final {
    std::string   type{};
    std::string   name{};
    int           numberOfWrittenComponents{1};
    const double* values{nullptr};
    int           numberOfComponents{1};
    std::size_t   numberOfTuples{0};

    const std::byte* data{nullptr};
    std::size_t      bytes{0};

    std::vector<std::uint64_t>                        header{};
    std::vector<tarch::plotter::MeshArray<std::byte>> compressedBlocks{};
  };

  std::uint64_t getAppendedBytes(const AppendedArray& array) {
    std::uint64_t result = array.header.size() * sizeof(std::uint64_t);
    if (array.compressedBlocks.empty()) {
      return result + array.bytes;
    }
    for (const auto& block : array.compressedBlocks) {
      result += block.size();
    }
    return result;
  }

#ifdef PEANO_WITH_ZLIB
  constexpr std::size_t BytesPerBlock = std::size_t{1} << 16;

  void compressInBlocks(const std::byte* const data, AppendedArray& array) {
    ASSERTION(array.bytes == 0 or data != nullptr, array.name, array.bytes);
    const std::size_t numberOfBlocks = (array.bytes + BytesPerBlock - 1) / BytesPerBlock;
    ASSERTION(numberOfBlocks <= static_cast<std::size_t>(std::numeric_limits<int>::max()), numberOfBlocks);
    array.compressedBlocks.resize(numberOfBlocks);
    tarch::accelerator::parallelForOnHost(
      tarch::accelerator::Range(static_cast<int>(numberOfBlocks)),
      [&](const int block) {
        const std::size_t firstByte       = static_cast<std::size_t>(block) * BytesPerBlock;
        const std::size_t sourceBytes     = std::min(BytesPerBlock, array.bytes - firstByte);
        auto&             compressedBlock = array.compressedBlocks[static_cast<std::size_t>(block)];
        uLongf            compressedBytes = compressBound(static_cast<uLong>(sourceBytes));
        compressedBlock.resize(compressedBytes);
        const int status = compress2(
          reinterpret_cast<Bytef*>(compressedBlock.data()),
          &compressedBytes,
          reinterpret_cast<const Bytef*>(data + firstByte),
          static_cast<uLong>(sourceBytes),
          Z_DEFAULT_COMPRESSION
        );
        if (status != Z_OK) {
          tarch::terminateWithError("Terminated because the plot data '" + array.name + "' cannot be compressed");
        }
        compressedBlock.resize(compressedBytes);
        compressedBlock.shrink_to_fit();
      }
    );
    array.header = {numberOfBlocks, BytesPerBlock, array.bytes % BytesPerBlock};
    for (const auto& block : array.compressedBlocks) {
      array.header.push_back(block.size());
    }
  }
#endif
} // namespace

tarch::plotter::Format
tarch::plotter::VTUFileWriter::getFormat() const {
  return tarch::plotter::Format::VTU;
}

void
tarch::plotter::VTUFileWriter::write(
  const tarch::plotter::Mesh& mesh,
  const std::string&          outputDirectory,
  const std::string&          fileName,
  const double                timeStamp
) {
  validateMesh(mesh);
  createOutputDirectory(outputDirectory);

  const std::filesystem::path directory(outputDirectory);
  const std::string           snapshotName = getSnapshotName(fileName, timeStamp);
  const int                   rank         = tarch::mpi::Rank::getInstance().getRank();
  writeVTU(mesh, directory / (snapshotName + "-rank-" + std::to_string(rank) + ".vtu"));

  if (tarch::mpi::Rank::getInstance().isGlobalMaster()) {
    const Snapshot snapshot{timeStamp, snapshotName + ".pvtu"};
    // Replaces a snapshot of the same name, because time stamps that agree to six decimals share one snapshot name and
    // the series lists that file once.
    if (not _snapshots.empty() and _snapshots.back().file == snapshot.file) {
      _snapshots.back() = snapshot;
    } else {
      _snapshots.push_back(snapshot);
    }
    writePVTU(mesh, directory / (snapshotName + ".pvtu"), snapshotName);
    writePVD(directory / (fileName + ".pvd"));
  }
}

void
tarch::plotter::VTUFileWriter::writeVTU(const tarch::plotter::Mesh& mesh, const std::filesystem::path& filePath) {
  std::ofstream out(filePath, std::ios::binary | std::ios::trunc);
  if (not out) {
    tarch::terminateWithError("Terminated because the file '" + filePath.string() + "' cannot be opened");
  }

  const bool        writeDouble  = getDoublePrecisionOutput();
  const std::string realType     = writeDouble ? "Float64" : "Float32";
  const std::size_t bytesPerReal = writeDouble ? sizeof(double) : sizeof(float);

  std::vector<AppendedArray> arrays;
  std::size_t                scratchBytes = 0;
  const auto                 addRealArray =
    [&](const std::string& name, const int numberOfComponents, const tarch::plotter::MeshArray<double>& values) {
      ASSERTION(
        values.size() % static_cast<std::size_t>(numberOfComponents) == 0,
        name,
        values.size(),
        numberOfComponents
      );
      const int         numberOfWrittenComponents = classifyField(numberOfComponents).numberOfWrittenComponents;
      const std::size_t numberOfTuples            = values.size() / static_cast<std::size_t>(numberOfComponents);
      const std::size_t bytes = numberOfTuples * static_cast<std::size_t>(numberOfWrittenComponents) * bytesPerReal;
      arrays.push_back(
        {realType, name, numberOfWrittenComponents, values.data(), numberOfComponents, numberOfTuples, nullptr, bytes}
      );
      if (not writeDouble or numberOfComponents != numberOfWrittenComponents) {
        scratchBytes = std::max(scratchBytes, bytes);
      }
    };
  const auto addArray = [&](const std::string& type, const std::string& name, const auto& values) {
    arrays.push_back(
      {type,
       name,
       1,
       nullptr,
       1,
       values.size(),
       reinterpret_cast<const std::byte*>(values.data()),
       values.size() * sizeof(values[0])}
    );
  };
  for (const auto& field : mesh.pointFields) {
    addRealArray(field.name, field.numberOfComponents, field.values);
  }
  for (const auto& field : mesh.cellFields) {
    addRealArray(field.name, field.numberOfComponents, field.values);
  }
  addRealArray("Points", 3, mesh.pointsXYZ);
  addArray("Int32", "connectivity", mesh.connectivity);
  addArray("Int32", "offsets", mesh.offsets);
  addArray("UInt8", "types", mesh.types);

  tarch::plotter::MeshArray<std::byte> scratch(scratchBytes);
  const auto                           getBytes = [&](const AppendedArray& array) {
    if (array.values == nullptr) {
      return array.data;
    }
    if (writeDouble and array.numberOfComponents == array.numberOfWrittenComponents) {
      return reinterpret_cast<const std::byte*>(array.values);
    }
    ASSERTION(array.bytes <= scratch.size(), array.name, array.bytes, scratch.size());
    if (writeDouble) {
      copyTuples(
        array.values,
        array.numberOfComponents,
        array.numberOfComponents,
        array.numberOfWrittenComponents,
        array.numberOfTuples,
        reinterpret_cast<double*>(scratch.data())
      );
    } else {
      copyTuples(
        array.values,
        array.numberOfComponents,
        array.numberOfComponents,
        array.numberOfWrittenComponents,
        array.numberOfTuples,
        reinterpret_cast<float*>(scratch.data())
      );
    }
    return static_cast<const std::byte*>(scratch.data());
  };

  for (auto& array : arrays) {
#ifdef PEANO_WITH_ZLIB
    compressInBlocks(getBytes(array), array);
#else
    array.header = {array.bytes};
#endif
  }

  std::string compressorAttribute;
#ifdef PEANO_WITH_ZLIB
  compressorAttribute = " compressor=\"vtkZLibDataCompressor\"";
#endif

  std::uint64_t appendedOffset = 0;
  const auto    writeDataArray = [&](const AppendedArray& array) {
    out << "        <DataArray type=\"" << array.type << "\" Name=\"" << array.name << "\"";
    if (array.numberOfWrittenComponents > 1) {
      out << " NumberOfComponents=\"" << array.numberOfWrittenComponents << "\"";
    }
    out << " format=\"appended\" offset=\"" << appendedOffset << "\"/>\n";
    appendedOffset += getAppendedBytes(array);
  };
  const std::size_t numberOfPointFields = mesh.pointFields.size();
  ASSERTION(arrays.size() == numberOfPointFields + mesh.cellFields.size() + 4, arrays.size(), numberOfPointFields);

  out << "<?xml version=\"1.0\"?>\n";
  out << "<VTKFile type=\"UnstructuredGrid\" version=\"1.0\" byte_order=\"" << ByteOrder << "\" header_type=\"UInt64\""
      << compressorAttribute << ">\n";
  out << "  <UnstructuredGrid>\n";
  out << "    <Piece NumberOfPoints=\"" << (mesh.pointsXYZ.size() / 3) << "\" NumberOfCells=\"" << mesh.types.size()
      << "\">\n";
  out << "      <PointData>\n";
  for (std::size_t array = 0; array < numberOfPointFields; array++) {
    writeDataArray(arrays[array]);
  }
  out << "      </PointData>\n";
  out << "      <CellData>\n";
  for (std::size_t array = numberOfPointFields; array < arrays.size() - 4; array++) {
    writeDataArray(arrays[array]);
  }
  out << "      </CellData>\n";
  out << "      <Points>\n";
  writeDataArray(arrays[arrays.size() - 4]);
  out << "      </Points>\n";
  out << "      <Cells>\n";
  for (std::size_t array = arrays.size() - 3; array < arrays.size(); array++) {
    writeDataArray(arrays[array]);
  }
  out << "      </Cells>\n";
  out << "    </Piece>\n";
  out << "  </UnstructuredGrid>\n";

  out << "  <AppendedData encoding=\"raw\">\n";
  out << "_";
  for (const auto& array : arrays) {
    out.write(
      reinterpret_cast<const char*>(array.header.data()),
      static_cast<std::streamsize>(array.header.size() * sizeof(std::uint64_t))
    );
#ifdef PEANO_WITH_ZLIB
    for (const auto& block : array.compressedBlocks) {
      out.write(reinterpret_cast<const char*>(block.data()), static_cast<std::streamsize>(block.size()));
    }
#else
    out.write(reinterpret_cast<const char*>(getBytes(array)), static_cast<std::streamsize>(array.bytes));
#endif
  }
  out << "\n  </AppendedData>\n";
  out << "</VTKFile>\n";
  out.close();
  if (not out) {
    tarch::terminateWithError("Terminated because the file '" + filePath.string() + "' cannot be written");
  }
}

void
tarch::plotter::VTUFileWriter::writePVTU(
  const tarch::plotter::Mesh&  mesh,
  const std::filesystem::path& filePath,
  const std::string&           snapshotName
) {
  std::ofstream out(filePath);
  if (not out) {
    tarch::terminateWithError("Terminated because the file '" + filePath.string() + "' cannot be opened");
  }

  const std::string realTypeName = getDoublePrecisionOutput() ? "Float64" : "Float32";

  const auto writeDataArrays = [&](const std::vector<tarch::plotter::Mesh::Field>& fields) {
    for (const auto& field : fields) {
      const int numberOfWrittenComponents = classifyField(field.numberOfComponents).numberOfWrittenComponents;
      out << "      <PDataArray type=\"" << realTypeName << "\" Name=\"" << field.name << "\"";
      if (numberOfWrittenComponents > 1) {
        out << " NumberOfComponents=\"" << numberOfWrittenComponents << "\"";
      }
      out << "/>\n";
    }
  };

  out << "<?xml version=\"1.0\"?>\n";
  out << "<VTKFile type=\"PUnstructuredGrid\" version=\"1.0\" byte_order=\"" << ByteOrder
      << "\" header_type=\"UInt64\">\n";
  out << "  <PUnstructuredGrid GhostLevel=\"0\">\n";
  out << "    <PPointData>\n";
  writeDataArrays(mesh.pointFields);
  out << "    </PPointData>\n";
  out << "    <PCellData>\n";
  writeDataArrays(mesh.cellFields);
  out << "    </PCellData>\n";
  out << "    <PPoints>\n";
  out << "      <PDataArray type=\"" << realTypeName << "\" NumberOfComponents=\"3\"/>\n";
  out << "    </PPoints>\n";

  const int numberOfRanks = tarch::mpi::Rank::getInstance().getNumberOfRanks();
  for (int rank = 0; rank < numberOfRanks; ++rank) {
    // Writes the path relative to the .pvtu file, because a reader resolves the Source path from there.
    out << "    <Piece Source=\"" << snapshotName << "-rank-" << rank << ".vtu\"/>\n";
  }

  out << "  </PUnstructuredGrid>\n";
  out << "</VTKFile>\n";
  out.close();
  if (not out) {
    tarch::terminateWithError("Terminated because the file '" + filePath.string() + "' cannot be written");
  }
}

void
tarch::plotter::VTUFileWriter::writePVD(const std::filesystem::path& filePath) const {
  std::ofstream out(filePath);
  if (not out) {
    tarch::terminateWithError("Terminated because the file '" + filePath.string() + "' cannot be opened");
  }

  out << "<?xml version=\"1.0\"?>\n"
      << "<VTKFile type=\"Collection\" version=\"0.1\" byte_order=\"LittleEndian\" header_type=\"UInt64\">\n"
      << "  <Collection>\n";

  for (const auto& snapshot : _snapshots) {
    out << R"(    <DataSet timestep=")" << tarch::plotter::getExactTimeStamp(snapshot.timeStamp)
        << R"(" group="" part="0" file=")" << snapshot.file << "\"/>\n";
  }

  out << "  </Collection>\n"
      << "</VTKFile>\n";
  out.close();
  if (not out) {
    tarch::terminateWithError("Terminated because the file '" + filePath.string() + "' cannot be written");
  }
}
