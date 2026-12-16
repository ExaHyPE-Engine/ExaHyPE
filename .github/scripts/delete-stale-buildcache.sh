#!/bin/bash
# Deletes every Spack build on ghcr.io that the images skip, once an image uses a newer build of the same package.
# Usage: GH_TOKEN=<token> .github/scripts/delete-stale-buildcache.sh [--dry-run]

set -euo pipefail

DryRun=false
if [ "${1:-}" = --dry-run ]; then
  DryRun=true
fi
Owner="${GITHUB_REPOSITORY_OWNER}"
Scripts="$(dirname "$0")"
Accept='application/vnd.oci.image.index.v1+json, application/vnd.oci.image.manifest.v1+json'
Accept+=', application/vnd.docker.distribution.manifest.list.v2+json'
Accept+=', application/vnd.docker.distribution.manifest.v2+json'

# Prints a manifest or a blob of an image.
export CREDENTIALS="user = \"${GITHUB_ACTOR}:${GH_TOKEN}\""
registry() {
  local Token
  Token=$(bash "${Scripts}/retry.sh" --stdin CREDENTIALS curl --config - --fail --silent --show-error \
    "https://ghcr.io/token?scope=repository:${Owner,,}/$1:pull" | jq -r .token)
  export AUTHORIZATION="header = \"Authorization: Bearer ${Token}\""
  bash "${Scripts}/retry.sh" --stdin AUTHORIZATION curl --config - --fail --silent --show-error --location \
    --header "Accept: ${Accept}" "https://ghcr.io/v2/${Owner,,}/$1/$2"
}

# Finds the layer with the package list of an image.
# shellcheck disable=SC2016
FindLayer='
  [$Config.history[] | select(.empty_layer != true) | .created_by] as $Commands
  | [range($Manifest.layers | length) | {command: $Commands[.], digest: $Manifest.layers[.].digest}]
  | (map(select(.command | test("COPY .*/opt/spack-environment"))
      | "\(.digest) opt/spack-environment/spack.lock .concrete_specs")
     + map(select(.command | test("COPY .*/opt/software"))
      | "\(.digest) opt/software/.spack-db/index.json .database.installs"))
  | first // empty'

counted() {
  if [ "$1" -eq 1 ]; then
    echo "$1 $2"
  else
    echo "$1 $2s"
  fi
}

echo "Keeping every Spack build that an image contains."
echo "Deleting every Spack build that the images have replaced with a newer build of the same package," \
  "and every untagged version of the build cache."
if [ "${DryRun}" = true ]; then
  echo "Printing the deletions of a real run without carrying them out, because of --dry-run."
fi

