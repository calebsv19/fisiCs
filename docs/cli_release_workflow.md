# CLI Release Workflow

This doc defines the `fisiCs` CLI release lane for portable CLI archives and
macOS signing/notarization.

## Release Targets

Run from the `fisiCs/` repo root.

1. `make release-contract`
2. `make release-archive`
3. `make release-verify`
4. `make release-sign APPLE_SIGN_IDENTITY="Developer ID Application: <Name> (<TEAMID>)"`
5. `make release-notarize APPLE_SIGN_IDENTITY="Developer ID Application: <Name> (<TEAMID>)" APPLE_NOTARY_PROFILE="<profile>" APPLE_TEAM_ID="<expected-team-id>"`
6. `make release-verify-authenticated APPLE_NOTARY_PROFILE="<profile>" APPLE_TEAM_ID="<expected-team-id>"`

`release-verify` only inspects the existing staged tree and archives; it does
not rebuild or replace them. Use `release-archive` (or `release-sign`) first
whenever new package bytes are required. This keeps the final verification
from silently replacing signed or notarized artifacts.

`release-notarize` now finalizes one exact manifest for each downloadable
artifact only after Apple returns `Accepted`. `release-verify-authenticated`
then independently requires the Developer ID signature, accepted notary
submission, archive-byte parity, checksums, and both format-specific manifests.
Both authenticated targets query Apple's notarization log through the named
keychain profile. The queried log must match the retained submission ID, report
`Accepted`, and carry the exact current ZIP SHA-256 and archive name. Retained
response JSON selects the submission to query but is never accepted as the
notarization trust anchor. Verify-only performs a fresh trusted query. Run both
targets with the same trusted xcrun launcher and keychain selection. The credential
host can supply its release-owned launcher through PATH.
Run identity discovery, signing, notarization, and authenticated signature
verification only in the credential-bearing host stage selected by the
repository-owned `codework-apple-release` profile. A sandbox result of
`0 valid identities found`, or a sandbox-only signature-verification failure,
is non-authoritative and must automatically route to the host profile/status
check; neither result is durable evidence that the host credential or signature
is absent.
Raw CLI archives are notarized as submitted containers; unlike `.app` or
installer bundles, the CLI binary has no stapling surface, so its manifest
records `stapling=not_applicable`.

Optional installer lane:

1. `make release-pkg APPLE_SIGN_IDENTITY="Developer ID Application: <Name> (<TEAMID>)" APPLE_INSTALLER_IDENTITY="Developer ID Installer: <Name> (<TEAMID>)"`

## Output Layout

Release artifacts default to `build/release/`. Release compiler objects, the
frontend archive and compiler executable are built under `RELEASE_ROOT/compiler-build/`;
packaging preserves the ordinary compiler and frontend outputs.

For a new isolated preparation, use:

```sh
make release-artifact-disposable RELEASE_ROOT=build/release-preparations/my-job
```

This target rejects existing roots, traversal and symlink ancestors, creates both
ZIP and tar.gz archives, verifies their extracted compiler bytes and CLI smoke,
and emits format-specific unsigned manifests. Select a fresh job root for each
preparation. Authentication remains a separate approved release stage.

- Stage tree: `build/release/stage/fisiCs-<version>-<platform>-<arch>-<channel>/`
- Zip archive: `build/release/fisiCs-<version>-<platform>-<arch>-<channel>.zip`
- Tarball: `build/release/fisiCs-<version>-<platform>-<arch>-<channel>.tar.gz`
- Checksums: `build/release/fisiCs-<version>-<platform>-<arch>-<channel>.sha256`
- ZIP manifest: `build/release/fisiCs-<version>-<platform>-<arch>-<channel>.zip.manifest.txt`
- Tarball manifest: `build/release/fisiCs-<version>-<platform>-<arch>-<channel>.tar.gz.manifest.txt`
- Compatibility manifest: `build/release/fisiCs-<version>-<platform>-<arch>-<channel>.manifest.txt`
- Notary response JSON: `build/release/fisiCs-<version>-<platform>-<arch>-<channel>.notary.json`

