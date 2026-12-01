// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "exahype2/fv/reconstruction/WENO.h"

#include "exahype2/fv/Patch.h"
#include "exahype2/fv/reconstruction/Constant.h"
#include "exahype2/fv/reconstruction/LimitedLinear.h"
#include "exahype2/fv/reconstruction/weno/NonlinearWeights.h"
#include "peano4/Constants.h"
#include "tarch/testing/UnitTest.h"

namespace {
  constexpr int NumberOfData = 3;

  template <int VolumesPerAxis>
  constexpr int numberOfVolumesInPatch() {
    int product = 1;
    for (int dimension = 0; dimension < DIMENSIONS; dimension++) {
      product *= VolumesPerAxis;
    }
    return product;
  }

  template <int VolumesPerAxis, int HaloWidth>
  constexpr int faceOverlapStorageSize(const int normal) {
    int cells = 2 * HaloWidth;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      if (axis != normal) {
        const int extension = axis < normal ? HaloWidth : 0;
        cells *= VolumesPerAxis + 2 * extension;
      }
    }
    return cells * NumberOfData;
  }

  template <int VolumesPerAxis>
  tarch::la::Vector<DIMENSIONS, int> volumeIndexOf(int linearVolume) {
    tarch::la::Vector<DIMENSIONS, int> volumeIndex;
    for (int dimension = 0; dimension < DIMENSIONS; dimension++) {
      volumeIndex(dimension) = linearVolume % VolumesPerAxis;
      linearVolume /= VolumesPerAxis;
    }
    return volumeIndex;
  }

  template <int VolumesPerAxis, int HaloWidth, typename Functor>
  void forEachOverlapVoxel(Functor functor) {
    for (int normal = 0; normal < DIMENSIONS; normal++) {
      tarch::la::Vector<DIMENSIONS, int> overlapCell(0);
      while (true) {
        tarch::la::Vector<DIMENSIONS, int> faceVolume;
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          if (axis == normal) {
            faceVolume(axis) = overlapCell(axis);
          } else {
            const int extension = axis < normal ? HaloWidth : 0;
            faceVolume(axis)    = overlapCell(axis) - extension;
          }
        }
        const int overlapIndex =
          exahype2::fv::getFaceVolumeIndex(faceVolume, VolumesPerAxis, HaloWidth, normal, HaloWidth);
        for (int side = 0; side < 2; side++) {
          auto volumeIndex = faceVolume;
          volumeIndex(normal) =
            side == 0 ? overlapCell(normal) - HaloWidth : VolumesPerAxis - HaloWidth + overlapCell(normal);
          const int face = side == 0 ? normal : normal + DIMENSIONS;
          functor(volumeIndex, face, overlapIndex);
        }
        int axis = 0;
        while (axis < DIMENSIONS) {
          const int extension = axis < normal ? HaloWidth : 0;
          const int limit     = axis == normal ? 2 * HaloWidth : VolumesPerAxis + 2 * extension;
          overlapCell(axis)++;
          if (overlapCell(axis) < limit) {
            break;
          }
          overlapCell(axis) = 0;
          axis++;
        }
        if (axis == DIMENSIONS) {
          break;
        }
      }
    }
  }

  template <int VolumesPerAxis, int HaloWidth>
  std::vector<std::vector<double>> allocateExtendedFaces() {
    std::vector<std::vector<double>> faces(peano4::FacesPerCell);
    for (int face = 0; face < peano4::FacesPerCell; face++) {
      faces[face].assign(faceOverlapStorageSize<VolumesPerAxis, HaloWidth>(face % DIMENSIONS), 0.0);
    }
    return faces;
  }

  template <int Order>
  using WENO = exahype2::fv::reconstruction::WENO<Order, exahype2::fv::reconstruction::weno::JiangShu<8>>;

  // The polynomial sums x^k / (k + 1) up to the given order along every axis.
  template <int Order>
  double polynomialValue(const double x) {
    double value = 0.0;
    for (int power = 0; power <= Order; power++) {
      value += std::pow(x, power) / (power + 1);
    }
    return value;
  }

  template <int Order>
  double polynomialAverage(const double lower, const double upper) {
    double integral = 0.0;
    for (int power = 0; power <= Order; power++) {
      integral += (std::pow(upper, power + 1) - std::pow(lower, power + 1)) / ((power + 1) * (power + 1));
    }
    return integral / (upper - lower);
  }

  // Reconstructs every volume of the patch, including volumes at patch edges and corners, from the
  // exact averages of a tensor-product polynomial of the reconstruction's order and returns the
  // largest error against its values at the nodes.
  template <int Order, int VolumesPerAxis>
  double wenoPolynomialReconstructionError() {
    using Reconstruction    = WENO<Order>;
    using Basis             = typename Reconstruction::Basis;
    constexpr int HaloWidth = Reconstruction::HaloSize;
    constexpr int Volumes   = numberOfVolumesInPatch<VolumesPerAxis>();
    const double  h         = 1.0 / VolumesPerAxis;

    const auto average = [h](const tarch::la::Vector<DIMENSIONS, int>& volumeIndex, const int unknown) {
      double value = unknown + 1.0;
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        value *= polynomialAverage<Order>(volumeIndex(axis) * h, (volumeIndex(axis) + 1) * h);
      }
      return value;
    };

    std::vector<double> q(Volumes * NumberOfData);
    for (int volume = 0; volume < Volumes; volume++) {
      for (int unknown = 0; unknown < NumberOfData; unknown++) {
        q[volume * NumberOfData + unknown] = average(volumeIndexOf<VolumesPerAxis>(volume), unknown);
      }
    }
    auto faceInStorage = allocateExtendedFaces<VolumesPerAxis, HaloWidth>();
    forEachOverlapVoxel<VolumesPerAxis, HaloWidth>(
      [&](const tarch::la::Vector<DIMENSIONS, int>& volumeIndex, const int face, const int overlapIndex) {
        for (int unknown = 0; unknown < NumberOfData; unknown++) {
          faceInStorage[face][overlapIndex * NumberOfData + unknown] = average(volumeIndex, unknown);
        }
      }
    );
    const double* faceInputPatches[peano4::FacesPerCell];
    for (int face = 0; face < peano4::FacesPerCell; face++) {
      faceInputPatches[face] = faceInStorage[face].data();
    }

    double error = 0.0;
    for (int volume = 0; volume < Volumes; volume++) {
      const auto          volumeIndex = volumeIndexOf<VolumesPerAxis>(volume);
      std::vector<double> nodalState(Basis::NodesPerCell * NumberOfData);
      std::vector<double> scratch(Reconstruction::template ScratchSize<NumberOfData>);
      Reconstruction::template reconstructPolynomial<VolumesPerAxis, NumberOfData>(
        q.data(),
        faceInputPatches,
        volumeIndex,
        nodalState.data(),
        scratch.data()
      );
      for (int cellNode = 0; cellNode < Basis::NodesPerCell; cellNode++) {
        double exact         = 1.0;
        int    nodeRemainder = cellNode;
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          exact *=
            polynomialValue<Order>((volumeIndex(axis) + Basis::nodes()[nodeRemainder % Basis::NumberOfNodes]) * h);
          nodeRemainder /= Basis::NumberOfNodes;
        }
        for (int unknown = 0; unknown < NumberOfData; unknown++) {
          error = std::max(error, std::abs(nodalState[cellNode * NumberOfData + unknown] - (unknown + 1.0) * exact));
        }
      }
    }
    return error;
  }

  template <int VolumesPerAxis>
  struct PatchSolver {
    struct RuntimeParameters {};
    static constexpr int PatchSize                  = VolumesPerAxis;
    static constexpr int NumberOfUnknowns           = NumberOfData;
    static constexpr int NumberOfAuxiliaryVariables = 0;
  };

  // Returns the largest difference between the nodal polynomials that reconstructPatch() and
  // reconstructPolynomial() yield for every volume of a patch. The averages oscillate and jump
  // inside the patch and in the halo, so the stencils enter with different nonlinear weights.
  template <int Order, int VolumesPerAxis>
  double patchReconstructionDifference() {
    using Reconstruction    = WENO<Order>;
    using Basis             = typename Reconstruction::Basis;
    using Solver            = PatchSolver<VolumesPerAxis>;
    constexpr int HaloWidth = Reconstruction::HaloSize;
    constexpr int Volumes   = numberOfVolumesInPatch<VolumesPerAxis>();
    constexpr int NodalSize = Basis::NodesPerCell * NumberOfData;

    const auto average = [](const tarch::la::Vector<DIMENSIONS, int>& volumeIndex, const int unknown) {
      double phase = 0.3 * unknown;
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        phase += (1.7 + 0.4 * axis) * volumeIndex(axis);
      }
      return std::sin(phase) + (volumeIndex(0) >= VolumesPerAxis / 2 ? 2.0 : 0.0) + unknown;
    };

    std::vector<double> q(Volumes * NumberOfData);
    for (int volume = 0; volume < Volumes; volume++) {
      for (int unknown = 0; unknown < NumberOfData; unknown++) {
        q[volume * NumberOfData + unknown] = average(volumeIndexOf<VolumesPerAxis>(volume), unknown);
      }
    }
    auto faceInStorage = allocateExtendedFaces<VolumesPerAxis, HaloWidth>();
    forEachOverlapVoxel<VolumesPerAxis, HaloWidth>(
      [&](const tarch::la::Vector<DIMENSIONS, int>& volumeIndex, const int face, const int overlapIndex) {
        for (int unknown = 0; unknown < NumberOfData; unknown++) {
          faceInStorage[face][overlapIndex * NumberOfData + unknown] = average(volumeIndex, unknown);
        }
      }
    );
    const double* faceInputPatches[peano4::FacesPerCell];
    for (int face = 0; face < peano4::FacesPerCell; face++) {
      faceInputPatches[face] = faceInStorage[face].data();
    }

    std::vector<double> nodalStates(Volumes * NodalSize);
    std::vector<double> patchScratch(Reconstruction::template PatchScratchSize<VolumesPerAxis, NumberOfData>);
    Reconstruction::template reconstructPatch<Solver>(
      q.data(),
      faceInputPatches,
      {},
      {},
      nodalStates.data(),
      patchScratch.data(),
      {},
      {}
    );

    double difference = 0.0;
    for (int volume = 0; volume < Volumes; volume++) {
      std::vector<double> nodalState(NodalSize);
      std::vector<double> scratch(Reconstruction::template ScratchSize<NumberOfData>);
      Reconstruction::template reconstructPolynomial<VolumesPerAxis, NumberOfData>(
        q.data(),
        faceInputPatches,
        volumeIndexOf<VolumesPerAxis>(volume),
        nodalState.data(),
        scratch.data()
      );
      for (int entry = 0; entry < NodalSize; entry++) {
        difference = std::max(difference, std::abs(nodalStates[volume * NodalSize + entry] - nodalState[entry]));
      }
    }
    return difference;
  }
} // namespace

