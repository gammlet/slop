// VOIDHAUL engine - JSON data tables (items, enemies, classes) layered over the game's built-in tables.
#pragma once
#include "../src/core.h"

// write the built-in tables (call BuildData() first) to <dir>/items.json, enemies.json, classes.json
bool GD_ExportDefaults(const std::string& dir, std::string* err=nullptr);
// rebuild the built-in tables (BuildData) and apply any JSON files found in dir on top.
// Entries matched by "name" override built-in ones; unknown names append (items, enemies). Classes: override only.
// Returns the number of entries applied; parse problems are appended to *err (never crashes on bad JSON).
int GD_Apply(const std::string& dir, std::string* err=nullptr);
extern std::vector<std::string> GD_ENEMY_MODEL;   // per ENEMIES index: "model" field from enemies.json ("" if none)
int GD_FindEnemy(const std::string& name);        // index in ENEMIES or -1 (case-insensitive)
extern int GD_BASE_ENEMIES;                       // number of built-in enemies (custom ones come after)
