# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
"""Contains the nodal Lagrange bases on the Gauss-Legendre and the Gauss-Lobatto points."""

from abc import abstractmethod

import mpmath as mp

from sympy.integrals.quadrature import gauss_legendre
from sympy.integrals.quadrature import gauss_lobatto

PREC_DIGITS = 256
mp.mp.dps = PREC_DIGITS
mp.mp.pretty = False


class LagrangeBasis:
    """Represents the polynomials of one order along one axis of a DG cell."""

    def __init__(self, polynomial_order):
        self._polynomial_order = polynomial_order

    @property
    def order(self):
        return self._polynomial_order

    @property
    def nodes_per_axis(self):
        return self._polynomial_order + 1

    @abstractmethod
    def init_dictionary_with_default_parameters(self, dictionary):
        assert False, "Expected a DG basis with default parameters"


class LagrangeBasisWithDiagonalMassMatrix(LagrangeBasis):
    """Takes the quadrature weights as the mass matrix, which is exact for Gauss-Legendre nodes and
    lumped for Gauss-Lobatto nodes."""

    def __init__(self, polynomial_order):
        super().__init__(polynomial_order)
        self._cached_basis_entries = {}

    def __str__(self):
        d = {}
        self.init_dictionary_with_default_parameters(d)
        return f"<{self.__class__.__module__}.{self.__class__.__name__} object>: {d}"

    __repr__ = __str__

    QUADRATURE_POINTS_DOCUMENTATION = r"""
  Returns the nodal coordinates over the unit interval.
"""

    QUADRATURE_WEIGHTS_DOCUMENTATION = r"""
  Returns the integral of each Lagrange polynomial over the unit interval.
"""

    MASS_MATRIX_DOCUMENTATION = r"""
  Returns the quadrature weights as the diagonal of the reference mass matrix, which is exact for
  Gauss-Legendre nodes and lumped for Gauss-Lobatto nodes.
"""

    STIFFNESS_OPERATOR_DOCUMENTATION = r"""
  Returns @f$ K_{ij} = w_j \, \partial_x \phi_i(x_j) @f$ over the unit interval, so the product with
  the nodal values of f gives @f$ \int_0^1 \partial_x \phi_i \, f \, dx @f$.
"""

    BASIS_FUNCTION_VALUES_LEFT_DOCUMENTATION = r"""
  Returns the value of each Lagrange polynomial at x=0 and, in reverse order, at x=1, because the
  nodes mirror at the centre of the unit interval.
"""

    INVERSE_PICARD_OPERATOR_DOCUMENTATION = r"""
  Returns the inverse of @f$ \phi_i(1) \phi_j(1) - K_{ij} @f$, the temporal operator of the
  ADER-DG predictor, in row-major order.
"""

    DERIVATIVE_OPERATOR_DOCUMENTATION = r"""
  Returns the operator that maps nodal polynomial values to their derivatives on the unit interval.
"""

    def __compute_mass_matrix_diagonal(self):
        return list(self.quadrature_weights)

    def __average_with_negated_mirror_entries(self, operator):
        """Averages every entry with its negated mirror entry, because rounding would otherwise break
        the antisymmetry of a derivative operator."""
        nodes_per_axis = self.nodes_per_axis
        quadrature_points = self.quadrature_points
        for node in range(nodes_per_axis):
            assert mp.almosteq(
                quadrature_points[node] + quadrature_points[nodes_per_axis - 1 - node],
                1,
            ), "Expected nodes that mirror at the centre of the unit interval"
        last = nodes_per_axis - 1
        return [
            [
                (operator[row][column] - operator[last - row][last - column]) / 2
                for column in range(nodes_per_axis)
            ]
            for row in range(nodes_per_axis)
        ]

    def __compute_stiffness_operator(self):
        nodes_per_axis = self.nodes_per_axis
        quadrature_points = self.quadrature_points
        quadrature_weights = self.quadrature_weights
        stiffness_operator = [
            [
                quadrature_weights[column]
                * self.derivative(quadrature_points[column], row)
                for column in range(nodes_per_axis)
            ]
            for row in range(nodes_per_axis)
        ]
        return self.__average_with_negated_mirror_entries(stiffness_operator)

    def __compute_derivative_operator(self):
        derivative_operator = [
            [self.derivative(point, column) for column in range(self.nodes_per_axis)]
            for point in self.quadrature_points
        ]
        return self.__average_with_negated_mirror_entries(derivative_operator)

    def __compute_basis_function_values_left(self):
        return [self.value(0.0, node) for node in range(self.nodes_per_axis)]

    def __compute_basis_function_values_right(self):
        return [self.value(1.0, node) for node in range(self.nodes_per_axis)]

    def __compute_inverse_picard_operator(self):
        nodes_per_axis = self.nodes_per_axis
        values_right = self.basis_function_values_right
        stiffness = self.stiffness_operator
        picard_operator = mp.matrix(nodes_per_axis, nodes_per_axis)
        for row in range(nodes_per_axis):
            for column in range(nodes_per_axis):
                picard_operator[row, column] = (
                    values_right[row] * values_right[column] - stiffness[row][column]
                )
        return mp.inverse(picard_operator).tolist()

    def _get_cached_basis_entry(self, key, compute):
        if key not in self._cached_basis_entries:
            self._cached_basis_entries[key] = compute()
        return self._cached_basis_entries[key]

    @property
    def mass_matrix_diagonal(self):
        return self._get_cached_basis_entry(
            "mass_matrix_diagonal", self.__compute_mass_matrix_diagonal
        )

    @property
    def stiffness_operator(self):
        return self._get_cached_basis_entry(
            "stiffness_operator", self.__compute_stiffness_operator
        )

    @property
    def basis_function_values_left(self):
        return self._get_cached_basis_entry(
            "basis_function_values_left", self.__compute_basis_function_values_left
        )

    @property
    def derivative_operator(self):
        return self._get_cached_basis_entry(
            "derivative_operator", self.__compute_derivative_operator
        )

    @property
    def basis_function_values_right(self):
        return self._get_cached_basis_entry(
            "basis_function_values_right", self.__compute_basis_function_values_right
        )

    @property
    def inverse_picard_operator(self):
        return self._get_cached_basis_entry(
            "inverse_picard_operator", self.__compute_inverse_picard_operator
        )

    def init_dictionary_with_default_parameters(self, dictionary):
        dictionary["ORDER"] = self.order

    @property
    def rounded_quadrature_points(self):
        """Returns the quadrature points as doubles that mirror exactly at one half, because rounding
        each point on its own would break the bitwise symmetry."""
        points = [float(point) for point in self.quadrature_points]
        last = len(points) - 1
        for node in range(len(points) // 2):
            points[node] = 1.0 - points[last - node]
        if len(points) % 2 == 1:
            points[len(points) // 2] = 0.5
        return points

    @property
    @abstractmethod
    def quadrature_points(self):
        assert False, "Expected a DG basis with quadrature points"

    @property
    @abstractmethod
    def quadrature_weights(self):
        assert False, "Expected a DG basis with quadrature weights"

    def value(self, x, node):
        quadrature_points = self.quadrature_points
        numerator = 1.0
        for i in range(0, self.nodes_per_axis):
            if i != node:
                numerator *= x - quadrature_points[i]

        denominator = 1.0
        for i in range(0, self.nodes_per_axis):
            if i != node:
                denominator *= quadrature_points[node] - quadrature_points[i]

        return numerator / denominator

    def derivative(self, x, node):
        quadrature_points = self.quadrature_points
        result = 0.0
        for j in range(0, self.nodes_per_axis):
            if j != node:
                numerator = 1.0
                denominator = 1.0 / (quadrature_points[node] - quadrature_points[j])
                for m in range(0, self.nodes_per_axis):
                    if m != node and m != j:
                        numerator *= x - quadrature_points[m]
                        denominator *= 1.0 / (
                            quadrature_points[node] - quadrature_points[m]
                        )
                result += numerator * denominator
        return result


class MultiprecisionLagrangeBasis(LagrangeBasisWithDiagonalMassMatrix):
    def __init__(self, number_of_points):
        super().__init__(number_of_points - 1)
        (
            self.__quadrature_points,
            self.__quadrature_weights,
        ) = self._compute_quadrature_points_and_weights(number_of_points)

    @abstractmethod
    def _compute_quadrature_points_and_weights(self, number_of_points):
        assert False, "Expected a DG basis with a quadrature rule"

    def _transform_and_sort_points_and_weights(
        self, quadrature_points, quadrature_weights
    ):
        """Maps the points and the weights to the unit interval, because the quadrature rules cover the
        interval from -1 to 1."""
        points_and_weights = []
        for point, weight in zip(quadrature_points, quadrature_weights):
            transformed_point = (mp.mpf(point) + mp.mpf(1.0)) / mp.mpf(2.0)
            transformed_weight = mp.mpf(weight) / mp.mpf(2.0)
            points_and_weights.append((transformed_point, transformed_weight))

        sorted_points_and_weights = sorted(points_and_weights)
        sorted_points, sorted_weights = zip(*sorted_points_and_weights)
        return list(sorted_points), list(sorted_weights)

    @property
    def quadrature_points(self):
        return self.__quadrature_points

    @property
    def quadrature_weights(self):
        return self.__quadrature_weights


class GaussLegendreBasis(MultiprecisionLagrangeBasis):
    """Places the nodes on the Gauss-Legendre points, which all lie inside the cell."""

    def _compute_quadrature_points_and_weights(self, number_of_points):
        quadrature_points, quadrature_weights = gauss_legendre(
            number_of_points, PREC_DIGITS
        )
        return self._transform_and_sort_points_and_weights(
            quadrature_points, quadrature_weights
        )

    def __str__(self):
        return "GaussLegendreBasis"


class GaussLobattoBasis(MultiprecisionLagrangeBasis):
    """Places the nodes on the Gauss-Lobatto points, which include the faces of the cell."""

    def _compute_quadrature_points_and_weights(self, number_of_points):
        if number_of_points < 2:
            raise ValueError(
                "Terminated because the Gauss-Lobatto quadrature needs at least 2 points per axis "
                f"(got {number_of_points}). Set the order to 1 or higher"
            )
        quadrature_points, quadrature_weights = gauss_lobatto(
            number_of_points, PREC_DIGITS
        )
        return self._transform_and_sort_points_and_weights(
            quadrature_points, quadrature_weights
        )

    def __str__(self):
        return "GaussLobattoBasis"
