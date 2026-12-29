// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#if defined(PEANO_WITH_GPU_BACKEND_KOKKOS)

#include <Kokkos_Core.hpp>
#include <Kokkos_Macros.hpp>

namespace tarch::accelerator {
  /**
   * References the Kokkos team member of the running kernel and the team scratch of the launch. The
   * member exists for the whole kernel. A nested call may copy this handle by value.
   */
  struct KokkosTeam final {
    using MemberType = Kokkos::TeamPolicy<Kokkos::DefaultExecutionSpace>::member_type;
    const MemberType& member;
    unsigned char*    scratch{nullptr};
  };
  using TeamHandle = tarch::accelerator::KokkosTeam;

  inline constexpr int KokkosThreadsPerTeam = 256;
  inline constexpr int ThreadsPerWarp       = 32;
  // A team launch runs at most KokkosThreadsPerTeam threads per team with at most
  // TeamScratchBytes of team scratch. A launch with TeamRange::BackendDefault runs
  // DefaultThreadsPerTeam threads.
  inline constexpr int DefaultThreadsPerTeam = tarch::accelerator::KokkosThreadsPerTeam;
  inline constexpr int TeamScratchBytes      = 16384;
#if defined(KOKKOS_ENABLE_HIP)
  // The AMD compiler limits the registers of a Kokkos kernel without launch bounds to those of a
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
