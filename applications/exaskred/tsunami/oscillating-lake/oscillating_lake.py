# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import exahype2


def parse_arguments():
    parser = exahype2.ArgumentParser()
    parser.add_argument("-et", "--end-time", type=float, default=10.0)
    parser.add_argument("-dofs", "--degrees-of-freedom", type=int, default=8)
    parser.add_argument("-l", "--grid-levels", type=int, default=None)
    parser.add_argument("-lmin", "--min-grid-levels", type=int, default=5)
    parser.add_argument("-lmax", "--max-grid-levels", type=int, default=5)
    args = parser.parse_args()
    if args.grid_levels is not None:
        args.min_grid_levels = args.grid_levels
        args.max_grid_levels = args.grid_levels
    return args


args = parse_arguments()
dg_order = args.degrees_of_freedom - 1

project = exahype2.Project(
    namespace=["applications", "exahype2", "exaskred"],
    project_name="OscillatingLake",
    dimensions=2,
    offset=[-2.0, -2.0],
    size=[4.0, 4.0],
    periodic_bc=[False, False],
    executable="ExaSkred-Tsunami",
    min_end_time=args.end_time,
    max_end_time=args.end_time,
    min_grid_levels=args.min_grid_levels,
    max_grid_levels=args.max_grid_levels,
)
if project.dimensions != 2:
    raise ValueError(
        f"Terminated because the oscillating lake cannot run in {project.dimensions}D. Pass --dimensions 2"
    )

aderdg_solver = exahype2.dg.ader.Solver(
    name="ADERDGSolver",
    order=dg_order,
    unknowns={"h": 1, "hu": project.dimensions, "b": 1},
    auxiliary_variables=0,
    time_stepping=exahype2.TimeStepping.Adaptive(0.5),
    basis=exahype2.dg.GaussLobatto,
    linear=False,
)

aderdg_solver.set_pde_terms(
    initial_condition=True,
    boundary_conditions=True,
    refinement_criterion=True,
    flux=True,
    max_eigenvalue=True,
    ncp=True,
    riemann_solver=True,
)

aderdg_solver.set_pde_terms(
    subcell_riemann_solver=True,
    physical_admissibility=True,
)
aderdg_solver.add_subcell_limiter(exahype2.fv.Godunov())

aderdg_solver.set_pde_terms(analytical_solution=True)
aderdg_solver.measure_error(every=args.end_time / 100.0)

project.add_solver(aderdg_solver)

project.add_constant("Gravity", 9.81)
project.add_constant("MinWaterHeight", 1e-5)
project.add_constant("LakeRadius", 1.0)
project.add_constant("ReferenceDepth", 0.1)
project.add_constant("OrbitDisplacement", 0.5)

project.output.makefile.add_include_directory("../../../..")
project.output.makefile.add_h_file("ADERDGSolver.cpph")
project.generate_and_build()
