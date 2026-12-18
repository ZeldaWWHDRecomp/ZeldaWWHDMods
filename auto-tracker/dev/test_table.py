#!/usr/bin/env python3
"""Tests for dev/dump_chest_table.py, dev/gen_chest_table.py and src/collected.c.

    python3 dev/test_table.py [SDK_INCLUDE_DIR]

A tiny extracted game folder (Yaz0 > SARC > BFRES > dzr) is built on the fly, the dump tool reads it, the generator turns
the result into a header, and the native collected.c is built with that header and driven with pretend save flags.
"""
import json
import os
import re
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "dev"))
import locdata  # noqa: E402
import dump_chest_table as pr  # noqa: E402

CHART_ITEM, DRC_KEY_ITEM = 0xA3, 0x40  # Dragon Tingle Statue, Dragon Roost Cavern Small Key (item_data.yaml)


def yaz0_literal(data):
    out = bytearray(b"Yaz0" + struct.pack(">I", len(data)) + bytes(8))
    for i in range(0, len(data), 8):
        chunk = data[i:i + 8]
        out.append(0xFF)
        out += chunk
    return bytes(out)


def yaz0_copy(data):
    body = bytes([0b10000000, data[0], ((len(data) - 1 - 2) << 4), 0])
    return b"Yaz0" + struct.pack(">I", len(data)) + bytes(8) + body


