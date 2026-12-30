// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "exahype2/MultiresolutionDetail.h"

#include "exahype2/RefinementCommand.h"
#include "peano4/Constants.h"
#include "peano4/Loop.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/Buffer.h"
#include "tarch/accelerator/MemoryLocation.h"
#include "tarch/accelerator/ParallelFor.h"
#include "tarch/accelerator/Range.h"
#include "tarch/accelerator/accelerator.h"
#include "tarch/la/Vector.h"
#include "tarch/testing/UnitTest.h"

namespace {
  TARGET_DECLARE
  constexpr int    VolumesPerAxis      = 4;
  constexpr int    VolumesPerPatch     = peano4::power(VolumesPerAxis, DIMENSIONS);
  constexpr int    NumberOfUnknowns    = 3;
  constexpr int    ValuesPerPatch      = VolumesPerPatch * NumberOfUnknowns;
  constexpr double Eps                 = 1.0e-2;
  constexpr double CoarsenSafetyFactor = 9.0;

  template <typename Value>
  struct Density final {
    INLINE_METHOD GPU_CALLABLE_METHOD double operator()(const Value* const volume) const { return volume[0]; }
  };

  template <typename Value>
  struct Pressure final {
    INLINE_METHOD GPU_CALLABLE_METHOD double operator()(const Value* const volume) const { return volume[2]; }
  };

  struct RefineEveryPatchOnDetail final {
    const double*                patches{nullptr};
    exahype2::RefinementCommand* commands{nullptr};

    INLINE_METHOD GPU_CALLABLE_METHOD void operator()(const int patch) const {
      commands[patch] = exahype2::refineOnDetail(
        patches + static_cast<std::ptrdiff_t>(patch) * ValuesPerPatch,
        exahype2::getVolumeCentresInUnitInterval<VolumesPerAxis>(),
        NumberOfUnknowns,
        Eps,
        CoarsenSafetyFactor,
        Density<double>{},
        Pressure<double>{}
      );
    }
  };

  struct ComputeDetailOfEveryPatch final {
    const double* patches{nullptr};
    double*       details{nullptr};

    INLINE_METHOD GPU_CALLABLE_METHOD void operator()(const int patch) const {
      details[patch] = exahype2::computeMultiresolutionDetail(
        patches + static_cast<std::ptrdiff_t>(patch) * VolumesPerPatch,
        exahype2::getVolumeCentresInUnitInterval<VolumesPerAxis>(),
        1,
        Density<double>{}
      );
    }
  };
  TARGET_DECLARE_END

  constexpr auto VolumeCentres = exahype2::getVolumeCentresInUnitInterval<VolumesPerAxis>();
  constexpr std::array<double, VolumesPerAxis> LobattoNodes{0.0, 0.2763932, 0.7236068, 1.0};

  double getValueOf(const double* const volume) { return volume[0]; }

  double getDetailOf(const std::vector<double>& patch) {
    return exahype2::computeMultiresolutionDetail(patch.data(), VolumeCentres, 1, getValueOf);
  }

  double getVolumeCoordinate(const int volume) {
    return (static_cast<double>(volume) + 0.5) / static_cast<double>(VolumesPerAxis) - 0.5;
  }

  std::vector<double> getAsymmetricPatch() {
    std::vector<double> patch(VolumesPerPatch);
    peano4::dForEach(VolumesPerAxis, [&](const tarch::la::Vector<DIMENSIONS, int>& volume) {
      double value = 1.0 + std::sin(3.0 * getVolumeCoordinate(volume(0)));
      for (int axis = 1; axis < DIMENSIONS; axis++) {
        value += 0.3 * std::cos(2.0 * getVolumeCoordinate(volume(axis)))
          + 0.7 * getVolumeCoordinate(volume(0)) * getVolumeCoordinate(volume(axis));
      }
      patch[peano4::dLinearised(volume, VolumesPerAxis)] = value;
    });
    return patch;
  }

