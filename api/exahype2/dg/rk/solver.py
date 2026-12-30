# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
"""Contains the Runge-Kutta DG solver with separate orders in space and time."""

import exahype2.pde_terms
import exahype2.solver

from exahype2.dg.basis import GaussLegendreBasis
from exahype2.dg.basis import GaussLobattoBasis
from exahype2.dg.tracing import render_tracer_update

from .generate_kernels import generate_kernels

MIN_RUNGE_KUTTA_ORDER = 1
MAX_RUNGE_KUTTA_ORDER = 4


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
        "material_parameters": exahype2.pde_terms.material_parameters(),
        "riemann_solver": exahype2.pde_terms.riemann_solver(points="NodesPerFace"),
        "analytical_solution": exahype2.pde_terms.analytical_solution(),
        "particle_analytical_solution": exahype2.pde_terms.particle_analytical_solution(),
    }


class Solver(exahype2.solver.Solver):
    """Generates a Runge-Kutta DG solver of a given polynomial order."""

    SOLVER_FAMILY = "rk"
    SOLVER_FAMILY_INCLUDE = "exahype2/dg/rk/Solver.h"
    SOLVER_FAMILY_CONCEPT = "::exahype2::dg::rk::SolverConcept"
    SOLVER_FAMILY_CONCEPT_PRECISIONS = ("STORAGE_PRECISION", "COMPUTE_PRECISION")
    PDE_TERMS = _pde_terms()

    def __init__(
        self,
        name,
        rk_order,
        dg_order,
        unknowns,
        auxiliary_variables,
        time_stepping,
        basis=GaussLegendreBasis,
        linear=False,
        precision="double",
    ):
        super().__init__(name, unknowns, auxiliary_variables, time_stepping, precision)
        if basis not in (GaussLegendreBasis, GaussLobattoBasis):
            raise ValueError(
                f"Terminated because the basis of the Runge-Kutta DG solver is {basis!r}. "
                "Choose the Gauss-Legendre or the Gauss-Lobatto basis"
            )
        if isinstance(dg_order, bool) or not isinstance(dg_order, int) or dg_order < 0:
            raise ValueError(
                f"Terminated because the order of the Runge-Kutta DG solver is {dg_order!r}. "
                "Pass a non-negative integer"
            )
        if (
            isinstance(rk_order, bool)
            or not isinstance(rk_order, int)
            or rk_order < MIN_RUNGE_KUTTA_ORDER
            or rk_order > MAX_RUNGE_KUTTA_ORDER
        ):
            raise ValueError(
                f"Terminated because the order of the Runge-Kutta time integration is {rk_order!r}. "
                f"Pass an integer from {MIN_RUNGE_KUTTA_ORDER} to {MAX_RUNGE_KUTTA_ORDER}"
            )
        self._rk_order = rk_order
        self._dg_order = dg_order
        self._basis = basis(dg_order + 1)
        self._is_linear = linear

    @property
    def basis(self):
        return self._basis

    def statistics_metadata(self):
        return super().statistics_metadata() + [
            ("DG-Order", self._dg_order),
            ("RK-Order", self._rk_order),
        ]

    @property
    def postprocess_updated_cell(self):
        return self._postprocess_updated_cell

    @postprocess_updated_cell.setter
    def postprocess_updated_cell(self, kernel):
        """Sets the C++ code that runs on every cell once the stages of a time step have combined into
        the new nodes.
        """
        self._postprocess_updated_cell = kernel

    def _validate(self):
        super()._validate()
        if self._is_linear and self.pde_terms.is_set("diffusive_flux"):
            raise ValueError(
                f"Terminated because the linear Runge-Kutta DG solver {self._name} has a diffusive flux. "
                "Remove this PDE term"
            )
        if not self._is_linear and self.pde_terms.is_set("material_parameters"):
            raise ValueError(
                f"Terminated because the nonlinear Runge-Kutta DG solver {self._name} has material parameters. "
                "Use this PDE term with the linear Runge-Kutta DG kernels"
            )
        if self.pde_terms.is_set("flux") and self.pde_terms.is_set("diffusive_flux"):
            raise ValueError(
                f"Terminated because the solver {self._name} has a flux and a diffusive flux. "
                "Pass either a flux or a diffusive flux"
            )
        if not self.pde_terms.is_set("riemann_solver") and not self.pde_terms.is_set(
            "max_eigenvalue"
        ):
            raise ValueError(
                f"Terminated because the solver {self._name} needs the maximum eigenvalue or a Riemann solver as a "
                "PDE term. Pass one of these PDE terms"
            )

    def _table_class(self, table):
        """Returns the fully qualified name of a generated table class of this solver."""
        return "::" + "::".join(self._namespace + [self._name + table])

    def _solver_family_includes(self):
        includes = [
            self._name + "DGMatrices.h",
            self._name + "Quadrature.h",
        ]
        if self._tracers:
            includes.append("exahype2/dg/Tracing.h")
        return includes

    def _render_tracer_update(self, tracer, d):
        return render_tracer_update(tracer, self._table_class("Quadrature"))

    def _solver_family_class(self):
        return f"::exahype2::dg::rk::Solver<{self._solver_type()}, {self.precision.storage}, {self.precision.compute}>"

    def _solver_family_constants(self):
        return [
            f"static constexpr int  DGOrder                    = {self._dg_order};",
            f"static constexpr int  RungeKuttaOrder            = {self._rk_order};",
            f"static constexpr int  NumberOfUnknowns           = {self.state.number_of_unknowns};",
            f"static constexpr int  NumberOfAuxiliaryVariables = {self.state.number_of_auxiliary_variables};",
            f"static constexpr bool IsLinear                   = {'true' if self._is_linear else 'false'};",
            "static constexpr ::exahype2::TimeStepping::Rule TimeSteppingRule = "
            f"::exahype2::TimeStepping::Rule::{self.time_stepping.rule};",
        ]

    def _table_precisions(self):
        """Returns the solver precisions plus double for the transfer operators between grid levels."""
        result = list(self.precision.types)
        if "double" not in result:
            result.append("double")
        return result

    def _generate_solver_family_files(self, output, dictionary):
        generate_kernels(solver=self, dictionary=dictionary, output=output)

    def _add_solver_family_entries(self, d):
        d["DG_ORDER"] = self._dg_order
        d["TABLE_PRECISIONS"] = self._table_precisions()
        d["MAX_ADMISSIBLE_MESH_SIZE"] = "parameters.maxAdmissibleCellSize"
