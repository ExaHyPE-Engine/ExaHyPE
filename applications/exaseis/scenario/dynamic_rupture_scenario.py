# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import os

from .scenario import Scenario


class DynamicRuptureScenario(Scenario):
    """Collects the parameters that every dynamic rupture scenario sets."""

    required_keys = ["f_wy", "f_wz"]

    # Adds these fault parameters to every node, because the initial condition writes a value for each of them.
    auxiliary_variables = {}

    dynamic_rupture_parameters = {
        "initialStresses": """
      sxx = 0;
      syy = 0;
      szz = 0;
      sxy = 0;
      sxz = 0;
      syz = 0;
    """,
        # Adds this shear stress to the initial traction, because some benchmarks start the rupture with it.
        "n_yz": "return 0;",
        "cohesion": "return 0;",
        "forced_rupture_time": "return 0;",
        "d_c": "return 0;",
        "mu_d": 0,
        "mu_s": 0,
        "t0_rupture": 0,
        "f_cy": 0,
        "f_cz": 0,
    }

    def generate_required_files(self):
        # Rejects a missing half-size of the cohesion box, because a size of zero would lock the whole fault.
        missing = ", ".join(
            f"'{key}'"
            for key in self.required_keys
            if key not in self.dynamic_rupture_parameters
        )
        if missing:
            raise KeyError(
                f"Terminated because the scenario {type(self).__name__} leaves {missing} undefined. "
                "Set them in the dynamic rupture parameters of the scenario"
            )

        folder = os.path.dirname(os.path.realpath(__file__))
        for file in ("DynamicRuptureParameters.h", "DynamicRuptureParameters.cpph"):
            self.generate_file_from_template(
                f"{folder}/specs/{file}.jinja2", file, self.dynamic_rupture_parameters
            )
