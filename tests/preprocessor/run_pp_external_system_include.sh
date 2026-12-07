#!/usr/bin/env bash
set -euo pipefail

BIN="${1:-./fisics}"
if [ ! -x "$BIN" ]; then
  echo "compiler binary not found at $BIN" >&2
  exit 1
fi

if ! command -v clang >/dev/null 2>&1; then
  echo "clang not found; skipping external preprocessor system include test."
  exit 0
fi

SRC="tests/preprocessor/external_system_include.c"
TMP_OUTPUT=$(mktemp)

FISICS_PREPROCESS=external \
FISICS_EXTERNAL_CPP=clang \
FISICS_EXTERNAL_CPP_ARGS="-E -P" \
DISABLE_CODEGEN=1 \
"$BIN" "$SRC" >"$TMP_OUTPUT" 2>&1 || {
  cat "$TMP_OUTPUT" >&2
  rm -f "$TMP_OUTPUT"
  exit 1
}

if ! grep -q "Semantic analysis: no issues found." "$TMP_OUTPUT"; then
  echo "Expected semantic analysis success for external preprocessing path" >&2
  cat "$TMP_OUTPUT" >&2
  rm -f "$TMP_OUTPUT"
  exit 1
fi

bin_path="$(cd "$(dirname "$BIN")" && pwd)/$(basename "$BIN")"
fixture=$(mktemp -d)
trap 'rm -rf "$fixture"; rm -f "$TMP_OUTPUT"' EXIT
cp "$SRC" "$fixture/@ordinary.c"
(cd "$fixture" && FISICS_PREPROCESS=external DISABLE_CODEGEN=1 "$bin_path" @ordinary.c) >"$TMP_OUTPUT" 2>&1
grep -q "Semantic analysis: no issues found." "$TMP_OUTPUT"
mkdir "$fixture/@headers"
printf 'typedef int ordinary_number;\n' >"$fixture/@headers/number.h"
printf '#include <number.h>\nordinary_number item(void) { return 1; }\n' >"$fixture/hybrid.c"
cat >"$fixture/record-clang" <<'SH'
#!/bin/sh
for operand do last=$operand; done
printf '%s\n' "$last" >> "$CPP_OPERANDS"
exec clang "$@"
SH
chmod +x "$fixture/record-clang"
(cd "$fixture" && CPP_OPERANDS="$fixture/operands" FISICS_EXTERNAL_CPP="$fixture/record-clang" \
  DISABLE_CODEGEN=1 "$bin_path" --preprocess=hybrid -I @headers hybrid.c) >"$TMP_OUTPUT" 2>&1
grep -q "Semantic analysis: no issues found." "$TMP_OUTPUT"
python3 - "$fixture" <<'PYTEST'
import pathlib, sys
root = pathlib.Path(sys.argv[1]).resolve()
operands = (root / "operands").read_text().splitlines()
if not any(not p.startswith(("@", "-")) and (root / p).resolve() == root / "@headers/number.h"
           for p in operands):
    raise SystemExit(f"hybrid preprocessor did not receive an explicit header path: {operands}")
PYTEST
echo "external preprocessor system include test passed."
