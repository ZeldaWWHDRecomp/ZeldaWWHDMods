# Sea Chart Tracker

A randomizer tracker for **The Wind Waker HD Recompiled** that works like the
[web tracker](https://www.wooferzfg.me/tww-rando-tracker/): one look at the sea chart tells you where you can
go next.

## What it shows

A small chart of the Great Sea in the bottom-left corner of the TV. At sea it sits just above the game's
compass and clock, so they stay visible; indoors and in dungeons it drops into the corner.

- **Island art:** each of the 49 squares uses the game's own sea-chart art.
- **Green number:** how many checks you can do on that island right now. Checks your items can't reach
  yet show nothing.
- **Green skull with a number:** checks you can do right now in that island's dungeon. Hyrule and Ganon's
  Tower count with the Tower of the Gods. Caves, fairy fountains and houses count in the island's own number.
- **Bright vs dark:** a bright square still has something left, now or later. A dark one has nothing left.
- **Yellow outline:** the square you are on. Its number also counts the open-sea checks (Beedle, the
  Salvage Corp, the Ghost Ship…) and the mail you can get now, since those can be done from anywhere.
- **Yellow triangle:** where you are and which way you face, at sea.

## Controls

**Settings → Mods → Sea Chart Tracker → View** picks what's shown:

1. the chart;
2. the checks where you are: the island you're at, or the dungeon you're in. Houses and caves count with
   their island. Each check shows as open (green), not reachable yet (grey text) or done (grey dot). On an
   island, the open-sea and mail checks you can do now are listed after it. A long list takes more than one
   press, page by page;
3. hidden.

**D-pad down** is a shortcut that steps through the same three views. If you put an item on D-pad down
or play with touch controls (where D-pad down is hidden), turn off **D-pad down switches views** and use
**View** instead. Nothing changes on its own.

**Use this or Auto Tracker, not both.** They share the same engine, so with both on you get two trackers
and two displays.

## Checks tick off by themselves

Chests, boss hearts, sunken treasure, item pickups and the story-event rewards (gifts, shops, minigames,
mail) are detected from the game, and the seed's settings come from its permalink. Nothing needs to be
marked by hand.

## Install

1. In the game, turn on **Settings → Mods → Enable code mods**, and make a randomized game
   (**Settings → Randomizer**). Randomized games need the recompiled version of the port.
2. Download `sea-chart-tracker.wwhdmod` from the [Releases](../../releases) page.
3. **Settings → Mods → More → Install from a file or folder**, pick the file, switch it on and restart.

**To update:** switch the mod off, restart, install the new file the same way, switch it on and restart.
Don't replace the files in the mod folder while the mod is on: the game refuses that and can hang.

## Limits

- **Entrance randomizer:** not followed. The logic assumes the vanilla world.
- **Tested on** Linux (SteamOS) with the USA game, at 30 and 60 fps and with save states. The
  catalogue lists it for the USA game only until the European game has been tried.
- **Event checks:** some of the story-event rules were confirmed on the European game. Two of them
  (Salvage Corp gift, Maggie's free item) did not fire on the USA game and are fixed here. If a check you
  have clearly done doesn't tick off, please open an issue saying which one.
- **Island art:** a mod may hold 32 images, so art is kept for the squares that still have something left.
  Finished squares are plain.

## Credits and licence

The tracking engine (the randomizer logic tables, the permalink reader and the automatic check detection)
is **[Auto Tracker](https://github.com/ZeldaWWHDRecomp/ZeldaWWHDMods/tree/devel/auto-tracker) 0.2.0 by
StevGod**, used under the Mozilla Public License 2.0. This mod replaces its on-screen view with the sea
chart, fixes two event rules for the USA game and drops its JSON export. The randomizer logic comes from
the TWWHD Randomizer (MIT). See `LICENSE` and `THIRD_PARTY.md`.

This is an unofficial fan project, not affiliated with Nintendo. It contains no game code or game assets:
the island art and the skull are read from your own installed game at run time.
