# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org


def algebraic_source():
    return """
  // Integrates the velocity into the displacement, because the slip is the jump of the displacement across the fault.
  for (int axis = 0; axis < DIMENSIONS; axis++) {
    S[Shortcuts::u + axis] = Q[Shortcuts::v + axis];
  }
"""


def userIncludes():
    return [
        "applications/exaseis/riemann-solvers/DynamicRuptureRiemannSolver.h",
        "exahype2/Curvi.h",
        "exahype2/dg/Basis.h",
        "peano4/sfc/ActiveCurve.h",
        "tarch/reader/NetCDFFieldSampler.h",
    ]
