# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

set(TARCH_TEST_SOURCES
  tarch/AssertionsTest.cpp
  tarch/CPUFeatureDetectionTest.cpp
  tarch/EnvironmentVariablesTest.cpp
  tarch/MemoryUsageTest.cpp
  tarch/NonCriticalAssertionsTest.cpp
  tarch/SpanTest.cpp

  tarch/accelerator/BufferTest.cpp
  tarch/accelerator/ChunkedMemoryPoolTest.cpp
  tarch/accelerator/MemoryAllocationTest.cpp
  tarch/accelerator/ParallelConstructsTest.cpp
  tarch/accelerator/ScratchTest.cpp

  tarch/database/GlobalTimeSeriesDatabaseTest.cpp

  tarch/instrumentation/CommandLineSinkTest.cpp
  tarch/instrumentation/WatchTest.cpp

  tarch/la/FixedPointSumTest.cpp
  tarch/la/MatrixTest.cpp
  tarch/la/MatrixVectorTest.cpp
  tarch/la/ScalarTest.cpp
  tarch/la/VectorTest.cpp

  tarch/mpi/CommunicationManagerTest.cpp
  tarch/mpi/DiagnosticsTest.cpp
  tarch/mpi/HandlesTest.cpp
  tarch/mpi/HelperThreadTest.cpp
  tarch/mpi/PingPongTest.cpp
  tarch/mpi/PollPacingTest.cpp
  tarch/mpi/RankTest.cpp
  tarch/mpi/ReductionRecordTest.cpp

  tarch/plotter/FileWriterTest.cpp
  tarch/plotter/FormatTest.cpp
  tarch/plotter/HDF5FileWriterTest.cpp
  tarch/plotter/Meshes.cpp
  tarch/plotter/NetCDFFileWriterTest.cpp
  tarch/plotter/VTKHDFFileWriterTest.cpp
  tarch/plotter/VTUFileWriterTest.cpp

  tarch/reader/CSVReaderTest.cpp
  tarch/reader/JSONReaderTest.cpp
  tarch/reader/NetCDFFieldSamplerTest.cpp
  tarch/reader/NetCDFFileReaderTest.cpp
  tarch/reader/NumberParsingTest.cpp

  tarch/tasking/RuntimeTest.cpp
  tarch/tasking/TaskGraphTest.cpp

  tarch/testing/UnitTestTest.cpp
)

set(PEANO_TEST_SOURCES
  peano/CellConnectivityTest.cpp
  peano/HaloExchangeTest.cpp
  peano/LoopTest.cpp
  peano/MigrationExchangeTest.cpp
  peano/RefinementRequestTest.cpp
  peano/SpacetreeTest.cpp
  peano/TestGrids.cpp

  peano/communication/CommunicationManagerTest.cpp
  peano/communication/HaloExchangeKernelsTest.cpp
  peano/communication/MigrationExchangeKernelsTest.cpp

  peano/grid/AutomatonStateTest.cpp
  peano/grid/GridVertexTest.cpp
  peano/grid/LatticeIndexMapTest.cpp

  peano/sfc/GrammarTest.cpp
  peano/sfc/SpaceFillingCurveTest.cpp

  peano/topology/ChunkedTasksTest.cpp
  peano/topology/TreeTest.cpp
)

