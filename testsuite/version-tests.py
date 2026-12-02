#!/usr/bin/env python3
"""Tests for the repository version update policy."""

from __future__ import annotations

from pathlib import Path
import sys
import tempfile
import unittest


ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))

from bump_version import next_version, read_version  # noqa: E402


class VersionTests(unittest.TestCase):
    def test_patch_increments_z(self) -> None:
        self.assertEqual(next_version((1, 2, 3), "patch"), (1, 2, 4))

    def test_feature_increments_y_and_resets_z(self) -> None:
        self.assertEqual(next_version((1, 2, 9), "feature"), (1, 3, 0))

    def test_major_comes_from_explicit_value_and_resets_lower_parts(self) -> None:
        self.assertEqual(next_version((1, 8, 9), "major", "4"), (4, 0, 0))

    def test_major_requires_non_negative_integer(self) -> None:
        for value in (None, "", "-1", "1.5", "next"):
            with self.subTest(value=value), self.assertRaises(ValueError):
                next_version((1, 2, 3), "major", value)

    def test_version_file_is_strict_x_y_z(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "version.mk"
            path.write_text("VERSION=12.34.56\n", encoding="ascii")
            self.assertEqual(read_version(path), (12, 34, 56))
            path.write_text("VERSION=1.2\n", encoding="ascii")
            with self.assertRaises(ValueError):
                read_version(path)


if __name__ == "__main__":
    unittest.main()
