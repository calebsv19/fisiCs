#!/usr/bin/env python3
"""Verify an Apple notary response through a trusted profile and archive binding."""

from __future__ import annotations

import sys
from pathlib import Path

from finalize_authenticated_cli_release import verified_notary_submission


def main() -> int:
    if len(sys.argv) != 4:
        print(
            "usage: verify_notary_response.py <response.json> <archive.zip> <keychain-profile>",
            file=sys.stderr,
        )
        return 2

    submission_id, _ = verified_notary_submission(
        Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3],
    )
    print(f"notarization accepted for release ZIP: {submission_id}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