UNIT_TEST("WENO reconstructs polynomials exactly") {
  static_assert(WENO<2>::HaloSize == 2);
  static_assert(WENO<3>::HaloSize == 3);
  static_assert(WENO<2>::NeedsCornerHalos);
  static_assert(WENO<3>::NeedsCornerHalos);

  const double secondOrderMinimal = wenoPolynomialReconstructionError<2, 2>();
  const double secondOrderError   = wenoPolynomialReconstructionError<2, 4>();
  const double thirdOrderMinimal  = wenoPolynomialReconstructionError<3, 3>();
  const double thirdOrderError    = wenoPolynomialReconstructionError<3, 6>();

  VALIDATE(secondOrderMinimal < 1e-10, secondOrderMinimal);
  VALIDATE(secondOrderError < 1e-10, secondOrderError);
  VALIDATE(thirdOrderMinimal < 1e-10, thirdOrderMinimal);
  VALIDATE(thirdOrderError < 1e-10, thirdOrderError);
}

/**
 * Both reconstructions run the same arithmetic per line, so they agree up to the rounding of a
 * contracted multiply-add.
 */
UNIT_TEST("Patch reconstruction matches volume reconstruction") {
  const double secondOrderMinimal    = patchReconstructionDifference<2, 2>();
  const double secondOrderDifference = patchReconstructionDifference<2, 4>();
  const double thirdOrderMinimal     = patchReconstructionDifference<3, 3>();
  const double thirdOrderDifference  = patchReconstructionDifference<3, 6>();

  VALIDATE(secondOrderMinimal < 1e-12, secondOrderMinimal);
  VALIDATE(secondOrderDifference < 1e-12, secondOrderDifference);
  VALIDATE(thirdOrderMinimal < 1e-12, thirdOrderMinimal);
  VALIDATE(thirdOrderDifference < 1e-12, thirdOrderDifference);
}

