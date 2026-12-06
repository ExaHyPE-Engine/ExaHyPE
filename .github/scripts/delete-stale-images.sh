#!/bin/bash
# Deletes every image version on ghcr.io that is neither latest nor in use. A version is in use when one of its tags
# is the source tag of a branch or an open pull request, or when the job Image Tags of an unfinished run of the
# workflow CI listed it. A run whose job Image Tags has not started yet builds every image that is missing by then.
# Usage: GH_TOKEN=<token> .github/scripts/delete-stale-images.sh [--dry-run]

set -euo pipefail

dryRun=false
if [ "${1:-}" = --dry-run ]; then
  dryRun=true
fi
owner="${GITHUB_REPOSITORY_OWNER}"
repository="repos/${GITHUB_REPOSITORY}"
scripts="$(dirname "$0")"
images=$(grep -vE '^#|^$' .github/images.txt | awk '{print $1}')

bash "${scripts}/retry.sh" git fetch --quiet origin '+refs/heads/*:refs/remotes/origin/*' \
  '+refs/pull/*/merge:refs/remotes/pull/*'

declare -A used=()
for reference in $(git for-each-ref --format='%(refname)' refs/remotes/origin refs/remotes/pull); do
  for image in ${images}; do
    if tag=$(bash "${scripts}/image-tag.sh" "${image}" "${reference}" 2>/dev/null); then
      used["${image}:${tag}"]=true
    fi
  done
done

# The job Image Tags prints the image references of its run. The cleanup waits for a job Image Tags that is running.
runs=$(for status in requested queued pending waiting in_progress; do
  bash "${scripts}/retry.sh" gh api --paginate "${repository}/actions/workflows/ci.yml/runs?status=${status}" \
    --jq '.workflow_runs[].id'
done)
for run in ${runs}; do
  job=$(bash "${scripts}/retry.sh" gh api --paginate "${repository}/actions/runs/${run}/jobs?filter=latest" \
    --jq '.jobs[] | select(.name == "Image Tags") | .id')
  if [ -z "${job}" ]; then
    continue
  fi
  status=$(bash "${scripts}/retry.sh" gh api "${repository}/actions/jobs/${job}" \
    --jq 'if .status == "in_progress" then error("The job Image Tags of run \(.run_id) is running.") else .status end')
  if [ "${status}" != completed ]; then
    continue
  fi
  log=$(bash "${scripts}/retry.sh" gh api --allow-escape-sequences "${repository}/actions/jobs/${job}/logs")
  for reference in $(grep -o -E 'ghcr\.io/[^ ]+:sources-[0-9a-f]+' <<<"${log}" || true); do
    image="${reference##*/}"
    used["${image%%:*}:${reference##*:}"]=true
  done
done

for image in ${images}; do
  versions=$(bash "${scripts}/retry.sh" gh api --paginate "orgs/${owner}/packages/container/${image}/versions" \
    --jq '.[] | [.id, (.metadata.container.tags | join(","))] | @tsv' 2>/dev/null || true)
  while IFS=$'\t' read -r id tags; do
    if [ -z "${id}" ]; then
      continue
    fi
    keep=false
    for tag in ${tags//,/ }; do
      if [ "${tag}" = latest ] || [ -n "${used[${image}:${tag}]:-}" ]; then
        keep=true
      fi
    done
    if [ "${keep}" = false ]; then
      echo "Deleting ${image} version ${id} (tags: ${tags:-none})."
      if [ "${dryRun}" = false ]; then
        bash "${scripts}/retry.sh" gh api --method DELETE "orgs/${owner}/packages/container/${image}/versions/${id}"
      fi
    fi
  done <<<"${versions}"
done
