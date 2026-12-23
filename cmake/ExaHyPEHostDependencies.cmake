# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

include_guard(GLOBAL)

macro(exahype_find_host_dependencies)
  if(TARGET ExaHyPEOptions)
    find_package(MPI REQUIRED)
    # MPI::MPI_C adds its settings to C sources only.
    target_link_libraries(ExaHyPEOptions INTERFACE
      MPI::MPI_CXX
      $<TARGET_NAME_IF_EXISTS:MPI::MPI_C>
    )
    # ExaHyPE calls the MPI C API only. The <mpi.h> of some OpenMPI and MPICH installations includes
    # the deprecated C++ bindings. These headers raise -Wcast-function-type warnings.
    target_compile_definitions(ExaHyPEOptions INTERFACE OMPI_SKIP_MPICXX MPICH_SKIP_MPICXX)
  else()
    find_dependency(MPI REQUIRED)
  endif()

  if(TARGET ExaHyPEOptions)
    find_package(OpenMP REQUIRED)
    # OpenMP::OpenMP_C adds its compile flag to C sources only.
    target_link_libraries(ExaHyPEOptions INTERFACE
      OpenMP::OpenMP_CXX
      $<TARGET_NAME_IF_EXISTS:OpenMP::OpenMP_C>
    )
    # OpenMP::OpenMP_CXX adds its compile flag to C++ sources only. A CUDA or HIP source gets the
    # host OpenMP flag here. The host loops of such a source then run on every thread of the team.
    separate_arguments(_exahype_openmp_flags NATIVE_COMMAND "${OpenMP_CXX_FLAGS}")
    foreach(_exahype_openmp_flag ${_exahype_openmp_flags})
      target_compile_options(ExaHyPEOptions INTERFACE
        "$<$<COMPILE_LANGUAGE:CUDA>:-Xcompiler=${_exahype_openmp_flag}>"
        "$<$<COMPILE_LANGUAGE:HIP>:${_exahype_openmp_flag}>"
      )
    endforeach()
  else()
    find_dependency(OpenMP REQUIRED)
  endif()

  if(EXAHYPE_WITH_HDF5)
    if(TARGET ExaHyPEOptions)
      set(HDF5_PREFER_PARALLEL True)
      find_package(HDF5 COMPONENTS C)
      if(HDF5_FOUND)
        if(NOT HDF5_IS_PARALLEL)
          message(FATAL_ERROR "ExaHyPE requires an HDF5 installation with parallel I/O")
        endif()
        target_link_libraries(ExaHyPEOptions INTERFACE HDF5::HDF5)
        target_compile_definitions(ExaHyPEOptions INTERFACE EXAHYPE_WITH_HDF5)
      else()
        message(WARNING "Disabling EXAHYPE_WITH_HDF5 because CMake cannot find an HDF5 installation")
        set(EXAHYPE_WITH_HDF5 OFF CACHE BOOL "Build with HDF5 support" FORCE)
      endif()
    else()
      find_dependency(HDF5 COMPONENTS C)
    endif()
  endif()

  if(EXAHYPE_WITH_NETCDF)
    if(TARGET ExaHyPEOptions)
      find_package(ExaHyPENetCDF)
      if(ExaHyPENetCDF_FOUND)
        if(NOT NetCDF_HAS_HDF5)
          message(FATAL_ERROR "ExaHyPE requires a NetCDF installation with HDF5 support for NetCDF-4 files")
        endif()
        if(NOT NetCDF_IS_PARALLEL)
          message(FATAL_ERROR "ExaHyPE requires a NetCDF installation with parallel I/O")
        endif()
        target_link_libraries(ExaHyPEOptions INTERFACE ${NetCDF_LIBRARIES})
        target_include_directories(ExaHyPEOptions INTERFACE ${NetCDF_INCLUDE_DIRS})
        target_compile_definitions(ExaHyPEOptions INTERFACE EXAHYPE_WITH_NETCDF)
      else()
        message(WARNING "Disabling EXAHYPE_WITH_NETCDF because CMake cannot find a NetCDF installation")
        set(EXAHYPE_WITH_NETCDF OFF CACHE BOOL "Build with NetCDF support" FORCE)
      endif()
    endif()
    # The exported target stores the absolute NetCDF library path and include directory. A consumer
    # of the export links without a NetCDF target.
  endif()

  if(EXAHYPE_WITH_ZLIB)
    if(TARGET ExaHyPEOptions)
      find_package(ZLIB)
      if(ZLIB_FOUND)
        target_link_libraries(ExaHyPEOptions INTERFACE ZLIB::ZLIB)
        target_compile_definitions(ExaHyPEOptions INTERFACE EXAHYPE_WITH_ZLIB)
      else()
        message(WARNING "Disabling EXAHYPE_WITH_ZLIB because CMake cannot find a ZLIB installation")
        set(EXAHYPE_WITH_ZLIB OFF CACHE BOOL "Build with ZLIB compression support" FORCE)
      endif()
    else()
      find_dependency(ZLIB)
    endif()
  endif()
endmacro()
