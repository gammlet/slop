// ================================================================ trailer / intro cutscene
// A ~47 s cinematic built from the real game: live 3D levels, characters, effects, music and sound.
// Played from the menu (any key skips), on first launch, or recorded frame-exact with --record-trailer <dir>.
// Included from main.cpp so it can use the screen helpers there.

struct TWalkS{ int u; float x0,y0,x1,y1,t0,t1; };
static vector<TWalkS> TWALK;
static int TPX=0, TPY=0;                 // player tile of the current stage
static bool T3D=false;                   // current shot renders the 3D world
static Vector3 TCamP{0,5,5}, TCamT{0,0,0}; static float TCamF=40;
static int TAimX=-1, TAimY=-1;
static float TFlash=0, TFade=0; static Color TFlashC=WHITE;
static string TWord; static float TWordT=-1; // montage "slam" caption

static float TEase(float t){ t=std::max(0.f,std::min(1.f,t)); return t*t*(3-2*t); }
static float TLerp(float a,float b,float t){ return a+(b-a)*t; }

static void TOrbit(Vector3 c,float yaw,float pitch,float dist,float fov=40){
  TCamT=c; TCamP={c.x+sinf(yaw)*cosf(pitch)*dist, c.y+sinf(pitch)*dist, c.z+cosf(yaw)*cosf(pitch)*dist}; TCamF=fov; T3D=true; }
static Vector3 TPlayerC(float y=0.6f){ return {U[0].dx+0.5f,y,U[0].dy+0.5f}; }

static void TCaptain(){
  pc=Player(); pc.name="Vesk Halloran"; pc.race=0; pc.cls=0; pc.sub=0; pc.seed=0x7a11e5;
  for(auto& k:CLASSES[pc.cls].kit){ int id=FindItem(k.first); if(id<0) continue; const ItemDef& d=ITEMS[id];
    if(d.kind==IK_WEAPON){ if(pc.eq[EQ_W1].id<0) pc.eq[EQ_W1]=MakeInst(id); else pc.eq[EQ_W2]=MakeInst(id); }
    else if(d.kind==IK_ARMOR) pc.eq[EQ_ARMOR]=MakeInst(id); else if(d.kind==IK_HELM) pc.eq[EQ_HELM]=MakeInst(id); }
  int arm=FindItem("Piston Arm Mk III"); if(arm>=0) pc.eq[EQ_CARM]=MakeInst(arm);
  int eye=FindItem("Thermal Optic Mk III"); if(eye>=0) pc.eq[EQ_COPTIC]=MakeInst(eye);
  Recalc(); pc.hp=pc.maxhp;
}

// generate a level, keep only the player, park them in the most open spot and reveal everything
static void TStage(uint32_t seed,int fac,int env,bool lights=true){
  GenMission(seed,N_DERELICT,3,fac,false); MS.env=env; MS.lights=lights;
  TRACERS.clear(); BLASTS.clear(); PARTS.clear(); POPS.clear(); TWALK.clear(); BREACHES.clear(); LOGS.clear();
  U.resize(1); U[0].alive=true; U[0].maxhp=U[0].hp=99999; U[0].flash=0;
  int best=-1,bx=U[0].x,by=U[0].y;
  for(int y=4;y<MH-4;y++) for(int x=4;x<MW-4;x++){ if(!Walkable(x,y,nullptr,false)) continue; int sc=0;
    for(int j=-3;j<=3;j++) for(int i=-3;i<=3;i++) if(Walkable(x+i,y+j,nullptr,false)) sc+= (i==0||j==0)?2:1;
    if(sc>best){ best=sc; bx=x; by=y; } }
  U[0].x=bx; U[0].y=by; U[0].dx=(float)bx; U[0].dy=(float)by; TPX=bx; TPY=by;
  for(int i=0;i<MW*MH;i++){ M[i].seen=true; M[i].vis=true; }
  for(int y=by-5;y<=by+5;y++) for(int x=bx-5;x<=bx+5;x++) if(InB(x,y)){ Cell& c=At(x,y); c.fire=0; c.gas=0; c.smoke=0; c.elec=0; }
  TAimX=TAimY=-1;
}
static bool TFree(int x,int y){ return InB(x,y)&&Walkable(x,y,nullptr,false)&&UnitAt(x,y)<0&&!(x==U[0].x&&y==U[0].y); }
static int TSpawn(int def,int ox,int oy,int team=1,int look=-1){
  int tx=TPX+ox, ty=TPY+oy, bx=-1, by=-1, bd=1<<30;
  for(int j=-4;j<=4;j++) for(int i=-4;i<=4;i++){ int x=tx+i, y=ty+j; if(!TFree(x,y)) continue; int d=i*i+j*j; if(d<bd){ bd=d; bx=x; by=y; } }
  if(bx<0) return -1;
  SpawnUnit(def,bx,by,team,3); int k=(int)U.size()-1; U[k].aware=team==1; U[k].look=look; U[k].hp=U[k].maxhp; return k; }