set(EXAHYPE_TEST_SOURCES
  exahype/CurviTest.cpp
  exahype/ErrorMeasurementTest.cpp
  exahype/LevelJumpsTest.cpp
  exahype/MultiresolutionDetailTest.cpp
  exahype/RefinementRequestsTest.cpp
  exahype/RefinementVotesTest.cpp
  exahype/SolverRepositoryTest.cpp
  exahype/TimeSteppingTest.cpp

  exahype/dg/BasisTest.cpp
  exahype/dg/KernelTestData.cpp
  exahype/dg/KernelsTest.cpp
  exahype/dg/TracingTest.cpp
  exahype/dg/TransferTestData.cpp

  exahype/dg/ader/CorrectorTest.cpp
  exahype/dg/ader/LinearPredictorTest.cpp
  exahype/dg/ader/NonlinearPredictorTest.cpp
  exahype/dg/ader/PredictorTest.cpp
  exahype/dg/ader/SolverTest.cpp

  exahype/dg/limiting/DetectorTest.cpp
  exahype/dg/limiting/LimiterStatusTest.cpp
  exahype/dg/limiting/LimiterTestData.cpp
  exahype/dg/limiting/SubcellLimiterTest.cpp
  exahype/dg/limiting/SubcellSchemeTest.cpp

  exahype/dg/rk/SolverTest.cpp
  exahype/dg/rk/StagesTest.cpp

  exahype/fv/FiniteVolumeSchemeTest.cpp
  exahype/fv/HaloProfileTestData.cpp
  exahype/fv/KernelsTest.cpp
  exahype/fv/SolverTest.cpp
  exahype/fv/TracingTest.cpp

  exahype/fv/limiter/SlopeLimiterTest.cpp

  exahype/particles/ForcesTest.cpp
  exahype/particles/ParticleErrorMeasurementTest.cpp
  exahype/particles/ParticleSetTest.cpp
  exahype/particles/TrajectoryDatabaseTest.cpp
  exahype/particles/TrajectoryRecordingTest.cpp

  exahype/plotter/FacePlotterTest.cpp
  exahype/plotter/ParticlePlotterTest.cpp
  exahype/plotter/PatchPlotterTest.cpp

  exahype/runner/ConsoleTest.cpp
  exahype/runner/RunnerTest.cpp
  exahype/runner/RuntimeParametersTest.cpp
  exahype/runner/StatisticsTest.cpp

  exahype/terms/TermsTest.cpp
)

set(GPU_TEST_SOURCES
  tarch/accelerator/BufferTest.cpp
  tarch/accelerator/ChunkedMemoryPoolTest.cpp
  tarch/accelerator/ParallelConstructsTest.cpp
  tarch/accelerator/ScratchTest.cpp
  tarch/la/FixedPointSumTest.cpp

  peano/CellConnectivityTest.cpp
  peano/HaloExchangeTest.cpp
  peano/MigrationExchangeTest.cpp
  peano/communication/HaloExchangeKernelsTest.cpp
  peano/communication/MigrationExchangeKernelsTest.cpp

  exahype/ErrorMeasurementTest.cpp
  exahype/LevelJumpsTest.cpp
  exahype/MultiresolutionDetailTest.cpp
  exahype/RefinementVotesTest.cpp
  exahype/dg/BasisTest.cpp
  exahype/dg/KernelsTest.cpp
  exahype/dg/TracingTest.cpp
  exahype/dg/ader/LinearPredictorTest.cpp
  exahype/dg/ader/NonlinearPredictorTest.cpp
  exahype/dg/ader/SolverTest.cpp
  exahype/dg/limiting/DetectorTest.cpp
  exahype/dg/limiting/SubcellLimiterTest.cpp
  exahype/dg/limiting/SubcellSchemeTest.cpp
  exahype/dg/rk/SolverTest.cpp
  exahype/dg/rk/StagesTest.cpp
  exahype/fv/FiniteVolumeSchemeTest.cpp
  exahype/fv/SolverTest.cpp
  exahype/fv/TracingTest.cpp
  exahype/particles/ParticleErrorMeasurementTest.cpp
  exahype/particles/ParticleSetTest.cpp
  exahype/particles/TrajectoryRecordingTest.cpp
  exahype/plotter/ParticlePlotterTest.cpp
)
if(_exahype_gpu_backend STREQUAL "cuda")
  list(APPEND TARCH_TEST_SOURCES tarch/accelerator/cuda/ReductionTest.cpp)
  set_source_files_properties(tarch/accelerator/cuda/ReductionTest.cpp ${GPU_TEST_SOURCES} PROPERTIES LANGUAGE CUDA)
elseif(_exahype_gpu_backend STREQUAL "hip")
  list(APPEND TARCH_TEST_SOURCES tarch/accelerator/hip/ReductionTest.cpp)
  set_source_files_properties(tarch/accelerator/hip/ReductionTest.cpp ${GPU_TEST_SOURCES} PROPERTIES LANGUAGE HIP)
