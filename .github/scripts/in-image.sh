#!/bin/bash
# Runs a command in the checkout inside an image. The first call of a job pulls the image.
# An empty image reference runs the command on the runner itself.
# Usage: GHCR_TOKEN=<token> .github/scripts/in-image.sh <image reference> <command>

set -euo pipefail

if [ "$#" -ne 2 ]; then
  echo "Stopping because $0 expects the two arguments <image reference> and <command>." >&2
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

# The entrypoint of an image sets CC, CXX and FC to the compilers of the image.
Compilers=()
for Variable in CC CXX; do
  if [ -n "${!Variable:-}" ]; then
    Compilers+=("${Variable}=${!Variable}")
  fi
done

# Debuggers need SYS_PTRACE to attach to a process in the container.
docker run --rm --ipc=host --network=host --cap-add=SYS_PTRACE --volume "${PWD}:${PWD}" --workdir "${PWD}" \
  "${Environment[@]}" \
  "${Image}" env "${Compilers[@]}" bash -c "$2"
