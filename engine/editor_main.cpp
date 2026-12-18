// VOIDHAUL engine - editor app: model editor, level editor, data editor, play-test.
// Usage: voidhaul_editor [--project DIR] [--selftest] [--shots DIR]
#include "editor.h"
#include "gamedata.h"
#include "modhooks.h"
#include "rlgl.h"
#include "raymath.h"
#include <sys/stat.h>

string PROJ="mod";
int TAB=TAB_MODEL;
string ProjPath(const string& sub){ return PROJ+"/"+sub; }
vector<string> ListFiles(const string& dir,const char* ext){
  vector<string> out; if(!DirectoryExists(dir.c_str())) return out;
  FilePathList fl=LoadDirectoryFilesEx(dir.c_str(),ext,false);
  for(unsigned i=0;i<fl.count;i++) out.push_back(GetFileName(fl.paths[i]));
  UnloadDirectoryFiles(fl); std::sort(out.begin(),out.end()); return out;
}
void EnsureProjectDirs(){ for(const char* s:{"","/models","/export","/levels","/data"}){ string p=PROJ+s; mkdir(p.c_str(),0755); } }

// ---------------------------------------------------------------- 3D viewport helpers
static RenderTexture2D VRT[4]; static int VRTw[4], VRTh[4];
RenderTexture2D& ViewRT(int slot,Rectangle area){
  int w=std::max(8,(int)(area.width*ui::S)), h=std::max(8,(int)(area.height*ui::S));
  if(VRTw[slot]!=w||VRTh[slot]!=h){ if(VRTw[slot]) UnloadRenderTexture(VRT[slot]); VRT[slot]=LoadRenderTexture(w,h); SetTextureFilter(VRT[slot].texture,TEXTURE_FILTER_BILINEAR); VRTw[slot]=w; VRTh[slot]=h; }
  return VRT[slot];
}
struct EnvL{ Vector3 amb; Color fog; Color lamp; };
static const EnvL ENVS[ENV_COUNT]={ {{0.30f,0.31f,0.37f},{6,8,14,255},{200,225,255,255}}, {{0.34f,0.40f,0.50f},{26,38,54,255},{170,220,255,255}}, {{0.22f,0.30f,0.20f},{8,18,8,255},{170,255,120,255}},
  {{0.36f,0.26f,0.18f},{30,12,6,255},{255,170,90,255}}, {{0.32f,0.30f,0.26f},{18,15,10,255},{255,220,160,255}}, {{0.20f,0.19f,0.26f},{22,6,10,255},{255,120,110,255}} };
static Shader LSH;
void BeginLit(Camera3D cam,int env){
  LSH=R3D_GetShader(); const EnvL& E=ENVS[std::max(0,std::min(ENV_COUNT-1,env))];
  rlSetClipPlanes(0.05,200.0); BeginMode3D(cam); BeginShaderMode(LSH); rlDisableBackfaceCulling();
  Vector3 sun=Vector3Normalize({-0.35f,-1.f,-0.45f}); Vector2 snap{0,0};
  Vector3 amb={E.amb.x+0.12f,E.amb.y+0.12f,E.amb.z+0.12f}; Vector3 fc{E.fog.r/255.f,E.fog.g/255.f,E.fog.b/255.f}; float d=Vector3Distance(cam.position,cam.target); Vector2 fr{d+6,d+30};
  SetShaderValue(LSH,GetShaderLocation(LSH,"sunDir"),&sun,SHADER_UNIFORM_VEC3); SetShaderValue(LSH,GetShaderLocation(LSH,"ambient"),&amb,SHADER_UNIFORM_VEC3);
  SetShaderValue(LSH,GetShaderLocation(LSH,"snapRes"),&snap,SHADER_UNIFORM_VEC2); SetShaderValue(LSH,GetShaderLocation(LSH,"fogCol"),&fc,SHADER_UNIFORM_VEC3);
  SetShaderValue(LSH,GetShaderLocation(LSH,"fogRange"),&fr,SHADER_UNIFORM_VEC2); SetShaderValue(LSH,GetShaderLocation(LSH,"camPos"),&cam.position,SHADER_UNIFORM_VEC3);
  // a warm key lamp above-front of the target and a cool rim light behind, like the player's lamp in missions
  int n=2; float lp[48]={}, lc[48]={}, lr[16]={};
  Vector3 f=Vector3Normalize(Vector3Subtract(cam.position,cam.target));
  lp[0]=cam.target.x+f.x*2.5f; lp[1]=cam.target.y+2.2f; lp[2]=cam.target.z+f.z*2.5f; lc[0]=0.55f+E.lamp.r/255.f*0.4f; lc[1]=0.5f+E.lamp.g/255.f*0.4f; lc[2]=0.45f+E.lamp.b/255.f*0.35f; lr[0]=9;
  lp[3]=cam.target.x-f.x*3; lp[4]=cam.target.y+1.5f; lp[5]=cam.target.z-f.z*3; lc[3]=0.25f; lc[4]=0.3f; lc[5]=0.45f; lr[1]=7;
  SetShaderValue(LSH,GetShaderLocation(LSH,"nLights"),&n,SHADER_UNIFORM_INT);
  SetShaderValueV(LSH,GetShaderLocation(LSH,"lightPos"),lp,SHADER_UNIFORM_VEC3,16); SetShaderValueV(LSH,GetShaderLocation(LSH,"lightCol"),lc,SHADER_UNIFORM_VEC3,16); SetShaderValueV(LSH,GetShaderLocation(LSH,"lightRad"),lr,SHADER_UNIFORM_FLOAT,16);
}
void LitPass(int pass){
  rlDrawRenderBatchActive(); float em= pass==1?1.f:0.f; SetShaderValue(LSH,GetShaderLocation(LSH,"emissive"),&em,SHADER_UNIFORM_FLOAT);
  if(pass==2) rlDisableDepthMask(); else rlEnableDepthMask();
}
void EndLit(){ rlDrawRenderBatchActive(); rlEnableDepthMask(); rlEnableBackfaceCulling(); EndShaderMode(); EndMode3D(); rlSetClipPlanes(RL_CULL_DISTANCE_NEAR,RL_CULL_DISTANCE_FAR); }

