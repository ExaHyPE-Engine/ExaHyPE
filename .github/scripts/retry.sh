#!/bin/bash
# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

# Repeats a failed command once a minute for up to an hour, so a job survives a short outage of a service.
# Usage: bash .github/scripts/retry.sh [--stdin <variable>] <command> [<argument>...]

set -euo pipefail

Input=""
if [ "$1" = --stdin ]; then
  # Reads the input from a variable because the first attempt would empty a pipe.
  Input="${!2}"
  shift 2
fi
Output=$(mktemp)
Error=$(mktemp)
trap 'rm -f "${Output}" "${Error}"' EXIT
Deadline=$((SECONDS + 3600))
until "$@" <<<"${Input}" >"${Output}" 2>"${Error}"; do
  cat "${Error}" >&2
  if grep -q -i -E 'not found|error: 404' "${Error}"; then
    # Exits with a status of its own, so the caller can tell a missing resource from an outage.
    exit 2
  fi
  if [ "${SECONDS}" -ge "${Deadline}" ]; then
    # Changing the start of this message would switch off the automatic re-run after an outage because the Rerun workflow searches for these words.
    echo "::error::Terminated because the command $* failed for an hour" >&2
    exit 1
  fi
  echo "Retrying the failed command $* in a minute" >&2
  sleep 60
done
cat "${Error}" >&2
cat "${Output}"
