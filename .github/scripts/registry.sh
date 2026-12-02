#!/bin/bash
# Runs docker with the given arguments and repeats a failed call after 15, 30, 60 and 120 seconds. The registry
# ghcr.io drops a connection at times. The argument login logs in to ghcr.io as GITHUB_ACTOR with GHCR_TOKEN.
# Usage: GHCR_TOKEN=<token> .github/scripts/registry.sh login | <docker arguments>...

set -euo pipefail

if [ "$#" -eq 0 ]; then
  echo "Usage: $0 login | <docker arguments>..." >&2
  exit 2
fi

Attempts=5
pause=15
for attempt in $(seq "${Attempts}"); do
  if [ "$1" = login ]; then
    if docker login ghcr.io --username "${GITHUB_ACTOR}" --password-stdin <<<"${GHCR_TOKEN}" >/dev/null; then
      exit 0
    fi
  elif docker "$@"; then
    exit 0
  fi
  if [ "${attempt}" -lt "${Attempts}" ]; then
    echo "Docker $1 failed in attempt ${attempt} of ${Attempts}. The next attempt starts in ${pause} seconds." >&2
    sleep "${pause}"
    pause=$((pause * 2))
  fi
done
exit 1
