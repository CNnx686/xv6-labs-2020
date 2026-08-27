#!/usr/bin/env bash
set -euo pipefail

repo_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
output_file="$(mktemp)"
trap 'rm -f "$output_file"' EXIT

# Build outside the time limit. QEMU remains interactive after boot, so the
# shell banner, rather than timeout's exit status, is the success condition.
make -C "$repo_dir" fs.img >/dev/null
timeout 8s make -C "$repo_dir" qemu >"$output_file" 2>&1 || true

if ! grep -q 'init: starting sh' "$output_file"; then
  cat "$output_file"
  echo 'FAIL: xv6 did not reach the shell prompt.' >&2
  exit 1
fi

echo 'PASS: xv6 reached the shell prompt.'
