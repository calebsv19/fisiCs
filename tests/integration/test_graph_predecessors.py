"""Check trust-policy transitions over the normal, compiler-produced graph fixtures."""
import copy
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys

compiler, manifest_path, directory = map(Path, sys.argv[1:])
compiler, manifest_path, directory = compiler.resolve(), manifest_path.resolve(), directory.resolve()
manifest = json.loads(manifest_path.read_text())
kind = 'physical' if 'units_metadata_paths' in manifest else 'hardware'
parent_key = 'semantic_project_graph_path' if kind == 'physical' else 'physical_project_graph_path'
parent = (manifest_path.parent / manifest[parent_key]).resolve()
test_manifest = manifest_path.with_name('predecessor-check.json')
output = directory / 'predecessor-check.output'
pins = Path(os.environ['FISICS_GRAPH_TRUST_DIR'])


def run(value, trust, diagnostic=None):
    test_manifest.write_text(json.dumps(value))
    output.write_text('prior output')
    result = subprocess.run([compiler, '--' + kind + '-project-manifest', test_manifest,
                             '--emit-' + kind + '-project-graph-json', output],
                            env=dict(os.environ, FISICS_GRAPH_TRUST_DIR=str(trust)),
                            text=True, capture_output=True)
    if diagnostic:
        assert result.returncode and diagnostic in result.stderr, result.stderr
        assert output.read_text() == 'prior output'
    else:
        assert result.returncode == 0, result.stderr
        return json.loads(output.read_text())


empty = directory / 'empty-pins'
empty.mkdir(exist_ok=True)
policy = copy.deepcopy(manifest)
if kind == 'physical':
    policy['source_evidence_policy'] = 'report_unverified'
    verified = run(policy, pins)['physical_contracts']
    imported = run(policy, empty)['physical_contracts']
    assert any(c['state'] == 'source_compatible' for c in verified)
    assert all(c['state'] != 'source_compatible' and c['evidence_origin'] != 'compiler_units_attachment'
               for c in imported)
else:
    run(policy, empty, 'requires source_compatible physical evidence')
    policy['physical_evidence_policy'] = 'allow_declared'
    assert all(b['physical_evidence_state'] == 'source_unverified' for b in run(policy, empty)['signal_bindings'])

# Find the admission boundary of this same valid graph. The accepted output
# must remain byte-identical as the operator reduces the work allowance.
expected = run(manifest, pins)
low, high = 0, 1
while True:
    os.environ['FISICS_GRAPH_JOIN_LIMIT'] = str(high)
    try:
        actual = run(manifest, pins)
    except AssertionError as error:
        assert 'join work limit exceeded' in str(error), error
        low, high = high, high * 2
        assert high <= 64 * 1024 * 1024
    else:
        assert actual == expected
        break
while high - low > 1:
    mid = (high + low) // 2
    os.environ['FISICS_GRAPH_JOIN_LIMIT'] = str(mid)
    try:
        actual = run(manifest, pins)
    except AssertionError as error:
        assert 'join work limit exceeded' in str(error), error
        low = mid
    else:
        assert actual == expected
        high = mid
os.environ['FISICS_GRAPH_JOIN_LIMIT'] = str(low)
run(manifest, pins, 'join work limit exceeded')
os.environ['FISICS_GRAPH_JOIN_LIMIT'] = str(high)
assert run(manifest, pins) == expected
os.environ.pop('FISICS_GRAPH_JOIN_LIMIT')
print(f'{kind} fixture work admission boundary: {high}')
# The producer already pinned these bytes. Even insignificant serialization drift is stale.
saved = parent.read_bytes()
try:
    parent.write_bytes(saved + b'\n')
    run(policy, pins, 'mismatched independent predecessor digest')
finally:
    parent.write_bytes(saved)
if kind == 'hardware':
    # A genuine physical graph can itself carry lower-trust inputs. An
    # authenticated handoff must preserve the producer's weaker conclusion.
    sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))
    from graph_predecessor import pin
    lower = directory / 'lower-trust.graph.json'
    subprocess.run([compiler, '--physical-project-manifest', parent.parent / 'physical.manifest.json',
                    '--emit-physical-project-graph-json', lower],
                   env=dict(os.environ, FISICS_GRAPH_TRUST_DIR=str(empty)), check=True)
    pin(pins, lower, hashlib.sha256(lower.read_bytes()).hexdigest())
    policy[parent_key] = str(lower)
    policy['physical_evidence_policy'] = 'require_source_compatible'
    run(policy, pins, 'requires source_compatible physical evidence')
    policy['physical_evidence_policy'] = 'allow_declared'
    assert all(b['physical_evidence_state'] == 'source_unverified' for b in run(policy, pins)['signal_bindings'])
    graph = json.loads(saved)
    contract = next(c for c in graph['physical_contracts'] if c['state'] == 'source_compatible')
    contract['binding_index'] = None
    variant = directory / 'missing-attachment.graph.json'
    variant.write_text(json.dumps(graph))
    policy[parent_key] = str(variant)
    run(policy, empty, 'inconsistent quantity or evidence')
print(kind + ' independent predecessor verification passed')
