# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import unittest

from exahype2.state import State


class StateTest(unittest.TestCase):
    def test_named_auxiliary_variables_start_behind_unnamed_unknowns(self):
        state = State("Solver", 5, {"rho": 1, "c": 2})
        self.assertEqual(state.names, ["rho", "c"])
        self.assertEqual(state._positions, [5, 6, 8])
        self.assertEqual(state.plot_description, {"SolverQ": 5, "rho": 1, "c": 2})

    def test_named_unknowns_start_at_zero(self):
        for auxiliary_variables, positions in (
            ({"rho": 1}, [0, 3, 9, 10]),
            (1, [0, 3, 9]),
        ):
            with self.subTest(auxiliary_variables=auxiliary_variables):
                state = State("Solver", {"v": 3, "sigma": 6}, auxiliary_variables)
                self.assertEqual(state._positions, positions)
                self.assertEqual(state.indices_of("sigma"), [3, 4, 5, 6, 7, 8])

    def test_unnamed_auxiliary_variables_are_plotted_behind_named_unknowns(self):
        state = State("Solver", {"v": 3}, 2)
        self.assertEqual(
            list(state.plot_description.items()), [("v", 3), ("SolverQ", 2)]
        )

    def test_invalid_and_used_names_are_rejected(self):
        for unknowns, auxiliary_variables, message in (
            ({"my var": 1}, 0, "not a valid C\\+\\+ name"),
            ({"1st": 1}, 0, "not a valid C\\+\\+ name"),
            ({"": 1}, 0, "not a valid C\\+\\+ name"),
            ({"rho": 1}, {"rho": 1}, "already uses the name 'rho'"),
            ({"Q": 1}, 0, "already uses the name 'Q'"),
            ({"SolverQ": 1}, 2, "already uses the name 'SolverQ'"),
        ):
            with self.subTest(unknowns=unknowns):
                with self.assertRaisesRegex(ValueError, message):
                    State("Solver", unknowns, auxiliary_variables)

    def test_unnamed_values_have_no_names(self):
        self.assertFalse(State("Solver", 5, 2).has_names)


if __name__ == "__main__":
    unittest.main()