UNIT_TEST("WENO reads corner halos, avoids corner shocks and preserves axis symmetry") {
  using Reconstruction          = WENO<3>;
  using Basis                   = typename Reconstruction::Basis;
  using Solver                  = PatchSolver<4>;
  constexpr int VolumesPerAxis  = 4;
  constexpr int HaloWidth       = Reconstruction::HaloSize;
  constexpr int Volumes         = numberOfVolumesInPatch<VolumesPerAxis>();
  constexpr int NodalSize       = Basis::NodesPerCell * NumberOfData;
  const double  h               = 1.0 / VolumesPerAxis;

  const auto smoothAverage = [h](const tarch::la::Vector<DIMENSIONS, int>& volumeIndex, const int unknown) {
    double value = unknown + 1.0;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      value *= polynomialAverage<2>(volumeIndex(axis) * h, (volumeIndex(axis) + 1) * h);
    }
    return value;
  };

  const auto runPatch = [&](const auto& evaluator) {
    std::vector<double> q(Volumes * NumberOfData);
    for (int volume = 0; volume < Volumes; volume++) {
      for (int unknown = 0; unknown < NumberOfData; unknown++) {
        q[volume * NumberOfData + unknown] = evaluator(volumeIndexOf<VolumesPerAxis>(volume), unknown);
      }
    }
    auto faceInStorage = allocateExtendedFaces<VolumesPerAxis, HaloWidth>();
    forEachOverlapVoxel<VolumesPerAxis, HaloWidth>(
      [&](const tarch::la::Vector<DIMENSIONS, int>& volumeIndex, const int face, const int overlapIndex) {
        for (int unknown = 0; unknown < NumberOfData; unknown++) {
          faceInStorage[face][overlapIndex * NumberOfData + unknown] = evaluator(volumeIndex, unknown);
        }
      }
    );
    const double* faceInputPatches[peano4::FacesPerCell];
    for (int face = 0; face < peano4::FacesPerCell; face++) {
      faceInputPatches[face] = faceInStorage[face].data();
    }
    std::vector<double> nodalStates(Volumes * NodalSize);
    std::vector<double> patchScratch(Reconstruction::template PatchScratchSize<VolumesPerAxis, NumberOfData>);
    Reconstruction::template reconstructPatch<Solver>(
      q.data(),
      faceInputPatches,
      {},
      {},
      nodalStates.data(),
      patchScratch.data(),
      {},
      {}
    );
    return nodalStates;
  };

  // Place a jump strictly inside the lower corner halo (every axis < 0).
  const auto cornerShockAverage = [&](const tarch::la::Vector<DIMENSIONS, int>& volumeIndex, const int unknown) {
    bool inLowerCorner = true;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      inLowerCorner = inLowerCorner and volumeIndex(axis) < 0;
    }
    return smoothAverage(volumeIndex, unknown) + (inLowerCorner ? 10.0 : 0.0);
  };

  const std::vector<double> smoothNodes = runPatch(smoothAverage);
  const std::vector<double> shockNodes  = runPatch(cornerShockAverage);

  double cornerDifference = 0.0;
  for (int entry = 0; entry < NodalSize; entry++) {
    cornerDifference = std::max(cornerDifference, std::abs(shockNodes[entry] - smoothNodes[entry]));
  }
  // WENO genuinely reads the corner halo (nonzero weight perturbation) yet avoids the shock so the
  // corner volume stays close to the smooth polynomial without Gibbs overshoot.
  VALIDATE(cornerDifference > 0.0, cornerDifference);
  VALIDATE(cornerDifference < 1.0e-2, cornerDifference);

  // Axis-symmetric input must produce axis-symmetric nodal reconstructions across every swapped axis pair.
  for (int volume = 0; volume < Volumes; volume++) {
    const auto index = volumeIndexOf<VolumesPerAxis>(volume);
    auto       swappedIndex = index;
    std::swap(swappedIndex(0), swappedIndex(DIMENSIONS - 1));
    const int swappedVolume = peano4::dLinearised(swappedIndex, VolumesPerAxis);
    for (int node = 0; node < Basis::NodesPerCell; node++) {
      const auto nodeCoords = peano4::dDelinearised(node, Basis::NumberOfNodes);
      auto       swappedNodeCoords = nodeCoords;
      std::swap(swappedNodeCoords(0), swappedNodeCoords(DIMENSIONS - 1));
      const int swappedNode = peano4::dLinearised(swappedNodeCoords, Basis::NumberOfNodes);
      for (int unknown = 0; unknown < NumberOfData; unknown++) {
        const double a = shockNodes[(volume * Basis::NodesPerCell + node) * NumberOfData + unknown];
        const double b = shockNodes[(swappedVolume * Basis::NodesPerCell + swappedNode) * NumberOfData + unknown];
        VALIDATE(std::abs(a - b) < 1.0e-12, volume, node, unknown, a, b);
      }
    }
  }
}

