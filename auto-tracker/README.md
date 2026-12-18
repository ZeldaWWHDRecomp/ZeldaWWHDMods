# Wind Waker HD Auto Tracker

A guest mod for The Legend of Zelda: The Wind Waker HD Recompiled.

It reads the save you are playing, works out which randomizer checks your items open up, and shows them in a panel on
screen. It also writes the same information to JSON files for the WWHD AutoTracker application.

## Collected checks tick themselves off

Nothing to run, no setup and no second window. Install the mod and play:

- **A chest you open is collected on the spot.** The mod hooks the game's chest opening, looks the chest up in a table
  that is built into the mod (its stage and save flag), and drops that check from the panel. A chest whose flag is set
  in the stage you are standing in counts too, and so does a boss whose heart container flag is set.
- **It is remembered.** Collected checks are kept per save file and seed (`collected-<key>.bin`, from the save slot, the player name and the seed name) in the mod's data folder, so they stay gone in every
  stage and next time. A new save file starts with none (the mod sees the file's save count is 0), even in a slot you used before;
  **Reset collected checks** (Settings, Mods) clears them on demand.
- **It takes back what you did not save.** The mod never writes into your save. Every time the game saves (the file's
  save count goes up), the mod keeps a copy of the collected checks and of the Delivery Bag letters seen, named after that
  count (16 of them per file, in the mod's data folder). When a file is loaded, or its count goes down (an older save),
  the copy for its count replaces them (a hook on the game's file loading tells the mod about a load of the same file), so what you did after that save is taken off the list again, and so is a letter you
  got after it. Checks the save itself shows (events, bosses, chests in the stage you are in) come back by themselves.
  A file the mod has no copy for (a save from before the mod, or older than the last 16 saves) keeps what is there. A
  **new save file** starts with no checks, even in a slot you used before (the file's save count is 0). Nothing needs
  to be reset by hand; **Reset collected checks** (Settings, Mods) is only there to start over.
- **It learns items from the chests you open.** The save cannot show treasure charts, Tingle statues, letters, the Blue
  Chu Jelly. The chest tells the mod what it holds as it opens, so those
  checks move from `?` to `+`. Nothing is revealed before you open a chest.

| Check type | Collected automatically? | How |
|---|---|---|
| Chests | yes | the chest hook, and the chest's save flag, bit `(params >> 7) & 0x1F` of its stage's chest flags |
| Dungeon boss heart containers (6) | yes | bit 4 of the dungeon's item byte (stage records 2 to 7) |
| Sunken treasures, Big Octos and gunboats | yes | the salvage hook (sea room and chart number) |
| Item pickups in dungeons | yes | the stage's item bits |
| Events, shop, mail and gift rewards | yes | their story event bits (`dev/confirmed_events.json`) |
| Lenzo's firefly and Maggie's delivery | yes | save-byte rules (`src/byte_rules.c`) |

### Every region

The table says where each chest is in the game's own stage data (stage name and flag), not what is in it. The
randomizer only changes the items, so the table does not depend on the seed, and the stage data is shared by the
regions, so one table serves them all (not yet confirmed on the USA and Japan regions; the mod has only been played on the European game).
`dev/dump_chest_table.py GAME_DIR --verify chest_table.json` compares any game folder against the table and lists every
chest whose stage or flag differs, so a region can be confirmed without sending files.

Chests are only matched against the stage you are in (the game keeps the other stages' bits packed), so a chest seen
only through its flag is ticked when you next stand in its stage.

The Great Sea keeps its chest flags per room, so many sea chests (lookout platforms, rafts, cannons) share a flag with a
chest in another room. The dump tool keeps those with their room number (`room` in `chest_table.json`), and the chest hook
matches stage, room and flag. They are collected the moment the game opens them (the flag alone cannot tell the rooms
apart). Chests that share a flag in the same room are told apart by their actor parameters (`dev/confirmed_chests.json`);
the dump lists the chests it cannot read, with the reason, and those are added by hand from the in-game log.

### Building the table (developers)

The table is `src/chest_table.h`, generated from a dump of an extracted game folder:

```sh
python3 dev/dump_chest_table.py <extracted game folder> --out chest_table.json
python3 dev/gen_chest_table.py chest_table.json
```

The finished table is already in the repository (169 chests, the 6 bosses, the confirmed events and the sunken treasures) and
is compiled into `mod.elf`, so players run nothing. Run the two commands only when the table has to change (new game files,
or an addition to `dev/confirmed_chests.json`, `dev/confirmed_events.json` or `dev/sunken_treasures.json`), then rebuild.

## The panel in the game

On by default (option "Show the checks panel in the game"). A panel at the top left of the TV picture:

```
Checks: 24 available, 90 done / 315
Great Sea  3 / 4
+ Salvage Corp Gift
+ Cyclos
+ Beedle Shop 20 Rupee Item
```

- The first line: checks available now, checks done, and the total the seed tracks. The total stays the same
  when you do a check; only "available" goes down.
- Then one region at a time (`available / total`), with its checks. `+` means your items prove the check is
  reachable.
- The panel moves to the next region (or the next page of a long one) on its own. Tap or click it to move on at once;
  that also pauses the cycling for 20 seconds.

Options (Settings, Mods): show the panel, which checks to track, rows per page, seconds per page.
All of them change while you play.

## How it works

1. `items.c` reads the inventory, upgrades, equipment, songs, pearls, Triforce shards, hearts and dungeon keys from the
   save (offsets as in the port's own progress page, `runtime/src/mods/game_progress.h`).
2. `logic.c` evaluates the TWWHD Randomizer's own logic (areas, exits, events, locations and their requirements)
   against those items. `logic_data.h` is that logic compiled to compact tables by `dev/gen_logic.py` from the
   randomizer's `world.yaml`, `macros.yaml` and `location_data.yaml` (TWWHD Randomizer 1.2.0 by SuperDude88 and
   contributors, MIT; the notice is in `THIRD_PARTY.md`).
3. `checks.c` re-evaluates only when an item or an option changes. `hud.c` draws the panel.
4. `flags.c` reads the save's stage flags; `collected.c` turns them into collected checks using the built-in `chest_table.h`.
5. `file_writer.c` writes `tracker_state.json` (health, rupees, inventory, sword and shield; unchanged format) and
   `tracker_checks.json` (every available check with its region) to the mod's data folder, for other tools.

## Log lines and troubleshooting

Every line the mod writes to `wwhd.log` starts with `[guestmod:auto-tracker]` (added by the port) followed by the part
of the tracker that wrote it:

| Tag | What it tells you |
|---|---|
| `[table]` | the built-in table loaded: chests in it, how many matched a tracked location; collected checks restored for this file and seed |
| `[chest]` | only a chest the table does not know: its stage, parameters, flag and room |
| `[collect]` | a check marked collected, and why (chest opened, chest flag, story event bits, item pickup, sunken treasure, boss heart container) |
| `[salvage]` | a salvaged treasure that matches no check of the table |
| `[items]` | an item learned from a collected chest |
| `[checks]` | the logic result (available, collected, total), resets and new-file detection |

If a chest you opened does not disappear, look for `[chest] not in the built-in table, stage X` and the three lines under
it (parameters, flag, room): the chest is not in the table, or shares a flag and room with another chest. Send those
lines to add or correct it. A `[watch]` line only appears when **Log save flag changes** is on.

## What it does not know

- **Which save file is which.** Collected checks are kept per save file and seed, and the letters seen in the Delivery Bag
  per save slot. The checks are keyed by the file's save slot, its player name and the seed name from the permalink. A new file starts empty. The mod also hooks the game's file loading (`dSv_info_c::card_to_memory`), so loading a file again (file select, or Continue after a game over) takes back what you did since its last save even when its save count is the same. If you paste or correct the permalink while a file is in
  play, its checks stay (they move to the new seed); **Reset collected checks** clears the current one. Settings made before
  this version (`collected.bin`) go to the first file the mod sees; delivery letters seen before are forgotten.
- **Your seed's settings.** The best way is the seed's **permalink**: if the game provides it (port setting
  `randomizer.permalink`) the mod reads it by itself, otherwise paste it into the option **Seed permalink** and press
  Enter. The permalink sets which check categories count, the locations the seed excluded, Open Dragon Roost Cavern,
  Skip rematch bosses and Swordless mode, and the panel shows the seed's name under the summary line. The permalink is
  tied to one randomizer release (the layout of its bits); one from another release is refused and the options below
  stay in charge. Not read from it: required bosses (the logic assumes none) and Progress Dungeons in race mode (every
  dungeon is counted).
  Without a permalink the logic assumes the randomizer's defaults (Standard check categories, closed Dragon Roost
  Cavern, rematch bosses, swords, vanilla entrances, no required bosses). Swordless mode switches itself off as soon as
  the save holds a sword.
- **Items the save cannot show.** Treasure and Triforce charts, Tingle statues, Cabana Deed, Maggie's and Moblin's
  letters, the Note to Mom and Blue Chu Jelly are treated as unknown: a check that needs one is `?`, not `+`. The game
  removes a small key from the save when a door uses it, so the mod counts the keys in hand plus the key doors you have
  already opened (each lock sets a switch the mod reads), which gives every dungeon's total keys found, and new checks
  appear when you pick up a key. The count does not follow paths: a key spent on a door the logic did not expect makes a
  check look available that you cannot open yet. Big keys are read permanently.
- **Shuffled entrances.** Logic follows the vanilla world.

## Development

Regenerate the logic after the randomizer's data changes (needs PyYAML and a port checkout that contains
`tools/rando`, which is newer than the SDK commit pinned in the catalogue's `sdk.json`):

```sh
python3 dev/gen_logic.py ../../port --report
```

Check the engine against an independent evaluation of the YAML (compiles `src/logic.c` natively with gcc):

```sh
python3 dev/test_logic.py ../../port 60
```

Table and collected-checks tests (a synthetic extracted game is built on the fly; no game dump needed). The argument is
the SDK's include folder, needed for the native test of `src/collected.c`:

```sh
python3 dev/test_table.py <sdk>/runtime/guest/include
python3 dev/test_permalink.py <sdk>/runtime/guest/include   # the permalink decoder; dev/gen_permalink.py makes src/permalink_data.h
```

`dev/gen_locations.py PORT_CHECKOUT` regenerates `dev/locdata.py` (chest names with their game-file paths and offsets).

The packager compiles only `src/mod.c`, so it includes every other `.c` file; `build.sh` does the same locally.

## Building and compatibility

Built by the catalogue's `build_guest_mod` step against the Wind Waker HD Guest Mod SDK. It needs port 0.5.0 or later
(live options, HUD API, touch claims). It uses only USA addresses through the SDK, which the port translates for European installs. The mod is
tested natively and played on the European game, where every check it tracks has been seen working. The USA and Japan regions have not been tried yet.

## Finding the flag of a check that is not a chest

Chests, boss heart containers, sunken treasures and the quest rewards listed in `dev/confirmed_events.json` are
collected automatically. For the other checks (gifts, some events, pots) the mod needs to know which save flag each
one sets. Switch on the option **Log save flag changes** (off by default, to keep the log short) and every story event
bit and every item or chest bit of the stage you are in is written to `wwhd.log` when it changes:

    [guestmod:auto-tracker] [watch] event bit set: selector 0x00001A04 (byte 26, mask 0x00000004) in stage sea
    [guestmod:auto-tracker] [watch] item bit set: 5 in stage Omori
    [guestmod:auto-tracker] [watch] save byte 0x000001A5: 0x00000000 -> 0x00000002 in stage sea

The last form covers the player part of the save (charts, map, items). A byte that changes more than 8 times is a
counter (rupees, play time) and stops being logged. Checks whose flags are known are listed in
`dev/confirmed_events.json` (story event bits) and `dev/confirmed_chests.json`; `dev/gen_chest_table.py` adds both
to `src/chest_table.h`. Item pickups in the dungeons (`dev/item_flags.json`) come from the game files: the flag is a
bit of the item actor's parameters, read from the survey (`python3 dev/dump_chest_table.py GAME --survey survey.json`).
Event locations (cutscene rewards) keep their flags in the event scripts: `--events events.json` lists the raw bytes
around each one to read them from.

Do one check, then copy the `[watch]` lines that appeared when you got the item. Turn on Settings > Graphics >
"Write a log file" and quit through Settings > Quit Game so the log is saved. Changes caused by moving to another
stage are not logged.

## Sunken treasures

The game stores a salvaged treasure as a bit of the chart's "complete" flags, and which bit depends on the chart the
randomizer assigned, so it changes with the seed. The mod therefore does not read that bit; it watches the end of every
salvage (`daSalvage_c::end_salvage`), reads the treasure's position from the game's salvage registry and collects the
check of the island whose sea room that position is in (island N is room N; `dev/sunken_treasures.json`, from `dump_chest_table.py --survey`). The log shows it:

    [guestmod:auto-tracker] [salvage] save number (bit + 1 of the chart's flags): 32
    [guestmod:auto-tracker] [salvage] room of the treasure (from its position on the sea chart): 45
    [guestmod:auto-tracker] [salvage] matches the check: Headstone Island - Sunken Treasure

48 sunken treasures are covered. The Big Octo, gunboat and Mother & Child checks are other objects and are not.

## Showing and hiding the tracker

An item grid (dim until you hold the item) is drawn at the top right next to the checks panel. The option
"Button that shows or hides the tracker" (default: right stick click) cycles panel + items, items only, hidden.
While hidden, a small "Tracker" tab stays at the top left; tap or click it to bring everything back. Tapping the item
grid hides the tracker too. The items are text cells for now; the game's own icons can replace them later.