static void TWalkTo(int u,int tx,int ty,float t0,float t1){ if(u<0) return; TWALK.push_back({u,U[u].dx,U[u].dy,(float)tx,(float)ty,t0,t1}); }
static void TUpdateWalks(float lt){
  for(auto& w:TWALK){ if(w.u<0||w.u>=(int)U.size()) continue; Unit& u=U[w.u]; if(lt<w.t0) continue;
    float k=std::min(1.f,(lt-w.t0)/std::max(0.01f,w.t1-w.t0));
    u.x=(int)w.x1; u.y=(int)w.y1; u.dx=TLerp(w.x0,w.x1,k); u.dy=TLerp(w.y0,w.y1,k); if(k>=1){ u.dx=w.x1; u.dy=w.y1; } } }
static bool TMech(int i){ int d=U[i].def; return d==E_DRONE||d==E_TURRET||d==E_WARDEN||d==E_PRIME||d==E_AUTOTURRET; }
// one shot from unit a at a tile; hits the unit there (flash + blood/sparks)
static void TShoot(int a,int tx,int ty,int sfx,Color c,int n=1,bool hit=true,float vol=0.85f){
  if(a<0||a>=(int)U.size()||!U[a].alive) return; Unit& u=U[a];
  float ex=tx+0.5f, ey=ty+0.5f; if(!hit){ ex+=frng.range(-45,45)/100.f; ey+=frng.range(-45,45)/100.f; }
  TRACERS.push_back({(u.dx+0.5f)*16,(u.dy+0.5f)*16,ex*16,ey*16,0.16f,c});
  SFX_Play(sfx,vol,0,0.97f+frng.range(0,6)/100.f,n);
  int ti=UnitAt(tx,ty);
  if(hit&&ti>=0){ U[ti].flash=0.35f; bool m=TMech(ti); Burst(ex*16,ey*16,12,m?Color{255,210,120,255}:Color{170,30,40,255},80,0.5f); SFX_Play(m?SFX_HIT_METAL:SFX_HIT_FLESH,0.6f); }
  else Burst(ex*16,ey*16,6,{255,210,140,255},60,0.3f);
  if(a==0){ TAimX=tx; TAimY=ty; } }
static void TKill(int i){ if(i>0&&i<(int)U.size()&&U[i].alive) KillUnit(i,0); }

// ---------------------------------------------------------------- overlay helpers (640x360 UI layer)
static void TBars(float k=1){ int h=(int)(30*k); DrawRectangle(0,0,VW,h,BLACK); DrawRectangle(0,VH-h,VW,h,BLACK); }
static void TCaption(const string& s,float lt,float t0,float t1,float y=VH-62,int size=20,Color col=P::ink){
  if(lt<t0||lt>t1) return; int n=std::min((int)s.size(),(int)((lt-t0)*30)); float a=std::min(1.f,(t1-lt)/0.35f);
  string sub=s.substr(0,n); float x=VW/2.f-TW(s,size)/2.f;
  Tx(sub,x+2,y+2,ColorAlpha(BLACK,0.8f*a),size); Tx(sub,x,y,ColorAlpha(col,a),size);
  if(n<(int)s.size()&&fmodf(lt*8,1)<0.6f) DrawRectangle((int)(x+TW(sub,size)+2),(int)y,size/2,size,ColorAlpha(P::acc,a)); }
static void TSlam(){
  if(TWordT<0||TWord.empty()) return; float k=TWordT; if(k>1.6f) return;
  float a= k<1.25f?1.f:std::max(0.f,1-(k-1.25f)/0.35f); int size= k<0.06f?40:30; float jx= k<0.12f?(float)frng.range(-3,3):0;
  float x=VW/2.f-TW(TWord,size)/2.f+jx, y=VH-80;
  Tx(TWord,x-2,y,ColorAlpha({255,40,60,255},0.55f*a),size); Tx(TWord,x+2,y,ColorAlpha({40,220,255,255},0.55f*a),size);
  Tx(TWord,x,y,ColorAlpha(WHITE,a),size);
  DrawRectangle((int)x,(int)(y+size+3),(int)(TW(TWord,size)*std::min(1.f,k*5)),2,ColorAlpha(P::acc,a)); }
