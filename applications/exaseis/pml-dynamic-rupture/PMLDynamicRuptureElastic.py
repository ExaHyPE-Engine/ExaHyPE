# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause


def algebraic_source():
    return """
  // The "phd" tag of ExaSeis adds this term in PMLSlipWeakening.cpp, line 468, and its Zenodo release
  // omits it.
  for (int axis = 0; axis < DIMENSIONS; axis++) {
    S[Shortcuts::u + axis] = Q[Shortcuts::v + axis];
  }
"""


def userIncludes():
    return [
        "applications/exaseis/riemannSolvers/DynamicRuptureRiemannSolver.h",
        "exahype/Curvi.h",
        "exahype/dg/Basis.h",
        "peano/sfc/ActiveCurve.h",
        "tarch/reader/NetCDFFieldSampler.h",
    ]
