#!/usr/bin/env bash
set -euo pipefail

# Check inputs before copying and check the staged tree before hashing it.
for root in "$@"; do
  invalid=$(find "$root" ! -type d ! -type f -print -quit)
  if [[ -n "$invalid" ]]; then
    echo "release error: unsupported staged member: $invalid" >&2
    exit 1
  fi
done
