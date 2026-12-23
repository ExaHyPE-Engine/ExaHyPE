# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause
import importlib

_LAZY_MODULES = {
    "codegen": "exahype.codegen",
    "dg": "exahype.dg",
    "fv": "exahype.fv",
    "particles": "exahype.particles",
}

_LAZY_ATTRIBUTES = {
    "log": (".log", "log"),
    "Main": (".main", "Main"),
    "Precision": (".precision", "Precision"),
    "Project": (".project", "Project"),
    "TimeStepping": (".time_stepping", "TimeStepping"),
}

__all__ = list(_LAZY_MODULES.keys()) + list(_LAZY_ATTRIBUTES.keys())


def __getattr__(name):
    if name in _LAZY_MODULES:
        value = importlib.import_module(_LAZY_MODULES[name])
        globals()[name] = value
        return value

    if name in _LAZY_ATTRIBUTES:
        module_name, attribute_name = _LAZY_ATTRIBUTES[name]
        module = importlib.import_module(module_name, __name__)
        value = getattr(module, attribute_name)
        globals()[name] = value
        return value

    raise AttributeError(f"The module {__name__!r} cannot find the attribute {name!r}")
