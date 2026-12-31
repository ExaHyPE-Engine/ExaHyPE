// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "HDF5FileWriter.h"

#ifdef PEANO_WITH_HDF5

#include "tarch/Termination.h"
#include "tarch/mpi/Collectives.h"
#include "tarch/mpi/Handles.h"
#include "tarch/mpi/Rank.h"
#include "tarch/plotter/CellTypes.h"

#include <hdf5.h>

namespace {
  int toXDMFType(const std::uint8_t vtkType) {
    switch (static_cast<tarch::plotter::CellType>(vtkType)) {
    case tarch::plotter::CellType::Vertex:
      return 1;
    case tarch::plotter::CellType::Line:
      return 2;
    case tarch::plotter::CellType::Quadrangle:
      return 5;
    case tarch::plotter::CellType::Hexahedron:
      return 9;
    }
    ASSERTION(
      false,
      "Expected vertices, lines, quadrangles or hexahedra for the HDF5 plotter",
      static_cast<int>(vtkType)
    );
    return 0;
  }

  bool xdmfTypeNeedsNumberOfNodes(const int xdmfType) { return xdmfType >= 1 and xdmfType <= 3; }
} // namespace

tarch::plotter::Format
tarch::plotter::HDF5FileWriter::getFormat() const {
  return tarch::plotter::Format::HDF5;
}

