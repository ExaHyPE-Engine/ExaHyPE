# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
"""Contains the unknowns and the auxiliary variables of a solver with their names."""

import os

import exahype2.codegen


class SymmetricMatrix:
    """Declares a variable as a symmetric matrix, which the state stores as its diagonal followed by its upper triangle."""

    def __init__(self, size):
        if isinstance(size, bool) or not isinstance(size, int) or size <= 0:
            raise ValueError(
                f"Terminated because the size of a symmetric matrix is {size!r}. Pass a positive integer"
            )
        self.size = size

    @property
    def entries(self):
        return self.size * (self.size + 1) // 2

    def __repr__(self):
        return f"SymmetricMatrix({self.size})"


def _is_positive_int(value):
    return isinstance(value, int) and not isinstance(value, bool) and value > 0


def _matrix_of(shape):
    """Returns the C++ type, the number of values and the header of a matrix shape, or None for a scalar or a vector."""
    if isinstance(shape, SymmetricMatrix):
        return (
            f"tarch::la::SymmetricMatrix<{shape.size}, Value>",
            shape.entries,
            "tarch/la/SymmetricMatrix.h",
        )
    if (
        isinstance(shape, tuple)
        and len(shape) == 2
        and all(_is_positive_int(extent) for extent in shape)
    ):
        return (
            f"tarch::la::Matrix<{shape[0]}, {shape[1]}, Value>",
            shape[0] * shape[1],
            "tarch/la/Matrix.h",
        )
    return None


def _member(name, shape):
    """Returns the data member of a variable, which is a scalar or a vector for a size, a matrix for a matrix shape and a vector of matrices for a pair of both."""
    matrix = _matrix_of(shape)
    if matrix is not None:
        return {
            "name": name,
            "declaration": f"{matrix[0]} {name}",
            "entries": matrix[1],
            "scalar": False,
            "blocks": 0,
            "includes": [matrix[2]],
        }
    if (
        isinstance(shape, tuple)
        and len(shape) == 2
        and _is_positive_int(shape[0])
        and _matrix_of(shape[1]) is not None
    ):
        block = _matrix_of(shape[1])
        return {
            "name": name,
            "declaration": f"tarch::la::Vector<{shape[0]}, {block[0]}> {name}",
            "entries": shape[0] * block[1],
            "scalar": False,
            "blocks": shape[0],
            "block_entries": block[1],
            "includes": [block[2], "tarch/la/Vector.h"],
        }
    if _is_positive_int(shape):
        return {
            "name": name,
            "declaration": (
                "Value " + name
                if shape == 1
                else f"tarch::la::Vector<{shape}, Value> {name}"
            ),
            "entries": shape,
            "scalar": shape == 1,
            "blocks": 0,
            "includes": ["tarch/la/Vector.h"],
        }
    raise ValueError(
        f"Terminated because the shape of the variable '{name}' is {shape!r}. Pass a positive integer, a pair of "
        "positive integers, an 'exahype2.SymmetricMatrix' or a pair of a positive integer and one of these matrix shapes"
    )


