"""Compare caller-owned units results against analyses in fresh processes."""
import csv
import difflib
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile


def run(sequence, **settings):
    env = dict(os.environ, FISICS_DIAG_DEDUP_GLOBAL="0", FISICS_PROFILE_MODE="off",
               FISICS_PROFILE="0", FISICS_PROFILE_STREAM="0")
    env.update(settings)
    output = subprocess.check_output([sys.argv[1], sequence], text=True, env=env)
    return "".join(re.findall(r"^BEGIN SNAPSHOT\n(.*?)^END SNAPSHOT\n", output, re.M | re.S))


def check(label, actual, expected):
    if actual != expected:
        diff = difflib.unified_diff(expected.splitlines(True), actual.splitlines(True),
                                    fromfile="isolated", tofile=label)
        raise SystemExit("".join(diff))


baseline = {variant: run(variant) for variant in "ABMS"}

for variant, unit in [("A", "meter"), ("B", "second"), ("M", "second")]:
    if f":{unit} " not in baseline[variant]:
        raise SystemExit(f"{variant} lacks the expected concrete unit {unit}")
for variant in "AB":
    if "\ndiag " in baseline[variant]:
        raise SystemExit(f"{variant} should be valid")
if "\ndiag 4103 2 8 " not in baseline["M"]:
    raise SystemExit("missing alias-read dimension mismatch")
if not any(line.startswith("diag ") and line.split()[2:4] == ["2", "2"]
           for line in baseline["S"].splitlines()):
    raise SystemExit("missing syntax error")

for sequence in ("ABA", "AMA", "ASA", "MAM", "SAS"):
    check(sequence, run(sequence), "".join(baseline[c] for c in sequence + sequence[0]))
    print(sequence, "matches fresh processes", flush=True)

check("overlap", run("overlap"), baseline["A"] + baseline["M"])
print("Overlapping units analyses match fresh processes")

check("parallel", run("parallel"), baseline["A"] + baseline["M"])
print("Concurrent cold-start analyses match fresh processes")

# The opt-in global deduplicator intentionally reports an identical error once
# across both callers. Either thread may receive it.
dedup = run("dedup", FISICS_DIAG_DEDUP_GLOBAL="1")
if dedup.count("\ndiag 4103 2 8 ") != 1 or dedup.count("6:sample ") != 2:
    raise SystemExit("concurrent deduplication lost a result or returned a duplicate")

with tempfile.TemporaryDirectory() as tmp:
    profile = Path(tmp) / "profile.csv"
    check("profiled parallel calls",
          run("parallel", FISICS_PROFILE_MODE="both", FISICS_PROFILE_PATH=str(profile)),
          baseline["A"] + baseline["M"])
    with profile.open() as stream:
        stages = [row["name"] for row in csv.DictReader(stream)]
    for stage in ("lex", "parse", "semantic"):
        if stages.count(stage) != 2:
            raise SystemExit(f"profile lost or duplicated {stage} timing")

print("Concurrent deduplication and profiling passed")
