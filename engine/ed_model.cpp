// VOIDHAUL engine - model editor tab: build models from the game's primitives, save .vmdl, export OBJ.
#include "editor.h"
#include "rlgl.h"
#include "raymath.h"

static VModel MD; static string MPATH;            // current model + file name (in models/)
static int SEL=-1; static vector<vector<VPart>> UNDO, REDO; static vector<VPart> COMMITTED;
static bool dirty=false;
static float camYaw=0.7f, camPitch=0.45f, camDist=3.2f; static Vector3 camTgt{0,0.45f,0};
static bool snapOn=true; static int snapI=1; static const float SNAPS[4]={0.025f,0.05f,0.1f,0.25f}; static const char* SNAPN[4]={"0.025","0.05","0.1","0.25"};
static int gizmo=0; static const char* GIZN[3]={"Move","Rotate","Scale"};
static int env=0; static bool showRef=true, showGrid=true;
static int listScroll=0, fileScroll=0; static bool showFiles=false;
static VModel FLOOR, REF; static bool floorBuilt=false;
static Camera3D CAM;
// viewport drag state
static int dragMode=0; // 0 none, 1 orbit, 2 pan, 3 move part, 4 rotate, 5 scale
static Vector2 dragStart; static VPart dragPart; static Vector3 dragHit; static bool dragMoved=false;
static int profDrag=-1;
static const Color PAL[16]={{58,61,68,255},{122,130,142,255},{200,204,214,255},{34,36,42,255},{150,104,52,255},{110,80,56,255},{90,110,90,255},{170,34,30,255},
  {224,98,46,255},{224,186,82,255},{134,186,60,255},{98,200,232,255},{90,170,255,255},{160,112,240,255},{255,60,50,255},{240,240,230,255}};

static float Snap(float v){ if(!snapOn) return v; float s=SNAPS[snapI]; return roundf(v/s)*s; }
static void Rebuild(){ MD.Build(); }
static void ResetHistory(){ UNDO.clear(); REDO.clear(); COMMITTED=MD.parts; dirty=false; }
static bool PartsEq(const vector<VPart>& a,const vector<VPart>& b){ if(a.size()!=b.size()) return false; for(size_t i=0;i<a.size();i++) if(a[i]!=b[i]) return false; return true; }
static void Commit(){ // called every frame while nothing is being dragged: turns any change into one undo step
  if(PartsEq(MD.parts,COMMITTED)) return;
  UNDO.push_back(COMMITTED); if(UNDO.size()>200) UNDO.erase(UNDO.begin()); REDO.clear(); COMMITTED=MD.parts; dirty=true;
}
static void Undo(){ if(UNDO.empty()) return; REDO.push_back(MD.parts); MD.parts=UNDO.back(); UNDO.pop_back(); COMMITTED=MD.parts; if(SEL>=(int)MD.parts.size()) SEL=(int)MD.parts.size()-1; Rebuild(); dirty=true; }
static void Redo(){ if(REDO.empty()) return; UNDO.push_back(MD.parts); MD.parts=REDO.back(); REDO.pop_back(); COMMITTED=MD.parts; if(SEL>=(int)MD.parts.size()) SEL=(int)MD.parts.size()-1; Rebuild(); dirty=true; }

