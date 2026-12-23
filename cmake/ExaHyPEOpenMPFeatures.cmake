# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

include_guard(GLOBAL)

# Reports an OpenMP construct as unsupported when a warning or remark mentions it. A compiler
# that warns about a construct ignores it. The probe runs at every configuration.
function(_exahype_check_openmp_construct construct_name construct_keyword probe_source out_var)
  string(MAKE_C_IDENTIFIER "${construct_name}" _exahype_probe_identifier)
  set(_exahype_probe_file "${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/ExaHyPEOpenMPProbe_${_exahype_probe_identifier}.cpp")
  file(WRITE "${_exahype_probe_file}" "${probe_source}")

  try_compile(
    _exahype_probe_compiles
    SOURCES "${_exahype_probe_file}"
    LINK_LIBRARIES OpenMP::OpenMP_CXX
    OUTPUT_VARIABLE _exahype_probe_output
  )

  string(TOLOWER "${_exahype_probe_output}" _exahype_probe_diagnostics)
  set(_exahype_probe_supported FALSE)
  if(_exahype_probe_compiles AND NOT _exahype_probe_diagnostics MATCHES "(warning|remark)[^\n]*${construct_keyword}")
    set(_exahype_probe_supported TRUE)
  endif()

  if(_exahype_probe_supported)
    message(STATUS "OpenMP ${construct_name} is supported")
  elseif(_exahype_probe_compiles)
    message(STATUS "OpenMP ${construct_name} is accepted but ignored by this compiler; ExaHyPE uses the fallback")
  else()
    message(STATUS "OpenMP ${construct_name} is not supported; ExaHyPE uses the fallback")
  endif()

  set(${out_var} ${_exahype_probe_supported} PARENT_SCOPE)
endfunction()

# Probes the OpenMP tasking constructs that the task graph uses. A compiler without one
# of them builds ExaHyPE with its fallback. This fallback is correct but slower.
function(exahype_check_openmp_features)
  _exahype_check_openmp_construct(
    "task depend(iterator)"
    "iterator"
    "
    #include <omp.h>

    int main() {
      char inputTokenStorage[2]{};
      char outputTokenStorage[3]{};
      char* inputTokens[2] = {&inputTokenStorage[0], &inputTokenStorage[1]};
      char* outputTokens[3] = {&outputTokenStorage[0], &outputTokenStorage[1], &outputTokenStorage[2]};
      const int numberOfInputTokens = 2;
      const int numberOfOutputTokens = 3;

      #pragma omp parallel
      #pragma omp single
      #pragma omp task depend(iterator(i = 0 : numberOfInputTokens), in: inputTokens[i][0]) depend(iterator(j = 0 : numberOfOutputTokens), out: outputTokens[j][0])
      {}

      return 0;
    }
    "
    EXAHYPE_OPENMP_DEPEND_ITERATOR_SUPPORTED
  )

  if(EXAHYPE_OPENMP_DEPEND_ITERATOR_SUPPORTED)
    target_compile_definitions(ExaHyPEOptions INTERFACE EXAHYPE_OPENMP_DEPEND_ITERATOR_SUPPORTED)
  endif()

  _exahype_check_openmp_construct(
    "taskwait depend(iterator)"
    "taskwait"
    "
    #include <omp.h>

    int main() {
      char tokenStorage[2]{};
      char* tokens[2] = {&tokenStorage[0], &tokenStorage[1]};
      const int numberOfTokens = 2;

      #pragma omp parallel
      #pragma omp single
      {
        #pragma omp task depend(out: tokens[0][0])
        {}
        #pragma omp taskwait depend(iterator(i = 0 : numberOfTokens), in: tokens[i][0])
      }

      return 0;
    }
    "
    EXAHYPE_OPENMP_TASKWAIT_DEPEND_SUPPORTED
  )

  if(EXAHYPE_OPENMP_TASKWAIT_DEPEND_SUPPORTED)
    target_compile_definitions(ExaHyPEOptions INTERFACE EXAHYPE_OPENMP_TASKWAIT_DEPEND_SUPPORTED)
  endif()

  _exahype_check_openmp_construct(
    "taskloop"
    "taskloop"
    "
    #include <omp.h>

    int main() {
      int total = 0;

      #pragma omp parallel
      #pragma omp single
      #pragma omp taskloop num_tasks(2) reduction(+: total)
      for (int i = 0; i < 8; ++i) {
        total += i;
      }

      return total == 28 ? 0 : 1;
    }
    "
    EXAHYPE_OPENMP_TASKLOOP_SUPPORTED
  )

  if(EXAHYPE_OPENMP_TASKLOOP_SUPPORTED)
    target_compile_definitions(ExaHyPEOptions INTERFACE EXAHYPE_OPENMP_TASKLOOP_SUPPORTED)
  endif()
endfunction()