class State:
    """Stores the unknowns and the auxiliary variables of a solver and the positions of the named variables."""

    RESERVED_NAMES = ("unknowns", "auxiliaryVariables")

    def __init__(self, name, unknowns, auxiliary_variables):
        self._name = name
        self._variables = []
        self._plot_description = {}
        self._unknown_members = []
        self._auxiliary_members = []
        self._number_of_unknowns = self._count(
            unknowns, "unknowns", self._unknown_members, 0
        )
        self._number_of_auxiliary_variables = self._count(
            auxiliary_variables,
            "auxiliaryVariables",
            self._auxiliary_members,
            self._number_of_unknowns,
        )

    def _count(self, data, group, members, position):
        if isinstance(data, bool):
            raise TypeError(
                f"Terminated because the solver {self._name} receives {data!r} as number of unknowns or auxiliary variables. Pass an integer or a dictionary"
            )
        if isinstance(data, int):
            if data < 0:
                raise ValueError(
                    f"Terminated because the solver {self._name} receives {data} as number of unknowns or auxiliary variables. Pass a non-negative integer"
                )
            if data > 0:
                members.append(
                    {
                        "name": group,
                        "declaration": f"tarch::la::Vector<{data}, Value> {group}",
                        "entries": data,
                        "scalar": False,
                        "blocks": 0,
                        "includes": ["tarch/la/Vector.h"],
                    }
                )
            return data
        if isinstance(data, dict):
            for name, shape in data.items():
                if not name.isidentifier() or name in State.RESERVED_NAMES:
                    raise ValueError(
                        f"Terminated because the variable name '{name}' of the solver {self._name} is not a C++ identifier or is "
                        f"reserved. Choose a C++ identifier other than {' and '.join(State.RESERVED_NAMES)}"
                    )
                member = _member(name, shape)
                members.append(member)
                self._variables.append(
                    {"name": name, "position": position, "count": member["entries"]}
                )
                self._plot_description[name] = member["entries"]
                position += member["entries"]
            return sum(member["entries"] for member in members)
        raise TypeError(
            f"Terminated because the solver {self._name} receives a value of type '{type(data).__name__}' as number of unknowns or auxiliary variables. Pass an integer or a dictionary"
        )

    @property
    def number_of_unknowns(self):
        return self._number_of_unknowns

    @property
    def number_of_auxiliary_variables(self):
        return self._number_of_auxiliary_variables

    @property
    def number_of_data(self):
        return self._number_of_unknowns + self._number_of_auxiliary_variables

    @property
    def names(self):
        return [variable["name"] for variable in self._variables]

    @property
    def plot_description(self):
        return self._plot_description

    @property
    def has_names(self):
        return bool(self._variables)

    def indices_of(self, selection):
        """Returns the indices of a selection of unknowns, given as indices or variable names."""
        if selection is None:
            return list(range(self._number_of_unknowns))
        if isinstance(selection, (int, str)):
            selection = [selection]
        indices = []
        for item in selection:
            if isinstance(item, bool):
                raise TypeError(
                    f"Terminated because a selected unknown of the solver {self._name} is {item!r}. Pass an index or a variable name"
                )
            if isinstance(item, str):
                variables = [
                    variable for variable in self._variables if variable["name"] == item
                ]
                if not variables:
                    raise ValueError(
                        f"Terminated because the selected unknown '{item}' matches none of the variables of the solver {self._name}. Choose the unknowns from the variables {self.names}"
                    )
                indices.extend(
                    range(
                        variables[0]["position"],
                        variables[0]["position"] + variables[0]["count"],
                    )
                )
            elif isinstance(item, int):
                indices.append(item)
            else:
                raise TypeError(
                    f"Terminated because a selected unknown of the solver {self._name} is of type '{type(item).__name__}'. Pass an index or a variable name"
                )
        result = []
        for index in indices:
            if index < 0 or index >= self._number_of_unknowns:
                raise ValueError(
                    f"Terminated because the selected unknown {index} of the solver {self._name} is outside the range of its {self._number_of_unknowns} unknowns. Pass a non-negative index below {self._number_of_unknowns}"
                )
            if index not in result:
                result.append(index)
        if not result:
            raise ValueError(
                f"Terminated because a selection of unknowns of the solver {self._name} contains 0 unknowns. Select at least one unknown"
            )
        return result

    def generate_state(self, dictionary, namespace, output):
        """Writes the headers with the state structs of the solver and their arithmetic."""
        dictionary["STATE_UNKNOWN_MEMBERS"] = self._unknown_members
        dictionary["STATE_AUXILIARY_MEMBERS"] = self._auxiliary_members
        dictionary["STATE_INCLUDES"] = sorted(
            {
                include
                for member in self._unknown_members + self._auxiliary_members
                for include in member["includes"]
            }
            | {"tarch/la/Vector.h"}
        )
        template_directory = os.path.dirname(os.path.realpath(__file__))
        output.add(
            exahype2.codegen.TemplatedFile(
                os.path.join(template_directory, "State.h.jinja2"),
                None,
                self._name + "State",
                namespace,
                "",
                dictionary,
            )
        )
        output.add(
            exahype2.codegen.TemplatedFile(
                os.path.join(template_directory, "State.cpph.jinja2"),
                None,
                self._name + "State",
                namespace,
                "",
                dictionary,
            )
        )
        output.makefile.add_h_file(self._name + "State.h", generated=True)
        output.makefile.add_h_file(self._name + "State.cpph", generated=True)
