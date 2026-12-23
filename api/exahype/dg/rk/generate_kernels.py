# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause
from exahype.dg.operator_tables import add_operator_tables_to_dictionary
from exahype.dg.operator_tables import generate_operator_tables


def generate_kernels(solver, dictionary, output):
    add_operator_tables_to_dictionary(
        solver.basis, dictionary["DIMENSIONS"], dictionary
    )
    generate_operator_tables(solver, output, dictionary, dictionary["TABLE_PRECISIONS"])
