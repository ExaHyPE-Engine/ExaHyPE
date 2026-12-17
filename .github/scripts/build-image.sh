#!/bin/bash
# Builds utilities/docker/Dockerfile.<image> and pushes it to ghcr.io under its source tag if that tag is missing.
# Usage: GHCR_TOKEN=<token> .github/scripts/build-image.sh <image>

set -euo pipefail

Image="$1"
Scripts="$(dirname "$0")"
Registry="ghcr.io/${GITHUB_REPOSITORY_OWNER,,}"
Reference="${Registry}/${Image}:$(bash "${Scripts}/image-tag.sh" "${Image}")"

bash "${Scripts}/retry.sh" --stdin GHCR_TOKEN \
  docker login ghcr.io --username "${GITHUB_ACTOR}" --password-stdin >/dev/null

if bash "${Scripts}/retry.sh" docker buildx imagetools inspect "${Reference}" >/dev/null; then
  echo "Skipping the build because another run or an earlier attempt of this run pushed the image ${Reference}" \
    "after the job Image Tags checked the images."
else
  echo "Building the image ${Reference}."
  bash "${Scripts}/prepare-linux.sh"
  # A registry error stops docker build at once. After these pulls, docker build takes the parent images from the
  # local store.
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
