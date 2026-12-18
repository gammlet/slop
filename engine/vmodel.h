// VOIDHAUL engine - primitive-built models (.vmdl), mesh generation, OBJ/MTL export + import.
// Units: 1.0 = one game tile. Models stand on y=0 and face +z. Characters in the game are ~1.3 tall.
#pragma once
#include "raylib.h"
#include <string>
#include <vector>
#include <map>

enum VPartType{ VP_BOX, VP_BEVEL, VP_CYL, VP_SPHERE, VP_LATHE, VP_MESH, VP_COUNT };
extern const char* VP_NAME[VP_COUNT];      // "box","bevel","cyl","sphere","lathe","mesh"

struct VPart{
  int type=VP_BOX;
  std::string name;                          // optional label (no spaces)
  Vector3 pos{0,0.25f,0}, rot{0,0,0}, size{0.5f,0.5f,0.5f};   // rot = XYZ euler degrees, size = full extents
  Color col{150,150,160,255};                // alpha < 255 -> translucent pass
  bool glow=false;                           // emissive pass (screens, eyes, lamps)
  int sides=12;                              // cylinder / lathe / sphere segments
  float taper=1.f;                           // cylinder: top radius / bottom radius (0 = cone)
  float bevel=0.15f;                         // bevel box: chamfer as a fraction of the smallest side (0..0.45)
  std::vector<Vector2> prof;                 // lathe profile: (radius, height) with height 0..1, radius 0..0.5
  std::string mesh;                          // VP_MESH: OBJ file (relative to the model's folder or absolute)
  bool operator==(const VPart& o) const;
  bool operator!=(const VPart& o) const { return !(*this==o); }
};

struct VTri{ Vector3 p[3], n[3]; Color c; bool glow; int part; };

struct VModel{
  std::string name="untitled";
  std::vector<VPart> parts;
  std::string dir;                           // folder the model was loaded from (for mesh parts)
  // cached geometry (model space). Call Build() after editing parts.
  std::vector<VTri> tris; BoundingBox bounds{{0,0,0},{0,0,0}};
  void Build();
};

VPart VM_DefaultPart(int type);
std::vector<Vector2> VM_DefaultProfile();
Matrix VM_PartMatrix(const VPart& p);       // scale->rotate->translate (scale omitted for box/bevel, baked into geometry)
void VM_BuildPart(const VPart& p, int index, std::vector<VTri>& out, const std::string& dir);

bool VM_Save(const VModel& m, const std::string& path);
bool VM_Load(VModel& m, const std::string& path);              // builds geometry too
std::string VM_ToText(const VModel& m);
bool VM_FromText(VModel& m, const std::string& text);

// OBJ: one "o" group per part, materials by colour (Kd) with Ke for glowing parts
bool VM_ExportOBJ(const VModel& m, const std::string& objPath);   // also writes <same name>.mtl
// load an OBJ (+ its MTL colours) into triangles; used by mesh parts and by the round-trip self-test
bool VM_LoadOBJ(const std::string& path, std::vector<VTri>& out, Color fallback);

// draw through rlgl immediate mode. pass: 0 solid, 1 emissive, 2 translucent (matching render3d's passes).
// shade (optional) lets the game tint colours (fog of war / hit flash).
void VM_Draw(const VModel& m, int pass, Color (*shade)(Color)=nullptr, int highlightPart=-1);
// cache of models by file path (reloaded when the file changes on disk)
const VModel* VM_Get(const std::string& path);
void VM_ClearCache();
