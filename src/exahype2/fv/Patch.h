// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "exahype2/TimeStepping.h"
#include "peano4/Constants.h"
#include "peano4/CellConnectivity.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/accelerator/ParallelFor.h"
#include "tarch/la/Vector.h"

/**
 * @file
 * This file declares the operations on the patch of one cell that every finite-volume solver
 * family shares. A patch holds PatchSize^DIMENSIONS volumes with one value per unknown and
 * auxiliary variable. The first axis of a patch runs fastest. A face holds 2 * HaloSize layers of
 * volumes along its normal with the layers of the lower side first. When a reconstruction policy
 * needs corner halos, tangential axes lower than the face normal are extended by HaloSize on both
 * sides so dimensional projection fills every corner and 3D edge without overlap. The first
 * tangential axis of a face runs fastest. The cell on each side of a face writes the layers on its
 * side.
 */
namespace exahype2::fv {
  template <typename Derived, typename ComputePrecision>
  class Patch;

  /**
   * A halo stencil is an empty reconstruction type whose constant HaloSize is the number of layers
   * of the halo its stencil reads. exahype2::fv::Patch and exahype2::fv::Solver read only this.
   */
  template <typename ReconstructionPolicy>
  concept HaloStencil = std::is_empty_v<ReconstructionPolicy> and requires {
    { ReconstructionPolicy::HaloSize } -> std::convertible_to<int>;
  };

  template <typename ReconstructionPolicy>
  [[nodiscard]] INLINE_METHOD constexpr bool hasCornerHalos() noexcept {
    if constexpr (requires { ReconstructionPolicy::NeedsCornerHalos; }) {
      return ReconstructionPolicy::NeedsCornerHalos;
    } else {
      return false;
    }
  }

  template <typename SolverType>
  [[nodiscard]] INLINE_METHOD constexpr int getHaloExtension() noexcept {
    if constexpr (requires { SolverType::HaloExtension; }) {
      return SolverType::HaloExtension;
    } else if constexpr (requires { typename SolverType::Reconstruction; }) {
      return hasCornerHalos<typename SolverType::Reconstruction>() ? SolverType::Reconstruction::HaloSize : 0;
    } else {
      return 0;
    }
  }

  TARGET_DECLARE
  template <int Dimensions>
  INLINE_METHOD GPU_CALLABLE_METHOD tarch::la::Vector<Dimensions, double> getVolumeSize(
    const tarch::la::Vector<Dimensions, double>& cellSize,
    int                                          volumesPerAxis
  );

  template <int Dimensions>
  INLINE_METHOD GPU_CALLABLE_METHOD tarch::la::Vector<Dimensions, double> getVolumeCentre(
    const tarch::la::Vector<Dimensions, double>& cellCentre,
    const tarch::la::Vector<Dimensions, double>& cellSize,
    int                                          volumesPerAxis,
    const tarch::la::Vector<Dimensions, int>&    volume
  );

  INLINE_METHOD GPU_CALLABLE_METHOD tarch::la::Vector<DIMENSIONS, double> wrapPeriodicCoordinates(
    tarch::la::Vector<DIMENSIONS, double>        position,
    int                                          periodicBoundaryMask,
    const tarch::la::Vector<DIMENSIONS, double>& domainOffset,
    const tarch::la::Vector<DIMENSIONS, double>& domainWidth,
    int                                          excludedAxis = -1
  );

  template <int VolumesPerAxis, int HaloSize, int TangentialExtension = 0>
  INLINE_METHOD GPU_CALLABLE_METHOD int getFaceVolumeIndex(
    int normal,
    int layer,
    int firstTangential,
    int secondTangential
  );

  INLINE_METHOD GPU_CALLABLE_METHOD int getFaceVolumeIndex(
    const tarch::la::Vector<DIMENSIONS, int>& volume,
    int                                       volumesPerAxis,
    int                                       haloSize,
    int                                       normal,
    int                                       tangentialExtension = 0
  );

  template <
    int VolumesPerAxis,
    int HaloSize,
    int NumberOfData,
    int TangentialExtension,
    typename StoragePrecision,
    typename FacePointer>
  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD const StoragePrecision* getVolumeState(
    const StoragePrecision* NOALIAS           patch,
    const FacePointer*                        faces,
    const tarch::la::Vector<DIMENSIONS, int>& volume
  );

  template <typename Maximum, typename Eigenvalue>
  INLINE_METHOD GPU_CALLABLE_METHOD void accumulateMaxEigenvalue(Maximum& maximum, Eigenvalue eigenvalue);
  TARGET_DECLARE_END
} // namespace exahype2::fv

