# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
"""Contains the ADER-DG solver with its point sources, face plots and coupling to a second solver."""

import exahype2.pde_terms
import exahype2.solver

from exahype2.dg.basis import GaussLegendreBasis
from exahype2.dg.basis import GaussLobattoBasis
from exahype2.dg.limiting.subcell_limiting import SubcellLimiting
from exahype2.dg.tracing import render_tracer_update

from .generate_kernels import generate_kernels


def _pde_terms():
    return {
        "initial_condition": exahype2.pde_terms.initial_condition(),
        "boundary_conditions": exahype2.pde_terms.boundary_conditions("compute"),
        "refinement_criterion": exahype2.pde_terms.refinement_criterion(
            "[PointsPerCell * ({N} + {A})]"
        ),
        "max_eigenvalue": exahype2.pde_terms.max_eigenvalue(),
        "flux": exahype2.pde_terms.flux(),
        "diffusive_flux": exahype2.pde_terms.diffusive_flux(),
        "ncp": exahype2.pde_terms.ncp(),
        "source": exahype2.pde_terms.source(),
        "diffusive_source": exahype2.pde_terms.diffusive_source(),
        "material_parameters": exahype2.pde_terms.material_parameters(),
        "point_source": exahype2.pde_terms.point_source(),
        "point_source_locations": exahype2.pde_terms.point_source_locations(),
        "riemann_solver": exahype2.pde_terms.riemann_solver(points="NodesPerFace"),
        "subcell_riemann_solver": exahype2.pde_terms.subcell_riemann_solver(),
        "physical_admissibility": exahype2.pde_terms.physical_admissibility(),
        "dmp_observables": exahype2.pde_terms.dmp_observables(),
        "dmp_relaxation_parameter": exahype2.pde_terms.dmp_relaxation_parameter(),
        "analytical_solution": exahype2.pde_terms.analytical_solution(),
        "particle_analytical_solution": exahype2.pde_terms.particle_analytical_solution(),
    }