void
tarch::plotter::HDF5FileWriter::write(
  const tarch::plotter::Mesh& mesh,
  const std::string&          outputDirectory,
  const std::string&          fileName,
  const double                timeStamp
) {
  validateMesh(mesh);
  createOutputDirectory(outputDirectory);

  const std::filesystem::path directory(outputDirectory);
  const std::string           snapshotName = getSnapshotName(fileName, timeStamp);
  const std::filesystem::path h5FilePath   = directory / (snapshotName + ".h5");

  const auto check = [&h5FilePath](const herr_t status) {
    if (status < 0) {
      tarch::terminateWithError("Terminated because the file '" + h5FilePath.string() + "' cannot be written");
    }
  };

  const unsigned long long localNumberOfPoints = mesh.pointsXYZ.size() / 3;
  const unsigned long long localNumberOfCells  = mesh.types.size();

  std::vector<unsigned long long> firstTopologyEntryOfRange(
    (localNumberOfCells + EntriesPerRange - 1) / EntriesPerRange + 1,
    0
  );
  forEachRangeInParallel(localNumberOfCells, [&](const std::size_t firstCell, const std::size_t endCell) {
    unsigned long long numberOfEntries = 0;
    for (std::size_t cell = firstCell; cell < endCell; cell++) {
      numberOfEntries += xdmfTypeNeedsNumberOfNodes(toXDMFType(mesh.types[cell])) ? 2 : 1;
    }
    const std::int32_t firstNode = firstCell == 0 ? 0 : mesh.offsets[firstCell - 1];
    numberOfEntries += static_cast<unsigned long long>(mesh.offsets[endCell - 1] - firstNode);
    firstTopologyEntryOfRange[firstCell / EntriesPerRange + 1] = numberOfEntries;
  });
  std::partial_sum(
    firstTopologyEntryOfRange.begin(),
    firstTopologyEntryOfRange.end(),
    firstTopologyEntryOfRange.begin()
  );
  const unsigned long long localNumberOfTopologyEntries = firstTopologyEntryOfRange.back();

  unsigned long long offsetPoints                 = 0;
  unsigned long long offsetCells                  = 0;
  unsigned long long offsetTopology               = 0;
  unsigned long long totalNumberOfPoints          = localNumberOfPoints;
  unsigned long long totalNumberOfCells           = localNumberOfCells;
  unsigned long long totalNumberOfTopologyEntries = localNumberOfTopologyEntries;

  const auto&    rank          = tarch::mpi::Rank::getInstance();
  const MPI_Comm comm          = rank.getCommunicator();
  const bool     useParallelIO = rank.getNumberOfRanks() > 1;
  if (useParallelIO) {
    const unsigned long long local[3]  = {localNumberOfPoints, localNumberOfCells, localNumberOfTopologyEntries};
    unsigned long long       prefix[3] = {0ULL, 0ULL, 0ULL};
    unsigned long long       totals[3] = {0ULL, 0ULL, 0ULL};
    tarch::mpi::scan(local, prefix, 3, MPI_UNSIGNED_LONG_LONG, MPI_SUM, comm);
    offsetPoints   = prefix[0] - local[0];
    offsetCells    = prefix[1] - local[1];
    offsetTopology = prefix[2] - local[2];
    tarch::mpi::allreduce(local, totals, 3, MPI_UNSIGNED_LONG_LONG, MPI_SUM, comm);
    totalNumberOfPoints          = totals[0];
    totalNumberOfCells           = totals[1];
    totalNumberOfTopologyEntries = totals[2];
  }

  if (offsetPoints + localNumberOfPoints > static_cast<unsigned long long>(std::numeric_limits<int>::max()) + 1) {
    tarch::terminateWithError(
      "Terminated because the plot has more points than the 32-bit integers of the HDF5 plotter can number"
    );
  }

  hid_t fileAccessProperties   = H5P_DEFAULT;
  hid_t dataTransferProperties = H5P_DEFAULT;
  if (useParallelIO) {
    fileAccessProperties = H5Pcreate(H5P_FILE_ACCESS);
    MPI_Info hints       = createMPIFileHints();
    H5Pset_fapl_mpio(fileAccessProperties, comm, hints);
    tarch::mpi::freeInfo(&hints);
#if H5_VERSION_GE(1, 10, 0)
    H5Pset_all_coll_metadata_ops(fileAccessProperties, 1);
    H5Pset_coll_metadata_write(fileAccessProperties, 1);
#endif
    dataTransferProperties = H5Pcreate(H5P_DATASET_XFER);
    H5Pset_dxpl_mpio(dataTransferProperties, H5FD_MPIO_COLLECTIVE);
  }

  const hid_t fileId = H5Fcreate(h5FilePath.string().c_str(), H5F_ACC_TRUNC, H5P_DEFAULT, fileAccessProperties);
  if (fileAccessProperties != H5P_DEFAULT) {
    H5Pclose(fileAccessProperties);
  }
  if (fileId < 0) {
    tarch::terminateWithError("Terminated because the file '" + h5FilePath.string() + "' cannot be created");
  }
  const hid_t linkCreationProperties = H5Pcreate(H5P_LINK_CREATE);
  H5Pset_create_intermediate_group(linkCreationProperties, 1);

  const bool        writeDouble     = getDoublePrecisionOutput();
  const hid_t       realStorageType = writeDouble ? H5T_NATIVE_DOUBLE : H5T_NATIVE_FLOAT;
  const std::size_t bytesPerReal    = writeDouble ? sizeof(double) : sizeof(float);
  std::size_t       scratchBytes =
    std::max<std::size_t>(localNumberOfPoints * bytesPerReal, localNumberOfTopologyEntries * sizeof(int));
  for (const auto& field : mesh.pointFields) {
    scratchBytes = std::max<std::size_t>(
      scratchBytes,
      localNumberOfPoints * classifyField(field.numberOfComponents).numberOfWrittenComponents * bytesPerReal
    );
  }
  for (const auto& field : mesh.cellFields) {
    scratchBytes = std::max<std::size_t>(
      scratchBytes,
      localNumberOfCells * classifyField(field.numberOfComponents).numberOfWrittenComponents * bytesPerReal
    );
  }
  tarch::plotter::MeshArray<std::byte> scratch(scratchBytes);

  const auto writeDataset = [&](
                              const std::string&   name,
                              const int            numberOfDimensions,
                              const hsize_t* const globalDimensions,
                              const hsize_t* const localDimensions,
                              const hsize_t* const offset,
                              const hid_t          type,
                              const void* const    data
                            ) {
    if (globalDimensions[0] == 0) {
      return;
    }

    constexpr hsize_t TargetBytesPerChunk = 1U << 20;
    const hsize_t     numberOfColumns     = numberOfDimensions > 1 ? globalDimensions[1] : 1;
    const hsize_t     bytesPerRow = std::max<hsize_t>(1, numberOfColumns * static_cast<hsize_t>(H5Tget_size(type)));
    const hsize_t     targetRowsPerChunk = std::max<hsize_t>(1, TargetBytesPerChunk / bytesPerRow);
    const hsize_t     chunkDimensions[2] = {
      std::max<hsize_t>(1, std::min(globalDimensions[0], targetRowsPerChunk)),
      numberOfColumns
    };
    const hid_t datasetCreationProperties = H5Pcreate(H5P_DATASET_CREATE);
    H5Pset_chunk(datasetCreationProperties, numberOfDimensions, chunkDimensions);
    // Skips the fill value of the chunks, because the slabs of the ranks cover every element of the dataset.
    H5Pset_fill_time(datasetCreationProperties, H5D_FILL_TIME_NEVER);
    H5Pset_shuffle(datasetCreationProperties);
    H5Pset_deflate(datasetCreationProperties, 1);

    const hid_t fileSpace = H5Screate_simple(numberOfDimensions, globalDimensions, nullptr);
    const hid_t dataset =
      H5Dcreate(fileId, name.c_str(), type, fileSpace, linkCreationProperties, datasetCreationProperties, H5P_DEFAULT);
    H5Pclose(datasetCreationProperties);
    if (dataset < 0) {
      tarch::terminateWithError(
        "Terminated because the dataset '" + name + "' cannot be created in the file '" + h5FilePath.string() + "'"
      );
    }

    if (localDimensions[0] > 0) {
      const hid_t  memorySpace = H5Screate_simple(numberOfDimensions, localDimensions, nullptr);
      const herr_t selectStatus =
        H5Sselect_hyperslab(fileSpace, H5S_SELECT_SET, offset, nullptr, localDimensions, nullptr);
      check(
        selectStatus >= 0 ? H5Dwrite(dataset, type, memorySpace, fileSpace, dataTransferProperties, data) : selectStatus
      );
      H5Sclose(memorySpace);
    } else if (useParallelIO) {
      // Joins the collective write with an empty selection, so every rank issues the same number of collective writes.
      H5Sselect_none(fileSpace);
      check(H5Dwrite(dataset, type, H5S_ALL, fileSpace, dataTransferProperties, nullptr));
    }
    H5Sclose(fileSpace);
    H5Dclose(dataset);
  };

  const auto copyIntoScratch = [&](
                                 const double* const source,
                                 const std::size_t   numberOfTuples,
                                 const int           sourceStride,
                                 const int           numberOfCopiedComponents,
                                 const int           targetStride
                               ) {
    ASSERTION(
      numberOfTuples * static_cast<std::size_t>(targetStride) * bytesPerReal <= scratch.size(),
      numberOfTuples,
      scratch.size()
    );
    if (writeDouble) {
      copyTuples(
        source,
        sourceStride,
        numberOfCopiedComponents,
        targetStride,
        numberOfTuples,
        reinterpret_cast<double*>(scratch.data())
      );
    } else {
      copyTuples(
        source,
        sourceStride,
        numberOfCopiedComponents,
        targetStride,
        numberOfTuples,
        reinterpret_cast<float*>(scratch.data())
      );
    }
  };

  for (const char axis : {'x', 'y', 'z'}) {
    const auto    axisIndex               = static_cast<std::size_t>(axis - 'x');
    const hsize_t coordinateDimensions[1] = {totalNumberOfPoints};
    const hsize_t localDimensions[1]      = {localNumberOfPoints};
    const hsize_t offset[1]               = {offsetPoints};
    copyIntoScratch(
      localNumberOfPoints > 0 ? mesh.pointsXYZ.data() + axisIndex : nullptr,
      localNumberOfPoints,
      3,
      1,
      1
    );
    writeDataset(
      std::string("/geometry/") + axis,
      1,
      coordinateDimensions,
      localDimensions,
      offset,
      realStorageType,
      scratch.data()
    );
  }

  {
    auto* const        topology  = reinterpret_cast<std::int32_t*>(scratch.data());
    const std::int32_t pointBase = static_cast<std::int32_t>(offsetPoints);
    forEachRangeInParallel(localNumberOfCells, [&](const std::size_t firstCell, const std::size_t endCell) {
      std::size_t entry = firstTopologyEntryOfRange[firstCell / EntriesPerRange];
      for (std::size_t cell = firstCell; cell < endCell; cell++) {
        const int          xdmfType  = toXDMFType(mesh.types[cell]);
        const std::int32_t firstNode = cell == 0 ? 0 : mesh.offsets[cell - 1];
        topology[entry]              = xdmfType;
        entry++;
        if (xdmfTypeNeedsNumberOfNodes(xdmfType)) {
          topology[entry] = mesh.offsets[cell] - firstNode;
          entry++;
        }
        for (std::int32_t node = firstNode; node < mesh.offsets[cell]; node++) {
          topology[entry] = mesh.connectivity[static_cast<std::size_t>(node)] + pointBase;
          entry++;
        }
      }
      ASSERTION(entry == firstTopologyEntryOfRange[firstCell / EntriesPerRange + 1], entry, firstCell);
    });
    const hsize_t globalTopologyDimensions[1] = {totalNumberOfTopologyEntries};
    const hsize_t localTopologyDimensions[1]  = {localNumberOfTopologyEntries};
    const hsize_t topologyOffset[1]           = {offsetTopology};
    writeDataset(
      "/topology",
      1,
      globalTopologyDimensions,
      localTopologyDimensions,
      topologyOffset,
      H5T_NATIVE_INT,
      topology
    );
  }

  const auto writeFields = [&](
                             const std::vector<tarch::plotter::Mesh::Field>& fields,
                             const std::string&                              group,
                             const unsigned long long                        localNumberOfEntities,
                             const unsigned long long                        totalNumberOfEntities,
                             const unsigned long long                        offsetEntities
                           ) {
    for (const auto& field : fields) {
      const int     numberOfWrittenComponents = classifyField(field.numberOfComponents).numberOfWrittenComponents;
      const hsize_t fieldDimensions[2]      = {totalNumberOfEntities, static_cast<hsize_t>(numberOfWrittenComponents)};
      const hsize_t localFieldDimensions[2] = {localNumberOfEntities, static_cast<hsize_t>(numberOfWrittenComponents)};
      const hsize_t fieldOffset[2]          = {offsetEntities, 0};
      const bool    storesValues            = writeDouble and field.numberOfComponents == numberOfWrittenComponents;
      if (not storesValues) {
        copyIntoScratch(
          field.values.data(),
          localNumberOfEntities,
          field.numberOfComponents,
          field.numberOfComponents,
          numberOfWrittenComponents
        );
      }
      writeDataset(
        group + field.name,
        2,
        fieldDimensions,
        localFieldDimensions,
        fieldOffset,
        realStorageType,
        storesValues ? static_cast<const void*>(field.values.data()) : scratch.data()
      );
    }
  };
  writeFields(mesh.pointFields, "/data/", localNumberOfPoints, totalNumberOfPoints, offsetPoints);
  writeFields(mesh.cellFields, "/cell_data/", localNumberOfCells, totalNumberOfCells, offsetCells);

  H5Pclose(linkCreationProperties);
  if (dataTransferProperties != H5P_DEFAULT) {
    H5Pclose(dataTransferProperties);
  }
  check(H5Fclose(fileId));

  if (not rank.isGlobalMaster()) {
    return;
  }

  std::ostringstream grid;
  const std::string  h5FileName    = h5FilePath.filename().string();
  const char* const  realPrecision = writeDouble ? "8" : "4";
  grid << "\n"
       << "   <Topology TopologyType=\"Mixed\" NumberOfElements=\"" << totalNumberOfCells << "\">\n"
       << "    <DataItem Format=\"HDF\" DataType=\"Int\" Dimensions=\"" << totalNumberOfTopologyEntries << "\">\n"
       << "      " << h5FileName << ":/topology\n"
       << "    </DataItem>\n"
       << "   </Topology>\n"
       << "   <Geometry GeometryType=\"X_Y_Z\">\n";
  for (const char* const axis : {"x", "y", "z"}) {
    grid << "    <DataItem Format=\"HDF\" DataType=\"Float\" Precision=\"" << realPrecision << "\" Dimensions=\""
         << totalNumberOfPoints << "\">\n"
         << "      " << h5FileName << ":/geometry/" << axis << "\n"
         << "    </DataItem>\n";
  }
  grid << "   </Geometry>\n";
  const auto writeAttributes = [&](
                                 const std::vector<tarch::plotter::Mesh::Field>& fields,
                                 const std::string&                              centre,
                                 const std::string&                              group,
                                 const unsigned long long                        totalNumberOfEntities
                               ) {
    for (const auto& field : fields) {
      const FieldLayout layout = classifyField(field.numberOfComponents);
      std::string       type   = "Matrix";
      switch (layout.kind) {
      case FieldKind::Scalar:
        type = "Scalar";
        break;
      case FieldKind::Vector:
        type = "Vector";
        break;
      case FieldKind::Tensor:
        type = "Tensor";
        break;
      case FieldKind::Generic:
        type = "Matrix";
        break;
      }
      grid << "   <Attribute Name=\"" << field.name << "\" AttributeType=\"" << type << "\" Center=\"" << centre
           << "\">\n"
           << "    <DataItem Format=\"HDF\" DataType=\"Float\" Precision=\"" << realPrecision << "\" Dimensions=\""
           << totalNumberOfEntities << " " << layout.numberOfWrittenComponents << "\">\n"
           << "      " << h5FileName << ":" << group << field.name << "\n"
           << "    </DataItem>\n"
           << "   </Attribute>\n";
    }
  };
  writeAttributes(mesh.pointFields, "Node", "/data/", totalNumberOfPoints);
  writeAttributes(mesh.cellFields, "Cell", "/cell_data/", totalNumberOfCells);
  grid << "  ";

  const std::filesystem::path xmfFilePath = directory / (snapshotName + ".xmf");
  std::ofstream               out(xmfFilePath);
  if (not out) {
    tarch::terminateWithError("Terminated because the file '" + xmfFilePath.string() + "' cannot be opened");
  }
  out << "<?xml version=\"1.0\" ?>\n"
      << "<!DOCTYPE Xdmf SYSTEM \"Xdmf.dtd\" []>\n"
      << "<Xdmf Version=\"2.0\">\n"
      << " <Domain>\n"
      << "  <Grid Name=\"PeanoGrid\" GridType=\"Uniform\">" << grid.str() << "</Grid>\n"
      << " </Domain>\n"
      << "</Xdmf>\n";
  out.close();
  if (not out) {
    tarch::terminateWithError("Terminated because the file '" + xmfFilePath.string() + "' cannot be written");
  }

  const Snapshot snapshot{timeStamp, snapshotName + ".h5", grid.str()};
  // Replaces a snapshot of the same name, because time stamps that agree to six decimals share one snapshot name and
  // the series lists that file once.
  if (not _snapshots.empty() and _snapshots.back().file == snapshot.file) {
    _snapshots.back() = snapshot;
  } else {
    _snapshots.push_back(snapshot);
  }
  writeSeries(directory / (fileName + ".xmf"));
}

