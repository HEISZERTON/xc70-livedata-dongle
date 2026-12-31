#!/usr/bin/env python3
"""Checks firmware/live_data/volvo.h on a PC against app/signals.json: request bytes, polling rates and
every decoding formula on random replies, plus reply joining, the scheduler and the standstill check.
Needs g++.  python firmware/tests/test_volvo.py"""
import json, math, pathlib, random, re, subprocess, tempfile

here = pathlib.Path(__file__).resolve().parent
sig = json.loads((here.parents[1] / "app/signals.json").read_text(encoding="utf-8"))
tmp = pathlib.Path(tempfile.mkdtemp())
exe = tmp / "t"
subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-fsanitize=address,undefined", "-o", exe, here / "volvo_test.cpp"], check=True)
run = lambda *a, inp=None: subprocess.run([exe, *a], input=inp, capture_output=True, text=True, check=True).stdout

hs = {s["id"]: s for s in sig["signals"] if "unavailable" not in s}
vals = [l.split() for l in run("values").splitlines()]
assert {v[0]: v[1] for v in vals} == {i: s["kind"] for i, s in hs.items()}, "value ids or kinds differ"

mods, reqs = sig["modules"], {i: s for i, s in hs.items() if "req" in s}
table = {}
for l in run("requests").splitlines():
    rid, mod, every, need, frame, reply = l.split()
    table[rid] = (int(need), frame)
    s = reqs[rid]
    r = bytes.fromhex(s["req"].replace(" ", ""))
    want = bytes([0xC8 + len(r) + 1, int(mods[s["module"]]["req"], 16)]) + r
    assert mod == s["module"] and int(every) == s["every_ms"], l
    assert bytes.fromhex(frame) == want.ljust(8, b"\0"), l
    assert int(reply, 16) == int(mods[mod]["reply"], 16), l
    t = {"fast": 0, "normal": 1, "slow": 2}[s["priority"]]
    assert (0 if int(every) <= 100 else 1 if int(every) <= 500 else 2) == t, l
assert table.keys() == reqs.keys()

s_ = lambda n: lambda x: (int(x) + (1 << n - 1)) % (1 << n) - (1 << n - 1)
env = {"int16": s_(16), "int8": s_(8), "uint16": lambda x: int(x) & 0xFFFF}
def ev(f, b):
    m = re.fullmatch(r"(.*) \? (.*) : (.*)", f)
    if m: f = f"({m[2]}) if ({m[1]}) else ({m[3]})"
    return eval(f, {**env, "b": b})
shared = {}
for i, s in hs.items():
    m = re.search(r"same reply as (\w+): (.*)", s.get("calc", ""))
    if m: shared.setdefault(m[1], {})[i] = m[2]

random.seed(1)
lines, expect = [], []
for rid, s in reqs.items():
    need, frame = table[rid]
    q = bytes.fromhex(frame)
    k = (q[0] & 7)
    for n in range(300):
        body = bytes([q[1], q[2] | 0x40]) + q[3:1 + (4 if q[2] == 0xA6 else 3)]
        body += bytes(random.choice((0, 0xFF)) if n < 20 else random.randrange(256) for _ in range(need - 1 - len(body)))
        fr, rest, first, c = [], body, True, 1
        while first or rest:
            part, rest = rest[:7], rest[7:]
            h = (0x80 if first else 0) | 8 | (0 if rest else 0x40) | (len(part) if first or not rest else c)
            fr.append((bytes([h]) + part).ljust(8, b"\0").hex()); first = False; c += 1
        lines.append(f"{s['module']} " + " ".join(fr))
        b = b"\0" + body + b"\0" * 8
        expect.append((rid, {rid: s["decode"], **shared.get(rid, {})}, b))
got = run("decode", inp="\n".join(lines) + "\n").splitlines()
assert len(got) == len(expect)
for g, (rid, fs, b) in zip(got, expect):
    name, js = g.split(" ", 1)
    assert name == rid, (g, rid)
    v = json.loads(js)["v"]
    for i, f in fs.items():
        w = ev(f, b)
        if hs[i]["kind"] == "bool": assert v[i] is bool(w), (i, v[i], w)
        elif hs[i]["kind"] == "text": assert v[i] == w, (i, v[i], w)
        else:
            dp = next(int(x[2]) for x in vals if x[0] == i)
            assert math.isclose(v[i], w, abs_tol=0.51 * 10 ** -dp + 1e-4 * abs(w)), (i, v[i], w)
print(f"{len(vals)} values, {len(table)} requests and {len(got)} decoded replies match signals.json")
print(run("logic"), end="")
