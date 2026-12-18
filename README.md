# VOIDHAUL

A turn-based tactical salvage roguelike in C++17 + raylib 5.5, rendered at 640x360 pixel resolution and scaled up with a CRT scanline pass.

**Setting (v2, "The Spires"):** humanity lost the war to the Space Elves it once gave bodies to. Run jobs from the
Grey Mare through the Undertier slums of the reservation Spires, the magic-irradiated Pale, the shifting Overgrowth of
the moon Lucina, the exile Senate's Ark Aquila and the squid-dwarf world of Hadal, and climb toward the Crown, where a
Keonagma waits. Full lore bible: [LORE.md](LORE.md). The original "Shattered Reach" version is at tag `v1-shattered-reach`.

Highlights: 6 races, 5 classes with 10 subclasses and talent trees (press **K**), ~1100 items, 13 cybernetic abilities,
Bloom magic-radiation with mutations, Overgrowth time pockets, procedural low-poly 3D view and a 2x pixel-art view (F3),
a synthesized adaptive soundtrack, an in-engine trailer (`make trailer`), and a model/level/data editor (below).

## Build & run (macOS / Linux)

Clone with raylib: `git clone --recursive <repo>` (or run `git submodule update --init` after cloning).

```
make            # builds vendor/raylib then the game
./voidhaul
make app        # macOS: Voidhaul.app bundle
```

Self-test (hidden window, plays a mission with a random bot and writes screenshots):

```
./voidhaul --autotest shots
```

Saves: `~/Library/Application Support/Voidhaul/save.txt` (macOS), `%APPDATA%\Voidhaul` (Windows), `~/.local/share/voidhaul` (Linux).

## Engine + editor (make your own VOIDHAUL)

```
make editor && ./voidhaul_editor            # project folder ./mod (or --project DIR)
./voidhaul_editor --selftest                # headless: model -> OBJ -> reload, data JSON, level, play-test turns
./voidhaul --mod mod --level mod/levels/demo.vlvl   # play an editor level in the full game
```

- **Model [F1]**: build models from the game's primitives (box, bevelled box, cylinder/cone, sphere, lathe, imported OBJ). Each part has a colour, glow and translucency. Includes an orbit camera, snapping, move/rotate/scale tools, duplicate/mirror/delete and undo. Saves `.vmdl` and exports `.obj` + `.mtl`. Name a model `prop_<prop>` or `unit_<enemy>` (or set an enemy's `"model"`) to replace the game's art.
- **Level [F2]**: paint tiles, room themes and props; place enemies, decorations (your models), the player start and extraction; set the environment and objective. Switch between a 2D map in the game's pixel art and a 3D preview.
- **Data [F3]**: edit items, enemies and classes as JSON (forms in the editor, or any text editor). Entries override built-ins by name, and new names add content.
- **Play [F5]**: runs the level with the game's real combat rules, AI and 3D renderer.

See `engine/DESIGN.md` for the design and file formats.

## Code map

| File | What |
|---|---|
| `src/core.h` | Shared types: stats, perks, items, units, map cells, declarations |
| `src/data.cpp` | Lore, 6 races, 5 classes x 2 subclasses, 16 skills, 18 enemies, 1015-item generator |
| `src/art.cpp` | Pixel-art atlas (hand-drawn 16x16 sprite maps + procedural tiles), text and UI widgets |
| `src/world.cpp` | BSP ship generator, field of view, fire/gas/smoke/decompression simulation, explosions |
| `src/combat.cpp` | Player stats, attacks, perks, skills, items, environment actions, enemy AI, turns |
| `src/main.cpp` | Screens: menu, creation, codex, ship hub, star map, events, mission UI, saves |

## Steam notes

Ship the `voidhaul` binary (or `Voidhaul.app`) with SteamPipe. To add achievements / cloud saves, link the Steamworks SDK and call `SteamAPI_Init()` at the top of `main()`.
