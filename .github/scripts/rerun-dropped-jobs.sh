#!/bin/bash
# Re-runs one job that GitHub cancelled while it waited for a hosted runner, unless the branch has moved on.
# Usage: GH_TOKEN=<token> .github/scripts/rerun-dropped-jobs.sh <run id> <head repository> <head branch> <head commit>

set -euo pipefail

run=$1
headRepository=$2
headBranch=$3
headCommit=$4
repository="repos/${GITHUB_REPOSITORY}"

branchHead=$(gh api "repos/${headRepository}/branches/${headBranch}" --jq .commit.sha 2>/dev/null) || branchHead=""
if [ "${branchHead}" != "${headCommit}" ]; then
  echo "The run ${run} tested ${headCommit}. The branch ${headRepository}:${headBranch} has moved on or was deleted."
  exit 0
fi

# The last attempt of each job counts.
gh api --paginate --slurp "${repository}/actions/runs/${run}/jobs?filter=all" |
  jq --raw-output '[.[].jobs[]] | group_by(.name) | map(max_by(.run_attempt))[]
    | select(.conclusion == "cancelled" or .conclusion == "failure") | .id' >"${RUNNER_TEMP}/unsuccessful-jobs.txt"
while read -r job; do
  messages=$(gh api "${repository}/check-runs/${job}/annotations" --jq '.[].message')
  if [[ "${messages}" == *"was not acquired by Runner"* ]]; then
    echo "Re-running job ${job} of run ${run}"
    gh api --method POST "${repository}/actions/jobs/${job}/rerun"
    exit 0
  fi
done <"${RUNNER_TEMP}/unsuccessful-jobs.txt"
echo "GitHub placed every job of the run ${run} on a runner."
