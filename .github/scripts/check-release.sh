#!/bin/bash
# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

# Checks that a release tag is v<YEAR>.<MONTH>.<PATCH>, or v<YEAR>.<MONTH>.<PATCH>-rc<N> for a release candidate,
# and that the tagged commit is on the branch main. The version and date-released in CITATION.cff must match a
# release, but not a release candidate.
# Usage: .github/scripts/check-release.sh <tag>

set -euo pipefail

Tag="$1"
Root="$(dirname "$0")/../.."
Scripts="$(dirname "$0")"
Failed=false

if ! [[ "${Tag}" =~ ^v[0-9]{4}\.([1-9]|1[0-2])\.(0|[1-9][0-9]*)(-rc[1-9][0-9]*)?$ ]]; then
  echo "The tag ${Tag} is neither v<YEAR>.<MONTH>.<PATCH> nor v<YEAR>.<MONTH>.<PATCH>-rc<N>, e.g. v2027.1.0."
  exit 1
fi
Version="${Tag#v}"

if [[ "${Version}" != *-rc* ]]; then
  Citation=$(sed -n -E 's/^version:[[:space:]]*"?([^"[:space:]]+)"?[[:space:]]*$/\1/p' "${Root}/CITATION.cff")
  if [ "${Citation}" != "${Version}" ]; then
    echo "CITATION.cff gives the version '${Citation}', but the tag is ${Tag}."
    Failed=true
  fi
  if ! grep -q -E '^date-released:[[:space:]]*"?[0-9]{4}-[0-9]{2}-[0-9]{2}"?[[:space:]]*$' "${Root}/CITATION.cff"; then
    echo "CITATION.cff gives no date-released YYYY-MM-DD."
    Failed=true
  fi
fi

bash "${Scripts}/retry.sh" git -C "${Root}" fetch --quiet origin main
if ! git -C "${Root}" merge-base --is-ancestor HEAD FETCH_HEAD; then
  echo "The tag ${Tag} points to a commit that is not on the branch main."
  Failed=true
fi

if [ "${Failed}" = true ]; then
  exit 1
fi
echo "The tag ${Tag} is a valid release tag on main."
