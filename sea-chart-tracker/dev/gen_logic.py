#!/usr/bin/env python3
"""Generate src/logic_data.h from the TWWHD Randomizer's logic files.

The data comes from the port repository (tools/rando/twwhd_rando/logic/data: world.yaml, macros.yaml and
location_data.yaml; TWWHD Randomizer 1.2.0 by SuperDude88 and contributors, MIT). Run it from the mod folder:

    python3 dev/gen_logic.py PORT_CHECKOUT [--report]

Requires PyYAML. The output is committed so the catalogue build needs neither Python nor PyYAML.

What it does:
  * parses every logic expression (and / or / count(n, item) / can_access(area) / 'event' / macros / settings);
  * inlines macros, folds settings to the constants in SETTINGS and compiles each expression to a tiny
    postfix program (see logic.c for the machine);
  * writes the area graph, the events, the locations (with their categories) and the names as plain C data.
"""
import re
import sys
from pathlib import Path

import yaml

# Logic settings the tracker assumes (the randomizer's defaults). A "required boss" is false because bosses are
# only required in race mode; entrances are vanilla.
SETTINGS = {
    "Gohma_Required": False,
    "Kalle_Demos_Required": False,
    "Gohdan_Required": False,
    "Helmaroc_King_Required": False,
    "Jalhalla_Required": False,
    "Molgera_Required": False,
}

# Settings the player switches in the mod's options instead (see items.c): they are logic items that are 1 when the
# option is on. The logic only ever asks "X == true" of them.
SWITCHABLE = ["Open_DRC", "Skip_Refights", "Remove_Swords", "Progressive_Magic_Always_Double"]
# A switchable setting the logic also asks "X == false" of has a second item, 1 exactly when the setting is off.
OFF_ITEM = {"Remove_Swords": "Remove_Swords_Off"}

# Logic variables the mod reads from the save (see items.c). Everything else the logic asks for is "unknown":
# false for a sure check, true for a possible one.
TRACKED = [
    "Hearts", "Progressive_Sword", "Progressive_Shield", "Progressive_Bow", "Progressive_Sail", "Progressive_Wallet",
    "Progressive_Bomb_Bag", "Progressive_Quiver", "Progressive_Picto_Box", "Progressive_Magic_Meter",
    "Wind_Waker", "Grappling_Hook", "Spoils_Bag", "Boomerang", "Deku_Leaf", "Iron_Boots", "Magic_Armor",
    "Bait_Bag", "Bombs", "Delivery_Bag", "Hookshot", "Skull_Hammer", "Power_Bracelets", "Empty_Bottle",
    "Winds_Requiem", "Ballad_of_Gales", "Command_Melody", "Earth_Gods_Lyric", "Wind_Gods_Aria",
    "Song_of_Passing", "Dins_Pearl", "Farores_Pearl", "Nayrus_Pearl",
    "Triforce_Shard_1", "Triforce_Shard_2", "Triforce_Shard_3", "Triforce_Shard_4",
    "Triforce_Shard_5", "Triforce_Shard_6", "Triforce_Shard_7", "Triforce_Shard_8",
    "Dragon_Roost_Cavern_Small_Key", "Dragon_Roost_Cavern_Big_Key",
    "Forbidden_Woods_Small_Key", "Forbidden_Woods_Big_Key",
    "Tower_of_the_Gods_Small_Key", "Tower_of_the_Gods_Big_Key",
    "Earth_Temple_Small_Key", "Earth_Temple_Big_Key",
    "Wind_Temple_Small_Key", "Wind_Temple_Big_Key",
] + SWITCHABLE + list(OFF_ITEM.values())

