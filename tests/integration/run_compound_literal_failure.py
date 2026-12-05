#!/usr/bin/env python3
"""Failed compound lowering must neither succeed nor publish an output file."""
import argparse
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument("--compiler", required=True)
args = parser.parse_args()
compiler = str(Path(args.compiler).resolve())
with tempfile.TemporaryDirectory(prefix="compound-failure-") as directory:
    root = Path(directory)
    source = root / "failure.c"
    source.write_text("int main(void) { return (int){1,2}; }\n")
    for mode in ([], ["-c"]):
        for existing in (False, True):
            output = root / ("result.o" if mode else "result")
            sentinel = b"previous output must survive\n"
            if existing:
                output.write_bytes(sentinel)
            elif output.exists():
                output.unlink()
            result = subprocess.run([compiler, *mode, str(source), "-o", str(output)],
                                    capture_output=True, text=True, timeout=30)
            assert result.returncode != 0, result.stdout + result.stderr
            assert "LLVM code generation failed; output withheld" in result.stderr, result.stderr
            assert (output.read_bytes() == sentinel) if existing else not output.exists()
print("PASS compound failure: link/object refusal and prior-output preservation (4 cases)")
