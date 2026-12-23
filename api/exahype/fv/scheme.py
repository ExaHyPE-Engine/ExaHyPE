# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause


class Limiter:
    """The slope-limiter policy types of the MUSCL-Hancock scheme."""

    superbee = "::exahype::fv::limiter::Superbee"
    minmod = "::exahype::fv::limiter::Minmod"
    zero = "::exahype::fv::limiter::Zero"
    average = "::exahype::fv::limiter::Average"
    vanalbada = "::exahype::fv::limiter::VanAlbada"
    mclim = "::exahype::fv::limiter::MinmodCentral"


class SubcellScheme:
    """The C++ description of one finite-volume scheme on a patch or a subgrid."""

    def __init__(
        self,
        reconstruction,
        time_stepping,
        halo_width,
        fallback_reconstruction=None,
        includes=None,
    ):
        if not reconstruction:
            raise ValueError("A subcell scheme needs a reconstruction policy type")
        if not time_stepping:
            raise ValueError("A subcell scheme needs a time-stepping policy type")
        if (
            isinstance(halo_width, bool)
            or not isinstance(halo_width, int)
            or halo_width < 1
        ):
            raise ValueError("A subcell scheme needs a positive integer halo width")
        self._reconstruction = reconstruction
        self._time_stepping = time_stepping
        self._halo_width = halo_width
        self._fallback_reconstruction = fallback_reconstruction
        self._includes = includes or ["exahype/fv/FiniteVolumeScheme.h"]

    @property
    def reconstruction(self):
        return self._reconstruction

    @property
    def time_stepping(self):
        return self._time_stepping

    @property
    def halo_width(self):
        return self._halo_width

    @property
    def fallback_reconstruction(self):
        return self._fallback_reconstruction

    @property
    def includes(self):
        return self._includes


class Godunov:
    """First-order Godunov: Constant reconstruction with one halo volume."""

    halo_width = 1

    def subcell_scheme(self):
        return SubcellScheme(
            reconstruction="::exahype::fv::reconstruction::Constant",
            time_stepping="::exahype::fv::timestepping::SingleStep",
            halo_width=self.halo_width,
            includes=[
                "exahype/fv/FiniteVolumeScheme.h",
                "exahype/fv/reconstruction/Constant.h",
                "exahype/fv/timestepping/SingleStep.h",
            ],
        )

    def __repr__(self):
        return "Godunov()"


class MUSCLHancock:
    """Second-order MUSCL-Hancock: Limited linear reconstruction with two halo volumes.

    ``limiter`` is a policy type of :class:`Limiter`; a solver that sets the
    ``limited_difference`` term limits with its own function, and the policy stays unused.
    """

    halo_width = 2

    def __init__(self, limiter=Limiter.minmod):
        if not isinstance(limiter, str) or not limiter.startswith("::"):
            raise ValueError(
                "The MUSCL-Hancock scheme expects a limiter of exahype.fv.Limiter. A C++ "
                "limiter body belongs into the limited_difference PDE term"
            )
        self.limiter = limiter

    def subcell_scheme(self):
        return SubcellScheme(
            reconstruction="::exahype::fv::reconstruction::LimitedLinear<"
            + self.limiter
            + ">",
            time_stepping="::exahype::fv::timestepping::SingleStep",
            halo_width=self.halo_width,
            fallback_reconstruction=(
                "::exahype::fv::reconstruction::LimitedLinear<::exahype::fv::limiter::Zero>"
            ),
            includes=[
                "exahype/fv/FiniteVolumeScheme.h",
                "exahype/fv/limiter/SlopeLimiter.h",
                "exahype/fv/reconstruction/LimitedLinear.h",
                "exahype/fv/timestepping/SingleStep.h",
            ],
        )

    def __repr__(self):
        return "MUSCLHancock(limiter={})".format(self.limiter)
