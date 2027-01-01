# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
"""Contains the type aliases of the arrays of states at the nodes of a DG cell and of its faces."""


def get_node_array_aliases(prefix, nodes_per_axis, dimensions):
    """Returns the type aliases of the states at the nodes of one DG cell and of one face."""
    nodes_per_face = nodes_per_axis ** (dimensions - 1)
    return [
        f"using {prefix}CellStates = {prefix}State[{nodes_per_axis**dimensions}];",
        f"using {prefix}FaceStates = {prefix}State[{nodes_per_face}];",
        f"using {prefix}FaceFluxes = {prefix}Flux[{nodes_per_face}];",
    ]
