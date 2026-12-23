# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause
import ast
import os
import sys

API = os.path.join(os.path.dirname(os.path.realpath(__file__)), "..", "api")
PACKAGE = os.path.join(API, "exahype")

LAYERS = {
    "exahype.log": 0,
    "exahype.codegen": 0,
    "exahype.precision": 0,
    "exahype.state": 3,
    "exahype.pde_terms": 3,
    "exahype.particles": 3,
    "exahype.time_stepping": 3,
    "exahype.solver": 3,
    "exahype.fv": 4,
    "exahype.dg": 4,
    "exahype.main": 5,
    "exahype.project": 5,
    "exahype": 6,
}


def layer_of(module):
    """Returns the layer of the longest entry of LAYERS that prefixes the module name."""
    candidate = module
    while candidate:
        if candidate in LAYERS:
            return LAYERS[candidate]
        candidate = candidate.rpartition(".")[0]
    raise KeyError(module)


def module_name(path):
    relative = os.path.relpath(path, API)[: -len(".py")]
    if relative.endswith("/__init__"):
        relative = relative[: -len("/__init__")]
    return relative.replace(os.sep, ".")


def imported_modules(path, module):
    """Returns the exahype modules that a file imports, with relative imports resolved."""
    package = module if path.endswith("__init__.py") else module.rpartition(".")[0]
    with open(path) as source:
        tree = ast.parse(source.read(), path)
    result = []
    for node in ast.walk(tree):
        if isinstance(node, ast.Import):
            result += [
                alias.name for alias in node.names if alias.name.startswith("exahype")
            ]
        elif isinstance(node, ast.ImportFrom):
            if node.level == 0:
                base = node.module
            else:
                base = ".".join(
                    package.split(".")[: len(package.split(".")) - node.level + 1]
                )
                if node.module:
                    base += "." + node.module
            if not base.startswith("exahype"):
                continue
            if node.module is None:
                result += [base + "." + alias.name for alias in node.names]
            else:
                result.append(base)
    return result


def main():
    violations = []
    for directory, _, files in os.walk(PACKAGE):
        for name in files:
            if not name.endswith(".py"):
                continue
            path = os.path.join(directory, name)
            module = module_name(path)
            if module == "exahype":
                continue
            for imported in imported_modules(path, module):
                if layer_of(imported) > layer_of(module):
                    violations.append("{} imports {}".format(module, imported))
    for violation in sorted(violations):
        print(violation)
    print("{} violations".format(len(violations)))
    return 1 if violations else 0


if __name__ == "__main__":
    sys.exit(main())