declare -A Needed=()
declare -A Builds=()
declare -A FirstImage=()
while read -r -u 3 Image _ Dockerfile _; do
  if [ -z "${Image}" ] || [[ "${Image}" == \#* ]]; then
    continue
  fi
  # retry.sh exits with status 2 for a missing image.
  Versions=$(bash "${Scripts}/retry.sh" gh api --paginate "orgs/${Owner}/packages/container/${Image}/versions" \
    --jq '.[] | [.name, (.metadata.container.tags | join(", "))] | @tsv') || [ $? -eq 2 ]
  # Tagged versions come first, so that a later line can refer to an image by its tag.
  while IFS=$'\t' read -r -u 4 Digest Tags; do
    if [ -z "${Digest}" ]; then
      continue
    fi
    Label="${Image} (${Tags:-untagged, ${Digest:0:19}})"
    # retry.sh exits with status 2 for a missing manifest.
    Manifest=$(registry "${Image}" "manifests/${Digest}") || [ $? -eq 2 ]
    Platforms=$(jq -r 'if .manifests then .manifests[] | select(.platform.os != "unknown") | .digest
      else empty end' <<<"${Manifest}")
    for Platform in ${Platforms:-${Digest}}; do
      Manifest=$(registry "${Image}" "manifests/${Platform}") || [ $? -eq 2 ]
      if [ -z "${Manifest}" ] && [ "${Platform}" = "${Digest}" ]; then
        echo "Skipping the image ${Label} because it is missing from the registry (error 404)."
        continue
      elif [ -z "${Manifest}" ]; then
        echo "Skipping the image ${Label} because the image ${Platform:0:19} that it points to is missing from" \
          "the registry (error 404)."
        continue
      fi
      Config=$(registry "${Image}" "blobs/$(jq -r .config.digest <<<"${Manifest}")")
      Layer=$(jq -n -r --argjson Config "${Config}" --argjson Manifest "${Manifest}" "${FindLayer}")
      if [ -z "${Layer}" ]; then
        if grep -q 'spack install' "${Dockerfile}"; then
          echo "Stopping before any deletion because the image ${Label} lacks the Spack package list that" \
            "${Dockerfile} creates." >&2
          exit 1
        fi
        echo "Skipping the image ${Label} because it is built without Spack packages."
        continue
      fi
      read -r LayerDigest File Specs <<<"${Layer}"
      if [ -n "${Builds[${LayerDigest}]:-}" ]; then
        echo "Keeping the ${Builds[${LayerDigest}]} in the image ${Label}, the same builds as in the image" \
          "${FirstImage[${LayerDigest}]}."
        continue
      fi
      Hashes=$(registry "${Image}" "blobs/${LayerDigest}" | tar -xzO "${File}" | jq -r "${Specs} | keys[]")
      for Hash in ${Hashes}; do
        Needed["${Hash}"]=true
      done
      Builds["${LayerDigest}"]=$(counted "$(wc -w <<<"${Hashes}")" "Spack build")
      FirstImage["${LayerDigest}"]="${Label}"
      echo "Keeping the ${Builds[${LayerDigest}]} in the image ${Label}."
    done
  done 4< <(sort -t $'\t' -k 2,2r <<<"${Versions}")
done 3<.github/images.txt

# A tag contains the name of the package, its version and its hash.
Pattern='^(.+)-[^-]+-([a-z0-9]{32})\.spack$'
Versions=$(bash "${Scripts}/retry.sh" gh api --paginate "orgs/${Owner}/packages/container/spack-buildcache/versions" \
  --jq '.[] | [.id, .created_at, (.metadata.container.tags | join(","))] | @tsv')
declare -A NewestUsed=()
while IFS=$'\t' read -r Id Created Tags; do
  if [[ "${Tags}" =~ ${Pattern} ]]; then
    Name="${BASH_REMATCH[1]}"
    if [ -n "${Needed[${BASH_REMATCH[2]}]:-}" ] && [[ "${Created}" > "${NewestUsed[${Name}]:-}" ]]; then
      NewestUsed["${Name}"]="${Created}"
    fi
  fi
done <<<"${Versions}"
Kept=0
Deleted=0
while IFS=$'\t' read -r Id Created Tags; do
  if [ -z "${Id}" ]; then
    continue
  fi
  Reason=""
  if [ -z "${Tags}" ]; then
    Reason="Deleting the untagged version ${Id} of the build cache."
  elif [[ "${Tags}" =~ ${Pattern} ]]; then
    Name="${BASH_REMATCH[1]}"
    if [ -z "${Needed[${BASH_REMATCH[2]}]:-}" ] && [[ "${NewestUsed[${Name}]:-}" > "${Created}" ]]; then
      Reason="Deleting the unused Spack build ${Tags} (version ${Id}) because an image contains a newer build"
      Reason+=" of ${Name}."
    fi
  fi
  if [ -z "${Reason}" ]; then
    Kept=$((Kept + 1))
    continue
  fi
  Deleted=$((Deleted + 1))
  echo "${Reason}"
  if [ "${DryRun}" = false ]; then
    bash "${Scripts}/retry.sh" gh api --method DELETE \
      "orgs/${Owner}/packages/container/spack-buildcache/versions/${Id}"
  fi
done <<<"${Versions}"
echo "Keeping $(counted "${Kept}" version) of the build cache and deleting ${Deleted}."
