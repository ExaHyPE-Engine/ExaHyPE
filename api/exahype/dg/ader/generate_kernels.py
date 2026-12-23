# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause
from exahype.dg.operator_tables import add_operator_tables_to_dictionary
from exahype.dg.operator_tables import flatten
from exahype.dg.operator_tables import generate_operator_tables
from exahype.dg.operator_tables import table


def generate_kernels(solver, dictionary, output):
    add_operator_tables_to_dictionary(
        solver._basis, dictionary["DIMENSIONS"], dictionary
    )
    dictionary["OPERATOR_TABLES"][1]["tables"].append(
        table(
            "InversePicardOperator1D",
            flatten(solver._basis.inverse_picard_operator),
            solver._basis.InversePicardOperator1DDocumentation,
        )
    )
    if solver.subcell_limiter_is_enabled:
        dictionary["OPERATOR_TABLES"].append(solver._subcell_limiter_table_class())

    generate_operator_tables(solver, output, dictionary, dictionary["TABLE_PRECISIONS"])
