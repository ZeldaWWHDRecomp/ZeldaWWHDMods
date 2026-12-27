#!/usr/bin/env python3
"""Remove one check from the mod's saved sets, so it shows in the list again.

    python3 dev/forget_check.py <the mod's data folder> "Southern Fairy Island - Sunken Treasure"

The folder holds collected-<key>.bin, one per save file and seed (the key comes from the save slot, the player name and the seed
name; the newest file is the one you just played), and the snapshots sc<n>-<key>.bin the mod takes at each save. The check is
removed from all of them, because a snapshot would bring it back when the file is loaded. Each file is: for snapshots, the
save count (u16); then a u32 count (bit 31 set: an older file, whose records carry a number that is ignored now), then per check
a u32 FNV-1a hash of its name, a u8 item id and, when bit 31 is set, a u32 number that is ignored (all big endian). Close the
game first. A backup is written next to each changed file as <file>.bak. A path to a single file works too.
"""
import glob
import os
import shutil
import struct
import sys


def fnv1a(text):
    h = 0x811C9DC5
    for b in text.encode("utf-8"):
        h = ((h ^ b) * 0x01000193) & 0xFFFFFFFF
    return h


def forget(data, name, header=0):
    """(new bytes, number of entries removed); `header` is 2 for a snapshot, which starts with its save count."""
    head = struct.unpack_from(">I", data, header)[0]
    count, step = head & 0x7FFFFFFF, 9 if head & 0x80000000 else 5
    if len(data) != header + 4 + step * count:
        raise ValueError("the file has an unexpected size")
    want = fnv1a(name)
    base = header + 4
    kept = [data[base + step * i:base + step * (i + 1)] for i in range(count) if struct.unpack_from(">I", data, base + step * i)[0] != want]
    return data[:header] + struct.pack(">I", len(kept) | (head & 0x80000000)) + b"".join(kept), count - len(kept)


def forget_in(path, name):
    """Removes the check from one file (or from every set and snapshot in a folder); the number of entries removed."""
    if os.path.isdir(path):
        files = glob.glob(os.path.join(path, "collected-*.bin")) + glob.glob(os.path.join(path, "sc?-*.bin"))
    else:
        files = [path]
    total = 0
    for f in files:
        data = open(f, "rb").read()
        new, removed = forget(data, name, 2 if os.path.basename(f).startswith("sc") else 0)
        if removed:
            shutil.copyfile(f, f + ".bak")
            open(f, "wb").write(new)
            total += removed
    return total


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    path, name = sys.argv[1:]
    removed = forget_in(path, name)
    if not removed:
        sys.exit("%r is not in %s" % (name, path))
    print("removed %d entries (backups: <file>.bak)" % removed)


if __name__ == "__main__":
    main()
