# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
"""Contains the base class of all solver families."""

import math
import os

import exahype2.codegen

from . import time_stepping
from .codegen.helper import KeepUndefined
from .codegen.helper import render_jinja2_template
from .log import log
from .pde_terms import PDETerms
from .pde_terms import View
from .pde_terms import face_predicate
from .pde_terms import get_alias_prefix
from .pde_terms import get_inline_attributes
from .pde_terms import postprocess_updated_cell
from .pde_terms import render_declaration
from .pde_terms import render_definition
from .pde_terms import render_pointer_overload
from .pde_terms import render_predicate_body
from .pde_terms import render_stub_definition
from .precision import Precision
from .state import State


class Solver:
    """Configures one solver of a project and gives the generated C++ classes their names."""

    PDE_TERMS = {}
    SOLVER_FAMILY = ""
    SOLVER_FAMILY_INCLUDE = ""
    SOLVER_FAMILY_CONCEPT = ""
    SOLVER_FAMILY_CONCEPT_PRECISIONS = ()

    def __init__(
        self,
        name,
        unknowns,
        auxiliary_variables,
        time_stepping_mode,
        precision="double",
    ):
        self._name = name
        self._namespace = []
        self._dimensions = None
        self._project = None
        self.state = State(name, unknowns, auxiliary_variables)
        self.pde_terms = PDETerms(self.PDE_TERMS)
        self.time_stepping = time_stepping.of(time_stepping_mode)
        self.precision = Precision.of(precision)

        self._includes = []
        self._solver_base_user_declarations = ""
        self._solver_base_user_definitions = ""
        self._solver_user_declarations = ""
        self._start_grid_initialisation_implementation = ""
        self._start_time_step_implementation = ""
        self._finish_time_step_implementation = ""
        self._start_simulation_implementation = ""
        self._finish_simulation_implementation = ""
        self._error_measurement = None
        self._tracers = []
        self._dictionary = None
        self._postprocess_updated_cell = ""
        self._plots_face_predicate = ""

    @property
    def postprocess_updated_cell(self):
        return self._postprocess_updated_cell

    @postprocess_updated_cell.setter
    def postprocess_updated_cell(self, kernel):
        """Sets the C++ code that runs on every cell after its update."""
        self._postprocess_updated_cell = kernel

    def __str__(self):
        return "{}(name={}, pde_terms={}, time_stepping={}, precision={})".format(
            type(self).__name__,
            self._name,
            sorted(
                name for name in self.pde_terms.names() if self.pde_terms.is_set(name)
            ),
            self.time_stepping,
            self.precision,
        )

    @property
    def name(self):
        return self._name

    @property
    def number_of_unknowns(self):
        return self.state.number_of_unknowns

    @property
    def number_of_auxiliary_variables(self):
        return self.state.number_of_auxiliary_variables

    @property
    def instance_name(self):
        return "instanceOf" + self._name

    @property
    def plots_volumes(self):
        return True

    @property
    def plots_faces(self):
        return bool(self._plots_face_predicate)

    @property
    def plots_particles(self):
        return bool(self._tracers)

    def plot_faces(self, predicate):
        """Writes both sides of every face that a C++ condition on the face centre, the cell size and the normal selects."""
        if not isinstance(predicate, str) or not predicate.strip():
            raise ValueError(
                f"Terminated because the condition that selects the plotted faces of the solver {self._name} is {predicate!r}. Pass a C++ expression on the face centre, the cell size and the normal"
            )
        self._plots_face_predicate = predicate.strip()
        return self

    def set_pde_terms(self, **pde_terms):
        """Declares PDE terms as user-defined functions or as inline C++ bodies, or removes them."""
        self.pde_terms.set(**pde_terms)
        return self

    def measure_error(self, file="Error", every=0.0, unknowns=None):
        """Records the L1, L2 and Linf errors against the analytical solution, by default after every time step."""
        if self._error_measurement is not None:
            raise ValueError(
                f"Terminated because the solver {self._name} already has an error measurement. Record one error measurement per solver"
            )
        if (
            isinstance(every, bool)
            or not isinstance(every, (int, float))
            or not math.isfinite(every)
            or every < 0
        ):
            raise ValueError(
                f"Terminated because the time interval of the error measurement of the solver {self._name} is {every!r}. Pass a finite non-negative number"
            )
        self._error_measurement = {
            "file": file,
            "every": every,
            "unknowns": self.state.indices_of(unknowns),
        }
        return self

    def trace(self, tracers, forces=None, initialisation=True, time_steps=True):
        """Moves tracers through the solution of this solver."""
        tracers.attach(self, forces, initialisation, time_steps)
        if len(tracers.forces.interpolated_fields) > self.state.number_of_data:
            raise ValueError(
                f"Terminated because the tracers of the solver {self._name} interpolate {len(tracers.forces.interpolated_fields)} fields. Interpolate at most {self.state.number_of_data} fields"
            )
        if tracers not in self._tracers:
            self._tracers.append(tracers)
        return self

    def measure_particle_error(self, tracers, file="Error", every=0.0):
        """Records the L1, L2 and Linf position errors of the tracers against their analytical solution."""
        if tracers.solver is not self:
            raise ValueError(
                f"Terminated because the solver {self._name} measures the error of the tracer set {tracers.name} before it traces the set. Trace the tracer set with this solver or measure the error with the solver that traces it"
            )
        tracers.measure_error(file, every)
        return self

    def add_declarations(self, code):
        """Adds C++ declarations to the generated base class of the solver."""
        self._solver_base_user_declarations += code
        return self

    def add_definitions(self, code):
        """Adds C++ definitions to the translation unit of the generated base class."""
        self._solver_base_user_definitions += code
        return self

    def add_solver_declarations(self, code):
        """Adds C++ declarations to the generated solver class."""
        self._solver_user_declarations += code
        return self

    def on_start_grid_initialisation(self, code):
        self._start_grid_initialisation_implementation += code
        return self

    def on_start_time_step(self, code):
        self._start_time_step_implementation += code
        return self

    def on_finish_time_step(self, code):
        self._finish_time_step_implementation += code
        return self

    def on_start_simulation(self, code):
        self._start_simulation_implementation += code
        return self

    def on_finish_simulation(self, code):
        self._finish_simulation_implementation += code
        return self

    def add_includes(self, *headers):
        """Adds headers to the generated base class for the PDE terms."""
        self._includes += headers
        return self

    def _solver_includes(self):
        headers = [
            "Constants.h",
            "RuntimeParameters.h",
            self._name + "State.h",
            "exahype2/MultiresolutionDetail.h",
            "exahype2/RefinementCommand.h",
            "exahype2/runner/RuntimeParameters.h",
            "tarch/Assertions.h",
            "tarch/la/Vector.h",
            self.SOLVER_FAMILY_INCLUDE,
        ]
        if self._tracers or self.pde_terms.is_set("particle_analytical_solution"):
            headers.append("exahype2/particles/ParticleSet.h")
        if self._tracers:
            headers.append("exahype2/particles/Forces.h")
            headers.append("exahype2/plotter/ParticlePlotter.h")
            headers.append("exahype2/runner/Statistics.h")
            headers.append("tarch/accelerator/MemoryLocation.h")
        if any(tracers.records_a_database for tracers in self._tracers):
            headers.append("exahype2/particles/TrajectoryRecording.h")
            headers.append("exahype2/particles/TrajectoryDatabase.h")
        if any(tracers.reads_a_file for tracers in self._tracers):
            headers.append("exahype2/particles/FileReader.h")
        if any(tracers.error_measurement for tracers in self._tracers):
            headers.append("exahype2/ErrorMeasurement.h")
            headers.append("exahype2/particles/ParticleErrorMeasurement.h")
        if any(
            tracers.records_a_database or tracers.error_measurement
            for tracers in self._tracers
        ):
            headers.append("tarch/database/SnapshotDatabase.h")
        headers += self._solver_family_includes() + list(self._includes)
        return sorted(set(headers))

    def _solver_family_includes(self):
        """Returns the headers of the kernels the C++ class of the solver family instantiates."""
        return []

    def statistics_metadata(self):
        return [
            ("Unknowns", self.state.number_of_unknowns),
            ("Auxiliary Variables", self.state.number_of_auxiliary_variables),
        ]

    def plotted_fields(self):
        """Returns the plotted fields as name and component pairs: The named variables, or every value under the solver name."""
        if self.state.has_names:
            return list(self.state.plot_description.items())
        return [(self._name + "Q", self.state.number_of_data)]

    @property
    def dictionary(self):
        """Returns the template entries of the solver."""
        if self._dictionary is None:
            raise RuntimeError(
                f"Terminated because the template entries of the solver {self._name} are read before the project builds the solver. Build the project first"
            )
        return self._dictionary

    def _solver_type(self):
        """Returns the fully qualified C++ type whose terms the kernels call."""
        return "::" + "::".join(self._namespace + [self._name + "PDETerms"])

    def _solver_family_state_aliases(self, prefix, precision):
        """Returns the type aliases of the solver family for one precision."""
        return []

    def _solver_family_aliases(self):
        """Returns the type aliases of the solver family that are independent of the precision."""
        return []

    def _state_aliases(self, d):
        """Returns one set of type aliases per precision, through which the PDE terms name states, fluxes and points."""
        state_type = "::" + "::".join(self._namespace + [self._name])
        precisions = list(d["COMPUTATION_PRECISIONS"])
        if self.pde_terms.uses_double_aliases(d):
            precisions.append("double")
        lines = [
            "using Coordinates = tarch::la::Vector<DIMENSIONS, double>;"
        ] + self._solver_family_aliases()
        for precision in precisions:
            prefix = get_alias_prefix(precision, d)
            lines += [
                f"using {prefix}Unknowns = {state_type}Unknowns<{precision}>;",
                f"using {prefix}State = {state_type}State<{precision}>;",
                f"using {prefix}States = std::span<const {prefix}State>;",
                f"using {prefix}Flux = {prefix}Unknowns;",
                f"using {prefix}Source = {prefix}Unknowns;",
                f"using {prefix}NonconservativeProduct = {prefix}Unknowns;",
                f"using {prefix}Difference = {prefix}Unknowns;",
                f"using {prefix}Solution = {prefix}Unknowns;",
                f"using {prefix}Gradient = {prefix}Unknowns[DIMENSIONS];",
            ] + self._solver_family_state_aliases(prefix, precision)
        return lines

    def _tracer_solution(self, d):
        """Returns the struct through which the analytical solution of the particles writes the position and the data of one particle, or nothing for a solver without that term."""
        measured = [tracers for tracers in self._tracers if tracers.error_measurement]
        if (
            not self.pde_terms.is_declared("particle_analytical_solution")
            or not measured
        ):
            return []
        attributes = measured[0].attributes or {"unknowns": measured[0].number_of_data}
        members = ["  Coordinates position{};"] + [
            (
                f"  double {name}{{}};"
                if count == 1
                else f"  tarch::la::Vector<{count}, double> {name}{{}};"
            )
            for name, count in attributes.items()
            if count > 0
        ]
        return (
            ["struct __attribute__((may_alias)) TracerSolution final {"]
            + members
            + [
                "};",
                "",
                "static_assert(",
                f"  sizeof(TracerSolution) == (DIMENSIONS + {d['NUMBER_OF_PARTICLE_DATA']}) * sizeof(double),",
                '  "Expected the solution of one particle to occupy consecutive values"',
                ");",
            ]
        )

    def _add_solver_family_entries(self, d):
        """Adds the template entries of a solver family."""

    def _hooks(self):
        """Returns the static hooks of the solver class with their inline bodies."""
        return [
            (
                postprocess_updated_cell(),
                self._postprocess_updated_cell,
            ),
            (
                face_predicate(),
                render_predicate_body(self._plots_face_predicate),
            ),
        ]

    def _user_terms_inline(self):
        """Returns whether the application defines the user terms of this solver inline for calls on the device."""
        return self._name + ".cpph" in self._project.output.makefile.hfiles

    def _user_terms_in_cpp(self):
        """Returns whether the application defines the user terms of this solver in a translation unit of its own."""
        return self._name + ".cpp" in self._project.output.makefile.cppfiles

    def _render_tracer_update(self, tracer, d):
        """Returns the C++ call that moves one tracer set through the solution."""
        raise NotImplementedError(
            f"Terminated because the solver family of the solver {self._name} inherits the placeholder of the tracer update. Implement the tracer update in the solver family"
        )

    def _generate_solver_family_files(self, output, dictionary):
        """Adds the generated files that the kernels of a solver family read."""

    def _render_solver_concept_assertion(self, d):
        """Returns the compile-time check of the solver family concept."""
        arguments = "".join(
            ", " + d[entry] for entry in self.SOLVER_FAMILY_CONCEPT_PRECISIONS
        )
        return 'static_assert(\n  {}<{}{}>,\n  "Expected every PDE term and constant of the solver family in the solver {}"\n);'.format(
            self.SOLVER_FAMILY_CONCEPT,
            d["FULL_QUALIFIED_PDE_TERMS_NAME"],
            arguments,
            d["SOLVER_NAME"],
        )

    def _fill_dictionary(self, d):
        def render_template(template):
            return render_jinja2_template(template, d, KeepUndefined)

        d["DIMENSIONS"] = self._dimensions
        d["NAMESPACE"] = self._namespace
        d["FULL_QUALIFIED_NAMESPACE"] = "::".join(self._namespace)
        d["SOLVER_NAME"] = self._name
        d["FULL_QUALIFIED_SOLVER_NAME"] = "::".join(self._namespace + [self._name])
        d["FULL_QUALIFIED_PDE_TERMS_NAME"] = "::".join(
            self._namespace + [self._name + "PDETerms"]
        )
        d["NUMBER_OF_UNKNOWNS"] = self.state.number_of_unknowns
        d["NUMBER_OF_AUXILIARY_VARIABLES"] = self.state.number_of_auxiliary_variables
        d["NUMBER_OF_DATA"] = self.state.number_of_data

        d["STORAGE_PRECISION"] = self.precision.storage
        d["COMPUTE_PRECISION"] = self.precision.compute
        d["COMPUTATION_PRECISIONS"] = self.precision.types
        d["STATE_ALIASES"] = self._state_aliases(d)

        d["SOLVER_FAMILY"] = self.SOLVER_FAMILY
        d["SOLVER_FAMILY_CLASS"] = self._solver_family_class()
        d["SOLVER_FAMILY_CONSTANTS"] = self._solver_family_constants()
        d["TIME_STEPPING_FACTOR"] = repr(float(self.time_stepping.factor))
        d["PLOTTED_FIELDS"] = ", ".join(
            '{"' + name + '", ' + str(number_of_components) + "}"
            for name, number_of_components in self.plotted_fields()
        )

        d.update(self.pde_terms.flags())
        d["FURTHER_USER_TERM_FILES"] = bool(self._project.further_user_term_files())
        d["USER_TERMS_INLINE"] = self._user_terms_inline()
        d["SOLVER_PDE_TERM_DECLARATIONS"] = self.pde_terms.render_declarations(
            d, d["USER_TERMS_INLINE"], True
        )
        d["SOLVER_HOST_PDE_TERM_DECLARATIONS"] = self.pde_terms.render_declarations(
            d, d["USER_TERMS_INLINE"], False
        )
        d["HOST_DEFINED_DEVICE_TERMS"] = self.pde_terms.get_host_defined_device_terms(
            d["USER_TERMS_INLINE"]
        )
        d["SOLVER_PDE_TERM_ASSERTIONS"] = self.pde_terms.render_assertions(d)
        d["SOLVER_CONCEPT_ASSERTION"] = self._render_solver_concept_assertion(d)
        d["SOLVER_CONCEPT_INCLUDES"] = sorted(set(self.pde_terms.concept_headers()))

        d["TRACERS"] = [
            tracers.dictionary(self._dimensions) for tracers in self._tracers
        ]
        measured = [tracers for tracers in self._tracers if tracers.error_measurement]
        d["NUMBER_OF_PARTICLE_DATA"] = measured[0].number_of_data if measured else 0
        d["TRACER_SOLUTION"] = self._tracer_solution(d)
        for tracer in d["TRACERS"]:
            tracer["UPDATE_CALL"] = self._render_tracer_update(tracer, d)
        d["TRACERS_RECORD"] = any(
            tracer["DATABASE"] or tracer["ERROR"] for tracer in d["TRACERS"]
        )

        d["ERROR_MEASUREMENT"] = self._error_measurement is not None
        d["MEASURED_UNKNOWNS"] = (
            self._error_measurement["unknowns"]
            if self._error_measurement is not None
            else []
        )
        if self._error_measurement is not None:
            d["ERROR_MEASUREMENT_FILE"] = self._error_measurement["file"]
            d["ERROR_MEASUREMENT_TIME_DELTA"] = repr(
                float(self._error_measurement["every"])
            )

        d["PERIODIC_BOUNDARIES"] = self._project.periodic_boundaries_mask
        includes = self._solver_includes()
        d["SOLVER_INCLUDES_WITHOUT_PATH"] = [
            header for header in includes if "/" not in header
        ]
        d["SOLVER_INCLUDES_WITH_PATH"] = [
            header for header in includes if "/" in header
        ]

        d["SOLVER_BASE_USER_DECLARATIONS"] = render_template(
            self._solver_base_user_declarations
        ).strip("\n")
        d["SOLVER_BASE_USER_DEFINITIONS"] = render_template(
            self._solver_base_user_definitions
        ).strip("\n")
        d["SOLVER_USER_DECLARATIONS"] = render_template(self._solver_user_declarations)
        d["START_GRID_INITIALISATION_IMPLEMENTATION"] = render_template(
            self._start_grid_initialisation_implementation
        )
        d["START_TIME_STEP_IMPLEMENTATION"] = render_template(
            self._start_time_step_implementation
        )
        d["FINISH_TIME_STEP_IMPLEMENTATION"] = render_template(
            self._finish_time_step_implementation
        )
        d["START_SIMULATION_IMPLEMENTATION"] = render_template(
            self._start_simulation_implementation
        )
        d["FINISH_SIMULATION_IMPLEMENTATION"] = render_template(
            self._finish_simulation_implementation
        )

        self._add_solver_family_entries(d)
        precision = d["STORAGE_PRECISION"]
        hooks = [
            (term, body) for term, body in self._hooks() if body is True or body.strip()
        ]
        d["SOLVER_HOOK_DECLARATIONS"] = "\n\n".join(
            render_declaration(
                term,
                precision,
                d,
                (
                    ""
                    if body is True and not d["USER_TERMS_INLINE"]
                    else get_inline_attributes(term.gpu)
                ),
            )
            for term, body in hooks
        )
        for on_device, key in (
            (True, "SOLVER_PDE_TERM_POINTER_OVERLOADS"),
            (False, "SOLVER_HOST_PDE_TERM_POINTER_OVERLOADS"),
        ):
            d[key] = "\n\n".join(
                block
                for block in [self.pde_terms.render_pointer_overloads(d, on_device)]
                + [
                    render_pointer_overload(
                        term, precision, d, get_inline_attributes(term.gpu)
                    )
                    for term, body in hooks
                    if term.gpu == on_device
                    and any(
                        isinstance(parameter, View) for parameter in term.parameters
                    )
                ]
                if block
            )
        d["SOLVER_INLINE_DEFINITIONS"] = "\n\n".join(
            [self.pde_terms.render_definitions(d, True)]
            + [
                render_definition(
                    term, precision, d, get_inline_attributes(term.gpu), body
                )
                for term, body in hooks
                if body is not True
            ]
        ).strip()
        d["SOLVER_HOST_INLINE_DEFINITIONS"] = self.pde_terms.render_definitions(
            d, False
        )
        d["SOLVER_STUB_DEFINITIONS"] = (
            ""
            if d["USER_TERMS_INLINE"] or self._user_terms_in_cpp()
            else "\n\n".join(
                self.pde_terms.render_stub_definitions(d)
                + [
                    render_stub_definition(term, precision, d)
                    for term, body in hooks
                    if body is True
                ]
            )
        )

    def _solver_family_class(self):
        """Returns the instantiation of the solver family's C++ solver class template."""
        raise NotImplementedError(
            f"Terminated because the solver family of the solver {self._name} inherits the placeholder of the C++ solver class. Implement the C++ solver class template in the solver family"
        )

    def _solver_family_constants(self):
        """Returns the C++ constants and type aliases of the generated class."""
        return []

    def _provides_max_eigenvalue(self):
        """Returns whether the kernels compute the maximum eigenvalue for adaptive time stepping."""
        return self.pde_terms.is_set("max_eigenvalue")

    def _validate(self):
        """Checks the configuration of the solver when the project generates its code."""
        if self.time_stepping.adaptive and not self._provides_max_eigenvalue():
            raise ValueError(
                f"Terminated because the solver {self._name} uses adaptive time stepping and needs the maximum eigenvalue. Pass the maximum eigenvalue as a PDE term"
            )
        every_axis = (1 << self._dimensions) - 1
        periodic_axes = self._project.periodic_boundaries_mask & every_axis
        if periodic_axes != every_axis and not self.pde_terms.is_declared(
            "boundary_conditions"
        ):
            raise ValueError(
                f"Terminated because the domain of the solver {self._name} has non-periodic axes. Pass boundary conditions to the solver or make the domain periodic along every axis"
            )
        if self._error_measurement is not None and not self.pde_terms.is_set(
            "analytical_solution"
        ):
            raise ValueError(
                f"Terminated because the error measurement of the solver {self._name} needs an analytical solution. Pass an analytical solution to the solver"
            )
        if any(
            tracers.error_measurement for tracers in self._tracers
        ) and not self.pde_terms.is_set("particle_analytical_solution"):
            raise ValueError(
                f"Terminated because the particle error measurement of the solver {self._name} needs an analytical solution for particles. Pass an analytical solution for particles to the solver"
            )
        if any(
            tracers.samples_face_traces for tracers in self._tracers
        ) and self.SOLVER_FAMILY not in ("ader", "rk"):
            raise ValueError(
                f"Terminated because the solver {self._name} samples face traces. Sample face traces with an ADER-DG or a Runge-Kutta DG solver"
            )
        if len({tracers.name for tracers in self._tracers}) != len(self._tracers):
            raise ValueError(
                f"Terminated because the solver {self._name} traces two tracer sets with the same name. Give every tracer set its own name"
            )

    def build(self, project):
        """Fills the dictionary of the solver and adds its C++ files to the output."""
        self._project = project
        self._dimensions = project.dimensions
        self._namespace = project.namespace
        output = project.output
        self._validate()

        dictionary = {}
        self._fill_dictionary(dictionary)
        self._dictionary = dictionary

        self.state.generate_state(dictionary, self._namespace, output)
        self._generate_solver_family_files(output, dictionary)

        template_directory = os.path.dirname(os.path.realpath(__file__))

        def template(name):
            return os.path.join(template_directory, name)

        log.debug("Solver configuration: %s", self)
        output.add(
            exahype2.codegen.TemplatedFile(
                template("SolverBase.h.jinja2"),
                template("SolverBase.cpp.jinja2"),
                self._name + "Base",
                self._namespace,
                "",
                dictionary,
                True,
            )
        )
        solver_templates = ["Solver.h.jinja2"]
        if not dictionary["USER_TERMS_INLINE"] and (
            dictionary["SOLVER_INLINE_DEFINITIONS"]
            or dictionary["SOLVER_HOST_INLINE_DEFINITIONS"]
        ):
            solver_templates.append("Solver.cpph.jinja2")
            output.makefile.add_h_file(self._name + ".cpph", generated=True)
        if dictionary["SOLVER_STUB_DEFINITIONS"]:
            solver_templates.append("Solver.cpp.jinja2")
            output.makefile.add_cpp_file(self._name + ".cpp", generated=True)
        for solver_template in solver_templates:
            output.add(
                exahype2.codegen.TemplatedFile(
                    template(solver_template),
                    None,
                    self._name,
                    self._namespace,
                    "",
                    dictionary,
                    True,
                )
            )
        output.add(
            exahype2.codegen.TemplatedFile(
                template("PDETerms.h.jinja2"),
                None,
                self._name + "PDETerms",
                self._namespace,
                "",
                dictionary,
                True,
            )
        )
        output.makefile.add_h_file(self._name + ".h", generated=True)
        output.makefile.add_h_file(self._name + "Base.h", generated=True)
        output.makefile.add_h_file(self._name + "PDETerms.h", generated=True)
        output.makefile.add_cpp_file(
            self._name + "Base.cpp", generated=True, is_gpu_kernel=True
        )
