#!/bin/bash
# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

# Tags the image of every given image name at the checked-out commit with a release version.
# Usage: GHCR_TOKEN=<token> .github/scripts/tag-release.sh <version> <image>...

set -euo pipefail

Scripts="$(dirname "$0")"
Registry="ghcr.io/${GITHUB_REPOSITORY_OWNER,,}"
Version="$1"
shift

bash "${Scripts}/retry.sh" --stdin GHCR_TOKEN \
  docker login ghcr.io --username "${GITHUB_ACTOR}" --password-stdin >/dev/null

for Image in "$@"; do
  Reference="${Registry}/${Image}:$(bash "${Scripts}/image-tag.sh" "${Image}")"
  bash "${Scripts}/retry.sh" docker buildx imagetools create --tag "${Registry}/${Image}:${Version}" "${Reference}"
done
