// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "FileWriter.h"

#include "tarch/Assertions.h"
#include "tarch/Termination.h"
#include "tarch/accelerator/ParallelFor.h"
#include "tarch/accelerator/Range.h"
#include "tarch/mpi/Collectives.h"
#include "tarch/mpi/Handles.h"
#include "tarch/mpi/Rank.h"

namespace {
  template <typename Body>
  void forEachRange(const std::size_t numberOfEntries, const Body& body) {
    constexpr std::size_t EntriesPerRange = tarch::plotter::FileWriter::EntriesPerRange;
    const std::size_t     numberOfRanges  = (numberOfEntries + EntriesPerRange - 1) / EntriesPerRange;
    ASSERTION(numberOfRanges <= static_cast<std::size_t>(std::numeric_limits<int>::max()), numberOfRanges);
    tarch::accelerator::parallelForOnHost(
      tarch::accelerator::Range(static_cast<int>(numberOfRanges)),
      [&](const int range) {
        const std::size_t firstEntry = static_cast<std::size_t>(range) * EntriesPerRange;
        body(firstEntry, std::min(firstEntry + EntriesPerRange, numberOfEntries));
      }
    );
  }

  /**
   * Clamps a double to the range of a float before the cast, so the cast triggers neither an underflow nor an
   * overflow exception.
   */
  float narrow(const double value) {
    if (std::abs(value) < static_cast<double>(std::numeric_limits<float>::min())) {
      return std::signbit(value) ? -0.0F : 0.0F;
    }
    if (std::abs(value) > static_cast<double>(std::numeric_limits<float>::max())) {
      return std::signbit(value) ? -std::numeric_limits<float>::max() : std::numeric_limits<float>::max();
    }
    return static_cast<float>(value);
  }

  template <typename Target>
  void copyTuplesInParallel(
    const double* const source,
    const int           sourceStride,
    const int           numberOfCopiedComponents,
    const int           targetStride,
    const std::size_t   numberOfTuples,
    Target* const       target
  ) {
    ASSERTION(
      numberOfCopiedComponents > 0 and numberOfCopiedComponents <= sourceStride,
      numberOfCopiedComponents,
      sourceStride
    );
    ASSERTION(numberOfCopiedComponents <= targetStride, numberOfCopiedComponents, targetStride);
    ASSERTION(numberOfTuples == 0 or (source != nullptr and target != nullptr), numberOfTuples);
    forEachRange(numberOfTuples, [=](const std::size_t firstTuple, const std::size_t endTuple) {
      for (std::size_t tuple = firstTuple; tuple < endTuple; tuple++) {
        const double* const tupleSource = source + tuple * static_cast<std::size_t>(sourceStride);
        Target* const       tupleTarget = target + tuple * static_cast<std::size_t>(targetStride);
        for (int component = 0; component < numberOfCopiedComponents; component++) {
          if constexpr (std::is_same_v<Target, float>) {
            tupleTarget[component] = narrow(tupleSource[component]);
          } else {
            tupleTarget[component] = tupleSource[component];
          }
        }
        for (int component = numberOfCopiedComponents; component < targetStride; component++) {
          tupleTarget[component] = Target{0};
        }
      }
    });
  }

  void validateFieldNames(const std::vector<tarch::plotter::Mesh::Field>& fields) {
    static constexpr std::string_view IllegalCharacters = " \t\n\r\"'<>&/\\";
    for (std::size_t field = 0; field < fields.size(); field++) {
      const std::string& name = fields[field].name;
      if (name.empty()) {
        tarch::terminateWithError("Terminated because the name of a plot field is empty. Give every plot field a name");
      }

      const std::size_t illegalPosition = name.find_first_of(IllegalCharacters);
      if (illegalPosition != std::string::npos) {
        tarch::terminateWithError(
          "Terminated because the plot field name '" + name
          + "' contains whitespace, a quote, '<', '>', '&', '/' or '\\'. Remove these characters from the name"
        );
      }

      for (std::size_t otherField = 0; otherField < field; otherField++) {
        if (fields[otherField].name == name) {
          tarch::terminateWithError(
            "Terminated because the plot field name '" + name
            + "' occurs more than once. Give every plot field a different name"
          );
        }
      }
    }
  }
} // namespace

std::string
tarch::plotter::getExactTimeStamp(const double timeStamp) {
  std::array<char, 32> buffer{};
  const auto [end, error] = std::to_chars(buffer.data(), buffer.data() + buffer.size(), timeStamp);
  ASSERTION(error == std::errc(), timeStamp);
  return std::string(buffer.data(), end);
}

bool tarch::plotter::FileWriter::_doublePrecisionOutput{false};

