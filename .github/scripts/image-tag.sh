#!/bin/bash
# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

# Prints a tag that hashes the files of an image and the tag of its parent, so a change of either one leads to a new image.
# Usage: bash .github/scripts/image-tag.sh <image> [<Git reference, HEAD by default>]

set -euo pipefail

Reference="${2:-HEAD}"
Root="$(dirname "$0")/../.."
Entry=$(git -C "${Root}" show "${Reference}:.github/images.txt" | grep -E "^$1 " || true)
if [ -z "${Entry}" ]; then
  echo "::error::Terminated because the image $1 cannot be found in .github/images.txt of ${Reference}. Add a line with its parent and its files" >&2
  exit 2
fi
read -r _ Parent Files <<<"${Entry}"
read -r -a Files <<<"${Files}"

Hash=$({
  if [ "${Parent}" != - ]; then
    bash "$0" "${Parent}" "${Reference}"
  fi
  git -C "${Root}" ls-tree -r "${Reference}" -- "${Files[@]}"
} | sha256sum | cut -c1-16)
echo "sources-${Hash}"
