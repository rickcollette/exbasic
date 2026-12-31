#!/usr/bin/env python3
"""Random programs, to check the optimizer and the machine code.

Each program is compiled with several options and its output is compared with
a model of the program in Python or, for the integer expressions, with the
output of the unoptimized bytecode.  The seeds are fixed, so a failure can be
repeated:

    python testsuite/fuzz-tests.py build/compiler build/bin/exbprof
    python testsuite/fuzz-tests.py --kind flow --first 100 --count 200 ...
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import random
import subprocess
import sys
import tempfile

MODES = {
    "bytecode": ["-no-native"],
    "basic": ["-no-native", "-no-ext"],
    "hot": ["-native:hot"],
    "all": ["-native:all"],
    "default": [],
}
REFERENCE = ["-n", "-no-native"]


def wrap(value):
    value &= 0xFFFF
    return value - 0x10000 if value > 0x7FFF else value


def wrap_long(value):
    value &= 0xFFFFFFFF
    return value - (1 << 32) if value >> 31 else value


def divide(a, b):
    quotient = abs(a) // abs(b)
    return -quotient if (a < 0) != (b < 0) else quotient


# ---- Integer expressions, compared with the unoptimized program ----

VARS = ["A", "B", "C", "D"]


def int_expr(r, depth, calls=True):
    c = r.random()
    if depth <= 0 or c < .3:
        return r.choice(VARS + [
            str(r.choice([0, 1, 2, 3, 7, 8, 10, 16, 40, 100, 255, 256, 257, 1000, 32767])),
            "-1", "-3", "W(%d)" % r.randint(0, 3), "Y(%d)" % r.randint(0, 3)])
    if c < .7:
        return "(%s %s %s)" % (int_expr(r, depth - 1),
                               r.choice(["+", "-", "*", "&", "!", "EXOR"]),
                               int_expr(r, depth - 1))
    if c < .78:
        return "(%s %s %s)" % (int_expr(r, depth - 1), r.choice(["/", "MOD"]),
                               r.choice(["2", "3", "4", "7", "10", "16", "128", "256", "512",
                                         "4096", "-3"]))
    if c < .9:
        return "(%s)" % condition(r, depth - 1)
    if c < .95:
        return "ABS(%s)" % int_expr(r, depth - 1)
    return "F(%s)" % int_expr(r, depth - 1) if calls else r.choice(VARS)


def condition(r, depth):
    c = r.random()
    if depth > 0 and c < .35:
        return "(%s) %s (%s)" % (condition(r, depth - 1), r.choice(["AND", "OR"]),
                                 condition(r, depth - 1))
    if depth > 0 and c < .42:
        return "NOT (%s)" % condition(r, depth - 1)
    return "%s %s %s" % (int_expr(r, depth), r.choice(["<", ">", "<=", ">=", "=", "<>"]),
                         int_expr(r, depth))


def int_program(r):
    out = ["DIM W(3)", "DIM Y(3) BYTE"]
    for v in VARS:
        # Known and unknown initial values
        out.append("%s=%s%d" % (v, r.choice(["", "PEEK(20)*0+"]),
                                r.choice([0, 1, -1, 5, 300, -300, 32767, 1234])))
    for i in range(4):
        out += ["W(%d)=%d" % (i, r.randint(-500, 500)), "Y(%d)=%d" % (i, r.randint(0, 255))]

    def statement(depth):
        c = r.random()
        if c < .25:
            out.append("%s=%s" % (r.choice(VARS), int_expr(r, 2)))
        elif c < .35:
            v = r.choice(VARS)
            out.append(r.choice([
                "%s=%s%s%s" % (v, r.choice([v, r.choice(VARS)]), r.choice("+-"),
                               r.choice(["1", "5", "255", "256", "300", "-7"] + VARS)),
                "%s=%s*%s" % (v, r.choice(["10", "40", "100", "255", "256", "-1"]),
                              int_expr(r, 1)),
                "POKE 1664,%s:%s=PEEK(1664)" % (int_expr(r, 1), v),
                "DPOKE 1664,%s:%s=%s-DPEEK(1664)" % (int_expr(r, 1), v, r.choice(VARS))]))
        elif c < .5:
            out.append("W(%s & 3)=%s" % (int_expr(r, 1), int_expr(r, 2)))
        elif c < .6:
            out.append("Y(%s & 3)=%s" % (int_expr(r, 1), int_expr(r, 2)))
        elif c < .7:
            out.append("PRINT %s" % int_expr(r, 2))
        elif c < .85 and depth:
            out.append("IF %s" % condition(r, 1))
            statement(depth - 1)
            if r.random() < .5:
                out.append("ELSE")
                statement(depth - 1)
            out.append("ENDIF")
        elif depth:
            out.append("FOR I%d=%d TO %d STEP %d" % ((depth,) + r.choice(
                [(1, 3, 1), (3, 0, -1), (0, 10, 4), (5, 1, 1), (32766, 32767, 1), (253, 255, 1),
                 (255, 253, -1), (4, 1, -1), (250, 255, 5), (200, 250, 25), (254, 257, 1),
                 (255, 0, -85), (2, -1, -1), (-1, 1, 1), (1, 3, -1)])))
            statement(depth - 1)
            statement(depth - 1)
            out.append("NEXT")
        else:
            out.append(r.choice(["INC ", "DEC "]) + r.choice(VARS))

    for _ in range(9):
        statement(2)
    out += ["PRINT %s" % v for v in VARS]
    out.append('PRINT ' + ';",";'.join("%s(%d)" % (a, i) for a in "WY" for i in range(4)))
    out += r.choice([["FUNC F(N)", " LOCAL Q", " Q=N+1", " RETURN Q EXOR N", "ENDFUNC"],
                     ["FUNC F(N)", " IF N>7 THEN RETURN N-3", " RETURN N*2", "ENDFUNC"],
                     ["FUNC F(N) R", " IF N&1", "  R=N/2", " ELSE", "  INC N", "  R=N", " ENDIF",
                      "ENDFUNC"]])
    return out, None


# ---- LONG and UWORD arithmetic ----

def compare(a, op, b):
    return str(int({"<": a < b, ">": a > b, "<=": a <= b, ">=": a >= b,
                    "=": a == b, "<>": a != b}[op]))


def long_program(r):
    src = ["DIM A AS LONG", "DIM B AS LONG", "DIM C AS LONG", "DIM U AS UWORD", "DIM V AS UWORD"]
    out = []
    compares = ["<", ">", "<=", ">=", "=", "<>"]

    def pick():
        return r.choice([0, 1, -1, 2, 7, -7, 10, 255, 256, 65535, 65536, -65536, 2147483647,
                         -2147483647, r.randint(-2**31 + 1, 2**31 - 1),
                         r.randint(-99999, 99999)])

    def pick_word():
        return r.choice([0, 1, 2, 3, 10, 255, 256, 32767, 32768, 40000, 65535,
                         r.randint(0, 65535)])

    for _ in range(14):
        a, b = pick(), pick()
        src += ["A=%dL" % a, "B=%dL" % b]
        op = r.choice("+ - * / MOD & ! EXOR".split())
        if op in ("/", "MOD") and b == 0:
            op = "+"
        value = {"+": lambda: a + b, "-": lambda: a - b, "*": lambda: a * b,
                 "/": lambda: divide(a, b), "MOD": lambda: a - b * divide(a, b),
                 "&": lambda: a & b, "!": lambda: a | b, "EXOR": lambda: a ^ b}[op]()
        src += ["C=A %s B" % op, "PRINT C"]
        out.append(str(wrap_long(value)))
        op = r.choice(compares)
        src.append("PRINT A %s B" % op)
        out.append(compare(a, op, b))
        a, b = pick_word(), pick_word()
        src += ["U=%dU" % a, "V=%dU" % b]
        op = r.choice(["+", "-", "*", "/", "MOD"])
        if op in ("/", "MOD") and b == 0:
            op = "+"
        value = {"+": lambda: a + b, "-": lambda: a - b, "*": lambda: a * b,
                 "/": lambda: a // b, "MOD": lambda: a % b}[op]() & 0xFFFF
        src += ["U=U %s V" % op, "PRINT U"]
        out.append(str(value))
        op = r.choice(compares)
        src.append("PRINT U %s V" % op)
        out.append(compare(value, op, b))
    return src, out


# ---- WORD, UWORD and LONG values in the same expression ----

class Mixed:
    """A random expression: the source, the types of its values and a function
    that gives the result with the arithmetic of the final type"""

    def __init__(self, r, depth, env):
        self.kinds = set()
        self.source, self.value = self.build(r, depth, env)

    def type(self):
        if "L" in self.kinds or {"U", "W"} <= self.kinds:
            return "L"
        return "U" if "U" in self.kinds else "W"

    def result(self):
        return self.value(self.type())

    @staticmethod
    def fit(value, kind):
        return {"L": wrap_long, "U": lambda v: v & 0xFFFF, "W": wrap}[kind](value)

    def build(self, r, depth, env):
        fit = self.fit
        c = r.random()
        if depth <= 0 or c < .25:
            c = r.random()
            if c < .25:
                n = r.choice([0, 1, 2, 5, 10, 100, 255, 256, 1000, 32767, r.randint(0, 32767)])
                return str(n), lambda kind: n
            if c < .35:
                n = r.randint(1, 30000)
                self.kinds.add("W")
                return "(-%d)" % n, lambda kind: -n
            if c < .45:
                n = r.choice([0, 1, 40000, 65535, r.randint(0, 65535)])
                self.kinds.add("U")
                return "%dU" % n, lambda kind: n
            if c < .55:
                n = r.choice([0, 1, 70000, 2147483647, r.randint(0, 2**31 - 1)])
                self.kinds.add("L")
                return "%dL" % n, lambda kind: n
            name = r.choice(sorted(env))
            kind, number = env[name]
            self.kinds.add(kind)
            return name, lambda kind: number
        if c < .32:
            # Another expression, only its value is used here
            inner = Mixed(r, depth - 1, env)
            self.kinds.add("W")
            number = wrap(inner.result())
            return "CWORD(%s)" % inner.source, lambda kind: number
        if c < .38:
            inner = Mixed(r, depth - 1, env)
            self.kinds.add("U")
            number = inner.result() & 0xFFFF
            return "CUWORD(%s)" % inner.source, lambda kind: number
        if c < .42:
            left, right = Mixed(r, depth - 1, env), Mixed(r, depth - 1, env)
            self.kinds.add("W")
            op, number = r.choice(["<", ">", "=", "<>", "<=", ">="]), 0
            number = compare_mixed(left, op, right)
            return "(%s %s %s)" % (left.source, op, right.source), lambda kind: number
        if c < .5:
            divisor = r.choice([1, 2, 3, 7, 10, 256, 1000])
            source, value = self.build(r, depth - 1, env)
            if r.random() < .5:
                return ("(%s / %d)" % (source, divisor),
                        lambda kind: fit(divide(value(kind), divisor), kind))
            return ("(%s MOD %d)" % (source, divisor),
                    lambda kind: value(kind) - divisor * divide(value(kind), divisor))
        op = r.choice(["+", "-", "*", "&", "!", "EXOR"])
        source, left = self.build(r, depth - 1, env)
        other, right = self.build(r, depth - 1, env)
        run = {"+": lambda a, b: a + b, "-": lambda a, b: a - b, "*": lambda a, b: a * b,
               "&": lambda a, b: a & b, "!": lambda a, b: a | b, "EXOR": lambda a, b: a ^ b}[op]
        return "(%s %s %s)" % (source, op, other), lambda kind: fit(run(left(kind), right(kind)), kind)


def compare_mixed(left, op, right):
    kinds = left.kinds | right.kinds
    kind = "L" if "L" in kinds or {"U", "W"} <= kinds else "U" if "U" in kinds else "W"
    return int(compare(left.value(kind), op, right.value(kind)))


def mixed_program(r):
    env = {}
    src = ["DIM L1 AS LONG", "DIM L2 AS LONG", "DIM U1 AS UWORD", "DIM U2 AS UWORD"]
    out = []
    for name, value in (("L1", r.randint(-2**31 + 1, 2**31 - 1)), ("L2", r.randint(-99999, 99999)),
                        ("U1", r.randint(0, 65535)), ("U2", r.randint(0, 300)),
                        ("W1", r.randint(-32767, 32767)), ("W2", r.randint(-20, 20))):
        kind = name[0]
        env[name] = (kind, value)
        src.append("%s = %d%s" % (name, value, {"L": "L", "U": "U", "W": ""}[kind]))
    for _ in range(12):
        c = r.random()
        value = Mixed(r, r.randint(1, 3), env)
        if c < .35:
            other = Mixed(r, 2, env)
            src.append('PRINT "A"; %s; " "; %s' % (value.source, other.source))
            out.append("A%d %d" % (value.result(), other.result()))
        elif c < .5:
            src.append("PRINT LEN(STR$(%s))" % value.source)
            out.append(str(len(str(value.result()))))
        elif c < .7:
            other = Mixed(r, 2, env)
            op = r.choice(["<", ">", "=", "<>", "<=", ">="])
            src.append('IF %s %s %s THEN PRINT "YES" ELSE PRINT "NO"' % (value.source, op, other.source))
            out.append("YES" if compare_mixed(value, op, other) else "NO")
        elif c < .8:
            src.append('IF %s THEN PRINT "YES" ELSE PRINT "NO"' % value.source)
            out.append("YES" if value.result() else "NO")
        else:
            name = r.choice(sorted(env))
            kind = name[0]
            source = {"L": "%s", "U": "CUWORD(%s)", "W": "CWORD(%s)"}[kind] % value.source
            # All is LONG in the assignment to a LONG
            number = value.value("L") if kind == "L" else Mixed.fit(value.result(), kind)
            env[name] = (kind, number)
            src += ["%s = %s" % (name, source), "PRINT " + name]
            out.append(str(number))
    return src, out


# ---- String functions ----

def string_program(r):
    src = []
    out = []

    def text():
        return "".join(r.choice("abXY z") for _ in range(r.randint(0, r.choice([3, 12, 60]))))

    for _ in range(12):
        s, t = text(), text()
        n, m = r.choice([-1, 0, 1, 2, 5, 40, 255, 300]), r.choice(
            [-1, 0, 1, 2, 5, 13, 61, 255, 256, 300])
        src += ['A$="%s"' % s, 'B$="%s"' % t]
        first, count = max(m, 1), max(n, 0)
        f = r.randint(0, 9)
        if f == 0:
            src.append("C$=LEFT$(A$,%d)" % n)
            value = s[:count]
        elif f == 1:
            src.append("C$=RIGHT$(A$,%d)" % n)
            value = s[max(0, len(s) - count):]
        elif f == 2:
            src.append("C$=MID$(A$,%d,%d)" % (m, n))
            value = s[first - 1:first - 1 + count]
        elif f == 3:
            src.append("C$=UCASE$(A$)+LCASE$(B$)")
            value = s.upper() + t.lower()
        elif f == 4:
            src.append('C$=LTRIM$(A$)+"|"+RTRIM$(B$)')
            value = s.lstrip(" ") + "|" + t.rstrip(" ")
        elif f == 5:
            src.append('C$=STR$(INSTR(A$,"%s",%d))' % (t[:2], first))
            i = s.find(t[:2], first - 1)
            value = str(i + 1 if i >= 0 and first <= 255 else 0)
        elif f == 6:
            src += ["C$=A$", "MID$(C$,%d,%d)=B$" % (m, n)]
            chars = list(s)
            for i in range(min(count, len(t))):
                if first - 1 + i < len(chars):
                    chars[first - 1 + i] = t[i]
            value = "".join(chars)
        elif f == 7:
            src += ["C$=A$", "C$=B$+C$+A$"]
            value = t + s + s
        elif f == 8:
            src += ["C$=A$", "C$=+B$", "C$=C$+C$"]
            value = (s + t) * 2
        else:
            src.append("C$=STR$((A$<B$)*4+(A$=B$)*2+(A$>=B$))")
            value = str((s < t) * 4 + (s == t) * 2 + (s >= t))
        src += ['PRINT "[";C$;"]"']
        out.append("[" + value + "]")
    return src, out


# ---- Loops and conditions ----

class Leave(Exception):
    pass


class Exit(Exception):
    pass


def flow_program(r):
    out = []
    loops = [0]

    def block(depth, in_func, in_loop):
        lines, actions = [], []
        for _ in range(r.randint(1, 3)):
            text, action = statement(depth, in_func, in_loop)
            lines += text
            actions.append(action)

        def run(env):
            for action in actions:
                action(env)
        return lines, run

    def statement(depth, in_func, in_loop):
        c = r.random()
        v = r.choice("ABC")
        if depth == 0 or c < .3:
            k, q = r.randint(1, 9), r.choice("ABC")

            def assign(env):
                env[v] = wrap(env[v] + env[q] * 2 + k)
            return ["%s=%s+%s*2+%d" % (v, v, q, k)], assign
        if c < .4:
            return ["PRINT %s" % v], lambda env: out.append(str(env[v]))
        if c < .55:
            k = r.randint(-50, 50)
            a, run_a = block(depth - 1, in_func, in_loop)
            b, run_b = block(depth - 1, in_func, in_loop)
            return (["IF %s>%d" % (v, k)] + a + ["ELSE"] + b + ["ENDIF"],
                    lambda env: (run_a if env[v] > k else run_b)(env))
        if c < .6 and in_loop:
            k = r.randint(-20, 20)

            def leave_loop(env):
                if env[v] > k:
                    raise Exit
            return ["IF %s>%d THEN EXIT" % (v, k)], leave_loop
        if c < .65 and in_func:
            k = r.randint(-20, 20)

            def leave_func(env):
                if env[v] > k:
                    env["result"] = env[v]
                    raise Leave
            return ["IF %s>%d THEN RETURN %s" % (v, k, v)], leave_func
        loops[0] += 1
        i = "K%d" % loops[0]
        limit = r.randint(1, 4)
        body, run_body = block(depth - 1, in_func, True)
        kind = r.randint(0, 4)
        # The initial value can be known by the optimizer
        init = "%s=%s" % (i, r.choice(["0", "PEEK(20)*0"]))
        inc = "%s=%s+1" % (i, i)

        def loop(env):
            count = 0
            try:
                while kind in (1, 3) or count < limit:
                    count += 1
                    run_body(env)
                    if kind in (1, 3) and count >= limit:
                        break
            except Exit:
                pass
        head, tail = [
            ([init, "WHILE %s<%d" % (i, limit), inc], ["WEND"]),
            ([init, "REPEAT", inc], ["UNTIL %s>=%d" % (i, limit)]),
            ([init, "DO WHILE %s<%d" % (i, limit), inc], ["LOOP"]),
            ([init, "DO", inc], ["LOOP UNTIL %s>=%d" % (i, limit)]),
            (["FOR %s=1 TO %d" % (i, limit)], ["NEXT"])][kind]
        return head + body + tail, loop

    a, run_a = block(3, False, False)
    f, run_f = block(3, True, False)
    b, run_b = block(3, False, False)
    x, y = r.randint(-9, 9), r.randint(-9, 9)
    env = dict(A=3, B=-4, C=1)
    # The optimizer follows the program only up to the first unknown value, so
    # start with a loop.
    count = r.randint(1, 5)
    src = r.choice([["K0=0", "WHILE K0<%d" % count, "K0=K0+1", "WEND"],
                    ["K0=0", "REPEAT", "K0=K0+1", "UNTIL K0=%d" % count],
                    ["K0=0", "DO", "K0=K0+1", "IF K0>=%d THEN EXIT" % count, "LOOP"]])
    src.append("PRINT K0")
    out.append(str(count))
    src += ["%s=%s%d" % (v, r.choice(["", "PEEK(20)*0+"]), env[v]) for v in "ABC"] + a
    src += ["FOR Z=1 TO 3", "A=F(Z)+%d" % x, "PRINT A", "NEXT"] + b
    src += ['PRINT A;",";B;",";C', "FUNC F(Z)"] + f + ["RETURN %d" % y, "ENDFUNC"]
    run_a(env)
    for _ in range(3):
        env["result"] = y
        try:
            run_f(env)
        except Leave:
            pass
        env["A"] = wrap(env["result"] + x)
        out.append(str(env["A"]))
    run_b(env)
    out.append("%d,%d,%d" % (env["A"], env["B"], env["C"]))
    return src, out


# ---- Private strings of a FUNC: its memory is calculated by the compiler ----

def frame_program(r):
    names = ["A$", "B$", "C$"]
    out = []

    def constant():
        return "".join(r.choice("abcXYZ 01") for _ in range(r.randint(0, 9)))

    def term():
        c = r.random()
        if c < .4:
            k = constant()
            return '"%s"' % k, lambda env: k
        if c < .75:
            v = r.choice(names + ["P$"])
            return v, lambda env: env[v]
        if c < .85:
            v, n = r.choice(names + ["P$"]), r.randint(0, 20)
            return "LEFT$(%s,%d)" % (v, n), lambda env: env[v][:n]
        if c < .95:
            n = r.randint(-32768, 32767)
            return "STR$(%d)" % n, lambda env: str(n)
        v = r.choice(names)
        return "G$(%s)" % v, lambda env: "(" + env[v] + ")"

    def expr():
        terms = [term() for _ in range(r.randint(1, 3))]
        return ("+".join(t[0] for t in terms),
                lambda env: "".join([t[1](env)[:255] for t in terms])[:255])

    def statement(depth):
        c = r.random()
        v = r.choice(names)
        if c < .5 or depth == 0:
            text, value = expr()

            def assign(env):
                env[v] = value(env)
            return ["%s=%s" % (v, text)], assign
        if c < .6:
            text, value = expr()

            def append(env):
                env[v] = (env[v] + value(env))[:255]
            return ["%s=+%s" % (v, text)], append
        if c < .7:
            return ["Change(%s)" % v], lambda env: env.__setitem__(v, "changed by reference")
        if c < .8:
            return ["PRINT %s" % v], lambda env: out.append(env[v])
        body = [statement(depth - 1) for _ in range(r.randint(1, 3))]
        count = r.randint(2, 4)

        def loop(env):
            for _ in range(count):
                for item in body:
                    item[1](env)
        return (["FOR I%d=1 TO %d" % (depth, count)] + [x for b in body for x in b[0]] +
                ["NEXT"], loop)

    body = [statement(2) for _ in range(6)]
    argument = constant()
    src = ['Test("%s")' % argument, "FUNC Test(P$)", "LOCAL A$, G1, B$, G2, C$, G3",
           "G1=11:G2=22:G3=33"]
    src += [x for b in body for x in b[0]]
    src += ["PRINT A$", "PRINT B$", "PRINT C$", 'PRINT G1;G2;G3', "ENDFUNC",
            "FUNC G$(X$)", 'RETURN "("+X$+")"', "ENDFUNC",
            "FUNC Change(BYREF X$)", 'X$="changed by reference"', "ENDFUNC"]
    env = {"A$": "", "B$": "", "C$": "", "P$": argument}
    for item in body:
        item[1](env)
    out += [env[v] for v in names] + ["112233"]
    return src, out


# ---- The same programs, with the variables in the frame of a FUNC ----

def in_function(program, local):
    def build(r):
        source, expected = program(r)
        functions = next((i for i, line in enumerate(source) if line.startswith("FUNC ")),
                         len(source))
        arrays = [line for line in source[:functions] if line.startswith("DIM") and "(" in line]
        body = [line for line in source[:functions] if not line.startswith("DIM")]
        return (arrays + ["Test()", "FUNC Test()"] + ["LOCAL " + v for v in local] + body +
                ["ENDFUNC"] + source[functions:], expected)
    return build


KINDS = {"int": int_program, "long": long_program, "mixed": mixed_program, "string": string_program,
         "flow": flow_program, "frame": frame_program,
         "localint": in_function(int_program, VARS + ["I1", "I2"]),
         "locallong": in_function(long_program, ["A AS LONG", "B AS LONG", "C AS LONG",
                                                 "U AS UWORD", "V AS UWORD"]),
         "localmixed": in_function(mixed_program, ["L1 AS LONG", "L2 AS LONG", "U1 AS UWORD",
                                                   "U2 AS UWORD", "W1", "W2"]),
         "localstring": in_function(string_program, ["A$", "B$", "C$"])}


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("compiler", type=Path, help="folder with the complete compiler")
    parser.add_argument("profiler", type=Path, help="path of exbprof")
    parser.add_argument("--kind", choices=sorted(KINDS), action="append")
    parser.add_argument("--mode", choices=sorted(MODES), action="append")
    parser.add_argument("--first", type=int, default=0, help="first seed")
    parser.add_argument("--count", type=int, default=10, help="programs of each kind")
    parser.add_argument("--jobs", type=int, default=min(8, os.cpu_count() or 1))
    args = parser.parse_args()
    compiler = args.compiler.resolve() / ("exbasic.exe" if os.name == "nt" else "exbasic")
    profiler = args.profiler.resolve()

    def execute(base, name, options):
        program = base.with_name(base.name + "-" + name + ".bas")
        program.write_bytes(base.read_bytes())
        xex = program.with_suffix(".xex")
        result = subprocess.run([str(compiler), *options, "-g", "-o", str(xex), str(program)],
                                capture_output=True, text=True, errors="replace", check=False)
        if result.returncode:
            return "compile error: " + (result.stdout + result.stderr)[-300:]
        result = subprocess.run([str(profiler), "-c", "12000000", str(xex),
                                 str(xex.with_suffix(".lbl"))],
                                capture_output=True, text=True, errors="replace", check=False)
        return result.stdout.split(str(xex) + ":")[0].rstrip("\n")

    def check(job):
        kind, seed, folder = job
        source, expected = KINDS[kind](random.Random("%s-%d" % (kind, seed)))
        base = folder / ("%s%d" % (kind, seed))
        base.write_text("\n".join(source) + "\n", encoding="ascii")
        if expected is None:
            wanted = execute(base, "reference", REFERENCE)
        else:
            wanted = "\n".join(expected).rstrip("\n")
        if wanted.startswith("compile error"):
            return kind, seed, "reference", wanted, source
        for name in args.mode or MODES:
            got = execute(base, name, MODES[name])
            if got != wanted:
                lines = zip(got.split("\n") + [None], wanted.split("\n") + [None])
                detail = next(("line %d: got %r, expected %r" % (i + 1, a, b)
                               for i, (a, b) in enumerate(lines) if a != b), got[:300])
                return kind, seed, name, detail, source
        return None

    failures = 0
    with tempfile.TemporaryDirectory(prefix="exbasic-fuzz-") as temporary:
        jobs = [(kind, seed, Path(temporary)) for kind in args.kind or KINDS
                for seed in range(args.first, args.first + args.count)]
        with ThreadPoolExecutor(args.jobs) as pool:
            for failure in pool.map(check, jobs):
                if failure is None:
                    continue
                kind, seed, mode, detail, source = failure
                failures += 1
                print("FAILED %s seed %d, %s: %s" % (kind, seed, mode, detail))
                if failures == 1:
                    print("\n".join("    " + line for line in source))
    print("Random programs: %d checked, %d failed." % (len(jobs), failures))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