static void NewModel(){ MD=VModel(); MD.name="untitled"; MD.dir=ProjPath("models"); MPATH="untitled.vmdl"; SEL=-1; Rebuild(); ResetHistory(); }
static string FullPath(){ string f=MPATH; if(f.size()<5||f.substr(f.size()-5)!=".vmdl") f+=".vmdl"; return ProjPath("models/"+f); }
static void SaveModel(){
  string base=MPATH; if(base.size()>5&&base.substr(base.size()-5)==".vmdl") base=base.substr(0,base.size()-5);
  MD.name=base; MD.dir=ProjPath("models");
  if(VM_Save(MD,FullPath())){ dirty=false; ui::Status("Saved "+FullPath()); } else ui::Status("Could not save "+FullPath(),P::blood);
}
static void OpenModel(const string& file){
  VModel m; if(VM_Load(m,ProjPath("models/"+file))){ MD=m; MPATH=file; SEL=MD.parts.empty()?-1:0; ResetHistory(); ui::Status("Loaded "+file); }
  else ui::Status("Could not load "+file,P::blood);
}
static void ExportOBJ(){
  string base=MPATH; if(base.size()>5&&base.substr(base.size()-5)==".vmdl") base=base.substr(0,base.size()-5);
  string p=ProjPath("export/"+base+".obj");
  if(VM_ExportOBJ(MD,p)) ui::Status("Exported "+p+" + .mtl ("+std::to_string(MD.tris.size())+" triangles)"); else ui::Status("OBJ export failed: "+p,P::blood);
}
static void AddPart(int type){
  VPart p=VM_DefaultPart(type);
  if(type==VP_MESH){ auto objs=ListFiles(ProjPath("export"),".obj"); if(objs.empty()){ ui::Status("No .obj files in "+ProjPath("export")+" - put OBJ files there to import them",P::gold); return; }
    static int pick=0; pick%= (int)objs.size(); p.mesh="../export/"+objs[pick++]; p.name=objs[(pick-1)%objs.size()]; for(auto& c:p.name) if(c=='.') c='_'; }
  if(SEL>=0&&SEL<(int)MD.parts.size()){ p.pos=MD.parts[SEL].pos; p.pos.y+=0.1f; }
  MD.parts.push_back(p); SEL=(int)MD.parts.size()-1; Rebuild();
}
static void Dup(){ if(SEL<0) return; VPart p=MD.parts[SEL]; p.pos.x+=snapOn?SNAPS[snapI]*2:0.1f; MD.parts.insert(MD.parts.begin()+SEL+1,p); SEL++; Rebuild(); }
static void Del(){ if(SEL<0) return; MD.parts.erase(MD.parts.begin()+SEL); if(SEL>=(int)MD.parts.size()) SEL=(int)MD.parts.size()-1; Rebuild(); }
static void Mirror(){ if(SEL<0) return; VPart p=MD.parts[SEL]; p.pos.x=-p.pos.x; p.rot.y=-p.rot.y; p.rot.z=-p.rot.z; MD.parts.insert(MD.parts.begin()+SEL+1,p); SEL++; Rebuild(); }

static void BuildFloor(){
  FLOOR.parts.clear();
  for(int z=-1;z<=1;z++) for(int x=-1;x<=1;x++){ VPart t=VM_DefaultPart(VP_BEVEL); t.pos={(float)x,-0.03f,(float)z}; t.size={0.98f,0.06f,0.98f}; t.bevel=0.3f;
    t.col= (x==0&&z==0)? Color{70,74,84,255} : Color{44,46,52,255}; FLOOR.parts.push_back(t); }
  FLOOR.Build();
  // character-height reference (a human in the game is ~1.0 tall after the renderer's 1.3x scale is undone)
  REF.parts.clear(); VPart b=VM_DefaultPart(VP_CYL); b.pos={-0.8f,0.42f,0}; b.size={0.26f,0.5f,0.2f}; b.col={120,180,255,70}; REF.parts.push_back(b);
  VPart h=VM_DefaultPart(VP_SPHERE); h.pos={-0.8f,0.82f,0}; h.size={0.2f,0.22f,0.2f}; h.col={120,180,255,70}; REF.parts.push_back(h);
  VPart l=VM_DefaultPart(VP_CYL); l.pos={-0.8f,0.09f,0}; l.size={0.22f,0.18f,0.16f}; l.col={120,180,255,70}; REF.parts.push_back(l);
  REF.Build(); floorBuilt=true;
}

