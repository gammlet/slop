// VOIDHAUL engine - level editor tab: paint tiles/themes, place props, enemies, decorations, start and extraction.
// The 2D view is drawn with the game's own pixel art, the 3D preview with the game's 3D renderer.
#include "editor.h"
#include "gamedata.h"
#include "modhooks.h"

bool LEVEL_RESYNC=false; Level CURLEVEL; string CURLEVEL_PATH="untitled.vlvl";
static vector<Level> LUNDO, LREDO; static bool ldirty=false;
enum{ LT_TILE, LT_THEME, LT_PROP, LT_UNIT, LT_DECOR, LT_START, LT_EXTRACT, LT_COUNT };
static const char* LT_NAME[LT_COUNT]={"Tiles","Themes","Props","Units","Decor","Start","Extract"};
static int tool=LT_TILE, tileSel=T_WALL, themeSel=RT_CARGO, propSel=PR_CRATE, unitSel=0, decorSel=0, shape=0, unitTeam=1; static bool unitBoss=false, decorSolid=true; static float decorYaw=0;
static const char* SHAPE_NAME[3]={"Brush","Rect","Room"};
static const char* TEAM_NAME[3]={"Neutral","Hostile","Ally"};
static const int TILE_PALETTE[]={T_FLOOR,T_GRATE,T_WALL,T_DOOR,T_DOOR_LOCKED,T_WINDOW,T_VENT,T_WATER,T_AIRLOCK,T_RUBBLE,T_SHUTTER,T_SPACE};
static bool view3d=false; static float gz=1.f; static Vector2 pan{0,0}; static int listSc[LT_COUNT]={0}; static int fileSc=0; static bool showFiles=false;
static bool stroke=false; static int rx0=-1, ry0=-1; static bool synced=false;
static Rectangle GV;  // grid / 3D view rect

static void LMark(){ LUNDO.push_back(CURLEVEL); if(LUNDO.size()>60) LUNDO.erase(LUNDO.begin()); LREDO.clear(); ldirty=true; synced=false; }
static void LUndo(){ if(LUNDO.empty()) return; LREDO.push_back(CURLEVEL); CURLEVEL=LUNDO.back(); LUNDO.pop_back(); synced=false; ldirty=true; }
static void LRedo(){ if(LREDO.empty()) return; LUNDO.push_back(CURLEVEL); CURLEVEL=LREDO.back(); LREDO.pop_back(); synced=false; ldirty=true; }
static string LFull(){ string f=CURLEVEL_PATH; if(f.size()<5||f.substr(f.size()-5)!=".vlvl") f+=".vlvl"; return ProjPath("levels/"+f); }
static void LSave(){ if(LV_Save(CURLEVEL,LFull())){ ldirty=false; ui::Status("Saved "+LFull()); } else ui::Status("Could not save "+LFull(),P::blood); }
static void LOpen(const string& f){ Level l; string e; if(LV_Load(l,ProjPath("levels/"+f),&e)){ CURLEVEL=l; CURLEVEL_PATH=f; LUNDO.clear(); LREDO.clear(); ldirty=false; synced=false; ui::Status("Loaded "+f); } else ui::Status(e,P::blood); }