## Required Variables

- `APPLE_SIGN_IDENTITY`:
  - `Developer ID Application: <Name> (<TEAMID>)`
- `APPLE_TEAM_ID` is the expected Developer ID team for authenticated releases. Supply it from the release operator’s configuration independently of the binary or archived evidence.
- `APPLE_NOTARY_PROFILE`:
  - `notarytool` keychain profile name (for example `cosm-notary`)

Optional:

- `APPLE_INSTALLER_IDENTITY` for `.pkg` lane:
  - `Developer ID Installer: <Name> (<TEAMID>)`

## Naming Contract

Defaults:

- `RELEASE_VERSION=0.1.0`
- `RELEASE_CHANNEL=stable`
- `RELEASE_PLATFORM=macOS`
- `RELEASE_ARCH=arm64`

Override example:

```bash
make release-archive RELEASE_VERSION=0.1.1 RELEASE_CHANNEL=beta
```

Linux x86_64 example:

```bash
make release-all RELEASE_PLATFORM=linux RELEASE_ARCH=x86_64 RELEASE_CHANNEL=stable
```

The zip archive target uses `scripts/create_release_zip.sh`, which selects
Python's byte-preserving `zipfile` implementation before the system `zip` or
`ditto` fallbacks. The CLI package does not need macOS resource forks, and the
preferred path preserves the embedded Developer ID signature in source and
archive bytes.

## Verification Expectations

- `release-verify` checks:
  - staged binary exists and is executable
  - the compiler-relative memory-check runtime archive is present and its exact
    bytes survive both archive formats
  - the macOS binary has no Homebrew- or machine-local dynamic-library paths;
    LLVM is linked into the release binary and only system-relative dynamic
    dependencies are accepted
  - strict `codesign --verify` for the staged macOS binary
  - `spctl --assess` is informational for CLI binaries and may report non-app rejection even when signing/notarization are correct
  - archive checksum matches recorded `.sha256`
  - both archives extract successfully, retain the exact staged binary bytes,
    pass strict signature and portability checks, and run `--version`/`--help`
- `release-notarize` and `release-verify-authenticated` fail closed unless a
  trusted-profile Apple log query binds the current ZIP SHA-256 and submission
  ID to `Accepted`; a retained response or replayed accepted submission for
  different archive bytes is not a successful release gate
- authenticated manifests bind exactly one format, artifact basename, SHA-256,
  Developer ID identity/team, and notary submission identity
- generated `examples/**/build/` outputs are pruned from the release stage so
  stale unsigned demo binaries cannot enter the notarized archive

## Production Registry Broker Handoff

Credential visibility is execution-context-sensitive. A `security
find-identity` result produced by a sandboxed agent is informational only:
`0 valid identities found` is **not** evidence that the host credential is
absent and must not create a durable missing-identity blocker. The release
adapter automatically routes that state to the repository-owned host
named-profile status check. Only a host-context status that binds the configured
Developer ID label and fingerprint may authorize signing.

The current repository-owned host profile binds:

- release profile: `codework-apple-release`
- notary keychain profile: `cosm-notary`
- broker: `codework-apple-release-v1`

Host status and execution retain only the public certificate label/fingerprint,
the `Accepted` notary result and submission ID, exact artifact/checksum/manifest
bindings, and the sanitized detached broker attestation. They never retain a
credential path, private key, notary credential, or raw command output.

Decision-bound local preparation creates fresh unsigned ZIP and tar.gz
evidence first under
`build/release-preparations/<preparation-id>/`; this prevents a repaired intent
from overwriting an earlier failed artifact with the same public version.
A credential-bearing Release Control operator then runs the
named `codework-apple-release` signing/notary profile, retains both
authenticated artifacts as an exact replacement proof, and schedules the
authentication service against those replacement bytes. The allowlisted
`codework-apple-release-v1` broker independently re-extracts and verifies each
CLI archive, emits a sanitized attestation, and signs only that attestation
under the `codework-release-artifact-authentication-v1` namespace. Registry
retains no Apple credential, signing-key path, or command output.

