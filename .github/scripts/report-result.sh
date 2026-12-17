#!/bin/bash
# Fails with the reason why a group of jobs did not succeed.
# Usage: .github/scripts/report-result.sh <group> <result>

set -euo pipefail

case "$2" in
  failure)
    echo "Failing because at least one job of the group $1 failed."
    ;;
  cancelled)
    echo "Failing because at least one job of the group $1 was cancelled."
    ;;
  skipped)
    echo "Failing because GitHub skipped the group $1 after a job that it needs, such as an image build, failed."
    ;;
  *)
    echo "Failing because the group $1 ended with the result $2."
    ;;
esac
exit 1