// copy the level into the live game cells so the game's renderers can draw it
static void Sync(){
  const Level& lv=CURLEVEL;
  for(int y=0;y<MH;y++) for(int x=0;x<MW;x++){ Cell& c=At(x,y); int i=lv.I(x,y); Cell n; n.t=lv.tile[i]; n.rt=lv.theme[i]; n.p=lv.prop[i]; n.var=(uint8_t)(Hash(x,y)%100); n.seen=n.vis=true; n.room= n.t==T_FLOOR?0:-1; c=n; }
  for(auto& d:lv.decor) if(d.solid&&InB(d.x,d.y)&&!At(d.x,d.y).p){ At(d.x,d.y).p=PR_MACHINE; At(d.x,d.y).ps=3; }
  if(lv.ex>=0&&InB(lv.ex,lv.ey)) At(lv.ex,lv.ey).t=T_EXTRACT;
  float ax=U.empty()?MW/2.f:U[0].dx, ay=U.empty()?MH/2.f:U[0].dy;
  U.clear(); LOOT.clear(); BREACHES.clear(); PARTS.clear(); TRACERS.clear(); BLASTS.clear();
  Unit cam; cam.alive=false; cam.team=0; cam.def=-1; cam.dx=ax; cam.dy=ay; cam.x=(int)ax; cam.y=(int)ay; U.push_back(cam); // camera anchor for the 3D preview
  for(auto& u:lv.units){ int def=GD_FindEnemy(u.enemy); if(def<0) continue; SpawnUnit(def,u.x,u.y,u.team,lv.depth); U.back().aware=false; U.back().boss=u.boss; if(def==E_SURVIVOR){ U.back().seed=Hash(u.x,u.y)&0xffffff; U.back().look=SurvivorLook(U.back().seed); } }
  MS.env=lv.env; MS.lights=lv.lights; pc.st[ST_SIGHT]=30;
  MOD_SetDecor(lv.decor); synced=true;
}
void LevelEditorInit(){ string f=ProjPath("levels/demo.vlvl"); if(!FileExists(f.c_str())){ Level d; LV_Demo(d); d.decor.push_back({30,7,"reactor_pillar",0,true}); LV_Save(d,f); } LOpen("demo.vlvl"); }
void LevelShotSetup(int step){ LevelEditorInit(); view3d= step==1; gz=1.f; pan={2*16.f,0}; tool=LT_UNIT; synced=false; if(step==1){ Sync(); U[0].dx=20; U[0].dy=8; R3D_SetCamera({20.5f,0.3f,8.5f},0.6f,0.92f,13.f); } }

// ---------------------------------------------------------------- editing
static bool Walkish(int t){ return t==T_FLOOR||t==T_GRATE||t==T_WATER||t==T_RUBBLE||t==T_DOOR||t==T_DOOR_LOCKED; }
static void ApplyCell(int x,int y,bool erase){
  Level& lv=CURLEVEL; if(!InB(x,y)) return; int i=lv.I(x,y);
  switch(tool){
    case LT_TILE: lv.tile[i]=(uint8_t)(erase?T_SPACE:tileSel); if(erase||lv.tile[i]==T_WALL||lv.tile[i]==T_SPACE){ lv.prop[i]=0; } break;
    case LT_THEME: lv.theme[i]=(uint8_t)(erase?RT_HALL:themeSel); break;
    case LT_PROP: lv.prop[i]=(uint8_t)(erase?0:propSel); if(!erase&&!Walkish(lv.tile[i])) lv.tile[i]=T_FLOOR; break;
    case LT_UNIT: { int u=lv.UnitAt(x,y); if(u>=0) lv.units.erase(lv.units.begin()+u);
      if(!erase&&unitSel<(int)ENEMIES.size()){ LvUnit nu; nu.x=x; nu.y=y; nu.enemy=ENEMIES[unitSel].name; nu.team=unitTeam; nu.boss=unitBoss; lv.units.push_back(nu); if(!Walkish(lv.tile[i])) lv.tile[i]=T_FLOOR; } break; }
    case LT_DECOR: { int d=lv.DecorAt(x,y); if(d>=0) lv.decor.erase(lv.decor.begin()+d);
      auto models=ListFiles(ProjPath("models"),".vmdl");
      if(!erase&&decorSel<(int)models.size()){ LvDecor nd; nd.x=x; nd.y=y; nd.model=models[decorSel].substr(0,models[decorSel].size()-5); nd.yaw=decorYaw; nd.solid=decorSolid; lv.decor.push_back(nd); if(!Walkish(lv.tile[i])) lv.tile[i]=T_FLOOR; } break; }
    case LT_START: if(erase){ if(lv.sx==x&&lv.sy==y) lv.sx=lv.sy=-1; } else { lv.sx=x; lv.sy=y; if(!Walkish(lv.tile[i])) lv.tile[i]=T_FLOOR; } break;
    case LT_EXTRACT: if(erase){ if(lv.ex==x&&lv.ey==y) lv.ex=lv.ey=-1; } else { lv.ex=x; lv.ey=y; if(!Walkish(lv.tile[i])) lv.tile[i]=T_FLOOR; } break;
  }
  synced=false; ldirty=true;
}
static void ApplyRect(int x0,int y0,int x1,int y1,bool erase){
  if(x0>x1) std::swap(x0,x1); if(y0>y1) std::swap(y0,y1); x0=std::max(0,x0); y0=std::max(0,y0); x1=std::min(MW-1,x1); y1=std::min(MH-1,y1);
  Level& lv=CURLEVEL;
  if(shape==2&&tool==LT_TILE&&!erase){ // room: walls on the border (keeps existing doors/floors of neighbours), floor + theme inside
    for(int y=y0;y<=y1;y++) for(int x=x0;x<=x1;x++){ int i=lv.I(x,y); bool edge=x==x0||y==y0||x==x1||y==y1;
      if(edge){ int t=lv.tile[i]; if(t==T_SPACE||t==T_WALL||t==T_WINDOW) lv.tile[i]=T_WALL; }
      else { lv.tile[i]=T_FLOOR; lv.theme[i]=(uint8_t)themeSel; } }
  } else for(int y=y0;y<=y1;y++) for(int x=x0;x<=x1;x++) ApplyCell(x,y,erase);
  synced=false; ldirty=true;
}