// ---------------------------------------------------------------- self-test (headless logic + optional screenshots)
static int fails=0;
static void Check(bool ok,const string& what){ printf("  [%s] %s\n",ok?"ok":"FAIL",what.c_str()); if(!ok) fails++; }
extern int gs;
static int SelfTest(){
  printf("VOIDHAUL editor self-test (project %s)\n",PROJ.c_str());
  EnsureProjectDirs();
  // 1. model: build one from every primitive, save, reload, compare
  VModel m; m.name="selftest_beacon"; m.dir=ProjPath("models");
  { VPart b=VM_DefaultPart(VP_BEVEL); b.pos={0,0.15f,0}; b.size={0.7f,0.3f,0.7f}; m.parts.push_back(b);
    VPart c=VM_DefaultPart(VP_CYL); c.pos={0,0.55f,0}; c.size={0.25f,0.5f,0.25f}; c.taper=0.6f; m.parts.push_back(c);
    VPart s=VM_DefaultPart(VP_SPHERE); s.pos={0,0.9f,0}; s.size={0.22f,0.22f,0.22f}; s.col={90,220,255,255}; s.glow=true; m.parts.push_back(s);
    VPart l=VM_DefaultPart(VP_LATHE); l.pos={0.3f,0.3f,0.2f}; l.size={0.2f,0.3f,0.2f}; l.rot={0,0,20}; m.parts.push_back(l);
    VPart x=VM_DefaultPart(VP_BOX); x.pos={0,0.5f,0}; x.size={0.9f,0.05f,0.05f}; x.col={200,220,255,120}; m.parts.push_back(x); }
  m.Build();
  Check(m.tris.size()>200,"model built: "+std::to_string(m.parts.size())+" parts, "+std::to_string(m.tris.size())+" triangles");
  string mp=ProjPath("models/selftest_beacon.vmdl"); Check(VM_Save(m,mp),"saved "+mp);
  VModel r; Check(VM_Load(r,mp),"reloaded .vmdl");
  bool same=r.parts.size()==m.parts.size(); for(size_t i=0;same&&i<r.parts.size();i++) same=r.parts[i]==m.parts[i];
  Check(same&&r.tris.size()==m.tris.size(),"reloaded model identical ("+std::to_string(r.tris.size())+" triangles)");
  // 2. OBJ export + re-import as a mesh part
  string op=ProjPath("export/selftest_beacon.obj"); Check(VM_ExportOBJ(m,op),"exported "+op+" (+ .mtl)");
  vector<VTri> ot; bool ol=VM_LoadOBJ(op,ot,WHITE);
  Check(ol&&ot.size()==m.tris.size(),"OBJ re-imported: "+std::to_string(ot.size())+" triangles");
  int glowT=0, transT=0; for(auto& t:ot){ glowT+=t.glow; transT+=t.c.a<255; }
  Check(glowT>0&&transT>0,"MTL colours survived (glow tris "+std::to_string(glowT)+", translucent tris "+std::to_string(transT)+")");
  float err=0; for(size_t i=0;i<std::min(ot.size(),m.tris.size());i++) for(int k=0;k<3;k++) err=std::max(err,Vector3Distance(ot[i].p[k],m.tris[i].p[k]));
  Check(err<1e-3f,"OBJ vertex positions match (max error "+std::to_string(err)+")");
  VModel mm; mm.dir=ProjPath("models"); VPart mesh=VM_DefaultPart(VP_MESH); mesh.mesh="../export/selftest_beacon.obj"; mm.parts.push_back(mesh); mm.Build();
  Check(mm.tris.size()==m.tris.size(),"OBJ usable as a mesh part in a new model");
  // 3. data: export defaults, apply with an override + a new enemy
  string derr; Check(GD_ExportDefaults(ProjPath("data"),&derr),"exported data tables to "+ProjPath("data")+" "+derr);
  int applied=GD_Apply(ProjPath("data"),&derr); Check(applied>0&&derr.empty(),"applied JSON data ("+std::to_string(applied)+" entries) "+derr);
  // 4. level: build, save, reload, apply, play turns with the game's rules
  Level lv; LV_Demo(lv); lv.decor.push_back({8,8,"selftest_beacon",45,true});
  string lp=ProjPath("levels/selftest.vlvl"); Check(LV_Save(lv,lp),"saved level "+lp);
  Level l2; string lerr; Check(LV_Load(l2,lp,&lerr)&&l2.tile==lv.tile&&l2.prop==lv.prop&&l2.units.size()==lv.units.size()&&l2.decor.size()==1,"reloaded level identical "+lerr);
  Check(LV_Validate(l2).empty(),"level is playable");
  LV_MakeCharacter(0,0,0); Check(LV_Apply(l2,&lerr),"level loaded into the game state "+lerr);
  Check(U.size()==1+lv.units.size(),"spawned player + "+std::to_string(U.size()-1)+" enemies");
  Check(At(lv.ex,lv.ey).t==T_EXTRACT&&At(8,8).p==PR_MACHINE,"extraction + solid decor in place");
  MOD_Install(PROJ); MOD_SetDecor(l2.decor);
  gs=GS_MISSION; phase=0; busy=0; StartPlayerTurn(); int moved=0, turns=0; int hp0=U[0].hp;
  for(int t=0;t<8&&!MS.over&&U[0].alive;t++){
    // walk toward the first live enemy, attack if possible
    int tgt=-1; for(size_t i=1;i<U.size();i++) if(IsHostile((int)i)){ tgt=(int)i; break; }
    for(int step=0;step<6&&U[0].ap>0;step++){
      if(tgt>=0){ auto A=GetActions(U[tgt].x,U[tgt].y); bool did=false; for(auto& a:A) if(a.kind==AK_ATTACK&&a.ok){ DoAction(a); did=true; break; } if(did){ for(int k=0;k<400;k++) UpdateTurns(1/30.f); continue; } }
      int dx= tgt>=0? (U[tgt].x>U[0].x)-(U[tgt].x<U[0].x) : 1, dy= tgt>=0? (U[tgt].y>U[0].y)-(U[tgt].y<U[0].y) : 0;
      int ox=U[0].x, oy=U[0].y; if(!PlayerMove(ox+dx,oy+dy)&&!PlayerMove(ox+dx,oy)&&!PlayerMove(ox,oy+dy)) break;
      for(int k=0;k<200;k++) UpdateTurns(1/30.f); if(U[0].x!=ox||U[0].y!=oy) moved++; }
    EndPlayerTurn(); for(int k=0;k<2000&&phase!=0;k++) UpdateTurns(1/30.f); turns++;
  }
  Check(turns>=3&&moved>0,"play-test ran "+std::to_string(turns)+" turns, player moved "+std::to_string(moved)+" tiles, turn counter "+std::to_string(MS.turn)+", hp "+std::to_string(hp0)+"->"+std::to_string(U[0].hp));
  Check(phase==0,"turn loop returned control to the player");
  printf("SELFTEST %s fails=%d\n",fails?"FAIL":"OK",fails);
  return fails?1:0;
}

