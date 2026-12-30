# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import os

from .point_source_scenario import PointSourceScenario


class Zugspitze(PointSourceScenario):
    """Sets up an area of 80 km by 80 km around the Zugspitze, whose topography scatters the waves
    (https://doi.org/10.1016/j.cma.2021.114386).
    """

    domain_offset = [4358.459, 0.0, 2661.23]
    domain_size = [80.85, 80.85, 80.85]

    end_time = 30.0

    source_location = (4424.756, 10.0, 2675.783)

    tracer_coordinates = [
        [4370.0, 0.0, 2675.0],
        [4395.0, 0.0, 2700.0],
        [4405.0, 0.0, 2670.0],
        [4405.0, 0.0, 2710.0],
        [4375.0, 0.0, 2708.0],
        [4424.756, 0.0, 2675.783],
        [4424.756, 11.320, 2675.783],
    ]

    def domain_perturbations(self):
        return """
  _curvi->applyPerturbation(
    1,
    [](const tarch::la::Vector<DIMENSIONS, double> x) {
      static const tarch::reader::NetCDFFieldSampler topographySampler(
        {
          {"perturbation", "zugspitze-25m-4345-100-2650-100.nc"}
        },
        {DomainSize[0], DomainSize[2]},
        {DomainOffset[0], DomainOffset[2]}
      );
      return -0.001 * topographySampler.samplePiecewiseConstant("perturbation", {x[0], x[2]});
    }
  );
"""

    def initial_conditions(self):
        return """
        Q[Shortcuts::rho] = 2.67;
        Q[Shortcuts::cp]  = 6.0;
        Q[Shortcuts::cs]  = 3.464;
"""

    def generate_required_files(self):
        target = "zugspitze-25m-4345-100-2650-100.nc"
        source = (
            f"{os.path.dirname(os.path.realpath(__file__))}/specs/zugspitze/{target}"
        )

        # Skipping this check would create a symbolic link to a file that does not exist.
        if not os.path.exists(source):
            raise FileNotFoundError(
                f"Terminated because the topography file '{source}' cannot be found. Download it with 'git lfs pull'"
            )

        try:
            os.symlink(source, target)
        except FileExistsError:
            # Keeps the link that an earlier run has created.
            pass
