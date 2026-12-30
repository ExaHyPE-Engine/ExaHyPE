# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
"""Contains the fixed and the adaptive time stepping."""

import math


def _positive_finite(value, name):
    if (
        isinstance(value, bool)
        or not isinstance(value, (int, float))
        or not math.isfinite(value)
        or value <= 0
    ):
        raise ValueError(
            f"Terminated because {name} is {value!r}. Choose a finite positive number"
        )
    return value


class Fixed:
    """Fixes the time step size for the maximum admissible mesh size and shrinks it with the
    minimum mesh size.
    """

    rule = "Fixed"
    adaptive = False

    def __init__(self, normalised_time_step_size):
        self.factor = _positive_finite(
            normalised_time_step_size, "the normalised time step size"
        )

    def __repr__(self):
        return f"TimeStepping.Fixed({self.factor})"


class Adaptive:
    """Derives the time step size from the CFL condition, relaxed by a factor."""

    rule = "Adaptive"
    adaptive = True

    def __init__(self, relaxation):
        self.factor = _positive_finite(relaxation, "the time step relaxation")

    def __repr__(self):
        return f"TimeStepping.Adaptive({self.factor})"


class TimeStepping:
    """Offers the fixed and the adaptive time stepping of a solver."""

    Fixed = Fixed
    Adaptive = Adaptive


def of(value):
    """Converts a value into a time-stepping mode and rejects anything else."""
    if isinstance(value, (Fixed, Adaptive)):
        return value
    raise TypeError(
        f"Terminated because the time stepping is {value!r}. Choose fixed or adaptive time stepping"
    )