  std::vector<double> getSmoothPatch() {
    std::vector<double> patch(static_cast<std::size_t>(ValuesPerPatch), 0.0);
    peano4::dForEach(VolumesPerAxis, [&](const tarch::la::Vector<DIMENSIONS, int>& volume) {
      const int index  = peano4::dLinearised(volume, VolumesPerAxis) * NumberOfUnknowns;
      patch[index]     = 1.0 + 0.25 * volume(0) - 0.5 * volume(1);
      patch[index + 1] = -3.0;
      patch[index + 2] = 2.0;
    });
    return patch;
  }

  std::vector<double> getPatchWithAPressureJump() {
    std::vector<double> patch = getSmoothPatch();
    peano4::dForEach(VolumesPerAxis, [&](const tarch::la::Vector<DIMENSIONS, int>& volume) {
      const int index  = peano4::dLinearised(volume, VolumesPerAxis) * NumberOfUnknowns;
      patch[index + 2] = volume(0) < VolumesPerAxis / 2 ? 2.0 : 20.0;
    });
    return patch;
  }
} // namespace

UNIT_TEST("The volume centres of the unit interval lie at odd multiples of half the volume size") {
  GIVEN("The unit interval divided into the four volumes of a patch axis") {
    WHEN("The centres of the volumes are computed") {
      static constexpr auto Centres = exahype2::getVolumeCentresInUnitInterval<VolumesPerAxis>();

      THEN("Every centre lies at an odd multiple of half the volume size") {
        for (std::size_t volume = 0; volume < Centres.size(); volume++) {
          VALIDATE_NUMERICAL_EQUALS(Centres[volume], getVolumeCoordinate(static_cast<int>(volume)) + 0.5, volume);
        }
      }
    }
  }
}

UNIT_TEST("A constant field has zero detail in double and in single precision") {
  GIVEN("A patch of the value one in double and in single precision") {
    const std::vector<double> patch(VolumesPerPatch, 1.0);
    const std::vector<float>  singlePrecisionPatch(VolumesPerPatch, 1.0F);

    WHEN("The detail criterion evaluates both patches") {
      const double detail                = getDetailOf(patch);
      const double singlePrecisionDetail = exahype2::computeMultiresolutionDetail(
        singlePrecisionPatch.data(),
        VolumeCentres,
        1,
        [](const float* const volume) { return volume[0]; }
      );

      THEN("Both details are zero") {
        VALIDATE_NUMERICAL_EQUALS(detail, 0.0);
        VALIDATE_NUMERICAL_EQUALS(singlePrecisionDetail, 0.0);
      }
    }
  }
}

UNIT_TEST("An affine field has zero detail") {
  GIVEN("A patch whose value grows affinely along every axis") {
    std::vector<double> patch(VolumesPerPatch);
    peano4::dForEach(VolumesPerAxis, [&](const tarch::la::Vector<DIMENSIONS, int>& volume) {
      double value = 1.0;
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        value += static_cast<double>(axis + 2) * getVolumeCoordinate(volume(axis));
      }
      patch[peano4::dLinearised(volume, VolumesPerAxis)] = value;
    });

    WHEN("The detail criterion evaluates the patch") {
      const double detail = getDetailOf(patch);

      THEN("The detail is zero") { VALIDATE_NUMERICAL_EQUALS(detail, 0.0); }
    }
  }
}

UNIT_TEST("A jump between two halves of the patch has a detail far above the one of a ramp along the same axis") {
  GIVEN("A patch that jumps from one to two halfway along the first axis and a ramp along the same axis") {
    std::vector<double> step(VolumesPerPatch);
    std::vector<double> ramp(VolumesPerPatch);
    peano4::dForEach(VolumesPerAxis, [&](const tarch::la::Vector<DIMENSIONS, int>& volume) {
      const int index = peano4::dLinearised(volume, VolumesPerAxis);
      step[index]     = (volume(0) < VolumesPerAxis / 2) ? 1.0 : 2.0;
      ramp[index]     = 1.0 + getVolumeCoordinate(volume(0));
    });

    WHEN("The detail criterion evaluates both patches") {
      const double stepDetail = getDetailOf(step);
      const double rampDetail = getDetailOf(ramp);

      THEN("The detail of the jump exceeds 0.05 and a million times the detail of the ramp") {
        VALIDATE(stepDetail > 0.05);
        VALIDATE(stepDetail > 1.0e6 * (rampDetail + 1.0e-15));
      }
    }
  }
}

