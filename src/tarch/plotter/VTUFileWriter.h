// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/plotter/FileWriter.h"

namespace tarch::plotter {
  class VTUFileWriter;
} // namespace tarch::plotter

/**
 * Writes one VTU file per rank and snapshot and a file that lists the whole series.
 */
class tarch::plotter::VTUFileWriter final : public tarch::plotter::FileWriter {
public:
  VTUFileWriter()                                      = default;
  VTUFileWriter(const VTUFileWriter& other)            = delete;
  VTUFileWriter(VTUFileWriter&& other)                 = delete;
  VTUFileWriter& operator=(const VTUFileWriter& other) = delete;
  VTUFileWriter& operator=(VTUFileWriter&& other)      = delete;
  ~VTUFileWriter() override                            = default;

  void write(
    const tarch::plotter::Mesh& mesh,
    const std::string&          outputDirectory,
    const std::string&          fileName,
    double                      timeStamp
  ) override;

  [[nodiscard]] tarch::plotter::Format getFormat() const override;

private:
  struct Snapshot final {
    double      timeStamp{0.0};
    std::string file{};
  };

  static void writeVTU(const tarch::plotter::Mesh& mesh, const std::filesystem::path& filePath);

  static void writePVTU(
    const tarch::plotter::Mesh&  mesh,
    const std::filesystem::path& filePath,
    const std::string&           snapshotName
  );

  void writePVD(const std::filesystem::path& filePath) const;

  std::vector<Snapshot> _snapshots{};
};
