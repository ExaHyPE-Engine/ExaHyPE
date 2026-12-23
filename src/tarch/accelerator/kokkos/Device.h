// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#if defined(PEANO_WITH_GPU_BACKEND_KOKKOS)

#include <Kokkos_Core.hpp>
#include <Kokkos_Macros.hpp>

namespace tarch::accelerator {
  struct KokkosTeam final {
    using MemberType = Kokkos::TeamPolicy<Kokkos::DefaultExecutionSpace>::member_type;
    const MemberType& member;
    unsigned char*    scratch{nullptr};
  };

  using TeamHandle = tarch::accelerator::KokkosTeam;

  inline constexpr int KokkosThreadsPerTeam  = 256;
  inline constexpr int ThreadsPerWarp        = 32;
  inline constexpr int DefaultThreadsPerTeam = tarch::accelerator::KokkosThreadsPerTeam;
  inline constexpr int TeamScratchBytes      = 16384;
#if defined(KOKKOS_ENABLE_HIP)
  // Sets launch bounds, because the AMD compiler limits the registers of a Kokkos kernel without them to those of a
  // block of 1024 threads.
  using KokkosTeamPolicy = Kokkos::TeamPolicy<
    Kokkos::DefaultExecutionSpace,
    Kokkos::LaunchBounds<tarch::accelerator::KokkosThreadsPerTeam, 1>
  >;
#else
  using KokkosTeamPolicy = Kokkos::TeamPolicy<Kokkos::DefaultExecutionSpace>;
#endif
} // namespace tarch::accelerator

#endif