namespace exahype2::fv::unittests {
  template <typename ReconstructionPolicy, int Volumes = 4>
  struct PatchLayoutStub final {
    static constexpr int PatchSize                  = Volumes;
    static constexpr int NumberOfUnknowns           = 2;
    static constexpr int NumberOfAuxiliaryVariables = 1;

    using Reconstruction = ReconstructionPolicy;
    struct RuntimeParameters final {};

    static constexpr exahype2::TimeStepping::Rule TimeSteppingRule = exahype2::TimeStepping::Rule::Fixed;
  };
} // namespace exahype2::fv::unittests

namespace {
  using exahype2::fv::unittests::PatchLayoutStub;

  template <int Order>
  void testExtendedHaloRestriction() {
    using Reconstruction = exahype2::fv::reconstruction::WENO<Order, exahype2::fv::reconstruction::weno::JiangShu<8>>;
    using Patch          = exahype2::fv::Patch<PatchLayoutStub<Reconstruction, 4>, double>;
    constexpr int P      = Patch::PatchSize;
    constexpr int H      = Patch::HaloSize;
    constexpr int E      = Patch::HaloExtension;
    constexpr int D      = Patch::NumberOfData;
    constexpr int S      = peano4::SubdivisionFactor;

    const auto affineValue = [](const int layer, const double xFirst, const double xSecond, const int unknown) {
      return (1.25 + 0.35 * layer + 0.15 * unknown) + (1.0 + 0.25 * unknown) * xFirst
        + (0.7 - 0.15 * unknown) * xSecond;
    };

    for (int normal = 0; normal < DIMENSIONS; normal++) {
      const int firstExt  = Patch::getTangentialExtension(normal, normal == 0 ? 1 : 0);
      const int firstSize = P + 2 * firstExt;
      const int secondExt = (DIMENSIONS == 3 and normal == 2) ? E : 0;
      const int secondSize = DIMENSIONS == 3 ? (P + 2 * secondExt) : 1;
      const int faceValues = Patch::getValuesPerFace(normal);

      // 1. Affine profile: exact recovery everywhere (interior, covered coarse ghosts, and farther ghosts).
      std::array<std::vector<double>, peano4::SubfacesPerFace> fineFaces;
      const double*                                            finePointers[peano4::SubfacesPerFace];
      for (int subface = 0; subface < peano4::SubfacesPerFace; subface++) {
        fineFaces[static_cast<std::size_t>(subface)].assign(faceValues, 0.0);
        const int firstSub  = subface % S;
        const int secondSub = subface / S;
        for (int layer = 0; layer < 2 * H; layer++) {
          for (int j = 0; j < secondSize; j++) {
            const int    globalFineJ = DIMENSIONS == 3 ? (secondSub * P + (j - secondExt)) : 0;
            const double xSecond     = DIMENSIONS == 3 ? ((static_cast<double>(globalFineJ) + 0.5) / S) : 0.0;
            for (int i = 0; i < firstSize; i++) {
              const int    globalFineI = firstSub * P + (i - firstExt);
              const double xFirst      = (static_cast<double>(globalFineI) + 0.5) / S;
              const int    index       = exahype2::fv::getFaceVolumeIndex<P, H, E>(normal, layer, i, j) * D;
              for (int u = 0; u < D; u++) {
                fineFaces[static_cast<std::size_t>(subface)][index + u] = affineValue(layer, xFirst, xSecond, u);
              }
            }
          }
        }
        finePointers[subface] = fineFaces[static_cast<std::size_t>(subface)].data();
      }

      for (int side = 0; side < 2; side++) {
        std::vector<double> coarseFace(faceValues, -1.0);
        Patch::restrictHalo(finePointers, coarseFace.data(), side, normal);
        for (int layer = 0; layer < 2 * H; layer++) {
          const bool inHalf = layer / H == side;
          for (int j = 0; j < secondSize; j++) {
            const double xSecond = DIMENSIONS == 3 ? (static_cast<double>(j - secondExt) + 0.5) : 0.0;
            for (int i = 0; i < firstSize; i++) {
              const double xFirst = static_cast<double>(i - firstExt) + 0.5;
              const int    index  = exahype2::fv::getFaceVolumeIndex<P, H, E>(normal, layer, i, j) * D;
              for (int u = 0; u < D; u++) {
                const double expected = inHalf ? affineValue(layer, xFirst, xSecond, u) : -1.0;
                VALIDATE_NUMERICAL_EQUALS(coarseFace[index + u], expected, Order, normal, side, layer, i, j, u);
              }
            }
          }
        }
      }

      // 2. Constant profile: bitwise preservation across every volume of the restricted half.
      std::vector<double> constantFine(faceValues, 0.0);
      for (int layer = 0; layer < 2 * H; layer++) {
        for (int j = 0; j < secondSize; j++) {
          for (int i = 0; i < firstSize; i++) {
            const int index = exahype2::fv::getFaceVolumeIndex<P, H, E>(normal, layer, i, j) * D;
            for (int u = 0; u < D; u++) {
              constantFine[index + u] = 3.141592653589793 + 0.1 * layer + 0.01 * u;
            }
          }
        }
      }
      for (int subface = 0; subface < peano4::SubfacesPerFace; subface++) {
        finePointers[subface] = constantFine.data();
      }
      std::vector<double> constantCoarse(faceValues, -1.0);
      Patch::restrictHalo(finePointers, constantCoarse.data(), 0, normal);
      for (int layer = 0; layer < H; layer++) {
        for (int j = 0; j < secondSize; j++) {
          for (int i = 0; i < firstSize; i++) {
            const int index = exahype2::fv::getFaceVolumeIndex<P, H, E>(normal, layer, i, j) * D;
            for (int u = 0; u < D; u++) {
              VALIDATE_EQUALS(constantCoarse[index + u], constantFine[index + u], Order, normal, layer, i, j, u);
            }
          }
        }
      }

      // 3. Step at fine interface (0 for g < 0, 1 for g >= 0): farther coarse ghosts must not overshoot negative.
      if (firstExt > 0) {
        std::array<std::vector<double>, peano4::SubfacesPerFace> stepFine;
        for (int subface = 0; subface < peano4::SubfacesPerFace; subface++) {
          stepFine[static_cast<std::size_t>(subface)].assign(faceValues, 0.0);
          const int firstSub = subface % S;
          for (int layer = 0; layer < 2 * H; layer++) {
            for (int j = 0; j < secondSize; j++) {
              for (int i = 0; i < firstSize; i++) {
                const int    globalFineI = firstSub * P + (i - firstExt);
                const double value       = globalFineI < 0 ? 0.0 : 1.0;
                const int    index       = exahype2::fv::getFaceVolumeIndex<P, H, E>(normal, layer, i, j) * D;
                for (int u = 0; u < D; u++) {
                  stepFine[static_cast<std::size_t>(subface)][index + u] = value;
                }
              }
            }
          }
          finePointers[subface] = stepFine[static_cast<std::size_t>(subface)].data();
        }
        std::vector<double> stepCoarse(faceValues, -99.0);
        Patch::restrictHalo(finePointers, stepCoarse.data(), 0, normal);
        for (int i = 0; i < firstExt; i++) {
          const int index = exahype2::fv::getFaceVolumeIndex<P, H, E>(normal, 0, i, secondExt) * D;
          VALIDATE_EQUALS(stepCoarse[index], 0.0, Order, normal, i);
        }
      }

#if DIMENSIONS == 3
      // 4. 3D diagonal symmetry on normal == 2: swapping tangential axes commutes bitwise.
      if (normal == 2) {
        std::array<std::vector<double>, peano4::SubfacesPerFace> fineA;
        std::array<std::vector<double>, peano4::SubfacesPerFace> fineB;
        const double*                                            ptrA[peano4::SubfacesPerFace];
        const double*                                            ptrB[peano4::SubfacesPerFace];
        for (int subface = 0; subface < peano4::SubfacesPerFace; subface++) {
          fineA[static_cast<std::size_t>(subface)].assign(faceValues, 0.0);
          fineB[static_cast<std::size_t>(subface)].assign(faceValues, 0.0);
        }
        for (int subJ = 0; subJ < S; subJ++) {
          for (int subI = 0; subI < S; subI++) {
            const int subA = subJ * S + subI;
            const int subB = subI * S + subJ;
            for (int layer = 0; layer < 2 * H; layer++) {
              for (int j = 0; j < secondSize; j++) {
                const int gJ = subJ * P + (j - secondExt);
                for (int i = 0; i < firstSize; i++) {
                  const int    gI    = subI * P + (i - firstExt);
                  const double val   = 2.0 + 0.17 * gI + 0.43 * gJ + 0.01 * gI * gI;
                  const int    idxA  = exahype2::fv::getFaceVolumeIndex<P, H, E>(normal, layer, i, j) * D;
                  const int    idxB  = exahype2::fv::getFaceVolumeIndex<P, H, E>(normal, layer, j, i) * D;
                  for (int u = 0; u < D; u++) {
                    fineA[static_cast<std::size_t>(subA)][idxA + u] = val + 0.05 * u;
                    fineB[static_cast<std::size_t>(subB)][idxB + u] = val + 0.05 * u;
                  }
                }
              }
            }
          }
        }
        for (int subface = 0; subface < peano4::SubfacesPerFace; subface++) {
          ptrA[subface] = fineA[static_cast<std::size_t>(subface)].data();
          ptrB[subface] = fineB[static_cast<std::size_t>(subface)].data();
        }
        std::vector<double> coarseA(faceValues, -1.0);
        std::vector<double> coarseB(faceValues, -1.0);
        Patch::restrictHalo(ptrA, coarseA.data(), 0, normal);
        Patch::restrictHalo(ptrB, coarseB.data(), 0, normal);
        for (int layer = 0; layer < H; layer++) {
          for (int j = 0; j < secondSize; j++) {
            for (int i = 0; i < firstSize; i++) {
              const int idxA = exahype2::fv::getFaceVolumeIndex<P, H, E>(normal, layer, i, j) * D;
              const int idxB = exahype2::fv::getFaceVolumeIndex<P, H, E>(normal, layer, j, i) * D;
              for (int u = 0; u < D; u++) {
                VALIDATE_EQUALS(coarseA[idxA + u], coarseB[idxB + u], Order, layer, i, j, u);
              }
            }
          }
        }
      }
#endif
    }
  }
} // namespace

