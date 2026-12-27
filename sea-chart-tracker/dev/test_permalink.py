#!/usr/bin/env python3
"""Tests for src/permalink.c: a Python encoder that mirrors the randomizer's PackedBitsWriter and Config::getPermalink
makes permalinks, and the native decoder has to read the same settings back.

    python3 dev/test_permalink.py [SDK_INCLUDE_DIR]
"""
import base64
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SDK = sys.argv[1] if len(sys.argv) > 1 else str(ROOT.parent.parent / "ZeldaWWHDRecomp/runtime/guest/include")
data = (ROOT / "src/permalink_data.h").read_text()
opts = re.findall(r"PL_(\w+) = \d+,", data)
bits = [int(x) for x in re.search(r"pl_bits\[PL_OPTIONS\] = \{\s*([\d, ]+)\}", data).group(1).split(",")]
nreg, nprog, nloc = (int(re.search(rf"#define {k} (\d+)", data).group(1)) for k in
                     ("PL_REGULAR_ITEMS", "PL_PROGRESSIVE_ITEMS", "PL_LOCATIONS"))
names = re.findall(r'^    "(.*)",$', data, re.M)
assert len(names) == nloc and names == sorted(names)

CAT = {n: i for i, n in enumerate(re.findall(r"LG_CAT_(\w+) \(1u << \d+\)", (ROOT / "src/logic_data.h").read_text()))}


class Writer:
    def __init__(self):
        self.out, self.cur, self.left = bytearray(), 0, 8

    def write(self, value, length):
        while length > 0:
            take = min(length, self.left)
            self.cur |= (value & ((1 << take) - 1)) << (8 - self.left)
            self.left -= take
            length -= take
            value >>= take
            if self.left == 0:
                self.flush()

    def flush(self):
        self.out.append(self.cur)
        self.cur, self.left = 0, 8


def encode(values, seed="Test Seed", gear=(), excluded=(), version="1.2.0"):
    w = Writer()
    for i, o in enumerate(opts):
        if o == "STARTINGGEAR":
            for k in range(nreg):
                w.write(1 if k in gear else 0, 1)
            for _ in range(nprog):
                w.write(0, 3)
        elif o == "EXCLUDEDLOCATIONS":
            for n in names:
                w.write(1 if n in excluded else 0, 1)
        else:
            w.write(values.get(o, 0), bits[i])
    w.flush()
    return base64.b64encode(version.encode() + b"\0" + seed.encode() + b"\0" + bytes(w.out)).decode()


def run(binary, link):
    return subprocess.run([binary, link], capture_output=True, text=True, check=True).stdout


def main():
    tmp = Path(tempfile.mkdtemp())
    binary = str(tmp / "h")
    subprocess.run(["clang", "-std=gnu11", "-w", "-I", SDK, str(ROOT / "dev/permalink_harness.c"), "-o", binary],
                   check=True)
    always = 1 << CAT["ALWAYS_PROGRESSION"]

    out = run(binary, encode({}))
    assert "seed=Test Seed" in out and "version=1.2.0" in out, out
    assert f"categories={always:08x}" in out and "excluded=0" in out, out

    out = run(binary, encode({"PROGRESSDUNGEONS": 1, "PROGRESSGREATFAIRIES": 1, "PROGRESSPLATFORMSRAFTS": 1,
                              "OPENDRC": 1, "SKIPREFIGHTS": 1, "REMOVESWORDS": 1, "PROGRESSIVEMAGICALWAYSDOUBLE": 1}))
    want = always | 1 << CAT["DUNGEON"] | 1 << CAT["GREAT_FAIRY"] | 1 << CAT["PLATFORM"] | 1 << CAT["RAFT"]
    assert f"categories={want:08x}" in out, out
    assert "open_drc=1 skip=1 swords=1 magic=1" in out and "race=0" in out, out

    assert "race=1" in run(binary, encode({"PROGRESSDUNGEONS": 2}))

    # settings that come after the starting gear and the excluded locations must still line up
    lg = re.findall(r'"(\w[^"]*? - [^"]*)\\0"', (ROOT / "src/logic_data.h").read_text())
    picks = [n for n in names if n in lg][::40][:6] + [names[0], names[-1]]
    out = run(binary, encode({"OPENDRC": 1, "STARTINGHC": 5, "BLUECHU": 63}, gear={0, 9, 59}, excluded=set(picks)))
    assert "open_drc=1" in out and f"excluded={len(picks)}" in out, out
    for n in picks:
        if n in lg:
            assert f"excluded: {n}\n" in out, (n, out)

    assert run(binary, "not a permalink!").strip() == "unreadable"
    assert run(binary, encode({})[:20]).strip() == "unreadable"
    print("all passed")


main()
