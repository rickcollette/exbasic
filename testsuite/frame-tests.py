#!/usr/bin/env python3
"""Focused tests for FUNC frame layout and startup-memory reporting."""

from __future__ import annotations

import json
import os
from pathlib import Path
import re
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
        frame_report = root / "frames.mem"
        source.write_text(source_text, encoding="ascii")
        env = os.environ.copy()
        env["EXBASIC_HOME"] = str(compiler_home)
        subprocess.run(
            [
                str(compiler), "-no-native", "-g",
                "-memory-report:" + str(frame_report),
                "-o", str(output), str(source),
            ],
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
        assert frames["DEAD"]["bytecode_bytes"] == 0
        assert frames["DEAD"]["native_bytes_estimate"] == 0
        assert frames["AROUND"]["reachable"] is True
        assert frames["AROUND"]["emitted"] is True
        assert frames["AROUND"]["callers"] == ["<root>"]
        assert frames["AROUND"]["bytecode_bytes"] > 0
        assert frames["DECORATE"]["literal_bytes"] == 4, frames["DECORATE"]
        concat_temp = next(
            member for member in frames["DECORATE"]["members"]
            if member["storage"] == "temporary"
        )
        assert concat_temp["source_line"] == 10, concat_temp
        assert "string expression at source line 10" in frame_report.read_text(
            encoding="utf-8"
        )

        memory_source = root / "startup-memory.bas"
        memory_source.write_text(
            """\
Count = PEEK(20)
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
        assert memory["program_end"] == 0x2000 + linked, memory
        assert memory["post_startup_free_bytes"] == (
            memory["effective_exclusive"] - memory["program_end"] - 46
        ), memory
        report_text = memory_report.read_text(encoding="utf-8")
        assert "Known startup arrays: 46 bytes" in report_text
        assert "Unquantified startup arrays: 1" in report_text

        # A size known only after constant propagation counts elements of every type
        typed_source = root / "typed-arrays.bas"
        typed_source.write_text(
            """\
Q1 = 2
Q1 = Q1 * 2
DIM W(Q1), F%(Q1)
DIM U(Q1) AS UWORD
DIM L(Q1) AS LONG
PRINT "OK"
""",
            encoding="ascii",
        )
        typed_output = root / "typed-arrays.xex"
        subprocess.run(
            [str(compiler), "-no-native", "-g", "-o", str(typed_output), str(typed_source)],
            env=env,
            check=True,
        )
        with typed_output.with_suffix(".exdbg.json").open(encoding="utf-8") as stream:
            typed_debug = json.load(stream)
        assert {
            item["name"]: (item["elements"], item["bytes"])
            for item in typed_debug["known_heap_allocations"]
        } == {"W": (5, 10), "F%": (5, 30), "U": (5, 10), "L": (5, 20)}, typed_debug

        for module_image, expected_bytes in ((4, 1), (8, 1936)):
            config_source = root / f"config-{module_image}.bas"
            config_source.write_text(
                f"""\
ModuleImage = {module_image}
Q1 = 0
IF ModuleImage = 8 OR ModuleImage = 9 OR ModuleImage = 10 THEN Q1 = 1935
DIM MsgText(Q1) BYTE
PRINT "OK"
""",
                encoding="ascii",
            )
            config_output = root / f"config-{module_image}.xex"
            subprocess.run(
                [
                    str(compiler), "-no-native", "-g", "-keep",
                    "-o", str(config_output), str(config_source),
                ],
                env=env,
                check=True,
                capture_output=True,
                text=True,
            )
            with config_output.with_suffix(".exdbg.json").open(encoding="utf-8") as stream:
                config_debug = json.load(stream)
            arrays = [
                item for item in config_debug["known_heap_allocations"]
                if item["kind"] == "dynamic_array"
            ]
            assert arrays == [
                {
                    "kind": "dynamic_array",
                    "name": "MSGTEXT",
                    "type": "byte array",
                    "elements": expected_bytes,
                    "bytes": expected_bytes,
                    "startup": True,
                }
            ], arrays
            assert config_debug["unquantified_startup_arrays"] == []
            assembly = config_output.with_suffix(".asm").read_text(encoding="latin1")
            bytecode = assembly.split("bytecode_start:", 1)[1]
            assert "TOK_VAR_LOAD" not in bytecode

        mutation_source = root / "mutating-config.bas"
        mutation_source.write_text(
            """\
ModuleImage = 4
INC ModuleImage
Q1 = 0
IF ModuleImage = 5 THEN Q1 = 1935
DIM MsgText(Q1) BYTE
PRINT "OK"
""",
            encoding="ascii",
        )
        mutation_output = root / "mutating-config.xex"
        subprocess.run(
            [
                str(compiler), "-no-native", "-g", "-keep",
                "-o", str(mutation_output), str(mutation_source),
            ],
            env=env,
            check=True,
            capture_output=True,
            text=True,
        )
        with mutation_output.with_suffix(".exdbg.json").open(encoding="utf-8") as stream:
            mutation_debug = json.load(stream)
        assert [
            item["name"] for item in mutation_debug["unquantified_startup_arrays"]
        ] == ["MSGTEXT"]
        mutation_assembly = mutation_output.with_suffix(".asm").read_text(
            encoding="latin1"
        )
        assert "TOK_VAR_LOAD" in mutation_assembly.split("bytecode_start:", 1)[1]

        slice_source = root / "bounded-slice.bas"
        slice_source.write_text(
            """\
DIM Source AS STRING(128)
DIM Left AS STRING(128)
DIM Right AS STRING(128)
Source = "TEXT"
Left = "LEFT"
Right = "RIGHT"
PRINT UseSlice$(Source)
FUNC UseSlice$(CONST Value AS STRING)
  LOCAL Result$
  Result$ = Value$[1, 33]
  RETURN Result$
ENDFUNC
PRINT Build$(Source)
FUNC Build$(CONST Value AS STRING)
  RETURN "[" + Value$[1, 33] + "]"
ENDFUNC
PRINT Echo$(Source)
FUNC Echo$(Value$)
  RETURN Value$
ENDFUNC
PRINT EchoConcat$(Left + Right)
FUNC EchoConcat$(Value$)
  RETURN Value$
ENDFUNC
PRINT CopyConcat$(Source)
FUNC CopyConcat$(CONST Value AS STRING)
  LOCAL Result$
  Result$ = Value$ + "!"
  RETURN Result$
ENDFUNC
PRINT Reuse$(Source, Source)
FUNC Reuse$(CONST Left AS STRING, CONST Right AS STRING)
  LOCAL First$, Second$
  First$ = Left$ + "!"
  Second$ = Right$ + "?"
  RETURN First$
ENDFUNC
""",
            encoding="ascii",
        )
        slice_output = root / "bounded-slice.xex"
        subprocess.run(
            [
                str(compiler), "-no-native", "-g",
                "-o", str(slice_output), str(slice_source),
            ],
            env=env,
            check=True,
            capture_output=True,
            text=True,
        )
        with slice_output.with_suffix(".exdbg.json").open(encoding="utf-8") as stream:
            slice_debug = json.load(stream)
        slice_frames = {frame["routine"]: frame for frame in slice_debug["frames"]}
        assert slice_frames["USESLICE"]["size"] == 41, slice_frames["USESLICE"]
        result = next(
            member for member in slice_frames["USESLICE"]["members"]
            if member["name"] == "RESULT$"
        )
        assert result["capacity"] == 33 and result["size"] == 37, result
        const_param = next(
            member for member in slice_frames["USESLICE"]["members"]
            if member["name"] == "VALUE$"
        )
        assert const_param["storage"] == "const-parameter" and const_param["size"] == 2, const_param
        assert slice_frames["BUILD"]["size"] == 43, slice_frames["BUILD"]
        assert [
            pool for pool in slice_debug["temporary_pools"]
            if pool["routine"] == "BUILD"
        ] == [{"routine": "BUILD", "size": 39}]
        assert slice_frames["ECHO"]["size"] == 134, slice_frames["ECHO"]
        value_param = next(
            member for member in slice_frames["ECHO"]["members"]
            if member["name"] == "VALUE$"
        )
        assert value_param["capacity"] == 128 and value_param["size"] == 132, value_param
        concat_param = next(
            member for member in slice_frames["ECHOCONCAT"]["members"]
            if member["name"] == "VALUE$"
        )
        assert concat_param["size"] == 259 and "capacity" not in concat_param, concat_param
        copy_concat = {frame["routine"]: frame for frame in slice_debug["frames"]}[
            "COPYCONCAT"
        ]
        copied_result = next(
            member for member in copy_concat["members"]
            if member["name"] == "RESULT$"
        )
        assert copied_result["capacity"] == 129 and copied_result["size"] == 133, copied_result
        reuse = {frame["routine"]: frame for frame in slice_debug["frames"]}["REUSE"]
        reuse_locals = [
            member for member in reuse["members"]
            if member["name"] in ("FIRST$", "SECOND$")
        ]
        assert len(reuse_locals) == 2, reuse
        assert all(member["capacity"] == 129 and member["size"] == 133
                   for member in reuse_locals), reuse
        assert [
            pool for pool in slice_debug["temporary_pools"]
            if pool["routine"] == "REUSE"
        ] == [{"routine": "REUSE", "size": 133}]

        impossible_source = root / "impossible-startup.bas"
        impossible_source.write_text(
            "DIM Items(32767) BYTE\nPRINT \"TOO LARGE\"\n",
            encoding="ascii",
        )
        impossible_output = root / "impossible-startup.xex"
        failure = subprocess.run(
            [
                str(compiler), "-optimize:headroom", "-memtop:$9C1F",
                "-reserve-top:12000",
                "-o", str(impossible_output), str(impossible_source),
            ],
            env=env,
            check=False,
            capture_output=True,
            text=True,
        )
        assert failure.returncode != 0, failure.stdout + failure.stderr
        assert "provable startup memory exceeds the selected target" in failure.stderr
        assert not impossible_output.exists()

        native_source = root / "native-routine.bas"
        native_source.write_text(
            """\
PRINT Sum(10)
FUNC Sum(N)
  LOCAL I, Total
  Total = 0
  FOR I = 1 TO N
    Total = Total + I
  NEXT I
  RETURN Total
ENDFUNC
""",
            encoding="ascii",
        )
        native_output = root / "native-routine.xex"
        subprocess.run(
            [
                str(compiler), "-native:all", "-g",
                "-o", str(native_output), str(native_source),
            ],
            env=env,
            check=True,
            capture_output=True,
            text=True,
        )
        with native_output.with_suffix(".exdbg.json").open(encoding="utf-8") as stream:
            native_debug = json.load(stream)
        native_frame = next(
            frame for frame in native_debug["frames"] if frame["routine"] == "SUM"
        )
        assert native_frame["bytecode_bytes"] > 0, native_frame
        assert native_frame["native_bytes_estimate"] > 0, native_frame
        assert native_frame["runtime_helpers"], native_frame
        assert set(native_frame["exclusive_runtime_helpers"]).issubset(
            native_frame["runtime_helpers"]
        )

        headroom_output = root / "headroom.xex"
        headroom = subprocess.run(
            [
                str(compiler), "-optimize:headroom", "-memtop:$9C1F",
                "-reserve-top:512", "-g", "-o", str(headroom_output),
                str(native_source),
            ],
            env=env,
            check=True,
            capture_output=True,
            text=True,
        )
        candidates = [
            line for line in headroom.stderr.splitlines()
            if re.match(r"\s*\d+:", line)
        ]
        ranked = [
            (int(re.search(r"headroom (\d+) bytes", line).group(1)),
             "(selected)" in line)
            for line in candidates
        ]
        assert ranked and sum(selected for _, selected in ranked) == 1, headroom.stderr
        selected_headroom = next(value for value, selected in ranked if selected)
        assert selected_headroom == max(value for value, _ in ranked), headroom.stderr


if __name__ == "__main__":
    main()
