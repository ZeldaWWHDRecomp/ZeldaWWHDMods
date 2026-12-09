# Wind Waker HD guest mods

Mods for [ZeldaWWHDRecomp](https://github.com/ZeldaWWHDRecomp/ZeldaWWHDRecomp). Install them in the game
through **Settings → Mods → Browse**, complete a package's setup steps if it has any, enable code mods when
offered, then enable the mod and restart. All mods need port **0.5.2 or later** (Sky Island: 0.6.1 or later),
and they run on Windows, Linux, macOS, Android and the Steam Deck.

## Mods overview

### Quests and adventures

| Mod | What it does | Needs |
| --- | --- | --- |
| [Sky Island](sky-island/) | A quest to a frozen keep above the clouds, guarded by searchlights, and the Rime Observatory dungeon below with the Lampwarden and Ophion. | Story Notebook, port 0.6.1 |
| [The Story Notebook](story-notebook/) | A storyteller's letter brings Link a notebook listing every mod quest: what to do next, where, and how far you got; **Show on chart** marks it on the sea chart. Comes with a first small quest on Windfall. Installed by the port's setup. | |
| [Call of the Sky](dragon/) \* | An optional song quest on Dragon Roost Island, ending with a ride on Valoo across the Great Sea. | Story Notebook |
| [Old map](story-chart/) \* | A treasure chart arrives by letter: open it in the MAP screen, follow the ring of light and salvage its chest. | Story Notebook |
| [Letter from a storyteller](rito-letter/) \* | A story mod's letter that waits in the Rito postbox and arrives once per save (an example for modders). | Story Notebook |
| [Haunted sea](haunted-sea/) \* | Now and then, at night far out at sea, the wind dies, fog rolls in and the sea turns on Link: Gyorgs, Seahats, Kargarocs, cannon boats, Poes and the Ghost Ship. | |
| [Phantom stalker](phantom-stalker/) \* | Now and then, at night on an island, fog closes in and Phantom Ganon comes down behind Link and hunts him. Windfall and Outset stay safe. | |

### Maps and HUD

| Mod | What it does | Needs |
| --- | --- | --- |
| [HD minimap](hd-minimap/) | A corner minimap on the TV with the HD game's own GamePad maps: islands, dungeon floors, treasure charts. Based on Minimap HD by Chironeyes (MIT). | |
| [GameCube minimap](gc-minimap/) | GameCube-style sea and current-room dungeon maps, prepared locally from your own game files. | |
| [Enemy HP Bars](enemy-hp-bars/) \* | Floating enemy health bars and fading damage numbers, with live size, distance and visibility settings (bosses not yet supported). | |
| [Heart ticker](heart-ticker/) | Hearts tick down to half a heart and refill; never lethal (the SDK's first example). | |

### Gameplay, controls and looks

| Mod | What it does | Needs |
| --- | --- | --- |
| [QoL extras](qol/) \* | Small extras, each switched on its own while you play: Link's clothes, replayed songs, picto subjects, album pages, pictos mailed at postboxes, more figurine orders, songs and minigames by touch, one-hit kills, faster block pushing and more. | |
| [Enhanced Controls](enhanced-controls/) \* | Four optional combat buttons with their own touch layout editor. | |
| [Sword Wave](sword-wave/) \* | At full hearts, a Spin Attack launches a forward wave. | |
| [Link's look](link-appearance/) \* | A dyer in Windfall's town square changes the colours of Link's hair, skin, eyes and tunic. | Story Notebook |
| [Dark Link](dark-link/) \* | Play as Dark Link: charcoal body and gear, red eyes, a black Magic Armor aura and a red gauge. | |

\* **Experimental:** less tested, and may break the game or a save. The port lists these only with
**Show experimental mods** on, and backs up your saves before one is enabled. "Story Notebook" in **Needs**
is installed with the mod automatically.

Mods by the ZeldaWWHDRecomp contributors, except Haunted sea and Phantom stalker (asadsi), Enemy HP Bars,
Sword Wave, Enhanced Controls and Dark Link (BeZide93), and Sky Island (Lukas S).

## Writing a mod

The [Mod SDK guide](docs/sdk/README.md) has everything you need: setup and the toolchain, the package layout,
manifest fields (letters, charts, items, quests, the notebook), the C API, art and licence rules,
testing and submitting, with these packages as [worked examples](docs/sdk/examples.md).
[Creating a mod](docs/creating-a-mod.md) describes this repository's build and submission workflow.

The v0.2.2 built-in sources are preserved under `legacy/`. Their environment switches and patches apply only to those prototypes. Current guest packages use the mod manager and take effect at restart; options a package marks live follow at once. Guest mods run on Android too (port 0.4.0 and later): the setup app's **Code mods** switch builds the game with code-mod support, and each mod is translated and built on the device when the game starts.

No game data, keys, saves or state files belong in this repository, packages or CI artifacts. Map images are generated from each player's own game files into the mod's data folder, outside Git. Original package artwork is either generated from reviewed source scripts or committed as licensed original artwork listed in the mod's `assets/ASSETS.md`.

## Testing and publication

`main` is published: players load its `index.json`. `devel` is testing. Testers set:

```sh
WWHD_MOD_CATALOGUE=https://raw.githubusercontent.com/ZeldaWWHDRecomp/ZeldaWWHDMods/devel/index.json
```

`catalogue.json` holds reviewed source metadata; CI generates package hashes and absolute URLs. `sdk.json` pins the exact public SDK commit. Do not interpret the base release number as proof that an older binary includes the required SDK services.

Against a clean checkout of that SDK, with PowerPC-capable clang/lld:

```sh
python3 tools/guard.py . --sdk path/to/pinned-port
python3 tools/package.py --sdk path/to/pinned-port --out build/packages \
  --base-url https://github.com/ZeldaWWHDRecomp/ZeldaWWHDMods/releases/download \
  --channel devel
```

The source checkout must also be clean. The hosting base is a single `MOD_PACKAGE_BASE` CI variable (or workflow input). Immutable assets live under `devel-<full-source-sha>/` or `main-<full-source-sha>/`; testing builds cannot overwrite published packages. For local tests, use the generated index and a local HTTP fixture serving the package URLs, or rewrite a copy to local paths. Never commit local paths or hand-edited download hashes.

The workflow builds artifacts only. The maintainers upload and verify immutable published-channel assets, create the generated-index metadata commit on the tested source, and fast-forward `main` directly to that commit. It must not briefly expose testing URLs on `main`. See [the promotion checklist](docs/review-checklist.md) for the exact source-versus-index commit procedure.

Outside contributions are source-only PRs into `devel`. Read [CONTRIBUTING.md](CONTRIBUTING.md), including setup-tool restrictions and required review. The maintainers require reviews and checks and allow no force pushes; nothing publishes automatically.
