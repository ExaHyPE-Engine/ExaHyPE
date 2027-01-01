# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import itertools
import sys

from exahype2.dg.basis import GaussLegendreBasis
from exahype2.dg.basis import GaussLobattoBasis
from exahype2.dg.operator_tables import tensor_product

WEIGHTS = [
    0.11846344252809454,
    0.23931433524968324,
    0.28444444444444444,
    0.23931433524968324,
    0.11846344252809454,
]


def count_order_dependent_products():
    nodes_per_axis = len(WEIGHTS)
    products = tensor_product(WEIGHTS, 3)
    number_of_failures = 0
    for indices in itertools.product(range(nodes_per_axis), repeat=3):
        index = (indices[0] * nodes_per_axis + indices[1]) * nodes_per_axis + indices[2]
        for permutation in itertools.permutations(indices):
            permuted = (
                permutation[0] * nodes_per_axis + permutation[1]
            ) * nodes_per_axis + permutation[2]
            if products[permuted] != products[index]:
                number_of_failures += 1
        expected = WEIGHTS[indices[0]] * WEIGHTS[indices[1]] * WEIGHTS[indices[2]]
        if abs(products[index] - expected) > 1.0e-15 * abs(expected):
            number_of_failures += 1
    return number_of_failures


def count_asymmetric_points():
    number_of_failures = 0
    for basis_type in (GaussLegendreBasis, GaussLobattoBasis):
        for number_of_points in range(2, 9):
            basis = basis_type(number_of_points)
            points = basis.rounded_quadrature_points
            last = len(points) - 1
            for node, point in enumerate(points):
                if point - 0.5 != -(points[last - node] - 0.5):
                    number_of_failures += 1
                if abs(point - float(basis.quadrature_points[node])) > 2.0e-16:
                    number_of_failures += 1
    return number_of_failures


def accepts_single_lobatto_point():
    try:
        GaussLobattoBasis(1)
    except ValueError:
        return False
    return True


def main():
    number_of_products = count_order_dependent_products()
    if number_of_products:
        print(
            f"Detected {number_of_products} tensor products that depend on the order of the axes or miss their weights"
        )
    number_of_points = count_asymmetric_points()
    if number_of_points:
        print(
            f"Detected {number_of_points} rounded quadrature points that mirror inexactly or miss their exact point"
        )
    single_point = accepts_single_lobatto_point()
    if single_point:
        print("Detected a Gauss-Lobatto quadrature that accepts a single point")
    if number_of_products or number_of_points or single_point:
        sys.exit(1)
    print(
        "Checked that every tensor product returns the same bits for every order of the axes"
    )
    print("Checked that every rounded quadrature point mirrors exactly at one half")
    print("Checked that the Gauss-Lobatto quadrature rejects a single point")


if __name__ == "__main__":
    main()