// ---------------------------------------------------------------- views
static bool MouseCell(int& cx,int& cy){
  if(!CheckCollisionPointRec(MV,GV)||UIBLOCK) return false;
  if(view3d){ Vector2 gm{(MV.x-GV.x)*VIEW_W/GV.width,(MV.y-GV.y)*VIEW_H/GV.height}; return R3D_Pick(gm,cx,cy); }
  float cs=16*gz; cx=(int)floorf((MV.x-GV.x+pan.x)/cs); cy=(int)floorf((MV.y-GV.y+pan.y)/cs); return InB(cx,cy);
}
static void Draw2D(){
  DrawRectangleRec(GV,{4,5,8,255});
  BeginScissorMode((int)(GV.x*ui::S),(int)(GV.y*ui::S),(int)(GV.width*ui::S),(int)(GV.height*ui::S));
  Camera2D c{}; c.zoom=ui::S*gz; c.offset={GV.x*ui::S,GV.y*ui::S}; c.target={pan.x/gz,pan.y/gz};
  EndMode2D(); BeginMode2D(c);
  // grid backdrop
  for(int y=0;y<MH;y++) for(int x=0;x<MW;x++) if(At(x,y).t==T_SPACE) DrawRectangleLinesEx({x*16.f,y*16.f,16,16},0.5f,{20,22,28,255});
  Color sh{235,235,235,255};
  for(int y=0;y<MH;y++) for(int x=0;x<MW;x++){ const Cell& cc=At(x,y); if(cc.t==T_SPACE) continue; PXA_Tile(x,y,x*16.f,y*16.f,sh); if(cc.t!=T_WATER) PXA_Deco(x,y,x*16.f,y*16.f,sh); }
  if(tool==LT_THEME) for(int y=0;y<MH;y++) for(int x=0;x<MW;x++){ int th=CURLEVEL.theme[CURLEVEL.I(x,y)]; if(At(x,y).t==T_SPACE) continue; Color tc=ColorFromHSV(th*36.f,0.7f,0.9f); tc.a=th?70:0; DrawRectangle(x*16,y*16,16,16,tc); }
  for(int y=0;y<MH;y++) for(int x=0;x<MW;x++){ const Cell& cc=At(x,y); int d=CURLEVEL.DecorAt(x,y); if(cc.p&&!(d>=0&&CURLEVEL.decor[d].solid)) PXA_Prop(x,y,x*16.f,y*16.f,sh); }
  for(int y=0;y<MH;y++) for(int x=0;x<MW;x++) PXA_WallTop(x,y,x*16.f,y*16.f,sh);
  for(auto& d:CURLEVEL.decor){ float px=d.x*16.f+8, py=d.y*16.f+8; DrawPoly({px,py},4,6,45,{90,220,255,220}); DrawPolyLines({px,py},4,6,45,WHITE); Tx(d.model.substr(0,6),px-7,py+5,{150,230,255,255},5); }
  for(auto& u:CURLEVEL.units){ int def=GD_FindEnemy(u.enemy); float px=u.x*16.f, py=u.y*16.f;
    Color rc= u.team==1?Color{230,60,50,255}:u.team==2?Color{90,200,255,255}:Color{230,190,70,255};
    DrawCircleLines((int)px+8,(int)py+9,7,rc);
    if(def>=0&&def<GD_BASE_ENEMIES) DrawSpr(ENEMIES[def].sprite,px,py); else { DrawCircle((int)px+8,(int)py+8,5,rc); Tx(u.enemy.substr(0,2),px+3,py+4,BLACK,5); }
    if(u.boss) Tx("B",px+11,py-1,P::gold,5); }
  if(CURLEVEL.sx>=0){ float px=CURLEVEL.sx*16.f, py=CURLEVEL.sy*16.f; DrawRectangleLinesEx({px+1,py+1,14,14},1,P::good); Tx("@",px+5,py+3,P::good); }
  if(CURLEVEL.ex>=0){ float px=CURLEVEL.ex*16.f, py=CURLEVEL.ey*16.f; DrawRectangleLinesEx({px+1,py+1,14,14},1,{90,255,140,255}); Tx("EX",px+3,py+4,{90,255,140,255},5); }
  // hover + rect preview
  int hx,hy; if(MouseCell(hx,hy)){
    if(stroke&&rx0>=0&&shape>0){ int a=std::min(rx0,hx), b=std::min(ry0,hy), w=abs(hx-rx0)+1, h=abs(hy-ry0)+1; DrawRectangleLinesEx({a*16.f,b*16.f,w*16.f,h*16.f},1,P::acc); DrawRectangle(a*16,b*16,w*16,h*16,ColorAlpha(P::acc,0.15f)); }
    DrawRectangleLinesEx({hx*16.f,hy*16.f,16,16},1,WHITE); }
  EndMode2D(); Camera2D c2{}; c2.zoom=(float)ui::S; BeginMode2D(c2);
  EndScissorMode();
}
static void View3DInput(){
  if(!CheckCollisionPointRec(MV,GV)) return;
  if(WHEEL!=0){ R3D_Input(WHEEL); WHEEL=0; }
  if(!ui::Typing()){ if(IsKeyPressed(KEY_Q)) R3D_Turn(-1); if(IsKeyPressed(KEY_E)) R3D_Turn(1); }
}
static void Pan2D(){
  bool over=CheckCollisionPointRec(MV,GV);
  if(over&&WHEEL!=0&&!view3d){ float old=gz; gz= WHEEL>0? std::min(2.f,gz*1.25f) : std::max(0.5f,gz/1.25f);
    Vector2 m{MV.x-GV.x,MV.y-GV.y}; pan.x=(pan.x+m.x)*gz/old-m.x; pan.y=(pan.y+m.y)*gz/old-m.y; WHEEL=0; }
  if((IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)||(IsKeyDown(KEY_SPACE)&&ui::mouseDown))&&over){ Vector2 d=GetMouseDelta();
    if(view3d){ if(!U.empty()){ U[0].dx-=d.x*0.03f/ui::S; U[0].dy-=d.y*0.03f/ui::S; } } else { pan.x-=d.x/ui::S; pan.y-=d.y/ui::S; } }
  if(!ui::Typing()&&!IsKeyDown(KEY_LEFT_CONTROL)&&!IsKeyDown(KEY_LEFT_SUPER)){ float s=view3d?0.25f:6; int kx=IsKeyDown(KEY_D)-IsKeyDown(KEY_A), ky=IsKeyDown(KEY_S)-IsKeyDown(KEY_W);
    if(view3d&&!U.empty()){ U[0].dx+=kx*s; U[0].dy+=ky*s; } else { pan.x+=kx*s; pan.y+=ky*s; } }
  if(view3d&&!U.empty()){ U[0].dx=std::max(0.f,std::min((float)MW-1,U[0].dx)); U[0].dy=std::max(0.f,std::min((float)MH-1,U[0].dy)); U[0].x=(int)U[0].dx; U[0].y=(int)U[0].dy; }
}
static void EditInput(){
  if(IsKeyDown(KEY_SPACE)) return;
  int cx,cy; bool in=MouseCell(cx,cy);
  bool l=IsMouseButtonPressed(MOUSE_BUTTON_LEFT), r=IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
  bool rectish= shape>0&&(tool==LT_TILE||tool==LT_THEME||tool==LT_PROP);
  if(in&&(l||r)&&!stroke){ LMark(); stroke=true; rx0=cx; ry0=cy; if(l) EatClick();
    if(!rectish) ApplyCell(cx,cy,r); }
  bool down=IsMouseButtonDown(MOUSE_BUTTON_LEFT)||IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
  bool erasing=IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
  if(stroke&&down&&in&&!rectish&&(tool==LT_TILE||tool==LT_THEME||tool==LT_PROP)) ApplyCell(cx,cy,erasing);
  if(stroke&&!down){ if(rectish&&rx0>=0){ int hx=cx,hy=cy; if(!in){ hx=rx0; hy=ry0; } ApplyRect(rx0,ry0,hx,hy,IsMouseButtonReleased(MOUSE_BUTTON_RIGHT)); } stroke=false; rx0=-1; }
}

