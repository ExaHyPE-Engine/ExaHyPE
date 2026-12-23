#!/bin/bash
# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

# Fails with the reason why a group of jobs did not succeed, because GitHub counts skipped jobs as a success.
# Usage: bash .github/scripts/report-result.sh <group> <result>

set -euo pipefail

# Marking these messages with ::error:: would prevent a re-run because the Rerun workflow leaves a run alone when an error mentions a cancelled job.
case "$2" in
  failure)
    echo "Terminated because at least one job of the group $1 failed"
    ;;
  cancelled)
    echo "Terminated because at least one job of the group $1 was cancelled"
    ;;
  skipped)
    echo "Terminated because GitHub skipped the group $1 after a job that it needs, such as an image build, failed"
    ;;
  *)
    echo "Terminated because the group $1 ended with the result $2"
    ;;
esac
exit 1
