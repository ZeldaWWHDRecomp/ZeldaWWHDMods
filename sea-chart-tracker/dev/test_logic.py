#!/usr/bin/env python3
"""Check src/logic.c against an independent evaluation of the randomizer's YAML logic.

    python3 dev/test_logic.py PORT_CHECKOUT [CASES]

The reference below shares no code with gen_logic.py's parser: it rewrites each expression into Python and
evaluates it directly. For many random item sets, both must give every location the same state
(unavailable / possible / available).
"""
import random
import re
import subprocess
import sys
import tempfile
from pathlib import Path

import yaml

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from gen_logic import OFF_ITEM, SETTINGS, SWITCHABLE, TRACKED, norm  # noqa: E402  (the assumed settings and the item list)

port = Path(sys.argv[1])
cases = int(sys.argv[2]) if len(sys.argv) > 2 else 60
data = port / "tools/rando/twwhd_rando/logic/data"
world = yaml.safe_load((data / "world.yaml").read_text())
macros = {norm(k): str(v) for k, v in yaml.safe_load((data / "macros.yaml").read_text()).items()}

header = (HERE.parent / "src/logic_data.h").read_text()
enum = re.findall(r"LG_([A-Z0-9_]+) = (\d+),", header)
assert [n for n, _ in enum] == [t.upper() for t in TRACKED], "header enum differs from TRACKED"

TOKEN = re.compile(
    r"can_access\((?P<area>[^)]*)\)|count\((?P<n>\d+),\s*(?P<citem>[A-Za-z0-9_]+)\)|health\((?P<h>\d+)\)"
    r"|'(?P<ev>[^']*)'|(?P<set>[A-Za-z0-9_]+)\s*(?P<op>==|!=)\s*(?P<val>true|false)|(?P<word>[A-Za-z0-9_]+)")
KEYWORDS = {"and", "or"}


def to_python(text):
    text = text.replace("''", "'") if text.endswith("''") else text

    def sub(m):
        if m.group("area") is not None:
            return f"A({m.group('area').strip()!r})"
        if m.group("citem"):
            return f"C({m.group('citem')!r},{m.group('n')})"
        if m.group("h"):
            return f"C('Hearts',{m.group('h')})"
        if m.group("ev") is not None:
            return f"E({norm(m.group('ev'))!r})"
        if m.group("set") in SWITCHABLE:
            on = (m.group("op") == "==") == (m.group("val") == "true")
            return f"C({m.group('set') if on else OFF_ITEM[m.group('set')]!r},1)"
        if m.group("set"):
            res = SETTINGS[m.group("set")] == (m.group("val") == "true")
            return str(res if m.group("op") == "==" else not res)
        w = m.group("word")
        if w in KEYWORDS:
            return w
        if w in ("Nothing", "true"):
            return "True"
        if w == "false":
            return "False"
        if w in SETTINGS:
            return str(SETTINGS[w])
        if w in macros:
            return f"M({w!r})"
        return f"C({w!r},1)"
    # a stray quote in the source data (WT Hub Room) is dropped
    if re.sub(r"can_access\([^)]*\)", "", text).count("'") % 2:
        text = text[:text.rindex("'")] + text[text.rindex("'") + 1:]
    return TOKEN.sub(sub, text)


class Reference:
    def __init__(self, have):
        self.have, self.areas, self.events, self.cache = have, set(), set(), {}

    def ev(self, text):
        return eval(to_python(text), {"A": lambda n: n in self.areas, "E": lambda n: n in self.events,
                                      "C": lambda n, k: self.have.get(n, 0) >= k, "M": self.macro})

    def macro(self, name):
        return self.ev(macros[name])

    def solve(self):
        self.areas = {"Root"}
        changed = True
        while changed:
            changed = False
            for a in world:
                if a["Name"] not in self.areas:
                    continue
                for to, req in (a.get("Exits") or {}).items():
                    if to not in self.areas and self.ev(str(req)):
                        self.areas.add(to)
                        changed = True
                for ev, req in (a.get("Events") or {}).items():
                    if norm(ev) not in self.events and self.ev(str(req)):
                        self.events.add(norm(ev))
                        changed = True
        out = {}
        for a in world:
            if a["Name"] in self.areas:
                for loc, req in (a.get("Locations") or {}).items():
                    if self.ev(str(req)):
                        out[loc] = True
        return out


def reference(sure, most):
    unknown_sure, unknown_most = {}, {}

    class Have(dict):
        def __init__(s, base, unk):
            super().__init__(base)
            s.unk = unk

        def get(s, k, d=0):
            return super().get(k, s.unk)
    sure_set = Reference(Have(sure, 0)).solve()
    most_set = Reference(Have(most, 99)).solve()
    return {n: (2 if n in sure_set else 1 if n in most_set else 0) for n in set(sure_set) | set(most_set)}


CAPS = {"Hearts": (3, 20), "Progressive_Sword": (0, 4), "Progressive_Shield": (0, 2), "Progressive_Bow": (0, 3),
        "Progressive_Sail": (0, 2), "Progressive_Wallet": (0, 2), "Progressive_Bomb_Bag": (0, 2),
        "Progressive_Quiver": (0, 2), "Progressive_Picto_Box": (0, 2), "Progressive_Magic_Meter": (0, 2)}


def random_case(rng, density):
    sure = {}
    for t in TRACKED:
        lo, hi = CAPS.get(t, (0, 1))
        if "Small_Key" in t:
            lo, hi = 0, 4
        sure[t] = lo if rng.random() > density else rng.randint(max(lo, 1) if hi > 1 else 1, hi)
    sure["Hearts"] = rng.randint(3, 12)
    most = dict(sure)
    for t in TRACKED:
        if "Small_Key" in t:
            most[t] = 99
    return sure, most


build = Path(tempfile.mkdtemp())
subprocess.run(["gcc", "-O1", "-Wall", "-o", str(build / "h"), str(HERE / "logic_harness.c")], check=True)
rng = random.Random(7)
bad = total = 0
cases_list = [({t: (3 if t == "Hearts" else 0) for t in TRACKED},) * 2]
full = {t: CAPS.get(t, (0, 1))[1] for t in TRACKED}
cases_list.append((full, full))
for i in range(cases):
    cases_list.append(random_case(rng, [0.15, 0.3, 0.5, 0.7, 0.9][i % 5]))

inp = ""
for sure, most in cases_list:
    inp += " ".join(str(sure[t]) for t in TRACKED) + "\n" + " ".join(str(most[t]) for t in TRACKED) + "\n"
inp += "-1\n"
res = subprocess.run([str(build / "h")], input=inp, capture_output=True, text=True, check=True).stdout
blocks = [b for b in res.split("--\n") if b.strip()]
assert len(blocks) == len(cases_list), (len(blocks), len(cases_list))
counts = []
for (sure, most), block in zip(cases_list, blocks):
    native = {}
    for line in block.splitlines():
        name, st = line.rsplit("\t", 1)
        native[name] = int(st)
    ref = reference(sure, most)
    for name, st in native.items():
        total += 1
        if st != ref.get(name, 0):
            bad += 1
            if bad <= 10:
                print("MISMATCH", name, "native", st, "reference", ref.get(name, 0))
    counts.append((sum(1 for s in native.values() if s == 2), sum(1 for s in native.values() if s == 1)))
print(f"{len(cases_list)} cases, {total} location results, {bad} mismatches")
print("available/possible: nothing", counts[0], " everything", counts[1], " random", counts[2:7])
sys.exit(1 if bad else 0)
