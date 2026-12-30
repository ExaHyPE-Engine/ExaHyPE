# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import types
import unittest

from exahype2.dg.tracing import render_tracer_update
from exahype2.particles.tracers import Tracers
from exahype2.state import State


def rendered_update(**options):
    solver = types.SimpleNamespace(state=State("Wave", {"p": 1, "v": 2}, 0))
    tracers = Tracers("Probe", 3)
    tracers.sample_face_traces(normal=0, position=0.5, **options)
    tracers.attach(solver, None, True, True)
    return render_tracer_update(tracers.dictionary(2), "Quadrature")


class FaceTracesTest(unittest.TestCase):
    def test_the_default_samples_the_mean_of_every_field(self):
        self.assertIn(
            "traceFaceValues<NodesPerAxis, NumberOfData, 3>(", rendered_update()
        )

    def test_the_selected_fields_become_differences(self):
        self.assertIn(
            "traceFaceValues<NodesPerAxis, NumberOfData, 3, 1, 2>(",
            rendered_update(difference_fields=["v"]),
        )

    def test_an_unknown_field_is_rejected(self):
        with self.assertRaisesRegex(ValueError, "'w' matches 0 variables"):
            rendered_update(difference_fields=["w"])


if __name__ == "__main__":
    unittest.main()