class Solver(exahype2.solver.Solver, SubcellLimiting):
    """Generates an ADER-DG solver of a given polynomial order."""

    SOLVER_FAMILY = "ader"
    SOLVER_FAMILY_INCLUDE = "exahype2/dg/ader/Solver.h"
    SOLVER_FAMILY_CONCEPT = "::exahype2::dg::ader::SolverConcept"
    SOLVER_FAMILY_CONCEPT_PRECISIONS = ("STORAGE_PRECISION", "COMPUTE_PRECISION")
    PDE_TERMS = _pde_terms()

    def __init__(
        self,
        name,
        order,
        unknowns,
        auxiliary_variables,
        time_stepping,
        basis=GaussLegendreBasis,
        linear=False,
        precision="double",
        point_sources=0,
        initialise_patches=False,
    ):
        super().__init__(name, unknowns, auxiliary_variables, time_stepping, precision)
        if basis not in (GaussLegendreBasis, GaussLobattoBasis):
            raise ValueError(
                f"Terminated because the basis of the ADER-DG solver is {basis!r}. "
                "Choose the Gauss-Legendre or the Gauss-Lobatto basis"
            )
        if isinstance(order, bool) or not isinstance(order, int) or order < 0:
            raise ValueError(
                f"Terminated because the order of the ADER-DG solver is {order!r}. Pass a non-negative integer"
            )
        if (
            not isinstance(point_sources, int)
            or isinstance(point_sources, bool)
            or point_sources < 0
        ):
            raise ValueError(
                f"Terminated because the number of point sources of the ADER-DG solver is {point_sources!r}. "
                "Pass a non-negative integer"
            )
        self._order = order
        self._basis = basis(order + 1)
        self._is_linear = linear
        self._number_of_point_sources = point_sources
        self._initialise_patches = bool(initialise_patches)
        self._owns_cell_predicate = ""
        self._plots_face_predicate = ""

    @property
    def order(self):
        return self._order

    @property
    def basis(self):
        return self._basis

    def statistics_metadata(self):
        result = super().statistics_metadata() + [("Order", self._order)]
        if self.subcell_limiter_is_enabled:
            result.append(("Limiter", repr(self._subcell_limiter_scheme)))
        return result

    def restrict_to_cells(self, predicate):
        """Restricts the solver to the cells that a C++ condition on the cell centre and the cell width
        selects.
        """
        if not isinstance(predicate, str) or not predicate.strip():
            raise ValueError(
                f"Terminated because the condition that restricts the solver {self._name} to cells is {predicate!r}. "
                "Pass a C++ expression on the cell centre and the cell width"
            )
        self._owns_cell_predicate = predicate.strip()
        return self

    @property
    def owns_cells(self):
        return bool(self._owns_cell_predicate)

    def plot_faces(self, predicate):
        """Writes the two traces of every face that a C++ condition selects into separate snapshots."""
        if not isinstance(predicate, str) or not predicate.strip():
            raise ValueError(
                f"Terminated because the condition that selects the plotted faces of the solver {self._name} is "
                f"{predicate!r}. Pass a C++ expression on the face centre, the cell width and the normal"
            )
        self._plots_face_predicate = predicate.strip()
        return self

    def coupling_matrix_from(self, other):
        """Returns the Lagrange interpolation matrix from the face nodes of another solver onto the
        face nodes of this solver.
        """
        return [
            repr(float(other.basis.value1D(point, node)))
            for node in range(other.basis.dofs_per_axis)
            for point in self.basis.quadrature_points
        ]

    def _validate(self):
        super()._validate()
        self._validate_subcell_limiter()
        if not self._is_linear and (
            self.pde_terms.is_set("material_parameters")
            or self.pde_terms.is_set("point_source")
        ):
            raise ValueError(
                f"Terminated because the nonlinear ADER-DG solver {self._name} has material parameters or point "
                "sources. Use these PDE terms with the linear ADER-DG kernels"
            )
        if self._is_linear and (
            self.pde_terms.is_set("diffusive_flux")
            or self.pde_terms.is_set("diffusive_source")
        ):
            raise ValueError(
                f"Terminated because the linear ADER-DG solver {self._name} has a diffusive flux or a diffusive "
                "source. Remove these PDE terms"
            )
        if self.pde_terms.is_set("flux") and self.pde_terms.is_set("diffusive_flux"):
            raise ValueError(
                f"Terminated because the solver {self._name} has a flux and a diffusive flux. "
                "Pass either a flux or a diffusive flux"
            )
        point_source_pde_terms = [
            self.pde_terms.is_set("point_source"),
            self.pde_terms.is_set("point_source_locations"),
        ]
        if self._number_of_point_sources > 0 and not all(point_source_pde_terms):
            raise ValueError(
                f"Terminated because the solver {self._name} has {self._number_of_point_sources} point sources "
                "and needs the point source and its locations as PDE terms. Pass both PDE terms"
            )
        if self._number_of_point_sources == 0 and any(point_source_pde_terms):
            raise ValueError(
                f"Terminated because the solver {self._name} has point source terms and 0 point sources. "
                "Set a positive number of point sources or remove the point source terms"
            )
        if not self.pde_terms.is_set("riemann_solver") and not self.pde_terms.is_set(
            "max_eigenvalue"
        ):
            raise ValueError(
                f"Terminated because the solver {self._name} needs the largest eigenvalue or a Riemann solver as a "
                "PDE term. Pass one of these PDE terms"
            )
        limiter_terms = [
            "subcell_riemann_solver",
            "physical_admissibility",
            "dmp_observables",
            "dmp_relaxation_parameter",
        ]
        limiter_terms = [term for term in limiter_terms if self.pde_terms.is_set(term)]
        if not self.subcell_limiter_is_enabled and limiter_terms:
            raise ValueError(
                f"Terminated because the solver {self._name} has the PDE terms {', '.join(limiter_terms)} of a "
                "subcell limiter. Add a subcell limiter to the solver or remove these PDE terms"
            )

    def _table_class(self, table):
        """Returns the fully qualified name of a generated table class of this solver."""
        return "::" + "::".join(self._namespace + [self._name + table])

    def _solver_family_includes(self):
        includes = [
            self._name + "DGMatrices.h",
            self._name + "Quadrature.h",
        ] + self._subcell_limiter_includes()
        if self._tracers:
            includes.append("exahype2/dg/Tracing.h")
        return includes

    def _render_tracer_update(self, tracer, d):
        return render_tracer_update(tracer, self._table_class("Quadrature"))

    def _solver_family_class(self):
        return f"::exahype2::dg::ader::Solver<{self._solver_type()}, {self.precision.storage}, {self.precision.compute}, {self._subcell_limiter_cpp_type()}>"

    def _solver_family_constants(self):
        return [
            f"static constexpr int  DGOrder                    = {self._order};",
            f"static constexpr int  NumberOfUnknowns           = {self.state.unknowns};",
            f"static constexpr int  NumberOfAuxiliaryVariables = {self.state.auxiliary_variables};",
            f"static constexpr bool IsLinear                   = {'true' if self._is_linear else 'false'};",
            f"static constexpr int  NumberOfPointSources       = {self._number_of_point_sources};",
            "static constexpr ::exahype2::TimeStepping::Rule TimeSteppingRule = "
            f"::exahype2::TimeStepping::Rule::{self.time_stepping.rule};",
        ] + self._subcell_limiter_constants()

    def _table_precisions(self):
        """Returns the solver precisions plus double for the mesh transfer operators."""
        result = list(self.precision.types)
        if "double" not in result:
            result.append("double")
        return result

    def _generate_solver_family_files(self, output, dictionary):
        generate_kernels(solver=self, dictionary=dictionary, output=output)

    def _add_solver_family_entries(self, d):
        d["DG_ORDER"] = self._order
        d["INITIALISE_PATCHES"] = self._initialise_patches
        d["TABLE_PRECISIONS"] = self._table_precisions()
        d["LIMITER_ARGUMENTS"] = self._subcell_limiter_arguments()
        d["MAX_ADMISSIBLE_MESH_WIDTH"] = "parameters.maxAdmissiblePatchSize"

    def _hooks(self):
        def predicate_body(predicate):
            return "return " + predicate + ";" if predicate else ""

        return super()._hooks() + [
            (
                exahype2.pde_terms.cell_predicate(),
                predicate_body(self._owns_cell_predicate),
            ),
            (
                exahype2.pde_terms.face_predicate(),
                predicate_body(self._plots_face_predicate),
            ),
        ]
