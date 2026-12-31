// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "exahype2/TimeStepping.h"
#include "exahype2/terms/DiffusiveSourceTerm.h"
#include "exahype2/terms/Flux.h"
#include "exahype2/terms/NonconservativeProduct.h"
#include "exahype2/terms/RiemannSolver.h"
#include "exahype2/terms/SourceTerm.h"
#include "peano4/CellConnectivity.h"
#include "peano4/Constants.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/accelerator/ParallelFor.h"
#include "tarch/la/Vector.h"

/**
 * @file
 * Declares the finite-volume scheme on the patch of one cell and the pieces that the reconstruction
 * schemes build on.
 */
namespace exahype2::fv {
  template <typename Derived, typename ComputePrecision>
  class FiniteVolumeScheme;

  template <typename Entry, int LookaheadOfRing>
  class TermRing;

  struct NoTermRing;

  template <typename ComputePrecision>
  struct WaveSpeedsOfTeam;

  template <typename ReconstructionPolicy>
  concept ReconstructionScheme = std::is_empty_v<ReconstructionPolicy> and requires {
    { ReconstructionPolicy::HaloSize } -> std::convertible_to<int>;
  };

  template <typename TimeSteppingPolicy>
  concept TimeSteppingScheme = std::is_empty_v<TimeSteppingPolicy> and requires {
    { TimeSteppingPolicy::NumberOfStages } -> std::convertible_to<int>;
  };

  TARGET_DECLARE
  template <int Dimensions>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr tarch::la::Vector<Dimensions, double> getVolumeSize(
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

  template <int VolumesPerAxis, int HaloSize>
  INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getFaceVolumeIndex(
    int normal,
    int layer,
    int firstTangential,
    int secondTangential
  );

  INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getFaceVolumeIndex(
    const tarch::la::Vector<DIMENSIONS, int>& volume,
    int                                       layer,
    int                                       volumesPerAxis,
    int                                       haloSize,
    int                                       normal
  );

  template <typename SolverType, int VolumesPerAxis, typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD double solveRiemannProblemOnVolumeFace(
    const ComputePrecision*                       QL,
    const ComputePrecision*                       QR,
    const tarch::la::Vector<DIMENSIONS, double>&  faceCentre,
    const tarch::la::Vector<DIMENSIONS, double>&  volumeSize,
    double                                        timeStamp,
    double                                        timeStepSize,
    int                                           normal,
    const tarch::la::Vector<DIMENSIONS, int>&     volume,
    int                                           side,
    int                                           boundaryFaceMask,
    ComputePrecision*                             FL,
    ComputePrecision*                             FR,
    const typename SolverType::RuntimeParameters& parameters
  );

  template <typename Maximum, typename Eigenvalue>
  INLINE_METHOD GPU_CALLABLE_METHOD void accumulateMaxEigenvalue(Maximum& maximum, Eigenvalue eigenvalue);
  TARGET_DECLARE_END
} // namespace exahype2::fv

template <typename Entry, int LookaheadOfRing>
class exahype2::fv::TermRing final {
public:
  static constexpr int Lookahead = LookaheadOfRing;
  static constexpr int RingSize  = std::bit_ceil(static_cast<unsigned>(2 * Lookahead + 1));
  static_assert(Lookahead > 0, "Expected the finite-volume update to read at least one volume ahead of its sweep");
  static_assert(RingSize > 2 * Lookahead, "Expected the ring buffer of the finite-volume update to cover its window");

  [[nodiscard]] INLINE_METHOD constexpr Entry& at(int state);
  [[nodiscard]] INLINE_METHOD constexpr const Entry& at(int state) const;

private:
  Entry _entries[RingSize]{};
};

struct exahype2::fv::NoTermRing final {
  static constexpr int Lookahead = 0;
};

template <typename ComputePrecision>
struct exahype2::fv::WaveSpeedsOfTeam final {
  static constexpr int Lookahead = 0;

  ComputePrecision* waveSpeeds{nullptr};
  int               numberOfVolumes{0};

