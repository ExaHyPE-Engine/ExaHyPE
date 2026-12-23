#!/bin/bash
# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

# Points the tag latest of every image to the build of the newest commit on main, because Docker pulls this tag by default.
# Usage: GHCR_TOKEN=<token> bash .github/scripts/tag-latest.sh <image>...

set -euo pipefail

Scripts="$(dirname "$0")"
Registry="ghcr.io/${GITHUB_REPOSITORY_OWNER,,}"

Head=$(bash "${Scripts}/retry.sh" git ls-remote origin refs/heads/main | cut -f1)
if [ "${Head}" != "${GITHUB_SHA}" ]; then
  echo "Leaving the tag latest to the CI run of ${Head} because the branch main has moved on from ${GITHUB_SHA}"
  exit 0
fi

bash "${Scripts}/retry.sh" --stdin GHCR_TOKEN \
  docker login ghcr.io --username "${GITHUB_ACTOR}" --password-stdin >/dev/null

for Image in "$@"; do
  Reference="${Registry}/${Image}:$(bash "${Scripts}/image-tag.sh" "${Image}")"
  echo "Moving the tag latest of the image ${Image} to ${Reference}"
  bash "${Scripts}/retry.sh" docker buildx imagetools create --prefer-index=false --tag "${Registry}/${Image}:latest" \
    "${Reference}"
done
