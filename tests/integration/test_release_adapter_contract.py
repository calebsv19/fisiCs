#!/usr/bin/env python3
"""Focused source contract tests for the fisiCs authenticated CLI adapter."""

from __future__ import annotations

import importlib.util
import json
import os
import subprocess
import sys
import tarfile
import zipfile
import tempfile
import unittest
from pathlib import Path
from unittest import mock


ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location(
    "finalize_authenticated_cli_release",
    ROOT / "scripts/finalize_authenticated_cli_release.py",
)
assert SPEC and SPEC.loader
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class ReleaseAdapterContractTests(unittest.TestCase):
    SUBMISSION_ID = "2efe2717-52ef-43a5-96dc-0797e4ca1041"

    def test_zip_accepts_regular_tree_and_rejects_links(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            stage = root / "package"
            stage.mkdir()
            (stage / "readme").write_text("fixture")
            target = root / "release.zip"
            command = ["bash", str(ROOT / "scripts/create_release_zip.sh"),
                       str(root), stage.name, str(target)]
            subprocess.run(command, check=True)
            with zipfile.ZipFile(target) as archive:
                self.assertEqual(archive.namelist(), ["package/readme"])
            original = target.read_bytes()
            (stage / "alias").symlink_to("readme")
            rejected = subprocess.run(command, capture_output=True, text=True)
            self.assertNotEqual(rejected.returncode, 0)
            self.assertIn("unsupported staged member", rejected.stderr)
            self.assertEqual(target.read_bytes(), original)

    def test_parallel_archive_waits_for_stage(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            fixture = root / "fixture.mk"
            fixture.write_text(
                "release-build: ; @:\n"
                "release-stage:\n"
                "\t@sleep 0.3\n"
                '\t@mkdir -p "$(RELEASE_STAGE_DIR)"\n'
                '\t@echo staged > "$(RELEASE_STAGE_DIR)/readme"\n'
            )
            output = root / "release"
            command = ["make", "-j4", "-f", "makefile", "-f", str(fixture),
                       f"RELEASE_ROOT={output}", "release-archive"]
            result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            with zipfile.ZipFile(next(output.glob("*.zip"))) as archive:
                self.assertEqual(archive.read(archive.namelist()[0]), b"staged\n")
            with tarfile.open(next(output.glob("*.tar.gz"))) as archive:
                member, = [m for m in archive.getmembers() if m.isfile()]
                self.assertEqual(archive.extractfile(member).read(), b"staged\n")

    def test_version_is_a_compiler_object_dependency(self):
        makefile = (ROOT / "makefile").read_text(encoding="utf-8")
        for rule in (
            "$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c $(RELEASE_VERSION_FILE)",
            "$(BUILD_DIR)/core_base/%.o: $(CORE_BASE_DIR)/src/%.c $(RELEASE_VERSION_FILE)",
            "$(BUILD_DIR)/core_io/%.o: $(CORE_IO_DIR)/src/%.c $(RELEASE_VERSION_FILE)",
            "$(BUILD_DIR)/core_data/%.o: $(CORE_DATA_DIR)/src/%.c $(RELEASE_VERSION_FILE)",
            "$(BUILD_DIR)/core_pack/%.o: $(CORE_PACK_DIR)/src/%.c $(RELEASE_VERSION_FILE)",
        ):
            self.assertIn(rule, makefile)
        release_build = (ROOT / "make/release-isolated.mk").read_text()
        self.assertNotIn("release-build-clean", release_build)
        self.assertNotIn("$(MAKE) clean", release_build)

    def test_authenticated_manifest_is_format_specific_and_exact(self):
        text = MODULE.manifest_text(
            artifact=Path("fisiCs-1.2.3-macOS-arm64-stable.tar.gz"),
            artifact_sha="a" * 64, fmt="tar.gz", version="1.2.3",
            platform="macOS", arch="arm64", channel="stable",
            identity="Developer ID Application: Fixture (TEAMID1234)",
            team_id="TEAMID1234", submission_id="notary-001",
        )
        fields = MODULE.parse_manifest_text(text)
        self.assertEqual(fields["format"], "tar.gz")
        self.assertEqual(fields["sha256"], "a" * 64)
        self.assertEqual(fields["signed"], "1")
        self.assertEqual(fields["notarized"], "1")
        self.assertEqual(fields["stapling"], "not_applicable")

    def test_checksum_requires_exact_artifact_basename(self):
        with tempfile.TemporaryDirectory(prefix="fisics-release-contract-") as temp:
            root = Path(temp)
            artifact = root / "fisiCs-1.2.3.zip"; artifact.write_bytes(b"artifact")
            sidecar = root / "artifact.sha256"
            digest = MODULE.sha256(artifact)
            sidecar.write_text(f"{digest}  wrong.zip\n", encoding="utf-8")
            with self.assertRaises(SystemExit):
                MODULE.read_checksum(sidecar, artifact)


    def test_notary_verifier_accepts_stdout_json_with_launcher_stderr_warning(self):
        with tempfile.TemporaryDirectory(prefix="fisics-notary-route-") as temp:
            root = Path(temp)
            archive = root / "fixture.zip"
            archive.write_bytes(b"archive fixture")
            response = root / "response.json"
            response.write_text(json.dumps({"id": self.SUBMISSION_ID, "status": "Accepted"}))
            log = json.dumps({
                "jobId": self.SUBMISSION_ID, "status": "Accepted",
                "sha256": MODULE.sha256(archive), "archiveFilename": archive.name,
            })
            # Only the fixture launcher is on PATH, so this can never reach Apple.
            xcrun = root / "xcrun"
            xcrun.write_text(
                f"#!{sys.executable}\n"
                "import sys\n"
                f"assert sys.argv[1:] == {['notarytool', 'log', self.SUBMISSION_ID, '--keychain-profile', 'fixture']!r}\n"
                "print('NetworkStorageDB: unable to open database file', file=sys.stderr)\n"
                f"print({log!r})\n"
            )
            xcrun.chmod(0o700)
            command = [sys.executable, "-B", str(ROOT / "scripts/verify_notary_response.py"),
                       str(response), str(archive), "fixture"]
            result = subprocess.run(command, env={**os.environ, "PATH": str(root)},
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn(self.SUBMISSION_ID, result.stdout)

    def test_notary_verifier_rejects_json_written_only_to_stderr(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            archive = root / "release.zip"
            archive.write_bytes(b"release fixture")
            response = root / "response.json"
            response.write_text(json.dumps({"id": self.SUBMISSION_ID, "status": "Accepted"}))
            log = {"jobId": self.SUBMISSION_ID, "status": "Accepted",
                   "sha256": MODULE.sha256(archive), "archiveFilename": archive.name}
            launcher = root / "xcrun"
            launcher.write_text(
                f"#!{sys.executable}\nimport sys\nprint({json.dumps(log)!r}, file=sys.stderr)\n"
            )
            launcher.chmod(0o700)
            with mock.patch.dict(os.environ, PATH=temp):
                with self.assertRaisesRegex(SystemExit, "cannot read trusted Apple notarization log"):
                    MODULE.verified_notary_submission(response, archive, "fixture")

    def test_notary_query_rejects_unbound_evidence(self):
        with tempfile.TemporaryDirectory(prefix="fisics-notary-contract-") as temp:
            root = Path(temp)
            archive = root / "fixture.zip"
            archive.write_bytes(b"archive fixture")
            response = root / "response.json"
            response.write_text(json.dumps({"id": self.SUBMISSION_ID, "status": "Accepted"}))
            log = {
                "jobId": self.SUBMISSION_ID, "status": "Accepted",
                "sha256": MODULE.sha256(archive), "archiveFilename": archive.name,
            }
            for field, value, diagnostic in (
                ("jobId", "different", "different submission ID"),
                ("status", "Invalid", "log is not Accepted"),
                ("sha256", None, "no archive SHA-256"),
                ("sha256", "0" * 64, "does not bind the release ZIP"),
                ("archiveFilename", "different.zip", "names a different release ZIP"),
            ):
                with self.subTest(field=field, value=value):
                    with mock.patch.object(MODULE, "require_command", return_value=json.dumps({**log, field: value})):
                        with self.assertRaisesRegex(SystemExit, diagnostic):
                            MODULE.verified_notary_submission(response, archive, "fixture")
            with mock.patch.object(MODULE, "require_command", return_value="unavailable"):
                with self.assertRaisesRegex(SystemExit, "cannot read trusted Apple notarization log"):
                    MODULE.verified_notary_submission(response, archive, "fixture")

    def test_notary_response_rejects_non_uuid_before_query(self):
        with tempfile.TemporaryDirectory(prefix="fisics-notary-contract-") as temp:
            response = Path(temp) / "response.json"
            response.write_text(json.dumps({"id": "not-a-uuid", "status": "Accepted"}))
            with mock.patch.object(MODULE, "require_command") as query:
                with self.assertRaisesRegex(SystemExit, "invalid submission ID"):
                    MODULE.verified_notary_submission(response, Path("fixture.zip"), "fixture")
                query.assert_not_called()

    def test_finalization_and_verify_only_require_trusted_archive_binding(self):
        with tempfile.TemporaryDirectory(prefix="fisics-notary-finalizer-") as temp:
            root = Path(temp)
            stage = root / "fisiCs-fixture"
            binary = stage / "bin/fisics"
            binary.parent.mkdir(parents=True)
            binary.write_bytes(b"CLI fixture")
            archive = root / "fixture.zip"
            tarball = root / "fixture.tar.gz"
            with zipfile.ZipFile(archive, "w") as bundle:
                bundle.write(binary, binary.relative_to(root))
            with tarfile.open(tarball, "w:gz") as bundle:
                bundle.add(binary, arcname=binary.relative_to(root))
            zip_sum, tar_sum = root / "zip.sha256", root / "tar.sha256"
            for bundle, checksum in ((archive, zip_sum), (tarball, tar_sum)):
                checksum.write_text(f"{MODULE.sha256(bundle)}  {bundle.name}\n")
            response = root / "response.json"
            response.write_text(json.dumps({"id": self.SUBMISSION_ID, "status": "Accepted"}))
            zip_manifest, tar_manifest, compat = [root / name for name in ("zip.txt", "tar.txt", "compat.txt")]
            argv = ["finalize", "--stage-dir", str(stage),
                    "--zip", str(archive), "--tar-gz", str(tarball),
                    "--zip-checksum", str(zip_sum), "--tar-gz-checksum", str(tar_sum),
                    "--zip-manifest", str(zip_manifest), "--tar-gz-manifest", str(tar_manifest),
                    "--compat-manifest", str(compat), "--notary-json", str(response),
                    "--expected-team-id", "TEAM", "--notary-profile", "fixture", "--version", "1.2.3", "--platform", "macOS",
                    "--arch", "arm64", "--channel", "stable"]
            log = {
                "jobId": self.SUBMISSION_ID, "status": "Accepted",
                "sha256": MODULE.sha256(archive), "archiveFilename": archive.name,
            }
            with mock.patch.object(MODULE, "signature_identity", return_value=("Fixture", "TEAM")):
                with mock.patch.object(MODULE, "require_command", return_value="{}"):
                    with mock.patch.object(sys, "argv", argv):
                        with self.assertRaises(SystemExit):
                            MODULE.main()
                    self.assertFalse(zip_manifest.exists())
                    self.assertFalse(tar_manifest.exists())
                    self.assertFalse(compat.exists())
                with mock.patch.object(MODULE, "require_command", return_value=json.dumps(log)) as query:
                    with mock.patch.object(sys, "argv", argv):
                        self.assertEqual(MODULE.main(), 0)
                    with mock.patch.object(sys, "argv", [*argv, "--verify-only"]):
                        self.assertEqual(MODULE.main(), 0)
                    self.assertEqual(query.call_count, 2)
                    with mock.patch.object(sys, "argv", [*argv, "--expected-team-id", "OTHER"]):
                        with self.assertRaisesRegex(SystemExit, "unexpected Developer ID signing team"):
                            MODULE.main()
                before = [path.read_bytes() for path in (zip_manifest, tar_manifest, compat)]
                with mock.patch.object(MODULE, "require_command", return_value=json.dumps({**log, "sha256": "0" * 64})):
                    with mock.patch.object(sys, "argv", [*argv, "--verify-only"]):
                        with self.assertRaisesRegex(SystemExit, "does not bind the release ZIP"):
                            MODULE.main()
                self.assertEqual(before, [path.read_bytes() for path in (zip_manifest, tar_manifest, compat)])


if __name__ == "__main__":
    unittest.main()