  [[nodiscard]] INLINE_METHOD GPU_CALLABLE_METHOD constexpr ComputePrecision& at(int volume, int normal) const;
};

namespace exahype2::fv {
  TARGET_DECLARE
  constexpr std::size_t SweepStackBytes = std::size_t{512} * 1024;
  TARGET_DECLARE_END
} // namespace exahype2::fv

TARGET_DECLARE
template <typename Derived, typename ComputePrecision>
class exahype2::fv::FiniteVolumeScheme final {
public:
  static constexpr int  VolumesPerAxis             = Derived::VolumesPerAxis;
  static constexpr int  NumberOfUnknowns           = Derived::NumberOfUnknowns;
  static constexpr int  NumberOfAuxiliaryVariables = Derived::NumberOfAuxiliaryVariables;
  static constexpr int  NumberOfData               = NumberOfUnknowns + NumberOfAuxiliaryVariables;
  static constexpr int  HaloSize                   = Derived::Reconstruction::HaloSize;
  static constexpr int  VolumesPerPatch            = peano4::power(VolumesPerAxis, DIMENSIONS);
  static constexpr int  VolumesPerLayer            = peano4::power(VolumesPerAxis, DIMENSIONS - 1);
  static constexpr int  ValuesPerPatch             = VolumesPerPatch * NumberOfData;
  static constexpr int  ValuesPerHalfFace          = HaloSize * VolumesPerLayer * NumberOfData;
  static constexpr int  ValuesPerFace              = 2 * ValuesPerHalfFace;
  static constexpr bool ReportEigenvalues = Derived::TimeSteppingRule == exahype2::TimeStepping::Rule::Adaptive;
  static_assert(ValuesPerPatch > 0 and VolumesPerLayer > 0, "Expected at least one volume per patch and per layer");

  using RuntimeParameters = typename Derived::RuntimeParameters;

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
    const RuntimeParameters&                     parameters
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
    const StoragePrecision* const NOALIAS fineFaces[peano4::SubfacesPerFace],
    StoragePrecision* NOALIAS             coarseFace,
    int                                   side,
    int                                   normal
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
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD double update(
    const StoragePrecision*                      patch,
    StoragePrecision*                            updated,
    const StoragePrecision* NOALIAS const        faces[peano4::FacesPerCell],
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    int                                          boundaryFaceMask,
    const RuntimeParameters&                     parameters
  );

  [[nodiscard]] static INLINE_METHOD int getThreadsPerTeam();

  template <typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD constexpr int getTeamScratchBytes();

  template <typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD double updateInTeam(
    tarch::accelerator::TeamHandle               team,
    StoragePrecision*                            patch,
    const StoragePrecision* const                faces[peano4::FacesPerCell],
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    int                                          boundaryFaceMask,
    const RuntimeParameters&                     parameters
  );

  template <typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD double computeVolumeUpdate(
    int                                          volume,
    const StoragePrecision* NOALIAS              patch,
    const StoragePrecision* NOALIAS const        faces[peano4::FacesPerCell],
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    int                                          boundaryFaceMask,
    StoragePrecision* NOALIAS                    updatedState,
    const RuntimeParameters&                     parameters
  );