static void TSetWord(const string& w){ TWord=w; TWordT=0; }
static void TGlitchTitle(const string& s,float cx,float y,int size,float lt){
  float x=cx-TW(s,size)/2.f; bool g= lt<0.5f || fmodf(lt,2.7f)<0.09f;
  float o= g? (float)frng.range(2,6) : 1.5f;
  Tx(s,x-o,y,ColorAlpha({255,40,60,255},0.6f),size); Tx(s,x+o,y,ColorAlpha({40,220,255,255},0.6f),size); Tx(s,x,y,WHITE,size);
  if(g) for(int i=0;i<4;i++){ int sy=(int)y+frng.range(0,size); DrawRectangle((int)x+frng.range(-20,20),sy,TW(s,size),frng.range(1,3),ColorAlpha(WHITE,0.35f)); } }
static void TShipFlyby(float lt,float x0,float spd,float y,float w){
  ClearBackground({2,3,6,255});
  for(int i=0;i<5;i++){ float px=fmodf(80+i*190-lt*(3+i),VW+200.f)-100; DrawCircleGradient((int)px,(int)(60+i*61%240),90+i*20,ColorAlpha(i%2?Color{70,30,90,255}:Color{20,50,90,255},0.18f),BLANK); }
  Stars(14);
  HullArt(x0+lt*spd,y,w,w*0.4f,false); }

// ---------------------------------------------------------------- shots
// each shot: [t0,t1) in trailer seconds; fn(lt, prev lt, first frame) sets up the world, camera, events and draws its overlay
struct TShotDef{ float t0,t1; void(*fn)(float,float,bool); };
static float tlt, tprev; static bool At_(float s){ return tprev<s&&tlt>=s; }
static const float BEAT=60.f/128.f, CUT=4*BEAT, MT0=17.0f;

static void ShotOpen(float lt,float pv,bool first){
  T3D=false; if(first) MUS_Set(MU_MENU);
  TShipFlyby(lt,-240,34,130,300);
  DrawRectangle(0,0,VW,VH,ColorAlpha(BLACK,std::max(0.f,1-lt/2.2f)));
  TBars();
  TCaption("3141.  THE LATTICE WENT DARK.",lt,0.9f,3.6f);
  TCaption("A THOUSAND WORLDS WENT QUIET WITH IT.",lt,3.9f,7.2f);
}
static void ShotCrew(float lt,float pv,bool first){
  T3D=false; if(At_(2.3f)) MUS_Set(MU_EXPLORE);
  ClearBackground({4,5,9,255}); Stars(6);
  const int npcs[3]={0,1,2};
  for(int i=0;i<3;i++){ float k=TEase((lt-0.15f*i)/0.45f); if(k<=0) continue; float x=VW/2.f-234+i*162, y=58+(1-k)*30;
    DrawRectangle((int)x-3,(int)y-3,150,150,ColorAlpha(NPC_COL[npcs[i]],0.5f*k));
    DrawPortrait(npcs[i],0,x,y,3,((int)(lt*1.4f))%3==i,T+i*3);
    if(k<1) DrawRectangle((int)x,(int)y,144,144,ColorAlpha(BLACK,1-k));
    TxC(NPC_NAME[npcs[i]],x+72,y+152,ColorAlpha(NPC_COL[npcs[i]],k)); TxC(NPC_ROLE[npcs[i]],x+72,y+164,ColorAlpha(P::dim,k)); }
  TBars();
  TCaption("YOU HAVE A SHIP. A CREW. A CUTTING TORCH.",lt,0.5f,2.9f);
  DrawRectangle(0,0,VW,VH,ColorAlpha(BLACK,std::max(0.f,(lt-2.6f)/0.4f)));
}
static void ShotBoard(float lt,float pv,bool first){
  if(first){ TStage(91117,F_MURMUR,ENV_HULL,false); int sx=TPX+2; if(TFree(sx,TPY)&&TFree(TPX+1,TPY)){ U[0].dx=(float)sx; U[0].x=sx; TWalkTo(0,TPX,TPY,0.2f,3.0f); } }
  if(fmodf(lt,0.46f)<fmodf(pv,0.46f)&&lt<3.0f) SFX_Play(SFX_STEP,0.5f);
  TUpdateWalks(lt); float k=TEase(lt/3.3f);
  TOrbit(TPlayerC(0.7f),TLerp(-0.9f,-0.35f,k),TLerp(0.32f,0.5f,k),TLerp(5.0f,6.2f,k),38);
}
static void ShotBoardO(float lt){ DrawRectangle(0,0,VW,VH,ColorAlpha(BLACK,std::max(0.f,1-lt/0.7f))); TBars(); TCaption("BOARD THE DEAD.",lt,0.6f,3.1f); }
static int tStalk=-1;
static void ShotStalk(float lt,float pv,bool first){
  if(first){ TStage(52203,F_MURMUR,ENV_CRYO,false); tStalk=TSpawn(E_STALKER,0,-6); if(tStalk>=0){ int ex=U[tStalk].x, ey=TPY-2; if(!TFree(ex,ey)) ex=U[tStalk].x, ey=U[tStalk].y+2; TWalkTo(tStalk,ex,ey,0.9f,2.7f); } }
  TUpdateWalks(lt);
  if(At_(1.0f)) SFX_Play(SFX_ALERT,0.9f);
  if(At_(2.6f)){ SFX_Play(SFX_CLAW,1.f,0,0.6f); SHAKE=4; }
  float k=TEase(lt/3.2f); Vector3 c=TPlayerC(0.7f); if(tStalk>=0){ c.x=TLerp(c.x,U[tStalk].dx+0.5f,0.45f); c.z=TLerp(c.z,U[tStalk].dy+0.5f,0.45f); }
  TOrbit(c,TLerp(0.25f,0.05f,k),TLerp(0.42f,0.3f,k),TLerp(7.5f,5.0f,k),40);
  TAimX= tStalk>=0?U[tStalk].x:-1; TAimY= tStalk>=0?U[tStalk].y:-1;
}
static void ShotStalkO(float lt){ TBars(); TCaption("SOMETHING BOARDED FIRST.",lt,0.4f,2.9f,VH-62,20,{230,90,80,255}); }

