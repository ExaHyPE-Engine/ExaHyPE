# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
"""Contains the unknowns and the auxiliary variables of a solver with their names."""

import os

import exahype2.codegen


class State:
    """Stores the unknowns and the auxiliary variables of a solver and the positions of the named
    variables.
    """

    def __init__(self, name, unknowns, auxiliary_variables):
        self._name = name
        self._names = []
        self._positions = [0]
        self._plot_description = {}
        self._number_of_unknowns = self._count(unknowns)
        self._number_of_auxiliary_variables = self._count(auxiliary_variables)

    def _count(self, data):
        if isinstance(data, bool):
            raise TypeError(
                f"Terminated because the solver {self._name} receives {data!r} as number of unknowns or auxiliary "
                "variables. Pass an integer or a dictionary"
            )
        if isinstance(data, int):
            if data < 0:
                raise ValueError(
                    f"Terminated because the solver {self._name} receives {data} as number of unknowns or "
                    "auxiliary variables. Pass a non-negative integer"
                )
            return data
        if isinstance(data, dict):
            for name, number_of_components in data.items():
                if number_of_components <= 0:
                    raise ValueError(
                        f"Terminated because the variable '{name}' of the solver {self._name} has "
                        f"{number_of_components} components. Give every variable a positive number of components"
                    )
            self._names.extend(data.keys())
            self._plot_description.update(data)
            for number_of_components in data.values():
                self._positions.append(self._positions[-1] + number_of_components)
            return sum(data.values())
        raise TypeError(
            f"Terminated because the solver {self._name} receives a value of type '{type(data).__name__}' as "
            "number of unknowns or auxiliary variables. Pass an integer or a dictionary"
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
        return self._names

    @property
    def plot_description(self):
        return self._plot_description

    @property
    def has_names(self):
        return bool(self._names)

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
                    f"Terminated because a selected unknown of the solver {self._name} is {item!r}. "
                    "Pass an index or a variable name"
                )
            if isinstance(item, str):
                if item not in self._names:
                    raise ValueError(
                        f"Terminated because the selected unknown '{item}' matches 0 variables of the solver "
                        f"{self._name}. Choose the unknowns from the variables {self._names}"
                    )
                position = self._names.index(item)
                indices.extend(
                    range(self._positions[position], self._positions[position + 1])
                )
            elif isinstance(item, int):
                indices.append(item)
            else:
                raise TypeError(
                    f"Terminated because a selected unknown of the solver {self._name} is of type "
                    f"'{type(item).__name__}'. Pass an index or a variable name"
                )
        result = []
        for index in indices:
            if index < 0 or index >= self._number_of_unknowns:
                raise ValueError(
                    f"Terminated because the selected unknown {index} of the solver {self._name} is outside the "
                    f"range of its {self._number_of_unknowns} unknowns. "
                    f"Pass a non-negative index below {self._number_of_unknowns}"
                )
            if index not in result:
                result.append(index)
        if not result:
            raise ValueError(
                f"Terminated because a selection of unknowns of the solver {self._name} contains 0 unknowns. "
                "Select at least one unknown"
            )
        return result

    def generate_shortcuts(self, dictionary, namespace, output):
        """Adds the header with the variable shortcuts to the output when the variables have names."""
        if not self.has_names:
            return
        dictionary["USE_VARIABLE_SHORTCUTS"] = True
        dictionary["VARIABLE_NAMES"] = self._names
        dictionary["VARIABLE_POSITIONS"] = self._positions
        output.add(
            exahype2.codegen.TemplatedFile(
                os.path.join(
                    os.path.dirname(os.path.realpath(__file__)),
                    "VariableShortcuts.h.jinja2",
                ),
                None,
                self._name + "VariableShortcuts",
                namespace,
                "",
                dictionary,
                True,
            )
        )
        output.makefile.add_h_file(self._name + "VariableShortcuts.h", generated=True)