UNIT_TEST(
  "Extended-halo restriction reproduces affine profiles, preserves constants bitwise, limits kinks and commutes diagonally"
) {
  testExtendedHaloRestriction<2>();
  testExtendedHaloRestriction<3>();
}

namespace {
  template <typename T>
  concept HasVolumesPerLayer = requires { T::VolumesPerLayer; };

  template <typename T>
  concept HasValuesPerHalfFace = requires { T::ValuesPerHalfFace; };

  template <typename T>
  concept HasValuesPerFace = requires { T::ValuesPerFace; };
} // namespace

UNIT_TEST("Axis-independent face-size constants exist only for uniform halo layouts") {
  using ConstantPatch = exahype2::fv::Patch<PatchLayoutStub<exahype2::fv::reconstruction::Constant, 4>, double>;
  using LimitedLinearPatch = exahype2::fv::Patch<
    PatchLayoutStub<exahype2::fv::reconstruction::LimitedLinear<exahype2::fv::limiter::Minmod>, 4>,
    double>;
  using WenoPatch = exahype2::fv::Patch<
    PatchLayoutStub<exahype2::fv::reconstruction::WENO<2, exahype2::fv::reconstruction::weno::JiangShu<8>>, 4>,
    double>;

  static_assert(not ConstantPatch::HasCornerHalos);
  static_assert(HasVolumesPerLayer<ConstantPatch>);
  static_assert(HasValuesPerHalfFace<ConstantPatch>);
  static_assert(HasValuesPerFace<ConstantPatch>);

  static_assert(not LimitedLinearPatch::HasCornerHalos);
  static_assert(HasVolumesPerLayer<LimitedLinearPatch>);
  static_assert(HasValuesPerHalfFace<LimitedLinearPatch>);
  static_assert(HasValuesPerFace<LimitedLinearPatch>);

  static_assert(WenoPatch::HasCornerHalos);
  static_assert(not HasVolumesPerLayer<WenoPatch>);
  static_assert(not HasValuesPerHalfFace<WenoPatch>);
  static_assert(not HasValuesPerFace<WenoPatch>);

  VALIDATE_EQUALS(WenoPatch::getValuesPerFace(0), 2 * 2 * peano4::power(4, DIMENSIONS - 1) * 3);
  VALIDATE_EQUALS(
    WenoPatch::getValuesPerFace(1),
    2 * 2 * (4 + 4) * (DIMENSIONS == 3 ? 4 : 1) * 3
  );
  if constexpr (DIMENSIONS == 3) {
    VALIDATE_EQUALS(WenoPatch::getValuesPerFace(2), 2 * 2 * (4 + 4) * (4 + 4) * 3);
  }
}

