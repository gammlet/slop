// VOIDHAUL engine - draws .vmdl models inside the game's 3D renderer (prop/unit overrides + level decorations).
#pragma once
#include "level.h"

// install renderer hooks for a project folder: models/prop_<key>.vmdl replaces a prop, models/unit_<enemy>.vmdl (or the
// enemy's "model" field from enemies.json) replaces an enemy look, models/player.vmdl replaces the player.
void MOD_Install(const std::string& projectDir);
void MOD_SetDecor(const std::vector<LvDecor>& decor);   // decorations of the level being played/previewed
void MOD_Uninstall();
// load a mod into the running game: JSON data (GD_Apply) + hooks. Returns a one-line summary.
std::string MOD_LoadIntoGame(const std::string& projectDir);
std::string MOD_ModelPathForEnemy(int def);             // "" if none
