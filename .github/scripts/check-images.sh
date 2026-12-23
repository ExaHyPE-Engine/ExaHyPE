#!/bin/bash
# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

# Passes the references of all images and the list of images to build to the later jobs, so a run builds only the images whose sources have changed.
# Usage: GHCR_TOKEN=<token> bash .github/scripts/check-images.sh [--no-build] <image>...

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
    echo "Using the existing image ${Reference}"
  elif [ $? -ne 2 ]; then
    # Treating an unreachable registry as a missing image would start a needless build.
    exit 1
  elif [ "${Build}" = false ]; then
    echo "::error::Terminated because the image ${Reference} cannot be found and a pull request from a fork cannot build it. Ask a maintainer to open the pull request from a branch of this repository"
    exit 1
  else
    echo "Building the missing image ${Reference} in a later job of this run"
    Missing+=("\"${Image}\"")
  fi
  echo "${Image}=${Reference}" >>"${GITHUB_OUTPUT}"
done
List=$(IFS=, && echo "${Missing[*]}")
echo "Missing=[${List}]" >>"${GITHUB_OUTPUT}"
