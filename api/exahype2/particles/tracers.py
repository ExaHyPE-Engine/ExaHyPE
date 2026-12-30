# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
"""Contains the tracers with their initial positions, CSV database and error measurement."""

import math

from .forces import Forces


class Tracers:
    """Configures the tracer particles that one solver moves through its solution."""

    def __init__(self, name, particle_attributes):
        self._name = name
        if isinstance(particle_attributes, dict):
            self._number_of_data = sum(particle_attributes["unknowns"].values())
        elif isinstance(particle_attributes, int) and not isinstance(
            particle_attributes, bool
        ):
            self._number_of_data = particle_attributes
        else:
            raise TypeError(
                f"Terminated because the particle attributes of the tracer set {self._name} are "
                f"{particle_attributes!r}. Pass an integer or a dictionary"
            )
        if self._number_of_data < 0:
            raise ValueError(
                f"Terminated because the number of data entries of the tracer set {self._name} is "
                f"{self._number_of_data}. Pass a non-negative number"
            )
        self._coordinates = []
        self._coordinate_transform = None
        self._data = []
        self._files = []
        self._database = None
        self._error = None
        self._face_traces = None
        self._solver = None
        self._forces = Forces()
        self._initialisation = True
        self._time_steps = True

    @property
    def name(self):
        return self._name

    @property
    def number_of_data(self):
        return self._number_of_data

    @property
    def solver(self):
        return self._solver

    @property
    def forces(self):
        return self._forces

    @property
    def error_measurement(self):
        return self._error

    @property
    def reads_a_file(self):
        return bool(self._files)

    @property
    def records_a_database(self):
        return self._database is not None

    def insert_by_coordinates(self, coordinates, transform=None):
        """Adds one particle with zero data per coordinate."""
        for coordinate in coordinates:
            entries = [float(component) for component in coordinate]
            if len(entries) < 2:
                raise ValueError(
                    f"Terminated because the coordinate {entries} of the tracer set {self._name} has fewer than "
                    "two components. Give every coordinate two components or more"
                )
            self._coordinates.append(entries)
        if transform is not None:
            if self._coordinate_transform not in (None, str(transform)):
                raise ValueError(
                    f"Terminated because the coordinates of the tracer set {self._name} use the transforms "
                    f"'{self._coordinate_transform}' and '{transform}'. Map all coordinates through one transform"
                )
            self._coordinate_transform = str(transform)
        return self

    def sample_face_traces(self, normal, position, difference_fields=()):
        """Writes the mean of the two solution traces on a face, or the upper minus the lower trace for
        the difference fields, into every particle on a plane.
        """
        self._face_traces = {
            "NORMAL": str(normal),
            "POSITION": str(position),
            "DIFFERENCE_FIELDS": list(difference_fields),
        }
        return self

    @property
    def samples_face_traces(self):
        return self._face_traces is not None

    def insert_with_data(self, values, number_of_data=None):
        """Adds particles with their coordinates followed by their data entries."""
        if number_of_data is not None and int(number_of_data) != self._number_of_data:
            raise ValueError(
                f"Terminated because the data of the tracer set {self._name} has {number_of_data} entries "
                f"per particle. Pass {self._number_of_data} entries per particle"
            )
        if isinstance(values, str):
            self._data.append(values.strip())
        else:
            for particle in values:
                self._data.append([float(value) for value in particle])
        return self

    def insert_from_file(
        self,
        filename,
        scale_factor=1.0,
        save_initial_position=False,
        initial_position_index=(1, 2, 3),
    ):
        """Adds one particle per line of a coordinate file."""
        indices = [int(index) for index in initial_position_index]
        if len(indices) not in (2, 3):
            raise ValueError(
                f"Terminated because the initial position of the tracer set {self._name} uses the data indices "
                f"{indices}. Pass one data index per axis"
            )
        if save_initial_position and max(indices) >= self._number_of_data:
            raise ValueError(
                f"Terminated because the initial position of the tracer set {self._name} uses the data entry "
                f"{max(indices)} of a particle with {self._number_of_data} data entries. "
                f"Give the tracer set more than {max(indices)} data entries"
            )
        self._files.append(
            {
                "FILENAME": str(filename),
                "SCALE": repr(float(scale_factor)),
                "SAVE_INITIAL_POSITION": bool(save_initial_position),
                "INITIAL_POSITION_INDEX": indices,
            }
        )
        return self

    def dump_into_database(
        self,
        filename,
        position_delta_between_two_snapshots=1e-8,
        time_delta_between_two_snapshots=0,
        output_precision=8,
        use_relative_deltas=False,
        initial_record_time=-1,
        last_record_time=1e8,
    ):
        """Appends a snapshot of a particle to a CSV file once the particle has moved or waited long
        enough.
        """
        self._database = {
            "FILENAME": str(filename),
            "POSITION_DELTA": repr(float(position_delta_between_two_snapshots)),
            "TIME_DELTA": repr(float(time_delta_between_two_snapshots)),
            "OUTPUT_PRECISION": int(output_precision),
            "USE_RELATIVE_DELTAS": "true" if use_relative_deltas else "false",
            "INITIAL_RECORD_TIME": repr(float(initial_record_time)),
            "LAST_RECORD_TIME": repr(float(last_record_time)),
        }
        return self

    def attach(self, solver, forces, initialisation, time_steps):
        """Binds the tracers to the solver that moves them."""
        if self._solver is not None and self._solver is not solver:
            raise ValueError(
                f"Terminated because two solvers trace the tracer set {self._name}. "
                "Trace the tracer set with one solver"
            )
        if forces is not None and not isinstance(forces, Forces):
            raise TypeError(
                f"Terminated because the forces of the tracer set {self._name} are {forces!r}. "
                "Pass particle forces"
            )
        if self._face_traces is not None and forces is not None:
            raise ValueError(
                f"Terminated because the tracer set {self._name} samples face traces and receives forces. "
                "Remove the forces from the tracer set"
            )
        self._solver = solver
        self._forces = forces if forces is not None else Forces()
        self._initialisation = bool(initialisation)
        self._time_steps = bool(time_steps)
        for field in self._forces.interpolated_fields:
            if field >= self._number_of_data:
                raise ValueError(
                    f"Terminated because the forces of the tracer set {self._name} interpolate into the data entry "
                    f"{field} of a particle with {self._number_of_data} data entries. "
                    f"Give the tracer set more than {field} data entries"
                )

    def measure_error(self, file, every):
        if (
            isinstance(every, bool)
            or not isinstance(every, (int, float))
            or not math.isfinite(every)
            or every < 0
        ):
            raise ValueError(
                f"Terminated because the time interval of the error measurement of the tracer set {self._name} "
                f"is {every!r}. Pass a finite non-negative number"
            )
        self._error = {"FILE": str(file), "EVERY": repr(float(every))}

    def _rendered_data(self, dimensions):
        """Returns the C++ initialiser of the particles with data."""
        if not self._data:
            return None
        rows = []
        for particle in self._data:
            if isinstance(particle, str):
                rows.append(particle.strip().strip("{}").strip())
                continue
            expected = dimensions + self._number_of_data
            if len(particle) != expected:
                raise ValueError(
                    f"Terminated because a particle of the tracer set {self._name} has {len(particle)} values. "
                    f"Pass {expected} values per particle"
                )
            rows.append(", ".join(repr(value) for value in particle))
        return "{" + ", ".join(row for row in rows if row) + "}"

    def dictionary(self, dimensions):
        """Returns the template entries of the tracers for a number of dimensions."""
        if self._solver is None:
            raise ValueError(
                f"Terminated because the tracer set {self._name} needs a solver. Trace the tracer set with a solver"
            )
        for coordinate in self._coordinates:
            if len(coordinate) < dimensions:
                raise ValueError(
                    f"Terminated because the coordinate {coordinate} of the tracer set {self._name} has "
                    f"{len(coordinate)} components in {dimensions}D. Give every coordinate {dimensions} components"
                )
        for file in self._files:
            if len(file["INITIAL_POSITION_INDEX"]) < dimensions:
                raise ValueError(
                    f"Terminated because the initial position of the tracer set {self._name} uses the data indices "
                    f"{file['INITIAL_POSITION_INDEX']} in {dimensions}D. Pass one data index per axis"
                )
        return {
            "NAME": self._name,
            "NUMBER_OF_DATA": self._number_of_data,
            "FORCES": self._forces.dictionary(),
            "FIELDS": self._forces.dictionary()["FIELDS"],
            "INITIALISATION": self._initialisation,
            "TIME_STEPS": self._time_steps,
            "COORDINATES": [
                [repr(component) for component in coordinate[:dimensions]]
                for coordinate in self._coordinates
            ],
            "COORDINATE_TRANSFORM": self._coordinate_transform,
            "FACE_TRACES": (
                None
                if self._face_traces is None
                else dict(
                    self._face_traces,
                    DIFFERENCE_FIELDS=(
                        self._solver.state.indices_of(
                            self._face_traces["DIFFERENCE_FIELDS"]
                        )
                        if self._face_traces["DIFFERENCE_FIELDS"]
                        else []
                    ),
                )
            ),
            "DATA": self._rendered_data(dimensions),
            "FILES": [
                dict(
                    file,
                    INITIAL_POSITION_INDEX=file["INITIAL_POSITION_INDEX"][:dimensions],
                )
                for file in self._files
            ],
            "DATABASE": self._database,
            "ERROR": self._error,
        }