UNIT_TEST("Every reflection and axis swap of a patch yields the bitwise-identical detail for both node layouts") {
  GIVEN("An asymmetric patch and two node layouts, the volume centres and the Lobatto nodes") {
    const std::vector<double>   patch = getAsymmetricPatch();
    static constexpr std::array NodeLayouts{VolumeCentres, LobattoNodes};

    WHEN("The test computes the details of the patch and of its reflections and axis swaps in both node layouts") {
      std::vector<double>              patchDetails;
      std::vector<std::vector<double>> reflectionDetails;
      std::vector<std::vector<double>> swapDetails;
      std::vector<double>              transformed(VolumesPerPatch);
      for (const auto& nodes : NodeLayouts) {
        patchDetails.push_back(exahype2::computeMultiresolutionDetail(patch.data(), nodes, 1, getValueOf));

        std::vector<double>& reflectionDetailsOfTheLayout = reflectionDetails.emplace_back();
        for (int axis = 0; axis < DIMENSIONS; axis++) {
          peano4::dForEach(VolumesPerAxis, [&](const tarch::la::Vector<DIMENSIONS, int>& volume) {
            tarch::la::Vector<DIMENSIONS, int> reflected = volume;
            reflected(axis)                              = VolumesPerAxis - 1 - volume(axis);
            transformed[peano4::dLinearised(volume, VolumesPerAxis)] =
              patch[peano4::dLinearised(reflected, VolumesPerAxis)];
          });
          reflectionDetailsOfTheLayout.push_back(
            exahype2::computeMultiresolutionDetail(transformed.data(), nodes, 1, getValueOf)
          );
        }

        std::vector<double>& swapDetailsOfTheLayout = swapDetails.emplace_back();
        for (int firstAxis = 0; firstAxis < DIMENSIONS; firstAxis++) {
          for (int secondAxis = firstAxis + 1; secondAxis < DIMENSIONS; secondAxis++) {
            peano4::dForEach(VolumesPerAxis, [&](const tarch::la::Vector<DIMENSIONS, int>& volume) {
              tarch::la::Vector<DIMENSIONS, int> swapped = volume;
              swapped(firstAxis)                         = volume(secondAxis);
              swapped(secondAxis)                        = volume(firstAxis);
              transformed[peano4::dLinearised(volume, VolumesPerAxis)] =
                patch[peano4::dLinearised(swapped, VolumesPerAxis)];
            });
            swapDetailsOfTheLayout.push_back(
              exahype2::computeMultiresolutionDetail(transformed.data(), nodes, 1, getValueOf)
            );
          }
        }
      }

      THEN("The detail of the patch exceeds 1e-6 and every reflection and axis swap reproduces it bitwise") {
        for (std::size_t layout = 0; layout < NodeLayouts.size(); layout++) {
          VALIDATE(patchDetails[layout] > 1.0e-6, layout);
          for (const double reflectionDetail : reflectionDetails[layout]) {
            VALIDATE_EQUALS(reflectionDetail, patchDetails[layout], layout);
          }
          for (const double swapDetail : swapDetails[layout]) {
            VALIDATE_EQUALS(swapDetail, patchDetails[layout], layout);
          }
        }
      }
    }
  }
}

UNIT_TEST("A NaN or an infinite value in a patch yields an infinite detail") {
  GIVEN("A patch of the value one") {
    std::vector<double> patch(VolumesPerPatch, 1.0);

    WHEN("The detail criterion evaluates the patch") {
      const double detail = getDetailOf(patch);

      THEN("The detail is zero") { VALIDATE_NUMERICAL_EQUALS(detail, 0.0); }
    }

    WHEN("A NaN overwrites the middle volume and the detail criterion evaluates the patch") {
      patch[VolumesPerPatch / 2] = std::numeric_limits<double>::quiet_NaN();
      const double detail        = getDetailOf(patch);

      THEN("The detail is infinite") { VALIDATE(std::isinf(detail)); }
    }

    WHEN("An infinite value overwrites the middle volume and the detail criterion evaluates the patch") {
      patch[VolumesPerPatch / 2] = std::numeric_limits<double>::infinity();
      const double detail        = getDetailOf(patch);

      THEN("The detail is infinite") { VALIDATE(std::isinf(detail)); }
    }
  }
}

