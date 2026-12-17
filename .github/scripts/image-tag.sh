#!/bin/bash
# Prints the source tag of an image. The tag hashes the files of the image in .github/images.txt and the tag of
# its parent at a Git reference.
# Usage: .github/scripts/image-tag.sh <image> [<Git reference, HEAD by default>]

set -euo pipefail

Reference="${2:-HEAD}"
Root="$(dirname "$0")/../.."
Entry=$(git -C "${Root}" show "${Reference}:.github/images.txt" | grep -E "^$1 " || true)
if [ -z "${Entry}" ]; then
  echo "Stopping because .github/images.txt of ${Reference} lacks the image $1." >&2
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
