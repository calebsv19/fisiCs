#!/usr/bin/env bash
set -euo pipefail

BIN="${1:-./fisics}"

if [ ! -x "$BIN" ]; then
  echo "compiler binary not found at $BIN" >&2
  exit 1
fi

ROOT="$(mktemp -d "${TMPDIR:-/tmp}/fisics_manifest_execute.XXXXXX")"
trap 'rm -rf "$ROOT"' EXIT

mkdir -p "$ROOT/src" "$ROOT/include"
cat > "$ROOT/include/value.h" <<'EOF'
#define FISICS_MANIFEST_EXPECTED 17
EOF
cat > "$ROOT/src/main.c" <<'EOF'
#include "value.h"
int lib_value(void);
int main(void) { return lib_value() == FISICS_MANIFEST_EXPECTED ? 0 : 1; }
EOF
cat > "$ROOT/src/lib.c" <<'EOF'
#include "value.h"
int lib_value(void) { return FISICS_MANIFEST_EXPECTED; }
EOF

cat > "$ROOT/project.json" <<'EOF'
{
  "schema": "fisiCs.project",
  "version": 0,
  "name": "manifest_exec",
  "root": ".",
  "build_dir": "build/fisics",
  "defaults": {
    "standard": "c99",
    "include_dirs": ["include"],
    "defines": ["FISICS_MANIFEST_EXEC=1"],
    "overlays": []
  },
  "translation_units": [
    {"source": "src/main.c", "object": "build/fisics/main.o"},
    {"source": "src/lib.c"}
  ],
  "link": {
    "output": "build/fisics/manifest_exec",
    "libraries": [],
    "library_dirs": [],
    "args": []
  }
}
EOF

"$BIN" --build-manifest "$ROOT/project.json" >/dev/null

if [ ! -f "$ROOT/build/fisics/main.o" ]; then
  echo "manifest execution did not write explicit object" >&2
  exit 1
fi

if [ ! -f "$ROOT/build/fisics/lib.o" ]; then
  echo "manifest execution did not write derived object" >&2
  exit 1
fi

if [ ! -x "$ROOT/build/fisics/manifest_exec" ]; then
  echo "manifest execution did not write linked executable" >&2
  exit 1
fi

"$ROOT/build/fisics/manifest_exec"

cat > "$ROOT/object_only.json" <<'EOF'
{
  "schema": "fisiCs.project",
  "version": 0,
  "name": "manifest_object_only",
  "root": ".",
  "build_dir": "build/fisics_obj_only",
  "defaults": {
    "standard": "c99",
    "include_dirs": ["include"],
    "defines": [],
    "overlays": []
  },
  "translation_units": [
    {"source": "src/lib.c"}
  ]
}
EOF

"$BIN" --build-manifest "$ROOT/object_only.json" >/dev/null

if [ ! -f "$ROOT/build/fisics_obj_only/lib.o" ]; then
  echo "manifest object-only execution did not write derived object" >&2
  exit 1
fi

# Planning must finish before creating any object, including earlier valid units.
python3 - "$BIN" "$ROOT" <<'PYTEST'
import copy
import json
import os
from pathlib import Path
import subprocess
import sys

binary = Path(sys.argv[1]).resolve()
root = Path(sys.argv[2])
base = json.loads((root / "project.json").read_text())
base["build_dir"] = "build/validation"
base["translation_units"][0]["object"] = "build/validation/first.o"
base["link"]["output"] = "build/validation/program"
sentinel = root / "keep.txt"
sentinel.write_text("preserve")
for field, value, message in (
    ("root", "../", "invalid manifest root"),
    ("build_dir", ".", "invalid manifest build directory"),
    ("build_dir", ".git", "invalid manifest build directory"),
    ("object", "build/validation-extra/later.o", "invalid manifest object destination"),
    ("output", "keep.txt", "invalid manifest link destination"),
    ("args", ["--unsupported-fisics-option"], "unsupported manifest linker argument"),
):
    project = copy.deepcopy(base)
    if field == "object":
        project["translation_units"][1][field] = value
    elif field in ("output", "args"):
        project["link"][field] = value
    else:
        project[field] = value
    path = root / "validation.json"
    path.write_text(json.dumps(project))
    result = subprocess.run([binary, "--build-manifest", path], capture_output=True, text=True)
    if result.returncode == 0 or message not in result.stderr:
        raise SystemExit(f"{field}: expected {message!r}, got {result.stderr!r}")
    if (root / "build/validation").exists() or sentinel.read_text() != "preserve":
        raise SystemExit(f"{field}: rejected plan modified the workspace")

# Even a link whose target is inside the fixture must not become an output.
build = root / "build/validation"
build.mkdir()
for link_kind in ("symlink", "hardlink", "directory_link"):
    candidate = copy.deepcopy(base)
    alias = build / "alias"
    if link_kind == "symlink":
        alias.symlink_to(sentinel)
    elif link_kind == "hardlink":
        os.link(sentinel, alias)
    else:
        alias.symlink_to(build, target_is_directory=True)
    candidate["link"]["output"] = "build/validation/alias" + (
        "/program" if link_kind == "directory_link" else "")
    path.write_text(json.dumps(candidate))
    rejected = subprocess.run([binary, "--build-manifest", path], capture_output=True, text=True)
    if rejected.returncode == 0 or "invalid manifest link destination" not in rejected.stderr:
        raise SystemExit(f"{link_kind}: expected link destination rejection")
    if (build / "first.o").exists() or sentinel.read_text() != "preserve":
        raise SystemExit(f"{link_kind}: rejected link modified fixture")
    alias.unlink()
PYTEST

echo "build manifest execution test passed."
