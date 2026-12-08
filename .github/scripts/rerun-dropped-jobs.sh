#!/bin/bash
# Re-runs one job that failed on GitHub's side. GitHub cancels a job that it cannot place on a hosted runner. It
# fails a job when it loses contact with the job's runner. Each job runs at most three times. The script skips a run
# whose branch has moved on.
# Usage: GH_TOKEN=<token> .github/scripts/rerun-dropped-jobs.sh <run id> <head repository> <head branch> <head commit>

set -euo pipefail

run=$1
headRepository=$2
headBranch=$3
headCommit=$4
repository="repos/${GITHUB_REPOSITORY}"
scripts="$(dirname "$0")"
attempts=3
messages=(
  "was not acquired by Runner"
  "lost communication with the server"
)

branchHead=$(bash "${scripts}/retry.sh" gh api "repos/${headRepository}/branches/${headBranch}" --jq .commit.sha \
  2>/dev/null) || branchHead=""
if [ "${branchHead}" != "${headCommit}" ]; then
  echo "The run ${run} tested ${headCommit}. The branch ${headRepository}:${headBranch} has moved on or was deleted."
  exit 0
fi

# The last attempt of each job counts.
bash "${scripts}/retry.sh" gh api --paginate --slurp "${repository}/actions/runs/${run}/jobs?filter=all" |
  jq --raw-output --argjson attempts "${attempts}" '[.[].jobs[]] | group_by(.name)[] | select(length < $attempts)
    | max_by(.run_attempt) | select(.conclusion == "cancelled" or .conclusion == "failure") | .id' \
    >"${RUNNER_TEMP}/unsuccessful-jobs.txt"
while read -r job; do
  annotations=$(bash "${scripts}/retry.sh" gh api "${repository}/check-runs/${job}/annotations" --jq '.[].message')
  for message in "${messages[@]}"; do
    if [[ "${annotations}" == *"${message}"* ]]; then
      echo "Re-running job ${job} of run ${run}: ${message}"
      bash "${scripts}/retry.sh" gh api --method POST "${repository}/actions/jobs/${job}/rerun"
      exit 0
    fi
  done
done <"${RUNNER_TEMP}/unsuccessful-jobs.txt"
echo "Every unsuccessful job of the run ${run} failed in its own steps or ran ${attempts} times."
