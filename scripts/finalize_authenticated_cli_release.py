#!/usr/bin/env python3
"""Finalize and independently verify authenticated fisiCs CLI release evidence."""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import subprocess
import tarfile
import tempfile
import zipfile
from pathlib import Path
from uuid import UUID


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for block in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def require_command(argv: list[str], label: str, *, read_stderr: bool = False) -> str:
    result = subprocess.run(argv, text=True, capture_output=True, check=False)
    if result.returncode:
        raise SystemExit(f"ERROR: {label} failed")
    return result.stderr if read_stderr else result.stdout


def read_json_object(path: Path, label: str) -> dict[str, object]:
    try:
        value = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        raise SystemExit(f"ERROR: cannot read {label}: {exc}") from exc
    if not isinstance(value, dict):
        raise SystemExit(f"ERROR: {label} is not a JSON object")
    return value


def submission_id_from_response(path: Path) -> str:
    response = read_json_object(path, "notarization response")
    if response.get("status") != "Accepted":
        raise SystemExit("ERROR: notarization response is not Accepted")
    raw_submission_id = response.get("id")
    if not isinstance(raw_submission_id, str):
        raise SystemExit("ERROR: notarization response has no submission ID")
    try:
        submission_id = str(UUID(raw_submission_id))
    except ValueError as exc:
        raise SystemExit("ERROR: notarization response has an invalid submission ID") from exc
    if raw_submission_id != submission_id:
        raise SystemExit("ERROR: notarization response has a non-canonical submission ID")
    return submission_id


def verified_notary_submission(
    response_path: Path, archive: Path, keychain_profile: str,
) -> tuple[str, str]:
    submission_id = submission_id_from_response(response_path)
    if not keychain_profile:
        raise SystemExit("ERROR: a notarytool keychain profile is required")
    # Use the same launcher as submission. The credential host may prepend
    # its xcrun wrapper to select the keychain bound to this release.
    try:
        output = require_command(
            ["xcrun", "notarytool", "log", submission_id,
             "--keychain-profile", keychain_profile],
            "trusted Apple notarization log query",
        )
        notary_log = json.loads(output)
    except (OSError, ValueError) as exc:
        raise SystemExit("ERROR: cannot read trusted Apple notarization log") from exc
    if not isinstance(notary_log, dict):
        raise SystemExit("ERROR: trusted Apple notarization log is not a JSON object")

    if notary_log.get("jobId") != submission_id:
        raise SystemExit("ERROR: trusted notarization log has a different submission ID")
    if notary_log.get("status") != "Accepted":
        raise SystemExit("ERROR: trusted notarization log is not Accepted")
    trusted_sha = notary_log.get("sha256")
    if not isinstance(trusted_sha, str) or not re.fullmatch(r"[0-9a-fA-F]{64}", trusted_sha):
        raise SystemExit("ERROR: trusted notarization log has no archive SHA-256")
    archive_sha = sha256(archive)
    if trusted_sha.lower() != archive_sha:
        raise SystemExit("ERROR: trusted notarization log does not bind the release ZIP")
    archive_filename = notary_log.get("archiveFilename")
    if archive_filename != archive.name:
        raise SystemExit("ERROR: trusted notarization log names a different release ZIP")
    return submission_id, archive_sha


def read_checksum(path: Path, artifact: Path) -> str:
    fields = path.read_text(encoding="utf-8").split()
    if len(fields) < 2 or fields[0] != sha256(artifact) or Path(fields[-1]).name != artifact.name:
        raise SystemExit(f"ERROR: checksum does not bind {artifact.name}")
    return fields[0]


def extract_binary(artifact: Path, destination: Path, kind: str) -> Path:
    if kind == "zip":
        with zipfile.ZipFile(artifact) as archive:
            archive.extractall(destination)
    else:
        with tarfile.open(artifact, "r:gz") as archive:
            archive.extractall(destination, filter="data")
    binaries = sorted(destination.glob("*/bin/fisics"))
    if len(binaries) != 1 or not binaries[0].is_file():
        raise SystemExit(f"ERROR: {artifact.name} does not contain exactly one fisiCs CLI")
    binaries[0].chmod(binaries[0].stat().st_mode | 0o111)
    return binaries[0]


def signature_identity(binary: Path) -> tuple[str, str]:
    require_command(
        ["/usr/bin/codesign", "--verify", "--deep", "--strict", "--verbose=4", str(binary)],
        "strict Developer ID signature verification",
    )
    details = require_command(
        ["/usr/bin/codesign", "-d", "--verbose=4", str(binary)],
        "Developer ID signature readback",
        read_stderr=True,  # codesign -d writes its display output to stderr.
    )
    fields: dict[str, str] = {}
    authorities: list[str] = []
    for line in details.splitlines():
        if "=" not in line:
            continue
        key, value = line.split("=", 1)
        if key == "Authority":
            authorities.append(value)
        else:
            fields[key] = value
    identity = next(
        (value for value in authorities if value.startswith("Developer ID Application: ")),
        "",
    )
    team_id = fields.get("TeamIdentifier", "")
    if not identity or not team_id or team_id == "not set":
        raise SystemExit("ERROR: CLI is not signed by a Developer ID Application identity")
    return identity, team_id


