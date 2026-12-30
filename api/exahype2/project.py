# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
"""Contains the project that generates and builds one executable from its solvers, and its command-line options."""

import argparse
import json
import logging
import math
import multiprocessing
import os
import re
import subprocess
import sys

import exahype2.codegen
import exahype2.particles

from .log import log
from .log import setup_logging
from .main import Main


class ArgumentParser(argparse.ArgumentParser):
    """Adds the options that every ExaHyPE Python script accepts to the options of your script."""

    def __init__(self, **kwargs):
        super().__init__(allow_abbrev=False, **kwargs)
        group = self.add_argument_group("ExaHyPE options")
        group.add_argument(
            "-d",
            "--dimensions",
            type=int,
            choices=(2, 3),
            help="Dimensions of the generated code, set by the application if omitted (default: auto)",
        )
        group.add_argument(
            "-m",
            "--build-mode",
            choices=[mode.name for mode in exahype2.codegen.Makefile.Mode],
            default="Release",
            help="Build mode (default: Release)",
        )
        group.add_argument(
            "--generate-only",
            "--no-build",
            action="store_true",
            help="Generates the source files and skips the compilation",
        )
        group.add_argument(
            "-j",
            "--jobs",
            type=int,
            help="Number of build jobs that run at the same time, one per processor if omitted "
            "or for a value of 0 or below (default: auto)",
        )
        group.add_argument(
            "--clean-first",
            action=argparse.BooleanOptionalAction,
            help="Wipes the incremental build state of CMake before the compilation",
        )
        group.add_argument(
            "-v",
            "--verbose",
            action="store_true",
            help="Enables verbose (debug) logging during the code generation",
        )

    def parse_known_args(self, args=None, namespace=None):
        arguments, unknown = super().parse_known_args(args, namespace)
        Project._arguments = arguments
        return arguments, unknown


