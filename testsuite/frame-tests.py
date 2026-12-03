#!/usr/bin/env python3
"""Focused tests for FUNC frame layout and startup-memory reporting."""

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
        assert b"THIS ROUTINE MUST NOT BE EMITTED" not in output.read_bytes()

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
        assert frames["DEAD"]["callers"] == []
        assert frames["AROUND"]["reachable"] is True
        assert frames["AROUND"]["emitted"] is True
        assert frames["AROUND"]["callers"] == ["<root>"]

        memory_source = root / "startup-memory.bas"
        memory_source.write_text(
            """\
Count = 3
DIM FixedText AS STRING(16)
DIM Dynamic(Count) BYTE
DIM Bytes(7) BYTE
DIM Words(3)
DIM Strings$(2)
DIM Floats%(1)
DIM Unsigned(1) AS UWORD
DIM Longs(1) AS LONG
FixedText = "OK"
PRINT FixedText
""",
            encoding="ascii",
        )
        memory_output = root / "startup-memory.xex"
        memory_report = root / "startup-memory.mem"
        subprocess.run(
            [
                str(compiler), "-no-native", "-g",
                "-memory-report:" + str(memory_report),
                "-memtop:$9C1F", "-reserve-top:512",
                "-o", str(memory_output), str(memory_source),
            ],
            env=env,
            check=True,
        )
        with memory_output.with_suffix(".exdbg.json").open(encoding="utf-8") as stream:
            memory_debug = json.load(stream)
        memory = memory_debug["memory"]
        arrays = [
            item for item in memory_debug["known_heap_allocations"]
            if item["kind"] == "dynamic_array"
        ]
        assert sorted(item["bytes"] for item in arrays) == [4, 6, 8, 8, 8, 12]
        assert memory["fixed_startup_buffer_bytes"] == 18, memory
        assert memory["known_startup_array_bytes"] == 46, memory
        assert memory["minimum_provable_startup_heap_bytes"] == 46, memory
        assert memory["unquantified_startup_array_count"] == 1, memory
        assert [item["name"] for item in memory_debug["unquantified_startup_arrays"]] == [
            "DYNAMIC"
        ]
        linked = sum(region["used"] for region in memory_debug["optimizer"]["regions"])
        assert memory["post_startup_free_bytes"] == (
            memory["effective_exclusive"] - linked - 46
        ), memory
        report_text = memory_report.read_text(encoding="utf-8")
        assert "Known startup arrays: 46 bytes" in report_text
        assert "Unquantified startup arrays: 1" in report_text


if __name__ == "__main__":
    main()
