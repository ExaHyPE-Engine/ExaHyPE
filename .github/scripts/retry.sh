#!/bin/bash
# Runs a command and repeats it once a minute for an hour until it succeeds. A command that reports a missing resource
# (not found or error 404) fails at once with status 2. With --stdin <variable>, every attempt reads the value of the
# variable as its input.
# Usage: .github/scripts/retry.sh [--stdin <variable>] <command> [<argument>...]

set -euo pipefail

Input=""
if [ "$1" = --stdin ]; then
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
    exit 2
  fi
  if [ "${SECONDS}" -ge "${Deadline}" ]; then
    echo "Giving up on the command $* after an hour of failed attempts." >&2
    exit 1
  fi
  echo "Retrying the failed command $* in a minute." >&2
  sleep 60
done
cat "${Error}" >&2
cat "${Output}"