# Location categories that the settings switch on and off; bit order = CATEGORIES.
CATEGORIES = [
    "Dungeon", "Great Fairy", "Puzzle Secret Cave", "Combat Secret Cave", "Short Side Quest", "Long Side Quest",
    "Spoils Trading", "Minigame", "Free Gift", "Mail", "Platform", "Raft", "Submarine", "Eye Reef Chests",
    "Big Octo", "Gunboat", "Sunken Treasure", "Expensive Purchase", "Misc", "Tingle Chest", "Battle Squid",
    "Savage Labyrinth", "Island Puzzle", "Dungeon Secret", "Obscure", "Always Progression",
]
# Never checks: they hold no item.
EXCLUDED = {"Blue Chu Chu", "Ho Ho Hint"}
# The last fight ends the game, so it is not tracked as a check.
EXCLUDED_NAMES = {"Ganon's Tower - Defeat Ganondorf"}
STANDARD = ["Dungeon", "Great Fairy", "Puzzle Secret Cave", "Free Gift", "Expensive Purchase", "Misc",
            "Always Progression"]

OP_TRUE, OP_FALSE, OP_ITEM, OP_AREA, OP_EVENT, OP_AND, OP_OR = range(7)


def norm(name):
    return re.sub(r"\s+", "_", name.strip())


class Tok:
    def __init__(self, kind, val=None, n=None):
        self.kind, self.val, self.n = kind, val, n

    def __repr__(self):
        return f"{self.kind}:{self.val}"


def tokenize(text):
    out, i = [], 0
    while i < len(text):
        c = text[i]
        if c.isspace():
            i += 1
        elif c in "()":
            out.append(Tok(c))
            i += 1
        elif text.startswith("can_access(", i):
            j = text.index(")", i)
            out.append(Tok("area", text[i + 11:j].strip()))
            i = j + 1
        elif text.startswith("health(", i):
            j = text.index(")", i)
            out.append(Tok("count", "Hearts", int(text[i + 7:j])))
            i = j + 1
        elif text.startswith("count(", i):
            j = text.index(")", i)
            n, item = text[i + 6:j].split(",")
            out.append(Tok("count", norm(item), int(n)))
            i = j + 1
        elif c == "'" and text.find("'", i + 1) < 0:
            i += 1  # a stray quote in the randomizer's data (WT Hub Room exits)
        elif c == "'":
            j = text.index("'", i + 1)
            out.append(Tok("event", norm(text[i + 1:j])))
            i = j + 1
        elif text.startswith("==", i) or text.startswith("!=", i):
            out.append(Tok("cmp", text[i:i + 2]))
            i += 2
        else:
            m = re.match(r"[A-Za-z0-9_]+", text[i:])
            if not m:
                raise ValueError(f"cannot tokenize {text!r} at {i}")
            out.append(Tok("word", m.group(0)))
            i += len(m.group(0))
    return out