void
tarch::plotter::FileWriter::setDoublePrecisionOutput(const bool value) {
  _doublePrecisionOutput = value;
}

bool
tarch::plotter::FileWriter::getDoublePrecisionOutput() {
  return _doublePrecisionOutput;
}

void
tarch::plotter::FileWriter::validateMesh(const tarch::plotter::Mesh& mesh) {
  validateFieldNames(mesh.pointFields);
  validateFieldNames(mesh.cellFields);

  [[maybe_unused]] const std::size_t numberOfPoints = mesh.pointsXYZ.size() / 3;
  const std::size_t                  numberOfCells  = mesh.types.size();
  ASSERTION(mesh.pointsXYZ.size() % 3 == 0, mesh.pointsXYZ.size());
  ASSERTION(mesh.offsets.size() == numberOfCells, mesh.offsets.size(), numberOfCells);
  ASSERTION(
    numberOfCells == 0 ? mesh.connectivity.empty()
                       : static_cast<std::size_t>(mesh.offsets.back()) == mesh.connectivity.size(),
    numberOfCells,
    mesh.connectivity.size()
  );
  for (std::size_t cell = 1; cell < numberOfCells; cell++) {
    ASSERTION(mesh.offsets[cell - 1] <= mesh.offsets[cell], cell, mesh.offsets[cell - 1], mesh.offsets[cell]);
  }
  for ([[maybe_unused]] const auto& field : mesh.pointFields) {
    ASSERTION(
      field.values.size() == numberOfPoints * field.numberOfComponents,
      field.name,
      field.values.size(),
      numberOfPoints
    );
  }
  for ([[maybe_unused]] const auto& field : mesh.cellFields) {
    ASSERTION(
      field.values.size() == numberOfCells * field.numberOfComponents,
      field.name,
      field.values.size(),
      numberOfCells
    );
  }
}

void
tarch::plotter::FileWriter::createOutputDirectory(const std::string& outputDirectory) {
  if (tarch::mpi::Rank::getInstance().isGlobalMaster() and not outputDirectory.empty()) {
    std::error_code filesystemError;
    std::filesystem::create_directories(outputDirectory, filesystemError);
    if (filesystemError) {
      tarch::terminateWithError(
        "Terminated because the output directory '" + outputDirectory + "' cannot be created ("
        + filesystemError.message() + ")"
      );
    }
  }
  // Waits in a barrier, so the directory that the global master creates exists before any rank writes.
  tarch::mpi::barrier(tarch::mpi::Rank::getInstance().getCommunicator());
}

std::string
tarch::plotter::FileWriter::getSnapshotName(const std::string& fileName, const double timeStamp) {
  std::ostringstream stream;
  stream << fileName << "-" << std::fixed << std::setprecision(6) << timeStamp;
  std::string name = stream.str();
  std::replace(name.begin(), name.end(), '.', '_');
  return name;
}

MPI_Info
tarch::plotter::FileWriter::createMPIFileHints() {
  MPI_Info hints = MPI_INFO_NULL;
  tarch::mpi::createInfo(&hints);
  tarch::mpi::setInfo(hints, "romio_cb_write", "enable");
  tarch::mpi::setInfo(hints, "romio_ds_write", "disable");
  return hints;
}

tarch::plotter::FileWriter::FieldLayout
tarch::plotter::FileWriter::classifyField(const int numberOfComponents) {
  if (numberOfComponents == 1) {
    return {FieldKind::Scalar, 1};
  }
  if (numberOfComponents == 2 or numberOfComponents == 3) {
    return {FieldKind::Vector, 3};
  }
  if (numberOfComponents == 9) {
    return {FieldKind::Tensor, 9};
  }
  return {FieldKind::Generic, numberOfComponents};
}

void
tarch::plotter::FileWriter::forEachRangeInParallel(
  const std::size_t                                                        numberOfEntries,
  const std::function<void(std::size_t firstEntry, std::size_t endEntry)>& body
) {
  forEachRange(numberOfEntries, body);
}

void
tarch::plotter::FileWriter::copyTuples(
  const double* const source,
  const int           sourceStride,
  const int           numberOfCopiedComponents,
  const int           targetStride,
  const std::size_t   numberOfTuples,
  double* const       target
) {
  copyTuplesInParallel(source, sourceStride, numberOfCopiedComponents, targetStride, numberOfTuples, target);
}

void
tarch::plotter::FileWriter::copyTuples(
  const double* const source,
  const int           sourceStride,
  const int           numberOfCopiedComponents,
  const int           targetStride,
  const std::size_t   numberOfTuples,
  float* const        target
) {
  copyTuplesInParallel(source, sourceStride, numberOfCopiedComponents, targetStride, numberOfTuples, target);
}
