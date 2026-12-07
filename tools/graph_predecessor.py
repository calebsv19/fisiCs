#!/usr/bin/env python3
"""Install an independently supplied SHA-256 pin for a canonical graph input path."""
import argparse
import hashlib
import os
from pathlib import Path
import re
import tempfile


def pin(directory, path, digest):
    if not re.fullmatch('[0-9a-f]{64}', digest):
        raise ValueError('expected a lowercase SHA-256 digest')
    directory = Path(directory)
    directory.mkdir(parents=True, mode=0o700, exist_ok=True)
    key = hashlib.sha256(os.fsencode(Path(path).resolve(strict=True))).hexdigest()
    with tempfile.NamedTemporaryFile(dir=directory, delete=False) as entry:
        entry.write((digest + '\n').encode('ascii'))
    os.replace(entry.name, directory / key)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    parser.add_argument('artifact', type=Path)
    parser.add_argument('sha256')
    args = parser.parse_args()
    pin(args.directory, args.artifact, args.sha256)