def sarc(files):
    names, nodes, datas = b"", [], b""
    for name, d in sorted(files.items()):
        nodes.append((len(names) // 4, len(datas), len(datas) + len(d)))
        names += name.encode() + b"\0"
        names += b"\0" * (-len(names) % 4)
        datas += d + b"\0" * (-len(d) % 4)
    sfat = b"SFAT" + struct.pack(">HHI", 12, len(nodes), 0)
    for so, s, e in nodes:
        sfat += struct.pack(">IIII", 0, 0x01000000 | so, s, e)
    sfnt = b"SFNT" + struct.pack(">HH", 8, 0) + names
    doff = 0x14 + len(sfat) + len(sfnt)
    doff += -doff % 0x10
    head = b"SARC" + struct.pack(">HHIIHH", 0x14, 0xFEFF, doff + len(datas), doff, 0x100, 0)
    return head + sfat + sfnt + b"\0" * (doff - 0x14 - len(sfat) - len(sfnt)) + datas


def bfres(name, payload):
    f = bytearray(0x200)
    f[:4] = b"FRES"
    g = 0x20 + 44
    struct.pack_into(">i", f, g, 0x80 - g)
    struct.pack_into(">ii", f, 0x80, 0, 1)
    e = 0x80 + 8 + 16
    f[0x100:0x100 + len(name) + 1] = name.encode() + b"\0"
    struct.pack_into(">i", f, e + 8, 0x100 - (e + 8))
    struct.pack_into(">i", f, e + 12, 0x120 - (e + 12))
    struct.pack_into(">ii", f, 0x120, 0x20, len(payload))
    f[0x140:0x140 + len(payload)] = payload
    return bytes(f)


def entry(name, params, rot_z=0, scaled=False):
    b = name.encode().ljust(8, b"\0") + struct.pack(">I", params) + struct.pack(">fff", 1, 2, 3) + struct.pack(">HHHH", 0, 0, rot_z, 0xFFFF)
    return b + (bytes(4) if scaled else b"")


def dzr(tags):
    table, body, base = b"", b"", 4 + 12 * len(tags)
    for tag, entries in tags:
        table += tag.encode() + struct.pack(">II", len(entries), base + len(body))
        body += b"".join(entries)
    return struct.pack(">I", len(tags)) + table + body


def check(cond, msg):
    if not cond:
        raise SystemExit("FAIL: " + msg)
    print("ok  ", msg)


CONFIRMED = len(json.loads((ROOT / "dev/confirmed_chests.json").read_text())["chests"])  # added to every generated table


def run_harness(binary, folder, script):
    out = subprocess.run([str(binary), str(folder)], input=script, capture_output=True, text=True, check=True).stdout
    return out.splitlines()


def main():
    # archives
    check(pr.yaz0(yaz0_copy(b"AAAAAAAAAA")) == b"AAAAAAAAAA", "yaz0 back-reference")
    check(pr.yaz0(b"nope") == b"" and pr.yaz0(yaz0_literal(b"hello world!")) == b"hello world!", "yaz0 literals and rejects")
    check(pr.fnv1a("") == 0x811C9DC5 and pr.fnv1a("a") == 0xE40C292C, "fnv1a")

    # a tiny extracted game: stage TestS room 3 holds two chests (flags 5 and 9)
    game = Path(tempfile.mkdtemp()) / "game"
    stage_dir = game / "content/Common/Stage"
    stage_dir.mkdir(parents=True)
    for d in ("code", "meta"):
        (game / d).mkdir()
    c1 = entry("takara", (5 << 7) | 0x3F, rot_z=CHART_ITEM << 8)
    c2 = entry("takara", (9 << 7) | 0x3F, rot_z=DRC_KEY_ITEM << 8)
    room = dzr([("TRE0", [c1, c2])])
    (stage_dir / "TestS_Room3.szs").write_bytes(yaz0_literal(sarc({"Room3.bfres": bfres("room.dzr", room)})))
    path = "content/Common/Stage/TestS_Room3.szs@YAZ0@SARC@Room3.bfres@BFRES@room.dzr"
    off = 4 + 12
    check(pr.stage_of(path) == "TestS", "stage name from a path")
    check(pr.stage_of("content/Common/Pack/szs_permanent1.pack@SARC@sea_Room1.szs@YAZ0@SARC@Room1.bfres@BFRES@room.dzr") == "sea", "stage name from a pack path")

    # the real locations of the real names the logic knows, pointed at the fixture
    locdata.CHESTS = [("Dragon Roost Cavern - Tingle Statue Chest", [(path, [off])]),
                      ("Dragon Roost Cavern - Big Key Chest", [(path, [off + 0x20])]),
                      ("Missing - Chest", [("content/Common/Stage/Nope_Room1.szs@YAZ0@SARC@Room1.bfres@BFRES@room.dzr", [4])])]
    locdata.BOSSES = [("Dragon Roost Cavern - Gohma Heart Container", 3)]
    table = pr.build(lambda rel: (game / rel).read_bytes())
    check([c["name"] for c in table["chests"]] == ["Dragon Roost Cavern - Big Key Chest", "Dragon Roost Cavern - Tingle Statue Chest"]
          and [c["skipped"] if False else 1 for c in table["chests"]], "dump: two chests found")
    by = {c["name"]: c for c in table["chests"]}
    check(by["Dragon Roost Cavern - Tingle Statue Chest"] == {"name": "Dragon Roost Cavern - Tingle Statue Chest", "stage": "TestS", "flag": 5}, "dump: stage and flag, and no item (it depends on the seed)")
    check(by["Dragon Roost Cavern - Big Key Chest"]["flag"] == 9, "dump: second chest flag")
    check([s["name"] for s in table["skipped"]] == ["Missing - Chest"], "dump: an unreadable chest is reported")

    # shared flag -> neither chest is used
    saved = locdata.CHESTS
    locdata.CHESTS = [("Dragon Roost Cavern - Tingle Statue Chest", [(path, [off])]), ("Dragon Roost Cavern - Big Key Chest", [(path, [off])])]
    rep = pr.build(lambda rel: (game / rel).read_bytes())
    check(rep["chests"] == [] and len(rep["skipped"]) == 2 and all("shares stage TestS flag 5" in s["why"] for s in rep["skipped"]), "dump: chests sharing a flag are left out, with the reason")
    locdata.CHESTS = saved

    # the survey of sunken treasures and item actors lists the raw entries
    locdata.TREASURES = [("Test - Sunken Treasure", [(path, [off, off + 0x20])]), ("Test - Gone", [(path, [3])])]
    locdata.ACTORS = []
    rows = pr.survey(lambda rel: (game / rel).read_bytes())
    check(rows[0]["entries"][0]["params"] == "0x%08X" % ((5 << 7) | 0x3F) and rows[0]["entries"][1]["actor"] == "takara" and rows[1]["entries"][0].get("why") == "no actor entry",
          "survey: raw entries are listed, and an unreadable one says why")

    # the door survey lists door entries of a dungeon's rooms, with the raw bytes
    door_room = bfres("room.dzr", dzr([("ACTR", [entry("KNOB00D", 0x1234ABCD), entry("Kmtub", 0)]), ("DOOR", [entry("Dr_tst", 7)])]))
    (stage_dir / "TestD_Room2.szs").write_bytes(yaz0_literal(sarc({"Room2.bfres": door_room})))
    result = pr.door_survey(lambda rel: (game / rel).read_bytes(), stages=("TestD",), max_room=3)
    doors = result["TestD"]["2"]["doors"]
    check([d["name"] for d in doors] == ["KNOB00D", "Dr_tst"] and doors[0]["params"] == "0x1234ABCD" and len(doors[0]["raw"]) == 64
          and result["TestD"]["2"]["names"]["Kmtub"] == 1 and result["TestD"]["2"]["chunks"]["DOOR"] == [1, 32],
          "door survey: door chunks and door-like actors are listed raw, other actors only counted, the entry size is inferred")
    door_room2 = bfres("room.dzr", dzr([("Door", [entry("", 0x0102030A)]), ("ACTR", [entry("Kmtub", 0)])]))
    (stage_dir / "TestD_Room3.szs").write_bytes(yaz0_literal(sarc({"Room3.bfres": door_room2})))
    result = pr.door_survey(lambda rel: (game / rel).read_bytes(), stages=("TestD",), max_room=3)
    check(result["TestD"]["3"]["doors"][0]["tag"] == "Door" and result["TestD"]["3"]["doors"][0]["params"] == "0x0102030A",
          "door survey: a chunk tagged Door (mixed case) is found")

    # the event survey lists the bytes around an event location's item and where the known event bits occur
    script = bytes(range(64)) + bytes(0x100) + b"\x0B\x08" + bytes(30) + b"TestEvent\0" + bytes(60)
    script = (b"\0\0\0\x40" + b"\0\0\0\x01") + script[8:]
    (stage_dir / "TestE_Stage.szs").write_bytes(yaz0_literal(sarc({"Stage.bfres": bfres("event_list.dat", script)})))
    locdata.EVENTS = [("Test - Event", "content/Common/Stage/TestE_Stage.szs@YAZ0@SARC@Stage.bfres@BFRES@event_list.dat", 0x150, 0x16E),
                      ("Test - Missing", "content/Common/Stage/None_Stage.szs@YAZ0@SARC@Stage.bfres@BFRES@event_list.dat", 5, 5)]
    result = pr.event_survey(lambda rel: (game / rel).read_bytes())
    ev = result["TestE_Stage.szs event_list.dat"]
    check(ev["header"][0] == "0x40" and ev["needles"]["0x0B08"][0]["offset"] == 0x140 and "item_window" in ev["locations"][0]
          and bytes.fromhex(ev["locations"][0]["name_window"]).find(b"TestEvent") > 0
          and result["None_Stage.szs event_list.dat"]["locations"][0]["why"] == "file not readable",
          "event survey: header, tables, the bytes around each location and the known event bits are listed")

    # compare (another region's dump)
    other = json.loads(json.dumps(table))
    check(pr.compare(table, other) == [], "verify: identical tables")
    other["chests"][0]["flag"] = 3
    check(len(pr.compare(table, other)) == 1, "verify: a differing flag is reported")

    # generator
    work = Path(tempfile.mkdtemp())
    (work / "chest_table.json").write_text(json.dumps(table))
    subprocess.run([sys.executable, str(ROOT / "dev/gen_chest_table.py"), str(work / "chest_table.json"), "--out", str(work / "chest_table.h")], check=True, capture_output=True)
    header = (work / "chest_table.h").read_text()
    # two chests from the test dump plus the one in dev/confirmed_chests.json
    check(("#define AT_CHEST_COUNT %d" % (2 + CONFIRMED)) in header and "'T', 'e', 's', 't', 'S', '\\0'" in header and "#define AT_BOSS_COUNT 6" in header, "generator: header with both chests and the six bosses")
    shipped = (ROOT / "src/chest_table.h").read_text()
    check("#define AT_BOSS_COUNT 6" in shipped, "the shipped header has the bosses")


    # chests of one stage that share a flag but sit in different rooms (the Great Sea): told apart by room
    for room in (1, 2):
        rd = dzr([("TRE0", [entry("takara", (6 << 7) | 0x3F, rot_z=(0x20 + room) << 8)])])
        (stage_dir / ("TestR_Room%d.szs" % room)).write_bytes(yaz0_literal(sarc({"Room%d.bfres" % room: bfres("room.dzr", rd)})))
    rp = lambda n: "content/Common/Stage/TestR_Room%d.szs@YAZ0@SARC@Room%d.bfres@BFRES@room.dzr" % (n, n)
    NEEDLE, BOMB = "Needle Rock Isle - Chest", "Bomb Island - Lookout Platform Defeat Enemies"
    locdata.CHESTS = [(NEEDLE, [(rp(1), [off])]), (BOMB, [(rp(2), [off])])]
    sea = pr.build(lambda rel: (game / rel).read_bytes())
    check({(c["name"], c["flag"], c["room"]) for c in sea["chests"]} == {(NEEDLE, 6, 1), (BOMB, 6, 2)} and sea["skipped"] == [],
          "dump: chests sharing a flag in different rooms are kept, with their room")
    locdata.CHESTS = [(NEEDLE, [(rp(1), [off])]), (BOMB, [(rp(1), [off])])]
    check(len(pr.build(lambda rel: (game / rel).read_bytes())["skipped"]) == 2, "dump: the same flag in the same room is still left out")
    locdata.CHESTS = [("Dragon Roost Cavern - Mini Boss", [(path, [off + 0x200])])]
    why = pr.build(lambda rel: (game / rel).read_bytes())["skipped"][0]["why"]
    check("offset" in why, "dump: an unreadable chest says what it found instead")
    locdata.CHESTS = saved

    # the mod side
    sdk = sys.argv[1] if len(sys.argv) > 1 else os.environ.get("SDK", "")
    if not sdk or not (Path(sdk) / "wwhd_guest.h").exists():
        print("skipped the native collected.c test (pass the SDK include dir)")
        return
    binary = Path(tempfile.mkdtemp()) / "harness"
    subprocess.run(["gcc", "-I" + sdk, "-I" + str(ROOT / "src"), '-DAT_TEST_TABLE="%s"' % (work / "chest_table.h"), "-o", str(binary),
                    str(ROOT / "dev/collected_harness.c")], check=True)
    run = tempfile.mkdtemp()
    STATUE = "Dragon Roost Cavern - Tingle Statue Chest"
    BOSS = "Dragon Roost Cavern - Gohma Heart Container"
    out = run_harness(binary, run, "\n".join([
        "flags sea 0 0x20 0 0 0 0 0 0",          # another stage's chest bits: nothing
        "flags TestS 1 0x20 0 0 0 0 0 0",        # in the stage, flag 5 set: the statue chest
        "items 163",                              # seen only through the save: its item is unknown
        "flags testS 1 0x20 0 0 0 0 0 0",        # same state again: no change
        "flags sea 0 0 0 0 0 0 0 0",             # elsewhere: still collected
        "flags sea 0 0 0 0x10 0 0 0 0",          # DRC boss bit
        "save",
        "list"]))
    check(out[0] == "changed 0 count 0", "another stage's chest bits collect nothing")
    check(out[1] == "changed 1 count 1", "a chest whose flag is set in its stage is collected")
    check(out[2].endswith("sure 0"), "an item is not learned from a flag alone")
    check(out[3] == "changed 0 count 1", "no change when nothing changed (stage name compares without case)")
    check(out[4] == "changed 0 count 1", "collected stays collected away from the stage")
    check(out[5] == "changed 1 count 2", "the boss heart container flag collects the boss")
    check("done " + BOSS in out and "done " + STATUE in out, "list names")

    # dungeon item pickups: a bit of the saved record counts, the working copy counts inside the stage
    run3 = tempfile.mkdtemp()
    out = run_harness(binary, run3, "\n".join([
        "pickup sea 0 0x8 1 0x4",                 # M_NewD2's record has bit 2 (not the nest's bit 3): nothing
        "pickup sea 0 0 1 0x8",                   # the saved record has bit 3: Bird's Nest
        "list"]))
    check(out[0] == "changed 0 count 0" and out[1] == "changed 1 count 1" and "done Dragon Roost Cavern - Bird's Nest" in out,
          "an item pickup bit in a dungeon's saved record collects the check, a bit of another stage does not")
    run3 = tempfile.mkdtemp()
    out = run_harness(binary, run3, "pickup M_Dai 6 0x4000 0 0\nlist")
    check(out[0] == "changed 1 count 1" and "done Earth Temple - Second Crypt Casket" in out,
          "inside the stage, the working copy's item bits count")

    # the game opens a chest: collected at once, and its item is learned
    run2 = tempfile.mkdtemp()
    out = run_harness(binary, run2, "flags TestS 1 0 0 0 0 0 0 0\nchest 0x480 105 -1\nlist\nchest 0x280 163 -1\nitems 163\nitems 64\nlist")
    check("done Dragon Roost Cavern - Big Key Chest" in out and out.count("done " + STATUE) == 1, "an opened chest is collected the moment it opens")
    check(any(l.startswith("item 163") and l.endswith("sure 1") for l in out) and any(l.startswith("item 64") and l.endswith("sure 0") for l in out),
          "and the item it held becomes a known item (a Tingle statue), others stay unknown")
    # a chest seen first through its flag learns its item when it opens later
    out = run_harness(binary, run, "saves 2\nflags TestS 1 0 0 0 0 0 0 0\nchest 0x280 163 -1\nitems 163\nsave")
    check(out[-2].startswith("item 163") and out[-2].endswith("sure 1"), "a chest collected from its flag learns its item when it opens")


    # room-qualified chests: only the chest hook can collect them, and only in the right room
    (work / "sea.json").write_text(json.dumps(sea))
    subprocess.run([sys.executable, str(ROOT / "dev/gen_chest_table.py"), str(work / "sea.json"), "--out", str(work / "sea.h")], check=True, capture_output=True)
    sea_bin = Path(tempfile.mkdtemp()) / "harness_sea"
    subprocess.run(["gcc", "-I" + sdk, "-I" + str(ROOT / "src"), '-DAT_TEST_TABLE="%s"' % (work / "sea.h"), "-o", str(sea_bin), str(ROOT / "dev/collected_harness.c")], check=True)
    out = run_harness(sea_bin, tempfile.mkdtemp(), "flags TestR 0 0x40 0 0 0 0 0 0\nlist")
    check(not any(l.startswith("done") for l in out), "a room chest is not collected from the flag alone")
    out = run_harness(sea_bin, tempfile.mkdtemp(), "flags TestR 0 0 0 0 0 0 0 0\nchest 0x300 33 2\nlist")
    check([l for l in out if l.startswith("done")] == ["done " + BOMB], "the chest hook collects the chest of its own room only")
    out = run_harness(sea_bin, tempfile.mkdtemp(), "flags TestR 0 0 0 0 0 0 0 0\nchest 0x300 34 1\nlist")
    check([l for l in out if l.startswith("done")] == ["done " + NEEDLE], "and the other room's chest the same way")
    out = run_harness(sea_bin, tempfile.mkdtemp(), "flags TestR 0 0 0 0 0 0 0 0\nchest 0x300 34 5\nlist")
    check(not any(l.startswith("done") for l in out), "a chest in a room the table does not have collects nothing")

    # two chests of one room that share a flag are told apart by their actor parameters (the shipped table)
    real_bin = Path(tempfile.mkdtemp()) / "harness_real"
    subprocess.run(["gcc", "-I" + sdk, "-I" + str(ROOT / "src"), "-o", str(real_bin), str(ROOT / "dev/collected_harness.c")], check=True)
    out = run_harness(real_bin, tempfile.mkdtemp(), "flags sea 0 0 0 0 0 0 0 0\nchest 0xFF0FF105 72 49\nlist")
    check(len([l for l in out if l.startswith("done")]) == 1, "the first of two chests sharing a flag collects only its own check")
    out = run_harness(real_bin, tempfile.mkdtemp(), "flags sea 0 0 0 0 0 0 0 0\nchest 0xFF0FF105 72 49\nchest 0xFF0E4108 74 49\nlist")
    check(len([l for l in out if l.startswith("done")]) == 2, "and the second one collects the other")

    # a check collected from story event bits (every listed bit must be set)
    out = run_harness(real_bin, tempfile.mkdtemp(), "flags sea 0 0 0 0 0 0 0 0\nevent 11 0x08\nevent 12 0x40\nlist")
    check(out[1] == "changed 0 count 0" and out[2] == "changed 1 count 1" and len([l for l in out if l.startswith("done")]) == 1,
          "an event check is collected only when all its bits are set")

    # a sunken treasure is collected when the salvage in its sea room ends
    out = run_harness(real_bin, tempfile.mkdtemp(), "flags sea 0 0 0 0 0 0 0 0\nsalvage 32 45\nlist")
    check(len([l for l in out if l.startswith("done")]) == 1, "a salvage in the Headstone Island room collects its check")
    out = run_harness(real_bin, tempfile.mkdtemp(), "flags sea 0 0 0 0 0 0 0 0\nsalvage 32 0\nlist")
    check(not any(l.startswith("done") for l in out), "a salvage in a room without a table entry collects nothing")
    # Rock Spire Isle has two gunboats in room 16; only chart save number 0 (the southeast one) is a check
    out = run_harness(real_bin, tempfile.mkdtemp(), "flags sea 0 0 0 0 0 0 0 0\nocto 16 1\nlist")
    check(not any(l.startswith("done") for l in out), "the other Rock Spire gunboat is not a check")
    out = run_harness(real_bin, tempfile.mkdtemp(), "flags sea 0 0 0 0 0 0 0 0\nocto 16 0\nlist")
    check(len([l for l in out if l.startswith("done")]) == 1, "the southeast Rock Spire gunboat is collected")

    # forget_check.py removes one check from the set and its snapshots
    sys.path.insert(0, str(ROOT / "dev"))
    import forget_check
    fold = tempfile.mkdtemp()
    run_harness(real_bin, fold, "flags sea 0 0 0 0 0 0 0 0\nsalvage 32 45\nsalvage 10 47\nsave\nlist")
    check(len(list(Path(fold).glob("collected-*.bin"))) == 1, "the set of a save file is kept in its own collected-<key>.bin")
    check(len(list(Path(fold).glob("sc?-*.bin"))) >= 1, "and a snapshot of it is taken at each save")
    removed = forget_check.forget_in(fold, "Headstone Island - Sunken Treasure")
    out = run_harness(real_bin, fold, "saves 2\nflags sea 0 0 0 0 0 0 0 0\nlist")
    check(removed >= 2 and len([l for l in out if l.startswith("done")]) == 1, "forget_check: one check leaves the set and its snapshots, the other stays")

    # one set per save file and seed
    def done(out):
        return sorted(l for l in out if l.startswith("done"))
    FLAGS = "flags sea 0 0 0 0 0 0 0 0\n"
    fold = tempfile.mkdtemp()
    out = run_harness(real_bin, fold, "name Aaa\n" + FLAGS + "salvage 32 45\nsave\nname Bbb\n" + FLAGS + "list\nname Aaa\n" + FLAGS + "list")
    check([l for l in out if l.startswith("changed")] == ["changed 0 count 0", "changed 0 count 0", "changed 0 count 1"] and len(done(out)) == 1, "another save file starts with nothing collected, and the first file gets its set back")
    out = run_harness(real_bin, fold, "saves 2\nname Aaa\nseed SeedOne\n" + FLAGS + "list\nseed SeedTwo\n" + FLAGS + "list")
    check(not done(out), "the same player name with another seed has its own set")
    out = run_harness(real_bin, fold, "saves 2\nname Aaa\n" + FLAGS + "list")
    check(len(done(out)) == 1, "and the file without a seed is still there")
    # checks done after the last save are taken back (snapshots of the set, one per save count)
    def letters(out):
        return [l for l in out if l.startswith("letters")]
    fold = tempfile.mkdtemp()
    run_harness(real_bin, fold, FLAGS + "salvage 32 45\nsave\nsalvage 10 47\nlist")
    out = run_harness(real_bin, fold, "saves 2\n" + FLAGS + "list")
    check(len(done(out)) == 1, "after a crash, the check done after the last save is taken back when the file is seen again")
    out = run_harness(real_bin, fold, "saves 2\n" + FLAGS + "list")
    check(len(done(out)) == 1, "and the saved check stays")
    fold = tempfile.mkdtemp()
    run_harness(real_bin, fold, FLAGS + "salvage 32 45\nsalvage 10 47\nsave\nlist")
    out = run_harness(real_bin, fold, "saves 2\n" + FLAGS + "list")
    check(len(done(out)) == 2, "checks done before a save stay after a restart")
    fold = tempfile.mkdtemp()
    out = run_harness(real_bin, fold, FLAGS + "salvage 32 45\nsave\nsalvage 10 47\nload 2\nlist")
    check([l for l in out if l.startswith("loaded")] == ["loaded count 1"] and len(done(out)) == 1, "loading the same save again (same save count) takes back what was done since its last save")
    out = run_harness(real_bin, tempfile.mkdtemp(), FLAGS + "salvage 32 45\nsave\nload 2\nlist")
    check(len(done(out)) == 1, "and what was saved stays")
    out = run_harness(real_bin, tempfile.mkdtemp(), FLAGS + "salvage 32 45\nsave\nsalvage 10 47\nsave\nsalvage 11 48\nload 2\nlist")
    check(len(done(out)) == 1, "an older save takes back what was done after it")
    fold = tempfile.mkdtemp()
    out = run_harness(real_bin, fold, FLAGS + "salvage 32 45\nsave\nsalvage 10 47\nsave\nsalvage 11 48\nload 2\nlist")
    check([l for l in out if l.startswith("loaded")] == ["loaded count 1"] and len(done(out)) == 1, "an older save (a lower save count) takes back what was done after it")
    fold = tempfile.mkdtemp()
    out = run_harness(real_bin, fold, "saves 9\n" + FLAGS + "salvage 32 45\nsave\nlist")
    out = run_harness(real_bin, fold, "saves 10\n" + FLAGS + "list")
    check(len(done(out)) == 1, "the snapshot of a save count brings back what was saved with it")
    out = run_harness(real_bin, fold, "saves 100\n" + FLAGS + "list")
    check(len(done(out)) == 1, "a save without a snapshot keeps what is there")
    # the seed of the file in play is changed (a wrong permalink corrected): what was collected stays
    fold = tempfile.mkdtemp()
    out = run_harness(real_bin, fold, "name Aaa\nseed Wrong\nslot 0\n" + FLAGS + "salvage 32 45\nseed Right\n" + FLAGS + "save\nlist")
    check(len(done(out)) == 1, "a corrected seed keeps the checks done under the wrong one")
    out = run_harness(real_bin, fold, "name Aaa\nseed Right\nslot 0\nsaves 2\n" + FLAGS + "list")
    check(len(done(out)) == 1, "and they are saved under the new seed")
    out = run_harness(real_bin, fold, "name Aaa\nseed Wrong\nslot 0\n" + FLAGS + "list")
    check(not done(out), "the wrong seed is left empty")
    # Delivery Bag letters: part of the snapshots, so they are taken back like the checks; cleared by a new file
    fold = tempfile.mkdtemp()
    out = run_harness(real_bin, fold, "name Aaa\nslot 0\nbag 1 152\nbag 0\nsave\nbag 0\n")
    check(letters(out) == ["letters 1", "letters 1", "letters 1"], "a letter the bag showed stays after it is handed over")
    out = run_harness(real_bin, fold, "name Aaa\nslot 0\nsaves 2\nbag 0\n")
    check(letters(out) == ["letters 1"], "and after a restart")
    fold = tempfile.mkdtemp()
    run_harness(real_bin, fold, "name Aaa\nslot 0\nbag 1 152\nsave\nbag 1 153\nbag 0\n")
    out = run_harness(real_bin, fold, "name Aaa\nslot 0\nsaves 2\nbag 0\n")
    check(letters(out) == ["letters 1"], "a letter received after the last save is forgotten after a crash")
    out = run_harness(real_bin, tempfile.mkdtemp(), "name Aaa\nslot 0\nbag 1 152\nsave\nbag 1 153\nload 2\nbag 0\n")
    check(letters(out)[-1] == "letters 1", "and when the same save is loaded again")
    fold = tempfile.mkdtemp()
    run_harness(real_bin, fold, "name Aaa\nslot 0\nbag 1 152\nbag 1 153\nsave\nbag 0\n")
    out = run_harness(real_bin, fold, "name Aaa\nslot 0\nsaves 2\nbag 0\n")
    check(letters(out) == ["letters 3"], "letters received before the last save stay")
    out = run_harness(real_bin, fold, "name Aaa\nslot 0\nsaves 3\nbag 0\nbag 1 154\nsaves 0\nbag 0\n")
    check(letters(out)[-1] == "letters 0", "a new save file starts without letters")
    # two files with the same name and seed, told apart by the save slot
    fold = tempfile.mkdtemp()
    out = run_harness(real_bin, fold, "name Aaa\nseed S\nslot 0\n" + FLAGS + "salvage 32 45\nsave\nslot 1\n" + FLAGS + "list\nslot 0\n" + FLAGS + "list")
    check([l for l in out if l.startswith("changed")] == ["changed 0 count 0", "changed 0 count 0", "changed 0 count 1"] and len(done(out)) == 1, "the same name and seed in another save slot has its own set")
    # a new file in the same slot, with the same name and seed, starts empty (save count 0); a loaded file keeps its set
    fold = tempfile.mkdtemp()
    out = run_harness(real_bin, fold, "name Aaa\nseed S\nslot 0\nsaves 3\n" + FLAGS + "salvage 32 45\n" + FLAGS + "saves 0\n" + FLAGS + "saves 1\n" + FLAGS + "list")
    check([l for l in out if l.startswith("changed")] == ["changed 0 count 0", "changed 0 count 1", "changed 0 count 0", "changed 0 count 0"] and not done(out), "a new file in the same slot starts empty")
    out = run_harness(real_bin, fold, "name Aaa\nseed S\nslot 0\nsaves 0\n" + FLAGS + "salvage 32 45\nsaves 0\n" + FLAGS + "list")
    check(len(done(out)) == 1, "checks of a file that is still new are not reset again")
    out = run_harness(real_bin, fold, "name Aaa\nseed S\nslot 0\nsaves 4\n" + FLAGS + "list")
    check(len(done(out)) == 1, "a loaded file keeps its checks")
    # the seed becomes known while the file is in play (a permalink pasted later): what was collected stays
    fold = tempfile.mkdtemp()
    out = run_harness(real_bin, fold, "name Ccc\n" + FLAGS + "salvage 32 45\nseed LateSeed\n" + FLAGS + "list")
    check(len(done(out)) == 1, "a seed that becomes known keeps the checks done so far")
    out = run_harness(real_bin, fold, "name Ccc\nseed LateSeed\n" + FLAGS + "list")
    check(len(done(out)) == 1, "and they are saved under the seed")
    # the old single collected.bin: the first file takes it, a later file starts empty
    fold = tempfile.mkdtemp()
    old = struct.pack(">I", 1) + struct.pack(">I", forget_check.fnv1a("Headstone Island - Sunken Treasure")) + bytes([0xFF])
    (Path(fold) / "collected.bin").write_bytes(old)
    out = run_harness(real_bin, fold, "name Ddd\n" + FLAGS + "list\nname Eee\n" + FLAGS + "list")
    check(len(done(out)) == 1 and "changed 0 count 1" in out, "the old collected.bin goes to the first file seen")
    out = run_harness(real_bin, fold, "name Ddd\n" + FLAGS + "list")
    check(len(done(out)) == 1, "and stays with it")

    # the flag-change log
    watch_bin = Path(tempfile.mkdtemp()) / "harness_watch"
    subprocess.run(["gcc", "-I" + sdk, "-I" + str(ROOT / "src"), "-o", str(watch_bin), str(ROOT / "dev/watch_harness.c")], check=True, capture_output=True)
    script = "stage sea\nstep\nevent 26 0x04\nstep\nstage M_NewD2\nswitch 1 0x20\nstep\nswitch 1 0x20\nitem 0x2\nstep\nitem 0\nstep\n"
    out = subprocess.run([str(watch_bin)], input=script, capture_output=True, text=True, check=True).stdout.splitlines()
    lines = [l for l in out if l.startswith("[watch]")]
    check(len(lines) == 3 and "event bit set: selector 0x00001A04" in lines[0] and "in stage sea" in lines[0], "watch: a story event bit is logged with its selector")
    check("item bit set: 1 in stage M_NewD2" in lines[1] and "item bit cleared: 1" in lines[2], "watch: stage bits are logged, and a new stage only takes a baseline")
    counter = "stage sea\nstep\nplayer 5 0x02\nstep\n" + "".join("player 9 %d\nstep\n" % v for v in range(1, 20))
    out = subprocess.run([str(watch_bin)], input=counter, capture_output=True, text=True, check=True).stdout.splitlines()
    saves = [l for l in out if "save byte" in l]
    check(any("save byte 0x00000005" in l for l in saves) and sum("save byte 0x00000009" in l for l in saves) == 8,
          "watch: a changed player byte is logged, a counter byte stops after a few lines")

    # persistence and a fresh process
    out = run_harness(binary, run, "saves 3\nflags sea 0 0 0 0 0 0 0 0\nlist\nitems 163\nreset\nlist")
    check(out[0] == "changed 0 count 2" and {"done " + BOSS, "done " + STATUE} <= set(out[1:3]), "collected checks survive a restart")
    check(any(l.startswith("item 163") and l.endswith("sure 1") for l in out), "and so do the items learned")
    check("reset count 0" in out and not any(l.startswith("done") for l in out[out.index("reset count 0"):]), "reset forgets everything")
    out = run_harness(binary, run, "saves 3\nflags sea 0 0 0 0 0 0 0 0\nlist")
    check(out[0] == "changed 0 count 0" and not any(l.startswith("done") for l in out), "a reset is saved")

    # the debugging log
    log = subprocess.run([str(binary), tempfile.mkdtemp()], input="flags TestS 1 0x20 0 0 0 0 0 0\nchest 0x280 163 -1\nchest 0x380 105 -1\nchest 0x3C0 7 -1\n",
                         capture_output=True, text=True, check=True).stderr
    check(("[guestmod:auto-tracker] [table] chests in the built-in table: %d" % (2 + CONFIRMED)) in log and ("[table]   matched to tracked locations: %d" % (2 + CONFIRMED)) in log, "log: the table load is reported")
    check("[collect] chest opened: " + STATUE in log or "[chest]" not in log, "log: an opened chest is named once as collected, without the raw actor dump")
    check("[chest] not in the built-in table, stage TestS" in log and "[chest]   flag: 7" in log, "log: an unknown chest says so")
    check("[collect] chest flag set in the save: " + STATUE + " (flag 5, stage number 1)" in log and "[flags]" not in log, "log: a collection is reported, the per-stage flag dump is gone")
    check(all(l.startswith("[guestmod:auto-tracker] [") for l in log.splitlines()), "every line carries the mod and area tags")
    keys_bin = Path(tempfile.mkdtemp()) / "keys_harness"
    subprocess.run(["gcc", "-Wall", "-o", str(keys_bin), str(ROOT / "dev" / "keys_harness.c")], check=True)
    keys_out = subprocess.run([str(keys_bin)], capture_output=True, text=True).stdout
    check("keys: all passed" in keys_out, "keys: opened key doors are counted per dungeon from the switch bits")
    # The port refuses a fixed game address outside the base game on every build but the North American one ("outside
    # verified code/data bounds", tools/recomp/builds.py): code ends at 0x028F0000 and data at 0x104D0000 in what
    # the mod may name, so none of the mod's sources may hold a game address past that.
    for src in sorted((ROOT / "src").glob("*.[ch]")):
        for lit in sorted(set(re.findall(r"\b0x([0-9A-Fa-f]{8})\b", src.read_text()))):
            v = int(lit, 16)
            if 0x02000000 <= v < 0x20000000:
                check(v < 0x028F0000 or 0x10000000 <= v < 0x104D0000, "%s: game address 0x%s is inside the verified range" % (src.name, lit))
    print("all passed")

if __name__ == "__main__":
    main()
