# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause
import importlib

from .basis import GaussLegendreBasis as GaussLegendre
from .basis import GaussLobattoBasis as GaussLobatto

_LAZY_MODULES = {
    "ader": "exahype.dg.ader",
    "limiting": "exahype.dg.limiting",
    "rk": "exahype.dg.rk",
}

__all__ = list(_LAZY_MODULES.keys()) + ["GaussLegendre", "GaussLobatto"]


def __getattr__(name):
    if name in _LAZY_MODULES:
        value = importlib.import_module(_LAZY_MODULES[name])
        globals()[name] = value
        return value

    raise AttributeError(f"The module {__name__!r} cannot find the attribute {name!r}")
