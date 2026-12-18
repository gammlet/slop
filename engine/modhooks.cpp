#include "modhooks.h"
#include "gamedata.h"
#include "vmodel.h"
#include "rlgl.h"

static string MDIR; static vector<LvDecor> DECOR; static vector<int> DECOR_AT; // cell -> decor index+1
static VModel FALLBACK; static bool fallbackBuilt=false;
static string Lower(string s){ for(auto& c:s){ c=(char)tolower((unsigned char)c); if(c==' ') c='_'; } return s; }
static const VModel* ModelFile(const string& name){ if(name.empty()||MDIR.empty()) return nullptr; string p=MDIR+"/models/"+name; if(p.size()<5||p.substr(p.size()-5)!=".vmdl") p+=".vmdl"; return VM_Get(p); }

string MOD_ModelPathForEnemy(int def){
  if(def<0||def>=(int)ENEMIES.size()||MDIR.empty()) return "";
  if(def<(int)GD_ENEMY_MODEL.size()&&!GD_ENEMY_MODEL[def].empty()){ string p=MDIR+"/models/"+GD_ENEMY_MODEL[def]; if(p.substr(p.size()-5)!=".vmdl") p+=".vmdl"; if(FileExists(p.c_str())) return p; }
  string p=MDIR+"/models/unit_"+Lower(ENEMIES[def].name)+".vmdl"; return FileExists(p.c_str())? p : "";
}
static void BuildFallback(){ // generic figure for custom enemies that have no model
  FALLBACK.parts.clear(); VPart b=VM_DefaultPart(VP_BEVEL); b.pos={0,0.45f,0}; b.size={0.42f,0.5f,0.3f}; b.col={120,110,100,255}; FALLBACK.parts.push_back(b);
  VPart h=VM_DefaultPart(VP_SPHERE); h.pos={0,0.85f,0}; h.size={0.28f,0.28f,0.28f}; h.col={150,140,130,255}; FALLBACK.parts.push_back(h);
  VPart e=VM_DefaultPart(VP_BOX); e.pos={0,0.88f,0.13f}; e.size={0.16f,0.04f,0.04f}; e.col={255,60,40,255}; e.glow=true; FALLBACK.parts.push_back(e);
  for(int s=-1;s<=1;s+=2){ VPart l=VM_DefaultPart(VP_CYL); l.pos={s*0.1f,0.1f,0}; l.size={0.12f,0.22f,0.12f}; l.col={70,66,62,255}; FALLBACK.parts.push_back(l); }
  FALLBACK.Build(); fallbackBuilt=true; }

static bool PropHook(int x,int y,int pass){
  int i=Idx(x,y);
  if(i<(int)DECOR_AT.size()&&DECOR_AT[i]&&DECOR[DECOR_AT[i]-1].solid) return true; // solid decor: drawn by the scene hook
  const Cell& c=At(x,y); if(!c.p||c.p>=PR_COUNT) return false;
  const VModel* m=ModelFile(string("prop_")+PROP_KEY[c.p]); if(!m) return false;
  rlPushMatrix(); rlTranslatef(x+0.5f,0,y+0.5f); VM_Draw(*m,pass,R3D_Shade); rlPopMatrix(); return true;
}
static bool UnitHook(int ui,int pass){
  if(ui<0||ui>=(int)U.size()) return false; const Unit& u=U[ui]; const VModel* m=nullptr;
  if(ui==0) m=ModelFile("player");
  else { string p=MOD_ModelPathForEnemy(u.def); if(!p.empty()) m=VM_Get(p);
    if(!m&&u.def>=GD_BASE_ENEMIES&&GD_BASE_ENEMIES>0){ if(!fallbackBuilt) BuildFallback(); m=&FALLBACK; } }
  if(!m) return false;
  rlPushMatrix(); rlScalef(1/1.3f,1/1.3f,1/1.3f);   // the renderer scales characters by 1.3; models are authored in tiles
  float bob= (fabsf(u.x-u.dx)+fabsf(u.y-u.dy))>0.02f? fabsf(sinf((u.dx+u.dy)*PI*2))*0.05f : 0; rlTranslatef(0,bob,0);
  VM_Draw(*m,pass,R3D_Shade); rlPopMatrix(); return true;
}
static void SceneHook(int pass){
  for(auto& d:DECOR){ if(!InB(d.x,d.y)) continue; const Cell& c=At(d.x,d.y); if(!c.seen) continue;
    const VModel* m=ModelFile(d.model); if(!m) continue;
    rlPushMatrix(); rlTranslatef(d.x+0.5f,0,d.y+0.5f); if(d.yaw!=0) rlRotatef(d.yaw,0,1,0); VM_Draw(*m,pass,R3D_Shade); rlPopMatrix(); }
}
void MOD_SetDecor(const vector<LvDecor>& decor){ DECOR=decor; DECOR_AT.assign(MW*MH,0); for(size_t i=0;i<DECOR.size();i++) if(InB(DECOR[i].x,DECOR[i].y)) DECOR_AT[Idx(DECOR[i].x,DECOR[i].y)]=(int)i+1; }
void MOD_Install(const string& dir){ MDIR=dir; R3D_PropHook=PropHook; R3D_UnitHook=UnitHook; R3D_SceneHook=SceneHook; }
void MOD_Uninstall(){ R3D_PropHook=nullptr; R3D_UnitHook=nullptr; R3D_SceneHook=nullptr; MDIR.clear(); DECOR.clear(); DECOR_AT.clear(); }
string MOD_LoadIntoGame(const string& dir){
  string err; int n=GD_Apply(dir+"/data",&err); MOD_Install(dir);
  int models=0; FilePathList fl=LoadDirectoryFilesEx((dir+"/models").c_str(),".vmdl",false); models=(int)fl.count; UnloadDirectoryFiles(fl);
  string s="mod '"+dir+"': "+std::to_string(n)+" data entries, "+std::to_string(models)+" models"; if(!err.empty()) s+=" ("+err+")"; return s;
}
