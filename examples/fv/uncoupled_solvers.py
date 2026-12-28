# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import exahype2


def parse_arguments():
    parser = exahype2.ArgumentParser()
    parser.add_argument("-et", "--end-time", type=float, default=0.1)
    parser.add_argument("-l", "--grid-levels", type=int, default=3)
    args = parser.parse_args()
    return args


args = parse_arguments()

initial_condition = "Q[0] = std::sin(2.0 * tarch::la::PI * x[0]);"
analytical_solution = "solution[0] = std::sin(2.0 * tarch::la::PI * (x[0] - t));"

project = exahype2.Project(
    namespace=["examples", "exahype2", "fv"],
    project_name="UncoupledSolvers",
    dimensions=2,
    size=[1.0, 1.0, 1.0],
    offset=[0.0, 0.0, 0.0],
    periodic_bc=[True, True, True],
    min_end_time=args.end_time,
    max_end_time=args.end_time,
    min_grid_levels=args.grid_levels,
    max_grid_levels=args.grid_levels,
)

# Uses two patch sizes, because solvers with equal time steps reach the end time together.
for name, patch_size in (("Coarse", 4), ("Fine", 8)):
    solver = exahype2.fv.Solver(
        name=name,
        patch_size=patch_size,
        unknowns={"q": 1},
        auxiliary_variables=0,
        time_stepping=exahype2.TimeStepping.Adaptive(0.5),
    )
    solver.set_pde_terms(
        initial_condition=initial_condition,
        flux="F[0] = Q[0];",
        max_eigenvalue="return 1.0;",
        analytical_solution=analytical_solution,
    )
    solver.measure_error(file=name + "Error")
    project.add_solver(solver)

project.generate_and_build()
