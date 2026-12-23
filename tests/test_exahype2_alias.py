# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause
"""
Checks that the deprecated package name exahype2 is an alias of the package exahype.
"""

import os
import subprocess
import sys

API = os.path.join(os.path.dirname(os.path.realpath(__file__)), "..", "api")

CHECK = """
import warnings

with warnings.catch_warnings(record=True) as caught:
    warnings.simplefilter("always")
    import exahype2.fv
    import exahype2.dg.ader
    from exahype2.pde_terms import flux
    import exahype2

import exahype
import exahype.dg.ader
import exahype.fv
import exahype.pde_terms

assert exahype2 is exahype
assert exahype2.fv is exahype.fv
assert exahype2.dg.ader is exahype.dg.ader
assert flux is exahype.pde_terms.flux
assert exahype.fv.__spec__.name == "exahype.fv", exahype.fv.__spec__.name
assert exahype.dg.ader.__spec__.name == "exahype.dg.ader", exahype.dg.ader.__spec__.name
assert exahype2.Project is exahype.Project

future = [w for w in caught if issubclass(w.category, FutureWarning)]
assert len(future) == 1, [str(w.message) for w in caught]
assert future[0].filename == "<string>", future[0].filename
assert "'exahype2' is now called 'exahype'" in str(future[0].message)

try:
    import exahype2.does_not_exist
except ModuleNotFoundError as error:
    assert error.name == "exahype2.does_not_exist", error.name
else:
    raise AssertionError("exahype2.does_not_exist imports")
"""

if __name__ == "__main__":
    environment = dict(os.environ, PYTHONPATH=API)
    subprocess.run([sys.executable, "-c", CHECK], env=environment, check=True)
    print("The package name exahype2 is an alias of the package exahype.")