class Compiler:
    def __init__(self, macros, areas):
        self.macros = {norm(k): str(v) for k, v in macros.items()}
        self.areas = areas
        self.items = list(TRACKED)
        self.unknown = {}
        self.events = {}

    def item(self, name):
        if name not in self.items:
            self.items.append(name)
            self.unknown[name] = self.unknown.get(name, 0) + 1
        return self.items.index(name)

    def event(self, name):
        return self.events.setdefault(name, len(self.events))

    # Parsing builds tuples: ('T',) ('F',) ('item', idx, n) ('area', idx) ('event', idx) ('and', a, b) ('or', a, b)
    def parse(self, text, depth=0):
        if depth > 20:
            raise ValueError("macro recursion: " + text)
        self.toks, self.pos = tokenize(text), 0
        tree = self.p_or(depth)
        if self.pos != len(self.toks):
            raise ValueError("trailing tokens in " + text)
        return tree

    def p_or(self, d):
        node = self.p_and(d)
        while self.pos < len(self.toks) and self.toks[self.pos].kind == "word" and self.toks[self.pos].val == "or":
            self.pos += 1
            node = self.mk("or", node, self.p_and(d))
        return node

    def p_and(self, d):
        node = self.p_atom(d)
        while self.pos < len(self.toks) and self.toks[self.pos].kind == "word" and self.toks[self.pos].val == "and":
            self.pos += 1
            node = self.mk("and", node, self.p_atom(d))
        return node

    def mk(self, op, a, b):
        if op == "and":
            if a == ("F",) or b == ("F",):
                return ("F",)
            if a == ("T",):
                return b
            if b == ("T",):
                return a
        else:
            if a == ("T",) or b == ("T",):
                return ("T",)
            if a == ("F",):
                return b
            if b == ("F",):
                return a
        return (op, a, b)

    def p_atom(self, d):
        t = self.toks[self.pos]
        self.pos += 1
        if t.kind == "(":
            node = self.p_or(d)
            assert self.toks[self.pos].kind == ")"
            self.pos += 1
            return node
        if t.kind == "area":
            if t.val not in self.areas:
                raise ValueError("unknown area " + t.val)
            return ("area", self.areas[t.val])
        if t.kind == "event":
            return ("event", self.event(t.val))
        if t.kind == "count":
            return ("item", self.item(t.val), t.n)
        assert t.kind == "word", t
        w = t.val
        if self.pos < len(self.toks) and self.toks[self.pos].kind == "cmp":
            op = self.toks[self.pos].val
            val = self.toks[self.pos + 1].val
            self.pos += 2
            if w in SWITCHABLE:
                on = (op == "==") == (val == "true")
                if on:
                    return ("item", self.item(w), 1)
                if w not in OFF_ITEM:
                    raise ValueError("a switchable setting is only used as '%s == true'" % w)
                return ("item", self.item(OFF_ITEM[w]), 1)
            if w not in SETTINGS:
                raise ValueError("unknown setting " + w)
            res = SETTINGS[w] == (val == "true")
            return ("T",) if (res if op == "==" else not res) else ("F",)
        if w == "Nothing" or w == "true":
            return ("T",)
        if w == "false":
            return ("F",)
        if w in SETTINGS:
            return ("T",) if SETTINGS[w] else ("F",)
        if w in self.macros:
            saved = (self.toks, self.pos)
            node = self.parse(self.macros[w], self.depth_guard(d))
            self.toks, self.pos = saved
            return node
        return ("item", self.item(w), 1)

    def depth_guard(self, d):
        return d + 1


