#!/usr/bin/env bash
# Runs every example workload and compares the output with tests/expected/.
# Expected files are named <workload>_q<quantum>.txt.
# The simulator runs in real time (1 time unit = 1 second), so the tests run
# in parallel; the whole suite takes about as long as the longest workload.

set -u

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BIN="$ROOT/scheduler"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

if [ ! -x "$BIN" ]; then
    echo "Binary not found - run 'make' first." >&2
    exit 1
fi

names=()
for expected in "$ROOT"/tests/expected/*_q*.txt; do
    file="$(basename "$expected" .txt)"
    workload="${file%_q*}"
    quantum="${file##*_q}"
    "$BIN" CPU-Scheduler "$ROOT/examples/$workload.csv" "$quantum" > "$TMP/$file.txt" 2>&1 &
    names+=("$file")
done

echo "Running ${#names[@]} workloads in parallel (real-time simulation)..."
wait

failed=0
for file in "${names[@]}"; do
    if diff -u "$ROOT/tests/expected/$file.txt" "$TMP/$file.txt" > "$TMP/$file.diff"; then
        echo "PASS  $file"
    else
        echo "FAIL  $file"
        cat "$TMP/$file.diff"
        failed=1
    fi
done

exit "$failed"
