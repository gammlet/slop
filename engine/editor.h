// VOIDHAUL engine - shared editor state and tab entry points.
#pragma once
#include "ui.h"
#include "vmodel.h"
#include "level.h"

extern std::string PROJ;                 // project folder (default "mod"): models/ export/ levels/ data/
std::string ProjPath(const std::string& sub);   // PROJ + "/" + sub
std::vector<std::string> ListFiles(const std::string& dir, const char* ext);   // file names (no dir), sorted
void EnsureProjectDirs();

// tabs. Each draws itself inside `area` (virtual coords) and handles its own input.
void ModelTab(Rectangle area);
void LevelTab(Rectangle area);
void DataTab(Rectangle area);            // engine/ed_data.cpp
bool PlayTab(Rectangle area);            // returns false when the play-test wants to exit
void PlayStart(const Level& lv);         // load a level into the game state and start the play-test
void ModelEditorInit(); void LevelEditorInit();
extern bool LEVEL_RESYNC; // set when the game state was replaced (play-test); the level view re-syncs
extern Level CURLEVEL; extern std::string CURLEVEL_PATH;
extern int TAB; enum{ TAB_MODEL, TAB_LEVEL, TAB_DATA, TAB_PLAY };
// 3D viewport render target helper: renders into an RT sized to `area` (virtual coords) and draws it
RenderTexture2D& ViewRT(int slot, Rectangle area);
void BeginLit(Camera3D cam, int env);    // game shader with an environment's sun/ambient/fog, a key light at the camera
void LitPass(int pass);                  // 0 solid, 1 emissive, 2 translucent
void EndLit();