// sample models so a new project has something to look at
static void WriteSample(const string& file,const vector<VPart>& parts){
  string p=ProjPath("models/"+file); if(FileExists(p.c_str())) return; VModel m; m.name=file.substr(0,file.size()-5); m.parts=parts; VM_Save(m,p);
}
static VPart P_(int t,Vector3 pos,Vector3 size,Color c,bool glow=false,Vector3 rot={0,0,0}){ VPart p=VM_DefaultPart(t); p.pos=pos; p.size=size; p.col=c; p.glow=glow; p.rot=rot; return p; }
static void MakeSamples(){
  { vector<VPart> v; // hazard barrel (replaces the game's barrel prop when this project is loaded as a mod)
    VPart b=P_(VP_CYL,{0,0.3f,0},{0.44f,0.6f,0.44f},{170,60,40,255}); b.sides=14; v.push_back(b);
    VPart r1=P_(VP_CYL,{0,0.12f,0},{0.47f,0.05f,0.47f},{60,62,70,255}); r1.sides=14; v.push_back(r1);
    VPart r2=r1; r2.pos.y=0.48f; v.push_back(r2);
    VPart band=P_(VP_CYL,{0,0.3f,0},{0.455f,0.07f,0.455f},{255,170,40,255},true); band.sides=14; v.push_back(band);
    VPart cap=P_(VP_CYL,{0.1f,0.62f,0.05f},{0.09f,0.05f,0.09f},{200,200,190,255}); v.push_back(cap);
    WriteSample("prop_barrel.vmdl",v); }
  { vector<VPart> v; // reactor pillar decoration (lathe + glowing core)
    VPart base=P_(VP_BEVEL,{0,0.08f,0},{0.8f,0.16f,0.8f},{70,74,84,255}); v.push_back(base);
    VPart col=P_(VP_LATHE,{0,0.75f,0},{0.6f,1.2f,0.6f},{96,104,118,255}); col.prof={{0.34f,0},{0.36f,0.08f},{0.22f,0.16f},{0.2f,0.84f},{0.36f,0.92f},{0.3f,1}}; col.sides=16; v.push_back(col);
    VPart core=P_(VP_CYL,{0,0.75f,0},{0.18f,0.62f,0.18f},{90,220,255,255},true); core.sides=10; v.push_back(core);
    VPart glass=P_(VP_CYL,{0,0.75f,0},{0.3f,0.66f,0.3f},{150,220,255,90}); glass.sides=16; v.push_back(glass);
    for(int i=0;i<4;i++){ float a=i*PI/2; v.push_back(P_(VP_BOX,{cosf(a)*0.33f,0.75f,sinf(a)*0.33f},{0.05f,0.7f,0.05f},{50,52,60,255})); }
    WriteSample("reactor_pillar.vmdl",v); }
  { vector<VPart> v; // scout drone (enemy look; set "model":"scout_drone" on an enemy in data/enemies.json)
    VPart body=P_(VP_SPHERE,{0,0.75f,0},{0.42f,0.26f,0.42f},{110,118,132,255}); body.sides=16; v.push_back(body);
    VPart eye=P_(VP_SPHERE,{0,0.75f,0.19f},{0.12f,0.12f,0.08f},{255,50,40,255},true); v.push_back(eye);
    VPart ring=P_(VP_CYL,{0,0.75f,0},{0.62f,0.04f,0.62f},{60,62,72,255}); ring.sides=18; v.push_back(ring);
    for(int s=-1;s<=1;s+=2){ VPart rot=P_(VP_CYL,{s*0.34f,0.82f,0},{0.22f,0.02f,0.22f},{170,180,190,140}); rot.sides=12; v.push_back(rot); }
    VPart ant=P_(VP_CYL,{0.08f,1.0f,-0.05f},{0.02f,0.2f,0.02f},{200,200,200,255}); ant.taper=0.3f; v.push_back(ant);
    VPart tip=P_(VP_SPHERE,{0.08f,1.11f,-0.05f},{0.04f,0.04f,0.04f},{120,255,140,255},true); v.push_back(tip);
    WriteSample("scout_drone.vmdl",v); }
}

void ModelEditorInit(){ MakeSamples(); NewModel(); auto f=ListFiles(ProjPath("models"),".vmdl"); for(auto& s:f) if(s=="reactor_pillar.vmdl") OpenModel(s); }
void ModelShotSetup(int step){
  if(step==0){ OpenModel("reactor_pillar.vmdl"); SEL=2; camYaw=0.75f; camPitch=0.38f; camDist=3.0f; camTgt={0,0.55f,0}; env=0; }
  else { OpenModel("scout_drone.vmdl"); SEL=0; camYaw=-0.5f; camPitch=0.3f; camDist=2.4f; camTgt={0,0.7f,0}; env=1; gizmo=1; }
}

// ---------------------------------------------------------------- viewport
static Rectangle VIEW;
static Ray MouseRay(){ RenderTexture2D& rt=ViewRT(0,VIEW); Vector2 m{(MV.x-VIEW.x)*ui::S,(MV.y-VIEW.y)*ui::S}; return GetScreenToWorldRayEx(m,CAM,rt.texture.width,rt.texture.height); }
static int PickPart(Ray r){ float best=1e9f; int bi=-1;
  for(auto& t:MD.tris){ RayCollision c=GetRayCollisionTriangle(r,t.p[0],t.p[1],t.p[2]); if(c.hit&&c.distance<best){ best=c.distance; bi=t.part; } }
  return bi; }
static bool RayPlaneY(Ray r,float y,Vector3& hit){ if(fabsf(r.direction.y)<1e-5f) return false; float t=(y-r.position.y)/r.direction.y; if(t<0) return false; hit=Vector3Add(r.position,Vector3Scale(r.direction,t)); return true; }