// combat montage: one cut every 4 beats of "Hull Breach" (128 bpm)
static int tE[6];
static void M1(float lt,float pv,bool first){
  if(first){ MUS_Set(MU_COMBAT); TStage(30011,F_MURMUR,ENV_HULL); tE[0]=TSpawn(E_HUSK,-1,-4); tE[1]=TSpawn(E_HUSK,1,-4); tE[2]=TSpawn(E_WRETCH,0,-5);
    TFlash=1; TFlashC=WHITE; SHAKE=6; SFX_Play(SFX_EXPLODE,0.8f,0,0.7f); TSetWord("TURN-BASED"); }
  const float ts[5]={0.15f,0.4f,0.65f,1.05f,1.3f}; const int tg[5]={0,0,1,2,2};
  for(int i=0;i<5;i++) if(At_(ts[i])&&tE[tg[i]]>=0&&U[tE[tg[i]]].alive) TShoot(0,U[tE[tg[i]]].x,U[tE[tg[i]]].y,SFX_RIFLE,{255,220,120,255},3);
  if(At_(0.7f)) TKill(tE[0]); if(At_(1.0f)) TKill(tE[1]); if(At_(1.4f)) TKill(tE[2]);
  float k=lt/CUT; TOrbit(TPlayerC(),TLerp(0.95f,0.55f,k),0.55f,6.6f,40);
}
static void M2(float lt,float pv,bool first){
  if(first){ TStage(30027,F_REAVER,ENV_FOUNDRY); tE[0]=TSpawn(E_THUG,1,-4); tE[1]=TSpawn(E_THUG,2,-5); tE[2]=TSpawn(E_GUNNER,0,-5); TSetWord("TACTICAL"); }
  if(At_(0.1f)){ SFX_Play(SFX_THROW,0.9f); if(tE[0]>=0) TAimX=U[tE[0]].x, TAimY=U[tE[0]].y; }
  if(At_(0.25f)&&tE[2]>=0) TShoot(tE[2],TPX,TPY+1,SFX_RIFLE,{255,120,80,255},2,false);
  if(At_(0.62f)&&tE[0]>=0){ Explode(U[tE[0]].x,U[tE[0]].y-1,2,80,DT_BLAST,true,0); SHAKE=9; }
  float k=lt/CUT; Vector3 c=TPlayerC(); c.z-=2.2f; c.x+=0.6f; TOrbit(c,TLerp(-0.65f,-0.4f,k),TLerp(0.4f,0.48f,k),7.4f,40);
}
static void M3(float lt,float pv,bool first){
  if(first){ TStage(30039,F_MURMUR,ENV_BIO); tE[0]=TSpawn(E_SPITTER,0,-4); tE[1]=TSpawn(E_BLOATER,-1,-5); tE[2]=TSpawn(E_HUSK,1,-5);
    if(tE[0]>=0) AddGas(U[tE[0]].x,U[tE[0]].y,2,9); TSetWord("IMPROVISE"); }
  if(At_(0.3f)&&tE[0]>=0) TShoot(tE[0],TPX,TPY,SFX_SPIT,{150,230,80,255},1,false);
  if(At_(0.75f)&&tE[0]>=0){ TShoot(0,U[tE[0]].x,U[tE[0]].y,SFX_PISTOL,{255,200,90,255}); IgniteGas(U[tE[0]].x,U[tE[0]].y); SHAKE=7; }
  if(At_(1.2f)){ TKill(tE[1]); TKill(tE[2]); }
  float k=lt/CUT; Vector3 c=TPlayerC(); c.z-=2.f; TOrbit(c,TLerp(2.5f,2.15f,k),0.58f,7.2f,40);
}
static void M4(float lt,float pv,bool first){
  if(first){ TStage(30041,F_MACHINE,ENV_REACTOR); tE[0]=TSpawn(E_DRONE,-2,-3); tE[1]=TSpawn(E_DRONE,2,-4); tE[2]=TSpawn(E_TURRET,0,-5); TSetWord("6 ENVIRONMENTS"); }
  if(At_(0.15f)) TShoot(tE[0],TPX,TPY,SFX_ENERGY,{110,200,255,255},1,true,0.7f);
  if(At_(0.4f)) TShoot(tE[2],TPX,TPY,SFX_ENERGY,{110,200,255,255},2,true,0.7f);
  if(At_(0.75f)&&tE[0]>=0) TShoot(0,U[tE[0]].x,U[tE[0]].y,SFX_SHOTGUN,{255,210,120,255});
  if(At_(0.85f)) TKill(tE[0]);
  if(At_(1.25f)&&tE[1]>=0) TShoot(0,U[tE[1]].x,U[tE[1]].y,SFX_SHOTGUN,{255,210,120,255});
  if(At_(1.35f)) TKill(tE[1]);
  float k=lt/CUT; TOrbit(TPlayerC(),TLerp(1.3f,0.7f,k),0.5f,TLerp(5.2f,6.0f,k),40);
}
static void M5(float lt,float pv,bool first){
  if(first){ TStage(30053,F_REAVER,ENV_SCRAP);
    for(int j=-4;j<=-2;j++) for(int i=-1;i<=1;i++){ int x=TPX+i, y=TPY+j; if(InB(x,y)&&At(x,y).t==T_FLOOR&&!At(x,y).p){ At(x,y).t=T_WATER; At(x,y).deco=0; } }
    tE[0]=TSpawn(E_GUNNER,0,-3); tE[1]=TSpawn(E_THUG,-1,-4); tE[2]=TSpawn(E_SCATTER,1,-3); TSetWord("13 CYBERNETICS"); }
  if(At_(0.5f)){ SFX_Play(SFX_PULSE,0.9f); SFX_Play(SFX_SHOCK,1.f); ShockWater(TPX,TPY-3,40,0); SHAKE=6;
    for(int s=0;s<6;s++){ float ax=TPX+0.5f, ay=TPY+0.5f, bx=TPX+0.5f+frng.range(-150,150)/100.f, by=TPY-3+0.5f+frng.range(-100,100)/100.f;
      float mx=(ax+bx)/2+frng.range(-60,60)/100.f, my=(ay+by)/2+frng.range(-60,60)/100.f;
      TRACERS.push_back({ax*16,ay*16,mx*16,my*16,0.35f,{140,220,255,255}}); TRACERS.push_back({mx*16,my*16,bx*16,by*16,0.35f,{200,240,255,255}}); } }
  if(At_(0.9f)) for(int i=0;i<3;i++) TKill(tE[i]);
  float k=lt/CUT; Vector3 c=TPlayerC(); c.z-=1.6f; TOrbit(c,TLerp(-0.2f,0.25f,k),0.62f,6.4f,40);
}
static void M6(float lt,float pv,bool first){
  if(first){ TStage(30011,F_REAVER,ENV_CRYO); tE[0]=TSpawn(E_CHIEF,0,-4); TSetWord("PERMADEATH");
    if(tE[0]>=0){ int ex=U[tE[0]].x, ey=U[tE[0]].y; int dy=ey+1; TWalkTo(0,ex,dy,0.3f,0.55f); if(TFree(ex,ey-2)) TWalkTo(tE[0],ex,ey-2,0.78f,0.98f); } }
  TUpdateWalks(lt);
  if(At_(0.3f)) SFX_Play(SFX_DASH,1.f);
  if(At_(0.72f)&&tE[0]>=0){ SFX_Play(SFX_PUNCH,1.f); U[tE[0]].flash=0.4f; SHAKE=10; Burst((U[tE[0]].dx+0.5f)*16,(U[tE[0]].dy+0.5f)*16,18,{255,220,160,255},120,0.4f); }
  if(At_(1.3f)&&tE[0]>=0){ TShoot(0,U[tE[0]].x,U[tE[0]].y,SFX_HEAVY,{255,170,90,255}); TKill(tE[0]); }
  if(tE[0]>=0){ TAimX=U[tE[0]].x; TAimY=U[tE[0]].y; }
  Vector3 c=TPlayerC(); if(tE[0]>=0){ c.x=TLerp(c.x,U[tE[0]].dx+0.5f,0.3f); c.z=TLerp(c.z,U[tE[0]].dy+0.5f,0.3f); }
  float k=lt/CUT; TOrbit(c,TLerp(-0.55f,-0.3f,k),TLerp(0.82f,0.74f,k),TLerp(6.8f,5.8f,k),40);
}
static void M7(float lt,float pv,bool first){
  if(first){ TStage(30073,F_MURMUR,ENV_HULL); TSetWord("1100+ ITEMS");
    const int ox[5]={-2,1,2,-1,0}, oy[5]={-2,-3,-1,-4,-5}, tr[5]={2,3,4,2,3};
    for(int i=0;i<5;i++){ int x=TPX+ox[i], y=TPY+oy[i]; if(!TFree(x,y)) continue; auto& v=TIERS[tr[i]]; if(v.empty()) continue; AddLoot(x,y,MakeInst(v[(i*131)%v.size()])); }
    if(TFree(TPX,TPY-2)) TWalkTo(0,TPX,TPY-2,0.3f,1.1f); }
  TUpdateWalks(lt);
  if(fmodf(lt,0.4f)<fmodf(pv,0.4f)&&lt<1.1f&&lt>0.3f) SFX_Play(SFX_STEP,0.5f);
  if(At_(1.3f)) SFX_Play(SFX_LOOT,1.f);
  float k=lt/CUT; Vector3 c=TPlayerC(); c.z-=1.f; TOrbit(c,TLerp(-0.3f,1.1f,k),0.6f,6.5f,40);
}
static void M8(float lt,float pv,bool first){
  if(first){ TStage(30089,F_MURMUR,ENV_HULL); TSetWord("6 RACES / 5 CLASSES");
    const int lk[5]={LK_KHARN,LK_SKRIT,LK_VEL,LK_CHASSIS,LK_GORVAK};
    for(int i=0;i<5;i++){ int k2=TSpawn(E_SURVIVOR,i+1,0,0,lk[i]); if(k2>=0){ U[k2].aware=false; } } }
  float k=TEase(lt/CUT); Vector3 c{TPX+0.5f+TLerp(0.f,4.5f,k),0.75f,TPY+0.5f}; TOrbit(c,TLerp(-0.15f,0.15f,k),0.28f,4.6f,40);
  TAimX=TPX; TAimY=TPY+3;
}
static void M9(float lt,float pv,bool first){
  if(first){ TStage(30097,F_MURMUR,ENV_BIO); for(int i=0;i<6;i++) tE[i]=TSpawn(i%3?E_HUSK:E_WRETCH,(i%3)-1,-3-i/3*2); TSetWord("SURVIVE");
    for(int i=0;i<6;i++) if(tE[i]>=0) TWalkTo(tE[i],U[tE[i]].x,U[tE[i]].y+1,0.f,1.4f); }
  TUpdateWalks(lt);
  for(int s=0;s<12;s++){ float ts=0.1f+s*0.13f; if(At_(ts)){ int t=tE[s%6]; if(t>=0&&U[t].alive) TShoot(0,U[t].x,U[t].y,SFX_RIFLE,{255,220,120,255},1,s%3!=1); } }
  for(int i=0;i<6;i++) if(At_(0.5f+i*0.22f)) TKill(tE[(i*5)%6]);
  float k=TEase(lt/CUT); TOrbit(TPlayerC(),0.3f,TLerp(0.6f,0.95f,k),TLerp(6.5f,10.5f,k),40);
}
static int tBoss=-1;
static void ShotBoss(float lt,float pv,bool first){
  if(first){ MUS_Set(MU_BOSS); TStage(40013,F_MURMUR,ENV_REACTOR); tBoss=TSpawn(E_BROOD,0,-4); if(tBoss>=0){ U[tBoss].boss=true; U[tBoss].hp=U[tBoss].maxhp=99999; }
    tE[0]=TSpawn(E_HUSK,-2,-3); tE[1]=TSpawn(E_HUSK,2,-3); TFlash=1; TFlashC={255,60,40,255}; }
  if(At_(0.25f)) SFX_Play(SFX_ALERT,1.f);
  if(At_(1.1f)){ SFX_Play(SFX_CLAW,1.f,0,0.45f); SFX_Play(SFX_BREACH,0.8f); SHAKE=10; }
  if(At_(2.6f)){ SFX_Play(SFX_CLAW,0.9f,0,0.5f); SHAKE=6; }
  for(int s=0;s<14;s++) if(At_(3.9f+s*0.11f)&&tBoss>=0) TShoot(0,U[tBoss].x,U[tBoss].y,SFX_RIFLE,{255,220,120,255},1,s%4!=3);
  if(At_(4.2f)) TKill(tE[0]); if(At_(4.6f)) TKill(tE[1]);
  if(tBoss>=0){ TAimX=U[tBoss].x; TAimY=U[tBoss].y; }
  Vector3 b= tBoss>=0? Vector3{U[tBoss].dx+0.5f,0,U[tBoss].dy+0.5f} : TPlayerC();
  float k=TEase(lt/3.4f), k2=TEase((lt-3.6f)/1.8f);
  Vector3 c{TLerp(b.x,(b.x+U[0].dx+0.5f)/2,k2),TLerp(0.25f,1.4f,k)-k2*0.5f,TLerp(b.z,(b.z+U[0].dy+0.5f)/2,k2)};
  TOrbit(c,TLerp(0.15f,-0.1f,k)+k2*0.5f,TLerp(0.12f,0.28f,k)+k2*0.35f,TLerp(4.2f,5.4f,k)+k2*2.f,TLerp(46,38,k));
}
static void ShotBossO(float lt){ TBars(); TCaption("THE MURMUR IS LISTENING.",lt,1.4f,3.7f,VH-62,20,{240,80,70,255}); }
static void ShotTitle(float lt,float pv,bool first){
  T3D=false; if(first){ MUS_Set(MU_MENU); TFlash=1; TFlashC=WHITE; SFX_Play(SFX_EXPLODE,1.f,0,0.6f); SFX_Play(SFX_BREACH,0.6f); }
  ClearBackground({2,3,6,255});
  if(lt>0.3f){ Stars(4); DrawCircleGradient(VW/2,150,260,ColorAlpha({30,50,90,255},0.25f*std::min(1.f,(lt-0.3f)/2)),BLANK); }
  if(lt>0.35f) TGlitchTitle("VOIDHAUL",VW/2.f,118,60,lt-0.35f);
  if(lt>1.3f){ float a=std::min(1.f,(lt-1.3f)/0.6f); TxC("A TACTICAL SALVAGE ROGUELIKE",VW/2.f,192,ColorAlpha(P::acc,a),10); DrawRectangle(VW/2-90,206,(int)(180*a),1,ColorAlpha(P::acc,a*0.6f)); }
  if(lt>2.3f){ float a=std::min(1.f,(lt-2.3f)/0.8f); TxC("BOARD THE DEAD.  TAKE WHAT'S LEFT.  GET OUT ALIVE.",VW/2.f,218,ColorAlpha(P::dim,a),10); }
  TBars();
  DrawRectangle(0,0,VW,VH,ColorAlpha(BLACK,std::max(0.f,(lt-6.6f)/1.1f)));
}

