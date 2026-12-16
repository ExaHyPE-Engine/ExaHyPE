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

declare -A Needed=()
declare -A Read=()
while read -r -u 3 Image _ Dockerfile _; do
  if [ -z "${Image}" ] || [[ "${Image}" == \#* ]]; then
    continue
  fi
  # retry.sh exits with status 2 for a missing image.
  Digests=$(bash "${Scripts}/retry.sh" gh api --paginate "orgs/${Owner}/packages/container/${Image}/versions" \
    --jq '.[].name') || [ $? -eq 2 ]
  for Digest in ${Digests}; do
    Manifest=$(registry "${Image}" "manifests/${Digest}")
    Platforms=$(jq -r 'if .manifests then .manifests[] | select(.platform.os != "unknown") | .digest
      else empty end' <<<"${Manifest}")
    for Platform in ${Platforms:-${Digest}}; do
      Manifest=$(registry "${Image}" "manifests/${Platform}")
      Config=$(registry "${Image}" "blobs/$(jq -r .config.digest <<<"${Manifest}")")
      Layer=$(jq -n -r --argjson Config "${Config}" --argjson Manifest "${Manifest}" "${FindLayer}")
      if [ -z "${Layer}" ]; then
        if grep -q 'spack install' "${Dockerfile}"; then
          echo "The image ${Image}@${Platform} lacks a package list." >&2
          exit 1
        fi
        continue
      fi
      read -r LayerDigest File Specs <<<"${Layer}"
      if [ -z "${Read[${LayerDigest}]:-}" ]; then
        Read["${LayerDigest}"]=true
        Hashes=$(registry "${Image}" "blobs/${LayerDigest}" | tar -xzO "${File}" | jq -r "${Specs} | keys[]")
        echo "The image ${Image}@${Platform} uses $(wc -w <<<"${Hashes}") Spack packages."
        for Hash in ${Hashes}; do
          Needed["${Hash}"]=true
        done
      fi
    done
  done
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
while IFS=$'\t' read -r Id Created Tags; do
  Delete=false
  if [ -n "${Id}" ] && [ -z "${Tags}" ]; then
    Delete=true
  elif [[ "${Tags}" =~ ${Pattern} ]]; then
    Name="${BASH_REMATCH[1]}"
    if [ -z "${Needed[${BASH_REMATCH[2]}]:-}" ] && [[ "${NewestUsed[${Name}]:-}" > "${Created}" ]]; then
      Delete=true
    fi
  fi
  if [ "${Delete}" = true ]; then
    if [ -n "${Tags}" ]; then
      echo "Deleting the version ${Id} of the build cache, tagged ${Tags//,/, }."
    else
      echo "Deleting the untagged version ${Id} of the build cache."
    fi
    if [ "${DryRun}" = false ]; then
      bash "${Scripts}/retry.sh" gh api --method DELETE \
        "orgs/${Owner}/packages/container/spack-buildcache/versions/${Id}"
    fi
  fi
done <<<"${Versions}"