// ---------------------------------------------------------------- panels
static void LeftPanel(Rectangle a){
  PanelR(a); float x=a.x+5, y=a.y+5, w=a.width-10, bw=(w-3)/2; Level& lv=CURLEVEL;
  Tx("LEVEL",x,y,P::acc); Tx(ldirty?"* unsaved":"",x+40,y,P::gold); y+=13;
  ui::Text({x,y,w,13},CURLEVEL_PATH,"file name"); y+=16;
  if(Btn({x,y,bw,13},"New")){ LMark(); lv.Clear(); lv.name="untitled"; CURLEVEL_PATH="untitled.vlvl"; }
  if(Btn({x+bw+3,y,bw,13},"Save  ^S")) LSave(); y+=15;
  if(Btn({x,y,bw,13},showFiles?"Open  v":"Open  >")) showFiles=!showFiles;
  if(Btn({x+bw+3,y,bw,13},"Demo level")){ LMark(); LV_Demo(lv); lv.decor.push_back({30,7,"reactor_pillar",0,true}); } y+=16;
  if(showFiles){ auto fs=ListFiles(ProjPath("levels"),".vlvl"); int sel=-1; for(size_t i=0;i<fs.size();i++) if(fs[i]==CURLEVEL_PATH) sel=(int)i; int c=ui::List({x,y,w,70},fs,sel,fileSc); if(c>=0){ LOpen(fs[c]); showFiles=false; } y+=74; }
  ui::Sep(x,y,w); y+=4; Tx("SETTINGS",x,y,P::dim); y+=12;
  string before=lv.name; if(ui::Text({x,y,w,13},lv.name,"level name")) ldirty=true; y+=16;
  int e=lv.env; if(ui::Cycle({x,y,w,13},"",lv.env,ENV_COUNT,ENV_NAME)){ ldirty=true; synced=false; } (void)e; y+=15;
  if(ui::Cycle({x,y,w,13},"Goal",lv.objective,3,OBJ_NAME)) ldirty=true; y+=15;
  if(ui::Toggle({x,y,bw,13},"Lights on",lv.lights)){ ldirty=true; synced=false; }
  if(ui::Int({x+bw+3,y,bw,13},"Depth",lv.depth,1,9)) ldirty=true; y+=17;
  string v=LV_Validate(lv);
  if(v.empty()) Tx("Ready to play.",x,y,P::good); else y+=TxWrap(v,x,y,(int)w,P::gold,10)-11; y+=13;
  if(Btn({x,y,w,16},"PLAY-TEST  [F5]",true,P::good)) PlayStart(lv); y+=19;
  if(Btn({x,y,w,13},"Play in full game")){
    LSave(); string cmd="./voidhaul --mod \""+PROJ+"\" --level \""+LFull()+"\" &";
    if(!FileExists("voidhaul")) ui::Status("Build the game first (make) - ./voidhaul not found",P::blood); else { int rc=system(cmd.c_str()); ui::Status(rc==0?"Launched: "+cmd:"Could not launch the game",rc==0?P::good:P::blood); } }
  y+=17; ui::Sep(x,y,w); y+=4;
  int nu=0,nh=0; for(auto& u:lv.units){ nu++; nh+=u.team==1; } int np=0; for(auto p:lv.prop) np+=p!=0;
  Tx(std::to_string(nh)+" hostiles, "+std::to_string(nu-nh)+" others",x,y,P::dim); y+=11; Tx(std::to_string(np)+" props, "+std::to_string(lv.decor.size())+" decorations",x,y,P::dim); y+=14;
  if(Btn({x,y,bw,13},"Undo  ^Z",!LUNDO.empty())) LUndo(); if(Btn({x+bw+3,y,bw,13},"Redo  ^Y",!LREDO.empty())) LRedo(); y+=17;
  TxWrap("LMB paint / place, RMB erase. Middle-drag or Space+drag pan, wheel zoom, WASD scroll. Tab toggles the 3D preview (Q/E rotate). You can paint in 3D too.",x,y,(int)w,P::faint,10);
}
static void RightPanel(Rectangle a){
  PanelR(a); float x=a.x+5, y=a.y+5, w=a.width-10;
  Tx("TOOL",x,y,P::acc); y+=12;
  for(int i=0;i<LT_COUNT;i++){ float bw=(w-4)/3; if(ui::Tab({x+(i%3)*(bw+2),y+(i/3)*15.f,bw,13},LT_NAME[i],tool==i)) tool=i; } y+=48;
  if(tool==LT_TILE||tool==LT_THEME||tool==LT_PROP){ int n= tool==LT_TILE?3:2; if(shape>=n) shape=0; ui::Cycle({x,y,w,13},"Shape",shape,n,SHAPE_NAME); y+=16; }
  vector<string> items; int sel=0;
  switch(tool){
    case LT_TILE: for(int t:TILE_PALETTE){ items.push_back(string(1,TILE_CHAR[t]==' '?'_':TILE_CHAR[t])+"  "+TILE_NAME[t]); } for(size_t i=0;i<items.size();i++) if(TILE_PALETTE[i]==tileSel) sel=(int)i;
      if(shape==2){ Tx("Room: walls + floor, theme:",x,y,P::dim); y+=11; ui::Cycle({x,y,w,13},"",themeSel,RT_COUNT,RT_NAME); y+=16; } break;
    case LT_THEME: for(int t=0;t<RT_COUNT;t++) items.push_back(RT_NAME[t]); sel=themeSel; break;
    case LT_PROP: for(int p=1;p<PR_COUNT;p++){ string s=PROP_KEY[p]; if(FileExists(ProjPath("models/prop_"+s+".vmdl").c_str())) s+="  (model)"; items.push_back(s); } sel=propSel-1; break;
    case LT_UNIT: for(size_t i=0;i<ENEMIES.size();i++){ string s=ENEMIES[i].name; if((int)i>=GD_BASE_ENEMIES) s+="  (custom)"; items.push_back(s); } sel=unitSel;
      ui::Cycle({x,y,w,13},"Team",unitTeam,3,TEAM_NAME); y+=15; ui::Toggle({x,y,w,13},"Boss (for 'Kill the boss')",unitBoss); y+=16; break;
    case LT_DECOR: { auto ms=ListFiles(ProjPath("models"),".vmdl"); for(auto& m:ms) items.push_back(m.substr(0,m.size()-5)); sel=decorSel;
      ui::Num({x,y,w,13},"Yaw",decorYaw,45,-180,180,0); y+=15; ui::Toggle({x,y,w,13},"Solid (blocks movement)",decorSolid); y+=16;
      if(ms.empty()){ TxWrap("No models yet: make one in the Model tab and save it.",x,y,(int)w,P::gold,10); y+=24; } break; }
    case LT_START: TxWrap("Click a floor tile to set where the player starts.",x,y,(int)w,P::dim,10); y+=26; break;
    case LT_EXTRACT: TxWrap("Click a floor tile to set the extraction point. The mission ends there once the goal is done.",x,y,(int)w,P::dim,10); y+=36; break;
  }
  if(!items.empty()){ float lh=a.y+a.height-y-6; int c=ui::List({x,y,w,lh},items,sel,listSc[tool]);
    if(c>=0){ if(tool==LT_TILE) tileSel=TILE_PALETTE[c]; else if(tool==LT_THEME) themeSel=c; else if(tool==LT_PROP) propSel=c+1; else if(tool==LT_UNIT) unitSel=c; else if(tool==LT_DECOR) decorSel=c; } }
}

