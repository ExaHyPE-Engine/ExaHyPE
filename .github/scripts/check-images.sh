#!/bin/bash
# Writes <image>=<reference> for every given image and Missing=<JSON list of the images to build> to GITHUB_OUTPUT.
# With --no-build, a missing image fails at once.
# Usage: GHCR_TOKEN=<token> .github/scripts/check-images.sh [--no-build] <image>...

set -euo pipefail

Build=true
if [ "$1" = --no-build ]; then
  Build=false
  shift
fi
Scripts="$(dirname "$0")"
Registry="ghcr.io/${GITHUB_REPOSITORY_OWNER,,}"

bash "${Scripts}/retry.sh" --stdin GHCR_TOKEN \
  docker login ghcr.io --username "${GITHUB_ACTOR}" --password-stdin >/dev/null

Missing=()
for Image in "$@"; do
  Reference="${Registry}/${Image}:$(bash "${Scripts}/image-tag.sh" "${Image}")"
  if ! bash "${Scripts}/retry.sh" docker buildx imagetools inspect "${Reference}" >/dev/null; then
    if [ "${Build}" = false ]; then
      echo "::error::The image ${Reference} is missing. Only a branch of this repository can build images."
      exit 1
    fi
    echo "The image ${Reference} is missing."
    Missing+=("\"${Image}\"")
  fi
  echo "${Image}=${Reference}" | tee -a "${GITHUB_OUTPUT}"
done
List=$(IFS=, && echo "${Missing[*]}")
echo "Missing=[${List}]" | tee -a "${GITHUB_OUTPUT}"
