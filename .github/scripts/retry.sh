#!/bin/bash
# Runs a command and repeats it once a minute for an hour until it succeeds. A command that reports a missing resource
# (not found or error 404) fails at once. With --stdin <variable>, every attempt reads the value of the variable as its
# input.
# Usage: .github/scripts/retry.sh [--stdin <variable>] <command> [<argument>...]

set -euo pipefail

input=""
if [ "$1" = --stdin ]; then
  input="${!2}"
  shift 2
fi
output=$(mktemp)
error=$(mktemp)
trap 'rm -f "${output}" "${error}"' EXIT
deadline=$((SECONDS + 3600))
until "$@" <<<"${input}" >"${output}" 2>"${error}"; do
  cat "${error}" >&2
  if grep -q -i -E 'not found|error: 404' "${error}"; then
    exit 1
  fi
  if [ "${SECONDS}" -ge "${deadline}" ]; then
    echo "The command $* failed for an hour." >&2
    exit 1
  fi
  echo "The command $* failed. The next attempt starts in a minute." >&2
  sleep 60
done
cat "${error}" >&2
cat "${output}"
