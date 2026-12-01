// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "exahype2/dg/ader/TeamWorkers.h"
#include "exahype2/fv/Patch.h"
#include "exahype2/fv/limiter/PolynomialScaling.h"
#include "exahype2/fv/reconstruction/weno/NonlinearWeights.h"
#include "exahype2/fv/reconstruction/weno/Tables.h"
#include "peano4/Constants.h"
#include "tarch/Assertions.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/accelerator/accelerator.h"
#include "tarch/la/Vector.h"

namespace exahype2::fv::reconstruction {
  template <
    int                                                    Order,
    exahype2::fv::reconstruction::weno::NonlinearWeighting Weighting,
    template <typename> class Limiter = exahype2::fv::limiter::Unlimited>
  struct WENO;
} // namespace exahype2::fv::reconstruction

TARGET_DECLARE
/**
 * Polynomial weighted essentially non-oscillatory reconstruction of order @p Order after Dumbser,
 * Zanotti, Hidalgo and Balsara (2013). It turns the volume averages around a volume into a nodal
 * polynomial on that volume, which the ADER time stepping evolves with the space-time predictor.
 *
 * The reconstruction sweeps the axes one after the other: The first sweep reconstructs along the
 * first axis for every volume of the window around the volume, every further sweep reconstructs
 * the nodal coefficients of the previous one along the next axis. On every line, each candidate
 * stencil determines a polynomial of full order, and the @c Weighting combines them by their
 * oscillation indicators.
 *
 * Every volume in [-Order, PatchSize + Order)^DIMENSIONS is available through the dimensionally
 * extended face halos (including corners and 3D edges, with composed boundary conditions at domain
 * boundaries). Every candidate stencil therefore remains admissible for every volume of a patch,
 * and a patch needs at least @c Order volumes per axis.
 *
 * The polynomial is nodal in @c Basis, from which a time stepping derives its operators, and the
 * caller provides @c ScratchSize entries for the sweeps.
 *
 * reconstructPatch() yields the polynomials of all volumes of a patch at once with the results of
 * reconstructPolynomial(). Every line of a sweep then serves every volume of the patch that reads
 * it, and the caller provides @c PatchScratchSize entries.
 *
 * @c Limiter is the policy of exahype2::fv::limiter that WENO applies to every
 * polynomial before it evolves it.
 */
template <
  int Order,
  exahype2::fv::reconstruction::weno::NonlinearWeighting Weighting,
  template <typename> class Limiter>
struct exahype2::fv::reconstruction::WENO final {
  using Tables            = exahype2::fv::reconstruction::weno::ReconstructionTables<Order>;
  using Basis             = typename Tables::Basis;
  using PolynomialLimiter = Limiter<Basis>;

  static constexpr int  HaloSize         = Order;
  static constexpr bool NeedsCornerHalos = true;

  template <int NumberOfData>
  static constexpr int ScratchSize = 2 * peano4::power(2 * Order + 1, DIMENSIONS) * NumberOfData;

  template <int NumberOfVolumesPerAxis, int NumberOfData>
  static constexpr int getPatchBufferSize(const int sweptAxes) {
    int size = NumberOfData;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      size *= axis < sweptAxes ? NumberOfVolumesPerAxis * Tables::NumberOfNodes : NumberOfVolumesPerAxis + 2 * Order;
    }
    return size;
  }

  template <int NumberOfVolumesPerAxis, int NumberOfData>
  static constexpr int PatchScratchSize = [] {
    int size = 0;
    for (int sweptAxes = 0; sweptAxes < DIMENSIONS; sweptAxes++) {
      size += getPatchBufferSize<NumberOfVolumesPerAxis, NumberOfData>(sweptAxes);
    }
    return size;
  }();

  template <
    int NumberOfVolumesPerAxis,
    int NumberOfData,
    typename StoragePrecision,
    typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD static void reconstructPolynomial(
    const StoragePrecision* NOALIAS const     inputPatch,
    const StoragePrecision* NOALIAS const     faceInputPatches[peano4::FacesPerCell],
    const tarch::la::Vector<DIMENSIONS, int>& volumeIndex,
    ComputePrecision* NOALIAS const           nodalState,
    ComputePrecision* NOALIAS const           scratch
  );

  /**
   * Reconstructs the nodal polynomials of all volumes of a patch, applying polynomial limiting for
   * the ADER predictor.
   */
  template <typename Derived, typename StoragePrecision, typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD static void reconstructPatch(
    const StoragePrecision* NOALIAS const        patch,
    const StoragePrecision* NOALIAS const        halo[peano4::FacesPerCell],
    const tarch::la::Vector<DIMENSIONS, double>& cellCentre,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    ComputePrecision* NOALIAS const              nodalStates,
    ComputePrecision* NOALIAS const              scratch,
    const exahype2::dg::ader::TeamWorkers&       workers,
    const typename Derived::RuntimeParameters&   parameters
  );

  template <int NumberOfVolumesPerAxis, int NumberOfData, typename StoragePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD static const StoragePrecision* volumeState(
    const StoragePrecision* NOALIAS const     inputPatch,
    const StoragePrecision* NOALIAS const     faceInputPatches[peano4::FacesPerCell],
    const tarch::la::Vector<DIMENSIONS, int>& volumeIndex
  );

  template <int NumberOfVolumesPerAxis, int NumberOfData, typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD static void sweepPatch(
    int                                    sweptAxis,
    const ComputePrecision* NOALIAS const  input,
    ComputePrecision* NOALIAS const        output,
    const exahype2::dg::ader::TeamWorkers& workers
  );

  template <int NumberOfData, typename ComputePrecision>
  INLINE_METHOD GPU_CALLABLE_METHOD static void reconstructAlongLine(
    const Tables&                         tables,
    const ComputePrecision* NOALIAS const lineValues,
    ComputePrecision* NOALIAS const       coefficients
  );
};
TARGET_DECLARE_END

#include "exahype2/fv/reconstruction/WENO.cpph"