// ---------------------------------------------------------------- app
static void DrawTopBar(){
  DrawRectangle(0,0,ui::W,18,P::panel); DrawRectangle(0,18,ui::W,1,P::line);
  Tx("VOIDHAUL",6,5,P::acc); Tx("ENGINE",58,5,P::dim);
  const char* names[4]={"Model [F1]","Level [F2]","Data [F3]","Play [F5]"};
  for(int i=0;i<4;i++){ Rectangle r{110.f+i*78,2,74,15};
    if(ui::Tab(r,names[i],TAB==i)){ if(i==TAB_PLAY) PlayStart(CURLEVEL); else TAB=i; } }
  Tx("project: "+PROJ,(float)ui::W-TW("project: "+PROJ)-6,5,P::faint);
  ui::DrawStatus(110+4*78+8,5);
}
extern "C" { int glfwInit(void); void* glfwGetPrimaryMonitor(void); }
static string shotDir;
int main(int argc,char** argv){
  bool selftest=false;
  for(int i=1;i<argc;i++){ string a=argv[i];
    if(a=="--project"&&i+1<argc) PROJ=argv[++i];
    else if(a=="--selftest") selftest=true;
    else if(a=="--shots"&&i+1<argc) shotDir=argv[++i]; }
  SetTraceLogLevel(LOG_WARNING);
  BuildData();
  if(selftest&&shotDir.empty()) return SelfTest();
  if(!glfwInit()||!glfwGetPrimaryMonitor()){ fprintf(stderr,"VOIDHAUL editor: no display available (is the screen asleep or locked?)\n"); return 2; }
  SetConfigFlags(FLAG_WINDOW_RESIZABLE|FLAG_VSYNC_HINT|FLAG_MSAA_4X_HINT|(shotDir.empty()?0:FLAG_WINDOW_HIDDEN));
  InitWindow(1440,880,"VOIDHAUL Engine - editor"); SetWindowMinSize(1000,640); SetExitKey(KEY_NULL); SetTargetFPS(60);
  BuildArt(); PXA_Build(); BuildPeople(); R3D_Init(); R3D_Set(true);
  EnsureProjectDirs(); { string e; GD_Apply(ProjPath("data"),&e); }
  MOD_Install(PROJ);
  ModelEditorInit(); LevelEditorInit();
  int frame=0; int shotStep=0;
  while(!WindowShouldClose()){
    ui::Begin();
    if(!ui::Typing()){
      if(IsKeyPressed(KEY_F1)) TAB=TAB_MODEL; if(IsKeyPressed(KEY_F2)) TAB=TAB_LEVEL; if(IsKeyPressed(KEY_F3)) TAB=TAB_DATA;
      if(IsKeyPressed(KEY_F5)&&TAB!=TAB_PLAY) PlayStart(CURLEVEL); }
    BeginDrawing(); ClearBackground(P::bg);
    Rectangle area{0,19,(float)ui::W,(float)ui::H-19};
    Camera2D c2{}; c2.zoom=(float)ui::S;
    switch(TAB){
      case TAB_MODEL: ModelTab(area); break;
      case TAB_LEVEL: LevelTab(area); break;
      case TAB_DATA: BeginMode2D(c2); DataTab(area); EndMode2D(); break;
      case TAB_PLAY: if(!PlayTab(area)) TAB=TAB_LEVEL; break;
    }
    BeginMode2D(c2); DrawTopBar(); EndMode2D();
    frame++;
    bool done=false;
    if(!shotDir.empty()){ // scripted screenshots of every tool (read back before the buffer swap)
      extern void ModelShotSetup(int step); extern void LevelShotSetup(int step);
      static const int SEQ[][2]={{TAB_MODEL,0},{TAB_MODEL,1},{TAB_LEVEL,0},{TAB_LEVEL,1},{TAB_DATA,0},{TAB_PLAY,0}};
      static const char* NAMES[]={"01_model_editor.png","02_model_editor_lathe.png","03_level_editor.png","04_level_preview3d.png","05_data_editor.png","06_playtest.png"};
      if(frame==2){ TAB=SEQ[0][0]; ModelShotSetup(0); }
      if(frame%40==39){ Image im=LoadImageFromScreen(); ExportImage(im,(shotDir+"/"+NAMES[shotStep]).c_str()); UnloadImage(im); shotStep++;
        if(shotStep>=6){ printf("SHOTS OK %s\n",shotDir.c_str()); done=true; }
        else { int t=SEQ[shotStep][0], s=SEQ[shotStep][1];
          if(t==TAB_MODEL){ TAB=TAB_MODEL; ModelShotSetup(s); } else if(t==TAB_LEVEL){ TAB=TAB_LEVEL; LevelShotSetup(s); } else if(t==TAB_PLAY){ Level lv; LV_Demo(lv); PlayStart(lv); } else { TAB=t; if(t==TAB_DATA){ extern void DataShotSetup(); DataShotSetup(); } } } }
    }
    EndDrawing();
    if(done) break;
  }
  CloseWindow();
  if(selftest) return SelfTest();
  return 0;
}