namespace exahype2::fv::unittests {
  template <int Order, int VolumesPerAxis = 4>
  struct PositiveDepthRestrictionStub final {
    static constexpr int PatchSize                  = VolumesPerAxis;
    static constexpr int NumberOfUnknowns           = 2;
    static constexpr int NumberOfAuxiliaryVariables = 0;

    using Reconstruction = exahype2::fv::reconstruction::WENO<Order, exahype2::fv::reconstruction::weno::JiangShu<8>>;
    struct RuntimeParameters {};

    static constexpr exahype2::TimeStepping::Rule TimeSteppingRule = exahype2::TimeStepping::Rule::Fixed;

    static INLINE_METHOD GPU_CALLABLE_METHOD bool isPhysicallyAdmissible(
      const double* const NOALIAS Q,
      const int                   numberOfStates,
      const tarch::la::Vector<DIMENSIONS, double>&,
      const tarch::la::Vector<DIMENSIONS, double>&,
      const RuntimeParameters&
    ) {
      constexpr int Stride = NumberOfUnknowns + NumberOfAuxiliaryVariables;
      for (int state = 0; state < numberOfStates; state++) {
        const double depth = Q[state * Stride];
        if (not std::isfinite(depth) or depth < 0.0) {
          return false;
        }
      }
      return true;
    }
  };
} // namespace exahype2::fv::unittests

