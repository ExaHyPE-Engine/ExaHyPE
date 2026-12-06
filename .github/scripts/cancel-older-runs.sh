#!/bin/bash
# Force-cancels the unfinished CI runs of older pushes to the same pull request.
# Usage: GH_TOKEN=<token> .github/scripts/cancel-older-runs.sh <head repository> <head branch> <run number>

set -uo pipefail

headRepository=$1
headBranch=$2
runNumber=$3
repository="repos/${GITHUB_REPOSITORY}"

for status in requested queued pending waiting in_progress; do
  if ! runs=$(gh api -X GET --paginate "${repository}/actions/workflows/ci.yml/runs" -f event=pull_request \
    -f branch="${headBranch}" -f status="${status}" -f per_page=100 \
    --jq ".workflow_runs[] | select(.head_repository.full_name == \"${headRepository}\")
      | select(.run_number < ${runNumber}) | .id"); then
    echo "The runs with status ${status} cannot be listed."
    continue
  fi
  for run in ${runs}; do
    if gh api -X POST "${repository}/actions/runs/${run}/force-cancel" >/dev/null; then
      echo "Run ${run} is cancelled."
    else
      echo "Run ${run} keeps running."
    fi
  done
done
exit 0
