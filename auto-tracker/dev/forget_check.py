#!/usr/bin/env python3
"""Remove one check from a collected-<key>.bin, so it shows in the list again.

    python3 dev/forget_check.py collected-1a2b3c4d.bin "Southern Fairy Island - Sunken Treasure"

collected-<key>.bin is a file the mod writes, one per save file and seed (the key comes from the player name and the seed name;
the newest file is the one you just played): a u32 count (bit 31 set: the records carry a sequence number), then per check a u32 FNV-1a hash of its name, a u8 item id
and, when bit 31 is set, a u32 sequence number (all big endian). Close the game first. A backup is written next to it as <file>.bak.
"""
import shutil
import struct
import sys


def fnv1a(text):
    h = 0x811C9DC5
    for b in text.encode("utf-8"):
        h = ((h ^ b) * 0x01000193) & 0xFFFFFFFF
    return h


def forget(data, name):
    """(new bytes, number of entries removed)."""
    head = struct.unpack_from(">I", data, 0)[0]
    count, step = head & 0x7FFFFFFF, 9 if head & 0x80000000 else 5
    if len(data) != 4 + step * count:
        raise ValueError("the file has an unexpected size")
    want = fnv1a(name)
    kept = [data[4 + step * i:4 + step * (i + 1)] for i in range(count) if struct.unpack_from(">I", data, 4 + step * i)[0] != want]
    return struct.pack(">I", len(kept) | (head & 0x80000000)) + b"".join(kept), count - len(kept)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    path, name = sys.argv[1:]
    data = open(path, "rb").read()
    new, removed = forget(data, name)
    if not removed:
        sys.exit("%r is not in %s" % (name, path))
    shutil.copyfile(path, path + ".bak")
    open(path, "wb").write(new)
    print("removed %d entry; %d checks left (backup: %s.bak)" % (removed, struct.unpack_from(">I", new, 0)[0] & 0x7FFFFFFF, path))


if __name__ == "__main__":
    main()
