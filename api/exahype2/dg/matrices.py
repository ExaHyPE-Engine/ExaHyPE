# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
"""Contains the matrices that convert between two node sets and between nodes and subcells."""

import math


def render_vector(entries, entry_separator=",", brackets=("{", "}")):
    """Returns the entries as one C++ initialiser list."""
    return (
        brackets[0]
        + " "
        + entry_separator.join(str(entry) for entry in entries)
        + brackets[1]
    )


def inverse(matrix):
    """Returns the inverse of a square matrix through Gauss elimination with row pivoting."""
    size = len(matrix)
    augmented = [[0.0 for _ in range(2 * size)] for _ in range(size)]
    for row in range(size):
        for column in range(size):
            augmented[row][column] = matrix[column][row]
        augmented[row][row + size] = 1.0

    for pivot_row in range(size):
        max_row = pivot_row
        max_value = math.fabs(augmented[pivot_row][pivot_row])
        for row in range(pivot_row + 1, size):
            if math.fabs(augmented[row][pivot_row]) > max_value:
                max_row = row
                max_value = math.fabs(augmented[row][pivot_row])
        augmented[max_row], augmented[pivot_row] = (
            augmented[pivot_row],
            augmented[max_row],
        )
        if augmented[pivot_row][pivot_row] == 0.0:
            raise ValueError("Terminated because a matrix of the DG basis is singular")
        pivot = 1.0 / augmented[pivot_row][pivot_row]
        for column in range(2 * size):
            augmented[pivot_row][column] *= pivot
        for row in range(pivot_row + 1, size):
            factor = augmented[row][pivot_row]
            for column in range(2 * size):
                augmented[row][column] -= factor * augmented[pivot_row][column]

    for pivot_row in range(size - 1, -1, -1):
        for row in range(pivot_row - 1, -1, -1):
            factor = augmented[row][pivot_row]
            for column in range(2 * size):
                augmented[row][column] -= factor * augmented[pivot_row][column]

    return [
        [augmented[row][column + size] for row in range(size)] for column in range(size)
    ]


def lagrange_basis_values(position, nodes):
    """Returns the values of the Lagrange basis polynomials of a node set at a position."""
    values = []
    for node in range(len(nodes)):
        value = 1.0
        for other in range(len(nodes)):
            if other != node:
                value = value * (position - nodes[other]) / (nodes[node] - nodes[other])
        values.append(value)
    return values


def quadrature_conversion(from_nodes, to_nodes):
    """Returns the matrix that evaluates a polynomial of one node set at another node set."""
    size = len(from_nodes)
    result = [[0.0 for _ in range(size)] for _ in range(size)]
    for column in range(size):
        values = lagrange_basis_values(to_nodes[column], from_nodes)
        for row in range(size):
            result[row][column] = values[row]
    return result


def dg_to_fv(nodes, weights, number_of_subcells):
    """Returns the matrix that averages a polynomial over equal subcells of the unit interval."""
    size = len(nodes)
    result = [[0.0 for _ in range(number_of_subcells)] for _ in range(size)]
    subcell_size = 1.0 / float(number_of_subcells)
    for subcell in range(number_of_subcells):
        left = subcell * subcell_size
        for node in range(size):
            values = lagrange_basis_values(left + subcell_size * nodes[node], nodes)
            for row in range(size):
                result[row][subcell] += weights[node] * values[row]
    return result


def fv_to_dg(averaging, weights, number_of_subcells):
    """Returns the conservation-constrained least-squares inverse of the subcell averaging matrix."""
    size = len(weights)
    result = [[0.0 for _ in range(size)] for _ in range(number_of_subcells)]
    system = [[0.0 for _ in range(size + 1)] for _ in range(size + 1)]
    right_hand_side = [
        [0.0 for _ in range(number_of_subcells)] for _ in range(size + 1)
    ]
    subcell_size = 1.0 / float(number_of_subcells)

    for row in range(size):
        for column in range(size):
            for subcell in range(number_of_subcells):
                system[column][row] += (
                    2 * averaging[row][subcell] * averaging[column][subcell]
                )
        system[size][row] = weights[row]
    for row in range(size):
        system[row][size] = -weights[row]
    system[size][size] = 0.0

    inverted = inverse(system)

    for subcell in range(number_of_subcells):
        for row in range(size):
            right_hand_side[row][subcell] = 2 * averaging[row][subcell]
        right_hand_side[size][subcell] = subcell_size

    for subcell in range(number_of_subcells):
        for row in range(size):
            for column in range(size + 1):
                result[subcell][row] += (
                    inverted[row][column] * right_hand_side[column][subcell]
                )

    return result
