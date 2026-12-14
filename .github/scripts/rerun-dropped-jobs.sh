#!/bin/bash
# Re-runs one job that GitHub dropped.
# Usage: GH_TOKEN=<token> .github/scripts/rerun-dropped-jobs.sh <run id> <event> <head repository> <head branch> \
#   <head commit>

set -euo pipefail

Run=$1
Event=$2
HeadRepository=$3
HeadBranch=$4
HeadCommit=$5
Repository="repos/${GITHUB_REPOSITORY}"
Scripts="$(dirname "$0")"
Attempts=3

if [ "${Event}" = pull_request ]; then
  BranchHead=$(bash "${Scripts}/retry.sh" gh api "repos/${HeadRepository}/branches/${HeadBranch}" --jq .commit.sha \
    2>/dev/null) || BranchHead=""
  if [ "${BranchHead}" != "${HeadCommit}" ]; then
    echo "The run ${Run} tested ${HeadCommit}. The branch ${HeadRepository}:${HeadBranch} has moved on or was deleted."
    exit 0
  fi
fi

# A re-run copies the other jobs with their start times.
bash "${Scripts}/retry.sh" gh api --paginate --slurp "${Repository}/actions/runs/${Run}/jobs?filter=all" |
  jq --raw-output '[.[].jobs[]] | group_by(.name)[] | ([.[].started_at] | unique | length | tostring) as $Runs
    | max_by(.run_attempt) | select(.conclusion == "cancelled" or .conclusion == "failure") | "\(.id) \($Runs)"' \
    >"${RUNNER_TEMP}/unsuccessful-jobs.txt"
declare -A Annotations=()
while read -r Job Runs; do
  Annotations[${Job}]=$(bash "${Scripts}/retry.sh" gh api "${Repository}/check-runs/${Job}/annotations" \
    --jq '.[].message')
  if grep -q -i cancel <<<"${Annotations[${Job}]}"; then
    echo "A person, a newer run or the time limit cancelled the run ${Run}."
    exit 0
  fi
done <"${RUNNER_TEMP}/unsuccessful-jobs.txt"
while read -r Job Runs; do
  Message=""
  if [[ "${Annotations[${Job}]}" == *"was not acquired by Runner"* ]]; then
    Message="was not acquired by Runner"
  elif [[ "${Annotations[${Job}]}" == *"lost communication with the server"* ]] && [ "${Runs}" -lt "${Attempts}" ]; then
    Message="lost communication with the server"
  fi
  if [ -n "${Message}" ]; then
    echo "Re-running job ${Job} of run ${Run}: ${Message}"
    bash "${Scripts}/retry.sh" gh api --method POST "${Repository}/actions/jobs/${Job}/rerun"
    exit 0
  fi
done <"${RUNNER_TEMP}/unsuccessful-jobs.txt"
echo "Every unsuccessful job of the run ${Run} failed in its own steps or lost its runner ${Attempts} times."