The host stage binds the public identity label and fingerprint plus the named
`cosm-notary` profile. The control plane receives only that sanitized identity,
Apple `Accepted` status and submission ID, archive/checksum/manifest parity,
`stapling=not_applicable`, and the detached broker attestation/signature.

Authenticated ZIP/tar.gz replacements must be written under
`build/release-authenticated/<preparation-id>/`, outside the immutable
package-evidence root. Retain their exact replacement proof before scheduling
authentication so each authenticated archive remains bound to the original
artifact shape and digest.

## CI Guardrail Lane

Run a single command for ABI-sync and packaging-safety checks:

```bash
make ci-guardrails
```

This lane verifies:

- frontend archive refresh for IDE-consumer artifacts (`frontend-rebuild-ide`)
- frontend contract/API test buckets
- required contract capability-lane checks (`frontend_api_contract_capabilities` source + matrix entry)
- required frontend API symbols in `libfisics_frontend.a`
- release artifact generation + verification (`manifest`, `zip`, `tar.gz`, `sha256`)

## Release Bridge (FC-RL4/5/6)

Prepare and verify a release bridge bundle for distribution, Homebrew, and IDE integration contracts:

```bash
make release-bridge
```

Outputs are created under:

- `build/release/bridge/fisiCs-<version>-macOS-<arch>-<channel>/`

Bundle contents include:

- `artifacts/` copied release files (`zip`, `tar.gz`, `manifest`, `sha256`, optional notary log)
- `release_index.json` with immutable versioned URLs + checksums
- `homebrew/fisics.rb` formula template pinned to the hosted tarball checksum
- `ide/fisics_compiler_discovery_contract.md` discovery-order contract
- `publish/upload_commands.sh` and `publish/release_publish_checklist.md`

Configurable bridge variables (defaults in `makefile`):

- `RELEASE_PUBLIC_BASE_URL` (example: `https://downloads.example.com/fisiCs`)
- `RELEASE_TAP_REPO` (example: `owner/homebrew-fisics`)
- `RELEASE_HOMEPAGE` (example: `https://github.com/owner/fisiCs`)
- `RELEASE_VPS_TARGET` (example: `user@example.com`)
- `RELEASE_VPS_ROOT` (example: `/var/www/downloads/fisiCs`)

## Release Boundary

This lane ends at signed/notarized local artifacts.
Publishing to domain/VPS and Homebrew tap updates use the generated bridge bundle/checklist.


## Optional physics developer sources

The staged CLI archive also contains `developer/`, with a manifest-bound matching
compiler/frontend/adapter source kit and its start instructions. It is generated
from the selected release source without private solver fixtures or system SDK
headers. The ready-built CLI remains under `bin/`; extracting/building the
optional kit is explicit and changes no installed/default compiler. The kit's
experimental matrix-flow workflow requires its documented LLVM22 analysis
configuration and separately supplied reviewed source fixture. Package acceptance
must exercise the extracted kit as well as the ordinary CLI.

## Contained release preparation

The maintained release owner can set `PREPARATION_ROOT` to a fresh absolute
owned build directory. Only the fixed release-contract, CLI metadata, developer
smoke, OS-policy contract, release-root contract, preparation contract and
disposable-package goals are admitted. The dispatcher copies declared regular
Git inputs into an isolated writable workspace, preserving source identity and
omitting ignored outputs. The outer release-owner process sandbox enforces
the write boundary. Package output is exported only after successful checks;
occupied or symlinked output roots are refused. Ordinary compiler builds use
the existing graph when `PREPARATION_ROOT` is absent. This route grants no
signing, publication, installation or Registry promotion.

The existing credential owner can separately dispatch its fixed `release-notarize`
goal with the same snapshot policy. It runs alone, preserves the owner-supplied
Make shell/notary context, and writes only its fresh bound authentication root.
This dispatch is not credential or publication authority; use the maintained
release owner and its retained claim.