  template <typename StoragePrecision, typename Terms>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD double computeVolumeUpdate(
    int                                          volume,
    const StoragePrecision* NOALIAS              patch,
    const StoragePrecision* NOALIAS const        faces[peano4::FacesPerCell],
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    int                                          boundaryFaceMask,
    Terms&                                       terms,
    StoragePrecision* NOALIAS                    updatedState,
    const RuntimeParameters&                     parameters
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void postprocessUpdatedCell(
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

private:
  template <typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD double sweep(
    const StoragePrecision*                      patch,
    StoragePrecision*                            updated,
    const StoragePrecision* NOALIAS const        faces[peano4::FacesPerCell],
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    int                                          boundaryFaceMask,
    const RuntimeParameters&                     parameters
  );

  template <typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD double updateEveryVolume(
    const StoragePrecision* NOALIAS              patch,
    StoragePrecision* NOALIAS                    updated,
    const StoragePrecision* NOALIAS const        faces[peano4::FacesPerCell],
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    int                                          boundaryFaceMask,
    const RuntimeParameters&                     parameters
  );

  template <typename StoragePrecision>
  static INLINE_METHOD GPU_CALLABLE_METHOD void projectOntoFacesWithThreadsOfTeam(
    tarch::accelerator::TeamHandle  team,
    const StoragePrecision* NOALIAS patch,
    StoragePrecision* NOALIAS const faces[peano4::FacesPerCell]
  );

  template <typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD double updateWithThreadsOfTeam(
    tarch::accelerator::TeamHandle               team,
    StoragePrecision*                            patch,
    const StoragePrecision* const                faces[peano4::FacesPerCell],
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    int                                          boundaryFaceMask,
    const RuntimeParameters&                     parameters
  );

  template <typename StoragePrecision>
  struct SweepStorage final {
    using Terms = typename Derived::Reconstruction::template SweepTerms<
      Derived,
      VolumesPerAxis,
      NumberOfUnknowns,
      NumberOfAuxiliaryVariables,
      exahype2::terms::HasFlux<Derived, ComputePrecision>,
      exahype2::terms::HasNonconservativeProduct<Derived, ComputePrecision>,
      exahype2::terms::HasSourceTerm<Derived, ComputePrecision>,
      exahype2::terms::HasDiffusiveSourceTerm<Derived, ComputePrecision>,
      exahype2::terms::HasRiemannSolver<Derived, ComputePrecision>,
      ReportEigenvalues,
      StoragePrecision,
      ComputePrecision
    >;
  };

  template <typename StoragePrecision>
  struct TeamStorage final {
    using WaveSpeedTerms = typename Derived::Reconstruction::template TeamTerms<
      Derived,
      VolumesPerAxis,
      NumberOfUnknowns,
      NumberOfAuxiliaryVariables,
      exahype2::terms::HasFlux<Derived, ComputePrecision>,
      exahype2::terms::HasNonconservativeProduct<Derived, ComputePrecision>,
      exahype2::terms::HasSourceTerm<Derived, ComputePrecision>,
      exahype2::terms::HasDiffusiveSourceTerm<Derived, ComputePrecision>,
      exahype2::terms::HasRiemannSolver<Derived, ComputePrecision>,
      ReportEigenvalues,
      StoragePrecision,
      ComputePrecision
    >;
    static constexpr int  PatchBytes       = ValuesPerPatch * static_cast<int>(sizeof(StoragePrecision));
    static constexpr int  WaveSpeedBytes   = static_cast<int>(sizeof(ComputePrecision));
    static constexpr int  WaveSpeedsOffset = (PatchBytes + WaveSpeedBytes - 1) / WaveSpeedBytes * WaveSpeedBytes;
    static constexpr int  WaveSpeedsEnd    = WaveSpeedsOffset + VolumesPerPatch * DIMENSIONS * WaveSpeedBytes;
    static constexpr bool StagesPatch      = PatchBytes <= tarch::accelerator::TeamScratchBytes;
    static constexpr bool ReadsWaveSpeeds  = StagesPatch and WaveSpeedsEnd <= tarch::accelerator::TeamScratchBytes
      and not std::is_same_v<WaveSpeedTerms, exahype2::fv::NoTermRing>;
    using Terms                       = std::conditional_t<ReadsWaveSpeeds, WaveSpeedTerms, exahype2::fv::NoTermRing>;
    static constexpr int ScratchBytes = ReadsWaveSpeeds ? WaveSpeedsEnd : (StagesPatch ? PatchBytes : 0);
  };

  [[nodiscard]] static INLINE_METHOD GPU_CALLABLE_METHOD constexpr int getPatchVolumeOfHalfFaceVolume(
    int faceNumber,
    int halfFaceVolume
  );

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

  template <typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD constexpr std::size_t getSweepStorageBytes();

  template <typename Terms, typename StoragePrecision>
  [[nodiscard]] static INLINE_METHOD double sweepWithStorage(
    Terms&                                       terms,
    StoragePrecision* NOALIAS                    scratch,
    const StoragePrecision*                      patch,
    StoragePrecision*                            updated,
    const StoragePrecision* NOALIAS const        faces[peano4::FacesPerCell],
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    int                                          boundaryFaceMask,
    const RuntimeParameters&                     parameters
  );

  template <typename StoragePrecision, typename Terms>
  static INLINE_METHOD void evaluateTermsOfState(
    Terms&                                       terms,
    int                                          state,
    const StoragePrecision* NOALIAS              patch,
    const StoragePrecision* NOALIAS const        faces[peano4::FacesPerCell],
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    double                                       timeStamp,
    double                                       timeStepSize,
    const RuntimeParameters&                     parameters
  );

  template <typename Value, typename Functor>
  static INLINE_METHOD constexpr void forEachVolume(
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    Value*                                       values,
    Functor&&                                    functor
  );
};
TARGET_DECLARE_END

#include "exahype2/fv/FiniteVolumeScheme.cpph"
