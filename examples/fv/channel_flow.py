# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
from pde import flux
from pde import max_eigenvalue

import exahype2


def parse_arguments():
    parser = exahype2.ArgumentParser()
    parser.add_argument("-et", "--end-time", type=float, default=2.0)
    parser.add_argument("-dofs", "--degrees-of-freedom", type=int, default=16)
    parser.add_argument("-l", "--grid-levels", type=int, default=6)
    args = parser.parse_args()
    return args


args = parse_arguments()

initial_conditions = """
  Q[Shortcuts::rho]      = 1.0;
  Q[Shortcuts::rhoU + 0] = 0.0;
  Q[Shortcuts::rhoU + 1] = 0.0;
#if DIMENSIONS == 3
  Q[Shortcuts::rhoU + 2] = 0.0;
#endif
  Q[Shortcuts::rhoE] = 1.0 / (GAMMA - 1.0) + 0.5 * (Q[Shortcuts::rhoU + 0] * Q[Shortcuts::rhoU + 0] + Q[Shortcuts::rhoU + 1] * Q[Shortcuts::rhoU + 1]) / Q[Shortcuts::rho];
"""

boundary_conditions = """
  for (int i = 0; i < NumberOfUnknowns + NumberOfAuxiliaryVariables; i++) {
    Qoutside[i] = Qinside[i];
  }

  if (normal == 0 and tarch::la::smallerEquals(x[0], parameters.maxAdmissibleCellSize)) {
    const auto kineticEnergyOf = [](const double* const NOALIAS Q) {
      double momentumSquared = 0.0;
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        momentumSquared += Q[Shortcuts::rhoU + axis] * Q[Shortcuts::rhoU + axis];
      }
      return 0.5 * momentumSquared / Q[Shortcuts::rho];
    };
    const double internalEnergyInside = Qinside[Shortcuts::rhoE] - kineticEnergyOf(Qinside);
    Qoutside[Shortcuts::rhoU + 0]     = 1.0;
    // Adapts the energy to the prescribed momentum, because the pressure at the inlet would otherwise change.
    Qoutside[Shortcuts::rhoE]         = internalEnergyInside + kineticEnergyOf(Qoutside);
  }
"""

project = exahype2.Project(
    namespace=["examples", "exahype2", "fv"],
    project_name="ChannelFlow",
    dimensions=2,
    size=[1.0, 1.0, 1.0],
    offset=[0.0, 0.0, 0.0],
    periodic_bc=[False, False, False],
    min_end_time=args.end_time,
    max_end_time=args.end_time,
    min_grid_levels=args.grid_levels,
    max_grid_levels=args.grid_levels,
)

fv_solver = exahype2.fv.Solver(
    name="FVSolver",
    volumes_per_axis=args.degrees_of_freedom,
    unknowns={"rho": 1, "rhoU": project.dimensions, "rhoE": 1},
    auxiliary_variables=0,
    time_stepping=exahype2.TimeStepping.Adaptive(0.5),
    scheme=exahype2.fv.MUSCLHancock(limiter=exahype2.fv.Limiter.minmod),
)

fv_solver.set_pde_terms(
    initial_condition=initial_conditions,
    boundary_conditions=boundary_conditions,
    max_eigenvalue=max_eigenvalue,
    flux=flux,
)

project.add_solver(fv_solver)

project.output.makefile.add_compile_definition("GAMMA=1.4")
project.generate_and_build()