namespace exahype2::fv {
  template <typename SolverType>
  [[nodiscard]] INLINE_METHOD constexpr bool solverHasCornerHalos() noexcept {
    if constexpr (requires { typename SolverType::Reconstruction; }) {
      return hasCornerHalos<typename SolverType::Reconstruction>();
    } else {
      return false;
    }
  }

  template <typename SolverType>
  [[nodiscard]] INLINE_METHOD constexpr int getSolverHaloSize() noexcept {
    if constexpr (requires { typename SolverType::Reconstruction; }) {
      return SolverType::Reconstruction::HaloSize;
    } else {
      return 0;
    }
  }

  template <bool HasCornerHalos, int PatchSize, int HaloSize, int NumberOfData>
  struct UniformFaceLayout {};

  template <int PatchSize, int HaloSize, int NumberOfData>
  struct UniformFaceLayout<false, PatchSize, HaloSize, NumberOfData> {
    static constexpr int VolumesPerLayer   = peano4::power(PatchSize, DIMENSIONS - 1);
    static constexpr int ValuesPerHalfFace = HaloSize * VolumesPerLayer * NumberOfData;
    static constexpr int ValuesPerFace     = 2 * ValuesPerHalfFace;
  };
} // namespace exahype2::fv

TARGET_DECLARE
/**
 * Patch holds the operations of the generated solver class Derived on the patch of one cell that
 * do not depend on the solver family: the initial condition, the boundary conditions, the halo
 * of the faces, the transfer between the levels and the wave speeds and errors of a patch. The
 * constant Derived::Reconstruction::HaloSize fixes the layers of a face.
 */
