#!/bin/bash
# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

# Runs a command inside an image, or on the runner itself for an empty image reference, because the macOS and Windows jobs run outside our images.
# Usage: GHCR_TOKEN=<token> bash .github/scripts/in-image.sh <image reference> <command>

set -euo pipefail

if [ "$#" -ne 2 ]; then
  echo "::error::Terminated because the number of arguments of $0 is $#. Pass the two arguments <image reference> and <command>" >&2
  exit 2
fi

Image="$1"
if [ -z "${Image}" ]; then
  exec bash -c "$2"
fi
Scripts="$(dirname "$0")"
if ! docker image inspect "${Image}" >/dev/null 2>&1; then
  bash "${Scripts}/retry.sh" --stdin GHCR_TOKEN \
    docker login ghcr.io --username "${GITHUB_ACTOR}" --password-stdin >/dev/null
  bash "${Scripts}/retry.sh" docker pull --quiet "${Image}"
fi

Variables=(
  CCACHE_BASEDIR
  CCACHE_DEPEND
  CCACHE_DIR
  CCACHE_MAXSIZE
  CCACHE_NOHASHDIR
  CI_COMMIT_REF_NAME
  CMAKE_CUDA_COMPILER_LAUNCHER
  CMAKE_CXX_COMPILER_LAUNCHER
  CMAKE_C_COMPILER_LAUNCHER
  CMAKE_HIP_COMPILER_LAUNCHER
  PARALLEL_LAUNCH
)
Environment=()
for Variable in "${Variables[@]}"; do
  if [ -n "${!Variable:-}" ]; then
    Environment+=(--env "${Variable}")
  fi
done

# Sets the compilers after the start of the container because the entrypoint of an image overwrites them.
Compilers=()
for Variable in CC CXX; do
  if [ -n "${!Variable:-}" ]; then
    Compilers+=("${Variable}=${!Variable}")
  fi
done

# Grants the right to trace processes, so a debugger can attach to a process in the container.
docker run --rm --ipc=host --network=host --cap-add=SYS_PTRACE --volume "${PWD}:${PWD}" --workdir "${PWD}" \
  "${Environment[@]}" \
  "${Image}" env "${Compilers[@]}" bash -c "$2"
