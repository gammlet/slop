# VOIDHAUL Engine: design

The goal is a small engine plus editor for making your own version of VOIDHAUL, a turn-based tile
salvage RPG with a lit, low-poly 3D look. The editor only builds content. The rules, the renderer and
the AI are the game's own code, linked in unchanged. That keeps the engine small, and anything you
make plays exactly like the real game.

## What the game is made of (and what that means for tools)

| Game system | Source | What a modder needs |
|---|---|---|
| Procedural low-poly 3D: boxes, bevelled boxes, frusta, spheres, lathes, drawn through one lighting shader (sun, 16 point lights, fog, dither), 3 passes (solid / emissive / translucent) | `src/render3d.cpp`, `src/chars3d.inc` | A **model editor** that builds models from the same primitive set, so new models look like they belong. Glow and translucency map directly onto the emissive and translucent passes. |
| A 60x44 tile grid of cells (tile type, prop, room theme, decoration), with environments (hull, cryo, bio, foundry, scrap, reactor) | `src/world.cpp`, `core.h` | A **level editor** to paint tiles and room themes, place props, enemies, the player start and extraction, and pick the environment. Levels replace the procedural `GenMission` output. |
| Turn-based combat: AP, accuracy, cover, skills, cybernetics, AI, doors, gas, fire, water | `src/combat.cpp` | No editor needed, but a **play-test** that runs a level with exactly these rules, so changes can be tried immediately. |
| Data tables: items, enemies, races, classes | `src/data.cpp` | A **data editor**. The tables are compiled-in C++, so the engine exports them to JSON, lets you edit them (in a form or in any text editor) and applies the JSON on top of the built-in tables at load time. |
| Music and SFX synth, trailer, talent trees | `src/music.cpp`, `src/trailer.inc`, `src/data.cpp` | Out of scope. They are reused as they are (the play-test makes sound effects through the game's own code). |

## The tools (cut to what is realistic)

1. **Model editor** (the core tool)
   - Primitives: box, bevelled box, cylinder/cone (taper and side count), sphere/ellipsoid, lathe (an editable radius/height profile), plus an imported OBJ mesh part.
   - Each part has a position, rotation, size, RGBA colour (alpha below 255 renders in the translucent pass) and a glow flag (emissive pass).
   - Orbit/pan/zoom camera, click to pick, drag to move on the ground plane (Shift drags up/down), grid snapping, duplicate, delete, undo/redo.
   - The viewport uses the game's shader and an environment preset, with a 1x1 floor tile and a character-height marker for scale.
   - Saves to `.vmdl`, a plain text format with one line per part. Exports `.obj` + `.mtl` (Kd colour, Ke for glow) for Blender and other tools. Can import `.obj` back in.
   - *Why:* a modder's first wish is "my own crate / enemy / reactor". Models made from the game's primitives keep the PS1-style lit look.

2. **Level editor**
   - Paints tiles (floor, grate, wall, door, locked door, window, vent, water, airlock, rubble, erase) with a brush, a rectangle fill, and a "room" tool that drags walls around a floor area and sets its theme.
   - Places game props (crate, locker, terminal, generator, ...), enemies (built-in and custom), the player start, extraction and model decorations (`.vmdl` placed on any tile).
   - Level settings: name, environment, objective (data core / purge), lights.
   - Switches between a top-down grid and a 3D preview rendered by the game's own renderer.
   - Saves to `.vlvl` (text: header plus tile/theme rows plus placement lines).
   - *Why:* VOIDHAUL maps are procedural. Hand-built levels are the main thing a "make your own version" user needs.

3. **Data editor**
   - `data/items.json`, `data/enemies.json`, `data/classes.json`. **Export defaults** writes the built-in tables to these files. An entry matched by name overrides the built-in one, and a new name adds an item or enemy. Classes can be changed but not added, because the talent trees are fixed to 5 classes.
   - An in-editor list plus form edits any field. The files are ordinary JSON, so a text editor works too.
   - Enemies can name a model (`"model": "my_enemy"`) to change how they look.
   - *Why:* balancing and new content (weapons, enemies) are mostly data.

4. **Play-test**
   - The **Play** button (F5) loads the current level into the real game state (`M`, `U`, `MS`, `pc`) with the JSON data applied and runs it with the game's combat, AI and 3D renderer inside the editor. Esc returns to editing.
   - **Play in game** launches the real `voidhaul` binary with `--mod <project> --level <file>`, which gives the full UI (inventory, skills, terminals, loot).
   - *Why:* the fastest edit, try, fix loop possible, using the real rules.

5. **Mods in the game itself**
   - `voidhaul --mod <dir>` loads a project folder: its JSON data, plus models found by naming convention: `models/prop_<prop>.vmdl` replaces a built-in prop (for example `prop_crate`, `prop_barrel`), `models/unit_<enemy>.vmdl` replaces an enemy's look (for example `unit_husk`), and `models/player.vmdl` replaces the player.
   - *Why:* models must be usable in the actual game, not only in the editor.

## Deliberately not included
- No scripting language, quest or dialogue editor, or sector-map editor. Campaign structure stays the game's.
- No texture painting. The art style is vertex colour plus lighting.
- No skeletal animation. Model units bob and turn, but they do not walk with limbs.
- No new skill or perk logic. Those are C++ (`combat.cpp`), and JSON can only reference existing ones.

## Project folder layout
```
mod/                      (pick one with --project, default ./mod)
  models/*.vmdl           model editor files
  export/*.obj, *.mtl     OBJ exports
  levels/*.vlvl           levels
  data/items.json  enemies.json  classes.json
```

## Code layout (`engine/`)
- `vmodel.*`: model format, mesh generation, `.vmdl` load/save, OBJ/MTL export and import, drawing through rlgl (works inside the game's shader passes).
- `level.*`: level format, applying a level to the game state, `.vlvl` load/save.
- `json.*`, `gamedata.*`: a minimal JSON reader/writer, and export/apply of items, enemies and classes.
- `modhooks.*`: installs model overrides into the game renderer (`R3D_PropHook`, `R3D_UnitHook`, `R3D_SceneHook`).
- `ui.*`: a small immediate-mode UI (buttons, number fields, text fields, lists).
- `ed_model.cpp`, `ed_level.cpp`, `ed_data.cpp`, `playtest.cpp`, `editor_main.cpp`: the tabs and the app.
- `stubs.cpp`: the 6 functions the game's rule code expects from `main.cpp` (loot and terminal overlays, mission end).

Build with `make editor` (produces `./voidhaul_editor`). Run the headless self-test with `./voidhaul_editor --selftest`.