UNIT_TEST("Extended-halo restriction falls back to the anchor state when extrapolation violates physical admissibility") {
  using Patch = exahype2::fv::Patch<exahype2::fv::unittests::PositiveDepthRestrictionStub<3, 4>, double>;
  constexpr int P = Patch::PatchSize;
  constexpr int H = Patch::HaloSize;
  constexpr int E = Patch::HaloExtension;
  constexpr int D = Patch::NumberOfData;
  constexpr int S = peano4::SubdivisionFactor;
  static_assert(E == 3);

  // Case 1 (normal = 1): covered coarse depths along axis 0 are 0.1, 1.1, 2.1, 3.1, 4.1, 5.1.
  // Extrapolating c = -2, -3 gives -0.9, -1.9 < 0 and must fall back to the anchor (0.1, 9.0),
  // whereas c = 5, 6 gives admissible 6.1, 7.1 and retains exact affine extrapolation.
  {
    const int normal     = 1;
    const int firstExt   = E;
    const int firstSize  = P + 2 * firstExt;
    const int secondSize = DIMENSIONS == 3 ? P : 1;
    const int faceValues = Patch::getValuesPerFace(normal);

    const auto runRamp = [&](const bool reversed) {
      std::array<std::vector<double>, peano4::SubfacesPerFace> fineFaces;
      const double*                                            finePointers[peano4::SubfacesPerFace];
      for (int subface = 0; subface < peano4::SubfacesPerFace; subface++) {
        fineFaces[static_cast<std::size_t>(subface)].assign(faceValues, 0.0);
        finePointers[subface] = fineFaces[static_cast<std::size_t>(subface)].data();
      }
      for (int subface = 0; subface < peano4::SubfacesPerFace; subface++) {
        const int subI = subface % S;
        for (int layer = 0; layer < 2 * H; layer++) {
          for (int j = 0; j < secondSize; j++) {
            for (int i = 0; i < firstSize; i++) {
              const int    gI       = subI * P + (i - firstExt);
              const double cPos     = (static_cast<double>(gI) + 0.5) / static_cast<double>(S) - 0.5;
              const double rampPos  = reversed ? (4.0 - cPos) : (cPos + 1.0);
              const double depth    = 0.1 + rampPos;
              const double momentum = 9.0 + rampPos;
              const int    idx      = exahype2::fv::getFaceVolumeIndex<P, H, E>(normal, layer, i, j) * D;
              fineFaces[static_cast<std::size_t>(subface)][idx]     = depth;
              fineFaces[static_cast<std::size_t>(subface)][idx + 1] = momentum;
            }
          }
        }
      }
      std::vector<double> coarseFace(faceValues, -99.0);
      Patch::restrictHalo(finePointers, coarseFace.data(), 0, normal);
      return coarseFace;
    };

    const auto rising  = runRamp(false);
    const auto falling = runRamp(true);

    for (int layer = 0; layer < H; layer++) {
      for (int j = 0; j < secondSize; j++) {
        for (int i = 0; i < firstSize; i++) {
          const int c   = i - firstExt;
          const int idx = exahype2::fv::getFaceVolumeIndex<P, H, E>(normal, layer, i, j) * D;
          // Rising ramp: c = -2, -3 fall back to anchor c = -1 -> (0.1, 9.0); all others stay affine.
          const double expectedRisingPos = c < -1 ? 0.0 : static_cast<double>(c + 1);
          VALIDATE_NUMERICAL_EQUALS(rising[idx], 0.1 + expectedRisingPos, 1e-12, layer, i, j);
          VALIDATE_NUMERICAL_EQUALS(rising[idx + 1], 9.0 + expectedRisingPos, 1e-12, layer, i, j);

          // Falling ramp: c = 5, 6 fall back to anchor c = 4 -> (0.1, 9.0); all others stay affine.
          const double expectedFallingPos = c > 4 ? 0.0 : static_cast<double>(4 - c);
          VALIDATE_NUMERICAL_EQUALS(falling[idx], 0.1 + expectedFallingPos, 1e-12, layer, i, j);
          VALIDATE_NUMERICAL_EQUALS(falling[idx + 1], 9.0 + expectedFallingPos, 1e-12, layer, i, j);
        }
      }
    }
  }

#if DIMENSIONS == 3
  // Case 2 (3D corner on normal = 2): h(cI, cJ) = 0.5 + 0.4 * (cI + 1) + 0.4 * (cJ + 1).
  // Edges (-2, -1) and (-1, -2) extrapolate to admissible 0.1, while corner (-2, -2) would
  // extrapolate to -0.3 < 0 and must fall back to the anchor 0.5, preserving diagonal symmetry.
  {
    const int normal     = 2;
    const int firstSize  = P + 2 * E;
    const int secondSize = P + 2 * E;
    const int faceValues = Patch::getValuesPerFace(normal);

    std::array<std::vector<double>, peano4::SubfacesPerFace> fineFaces;
    const double*                                            finePointers[peano4::SubfacesPerFace];
    for (int subface = 0; subface < peano4::SubfacesPerFace; subface++) {
      fineFaces[static_cast<std::size_t>(subface)].assign(faceValues, 0.0);
      finePointers[subface] = fineFaces[static_cast<std::size_t>(subface)].data();
    }
    for (int subJ = 0; subJ < S; subJ++) {
      for (int subI = 0; subI < S; subI++) {
        const int subface = subJ * S + subI;
        for (int layer = 0; layer < 2 * H; layer++) {
          for (int j = 0; j < secondSize; j++) {
            const double cJ = (static_cast<double>(subJ * P + (j - E)) + 0.5) / static_cast<double>(S) - 0.5;
            for (int i = 0; i < firstSize; i++) {
              const double cI    = (static_cast<double>(subI * P + (i - E)) + 0.5) / static_cast<double>(S) - 0.5;
              const double depth = 0.5 + 0.4 * (cI + 1.0) + 0.4 * (cJ + 1.0);
              const int    idx   = exahype2::fv::getFaceVolumeIndex<P, H, E>(normal, layer, i, j) * D;
              fineFaces[static_cast<std::size_t>(subface)][idx]     = depth;
              fineFaces[static_cast<std::size_t>(subface)][idx + 1] = 2.0 * depth;
            }
          }
        }
      }
    }
    std::vector<double> coarseFace(faceValues, -99.0);
    Patch::restrictHalo(finePointers, coarseFace.data(), 0, normal);

    const int edgeA   = exahype2::fv::getFaceVolumeIndex<P, H, E>(normal, 0, E - 2, E - 1) * D;
    const int edgeB   = exahype2::fv::getFaceVolumeIndex<P, H, E>(normal, 0, E - 1, E - 2) * D;
    const int corner  = exahype2::fv::getFaceVolumeIndex<P, H, E>(normal, 0, E - 2, E - 2) * D;
    const int anchor  = exahype2::fv::getFaceVolumeIndex<P, H, E>(normal, 0, E - 1, E - 1) * D;
    VALIDATE_NUMERICAL_EQUALS(coarseFace[edgeA], 0.1, 1e-12);
    VALIDATE_NUMERICAL_EQUALS(coarseFace[edgeB], 0.1, 1e-12);
    VALIDATE_EQUALS(coarseFace[edgeA], coarseFace[edgeB]);
    VALIDATE_NUMERICAL_EQUALS(coarseFace[corner], 0.5, 1e-12);
    VALIDATE_EQUALS(coarseFace[corner], coarseFace[anchor]);
    VALIDATE_EQUALS(coarseFace[corner + 1], coarseFace[anchor + 1]);
  }
#endif
}
