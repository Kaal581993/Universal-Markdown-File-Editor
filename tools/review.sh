#!/usr/bin/env bash
set -euo pipefail
project_root=$(cd -- "$(dirname -- "$0")/.." && pwd)
mkdir -p "$project_root/review/snapshots"
for source_file in "$@"; do
    if [[ "$source_file" != /* ]]; then source_file="$project_root/$source_file"; fi
    snapshot_key=$(printf '%s' "$source_file" | sha256sum | cut -d ' ' -f 1)
    previous="$project_root/review/snapshots/$snapshot_key"
    {
        printf '\n[%s] SOURCE REVIEW: %s\n' "$(date -Is)" "$source_file"
        cat -- "$source_file"
        printf '\nINCREMENTAL DIFF: %s\n' "$source_file"
        baseline=/dev/null
        if [[ -f "$previous" ]]; then baseline="$previous"; fi
        diff -u --label "before: $source_file" --label "after: $source_file" "$baseline" "$source_file" || [[ $? == 1 ]]
    } | tee -a "$project_root/review/build-review.log"
    cp -- "$source_file" "$previous"
done
