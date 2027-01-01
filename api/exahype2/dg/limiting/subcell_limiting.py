# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
"""Contains the configuration of the a posteriori subcell limiter with its finite-volume scheme."""

from exahype2.dg.operator_tables import flatten
from exahype2.dg.operator_tables import table
from exahype2.fv.scheme import Godunov
from exahype2.fv.scheme import MUSCLHancock

from .projection_matrices import create_dmp_sampling_matrices
from .projection_matrices import create_subcell_projection_matrices


class SubcellLimiting:
    """Configures the a posteriori subcell limiter of a discontinuous Galerkin solver."""

    @property
    def subcell_limiter_is_enabled(self):
        return getattr(self, "_subcell_limiter_scheme", None) is not None

    def add_subcell_limiter(
        self,
        scheme,
        number_of_dmp_observables=0,
        dmp_relaxation_parameter=0.0,
        dmp_differences_scaling=0.0,
    ):
        """Enables a posteriori limiting, whose discrete maximum principle widens the previous range of a cell and its neighbours by the larger of the relaxation parameter and the scaled range."""
        if self.subcell_limiter_is_enabled:
            raise RuntimeError(
                f"Terminated because the solver {self._name} already has a subcell limiter. Add one subcell limiter per solver"
            )
        if not isinstance(scheme, (Godunov, MUSCLHancock)):
            raise TypeError(
                f"Terminated because the scheme of the subcell limiter is {scheme!r}. Choose the Godunov or the MUSCL-Hancock scheme"
            )
        if self.precision.storage not in ("float", "double"):
            raise ValueError(
                f"Terminated because the storage precision of the solver {self._name} is '{self.precision.storage}'. Store the solution in single or double precision for the subcell limiter"
            )
        subcells_per_axis = 2 * self._order + 1
        if scheme.halo_size > subcells_per_axis:
            raise ValueError(
                f"Terminated because the halo size {scheme.halo_size} of the subcell scheme exceeds the {subcells_per_axis} subcells per axis. Increase the order or choose a scheme with a narrower stencil"
            )
        if number_of_dmp_observables < 0:
            raise ValueError(
                f"Terminated because the number of observables of the discrete maximum principle is {number_of_dmp_observables}. Pass a non-negative number"
            )
        if dmp_relaxation_parameter < 0.0 or dmp_differences_scaling < 0.0:
            raise ValueError(
                f"Terminated because the relaxation parameters of the discrete maximum principle are {dmp_relaxation_parameter} and {dmp_differences_scaling}. Pass non-negative values"
            )

        self._subcell_limiter_scheme = scheme
        self._subcell_limiter_number_of_dmp_observables = number_of_dmp_observables
        self._subcell_limiter_dmp_relaxation_parameter = dmp_relaxation_parameter
        self._subcell_limiter_dmp_differences_scaling = dmp_differences_scaling
        return self

    @property
    def _subcell_limiter_uses_dmp(self):
        return self._subcell_limiter_number_of_dmp_observables > 0

    def _validate_subcell_limiter(self):
        if not self.subcell_limiter_is_enabled:
            return
        if not self._subcell_limiter_uses_dmp and not self.pde_terms.is_set(
            "physical_admissibility"
        ):
            raise ValueError(
                f"Terminated because the subcell limiter of the solver {self._name} has 0 observables of the discrete maximum principle. Pass a physical admissibility test or a positive number of observables"
            )
        if self._subcell_limiter_uses_dmp and not self.pde_terms.is_set(
            "dmp_observables"
        ):
            raise ValueError(
                f"Terminated because the subcell limiter of the solver {self._name} has {self._subcell_limiter_number_of_dmp_observables} observables of the discrete maximum principle. Pass the observables as a PDE term"
            )
        if getattr(self, "_initialise_cells", False):
            raise ValueError(
                f"Terminated because the solver {self._name} has a subcell limiter and an initial condition per cell. Use a pointwise initial condition with the subcell limiter"
            )

    def _subcell_limiter_includes(self):
        """Returns the headers of the limiter and its finite-volume scheme."""
        if not self.subcell_limiter_is_enabled:
            return []
        return [
            self._name + "SubcellProjection.h",
            "exahype2/dg/limiting/SubcellLimiter.h",
        ] + list(self._subcell_limiter_scheme.subcell_scheme().includes)

    def _subcell_limiter_cpp_type(self):
        """Returns the C++ limiter type of this solver."""
        if not self.subcell_limiter_is_enabled:
            return "void"
        return f"::exahype2::dg::limiting::SubcellLimiter<{self._solver_type()}, {self.precision.storage}, {self.precision.compute}>"

    def _subcell_limiter_state_aliases(self, prefix, precision):
        if not self.subcell_limiter_is_enabled or not self._subcell_limiter_uses_dmp:
            return []
        return [
            f"using {prefix}Observables = tarch::la::Vector<NumberOfObservables, {precision}>;"
        ]

    def _subcell_limiter_constants(self):
        """Returns the C++ constants and type aliases of the subcell layout and the scheme, or an empty list for an unlimited solver."""
        if not self.subcell_limiter_is_enabled:
            return []
        scheme = self._subcell_limiter_scheme.subcell_scheme()
        return [
            f"static constexpr int  VolumesPerAxis             = {2 * self._order + 1};",
            f"static constexpr int  NumberOfObservables        = {self._subcell_limiter_number_of_dmp_observables};",
            f"using Reconstruction         = {scheme.reconstruction};",
            f"using FallbackReconstruction = {scheme.fallback_reconstruction or 'void'};",
            f"using TimeIntegration        = {scheme.time_stepping};",
        ]

    def _subcell_limiter_arguments(self):
        """Returns the constructor arguments of the limiter as C++ text, or an empty text for an unlimited solver."""
        if not self.subcell_limiter_is_enabled:
            return ""
        return f"{repr(float(self._subcell_limiter_dmp_relaxation_parameter))}, {repr(float(self._subcell_limiter_dmp_differences_scaling))}"

    def _subcell_limiter_table_class(self):
        """Returns the projection tables of the limiter as an entry of the operator tables."""
        nodes_to_subcells, subcells_to_nodes = create_subcell_projection_matrices(
            self._basis
        )
        nodes_to_lobatto, _ = create_dmp_sampling_matrices(self._basis)
        return {
            "name": "SubcellProjection",
            "documentation": (
                "Stores the 1D projections between the nodes and the subcells of the limiter, flattened\n"
                "with the input node as the leading index."
            ),
            "tables": [
                table(
                    "QuadraturePoints",
                    self._basis.rounded_quadrature_points,
                    self._basis.QUADRATURE_POINTS_DOCUMENTATION,
                ),
                table(
                    "NodesToSubcells",
                    flatten(nodes_to_subcells),
                    """
  Returns the operator that averages the nodal polynomial over the subcells.
""",
                ),
                table(
                    "SubcellsToNodes",
                    flatten(subcells_to_nodes),
                    """
  Returns the operator that projects the subcell averages onto the nodes and keeps the cell mean.
""",
                ),
                table(
                    "NodesToLobatto",
                    flatten(nodes_to_lobatto),
                    """
  Returns the operator that evaluates the nodal polynomial at the same number of Gauss-Lobatto nodes.
""",
                ),
            ],
        }