static void ViewportInput(){
  bool over=CheckCollisionPointRec(MV,VIEW)&&!UIBLOCK;
  bool alt=IsKeyDown(KEY_LEFT_ALT)||IsKeyDown(KEY_RIGHT_ALT), shift=IsKeyDown(KEY_LEFT_SHIFT)||IsKeyDown(KEY_RIGHT_SHIFT);
  if(over&&WHEEL!=0){ camDist=std::max(0.4f,std::min(30.f,camDist*(WHEEL>0?0.88f:1.14f))); WHEEL=0; }
  if(dragMode==0&&over){
    if(IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)){ dragMode= shift?2:1; dragStart=MV; }
    else if(IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE)){ dragMode=2; dragStart=MV; }
    else if(LCLK){ EatClick(); dragStart=MV; dragMoved=false;
      if(alt){ dragMode=1; }
      else { int p=PickPart(MouseRay());
        if(p>=0){ SEL=p; dragPart=MD.parts[SEL]; dragMode= gizmo==0?3:gizmo==1?4:5;
          if(dragMode==3){ if(!RayPlaneY(MouseRay(),dragPart.pos.y,dragHit)) dragHit=dragPart.pos; } }
        else SEL=-1; } }
  }
  Vector2 d{MV.x-dragStart.x, MV.y-dragStart.y};
  if(dragMode==1){ Vector2 md=GetMouseDelta(); camYaw-=md.x*0.008f; camPitch=std::max(-1.45f,std::min(1.45f,camPitch+md.y*0.008f)); }
  if(dragMode==2){ Vector2 md=GetMouseDelta(); Vector3 f=Vector3Normalize(Vector3Subtract(CAM.target,CAM.position)); Vector3 rgt=Vector3Normalize(Vector3CrossProduct(f,{0,1,0})); Vector3 up=Vector3CrossProduct(rgt,f);
    float k=camDist*0.0016f; camTgt=Vector3Add(camTgt,Vector3Add(Vector3Scale(rgt,-md.x*k),Vector3Scale(up,md.y*k))); }
  if(dragMode>=3&&SEL>=0&&SEL<(int)MD.parts.size()){
    if(fabsf(d.x)+fabsf(d.y)>2) dragMoved=true;
    VPart& p=MD.parts[SEL]; VPart before=p;
    if(dragMoved){
      if(dragMode==3){
        if(shift){ p.pos.y=Snap(dragPart.pos.y-d.y*camDist*0.004f); }
        else { Vector3 h; if(RayPlaneY(MouseRay(),dragPart.pos.y,h)){ p.pos.x=Snap(dragPart.pos.x+h.x-dragHit.x); p.pos.z=Snap(dragPart.pos.z+h.z-dragHit.z); } } }
      else if(dragMode==4){ float a=d.x*0.8f; float step=snapOn?15.f:1.f; a=roundf(a/step)*step;
        bool ctrl=IsKeyDown(KEY_LEFT_CONTROL)||IsKeyDown(KEY_LEFT_SUPER);
        p.rot=dragPart.rot; if(shift) p.rot.x=fmodf(dragPart.rot.x+a,360); else if(ctrl) p.rot.z=fmodf(dragPart.rot.z+a,360); else p.rot.y=fmodf(dragPart.rot.y+a,360); }
      else if(dragMode==5){ float k=std::max(0.05f,1+d.x*0.01f);
        auto S=[&](float v){ float s=std::max(0.01f,v*k); return snapOn? std::max(SNAPS[0],roundf(s/SNAPS[0])*SNAPS[0]) : s; };
        p.size=dragPart.size; if(shift) p.size.y=S(dragPart.size.y); else { p.size.x=S(dragPart.size.x); p.size.y=S(dragPart.size.y); p.size.z=S(dragPart.size.z); } }
      if(p!=before) Rebuild(); }
  }
  if(dragMode&&!IsMouseButtonDown(MOUSE_BUTTON_LEFT)&&!IsMouseButtonDown(MOUSE_BUTTON_RIGHT)&&!IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)) dragMode=0;
}
static void DrawViewport(){
  if(!floorBuilt) BuildFloor();
  RenderTexture2D& rt=ViewRT(0,VIEW);
  CAM.target=camTgt; CAM.position={camTgt.x+sinf(camYaw)*cosf(camPitch)*camDist, camTgt.y+sinf(camPitch)*camDist, camTgt.z+cosf(camYaw)*cosf(camPitch)*camDist};
  CAM.up={0,1,0}; CAM.fovy=40; CAM.projection=CAMERA_PERSPECTIVE;
  BeginTextureMode(rt); ClearBackground({8,9,12,255});
  DrawRectangleGradientV(0,0,rt.texture.width,rt.texture.height,{20,22,30,255},{4,5,8,255});
  BeginLit(CAM,env);
  for(int pass=0;pass<3;pass++){ LitPass(pass); VM_Draw(FLOOR,pass); VM_Draw(MD,pass,nullptr,SEL); if(showRef) VM_Draw(REF,pass); }
  EndLit();
  BeginMode3D(CAM);
  if(showGrid){ float s=snapOn?std::max(0.1f,SNAPS[snapI]):0.25f; int n=(int)(1.5f/s);
    for(int i=-n;i<=n;i++){ Color c= i==0? Color{90,95,110,160} : Color{60,64,76,70}; DrawLine3D({i*s,0.002f,-n*s},{i*s,0.002f,n*s},c); DrawLine3D({-n*s,0.002f,i*s},{n*s,0.002f,i*s},c); } }
  DrawLine3D({0,0.003f,0},{0.4f,0.003f,0},{230,70,60,255}); DrawLine3D({0,0,0},{0,0.4f,0},{90,220,90,255}); DrawLine3D({0,0.003f,0},{0,0.003f,0.4f},{80,140,255,255});
  if(SEL>=0&&SEL<(int)MD.parts.size()){ const VPart& p=MD.parts[SEL];
    Vector3 mn{1e9f,1e9f,1e9f}, mx{-1e9f,-1e9f,-1e9f}; for(auto& t:MD.tris) if(t.part==SEL) for(int k=0;k<3;k++){ mn=Vector3Min(mn,t.p[k]); mx=Vector3Max(mx,t.p[k]); }
    if(mn.x<1e8f) DrawBoundingBox({mn,mx},{255,150,60,255});
    float L=0.25f+camDist*0.05f;
    if(gizmo==0){ DrawLine3D(p.pos,Vector3Add(p.pos,{L,0,0}),{230,70,60,255}); DrawLine3D(p.pos,Vector3Add(p.pos,{0,L,0}),{90,220,90,255}); DrawLine3D(p.pos,Vector3Add(p.pos,{0,0,L}),{80,140,255,255}); }
    else if(gizmo==1){ for(int i=0;i<32;i++){ float a=i*PI/16, b=(i+1)*PI/16; DrawLine3D({p.pos.x+cosf(a)*L,p.pos.y,p.pos.z+sinf(a)*L},{p.pos.x+cosf(b)*L,p.pos.y,p.pos.z+sinf(b)*L},{90,220,90,255}); } }
    else DrawCubeWires(p.pos,0.06f,0.06f,0.06f,{255,220,90,255});
    DrawLine3D({p.pos.x,0,p.pos.z},p.pos,{255,150,60,90}); }
  EndMode3D();
  EndTextureMode();
}

