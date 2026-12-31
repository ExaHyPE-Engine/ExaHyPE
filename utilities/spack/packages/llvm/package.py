# Copyright Spack Project Developers. See COPYRIGHT file for details.
#
# SPDX-License-Identifier: (Apache-2.0 OR MIT)

from spack.package import *
from spack_repo.builtin.packages.llvm.package import Llvm as BuiltinLlvm


class Llvm(BuiltinLlvm):
    """Builds LLVM with the OpenMP device runtime of every GPU target."""

    def cmake_args(self):
        args = super().cmake_args()
        if self.spec.satisfies("@21: +libomptarget"):
            targets = self.spec.variants["targets"].value
            gpu_triples = []
            if "all" in targets or "nvptx" in targets:
                gpu_triples.append("nvptx64-nvidia-cuda")
            if "all" in targets or "amdgpu" in targets:
                gpu_triples.append("amdgcn-amd-amdhsa")
            # Lists every GPU target, because LLVM builds the OpenMP device runtime only for the listed ones.
            if gpu_triples:
                args.append(
                    self.define("LLVM_RUNTIME_TARGETS", ["default"] + gpu_triples)
                )
                for triple in gpu_triples:
                    args.append(
                        self.define(f"RUNTIMES_{triple}_LLVM_ENABLE_RUNTIMES", "openmp")
                    )
        return args
