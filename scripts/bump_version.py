#!/usr/bin/env python3
"""Apply the repository's X.Y.Z version update rules."""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parent.parent
VERSION_RE = re.compile(r"\s*VERSION\s*=\s*(\d+)\.(\d+)\.(\d+)\s*")


def read_version(path: Path) -> tuple[int, int, int]:
    match = VERSION_RE.fullmatch(path.read_text(encoding="ascii"))
    if not match:
        raise ValueError(f"{path} must contain exactly VERSION=X.Y.Z")
    return tuple(int(part) for part in match.groups())


def next_version(
    current: tuple[int, int, int], kind: str, major: str | None = None
) -> tuple[int, int, int]:
    x, y, z = current
    if kind == "patch":
        return x, y, z + 1
    if kind == "feature":
        return x, y + 1, 0
    if major is None or not re.fullmatch(r"\d+", major):
        raise ValueError("major updates require MAJOR=X with a non-negative integer")
    return int(major), 0, 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("kind", choices=("patch", "feature", "major"))
    parser.add_argument("--major", default=os.environ.get("MAJOR"))
    parser.add_argument("--file", type=Path, default=ROOT / "version.mk")
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()

    try:
        current = read_version(args.file)
        updated = next_version(current, args.kind, args.major)
    except (OSError, ValueError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 2

    old_text = ".".join(str(part) for part in current)
    new_text = ".".join(str(part) for part in updated)
    if args.dry_run:
        print(new_text)
        return 0

    temporary = args.file.with_suffix(args.file.suffix + ".tmp")
    try:
        temporary.write_text(f"VERSION={new_text}\n", encoding="ascii", newline="\n")
        temporary.replace(args.file)
    except OSError as exc:
        temporary.unlink(missing_ok=True)
        print(f"error: {exc}", file=sys.stderr)
        return 2

    print(f"Version {old_text} -> {new_text}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
