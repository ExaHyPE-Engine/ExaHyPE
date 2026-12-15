#!/bin/bash
# Deletes every image version on ghcr.io that is neither latest nor in use.
# Usage: GH_TOKEN=<token> .github/scripts/delete-stale-images.sh [--dry-run]

set -euo pipefail

DryRun=false
if [ "${1:-}" = --dry-run ]; then
  DryRun=true
fi
Owner="${GITHUB_REPOSITORY_OWNER}"
Repository="repos/${GITHUB_REPOSITORY}"
Scripts="$(dirname "$0")"
Images=$(grep -vE '^#|^$' .github/images.txt | awk '{print $1}')

bash "${Scripts}/retry.sh" git fetch --quiet origin '+refs/heads/*:refs/remotes/origin/*' \
  '+refs/pull/*/merge:refs/remotes/pull/*'

declare -A Used=()
for Reference in $(git for-each-ref --format='%(refname)' refs/remotes/origin refs/remotes/pull); do
  for Image in ${Images}; do
    if Tag=$(bash "${Scripts}/image-tag.sh" "${Image}" "${Reference}" 2>/dev/null); then
      Used["${Image}:${Tag}"]=true
    fi
  done
done

Runs=$(for Status in requested queued pending waiting in_progress; do
  bash "${Scripts}/retry.sh" gh api --paginate "${Repository}/actions/workflows/rerun.yml/runs?status=${Status}" \
    --jq '.workflow_runs[].display_title | capture("CI run (?<Id>[0-9]+)").Id'
done
for Status in requested queued pending waiting in_progress; do
  bash "${Scripts}/retry.sh" gh api --paginate "${Repository}/actions/workflows/ci.yml/runs?status=${Status}" \
    --jq '.workflow_runs[].id'
done | sort -u)
for Run in ${Runs}; do
  Job=$(bash "${Scripts}/retry.sh" gh api --paginate \
    "${Repository}/actions/runs/${Run}/jobs?filter=latest&per_page=30" \
    --jq '.jobs[] | select(.name == "Image Tags") | .id')
  if [ -z "${Job}" ]; then
    continue
  fi
  Status=$(bash "${Scripts}/retry.sh" gh api "${Repository}/actions/jobs/${Job}" \
    --jq 'if .status == "in_progress" then error("The job Image Tags of the run \(.run_id) is running.")
      else .status end')
  if [ "${Status}" != completed ]; then
    continue
  fi
  Log=$(bash "${Scripts}/retry.sh" gh api --allow-escape-sequences "${Repository}/actions/jobs/${Job}/logs")
  for Reference in $(grep -o -E 'ghcr\.io/[^ ]+:sources-[0-9a-f]+' <<<"${Log}" || true); do
    Image="${Reference##*/}"
    Used["${Image%%:*}:${Reference##*:}"]=true
  done
done

for Image in ${Images}; do
  # retry.sh exits with status 2 for a missing image.
  Versions=$(bash "${Scripts}/retry.sh" gh api --paginate "orgs/${Owner}/packages/container/${Image}/versions" \
    --jq '.[] | [.id, (.metadata.container.tags | join(","))] | @tsv') || [ $? -eq 2 ]
  while IFS=$'\t' read -r Id Tags; do
    if [ -z "${Id}" ]; then
      continue
    fi
    Keep=false
    for Tag in ${Tags//,/ }; do
      if [ "${Tag}" = latest ] || [ -n "${Used[${Image}:${Tag}]:-}" ]; then
        Keep=true
      fi
    done
    if [ "${Keep}" = false ]; then
      if [ -n "${Tags}" ]; then
        echo "Deleting the version ${Id} of the image ${Image}, tagged ${Tags//,/, }."
      else
        echo "Deleting the untagged version ${Id} of the image ${Image}."
      fi
      if [ "${DryRun}" = false ]; then
        bash "${Scripts}/retry.sh" gh api --method DELETE "orgs/${Owner}/packages/container/${Image}/versions/${Id}"
      fi
    fi
  done <<<"${Versions}"
done
