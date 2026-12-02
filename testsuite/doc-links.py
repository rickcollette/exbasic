#!/usr/bin/env python3
"""Check local Markdown file links and section anchors under doc/."""

from __future__ import annotations

import pathlib
import re
import sys
import urllib.parse


ROOT = pathlib.Path("doc")
LINK = re.compile(r"\[[^\]]*\]\(([^)]+)\)")
HEADING = re.compile(r"^#{1,6}\s+(.+?)\s*$", re.MULTILINE)


def anchor(text: str) -> str:
    text = re.sub(r"[`*_]", "", text).strip().lower()
    text = re.sub(r"[^\w\- ]", "", text)
    return re.sub(r" +", "-", text)


def anchors(path: pathlib.Path) -> set[str]:
    result: set[str] = set()
    counts: dict[str, int] = {}
    for match in HEADING.finditer(path.read_text(encoding="utf-8")):
        base = anchor(match.group(1))
        count = counts.get(base, 0)
        counts[base] = count + 1
        result.add(base if count == 0 else f"{base}-{count}")
    return result


def main() -> int:
    errors: list[str] = []
    cache: dict[pathlib.Path, set[str]] = {}
    for source in ROOT.rglob("*.md"):
        text = source.read_text(encoding="utf-8")
        for match in LINK.finditer(text):
            raw = match.group(1).strip("<>")
            if "://" in raw or raw.startswith("mailto:"):
                continue
            file_part, separator, fragment = raw.partition("#")
            file_part = urllib.parse.unquote(file_part)
            # Grammar examples such as FUNC(...), which happen to resemble a
            # Markdown link, are not documentation file links.
            if file_part and not file_part.lower().endswith(".md"):
                continue
            target = source if not file_part else source.parent / file_part
            target = target.resolve()
            line = text.count("\n", 0, match.start()) + 1
            if not target.exists():
                errors.append(f"{source}:{line}: missing link target {file_part}")
                continue
            if separator and fragment:
                wanted = urllib.parse.unquote(fragment).lower()
                available = cache.setdefault(target, anchors(target))
                if wanted not in available:
                    errors.append(f"{source}:{line}: missing anchor #{fragment} in {target}")
    if errors:
        print("\n".join(errors), file=sys.stderr)
        return 1
    print("documentation links and anchors passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
