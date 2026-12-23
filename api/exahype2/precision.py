# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
"""Contains the floating-point precisions of a solver and their C++ types."""

PRECISIONS = {
    "SP": "float",
    "float": "float",
    "single": "float",
    "fp32": "float",
    "DP": "double",
    "double": "double",
    "fp64": "double",
    "quadruple": "long double",
    "long double": "long double",
    "fp128": "long double",
    "float16_t": "std::float16_t",
    "std::float16_t": "std::float16_t",
    "_Float16": "_Float16",
    "fp16": "_Float16",
    "bfloat16_t": "std::bfloat16_t",
    "std::bfloat16_t": "std::bfloat16_t",
    "__bf16": "__bf16",
    "bfloat": "__bf16",
    "bf16": "__bf16",
}


def cpp_type(precision):
    """Returns the C++ type of a precision name."""
    if precision not in PRECISIONS:
        raise ValueError(
            f"Terminated because the precision is '{precision}'. Choose one of the precisions {', '.join(PRECISIONS)}"
        )
    return PRECISIONS[precision]


class Precision:
    """Stores the storage precision of the solution and the compute precision of the kernels."""

    def __init__(self, storage="double", compute=None):
        self.storage = cpp_type(storage)
        self.compute = cpp_type(storage if compute is None else compute)

    @classmethod
    def of(cls, value):
        """Converts a precision name into a precision and defaults to double."""
        if value is None:
            return cls()
        if isinstance(value, cls):
            return value
        return cls(value)

    @property
    def types(self):
        """Returns the distinct C++ types, the compute type first."""
        result = [self.compute]
        if self.storage not in result:
            result.append(self.storage)
        return result

    def __repr__(self):
        return f"Precision(storage={self.storage!r}, compute={self.compute!r})"
