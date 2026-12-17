# VOIDHAUL

A turn-based tactical salvage roguelike in C++17 + raylib 5.5, rendered at 640x360 pixel resolution and scaled up with a CRT scanline pass.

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
