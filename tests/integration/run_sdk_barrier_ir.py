#!/usr/bin/env python3
"""Prove the supported compiler barrier survives LLVM optimization."""
import argparse
import json
from pathlib import Path
import re
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--opt", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True)
    args = parser.parse_args()
    output = args.output_dir.resolve()
    output.mkdir(parents=True, exist_ok=False)
    source = Path(__file__).resolve().parents[1] / "final/cases/09__runtime_sdk_memory_barrier.c"
    command = [str(args.compiler.resolve()), "-std=gnu11", "--dump-ir", "-c", str(source), "-o", str(output / "barrier.o")]
    compiled = subprocess.run(command, capture_output=True, text=True, check=True)
    transcript = compiled.stdout + compiled.stderr
    ir = transcript[transcript.index("; ModuleID"):]
    (output / "input.ll").write_text(ir)
    subprocess.run([str(args.opt.resolve()), "-S", "-passes=default<O2>", str(output / "input.ll"), "-o", str(output / "optimized.ll")], check=True)
    optimized = (output / "optimized.ll").read_text()
    function = re.search(r'define[^\n]*@barrier\([^\n]*\).*?\n\}', optimized, re.S)
    assert function, "barrier function missing"
    body = function.group()
    assert 'asm sideeffect "", "~{memory}"' in body, body
    assert len(re.findall(r'load i32', body)) == 2, body
    (output / "result.json").write_text(json.dumps({"status": "pass", "compiler_command": command, "optimized_loads": 2, "memory_clobber_retained": True}, indent=2) + "\n")
    print("PASS optimized SDK compiler barrier")


if __name__ == "__main__":
    main()
