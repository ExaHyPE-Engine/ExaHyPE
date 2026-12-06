// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

namespace peano4 {
  enum class GridPhase : std::uint8_t;
  class GridPhaseTimes;

  constexpr int NumberOfGridPhases = 16;

  [[nodiscard]] std::string toString(GridPhase phase);
} // namespace peano4

/**
 * The grid phases in the order of a regrid. Other is the time outside every scoped phase.
 */
enum class peano4::GridPhase : std::uint8_t {
  RefinementRequests,
  RefinementPlan,
  LoadBalancing,
  TreeConstruction,
  CellCollection,
  SlotAssignment,
  FaceDerivation,
  ListOrdering,
  CurveNumbering,
  DeviceUpload,
  SlotMoves,
  Statistics,
  DataMoves,
  HaloTables,
  DerivedData,
  Other
};

/**
 * Attributes the wall clock of this rank to one grid phase at a time. The durations of all phases
 * add up to the wall clock since the start of the process. Only the thread that runs the steps of
 * the rank enters a phase. The scope counts show that a phase ran even if its duration is zero.
 */
class peano4::GridPhaseTimes final {
public:
  class ScopedPhase;

  using Durations   = std::array<std::chrono::steady_clock::duration, NumberOfGridPhases>;
  using ScopeCounts = std::array<std::uint64_t, NumberOfGridPhases>;

  GridPhaseTimes(const GridPhaseTimes& other)            = delete;
  GridPhaseTimes(GridPhaseTimes&& other)                 = delete;
  GridPhaseTimes& operator=(const GridPhaseTimes& other) = delete;
  GridPhaseTimes& operator=(GridPhaseTimes&& other)      = delete;
  ~GridPhaseTimes()                                      = default;

  static peano4::GridPhaseTimes& getInstance();

  [[nodiscard]] Durations getDurations();
  [[nodiscard]] ScopeCounts getScopeCounts() const;

private:
  GridPhaseTimes() = default;

  static peano4::GridPhaseTimes _singleton;

  GridPhase                             _phase{GridPhase::Other};
  std::chrono::steady_clock::time_point _since{std::chrono::steady_clock::now()};
  Durations                             _durations{};
  ScopeCounts                           _scopeCounts{};

  GridPhase enter(GridPhase phase);
};

/**
 * The enclosing phase pauses while this phase runs.
 */
class peano4::GridPhaseTimes::ScopedPhase final {
public:
  explicit ScopedPhase(GridPhase phase);
  ~ScopedPhase();

  ScopedPhase(const ScopedPhase& other)            = delete;
  ScopedPhase(ScopedPhase&& other)                 = delete;
  ScopedPhase& operator=(const ScopedPhase& other) = delete;
  ScopedPhase& operator=(ScopedPhase&& other)      = delete;

private:
  const GridPhase _enclosingPhase;
};
