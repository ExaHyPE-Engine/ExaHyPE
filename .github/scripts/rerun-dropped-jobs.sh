#!/bin/bash
# Re-runs the unsuccessful jobs of a run once GitHub dropped one of them.
# Usage: GH_TOKEN=<token> .github/scripts/rerun-dropped-jobs.sh <run id> <head repository> <head branch> <head commit>
# SUMMARY_JOBS lists the jobs that only collect the results of other jobs, separated by commas.

set -euo pipefail

Run=$1
HeadRepository=$2
HeadBranch=$3
HeadCommit=$4
Repository="repos/${GITHUB_REPOSITORY}"
Scripts="$(dirname "$0")"
Attempts=3

: >"${RUNNER_TEMP}/jobs.json"
Page=1
while true; do
  Response=$(bash "${Scripts}/retry.sh" gh api \
    "${Repository}/actions/runs/${Run}/jobs?filter=all&per_page=30&page=${Page}")
  echo "${Response}" >>"${RUNNER_TEMP}/jobs.json"
  if [ "$(jq '.jobs | length' <<<"${Response}")" -lt 30 ]; then
    break
  fi
  Page=$((Page + 1))
done
jq --raw-output --slurp '[.[].jobs[]] | group_by(.name)[] | ([.[].completed_at] | unique | length | tostring) as $Runs
    | max_by(.run_attempt) as $Latest
    | (map(select(.completed_at == $Latest.completed_at)) | min_by(.run_attempt)) as $First
    | ($Latest.name | split(" / ")) as $Parts
    | [range($Parts | length) as $Index
      | select($Index == ($Parts | length) - 1 or ($Parts[$Index + 1] | startswith($Parts[$Index]) | not))
      | $Parts[$Index]] as $Label
    | $Latest | select(.conclusion == "cancelled" or .conclusion == "failure")
    | "\(.id) \($Runs) \($First.id) \(.conclusion) \($Label | join(" / "))"' \
    "${RUNNER_TEMP}/jobs.json" >"${RUNNER_TEMP}/unsuccessful-jobs.txt"
declare -A Annotations=()
Message=""
Cancelled=0
while read -r Job Runs First _ Name; do
  Annotations[${Job}]=$(bash "${Scripts}/retry.sh" gh api "${Repository}/check-runs/${First}/annotations" \
    --jq '.[].message')
  if [ -z "${Message}" ]; then
    Message=$(grep -m 1 -i cancel <<<"${Annotations[${Job}]}" || true)
    CancelledJob="${Name}"
  fi
  if [ -n "${Message}" ] && grep -q -x -F "${Message}" <<<"${Annotations[${Job}]}"; then
    Cancelled=$((Cancelled + 1))
  fi
done <"${RUNNER_TEMP}/unsuccessful-jobs.txt"
if [ "${Cancelled}" -eq 1 ]; then
  echo "Leaving the run ${Run} as it is because GitHub cancelled the job \"${CancelledJob}\" with the message" \
    "\"${Message%.}\"."
  exit 0
elif [ "${Cancelled}" -gt 1 ]; then
  echo "Leaving the run ${Run} as it is because GitHub cancelled it, according to the message \"${Message%.}\"" \
    "in ${Cancelled} of its jobs."
  exit 0
fi
Reports=()
Stop=""
while read -r Job Runs _ Conclusion Name; do
  if [[ ",${SUMMARY_JOBS}," == *",${Name},"* ]]; then
    continue
  fi
  Reason=$(grep -m 1 -F -e "was not acquired by Runner" -e "lost communication with the server" \
    -e "Artifact download failed" <<<"${Annotations[${Job}]}" || true)
  if [ -n "${Reason}" ] && [ "${Runs}" -lt "${Attempts}" ]; then
    Reports+=("Re-running the job \"${Name}\" because GitHub reported \"${Reason%.}\".")
  elif [ -n "${Reason}" ]; then
    Stop="the job \"${Name}\" has reached the limit of ${Attempts} attempts and GitHub reported \"${Reason%.}\""
    Stop+=" for the last one"
    break
  elif [ "${Conclusion}" = failure ]; then
    Stop="the job \"${Name}\" failed in its own commands, such as a build or a test"
    break
  fi
done <"${RUNNER_TEMP}/unsuccessful-jobs.txt"
if [ -n "${Stop}" ]; then
  echo "Leaving the run ${Run} as it is because ${Stop}."
  exit 0
fi
if [ "${#Reports[@]}" -eq 0 ]; then
  echo "Leaving the run ${Run} as it is because its unsuccessful jobs either only collect the results of other" \
    "jobs or were stopped by GitHub for an unknown reason."
  exit 0
fi
# A re-run of a superseded run would wait for the run of the newer commit and then test an outdated commit. The
# branch head is therefore read last, right before the request.
# retry.sh exits with status 2 for a deleted branch.
BranchHead=$(bash "${Scripts}/retry.sh" gh api "repos/${HeadRepository}/branches/${HeadBranch}" \
  --jq .commit.sha) || [ $? -eq 2 ]
if [ -z "${BranchHead}" ]; then
  echo "Leaving the run ${Run} as it is because the branch ${HeadRepository}:${HeadBranch} was deleted."
  exit 0
fi
if [ "${BranchHead}" != "${HeadCommit}" ]; then
  echo "Leaving the run ${Run} as it is because the branch ${HeadRepository}:${HeadBranch} has moved on from" \
    "the tested commit ${HeadCommit} to ${BranchHead}."
  exit 0
fi
echo "Re-running the unsuccessful jobs of the run ${Run}."
printf '%s\n' "${Reports[@]}"
bash "${Scripts}/retry.sh" gh api --method POST "${Repository}/actions/runs/${Run}/rerun-failed-jobs"
