# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
"""Contains the Godunov scheme and the MUSCL-Hancock scheme with its slope limiters."""


class Limiter:
    """Lists the slope limiters of the MUSCL-Hancock scheme."""

    superbee = "::exahype2::fv::limiter::Superbee"
    minmod = "::exahype2::fv::limiter::Minmod"
    zero = "::exahype2::fv::limiter::Zero"
    average = "::exahype2::fv::limiter::Average"
    vanalbada = "::exahype2::fv::limiter::VanAlbada"
    mclim = "::exahype2::fv::limiter::MinmodCentral"


class SubcellScheme:
    """Describes one finite-volume scheme on a patch or a subgrid."""

    def __init__(
        self,
        reconstruction,
        time_stepping,
        halo_width,
        fallback_reconstruction=None,
        includes=None,
    ):
        if not reconstruction:
            raise ValueError(
                f"Terminated because the reconstruction of the subcell scheme is {reconstruction!r}. "
                "Pass a reconstruction"
            )
        if not time_stepping:
            raise ValueError(
                f"Terminated because the time integration of the subcell scheme is {time_stepping!r}. "
                "Pass a time integration"
            )
        if (
            isinstance(halo_width, bool)
            or not isinstance(halo_width, int)
            or halo_width < 1
        ):
            raise ValueError(
                f"Terminated because the halo width of the subcell scheme is {halo_width!r}. "
                "Pass a positive integer"
            )
        self._reconstruction = reconstruction
        self._time_stepping = time_stepping
        self._halo_width = halo_width
        self._fallback_reconstruction = fallback_reconstruction
        self._includes = includes or ["exahype2/fv/FiniteVolumeScheme.h"]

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
    """Selects the first-order Godunov scheme: Constant reconstruction with one halo volume."""

    halo_width = 1

    def subcell_scheme(self):
        return SubcellScheme(
            reconstruction="::exahype2::fv::reconstruction::Constant",
            time_stepping="::exahype2::fv::timestepping::SingleStep",
            halo_width=self.halo_width,
            includes=[
                "exahype2/fv/FiniteVolumeScheme.h",
                "exahype2/fv/reconstruction/Constant.h",
                "exahype2/fv/timestepping/SingleStep.h",
            ],
        )

    def __repr__(self):
        return "Godunov()"


class MUSCLHancock:
    """Selects the second-order MUSCL-Hancock scheme: Limited linear reconstruction with two halo
    volumes.
    """

    halo_width = 2

    def __init__(self, limiter=Limiter.minmod):
        if not isinstance(limiter, str) or not limiter.startswith("::"):
            raise ValueError(
                f"Terminated because the limiter of the MUSCL-Hancock scheme is {limiter!r}. "
                "Choose a predefined limiter or pass your own limiter as the limited difference term"
            )
        self.limiter = limiter

    def subcell_scheme(self):
        return SubcellScheme(
            reconstruction="::exahype2::fv::reconstruction::LimitedLinear<"
            + self.limiter
            + ">",
            time_stepping="::exahype2::fv::timestepping::SingleStep",
            halo_width=self.halo_width,
            fallback_reconstruction=(
                "::exahype2::fv::reconstruction::LimitedLinear<::exahype2::fv::limiter::Zero>"
            ),
            includes=[
                "exahype2/fv/FiniteVolumeScheme.h",
                "exahype2/fv/limiter/SlopeLimiter.h",
                "exahype2/fv/reconstruction/LimitedLinear.h",
                "exahype2/fv/timestepping/SingleStep.h",
            ],
        )

    def __repr__(self):
        return f"MUSCLHancock(limiter={self.limiter})"
