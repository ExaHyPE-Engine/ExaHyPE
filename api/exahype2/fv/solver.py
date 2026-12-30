# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
"""Contains the finite-volume solver on patches of volumes."""

import exahype2.pde_terms
import exahype2.solver

from .scheme import Godunov
from .scheme import MUSCLHancock


def _pde_terms():
    return {
        "initial_condition": exahype2.pde_terms.initial_condition(),
        "boundary_conditions": exahype2.pde_terms.boundary_conditions("storage"),
        "refinement_criterion": exahype2.pde_terms.refinement_criterion(
            "[VolumesPerAxis^DIMENSIONS * ({N} + {A})]"
        ),
        "max_eigenvalue": exahype2.pde_terms.max_eigenvalue(),
        "flux": exahype2.pde_terms.flux(),
        "ncp": exahype2.pde_terms.ncp(),
        "source": exahype2.pde_terms.source(),
        "diffusive_source": exahype2.pde_terms.diffusive_source(),
        "riemann_solver": exahype2.pde_terms.riemann_solver(),
        "limited_difference": exahype2.pde_terms.limited_difference(),
        "reconstruction": exahype2.pde_terms.PDETerm(
            cpp="reconstruct",
            concept="HasReconstruction",
            parameters=(
                "const {P}* const NOALIAS QL // [{N} + {A}]",
                "const {P}* const NOALIAS Q // [{N} + {A}]",
                "const {P}* const NOALIAS QR // [{N} + {A}]",
                "const {P}* const NOALIAS limitedDifferences // [{N}]",
                "const tarch::la::Vector<DIMENSIONS, double>& x",
                "const tarch::la::Vector<DIMENSIONS, double>& h",
                "const int normal",
                "const int unknown",
                "{P}& reconstructedMinus",
                "{P}& reconstructedPlus",
            ),
            flag="USE_RECONSTRUCTION",
        ),
        "analytical_solution": exahype2.pde_terms.analytical_solution(),
        "particle_analytical_solution": exahype2.pde_terms.particle_analytical_solution(),
    }


class Solver(exahype2.solver.Solver):
    """Configures a finite-volume solver on patches of volumes."""

    SOLVER_FAMILY = "fv"
    SOLVER_FAMILY_INCLUDE = "exahype2/fv/Solver.h"
    SOLVER_FAMILY_CONCEPT = "::exahype2::fv::SolverConcept"
    SOLVER_FAMILY_CONCEPT_PRECISIONS = ("STORAGE_PRECISION",)
    PDE_TERMS = _pde_terms()

    def __init__(
        self,
        name,
        volumes_per_axis,
        unknowns,
        auxiliary_variables,
        time_stepping,
        scheme=None,
        precision="double",
    ):
        super().__init__(name, unknowns, auxiliary_variables, time_stepping, precision)
        self.scheme = Godunov() if scheme is None else scheme
        if not isinstance(self.scheme, (Godunov, MUSCLHancock)):
            raise TypeError(
                f"Terminated because the scheme of the finite-volume solver is {self.scheme!r}. "
                "Choose the Godunov or the MUSCL-Hancock scheme"
            )
        if (
            isinstance(volumes_per_axis, bool)
            or not isinstance(volumes_per_axis, int)
            or volumes_per_axis < 1
        ):
            raise ValueError(
                "Terminated because the number of volumes per axis of the finite-volume solver is "
                f"{volumes_per_axis!r}. Pass a positive integer"
            )
        self._volumes_per_axis = volumes_per_axis

    def statistics_metadata(self):
        return super().statistics_metadata() + [
            ("Volumes per Axis", self._volumes_per_axis)
        ]

    def _provides_max_eigenvalue(self):
        """Returns whether a PDE term or a Riemann solver provides the maximum eigenvalue."""
        return self.pde_terms.is_set("max_eigenvalue") or self.pde_terms.is_set(
            "riemann_solver"
        )

    def _validate(self):
        super()._validate()
        if not self.pde_terms.is_set("riemann_solver") and not self.pde_terms.is_set(
            "max_eigenvalue"
        ):
            raise ValueError(
                f"Terminated because the solver {self._name} needs the maximum eigenvalue or a Riemann solver as a "
                "PDE term. Pass one of these PDE terms"
            )
        if isinstance(self.scheme, MUSCLHancock) and self.pde_terms.is_set(
            "diffusive_source"
        ):
            raise ValueError(
                f"Terminated because the solver {self._name} combines the MUSCL-Hancock scheme with a diffusive "
                "source. Remove the diffusive source"
            )

    def _solver_family_includes(self):
        includes = list(self.scheme.subcell_scheme().includes)
        if self._tracers:
            includes.append("exahype2/fv/Tracing.h")
        return includes

    def _render_tracer_update(self, tracer, d):
        """Returns the C++ call that moves one tracer set through the patches of the solution."""
        fields = "".join(f", {field}" for field in tracer["FIELDS"])
        return (
            "::exahype2::fv::traceParticles<VolumesPerAxis, NumberOfData, {number_of_data}{fields}>(\n"
            "  cellConnectivity,\n"
            "  getSolution(),\n"
            "  timeStepSize,\n"
            "  _{name},\n"
            "  _{name}Forces,\n"
            "  DomainOffset,\n"
            "  DomainSize,\n"
            "  static_cast<int>(PeriodicBoundaries.to_ulong())\n"
            ");"
        ).format(
            number_of_data=tracer["NUMBER_OF_DATA"], fields=fields, name=tracer["NAME"]
        )

    def _solver_family_class(self):
        return f"::exahype2::fv::Solver<{self._solver_type()}, {self.precision.storage}, {self.precision.compute}>"

    def _solver_family_constants(self):
        scheme = self.scheme.subcell_scheme()
        return [
            f"static constexpr int VolumesPerAxis             = {self._volumes_per_axis};",
            f"static constexpr int NumberOfUnknowns           = {self.state.number_of_unknowns};",
            f"static constexpr int NumberOfAuxiliaryVariables = {self.state.number_of_auxiliary_variables};",
            "static constexpr int NumberOfData               = NumberOfUnknowns + NumberOfAuxiliaryVariables;",
            f"using Reconstruction  = {scheme.reconstruction};",
            f"using TimeIntegration = {scheme.time_stepping};",
            "static constexpr ::exahype2::TimeStepping::Rule TimeSteppingRule = "
            f"::exahype2::TimeStepping::Rule::{self.time_stepping.rule};",
        ]

    def _add_solver_family_entries(self, d):
        d["MAX_ADMISSIBLE_MESH_SIZE"] = (
            "parameters.maxAdmissibleCellSize / VolumesPerAxis"
        )