class Project:
    """Generates one executable, whose command line overrides the end times and the grid levels of the
    script."""

    _arguments = None

    def __init__(
        self,
        namespace,
        project_name,
        dimensions,
        offset,
        size,
        periodic_bc,
        executable="ExaHyPE",
        min_end_time=None,
        max_end_time=None,
        min_grid_levels=None,
        max_grid_levels=None,
        directory=".",
    ):
        arguments = Project._parse_arguments()
        setup_logging(level=logging.DEBUG if arguments.verbose else logging.INFO)
        if arguments.dimensions is not None:
            dimensions = arguments.dimensions
        if sys.version_info < (3, 11):
            log.warning(
                "Detected Python %s. Some features need Python 3.11 or newer",
                sys.version,
            )

        self.namespace = list(namespace)
        self.project_name = project_name
        self.directory = directory
        self._dimensions = dimensions
        self._domain_offset = list(offset)[0:dimensions]
        self._domain_size = list(size)[0:dimensions]
        self._periodic_bc = list(periodic_bc)[0:dimensions]
        self._min_end_time = min_end_time
        self._max_end_time = max_end_time
        self._min_grid_levels = min_grid_levels
        self._max_grid_levels = max_grid_levels
        self._build_mode = exahype2.codegen.Makefile.Mode[arguments.build_mode]

        self.output = exahype2.codegen.Output()
        self.main = Main(self)
        self.output.makefile.set_executable_name(executable)

        self._solvers = []
        self._couplings = []
        self._solver_set_generated = False
        self._runtime_parameters = []
        self._constants = {}
        self._makefile_configured = False

    @staticmethod
    def _parse_arguments():
        if Project._arguments is None:
            ArgumentParser().parse_known_args()
        return Project._arguments

    def __str__(self):
        return f"Project(name={self.project_name}, solvers={[solver.name for solver in self._solvers]})"

    @property
    def dimensions(self):
        return self._dimensions

    @property
    def domain_offset(self):
        return self._domain_offset

    @property
    def domain_size(self):
        return self._domain_size

    @property
    def periodic_bc(self):
        return self._periodic_bc

    @property
    def domain_offset_initialiser(self):
        return ", ".join(str(value) for value in self._domain_offset)

    @property
    def domain_size_initialiser(self):
        return ", ".join(str(value) for value in self._domain_size)

    @property
    def periodic_boundaries_mask(self):
        return sum(
            1 << axis for axis, periodic in enumerate(self._periodic_bc) if periodic
        )

    def add_solver(self, solver):
        """Appends a solver, but drops all earlier ones if its name repeats or the project is already
        generated, because a notebook can run the same cell again."""
        redeclaration = self._solver_set_generated or any(
            existing.name == solver.name for existing in self._solvers
        )
        if redeclaration:
            self._solvers = []
            self.output.makefile.clear_user_files()
            self._solver_set_generated = False
        self._solvers.append(solver)
        return solver

    def add_tracer(self, name, particle_attributes):
        """Returns a set of tracers, which stays out of the simulation until a solver traces it."""
        return exahype2.particles.Tracers(name, particle_attributes)

    def couple(self, first, second):
        """Couples two ADER-DG solvers on the faces between their cells, so a time step advances both
        with the smaller of their time step sizes."""
        for solver in (first, second):
            if solver not in self._solvers:
                raise ValueError(
                    f"Terminated because the coupled solver {solver.name} is missing in the project. "
                    "Add it to the project first"
                )
            if not hasattr(solver, "coupling_matrix_from"):
                raise ValueError(
                    f"Terminated because the coupled solver {solver.name} is not an ADER-DG solver. "
                    "Couple two ADER-DG solvers"
                )
            if not solver.owns_cells:
                raise ValueError(
                    f"Terminated because the coupled solver {solver.name} covers all cells. "
                    "Restrict it to its own cells first"
                )
        if first is second:
            raise ValueError(
                f"Terminated because the solver {first.name} is coupled with itself. "
                "Pass two different solvers"
            )
        if first.state.number_of_data != second.state.number_of_data:
            raise ValueError(
                f"Terminated because the coupled solvers {first.name} and {second.name} store "
                f"{first.state.number_of_data} and {second.state.number_of_data} values per node. "
                "Give both the same unknowns and auxiliary variables"
            )
        self._couplings.append((first, second))
        return self

    def add_constant(self, name, value, cpp_type="double"):
        """Replaces a constant of the same name and inserts the value unchanged as a C++ expression, so a
        string needs its own quotation marks."""
        self._constants[name] = {"name": name, "value": str(value), "type": cpp_type}

    def add_runtime_parameter(self, name, parameter_type, default_value):
        """Registers a parameter that every PDE term reads as a member of its last argument and that the
        configuration file and the command line of the executable set, so a new value needs neither a
        new generation nor a new build."""
        if not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", name):
            raise ValueError(
                f"Terminated because the runtime parameter name '{name}' is not a valid C++ name. "
                "Use letters, digits and underscores, and start with a letter or an underscore"
            )

        is_array = isinstance(parameter_type, (tuple, list))
        if is_array:
            if len(parameter_type) != 2:
                raise ValueError(
                    f"Terminated because the type of the runtime parameter '{name}' is {parameter_type!r}. "
                    "Pass a base type and a size, such as ('double', 3)"
                )
            base_type = parameter_type[0]
            array_size = parameter_type[1]
            if base_type not in ("double", "int", "bool"):
                raise ValueError(
                    f"Terminated because the base type of the runtime parameter '{name}' is {base_type!r}. "
                    "Use double, int or bool for an array"
                )
            if (
                not isinstance(array_size, int)
                or isinstance(array_size, bool)
                or array_size <= 0
            ):
                raise ValueError(
                    f"Terminated because the size of the runtime parameter '{name}' is {array_size!r}. "
                    "Pass a positive integer"
                )
            if (
                not isinstance(default_value, (list, tuple))
                or len(default_value) != array_size
            ):
                raise ValueError(
                    f"Terminated because the default of the runtime parameter '{name}' is {default_value!r}. "
                    f"Pass a list of {array_size} values"
                )
        else:
            base_type = parameter_type
            array_size = None
            if base_type not in ("double", "int", "bool", "string"):
                raise ValueError(
                    f"Terminated because the type of the runtime parameter '{name}' is {base_type!r}. "
                    "Use double, int, bool or string"
                )

        expected_types = {
            "double": (int, float),
            "int": (int,),
            "bool": (bool,),
            "string": (str,),
        }[base_type]
        for value in default_value if is_array else (default_value,):
            if not isinstance(value, expected_types) or (
                base_type in ("double", "int") and isinstance(value, bool)
            ):
                raise ValueError(
                    f"Terminated because the default of the runtime parameter '{name}' contains {value!r}. "
                    f"Pass a value of the type {base_type}"
                )
            if base_type == "double" and not math.isfinite(value):
                raise ValueError(
                    f"Terminated because the default of the runtime parameter '{name}' contains {value!r}. "
                    "Pass a finite number"
                )

        scalar_cpp_type = {
            "double": "double",
            "int": "int",
            "bool": "bool",
            "string": "std::string_view",
        }[base_type]
        if is_array:
            cpp_type = f"tarch::la::Vector<{array_size}, {scalar_cpp_type}>"
            literal = ", ".join(
                (
                    repr(float(value))
                    if base_type == "double"
                    else (
                        str(value)
                        if base_type == "int"
                        else "true" if value else "false"
                    )
                )
                for value in default_value
            )
        else:
            cpp_type = scalar_cpp_type
            if base_type == "double":
                literal = repr(float(default_value))
            elif base_type == "int":
                literal = str(default_value)
            elif base_type == "bool":
                literal = "true" if default_value else "false"
            else:
                literal = json.dumps(default_value)

        self._runtime_parameters = [
            parameter
            for parameter in self._runtime_parameters
            if parameter["name"] != name
        ]
        self._runtime_parameters.append(
            {
                "name": name,
                "cpp_type": cpp_type,
                "is_array": is_array,
                "is_string": base_type == "string",
                "array_size": array_size,
                "default_value": literal,
            }
        )

    def _generate_constants(self):
        self.output.add(
            exahype2.codegen.TemplatedFile(
                os.path.join(
                    os.path.dirname(os.path.realpath(__file__)), "Constants.h.jinja2"
                ),
                None,
                "Constants",
                self.namespace,
                "",
                {
                    "CONSTANTS": list(self._constants.values()),
                    "DOMAIN_OFFSET": self.domain_offset_initialiser,
                    "DOMAIN_SIZE": self.domain_size_initialiser,
                    "PERIODIC_BOUNDARIES": self.periodic_boundaries_mask,
                },
                True,
            )
        )
        self.output.makefile.add_h_file("Constants.h", generated=True)

    def _generate_runtime_parameters(self):
        template_directory = os.path.dirname(os.path.realpath(__file__))
        dictionary = {
            "RUNTIME_PARAMETERS": self._runtime_parameters,
            "HAS_ARRAY_RUNTIME_PARAMETERS": any(
                parameter["is_array"] for parameter in self._runtime_parameters
            ),
        }
        self.output.add(
            exahype2.codegen.TemplatedFile(
                os.path.join(template_directory, "RuntimeParameters.h.jinja2"),
                os.path.join(template_directory, "RuntimeParameters.cpp.jinja2"),
                "RuntimeParameters",
                self.namespace,
                "",
                dictionary,
            )
        )
        self.output.makefile.add_h_file("RuntimeParameters.h", generated=True)
        self.output.makefile.add_cpp_file("RuntimeParameters.cpp", generated=True)

    def _solver_repository_dictionary(self):
        return {
            "SOLVERS": [
                (
                    solver.name,
                    solver.instance_name,
                    [
                        (str(label), str(value))
                        for label, value in solver.statistics_metadata()
                    ],
                    bool(solver.dictionary["TRACERS"]),
                )
                for solver in self._solvers
            ],
            "COUPLINGS": [
                {
                    "FIRST": first.instance_name,
                    "SECOND": second.instance_name,
                    "FROM_SECOND": first.coupling_matrix_from(second),
                    "FROM_FIRST": second.coupling_matrix_from(first),
                }
                for first, second in self._couplings
                if first in self._solvers and second in self._solvers
            ],
            "SOLVER_HEADERS": sorted(
                header
                for solver in self._solvers
                for header in (solver.name + ".h", solver.name + "PDETerms.h")
            ),
        }

    def further_user_term_files(self):
        """Returns the inline files of the application without those of the solvers, because each solver
        includes its own."""
        solver_files = [solver.name + ".cpph" for solver in self._solvers]
        return [
            file
            for file in self.output.makefile.hfiles
            if file.endswith(".cpph") and file not in solver_files
        ]

    def _generate_user_terms(self):
        """Includes the further inline files of the application after the classes of all solvers, so their
        code can use each of these classes."""
        if not self.further_user_term_files():
            return
        self.output.add(
            exahype2.codegen.TemplatedFile(
                os.path.join(
                    os.path.dirname(os.path.realpath(__file__)), "UserTerms.h.jinja2"
                ),
                None,
                "UserTerms",
                self.namespace,
                "",
                {
                    "SOLVER_HEADERS": [solver.name + ".h" for solver in self._solvers],
                    "USER_TERM_FILES": self.further_user_term_files(),
                },
            )
        )
        self.output.makefile.add_h_file("UserTerms.h", generated=True)

    def _generate_solver_repository(self):
        template_directory = os.path.dirname(os.path.realpath(__file__))
        self.output.add(
            exahype2.codegen.TemplatedFile(
                os.path.join(template_directory, "SolverRepository.h.jinja2"),
                os.path.join(template_directory, "SolverRepository.cpp.jinja2"),
                "SolverRepository",
                self.namespace,
                "",
                self._solver_repository_dictionary(),
            )
        )
        self.output.makefile.add_h_file("SolverRepository.h", generated=True)
        self.output.makefile.add_cpp_file(
            "SolverRepository.cpp", generated=True, is_gpu_kernel=True
        )

    @staticmethod
    def _optional_default(value, fallback):
        return fallback if value is None else str(value)

    def _configure_main(self):
        # Drops a maximum at or below the minimum, because it would stop the run before every solver
        # reaches the minimum.
        max_end_time = self._max_end_time
        if (
            max_end_time is not None
            and self._min_end_time is not None
            and max_end_time <= self._min_end_time
        ):
            max_end_time = None
        self.main.template_dictionary.update(
            {
                "DEFAULT_MIN_END_TIME": self._optional_default(
                    self._min_end_time, "-1.0"
                ),
                "DEFAULT_MAX_END_TIME": self._optional_default(max_end_time, "-1.0"),
                "DEFAULT_MIN_GRID_LEVELS": self._optional_default(
                    self._min_grid_levels, "-1"
                ),
                "DEFAULT_MAX_GRID_LEVELS": self._optional_default(
                    self._max_grid_levels, "-1"
                ),
                "PLOTS_VOLUMES": any(solver.plots_volumes for solver in self._solvers),
                "PLOTS_FACES": any(solver.plots_faces for solver in self._solvers),
                "PLOTS_PARTICLES": any(
                    solver.plots_particles for solver in self._solvers
                ),
            }
        )

    def _generate(self):
        """Restores the lists of files after the generation, so a second call generates the same files."""
        if not self._solvers:
            raise ValueError(
                f"Terminated because the project {self.project_name} has zero solvers. Add a solver"
            )
        self._solver_set_generated = True
        self.output.makefile.parse_configuration_outcome()
        self._makefile_configured = True
        self.output.makefile.set_dimensions(self._dimensions)
        self.output.makefile.set_mode(self._build_mode)

        pre_generation_artefacts = list(self.output.artefacts)
        pre_generation_generated_files = (
            list(self.output.makefile.generated_hfiles),
            list(self.output.makefile.generated_cppfiles),
            list(self.output.makefile.generated_gpu_cppfiles),
        )

        try:
            for solver in self._solvers:
                log.debug("Preparing the solver %s", solver.name)
                solver.build(self)
            self.output.readme.cites_subcell_limiter = any(
                getattr(solver, "subcell_limiter_is_enabled", False)
                for solver in self._solvers
            )

            self._generate_constants()
            self._generate_user_terms()
            self._generate_solver_repository()
            self._configure_main()
            self._generate_runtime_parameters()
            self.main.construct_output(self.output, self.project_name + "-main")

            generated_subdir = self.project_name + ".generated"
            self.output.makefile.d["BUILD_SUBDIR"] = self.project_name + ".build"
            self.output.generate(self.directory, generated_subdir)
            log.info("Generated the project %s", self.project_name)
        finally:
            self.output.artefacts = pre_generation_artefacts
            (
                self.output.makefile.generated_hfiles,
                self.output.makefile.generated_cppfiles,
                self.output.makefile.generated_gpu_cppfiles,
            ) = pre_generation_generated_files

    def _run_cmake(self, command, environment, action):
        process = subprocess.Popen(
            command,
            cwd=self.directory,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            env=environment,
            text=True,
        )
        for line in process.stdout:
            sys.stdout.write(line)
        process.stdout.close()
        if process.wait() != 0:
            raise RuntimeError(
                f"Terminated because {action} failed with the exit status {process.returncode}. "
                "Read the output above"
            )

    def _build(self):
        arguments = Project._parse_arguments()
        jobs = arguments.jobs
        if jobs is None or jobs <= 0:
            jobs = multiprocessing.cpu_count()
        environment = os.environ.copy()
        environment["CMAKE_BUILD_PARALLEL_LEVEL"] = str(jobs)
        build_dir = self.output.makefile.d["BUILD_SUBDIR"]
        cache = os.path.join(self.directory, build_dir, "CMakeCache.txt")
        stamp = os.path.join(self.directory, build_dir, ".configured")

        if arguments.clean_first:
            log.info("Cleaning the project in %s", os.path.abspath(self.directory))
            try:
                if os.path.exists(cache):
                    self._run_cmake(
                        ["cmake", "--build", build_dir, "--target", "clean"],
                        environment,
                        "the cleaning with CMake",
                    )
                log.info("Cleaned the project")
            except RuntimeError as error:
                log.debug(
                    "Skipped the cleaning in %s: %s",
                    os.path.abspath(self.directory),
                    error,
                )

        log.info(
            "Compiling the project in %s with %d jobs",
            os.path.abspath(self.directory),
            jobs,
        )
        try:
            makefile_dictionary = self.output.makefile.dictionary()
            configure = ["cmake", "-S", ".", "-B", build_dir]
            for key, flag in (
                ("CMAKE_GENERATOR", "-G"),
                ("CMAKE_GENERATOR_PLATFORM", "-A"),
                ("CMAKE_GENERATOR_TOOLSET", "-T"),
            ):
                if makefile_dictionary.get(key):
                    configure += [flag, makefile_dictionary[key]]

            # Configures from scratch for another build directory of the libraries, because the cache
            # still points to the old one.
            library_build_dir = makefile_dictionary.get("CMAKE_BUILD_DIR", "")
            configure_required = not os.path.exists(cache) or not os.path.exists(stamp)
            if not configure_required:
                with open(stamp) as file:
                    if file.read() != library_build_dir:
                        configure.append("--fresh")
                        configure_required = True
            if not configure_required:
                stamp_time = os.path.getmtime(stamp)
                for dependency in ("CMakeLists.txt", "Makefile"):
                    path = os.path.join(self.directory, dependency)
                    if os.path.exists(path) and os.path.getmtime(path) > stamp_time:
                        configure_required = True
            if configure_required:
                self._run_cmake(configure, environment, "the setup with CMake")
                with open(stamp, "w") as file:
                    file.write(library_build_dir)

            self._run_cmake(
                ["cmake", "--build", build_dir, "--parallel", str(jobs)],
                environment,
                "the build with CMake",
            )
            log.info("Compiled the project")
        except (OSError, RuntimeError) as error:
            log.error("%s", error)
            log.error("Cannot build the project %s", self.project_name)
            raise

    def generate_and_build(self):
        log.info(
            "Generating the project %s in %s",
            self.project_name,
            os.path.abspath(self.directory),
        )
        arguments = Project._parse_arguments()
        self._generate()
        if not arguments.generate_only:
            self._build()