UNIT_TEST("A field affine in the Lobatto nodes fits exactly with these nodes and misfits with the volume centres") {
  GIVEN("A patch whose value grows affinely in the Lobatto nodes along every axis") {
    std::vector<double> patch(VolumesPerPatch, 0.0);
    peano4::dForEach(VolumesPerAxis, [&](const tarch::la::Vector<DIMENSIONS, int>& node) {
      double value = 1.0;
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        value += (2.0 + axis) * LobattoNodes[static_cast<std::size_t>(node(axis))];
      }
      patch[peano4::dLinearised(node, VolumesPerAxis)] = value;
    });

    WHEN("The detail criterion evaluates the patch with both node layouts") {
      const double detailAtTheLobattoNodes =
        exahype2::computeMultiresolutionDetail(patch.data(), LobattoNodes, 1, getValueOf);
      const double detailAtTheVolumeCentres = getDetailOf(patch);

      THEN("The detail at the Lobatto nodes is zero and the one at the volume centres exceeds 1e-3") {
        VALIDATE_NUMERICAL_EQUALS(detailAtTheLobattoNodes, 0.0);
        VALIDATE(detailAtTheVolumeCentres > 1e-3);
      }
    }
  }
}

UNIT_TEST("The indicator reads one of several unknowns per volume and the other unknowns leave the detail unchanged") {
  GIVEN("A patch whose three unknowns store a jump, an affine field and a quadratic field") {
    std::vector<double> patch(static_cast<std::size_t>(ValuesPerPatch), 0.0);
    peano4::dForEach(VolumesPerAxis, [&](const tarch::la::Vector<DIMENSIONS, int>& volume) {
      const int index  = peano4::dLinearised(volume, VolumesPerAxis) * NumberOfUnknowns;
      patch[index]     = volume(0) < VolumesPerAxis / 2 ? -5.0 : 5.0;
      patch[index + 1] = 2.0 + 0.5 * volume(0) + 0.25 * volume(1);
      patch[index + 2] = 1000.0 * volume(0) * volume(0);
    });

    WHEN("The indicators of the affine and of the jumping unknown compute their details") {
      const double smoothDetail = exahype2::computeMultiresolutionDetail(
        patch.data(),
        VolumeCentres,
        NumberOfUnknowns,
        [](const double* const volume) { return volume[1]; }
      );
      const double stepDetail = exahype2::computeMultiresolutionDetail(
        patch.data(),
        VolumeCentres,
        NumberOfUnknowns,
        [](const double* const volume) { return volume[0]; }
      );

      THEN("The affine unknown has zero detail and the jumping unknown a detail above 0.1") {
        VALIDATE_NUMERICAL_EQUALS(smoothDetail, 0.0);
        VALIDATE(stepDetail > 1e-1);
      }
    }
  }
}

UNIT_TEST("A patch of one volume has zero detail") {
  GIVEN("A patch of the one value 42") {
    constexpr double SingleValue = 42.0;

    WHEN("The detail criterion evaluates the patch at its one volume centre") {
      const double detail = exahype2::computeMultiresolutionDetail(
        &SingleValue,
        exahype2::getVolumeCentresInUnitInterval<1>(),
        1,
        getValueOf
      );

      THEN("The detail is zero") { VALIDATE_EQUALS(detail, 0.0); }
    }
  }
}