def parse_manifest(path: Path) -> dict[str, str]:
    fields: dict[str, str] = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        if "=" in line:
            key, value = line.split("=", 1)
            fields[key] = value
    return fields


def manifest_text(
    *, artifact: Path, artifact_sha: str, fmt: str, version: str, platform: str,
    arch: str, channel: str, identity: str, team_id: str, submission_id: str,
) -> str:
    return "\n".join(
        [
            "product=fisiCs",
            "program=fisiCs",
            f"version={version}",
            f"channel={channel}",
            f"platform={platform}",
            f"arch={arch}",
            f"format={fmt}",
            "signed=1",
            "notarized=1",
            "stapling=not_applicable",
            f"artifact={artifact.name}",
            f"sha256={artifact_sha}",
            f"developer_id_identity={identity}",
            f"team_id={team_id}",
            "notary_status=Accepted",
            f"notary_submission_id={submission_id}",
            "",
        ]
    )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--verify-only", action="store_true")
    parser.add_argument("--stage-dir", type=Path, required=True)
    parser.add_argument("--zip", type=Path, required=True)
    parser.add_argument("--tar-gz", type=Path, required=True)
    parser.add_argument("--zip-checksum", type=Path, required=True)
    parser.add_argument("--tar-gz-checksum", type=Path, required=True)
    parser.add_argument("--zip-manifest", type=Path, required=True)
    parser.add_argument("--tar-gz-manifest", type=Path, required=True)
    parser.add_argument("--compat-manifest", type=Path, required=True)
    parser.add_argument("--notary-json", type=Path, required=True)
    parser.add_argument("--expected-team-id", required=True)
    parser.add_argument("--notary-profile", required=True)
    parser.add_argument("--version", required=True)
    parser.add_argument("--platform", required=True)
    parser.add_argument("--arch", required=True)
    parser.add_argument("--channel", required=True)
    args = parser.parse_args()

    stage_binary = args.stage_dir / "bin/fisics"
    submission_id, notarized_zip_sha = verified_notary_submission(
        args.notary_json, args.zip, args.notary_profile,
    )
    identity, team_id = signature_identity(stage_binary)
    if not args.expected_team_id or team_id != args.expected_team_id:
        raise SystemExit("ERROR: unexpected Developer ID signing team")
    expected: dict[Path, str] = {}
    artifacts = (
        (args.zip, args.zip_checksum, args.zip_manifest, "zip"),
        (args.tar_gz, args.tar_gz_checksum, args.tar_gz_manifest, "tar.gz"),
    )
    with tempfile.TemporaryDirectory(prefix="fisics-authenticated-release-") as temp:
        root = Path(temp)
        for index, (artifact, checksum, manifest, fmt) in enumerate(artifacts):
            artifact_sha = read_checksum(checksum, artifact)
            if fmt == "zip" and artifact_sha != notarized_zip_sha:
                raise SystemExit("ERROR: release ZIP changed after notarization verification")
            extracted = extract_binary(artifact, root / str(index), fmt)
            if extracted.read_bytes() != stage_binary.read_bytes():
                raise SystemExit(f"ERROR: {artifact.name} changed the signed CLI bytes")
            extracted_identity, extracted_team = signature_identity(extracted)
            if (extracted_identity, extracted_team) != (identity, team_id):
                raise SystemExit(f"ERROR: {artifact.name} signature identity drifted")
            expected[manifest] = manifest_text(
                artifact=artifact, artifact_sha=artifact_sha, fmt=fmt,
                version=args.version, platform=args.platform, arch=args.arch,
                channel=args.channel, identity=identity, team_id=team_id,
                submission_id=submission_id,
            )
    if args.verify_only:
        for path, text in expected.items():
            if not path.is_file() or parse_manifest(path) != parse_manifest_text(text):
                raise SystemExit(f"ERROR: authenticated manifest drifted: {path.name}")
    else:
        for path, text in expected.items():
            path.write_text(text, encoding="utf-8")
        args.compat_manifest.write_text(expected[args.zip_manifest], encoding="utf-8")
    print("authenticated CLI release evidence verified")
    return 0


def parse_manifest_text(text: str) -> dict[str, str]:
    fields: dict[str, str] = {}
    for line in text.splitlines():
        if "=" in line:
            key, value = line.split("=", 1)
            fields[key] = value
    return fields


if __name__ == "__main__":
    raise SystemExit(main())