elseif(_exahype_gpu_backend STREQUAL "sycl")
  list(APPEND TARCH_TEST_SOURCES tarch/accelerator/sycl/ReductionTest.cpp)
elseif(_exahype_gpu_backend STREQUAL "kokkos")
  list(APPEND TARCH_TEST_SOURCES tarch/accelerator/kokkos/ReductionTest.cpp)
elseif(_exahype_gpu_backend STREQUAL "ompt")
  list(APPEND TARCH_TEST_SOURCES tarch/accelerator/ompt/ReductionTest.cpp)
endif()

cmake_host_system_information(RESULT logical_cores QUERY NUMBER_OF_LOGICAL_CORES)
if(NOT logical_cores OR logical_cores LESS 1)
  set(logical_cores 1)
endif()

set(mpi_rank_counts)
set(parities_taken)
foreach(candidate_ranks 4 3 2)
  math(EXPR parity "${candidate_ranks} % 2")
  if(candidate_ranks GREATER logical_cores OR parity IN_LIST parities_taken)
    continue()
  endif()
  if(MPIEXEC_MAX_NUMPROCS AND candidate_ranks GREATER MPIEXEC_MAX_NUMPROCS)
    continue()
  endif()
  list(APPEND mpi_rank_counts ${candidate_ranks})
  list(APPEND parities_taken ${parity})
endforeach()

foreach(mode IN LISTS SUPPORTED_BUILD_TYPES)
  exahype_add_target(
    TYPE            OBJECT_LIBRARY
    NAME            TarchUnitTests${mode}
    MODE            ${mode}
    SOURCES         ${TARCH_TEST_SOURCES}
    LINK_LIBRARIES  Tarch${mode}
    NO_INSTALL
  )

  foreach(dimensions IN LISTS SUPPORTED_DIMENSIONS)
    set(target "UnitTests${mode}${dimensions}D")

    exahype_add_target(
      TYPE            EXECUTABLE
      NAME            ${target}
      MODE            ${mode}
      DIMENSION       ${dimensions}
      SOURCES         Main.cpp ${PEANO_TEST_SOURCES} ${EXAHYPE_TEST_SOURCES}
      LINK_LIBRARIES  TarchUnitTests${mode} ExaHyPE${mode}${dimensions}D
      NO_INSTALL
    )

    foreach(library IN ITEMS tarch peano exahype)
      set(test "${target}-${library}")
      set(test_working_directory "${CMAKE_CURRENT_BINARY_DIR}/${test}")
      file(MAKE_DIRECTORY "${test_working_directory}")

      add_test(NAME ${test} COMMAND $<TARGET_FILE:${target}> --filter "${library}/*" --junit junit.xml)
      set_tests_properties(${test} PROPERTIES
        WORKING_DIRECTORY "${test_working_directory}"
        PROCESSORS ${logical_cores}
        ENVIRONMENT "OMP_NUM_THREADS=${logical_cores}"
      )

      foreach(mpi_ranks IN LISTS mpi_rank_counts)
        math(EXPR threads_per_rank "${logical_cores} / ${mpi_ranks}")
        math(EXPR mpi_test_processors "${mpi_ranks} * ${threads_per_rank}")
        set(mpi_test "${test}-${mpi_ranks}Ranks")
        set(mpi_test_working_directory "${CMAKE_CURRENT_BINARY_DIR}/${mpi_test}")
        file(MAKE_DIRECTORY "${mpi_test_working_directory}")

        add_test(NAME ${mpi_test}
          COMMAND
            ${MPIEXEC_EXECUTABLE}
            ${MPIEXEC_NUMPROC_FLAG} ${mpi_ranks}
            --bind-to none
            ${MPIEXEC_PREFLAGS}
            $<TARGET_FILE:${target}>
            ${MPIEXEC_POSTFLAGS}
            --filter "${library}/*"
            --junit junit.xml
        )
        set_tests_properties(${mpi_test} PROPERTIES
          WORKING_DIRECTORY "${mpi_test_working_directory}"
          PROCESSORS ${mpi_test_processors}
          ENVIRONMENT "OMP_NUM_THREADS=${threads_per_rank}"
          LABELS mpi
        )
      endforeach()
    endforeach()
  endforeach()
endforeach()