UNIT_TEST("The command of a detail refines above eps, erases below eps over the safety factor and keeps otherwise") {
  GIVEN("The details 2e-2, 1e-2, 5e-3, eps over the safety factor, 1e-4 and zero") {
    constexpr double DetailAboveEps     = 2.0e-2;
    constexpr double DetailAtEps        = 1.0e-2;
    constexpr double DetailBelowEps     = 5.0e-3;
    constexpr double DetailAtEraseBound = Eps / CoarsenSafetyFactor;
    constexpr double SmallDetail        = 1.0e-4;
    constexpr double ZeroDetail         = 0.0;

    WHEN("The detail criterion derives the command of every detail") {
      const exahype2::RefinementCommand commandAboveEps =
        exahype2::getRefinementCommandFromDetail(DetailAboveEps, Eps, CoarsenSafetyFactor);
      const exahype2::RefinementCommand commandAtEps =
        exahype2::getRefinementCommandFromDetail(DetailAtEps, Eps, CoarsenSafetyFactor);
      const exahype2::RefinementCommand commandBelowEps =
        exahype2::getRefinementCommandFromDetail(DetailBelowEps, Eps, CoarsenSafetyFactor);
      const exahype2::RefinementCommand commandAtEraseBound =
        exahype2::getRefinementCommandFromDetail(DetailAtEraseBound, Eps, CoarsenSafetyFactor);
      const exahype2::RefinementCommand commandOfSmallDetail =
        exahype2::getRefinementCommandFromDetail(SmallDetail, Eps, CoarsenSafetyFactor);
      const exahype2::RefinementCommand commandOfZeroDetail =
        exahype2::getRefinementCommandFromDetail(ZeroDetail, Eps, CoarsenSafetyFactor);

      THEN("The command refines above eps, erases for 1e-4 and for zero and keeps for the other details") {
        VALIDATE(commandAboveEps == exahype2::RefinementCommand::Refine);
        VALIDATE(commandAtEps == exahype2::RefinementCommand::Keep);
        VALIDATE(commandBelowEps == exahype2::RefinementCommand::Keep);
        VALIDATE(commandAtEraseBound == exahype2::RefinementCommand::Keep);
        VALIDATE(commandOfSmallDetail == exahype2::RefinementCommand::Erase);
        VALIDATE(commandOfZeroDetail == exahype2::RefinementCommand::Erase);
      }
    }
  }
}

UNIT_TEST("The detail criterion keeps a null patch, erases an affine patch and refines a pressure jump") {
  GIVEN("A null patch, a smooth patch and a patch with a pressure jump in double and in single precision") {
    const double* const       nullPatch   = nullptr;
    const std::vector<double> smoothPatch = getSmoothPatch();
    const std::vector<double> jumpPatch   = getPatchWithAPressureJump();
    const std::vector<float>  singlePrecisionPatch(jumpPatch.begin(), jumpPatch.end());

    WHEN("The detail criterion evaluates every patch with the density or with the density and the pressure") {
      const exahype2::RefinementCommand commandOfTheNullPatch = exahype2::refineOnDetail(
        nullPatch,
        VolumeCentres,
        NumberOfUnknowns,
        Eps,
        CoarsenSafetyFactor,
        Density<double>{}
      );
      const exahype2::RefinementCommand commandOfTheSmoothPatch = exahype2::refineOnDetail(
        smoothPatch.data(),
        VolumeCentres,
        NumberOfUnknowns,
        Eps,
        CoarsenSafetyFactor,
        Density<double>{},
        Pressure<double>{}
      );
      const exahype2::RefinementCommand commandOfTheDensityOfTheJumpPatch = exahype2::refineOnDetail(
        jumpPatch.data(),
        VolumeCentres,
        NumberOfUnknowns,
        Eps,
        CoarsenSafetyFactor,
        Density<double>{}
      );
      const exahype2::RefinementCommand commandOfTheJumpPatch = exahype2::refineOnDetail(
        jumpPatch.data(),
        VolumeCentres,
        NumberOfUnknowns,
        Eps,
        CoarsenSafetyFactor,
        Density<double>{},
        Pressure<double>{}
      );
      const exahype2::RefinementCommand commandOfTheSinglePrecisionPatch = exahype2::refineOnDetail(
        singlePrecisionPatch.data(),
        VolumeCentres,
        NumberOfUnknowns,
        Eps,
        CoarsenSafetyFactor,
        Density<float>{},
        Pressure<float>{}
      );

      THEN("The null patch keeps, the smooth indicators erase and the pressure jump refines in both precisions") {
        VALIDATE(commandOfTheNullPatch == exahype2::RefinementCommand::Keep);
        VALIDATE(commandOfTheSmoothPatch == exahype2::RefinementCommand::Erase);
        VALIDATE(commandOfTheDensityOfTheJumpPatch == exahype2::RefinementCommand::Erase);
        VALIDATE(commandOfTheJumpPatch == exahype2::RefinementCommand::Refine);
        VALIDATE(commandOfTheSinglePrecisionPatch == exahype2::RefinementCommand::Refine);
      }
    }
  }
}

