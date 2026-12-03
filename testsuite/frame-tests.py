#!/usr/bin/env python3
"""Focused tests for compile-time FUNC frame layout."""

from __future__ import annotations

import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile


def main() -> None:
    compiler = Path(sys.argv[1]).resolve()
    compiler_home = Path(sys.argv[2]).resolve()
    source_text = """\
Value$ = "ABC"
PRINT Around(Value$)
PRINT Decorate$(Value$)

FUNC Around(S$)
  RETURN 10 + LEN(S$) + 1
ENDFUNC

FUNC Decorate$(S$)
  RETURN "[" + S$ + "]"
ENDFUNC

FUNC Dead()
  PRINT "THIS ROUTINE MUST NOT BE EMITTED"
ENDFUNC
"""

    with tempfile.TemporaryDirectory(prefix="exbasic-frame-test-") as temporary:
        root = Path(temporary)
        source = root / "frames.bas"
        output = root / "frames.xex"
        source.write_text(source_text, encoding="ascii")
        env = os.environ.copy()
        env["EXBASIC_HOME"] = str(compiler_home)
        subprocess.run(
            [str(compiler), "-no-native", "-g", "-o", str(output), str(source)],
            env=env,
            check=True,
        )
        with output.with_suffix(".exdbg.json").open(encoding="utf-8") as stream:
            debug = json.load(stream)

    frames = {frame["routine"]: frame for frame in debug["frames"]}
    assert frames["AROUND"]["size"] == 261, frames["AROUND"]
    assert not any(member["storage"] == "temporary"
                   for member in frames["AROUND"]["members"]), frames["AROUND"]
    assert frames["DECORATE"]["size"] == 520, frames["DECORATE"]
    assert [pool for pool in debug["temporary_pools"]
            if pool["routine"] == "DECORATE"] == [
                {"routine": "DECORATE", "size": 259}
            ]
    assert frames["DEAD"]["reachable"] is False
    assert frames["DEAD"]["emitted"] is False
    assert frames["AROUND"]["reachable"] is True
    assert frames["AROUND"]["emitted"] is True


if __name__ == "__main__":
    main()
