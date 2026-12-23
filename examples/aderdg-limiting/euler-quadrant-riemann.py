# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause
import euler

import exahype

arguments = euler.standard_arguments(end_time=2.0)
order = arguments.degrees_of_freedom - 1
gamma = 1.4

project = exahype.Project(
    namespace=["examples", "aderdg"],
    project_name="EulerQuadrantRiemann",
    dimensions=2,
    size=[2.0, 2.0, 2.0],
    offset=[-1.0, -1.0, -1.0],
    periodic_bc=[False, False, True],
    min_end_time=arguments.end_time,
    max_end_time=arguments.end_time,
    min_grid_levels=arguments.min_grid_levels,
    max_grid_levels=arguments.max_grid_levels,
)
dimensions = project.dimensions
unknowns = euler.conserved_unknowns(dimensions)

initial_conditions = f"""
  constexpr double ShockPosition = -0.111;
  constexpr double Gamma = {gamma};
  const bool lowState =
    x[0] < ShockPosition and x[1] < ShockPosition;
  const double pressure = lowState ? 0.1 : 1.0;

  Q[Shortcuts::rho] = lowState ? 0.125 : 1.0;
  for (int dimension = 0; dimension < DIMENSIONS; ++dimension) {{
    Q[Shortcuts::j + dimension] = 0.0;
  }}
  Q[Shortcuts::rhoE] = pressure / (Gamma - 1.0);
"""

boundary_conditions = f"""
  constexpr double ShockPosition = -0.111;
  constexpr double Gamma = {gamma};
  const bool lowState =
    x[0] < ShockPosition and x[1] < ShockPosition;
  const double pressure = lowState ? 0.1 : 1.0;

  Qoutside[Shortcuts::rho] = lowState ? 0.125 : 1.0;
  for (int dimension = 0; dimension < DIMENSIONS; ++dimension) {{
    Qoutside[Shortcuts::j + dimension] = 0.0;
  }}
  Qoutside[Shortcuts::rhoE] = pressure / (Gamma - 1.0);
"""

refinement_criterion = """
  constexpr double ShockPosition = -0.111;
  constexpr double RefinedHalfWidth = 0.5;
  const bool nearVerticalInterface =
    x[0] + 0.5 * h[0] >= ShockPosition - RefinedHalfWidth
    and x[0] - 0.5 * h[0] <= ShockPosition + RefinedHalfWidth;
  const bool nearHorizontalInterface =
    x[1] + 0.5 * h[1] >= ShockPosition - RefinedHalfWidth
    and x[1] - 0.5 * h[1] <= ShockPosition + RefinedHalfWidth;
  return nearVerticalInterface and nearHorizontalInterface
    ? ::exahype::RefinementCommand::Refine
    : ::exahype::RefinementCommand::Keep;
"""

solver = exahype.dg.ader.Solver(
    name="ADERDGSolver",
    order=order,
    unknowns=unknowns,
    auxiliary_variables=0,
    time_stepping=exahype.TimeStepping.Adaptive(0.5),
)
solver.set_pde_terms(
    flux=euler.flux(gamma),
    max_eigenvalue=euler.max_eigenvalue(gamma),
    initial_condition=initial_conditions,
    boundary_conditions=boundary_conditions,
    refinement_criterion=refinement_criterion,
)

euler.add_limiter(
    solver,
    arguments.limiter_solver,
    arguments.limiter_mode,
    dimensions,
    euler.physical_admissibility(gamma),
    euler.dmp_observables(gamma),
    differences_scaling=1.0e-3,
)

project.add_solver(solver)
project.generate_and_build()