class Emitter:
    def __init__(self):
        self.code = [OP_TRUE]  # offset 0 is the shared "always true" program
        self.cache = {}

    def emit(self, tree):
        if tree == ("T",):
            return 0
        key = repr(tree)
        if key in self.cache:
            return self.cache[key]
        off = len(self.code)
        self.walk(tree)
        self.code.append(0xFFFF)  # end marker
        self.cache[key] = off
        return off

    def walk(self, t):
        k = t[0]
        if k == "T":
            self.code.append(OP_TRUE)
        elif k == "F":
            self.code.append(OP_FALSE)
        elif k == "item":
            self.code += [OP_ITEM, t[1], t[2]]
        elif k == "area":
            self.code += [OP_AREA, t[1]]
        elif k == "event":
            self.code += [OP_EVENT, t[1]]
        else:
            self.walk(t[1])
            self.walk(t[2])
            self.code.append(OP_AND if k == "and" else OP_OR)


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if not args:
        sys.exit(__doc__)
    data = Path(args[0]) / "tools/rando/twwhd_rando/logic/data"
    world = yaml.safe_load((data / "world.yaml").read_text())
    macros = yaml.safe_load((data / "macros.yaml").read_text())
    locdata = yaml.safe_load((data / "location_data.yaml").read_text())
    cats = {l["Names"]["English"]: (l.get("Category") or []) for l in locdata}

    area_idx = {a["Name"]: i for i, a in enumerate(world)}
    comp = Compiler(macros, area_idx)
    emit = Emitter()

    # events first so every event has an id before the expressions that use them are emitted
    event_defs = []
    for a in world:
        for name, req in (a.get("Events") or {}).items():
            event_defs.append((area_idx[a["Name"]], comp.event(norm(name)), str(req)))
    exits, locs, loc_ids = [], [], {}
    regions = {}
    for a in world:
        ai = area_idx[a["Name"]]
        for name, req in (a.get("Exits") or {}).items():
            exits.append((ai, area_idx[name], req))
        for name, req in (a.get("Locations") or {}).items():
            # Most areas carry no region tag, but every location is named "<Place> - <what>".
            region = name.split(" - ")[0] if " - " in name else "Other"
            locs.append((ai, name, req, region))
    for ai, ev, req in event_defs:
        pass

    ex_prog = [(f, t, emit.emit(comp.parse(str(r)))) for f, t, r in exits]
    ev_prog = [(ai, ev, emit.emit(comp.parse(req))) for ai, ev, req in event_defs]

    loc_names = []
    loc_entries = []
    for ai, name, req, region in locs:
        if name not in loc_ids:
            loc_ids[name] = len(loc_names)
            loc_names.append((name, region))
        loc_entries.append((loc_ids[name], ai, emit.emit(comp.parse(str(req)))))

    # categories -> masks
    bit = {c: 1 << i for i, c in enumerate(CATEGORIES)}
    loc_mask = []
    for name, _ in loc_names:
        c = cats[name]
        if any(x in EXCLUDED for x in c) or name in EXCLUDED_NAMES:
            loc_mask.append(None)
            continue
        loc_mask.append(sum(bit[x] for x in c))
    keep = [i for i, m in enumerate(loc_mask) if m is not None]
    remap = {old: new for new, old in enumerate(keep)}
    loc_names = [loc_names[i] for i in keep]
    loc_mask = [loc_mask[i] for i in keep]
    loc_entries = [(remap[l], a, r) for l, a, r in loc_entries if l in remap]

    region_names = sorted({r for _, r in loc_names})
    reg_idx = {r: i for i, r in enumerate(region_names)}

    # string blob
    blob, offs = [], {}
    pos = 0

    def put(s):
        nonlocal pos
        if s in offs:
            return offs[s]
        offs[s] = pos
        blob.append(s)
        pos += len(s.encode()) + 1
        return offs[s]

    loc_name_off = [put(n) for n, _ in loc_names]
    reg_name_off = [put(r) for r in region_names]

    ex_by_area = [[] for _ in world]
    for f, t, p in ex_prog:
        ex_by_area[f].append((t, p))
    first, to, req = [], [], []
    for lst in ex_by_area:
        first.append(len(to))
        for t, p in lst:
            to.append(t)
            req.append(p)
    first.append(len(to))

    def arr(ctype, name, vals, per=12):
        lines = [f"static const {ctype} {name}[{max(len(vals), 1)}] = {{"]
        row = []
        for v in vals or [0]:
            row.append(str(v))
            if len(row) == per:
                lines.append("    " + ", ".join(row) + ",")
                row = []
        if row:
            lines.append("    " + ", ".join(row) + ",")
        lines.append("};")
        return "\n".join(lines)

    out = ["/* Licence: derived from the TWWHD Randomizer (MIT); its notice is in THIRD_PARTY.md.",
           " * Generated by dev/gen_logic.py from the TWWHD Randomizer 1.2.0 logic (MIT, SuperDude88 and contributors).",
           " * Do not edit by hand. Settings assumed: " + ", ".join(f"{k}={str(v).lower()}" for k, v in SETTINGS.items()) + ". */",
           "#ifndef AUTO_TRACKER_LOGIC_DATA_H", "#define AUTO_TRACKER_LOGIC_DATA_H", ""]
    out.append("enum {")
    for i, n in enumerate(TRACKED):
        out.append(f"    LG_{n.upper()} = {i},")
    out.append("};")
    out += [f"#define LG_TRACKED {len(TRACKED)}", f"#define LG_ITEMS {len(comp.items)}",
            f"#define LG_AREAS {len(world)}", f"#define LG_EVENTS {len(comp.events)}",
            f"#define LG_LOCS {len(loc_names)}", f"#define LG_LOC_ENTRIES {len(loc_entries)}",
            f"#define LG_REGIONS {len(region_names)}",
            f"#define LG_START_AREA {area_idx['Root']}", ""]
    for i, c in enumerate(CATEGORIES):
        out.append(f"#define LG_CAT_{re.sub('[^A-Z]+', '_', c.upper())} (1u << {i})")
    for label, lst in (("STANDARD", STANDARD),):
        out.append(f"#define LG_PRESET_{label} 0x{sum(bit[c] for c in lst):08X}u")
    out.append("")
    out.append("static const char lg_strings[] =")
    for s in blob:
        out.append('    "' + s.replace("\\", "\\\\").replace('"', '\\"') + '\\0"')
    out[-1] += ";"
    out.append("")
    out.append(arr("unsigned short", "lg_code", emit.code))
    out.append(arr("unsigned short", "lg_exit_first", first))
    out.append(arr("unsigned short", "lg_exit_to", to))
    out.append(arr("unsigned short", "lg_exit_req", req))
    out.append(arr("unsigned short", "lg_event_area", [a for a, _, _ in ev_prog]))
    out.append(arr("unsigned short", "lg_event_id", [e for _, e, _ in ev_prog]))
    out.append(arr("unsigned short", "lg_event_req", [p for _, _, p in ev_prog]))
    out.append(arr("unsigned short", "lg_entry_loc", [l for l, _, _ in loc_entries]))
    out.append(arr("unsigned short", "lg_entry_area", [a for _, a, _ in loc_entries]))
    out.append(arr("unsigned short", "lg_entry_req", [r for _, _, r in loc_entries]))
    # Game item id -> logic item, for what a chest can hold that the save does not show (charts, statues, letters,
    # the Blue Chu Jelly) and each dungeon's small keys. The tracker learns these from the chests it sees opened.
    item_data = yaml.safe_load((data / "item_data.yaml").read_text())
    index_of = {n: i for i, n in enumerate(comp.items)}
    game_item = [0xFFFF] * 256
    for it in item_data:
        gid = it.get("Game Item Id")
        nm = norm(it["Names"]["English"]).replace("'", "")
        i = index_of.get(nm)
        if i is not None and isinstance(gid, int) and 0 <= gid < 256 and (i >= len(TRACKED) or nm.endswith("_Small_Key")):
            game_item[gid] = i
    out.append(arr("unsigned short", "lg_game_item", [f"0x{v:04X}" for v in game_item], 12))
    out.append(arr("unsigned short", "lg_loc_name", loc_name_off))
    out.append(arr("unsigned char", "lg_loc_region", [reg_idx[r] for _, r in loc_names]))
    out.append(arr("unsigned int", "lg_loc_cats", [f"0x{m:08X}u" for m in loc_mask], 6))
    out.append(arr("unsigned short", "lg_region_name", reg_name_off))
    out.append(f"#define LG_EVENT_COUNT_PROGRAMS {len(ev_prog)}")
    out.append("")
    out.append("#endif")
    n_ev = len(ev_prog)
    text = "\n".join(out).replace(f"#define LG_EVENT_COUNT_PROGRAMS {n_ev}", f"#define LG_EVENT_PROGRAMS {n_ev}")
    Path("src/logic_data.h").write_text(text + "\n")

    if "--report" in sys.argv:
        print("areas", len(world), "exits", len(to), "events", len(comp.events), "locations", len(loc_names),
              "entries", len(loc_entries), "code", len(emit.code))
        print("unknown items (assumed false for sure / true for possible):")
        for n in comp.items[len(TRACKED):]:
            print("  ", n)
        for label, lst in (("Standard", STANDARD), ("Everything", [c for c in CATEGORIES if c != "Obscure"])):
            m = sum(bit[c] for c in lst)
            print(label, sum(1 for x in loc_mask if (x & ~m) == 0), "checks")


if __name__ == "__main__":
    main()