static const TShotDef TSHOTS[]={
  {0.0f,7.5f,ShotOpen},{7.5f,10.5f,ShotCrew},{10.5f,13.8f,ShotBoard},{13.8f,MT0,ShotStalk},
  {MT0+0*CUT,MT0+1*CUT,M1},{MT0+1*CUT,MT0+2*CUT,M2},{MT0+2*CUT,MT0+3*CUT,M3},{MT0+3*CUT,MT0+4*CUT,M4},{MT0+4*CUT,MT0+5*CUT,M5},
  {MT0+5*CUT,MT0+6*CUT,M6},{MT0+6*CUT,MT0+7*CUT,M7},{MT0+7*CUT,MT0+8*CUT,M8},{MT0+8*CUT,MT0+9*CUT,M9},
  {MT0+9*CUT,MT0+9*CUT+5.7f,ShotBoss},{MT0+9*CUT+5.7f,MT0+9*CUT+5.7f+7.8f,ShotTitle},
};
static const int TSHOT_N=sizeof(TSHOTS)/sizeof(TSHOTS[0]);
static const float TRAILER_LEN=MT0+9*CUT+5.7f+7.8f;

// record: hidden window, fixed 30 fps, writes dir/f00000.png... + dir/audio.wav (feed to tools/encode_trailer.swift)
static void RunTrailer(bool record,const string& dir=""){
  trailerOn=true; int savedGs=gs, savedOv=ov; ov=OV_NONE;
  float musVol=MUS_Volume(), sfxVol=SFX_Volume();
  if(record){ MUS_Reset(); MUS_SetVolume(0.8f); SFX_SetVolume(0.62f); { static float dump[2048*2]; MUS_Capture(dump,1024); } MUS_Reset(); }
  Player savedPc=pc; TCaptain();
  RenderTexture2D OUT{}; if(record){ OUT=LoadRenderTexture(VW*2,VH*2); SetTextureFilter(OUT.texture,TEXTURE_FILTER_POINT); }
  vector<float> audio; const int FPS=30, SPF=44100/FPS; vector<float> chunk(SPF*2);
  int shot=-1; float t=0; int frame=0; bool skip=false;
  vector<std::pair<int,int>> noPath; vector<bool> noOk;
  while(t<TRAILER_LEN&&!skip&&!WindowShouldClose()){
    float dt= record? 1.f/FPS : std::min(GetFrameTime(),0.05f);
    if(!record&&t>0.4f&&(GetKeyPressed()!=0||IsMouseButtonPressed(MOUSE_BUTTON_LEFT))) skip=true;
    R3D_FixedDt(record?dt:0);
    float tp=t; t+=dt; T+=dt;
    int s=0; while(s<TSHOT_N-1&&t>=TSHOTS[s].t1) s++;
    bool first= s!=shot; if(first){ shot=s; T3D=false; TWordT=-1; }
    tlt=t-TSHOTS[s].t0; tprev= first? -0.001f : tp-TSHOTS[s].t0;
    UpdateFX(dt); for(auto& u:U) u.flash=std::max(0.f,u.flash-dt); if(TWordT>=0) TWordT+=dt; TFlash=std::max(0.f,TFlash-dt*4);
    if(t>TRAILER_LEN-2.f) MUS_SetVolume((record?0.8f:musVol)*std::max(0.f,(TRAILER_LEN-t)/2.f));
    int W=record?VW*2:GetScreenWidth(), H=record?VH*2:GetScreenHeight(); float sc=std::min((float)W/VW,(float)H/VH); if(sc>=1) sc=floorf(sc);
    float offX=(W-VW*sc)/2, offY=(H-VH*sc)/2;
    // 2D shots draw straight into the UI layer; 3D shots set the camera, then we render the world under the UI layer
    BeginTextureMode(target); ClearBackground(BLANK);
    TSHOTS[s].fn(tlt,tprev,first);
    if(T3D){ ClearBackground(BLANK);
      if(s==2) ShotBoardO(tlt); else if(s==3) ShotStalkO(tlt); else if(s==13) ShotBossO(tlt); else { TBars(); TSlam(); } }
    if(TFlash>0) DrawRectangle(0,0,VW,VH,ColorAlpha(TFlashC,TFlash*0.85f));
    if(!record&&t<3.5f) Tx("any key: skip",VW-80,VH-20,ColorAlpha(P::faint,std::min(1.f,(3.5f-t))));
    EndTextureMode();
    if(T3D){ R3D_Cine(true,TCamP,TCamT,TCamF); R3D_Render(record?2:(int)std::max(1.f,sc),TAimX,TAimY,noPath,noOk,false,0,false); }
    auto compose=[&](){
      if(T3D) R3D_DrawToScreen({offX,offY,VW*sc,VH*sc});
      DrawTexturePro(target.texture,{0,0,(float)VW,-(float)VH},{offX,offY,VW*sc,VH*sc},{0,0},0,WHITE);
      for(int y=(int)offY;y<offY+VH*sc;y+=(int)std::max(2.f,sc)) DrawRectangle((int)offX,y,(int)(VW*sc),1,ColorAlpha(BLACK,0.14f));
      int vg=(int)(50*sc); DrawRectangleGradientV((int)offX,(int)offY,(int)(VW*sc),vg,ColorAlpha(BLACK,0.35f),BLANK); DrawRectangleGradientV((int)offX,(int)(offY+VH*sc-vg),(int)(VW*sc),vg,BLANK,ColorAlpha(BLACK,0.35f)); };
    if(record){ BeginTextureMode(OUT); ClearBackground(BLACK); compose(); EndTextureMode();
      Image im=LoadImageFromTexture(OUT.texture); ImageFlipVertical(&im); ImageFormat(&im,PIXELFORMAT_UNCOMPRESSED_R8G8B8); char nm[64]; snprintf(nm,sizeof nm,"/f%05d.png",frame); ExportImage(im,(dir+nm).c_str()); UnloadImage(im);
      std::fill(chunk.begin(),chunk.end(),0.f); MUS_Capture(chunk.data(),SPF); audio.insert(audio.end(),chunk.begin(),chunk.end());
      BeginDrawing(); ClearBackground(BLACK); EndDrawing();
      if(frame%30==0){ printf("trailer %4.1f / %.1f s\n",t,TRAILER_LEN); fflush(stdout); } }
    else { BeginDrawing(); ClearBackground(BLACK); compose(); EndDrawing(); }
    frame++;
  }
  if(record){ MUS_SaveWav(audio.data(),(int)(audio.size()/2),(dir+"/audio.wav").c_str()); UnloadRenderTexture(OUT); printf("TRAILER OK %d frames\n",frame); }
  R3D_Cine(false,{0,0,0},{0,0,0},40); R3D_FixedDt(0);
  U.clear(); TRACERS.clear(); BLASTS.clear(); PARTS.clear(); POPS.clear(); LOGS.clear(); SHAKE=0;
  pc=savedPc; gs=savedGs; ov=savedOv; MUS_SetVolume(musVol); SFX_SetVolume(sfxVol); MUS_Set(MU_MENU);
  trailerOn=false;
}
