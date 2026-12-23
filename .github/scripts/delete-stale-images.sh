#!/bin/bash
# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

# Deletes every image version that is neither latest, nor a release, nor in use, because the registry keeps all versions forever.
# Usage: GH_TOKEN=<token> bash .github/scripts/delete-stale-images.sh [--dry-run]

set -euo pipefail

DryRun=false
if [ "${1:-}" = --dry-run ]; then
  DryRun=true
fi
Owner="${GITHUB_REPOSITORY_OWNER}"
Repository="repos/${GITHUB_REPOSITORY}"
Scripts="$(dirname "$0")"
Images=$(grep -vE '^#|^$' .github/images.txt | awk '{print $1}')

counted() {
  if [ "$1" -eq 1 ]; then
    echo "$1 $2"
  else
    echo "$1 $2s"
  fi
}

echo "Keeping every image version that has the tag latest or a tag that a branch, an open pull request or a running CI run uses, and deleting all other versions"
if [ "${DryRun}" = true ]; then
  echo "Listing the versions that a run without --dry-run would delete"
fi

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
    --jq 'if .status == "in_progress"
      then error("Waiting until the job Image Tags of the run \(.run_id) has written its image tags")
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
  # Accepts the status 2 of a missing image because a new image reaches the registry only after its first build.
  Versions=$(bash "${Scripts}/retry.sh" gh api --paginate "orgs/${Owner}/packages/container/${Image}/versions" \
    --jq '.[] | [.id, (.metadata.container.tags | join(","))] | @tsv') || [ $? -eq 2 ]
  Kept=0
  Deleted=0
  while IFS=$'\t' read -r Id Tags; do
    if [ -z "${Id}" ]; then
      continue
    fi
    Keep=false
    for Tag in ${Tags//,/ }; do
      if [ "${Tag}" = latest ] || [ -n "${Used[${Image}:${Tag}]:-}" ]; then
        Keep=true
      elif [[ "${Tag}" =~ ^[0-9]{4}\.[0-9]+\.[0-9]+(-rc[0-9]+)?$ ]]; then
        Keep=true
      fi
    done
    if [ "${Keep}" = true ]; then
      Kept=$((Kept + 1))
    else
      Deleted=$((Deleted + 1))
      if [ -n "${Tags}" ]; then
        echo "Deleting the version ${Id} of the image ${Image}, tagged ${Tags//,/, }"
      else
        echo "Deleting the untagged version ${Id} of the image ${Image}"
      fi
      if [ "${DryRun}" = false ]; then
        bash "${Scripts}/retry.sh" gh api --method DELETE "orgs/${Owner}/packages/container/${Image}/versions/${Id}"
      fi
    fi
  done <<<"${Versions}"
  echo "Keeping $(counted "${Kept}" version) of the image ${Image} and deleting ${Deleted}"
done
