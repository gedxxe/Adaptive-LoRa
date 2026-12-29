#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
# A tag needs successful main-branch CI and Nightly runs for its exact commit.
set -eu

repository=${1:?usage: release_evidence.sh OWNER/REPO COMMIT}
commit=${2:?supply the full commit SHA}

check_run() {
    workflow=$1
    event_filter=$2
    run=$(gh api --method GET "repos/$repository/actions/workflows/$workflow/runs" \
        -f branch=main -f head_sha="$commit" -F per_page=100 \
        --jq "[.workflow_runs[] | select($event_filter)] | first | select(.) | [.id,.event,.conclusion] | @tsv")
    # Results are integers and fixed GitHub event/conclusion tokens.
    # shellcheck disable=SC2086
    set -- $run
    if [ "$#" -ne 3 ] || [ "$3" != success ]; then
        echo "$workflow requires successful main evidence at $commit (latest: ${run:-missing})" >&2
        return 1
    fi
    run_id=$1
    allowed_skip=false
    if [ "$workflow" = ci.yml ]; then
        # Dependency review runs only for pull requests, never on main pushes.
        allowed_skip='.name == "Dependency review" and .conclusion == "skipped"'
    fi
    valid=$(gh api "repos/$repository/actions/runs/$run_id/jobs?filter=latest&per_page=100" \
        --jq "(.total_count > 0 and .total_count == (.jobs | length)) and
              all(.jobs[]; .conclusion == \"success\" or ($allowed_skip))")
    if [ "$valid" != true ]; then
        echo "$workflow has missing or unsuccessful jobs in run $run_id" >&2
        return 1
    fi
    echo "$workflow: run $run_id ($2) passed for $commit"
}

check_run ci.yml '.event == "push"'
check_run nightly.yml '.event == "schedule" or .event == "workflow_dispatch"'