void
tarch::plotter::HDF5FileWriter::writeSeries(const std::filesystem::path& filePath) const {
  std::ofstream out(filePath);
  if (not out) {
    tarch::terminateWithError("Terminated because the file '" + filePath.string() + "' cannot be opened");
  }

  out << "<?xml version=\"1.0\" ?>\n"
      << "<!DOCTYPE Xdmf SYSTEM \"Xdmf.dtd\" []>\n"
      << "<Xdmf Version=\"2.0\">\n"
      << " <Domain>\n"
      << "  <Grid Name=\"TimeSeries\" GridType=\"Collection\" CollectionType=\"Temporal\">\n";
  for (const auto& snapshot : _snapshots) {
    const std::string exactTimeStamp = tarch::plotter::getExactTimeStamp(snapshot.timeStamp);
    out << "   <Grid Name=\"Step_" << exactTimeStamp << "\" GridType=\"Uniform\">\n"
        << "    <Time Value=\"" << exactTimeStamp << "\"/>\n"
        << snapshot.grid << "   </Grid>\n";
  }
  out << "  </Grid>\n"
      << " </Domain>\n"
      << "</Xdmf>\n";
  out.close();
  if (not out) {
    tarch::terminateWithError("Terminated because the file '" + filePath.string() + "' cannot be written");
  }
}

#endif
