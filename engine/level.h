// VOIDHAUL engine - hand-built levels (.vlvl) that replace the procedural GenMission output.
#pragma once
#include "../src/core.h"

extern const char* PROP_KEY[PR_COUNT];    // "none","crate","barrel",... (file names: models/prop_<key>.vmdl)
extern const char* TILE_NAME[16];         // per Tile enum
extern const char  TILE_CHAR[16];         // .vlvl map glyph per Tile enum
extern const char* OBJ_NAME[3];           // objective names (MS.type)

struct LvUnit{ int x=0,y=0; std::string enemy; int team=1; bool boss=false; };
struct LvDecor{ int x=0,y=0; std::string model; float yaw=0; bool solid=false; };
struct Level{
  std::string name="untitled";
  int env=ENV_HULL, objective=1, depth=1; bool lights=true;   // objective: 0 data core, 1 purge, 2 kill the boss
  std::vector<uint8_t> tile, theme, prop;                       // MW*MH each
  int sx=-1, sy=-1, ex=-1, ey=-1;                               // player start, extraction
  std::vector<LvUnit> units; std::vector<LvDecor> decor;
  Level(){ Clear(); }
  void Clear();
  int  I(int x,int y) const { return y*MW+x; }
  int  UnitAt(int x,int y) const; int DecorAt(int x,int y) const;
};
bool LV_Save(const Level& lv, const std::string& path);
bool LV_Load(Level& lv, const std::string& path, std::string* err=nullptr);
void LV_Demo(Level& lv);                                        // a small ready-to-play sample level
std::string LV_Validate(const Level& lv);                       // "" when playable, else the first problem
// load the level into the live game state (M, U, MS, LOOT...). pc must be set up (race/class/kit, Recalc).
// Units with unknown enemy names are skipped. Containers get random loot. Returns false if not playable.
bool LV_Apply(const Level& lv, std::string* err=nullptr);
// set up pc as a fresh character (race/class index, class kit equipped) - like starting a new run
void LV_MakeCharacter(int race, int cls, int sub);
