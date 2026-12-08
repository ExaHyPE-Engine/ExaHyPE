#!/bin/bash
# Writes <image>=<reference> for every given image and missing=<JSON list of the images to build> to GITHUB_OUTPUT.
# With --no-build, a missing image fails at once.
# Usage: GHCR_TOKEN=<token> .github/scripts/check-images.sh [--no-build] <image>...

set -euo pipefail

build=true
if [ "$1" = --no-build ]; then
  build=false
  shift
fi
scripts="$(dirname "$0")"
registry="ghcr.io/${GITHUB_REPOSITORY_OWNER,,}"

bash "${scripts}/retry.sh" --stdin GHCR_TOKEN \
  docker login ghcr.io --username "${GITHUB_ACTOR}" --password-stdin >/dev/null

missing=()
for image in "$@"; do
  reference="${registry}/${image}:$(bash "${scripts}/image-tag.sh" "${image}")"
  if ! bash "${scripts}/retry.sh" docker buildx imagetools inspect "${reference}" >/dev/null; then
    if [ "${build}" = false ]; then
      echo "::error::The image ${reference} is missing. Only a branch of this repository can build images."
      exit 1
    fi
    echo "The image ${reference} is missing."
    missing+=("\"${image}\"")
  fi
  echo "${image}=${reference}" | tee -a "${GITHUB_OUTPUT}"
done
list=$(IFS=, && echo "${missing[*]}")
echo "missing=[${list}]" | tee -a "${GITHUB_OUTPUT}"