// ---------------------------------------------------------------- panels
static void LeftPanel(Rectangle a){
  PanelR(a); float x=a.x+5, y=a.y+5, w=a.width-10;
  Tx("MODEL",x,y,P::acc); Tx(dirty?"* unsaved":"",x+44,y,P::gold); y+=13;
  ui::Text({x,y,w,13},MPATH,"file name"); y+=16;
  float bw=(w-3)/2;
  if(Btn({x,y,bw,13},"New")) NewModel();
  if(Btn({x+bw+3,y,bw,13},"Save  ^S")) SaveModel(); y+=15;
  if(Btn({x,y,bw,13},showFiles?"Open  v":"Open  >")) showFiles=!showFiles;
  if(Btn({x+bw+3,y,bw,13},"Export OBJ")) ExportOBJ(); y+=16;
  if(showFiles){ auto files=ListFiles(ProjPath("models"),".vmdl"); int sel=-1; for(size_t i=0;i<files.size();i++) if(files[i]==MPATH) sel=(int)i;
    int c=ui::List({x,y,w,84},files,sel,fileScroll); if(c>=0){ OpenModel(files[c]); showFiles=false; } y+=88; }
  ui::Sep(x,y,w); y+=4; Tx("ADD PART",x,y,P::dim); y+=12;
  const char* lab[VP_COUNT]={"Box","Bevel box","Cylinder","Sphere","Lathe","OBJ mesh"};
  for(int i=0;i<VP_COUNT;i++){ if(Btn({x+(i%2)*(bw+3),y+(i/2)*15.f,bw,13},lab[i])) AddPart(i); } y+=47;
  ui::Sep(x,y,w); y+=4; Tx("PARTS ("+std::to_string(MD.parts.size())+")",x,y,P::dim); y+=12;
  vector<string> names; for(size_t i=0;i<MD.parts.size();i++){ const VPart& p=MD.parts[i]; names.push_back(std::to_string(i)+"  "+(p.name.empty()?VP_NAME[p.type]:p.name)+(p.glow?"  *":"")); }
  float lh=std::max(40.f,a.y+a.height-y-38);
  int c=ui::List({x,y,w,lh},names,SEL,listScroll); if(c>=0) SEL=c; y+=lh+3;
  float qw=(w-9)/4;
  if(Btn({x,y,qw,13},"Dup")) Dup(); if(Btn({x+qw+3,y,qw,13},"Mirror")) Mirror(); if(Btn({x+2*(qw+3),y,qw,13},"Delete")) Del();
  if(Btn({x+3*(qw+3),y,qw,13},"Up",SEL>0)){ std::swap(MD.parts[SEL],MD.parts[SEL-1]); SEL--; Rebuild(); } y+=15;
  if(Btn({x,y,bw,13},"Undo  ^Z",!UNDO.empty())) Undo(); if(Btn({x+bw+3,y,bw,13},"Redo  ^Y",!REDO.empty())) Redo();
}
static void ProfileEditor(VPart& p,Rectangle r){
  DrawRectangleRec(r,{12,13,16,255}); DrawRectangleLinesEx(r,1,P::line);
  auto toS=[&](Vector2 q){ return Vector2{r.x+4+q.x/0.5f*(r.width-8), r.y+r.height-4-q.y*(r.height-8)}; };
  auto toP=[&](Vector2 s){ return Vector2{std::max(0.f,std::min(0.5f,(s.x-r.x-4)/(r.width-8)*0.5f)), std::max(0.f,std::min(1.f,(r.y+r.height-4-s.y)/(r.height-8)))}; };
  DrawLine((int)r.x+4,(int)r.y+2,(int)r.x+4,(int)(r.y+r.height-2),P::faint);
  for(size_t i=0;i+1<p.prof.size();i++){ Vector2 a=toS(p.prof[i]), b=toS(p.prof[i+1]); DrawLineV(a,b,P::ink); }
  int hov=-1; for(size_t i=0;i<p.prof.size();i++){ Vector2 s=toS(p.prof[i]); bool h=CheckCollisionPointCircle(MV,s,4); if(h) hov=(int)i;
    DrawRectangle((int)s.x-2,(int)s.y-2,5,5,(int)i==profDrag?P::acc:(h?WHITE:P::gold)); }
  if(hov>=0&&LCLK&&!UIBLOCK){ EatClick(); profDrag=hov; }
  if(profDrag>=0&&profDrag<(int)p.prof.size()){ if(ui::mouseDown){ Vector2 q=toP(MV); q.x=roundf(q.x/0.01f)*0.01f; q.y=roundf(q.y/0.01f)*0.01f; if(q.x!=p.prof[profDrag].x||q.y!=p.prof[profDrag].y){ p.prof[profDrag]=q; Rebuild(); } } else profDrag=-1; }
  else profDrag=-1;
  if(hov<0&&CheckCollisionPointRec(MV,r)&&IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)&&!UIBLOCK){ // right click: insert a point
    Vector2 q=toP(MV); size_t at=p.prof.size(); for(size_t i=0;i<p.prof.size();i++) if(p.prof[i].y>q.y){ at=i; break; } p.prof.insert(p.prof.begin()+at,q); Rebuild(); }
  if(hov>=0&&IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)&&p.prof.size()>2&&!UIBLOCK){ p.prof.erase(p.prof.begin()+hov); Rebuild(); }
}
static void RightPanel(Rectangle a){
  PanelR(a); float x=a.x+5, y=a.y+5, w=a.width-10;
  if(SEL<0||SEL>=(int)MD.parts.size()){
    Tx("PROPERTIES",x,y,P::acc); y+=16;
    TxWrap("Select a part (click it in the view or in the list), or add one on the left.\n\nView: right-drag orbit, Shift+right / middle-drag pan, wheel zoom.\n\nLeft-drag a part to move it on the ground plane, Shift+drag moves it up/down. W/E/R: move / rotate / scale tool. Arrows / PgUp / PgDn nudge by the snap step.\n\nCtrl+D duplicate, Del delete, Ctrl+Z / Ctrl+Y undo / redo, Ctrl+S save.\n\nModels: 1 unit = one tile, stand on y=0, face +z. Name a model prop_<prop> (e.g. prop_barrel) or unit_<enemy> to replace game art when the project is loaded as a mod.",x,y,(int)w,P::dim,11);
    return; }
  VPart& p=MD.parts[SEL]; VPart before=p;
  Tx("PART "+std::to_string(SEL)+"  "+VP_NAME[p.type],x,y,P::acc); y+=13;
  ui::Text({x,y,w,13},p.name,"name (optional)"); y+=16;
  float rh=13, cw=(w-4)/3;
  auto vec3=[&](const char* lab,Vector3& v,float step,float mn,float mx){ Tx(lab,x,y+2,P::dim); y+=11;
    ui::Num({x,y,cw,rh},"",v.x,step,mn,mx,3); ui::Num({x+cw+2,y,cw,rh},"",v.y,step,mn,mx,3); ui::Num({x+2*(cw+2),y,cw,rh},"",v.z,step,mn,mx,3); y+=rh+3; };
  float st=snapOn?SNAPS[snapI]:0.01f;
  vec3("Position  x / y / z",p.pos,st,-20,20); vec3("Rotation (deg)",p.rot,snapOn?15.f:1.f,-360,360); vec3(p.type==VP_MESH?"Scale":"Size",p.size,snapOn?SNAPS[0]:0.01f,0.005f,20);
  ui::Sep(x,y,w); y+=4;
  Tx("Colour",x,y+2,P::dim); DrawRectangle((int)(x+w-30),(int)y,30,10,p.col); DrawRectangleLines((int)(x+w-30),(int)y,30,10,P::line); y+=13;
  { float r=p.col.r,g=p.col.g,b=p.col.b,al=p.col.a; float qw=(w-6)/4;
    ui::Num({x,y,qw,rh},"",r,1,0,255,0); ui::Num({x+qw+2,y,qw,rh},"",g,1,0,255,0); ui::Num({x+2*(qw+2),y,qw,rh},"",b,1,0,255,0); ui::Num({x+3*(qw+2),y,qw,rh},"",al,1,10,255,0);
    p.col={(unsigned char)r,(unsigned char)g,(unsigned char)b,(unsigned char)al}; y+=rh+2;
    Tx("R     G     B     Alpha",x+4,y,P::faint); y+=11; }
  for(int i=0;i<16;i++){ Color c=PAL[i]; c.a=p.col.a; if(ui::Swatch({x+(i%8)*(w/8),y+(i/8)*11.f,w/8-2,9},PAL[i],PAL[i].r==p.col.r&&PAL[i].g==p.col.g&&PAL[i].b==p.col.b)) p.col=c; } y+=25;
  ui::Toggle({x,y,w/2-2,13},"Glow",p.glow); { bool tr=p.col.a<255; if(ui::Toggle({x+w/2,y,w/2,13},"Translucent",tr)) p.col.a= tr?120:255; } y+=17;
  ui::Sep(x,y,w); y+=4;
  if(p.type==VP_CYL||p.type==VP_SPHERE||p.type==VP_LATHE){ ui::Int({x,y,w,rh},"Sides",p.sides,3,48); y+=rh+3; }
  if(p.type==VP_CYL){ ui::Num({x,y,w,rh},"Taper",p.taper,0.05f,0,4,2); y+=rh+2; Tx("1 = cylinder, 0 = cone",x,y,P::faint); y+=12; }
  if(p.type==VP_BEVEL){ ui::Num({x,y,w,rh},"Bevel",p.bevel,0.01f,0,0.45f,2); y+=rh+3; }
  if(p.type==VP_LATHE){ Tx("Profile: drag points, right-click",x,y,P::dim); y+=10; Tx("to add / remove (radius, height)",x,y,P::dim); y+=12;
    float ph=std::min(110.f,a.y+a.height-y-6); ProfileEditor(p,{x,y,w,ph}); y+=ph+4; }
  if(p.type==VP_MESH){ Tx("OBJ file (relative to models/):",x,y,P::dim); y+=11; ui::Text({x,y,w,13},p.mesh); y+=16;
    auto objs=ListFiles(ProjPath("export"),".obj"); static int sc=0; int sel=-1; for(size_t i=0;i<objs.size();i++) if("../export/"+objs[i]==p.mesh) sel=(int)i;
    float lh=std::min(80.f,a.y+a.height-y-4); int c=ui::List({x,y,w,lh},objs,sel,sc); if(c>=0){ p.mesh="../export/"+objs[c]; } }
  if(p!=before) Rebuild();
}