void LevelTab(Rectangle area){
  Rectangle L{area.x,area.y,150,area.height}, R{area.x+area.width-150,area.y,150,area.height};
  Rectangle mid{L.x+L.width+1,area.y+14,R.x-L.x-L.width-2,area.height-14-12};
  if(view3d){ float asp=(float)VIEW_W/VIEW_H; float w=mid.width, h=w/asp; if(h>mid.height){ h=mid.height; w=h*asp; } GV={mid.x+(mid.width-w)/2,mid.y+(mid.height-h)/2,w,h}; } else GV=mid;
  bool ctrl=IsKeyDown(KEY_LEFT_CONTROL)||IsKeyDown(KEY_RIGHT_CONTROL)||IsKeyDown(KEY_LEFT_SUPER)||IsKeyDown(KEY_RIGHT_SUPER);
  if(!ui::Typing()){
    if(ctrl&&IsKeyPressed(KEY_Z)){ if(IsKeyDown(KEY_LEFT_SHIFT)) LRedo(); else LUndo(); }
    if(ctrl&&IsKeyPressed(KEY_Y)) LRedo(); if(ctrl&&IsKeyPressed(KEY_S)) LSave();
    if(IsKeyPressed(KEY_TAB)){ view3d=!view3d; synced=false; if(view3d&&!U.empty()){ float cx=(pan.x+GV.width/2)/(16*gz), cy=(pan.y+GV.height/2)/(16*gz); U[0].dx=cx; U[0].dy=cy; } }
    for(int i=0;i<LT_COUNT;i++) if(IsKeyPressed(KEY_ONE+i)) tool=i;
  }
  if(LEVEL_RESYNC){ LEVEL_RESYNC=false; synced=false; }
  if(!synced) Sync();
  if(view3d){ static vector<std::pair<int,int>> np; static vector<bool> nok; int hx=-1,hy=-1; int cx,cy; if(MouseCell(cx,cy)){ hx=cx; hy=cy; }
    R3D_Render(3,hx,hy,np,nok,false,0,hx>=0); }
  Camera2D c2{}; c2.zoom=(float)ui::S; BeginMode2D(c2);
  if(view3d){ DrawRectangleRec(mid,{2,2,4,255}); R3D_DrawToScreen(GV); } else Draw2D();
  LeftPanel(L); RightPanel(R);
  float tx=mid.x+2, ty=area.y+1;
  if(ui::Tab({tx,ty,50,12},"2D map",!view3d)){ view3d=false; } if(ui::Tab({tx+52,ty,70,12},"3D preview",view3d)){ view3d=true; if(!U.empty()){ U[0].dx=(pan.x+GV.width/2)/(16*gz); U[0].dy=(pan.y+GV.height/2)/(16*gz); } } tx+=128;
  Tx("Tab switches view",tx,ty+2,P::faint);
  int hx,hy; string info= MouseCell(hx,hy)? "cell "+std::to_string(hx)+","+std::to_string(hy)+"  "+TILE_NAME[CURLEVEL.tile[CURLEVEL.I(hx,hy)]]+"  "+RT_NAME[CURLEVEL.theme[CURLEVEL.I(hx,hy)]] : string("");
  Tx(info,mid.x+3,mid.y+mid.height+2,P::faint);
  Pan2D(); if(view3d) View3DInput(); EditInput();
  EndMode2D();
}
