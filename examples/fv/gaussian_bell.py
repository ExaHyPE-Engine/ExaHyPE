# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
from pde import flux
from pde import max_eigenvalue

import exahype2


def parse_arguments():
    parser = exahype2.ArgumentParser()
    parser.add_argument("-et", "--end-time", type=float, default=0.5)
    parser.add_argument("-dofs", "--degrees-of-freedom", type=int, default=16)
    parser.add_argument("-l", "--grid-levels", type=int, default=6)
    args = parser.parse_args()
    return args


args = parse_arguments()

initial_conditions = """
  Q[Shortcuts::rho] = 0.02 * (1.0 + std::exp(-0.5 * tarch::la::norm2(x) * tarch::la::norm2(x) / 0.01));

  Q[Shortcuts::rhoU + 0] = 1.0 * Q[Shortcuts::rho];
  Q[Shortcuts::rhoU + 1] = 1.0 * Q[Shortcuts::rho];
#if DIMENSIONS == 3
  Q[Shortcuts::rhoU + 2] = 1.0 * Q[Shortcuts::rho];
#endif

  const tarch::la::Vector<DIMENSIONS, double> momenta(1.0 * Q[Shortcuts::rho]);

  // Keeps the pressure constant, because a pressure gradient would deform the bell.
  Q[Shortcuts::rhoE] = PRESSURE / (GAMMA - 1.0) + 0.5 * (momenta * momenta) / Q[Shortcuts::rho];
"""

analytical_solution = """
  // Wraps the position into the periodic domain, because the bell leaves on one side and returns on the other.
#if DIMENSIONS == 2
  const tarch::la::Vector<DIMENSIONS, double> position = { (x[0] - t) + (int)(t + .5 - x[0]),
                                                           (x[1] - t) + (int)(t + .5 - x[1]) };
#else
  const tarch::la::Vector<DIMENSIONS, double> position = { (x[0] - t) + (int)(t + .5 - x[0]),
                                                           (x[1] - t) + (int)(t + .5 - x[1]),
                                                           (x[2] - t) + (int)(t + .5 - x[2]) };
#endif

  solution[Shortcuts::rho] = 0.02 * (1.0 + std::exp(-0.5 * tarch::la::norm2(position) * tarch::la::norm2(position) / 0.01));
  solution[Shortcuts::rhoU + 0] = 1.0 * solution[Shortcuts::rho];
  solution[Shortcuts::rhoU + 1] = 1.0 * solution[Shortcuts::rho];
#if DIMENSIONS == 3
  solution[Shortcuts::rhoU + 2] = 1.0 * solution[Shortcuts::rho];
#endif

  const tarch::la::Vector<DIMENSIONS, double> momenta(1.0 * solution[Shortcuts::rho]);

  // Keeps the pressure constant, because a pressure gradient would deform the bell.
  solution[Shortcuts::rhoE] = PRESSURE / (GAMMA - 1.0) + 0.5 * (momenta * momenta) / solution[Shortcuts::rho];
"""

project = exahype2.Project(
    namespace=["examples", "exahype2", "fv"],
    project_name="GaussianBell",
    dimensions=2,
    size=[1.0, 1.0, 1.0],
    offset=[-0.5, -0.5, -0.5],
    periodic_bc=[True, True, True],
    min_end_time=args.end_time,
    max_end_time=args.end_time,
    min_grid_levels=args.grid_levels,
    max_grid_levels=args.grid_levels,
)

fv_solver = exahype2.fv.Solver(
    name="MUSCLHancockSolver",
    volumes_per_axis=args.degrees_of_freedom,
    unknowns={"rho": 1, "rhoU": project.dimensions, "rhoE": 1},
    auxiliary_variables=0,
    time_stepping=exahype2.TimeStepping.Adaptive(0.5),
    scheme=exahype2.fv.MUSCLHancock(limiter=exahype2.fv.Limiter.minmod),
)

fv_solver.set_pde_terms(
    initial_condition=initial_conditions,
    flux=flux,
    max_eigenvalue=max_eigenvalue,
    analytical_solution=analytical_solution,
)

fv_solver.measure_error(file="Error", every=args.end_time / 100.0)

project.add_solver(fv_solver)

project.output.makefile.add_compile_definition("GAMMA=1.4")
project.output.makefile.add_compile_definition("PRESSURE=1.0")
project.generate_and_build()