void ModelTab(Rectangle area){
  Rectangle L{area.x,area.y,150,area.height}, R{area.x+area.width-168,area.y,168,area.height};
  VIEW={L.x+L.width+1,area.y+14,R.x-L.x-L.width-2,area.height-14-12};
  // keyboard
  bool ctrl=IsKeyDown(KEY_LEFT_CONTROL)||IsKeyDown(KEY_RIGHT_CONTROL)||IsKeyDown(KEY_LEFT_SUPER)||IsKeyDown(KEY_RIGHT_SUPER);
  if(!ui::Typing()){
    if(ctrl&&IsKeyPressed(KEY_Z)){ if(IsKeyDown(KEY_LEFT_SHIFT)) Redo(); else Undo(); }
    if(ctrl&&IsKeyPressed(KEY_Y)) Redo();
    if(ctrl&&IsKeyPressed(KEY_S)) SaveModel();
    if(ctrl&&IsKeyPressed(KEY_D)) Dup();
    if(!ctrl){ if(IsKeyPressed(KEY_W)) gizmo=0; if(IsKeyPressed(KEY_E)) gizmo=1; if(IsKeyPressed(KEY_R)) gizmo=2; if(IsKeyPressed(KEY_G)) snapOn=!snapOn; if(IsKeyPressed(KEY_F)&&SEL>=0) camTgt=MD.parts[SEL].pos; }
    if((IsKeyPressed(KEY_DELETE)||IsKeyPressed(KEY_BACKSPACE))&&SEL>=0) Del();
    if(SEL>=0&&SEL<(int)MD.parts.size()){ float s=snapOn?SNAPS[snapI]:0.01f; VPart& p=MD.parts[SEL]; Vector3 o=p.pos;
      // nudge relative to the camera so arrows feel right from any angle
      float fx=-sinf(camYaw), fz=-cosf(camYaw); bool xm=fabsf(fx)>fabsf(fz);
      auto nud=[&](int k,float dx,float dz){ if(IsKeyPressed(k)||IsKeyPressedRepeat(k)){ p.pos.x+=dx*s; p.pos.z+=dz*s; } };
      if(xm){ nud(KEY_UP,fx>0?1.f:-1.f,0); nud(KEY_DOWN,fx>0?-1.f:1.f,0); nud(KEY_RIGHT,0,fx>0?1.f:-1.f); nud(KEY_LEFT,0,fx>0?-1.f:1.f); }
      else { nud(KEY_UP,0,fz>0?1.f:-1.f); nud(KEY_DOWN,0,fz>0?-1.f:1.f); nud(KEY_RIGHT,fz>0?-1.f:1.f,0); nud(KEY_LEFT,fz>0?1.f:-1.f,0); }
      if(IsKeyPressed(KEY_PAGE_UP)||IsKeyPressedRepeat(KEY_PAGE_UP)) p.pos.y+=s; if(IsKeyPressed(KEY_PAGE_DOWN)||IsKeyPressedRepeat(KEY_PAGE_DOWN)) p.pos.y-=s;
      if(o.x!=p.pos.x||o.y!=p.pos.y||o.z!=p.pos.z) Rebuild(); }
  }
  Camera2D c2{}; c2.zoom=(float)ui::S;
  // panels first (so they can eat clicks), viewport input after
  DrawViewport(); // renders into its own texture (must be outside Mode2D)
  BeginMode2D(c2);
  RenderTexture2D& rt=ViewRT(0,VIEW);
  DrawTexturePro(rt.texture,{0,0,(float)rt.texture.width,-(float)rt.texture.height},VIEW,{0,0},0,WHITE);
  LeftPanel(L); RightPanel(R);
  // toolbar above the view
  float tx=VIEW.x+2, ty=area.y+1;
  for(int i=0;i<3;i++) if(ui::Tab({tx+i*42,ty,40,12},GIZN[i],gizmo==i)) gizmo=i; tx+=128;
  ui::Toggle({tx,ty,40,12},"Snap",snapOn); tx+=42; ui::Cycle({tx,ty,50,12},"",snapI,4,SNAPN); tx+=53;
  ui::Cycle({tx,ty,90,12},"",env,ENV_COUNT,ENV_NAME); tx+=93;
  if(tx+80<VIEW.x+VIEW.width){ ui::Toggle({tx,ty,34,12},"Grid",showGrid); tx+=36; ui::Toggle({tx,ty,44,12},"Human",showRef); }
  // status line under the view
  string info=std::to_string(MD.tris.size())+" tris   "+(SEL>=0?"selected: part "+std::to_string(SEL):string("nothing selected"))+"   RMB orbit, Shift+RMB pan, wheel zoom";
  Tx(info,VIEW.x+3,VIEW.y+VIEW.height+2,P::faint);
  ViewportInput();
  EndMode2D();
  if(!ui::Dragging()&&dragMode==0&&profDrag<0&&!ui::Typing()) Commit();
}
