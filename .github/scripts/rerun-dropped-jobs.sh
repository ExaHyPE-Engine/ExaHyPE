#!/bin/bash
# Re-runs the unsuccessful jobs of a run once GitHub dropped one of them.
# Usage: GH_TOKEN=<token> .github/scripts/rerun-dropped-jobs.sh <run id> <event> <head repository> <head branch> <head commit>
# SUMMARY_JOBS lists the jobs that only collect the results of other jobs, separated by commas.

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
  # retry.sh exits with status 2 for a deleted branch.
  BranchHead=$(bash "${Scripts}/retry.sh" gh api "repos/${HeadRepository}/branches/${HeadBranch}" \
    --jq .commit.sha) || [ $? -eq 2 ]
  if [ "${BranchHead}" != "${HeadCommit}" ]; then
    echo "The run ${Run} tested the commit ${HeadCommit}."
    echo "The branch ${HeadRepository}:${HeadBranch} has moved on or was deleted."
    exit 0
  fi
fi

bash "${Scripts}/retry.sh" gh api --paginate --slurp "${Repository}/actions/runs/${Run}/jobs?filter=all&per_page=30" |
  jq --raw-output '[.[].jobs[]] | group_by(.name)[] | ([.[].completed_at] | unique | length | tostring) as $Runs
    | max_by(.run_attempt) as $Latest
    | (map(select(.completed_at == $Latest.completed_at)) | min_by(.run_attempt)) as $First
    | ($Latest.name | split(" / ")) as $Parts
    | [range($Parts | length) as $Index
      | select($Index == ($Parts | length) - 1 or ($Parts[$Index + 1] | startswith($Parts[$Index]) | not))
      | $Parts[$Index]] as $Label
    | $Latest | select(.conclusion == "cancelled" or .conclusion == "failure")
    | "\(.id) \($Runs) \($First.id) \(.conclusion) \($Label | join(" / "))"' \
    >"${RUNNER_TEMP}/unsuccessful-jobs.txt"
declare -A Annotations=()
while read -r Job Runs First _ Name; do
  Annotations[${Job}]=$(bash "${Scripts}/retry.sh" gh api "${Repository}/check-runs/${First}/annotations" \
    --jq '.[].message')
  Message=$(grep -m 1 -i cancel <<<"${Annotations[${Job}]}" || true)
  if [ -n "${Message}" ]; then
    echo "The run ${Run} was cancelled. GitHub reported for the job \"${Name}\": \"${Message%.}\"."
    exit 0
  fi
done <"${RUNNER_TEMP}/unsuccessful-jobs.txt"
Reports=()
Stop=""
while read -r Job Runs _ Conclusion Name; do
  if [[ ",${SUMMARY_JOBS}," == *",${Name},"* ]]; then
    continue
  fi
  Dropped=$(grep -m 1 -F "was not acquired by Runner" <<<"${Annotations[${Job}]}" || true)
  BrokenOff=$(grep -m 1 -F -e "lost communication with the server" -e "Artifact download failed" \
    <<<"${Annotations[${Job}]}" || true)
  if [ -n "${Dropped}" ]; then
    Reports+=("GitHub reported for the job \"${Name}\": \"${Dropped%.}\".")
  elif [ -n "${BrokenOff}" ] && [ "${Runs}" -lt "${Attempts}" ]; then
    Reports+=("GitHub reported for the job \"${Name}\": \"${BrokenOff%.}\".")
  elif [ -n "${BrokenOff}" ]; then
    Stop="The job \"${Name}\" of the run ${Run} failed ${Runs} times on GitHub's side."
    Stop+=" GitHub reported: \"${BrokenOff%.}\"."
    break
  elif [ "${Conclusion}" = failure ]; then
    Stop="The job \"${Name}\" of the run ${Run} failed in its own commands, such as a build or a test."
    break
  fi
done <"${RUNNER_TEMP}/unsuccessful-jobs.txt"
if [ -n "${Stop}" ]; then
  echo "${Stop}"
  echo "The Rerun leaves the run as it is."
  exit 0
fi
if [ "${#Reports[@]}" -eq 0 ]; then
  echo "The Rerun found nothing to re-run in the run ${Run}."
  exit 0
fi
echo "Re-running the unsuccessful jobs of the run ${Run}."
printf '%s\n' "${Reports[@]}"
bash "${Scripts}/retry.sh" gh api --method POST "${Repository}/actions/runs/${Run}/rerun-failed-jobs"