template <typename Derived, typename ComputePrecision>
class exahype2::fv::Patch
  : public exahype2::fv::UniformFaceLayout<
      exahype2::fv::solverHasCornerHalos<Derived>(),
      Derived::PatchSize,
      exahype2::fv::getSolverHaloSize<Derived>(),
      Derived::NumberOfUnknowns + Derived::NumberOfAuxiliaryVariables> {
public:
  static constexpr int  PatchSize                  = Derived::PatchSize;
  static constexpr int  NumberOfUnknowns           = Derived::NumberOfUnknowns;
  static constexpr int  NumberOfAuxiliaryVariables = Derived::NumberOfAuxiliaryVariables;
  static constexpr int  NumberOfData               = NumberOfUnknowns + NumberOfAuxiliaryVariables;
  static constexpr int  HaloSize                   = Derived::Reconstruction::HaloSize;
  static constexpr bool HasCornerHalos             = exahype2::fv::hasCornerHalos<typename Derived::Reconstruction>();
  static constexpr int  HaloExtension              = HasCornerHalos ? HaloSize : 0;
  static constexpr int  VolumesPerPatch            = peano4::power(PatchSize, DIMENSIONS);
  static constexpr int  ValuesPerPatch             = VolumesPerPatch * NumberOfData;
  static constexpr bool ReportEigenvalues = Derived::TimeSteppingRule == exahype2::TimeStepping::Rule::Adaptive;

  using RuntimeParameters = typename Derived::RuntimeParameters;

  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getTangentialExtension(
    int normal,
    int axis
  ) noexcept;

  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getTangentialExtent(
    int normal,
    int axis
  ) noexcept;

  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getVolumesPerLayer(int normal) noexcept;

  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getValuesPerHalfFace(int normal) noexcept;

  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getValuesPerFace(int normal) noexcept;

  [[nodiscard]] static INLINE_METHOD constexpr std::array<int, DIMENSIONS> getValuesPerFaceByAxis() noexcept;

  template <typename StoragePrecision>
  static INLINE_METHOD void initialise(
    StoragePrecision* NOALIAS                    patch,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    const RuntimeParameters&                     parameters
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void applyBoundaryConditions(
    StoragePrecision* NOALIAS                    face,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    int                                          faceNumber,
    int                                          tangentialVolume,
    const RuntimeParameters&                     parameters,
    int                                          periodicBoundaryMask = 0,
    const tarch::la::Vector<DIMENSIONS, double>& domainOffset         = tarch::la::Vector<DIMENSIONS, double>(0.0),
    const tarch::la::Vector<DIMENSIONS, double>& domainWidth          = tarch::la::Vector<DIMENSIONS, double>(0.0)
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void projectOntoFaces(
    const StoragePrecision* NOALIAS patch,
    StoragePrecision* NOALIAS const faces[peano4::FacesPerCell]
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void projectOntoFacesInTeam(
    tarch::accelerator::TeamHandle  team,
    const StoragePrecision* NOALIAS patch,
    StoragePrecision* NOALIAS const faces[peano4::FacesPerCell]
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void projectOntoFacesOfAxis(
    int                             normal,
    const StoragePrecision* NOALIAS patch,
    StoragePrecision* NOALIAS const faces[peano4::FacesPerCell]
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void projectOntoFacesOfAxisInTeam(
    tarch::accelerator::TeamHandle  team,
    int                             normal,
    const StoragePrecision* NOALIAS patch,
    StoragePrecision* NOALIAS const faces[peano4::FacesPerCell]
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void interpolateHalo(
    const StoragePrecision* NOALIAS coarseFace,
    StoragePrecision* NOALIAS       fineFace,
    int                             side,
    int                             normal,
    int                             subface
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void injectHalo(
    const StoragePrecision* NOALIAS coarseFace,
    StoragePrecision* NOALIAS       fineFace,
    int                             side,
    int                             normal,
    int                             subface
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void restrictHalo(
    const StoragePrecision* const NOALIAS        fineFaces[peano4::SubfacesPerFace],
    StoragePrecision* NOALIAS                    coarseFace,
    int                                          side,
    int                                          normal,
    const tarch::la::Vector<DIMENSIONS, double>& faceCentre           = tarch::la::Vector<DIMENSIONS, double>(0.0),
    const tarch::la::Vector<DIMENSIONS, double>& coarseCellSize       = tarch::la::Vector<DIMENSIONS, double>(1.0),
    const RuntimeParameters&                     parameters           = RuntimeParameters{},
    int                                          periodicBoundaryMask = 0,
    const tarch::la::Vector<DIMENSIONS, double>& domainOffset         = tarch::la::Vector<DIMENSIONS, double>(0.0),
    const tarch::la::Vector<DIMENSIONS, double>& domainWidth          = tarch::la::Vector<DIMENSIONS, double>(0.0)
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void interpolateVolume(
    const StoragePrecision* NOALIAS parent,
    StoragePrecision* NOALIAS       child,
    int                             childPosition,
    int                             fineVolume
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void restrictVolume(
    const StoragePrecision* const NOALIAS children[peano4::ChildrenPerCell],
    StoragePrecision* NOALIAS             parent,
    int                                   coarseVolume
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void postprocessUpdatedPatch(
    StoragePrecision* NOALIAS                    updated,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    const RuntimeParameters&                     parameters
  );

  template <typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD double reduceMaxEigenvalue(
    const StoragePrecision* NOALIAS              patch,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    const RuntimeParameters&                     parameters
  );

  template <typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD double getMaxEigenvalueOfVolume(
    int                                          volume,
    const StoragePrecision* NOALIAS              patch,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    const RuntimeParameters&                     parameters
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void measureErrors(
    const StoragePrecision* NOALIAS              patch,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    double* NOALIAS                              errors,
    const RuntimeParameters&                     parameters
  );

  [[nodiscard]] static INLINE_METHOD int getTeamThreads();

protected:
  template <typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD tarch::la::Vector<DIMENSIONS, ComputePrecision>
  getWaveSpeedsOfVolume(
    int                                          volume,
    const StoragePrecision* NOALIAS              patch,
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    const RuntimeParameters&                     parameters
  );

private:
  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void projectOntoFacesWithThreadsOfTeam(
    tarch::accelerator::TeamHandle  team,
    const StoragePrecision* NOALIAS patch,
    StoragePrecision* NOALIAS const faces[peano4::FacesPerCell]
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void projectOntoFacesOfAxisWithThreadsOfTeam(
    tarch::accelerator::TeamHandle  team,
    int                             normal,
    const StoragePrecision* NOALIAS patch,
    StoragePrecision* NOALIAS const faces[peano4::FacesPerCell]
  );

  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD int getPatchVolumeOfHalfFaceVolume(
    int faceNumber,
    int halfFaceVolume
  );

  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD tarch::la::Vector<DIMENSIONS, int>
  getPatchVolumeCoordinatesOfHalfFaceVolume(int faceNumber, int halfFaceVolume);

  template <typename Value, typename Functor>
  static INLINE_METHOD constexpr void forEachVolume(
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    Value*                                       values,
    Functor&&                                    functor
  );
};
TARGET_DECLARE_END

#include "exahype2/fv/Patch.cpph"
