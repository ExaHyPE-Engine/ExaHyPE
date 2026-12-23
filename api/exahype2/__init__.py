# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause
"""
Deprecated alias of the Python package exahype.
"""

import importlib
import importlib.abc
import importlib.util
import sys
import warnings

_OLD = __name__
_NEW = "exahype"


class _AliasLoader(importlib.abc.Loader):
    """Returns the exahype module of an exahype2 module name."""

    def create_module(self, spec):
        module = importlib.import_module(_NEW + spec.name[len(_OLD) :])
        self._spec = module.__spec__
        return module

    def exec_module(self, module):
        module.__spec__ = self._spec


class _AliasFinder(importlib.abc.MetaPathFinder):
    """Maps every module name exahype2.<module> onto the module exahype.<module>."""

    def find_spec(self, fullname, path=None, target=None):
        if not fullname.startswith(_OLD + "."):
            return None
        if importlib.util.find_spec(_NEW + fullname[len(_OLD) :]) is None:
            return None
        return importlib.util.spec_from_loader(fullname, _AliasLoader())


warnings.warn(
    "The Python package 'exahype2' is now called 'exahype'. Replace 'exahype2' with "
    "'exahype' in your imports. A future release removes the alias 'exahype2'.",
    FutureWarning,
    stacklevel=2,
)

if not any(isinstance(finder, _AliasFinder) for finder in sys.meta_path):
    sys.meta_path.insert(0, _AliasFinder())

sys.modules[_OLD] = importlib.import_module(_NEW)
