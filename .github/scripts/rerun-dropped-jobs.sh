#!/bin/bash
# Re-runs one job that failed on GitHub's side. GitHub cancels a job that it cannot place on a hosted runner. It
# fails a job when it loses contact with the job's runner. Each job runs at most three times. The script skips a run
# whose branch has moved on.
# Usage: GH_TOKEN=<token> .github/scripts/rerun-dropped-jobs.sh <run id> <head repository> <head branch> <head commit>

set -euo pipefail

Run=$1
HeadRepository=$2
HeadBranch=$3
HeadCommit=$4
Repository="repos/${GITHUB_REPOSITORY}"
Scripts="$(dirname "$0")"
Attempts=3
Messages=(
  "was not acquired by Runner"
  "lost communication with the server"
)

BranchHead=$(bash "${Scripts}/retry.sh" gh api "repos/${HeadRepository}/branches/${HeadBranch}" --jq .commit.sha \
  2>/dev/null) || BranchHead=""
if [ "${BranchHead}" != "${HeadCommit}" ]; then
  echo "The run ${Run} tested ${HeadCommit}. The branch ${HeadRepository}:${HeadBranch} has moved on or was deleted."
  exit 0
fi

# The last attempt of each job counts.
bash "${Scripts}/retry.sh" gh api --paginate --slurp "${Repository}/actions/runs/${Run}/jobs?filter=all" |
  jq --raw-output --argjson attempts "${Attempts}" '[.[].jobs[]] | group_by(.name)[] | select(length < $attempts)
    | max_by(.run_attempt) | select(.conclusion == "cancelled" or .conclusion == "failure") | .id' \
    >"${RUNNER_TEMP}/unsuccessful-jobs.txt"
while read -r Job; do
  Annotations=$(bash "${Scripts}/retry.sh" gh api "${Repository}/check-runs/${Job}/annotations" --jq '.[].message')
  for Message in "${Messages[@]}"; do
    if [[ "${Annotations}" == *"${Message}"* ]]; then
      echo "Re-running job ${Job} of run ${Run}: ${Message}"
      bash "${Scripts}/retry.sh" gh api --method POST "${Repository}/actions/jobs/${Job}/rerun"
      exit 0
    fi
  done
done <"${RUNNER_TEMP}/unsuccessful-jobs.txt"
echo "Every unsuccessful job of the run ${Run} failed in its own steps or ran ${Attempts} times."
