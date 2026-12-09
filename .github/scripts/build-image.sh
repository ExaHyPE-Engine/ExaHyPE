#!/bin/bash
# Builds utilities/docker/Dockerfile.<image> and pushes it to ghcr.io under its source tag if that tag is missing.
# On main, it also tags the image latest.
# Usage: GHCR_TOKEN=<token> .github/scripts/build-image.sh <image>

set -euo pipefail

image="$1"
scripts="$(dirname "$0")"
registry="ghcr.io/${GITHUB_REPOSITORY_OWNER,,}"
reference="${registry}/${image}:$(bash "${scripts}/image-tag.sh" "${image}")"

bash "${scripts}/retry.sh" --stdin GHCR_TOKEN \
  docker login ghcr.io --username "${GITHUB_ACTOR}" --password-stdin >/dev/null

if bash "${scripts}/retry.sh" docker buildx imagetools inspect "${reference}" >/dev/null; then
  echo "The image ${reference} exists."
else
  bash "${scripts}/prepare-runner.sh"
  # A registry error stops docker build at once. After these pulls, docker build takes the parent images from the
  # local store.
  while read -r parent; do
    if [[ "${parent}" == "\${IMAGE_PREFIX}/"* ]]; then
      parent="${parent#*/}"
      parent="${registry}/${parent%%:*}:$(bash "${scripts}/image-tag.sh" "${parent%%:*}")"
    fi
    bash "${scripts}/retry.sh" docker pull --quiet "${parent}"
  done < <(awk '$1 == "FROM" {print $2}' "utilities/docker/Dockerfile.${image}" | sort -u)
  docker build \
    --build-arg "IMAGE_PREFIX=${registry}" \
    --build-arg "BASE_TAG=$(bash "${scripts}/image-tag.sh" base)" \
    --build-arg "SPACK_TAG=$(bash "${scripts}/image-tag.sh" spack)" \
    --build-arg "EXAHYPE_TAG=$(bash "${scripts}/image-tag.sh" exahype)" \
    --build-arg "SPACK_BUILDCACHE=oci://${registry}/spack-buildcache" \
    --secret id=spack_buildcache_user,env=GITHUB_ACTOR \
    --secret id=spack_buildcache_token,env=GHCR_TOKEN \
    --label "org.opencontainers.image.source=https://github.com/${GITHUB_REPOSITORY}" \
    --tag "${reference}" \
    --file "utilities/docker/Dockerfile.${image}" \
    .
  bash "${scripts}/retry.sh" docker push "${reference}"
fi

if [ "${GITHUB_REF_NAME}" = main ]; then
  bash "${scripts}/retry.sh" docker buildx imagetools create --tag "${registry}/${image}:latest" "${reference}"
fi
