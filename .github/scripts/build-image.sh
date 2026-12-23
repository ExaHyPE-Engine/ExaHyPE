#!/bin/bash
# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

# Builds an image and pushes it under a tag of its source files, so later runs with the same sources reuse it.
# Usage: GHCR_TOKEN=<token> bash .github/scripts/build-image.sh <image>

set -euo pipefail

Image="$1"
Scripts="$(dirname "$0")"
Registry="ghcr.io/${GITHUB_REPOSITORY_OWNER,,}"
Reference="${Registry}/${Image}:$(bash "${Scripts}/image-tag.sh" "${Image}")"

bash "${Scripts}/retry.sh" --stdin GHCR_TOKEN \
  docker login ghcr.io --username "${GITHUB_ACTOR}" --password-stdin >/dev/null

if bash "${Scripts}/retry.sh" docker buildx imagetools inspect "${Reference}" >/dev/null; then
  echo "Skipping the build because another run or an earlier attempt of this run pushed the image ${Reference} after the job Image Tags checked the images"
elif [ $? -ne 2 ]; then
  # Treating an unreachable registry as a missing image would start a needless build.
  exit 1
else
  echo "Building the image ${Reference}"
  bash "${Scripts}/prepare-linux.sh"
  # Pulls the parent images with retries because a registry error during the build would stop it at once.
  while read -r Parent; do
    if [[ "${Parent}" == "\${IMAGE_PREFIX}/"* ]]; then
      Parent="${Parent#*/}"
      Parent="${Registry}/${Parent%%:*}:$(bash "${Scripts}/image-tag.sh" "${Parent%%:*}")"
    fi
    bash "${Scripts}/retry.sh" docker pull --quiet "${Parent}"
  done < <(awk '$1 == "FROM" {print $2}' "utilities/docker/Dockerfile.${Image}" | sort -u)
  docker build \
    --build-arg "IMAGE_PREFIX=${Registry}" \
    --build-arg "BASE_TAG=$(bash "${Scripts}/image-tag.sh" base)" \
    --build-arg "SPACK_TAG=$(bash "${Scripts}/image-tag.sh" spack)" \
    --build-arg "EXAHYPE_TAG=$(bash "${Scripts}/image-tag.sh" exahype)" \
    --build-arg "SPACK_BUILDCACHE=oci://${Registry}/spack-buildcache" \
    --secret id=spack_buildcache_user,env=GITHUB_ACTOR \
    --secret id=spack_buildcache_token,env=GHCR_TOKEN \
    --label "org.opencontainers.image.source=https://github.com/${GITHUB_REPOSITORY}" \
    --tag "${Reference}" \
    --file "utilities/docker/Dockerfile.${Image}" \
    .
  bash "${Scripts}/retry.sh" docker push "${Reference}"
fi
