#!/usr/bin/env bash
set -euo pipefail

BIN="${1:-./fisics}"
SRC="tests/preprocessor/macro_recursion_depth.c"

if [ ! -x "$BIN" ]; then
  echo "compiler binary not found at $BIN" >&2
  exit 1
fi

TMP_OUTPUT=$(mktemp)
trap 'rm -f "$TMP_OUTPUT"' EXIT

# With default limit this should succeed.
"${BIN}" "$SRC" >"$TMP_OUTPUT"

# Now force a tiny expansion limit to trip the guard and expect failure.
if FISICS_MACRO_EXP_LIMIT=8 "${BIN}" "$SRC" >"$TMP_OUTPUT" 2>&1; then
  echo "expected depth guard failure when limit exceeded" >&2
  cat "$TMP_OUTPUT" >&2
  exit 1
fi

if FISICS_MACRO_WORK_BYTES=128 "$BIN" "$SRC" >"$TMP_OUTPUT" 2>&1; then
  echo "expected the reduced macro work budget to reject the fixture" >&2
  exit 1
fi
grep -Fq "macro expansion work budget exceeded" "$TMP_OUTPUT"
# Find the adjacent failing/passing byte counts for this ordinary fixture.
# Token storage sizes differ by target, so derive the boundary locally.
low=128
high=1048576
while (( high - low > 1 )); do
  middle=$(( (high + low) / 2 ))
  if FISICS_MACRO_WORK_BYTES="$middle" DISABLE_CODEGEN=1 "$BIN" "$SRC" >"$TMP_OUTPUT" 2>&1; then
    high=$middle
  else
    grep -Fq "macro expansion work budget exceeded" "$TMP_OUTPUT"
    low=$middle
  fi
done
FISICS_MACRO_WORK_BYTES="$high" DISABLE_CODEGEN=1 "$BIN" "$SRC" >"$TMP_OUTPUT" 2>&1
echo "preprocessor macro expansion depth and work budget tests passed."
