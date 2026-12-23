#!/bin/bash
# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

# Re-runs the unsuccessful jobs of a run unless a build, a test or another command of this repository failed, because a re-run could hide a real defect.
# Usage: GH_TOKEN=<token> SUMMARY_JOBS=<job>,<job> bash .github/scripts/rerun-dropped-jobs.sh <run id> <run attempt> <head repository> <head branch> <head commit>

set -euo pipefail

Run=$1
RunAttempt=$2
HeadRepository=$3
HeadBranch=$4
HeadCommit=$5
Repository="repos/${GITHUB_REPOSITORY}"
Scripts="$(dirname "$0")"
AttemptsOfJob=3
AttemptsOfRun=5

if [ "${RunAttempt}" -ge "${AttemptsOfRun}" ]; then
  echo "Leaving the run ${Run} as it is because it has reached the limit of ${AttemptsOfRun} attempts"
  exit 0
fi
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
# Recognises the steps of GitHub by their default names, so a step with another name counts as a repository command.
jq --raw-output --slurp '[.[].jobs[]] | group_by(.name)[] | ([.[].completed_at] | unique | length | tostring) as $Runs
    | max_by(.run_attempt) as $Latest
    | (map(select(.completed_at == $Latest.completed_at)) | min_by(.run_attempt)) as $First
    | ($Latest.name | split(" / ")) as $Parts
    | [range($Parts | length) as $Index
      | select($Index == ($Parts | length) - 1 or ($Parts[$Index + 1] | startswith($Parts[$Index]) | not))
      | $Parts[$Index]] as $Label
    | any($First.steps[]?; (.conclusion == "cancelled" or .conclusion == "failure")
      and (.name | test("^(Set up job$|(Post )?Run actions/)") | not)) as $CommandFailed
    | $Latest | select(.conclusion == "cancelled" or .conclusion == "failure")
    | "\(.id) \($Runs) \($First.id) \($CommandFailed) \($Label | join(" / "))"' \
    "${RUNNER_TEMP}/jobs.json" >"${RUNNER_TEMP}/unsuccessful-jobs.txt"
declare -A Reasons=()
Message=""
Cancelled=0
while read -r Job Runs First _ Name; do
  Reasons[${Job}]=$(bash "${Scripts}/retry.sh" gh api "${Repository}/check-runs/${First}/annotations" \
    --jq 'map(select(.annotation_level == "failure")) | min_by(.start_line).message // ""')
  if [ -z "${Message}" ] && [[ "${Reasons[${Job}],,}" == *cancel* ]]; then
    Message="${Reasons[${Job}]}"
    CancelledJob="${Name}"
  fi
  if [ -n "${Message}" ] && [ "${Reasons[${Job}]}" = "${Message}" ]; then
    Cancelled=$((Cancelled + 1))
  fi
done <"${RUNNER_TEMP}/unsuccessful-jobs.txt"
if [ "${Cancelled}" -eq 1 ]; then
  echo "Leaving the run ${Run} as it is because GitHub cancelled the job \"${CancelledJob}\" with the message \"${Message%.}\""
  exit 0
elif [ "${Cancelled}" -gt 1 ]; then
  echo "Leaving the run ${Run} as it is because GitHub cancelled it, according to the message \"${Message%.}\" in ${Cancelled} of its jobs"
  exit 0
fi
Reports=()
Stop=""
while read -r Job Runs _ CommandFailed Name; do
  if [[ ",${SUMMARY_JOBS}," == *",${Name},"* ]]; then
    # Skips the jobs that collect the results of other jobs because they fail whenever another job fails.
    continue
  fi
  Reason="${Reasons[${Job}]}"
  if [ "${CommandFailed}" = true ] && [[ "${Reason}" != "Terminated because the command "* ]]; then
    Stop="a build, a test or another command of this repository failed in the job \"${Name}\" with the message \"${Reason%.}\""
    break
  elif [ -n "${Reason}" ] && [ "${Runs}" -lt "${AttemptsOfJob}" ]; then
    Reports+=("Re-running the job \"${Name}\" because GitHub reported \"${Reason%.}\"")
  elif [ -n "${Reason}" ]; then
    Stop="the job \"${Name}\" has reached the limit of ${AttemptsOfJob} attempts and GitHub reported \"${Reason%.}\" for the last one"
    break
  fi
done <"${RUNNER_TEMP}/unsuccessful-jobs.txt"
if [ -n "${Stop}" ]; then
  echo "Leaving the run ${Run} as it is because ${Stop}"
  exit 0
fi
if [ "${#Reports[@]}" -eq 0 ]; then
  echo "Leaving the run ${Run} as it is because its unsuccessful jobs either only collect the results of other jobs or were stopped by GitHub for an unknown reason"
  exit 0
fi
# Reads the branch head right before the request because a newer commit may arrive at any time and a re-run would then test an outdated one.
# Accepts the status 2 of a deleted branch, so the next check can report it.
BranchHead=$(bash "${Scripts}/retry.sh" gh api "repos/${HeadRepository}/branches/${HeadBranch}" \
  --jq .commit.sha) || [ $? -eq 2 ]
if [ -z "${BranchHead}" ]; then
  echo "Leaving the run ${Run} as it is because the branch ${HeadRepository}:${HeadBranch} was deleted"
  exit 0
fi
if [ "${BranchHead}" != "${HeadCommit}" ]; then
  echo "Leaving the run ${Run} as it is because the branch ${HeadRepository}:${HeadBranch} has moved on from the tested commit ${HeadCommit} to ${BranchHead}"
  exit 0
fi
echo "Re-running the unsuccessful jobs of the run ${Run}"
printf '%s\n' "${Reports[@]}"
bash "${Scripts}/retry.sh" gh api --method POST "${Repository}/actions/runs/${Run}/rerun-failed-jobs" >/dev/null
