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
  if bash "${Scripts}/retry.sh" docker buildx imagetools inspect "${Reference}" >/dev/null; then
    echo "Using the existing image ${Reference}."
  elif [ "${Build}" = false ]; then
    echo "::error::Stopping because the image ${Reference} is missing and a pull request from a fork cannot" \
      "build images."
    exit 1
  else
    echo "Building the missing image ${Reference} in a later job of this run."
    Missing+=("\"${Image}\"")
  fi
  echo "${Image}=${Reference}" >>"${GITHUB_OUTPUT}"
done
List=$(IFS=, && echo "${Missing[*]}")
echo "Missing=[${List}]" >>"${GITHUB_OUTPUT}"