UNIT_TEST("A device kernel derives the same refinement commands from patches in device memory as the host") {
  GIVEN("A smooth patch and a patch with a pressure jump in device memory") {
    constexpr int             NumberOfPatches = 2;
    const std::vector<double> smoothPatch     = getSmoothPatch();
    const std::vector<double> jumpPatch       = getPatchWithAPressureJump();
    std::vector<double>       patches(smoothPatch);
    patches.insert(patches.end(), jumpPatch.begin(), jumpPatch.end());
    tarch::accelerator::Buffer<double> devicePatches(patches.size(), tarch::MemoryLocation::Device);
    devicePatches.setValues(patches);

    WHEN("A device kernel refines every patch on the detail of the density and the pressure") {
      tarch::accelerator::Buffer<exahype2::RefinementCommand> commands(NumberOfPatches, tarch::MemoryLocation::Device);
      tarch::accelerator::parallelFor(
        tarch::accelerator::Range(NumberOfPatches),
        RefineEveryPatchOnDetail{devicePatches.getData(), commands.getData()}
      );
      const std::vector<exahype2::RefinementCommand> deviceCommands = commands.getValues();

      THEN("The smooth patch erases and the patch with the jump refines") {
        VALIDATE(deviceCommands[0] == exahype2::RefinementCommand::Erase);
        VALIDATE(deviceCommands[1] == exahype2::RefinementCommand::Refine);
      }
    }
  }
}

UNIT_TEST("A device kernel derives the bitwise-identical detail from a patch and from its first two axes swapped") {
  GIVEN("An asymmetric patch and the same patch with its first two axes swapped in device memory") {
    constexpr int             NumberOfPatches = 2;
    const std::vector<double> patch           = getAsymmetricPatch();
    std::vector<double>       patches(NumberOfPatches * VolumesPerPatch);
    peano4::dForEach(VolumesPerAxis, [&](const tarch::la::Vector<DIMENSIONS, int>& volume) {
      tarch::la::Vector<DIMENSIONS, int> swapped = volume;
      swapped(0)                                 = volume(1);
      swapped(1)                                 = volume(0);
      const int index                            = peano4::dLinearised(volume, VolumesPerAxis);
      patches[index]                             = patch[index];
      patches[VolumesPerPatch + index]           = patch[peano4::dLinearised(swapped, VolumesPerAxis)];
    });
    tarch::accelerator::Buffer<double> devicePatches(patches.size(), tarch::MemoryLocation::Device);
    devicePatches.setValues(patches);

    WHEN("A device kernel computes the detail of the density of both patches") {
      tarch::accelerator::Buffer<double> details(NumberOfPatches, tarch::MemoryLocation::Device);
      tarch::accelerator::parallelFor(
        tarch::accelerator::Range(NumberOfPatches),
        ComputeDetailOfEveryPatch{devicePatches.getData(), details.getData()}
      );
      const std::vector<double> deviceDetails = details.getValues();

      THEN("The detail of the patch is positive and the swapped patch has the same detail bitwise") {
        VALIDATE(deviceDetails[0] > 1.0e-6, deviceDetails[0]);
        VALIDATE_EQUALS(deviceDetails[1], deviceDetails[0]);
      }
    }
  }
}
