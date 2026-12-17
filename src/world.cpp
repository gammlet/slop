// VOIDHAUL - ship generation, line of sight and environment simulation
#include "core.h"
#include <queue>

Cell M[MW*MH]; std::map<int,vector<Inst>> LOOT; vector<Unit> U; Mission MS; vector<Breach> BREACHES;
struct RoomR{ int x,y,w,h; int cx() const { return x+w/2; } int cy() const { return y+h/2; } };
static vector<RoomR> RR;
static const int DX8[8]={1,-1,0,0,1,1,-1,-1}, DY8[8]={0,0,1,-1,1,-1,1,-1};

int Dist(int x1,int y1,int x2,int y2){ return std::max(abs(x1-x2),abs(y1-y2)); }

static bool Solid(int t){ return t==T_SPACE||t==T_WALL||t==T_DOOR||t==T_DOOR_LOCKED||t==T_WINDOW||t==T_WINDOW_BROKEN||t==T_VENT||t==T_AIRLOCK||t==T_AIRLOCK_OPEN||t==T_SHUTTER; }
static bool Air(int x,int y){ if(!InB(x,y)) return false; int t=At(x,y).t; return t==T_FLOOR||t==T_GRATE||t==T_DOOR_OPEN||t==T_WATER||t==T_EXTRACT||t==T_RUBBLE; }

bool Opaque(int x,int y){
  if(!InB(x,y)) return true; const Cell& c=At(x,y);
  switch(c.t){ case T_WALL: case T_DOOR: case T_DOOR_LOCKED: case T_VENT: case T_AIRLOCK: case T_SHUTTER: return true; default: break; }
  return c.smoke>=2;
}
bool PropBlocks(int p){ return p==PR_CRATE||p==PR_BARREL||p==PR_GAS||p==PR_TERMINAL||p==PR_GENERATOR||p==PR_LOCKER||p==PR_MEDST||p==PR_PIPE||p==PR_TABLE||p==PR_COVER; }

static bool CanOpen(const Unit* u){ if(!u) return true; if(u->def<0) return true; return !(ENEMIES[u->def].flags&(EF_NODOOR|EF_STATIC)); }
static bool CanVent(const Unit* u){ if(!u) return false; if(u->def<0) return pc.perk[P_VENTCRAWL]; return u->def==E_STALKER; }

bool Walkable(int x,int y,const Unit* u,bool allowDoor){
  if(!InB(x,y)) return false; const Cell& c=At(x,y);
  bool ok=false;
  switch(c.t){
    case T_FLOOR: case T_GRATE: case T_DOOR_OPEN: case T_WATER: case T_EXTRACT: case T_RUBBLE: ok=true; break;
    case T_DOOR: ok=allowDoor&&CanOpen(u); break;
    case T_VENT: ok=CanVent(u); break;
    default: ok=false;
  }
  if(!ok) return false;
  return !PropBlocks(c.p);
}
bool CanStep(int x,int y,int nx,int ny,const Unit* u){
  if(!Walkable(nx,ny,u)) return false;
  int dx=nx-x, dy=ny-y;
  if(dx&&dy){
    if(Solid(At(x+dx,y).t)||Solid(At(x,y+dy).t)) return false;
    int a=At(x,y).t, b=At(nx,ny).t;
    if(a==T_DOOR||a==T_DOOR_OPEN||b==T_DOOR||b==T_DOOR_OPEN||a==T_VENT||b==T_VENT) return false;
  }
  return true;
}

vector<std::pair<int,int>> Line(int x1,int y1,int x2,int y2){
  vector<std::pair<int,int>> r; int dx=abs(x2-x1), dy=-abs(y2-y1), sx=x1<x2?1:-1, sy=y1<y2?1:-1, err=dx+dy;
  while(true){ r.push_back({x1,y1}); if(x1==x2&&y1==y2) break; int e2=2*err; if(e2>=dy){ err+=dy; x1+=sx; } if(e2<=dx){ err+=dx; y1+=sy; } }
  return r;
}
bool LOS(int x1,int y1,int x2,int y2){
  auto l=Line(x1,y1,x2,y2);
  for(size_t i=1;i+1<l.size();i++) if(Opaque(l[i].first,l[i].second)) return false;
  return true;
}

void ComputeFOV(){
  for(auto& c:M) c.vis=false;
  if(U.empty()) return;
  Unit& p=U[0]; int R=pc.st[ST_SIGHT]; if(!MS.lights) R=std::max(3,R-3);
  At(p.x,p.y).vis=At(p.x,p.y).seen=true;
  auto ray=[&](int tx,int ty){
    auto l=Line(p.x,p.y,tx,ty);
    for(size_t i=1;i<l.size();i++){
      int x=l[i].first,y=l[i].second; if(!InB(x,y)) break;
      int dx=x-p.x, dy=y-p.y; if(dx*dx+dy*dy>R*R+R) break;
      Cell& c=At(x,y); c.vis=true; c.seen=true;
      if(Opaque(x,y)) break;
    }
  };
  for(int i=-R;i<=R;i++){ ray(p.x+i,p.y-R); ray(p.x+i,p.y+R); ray(p.x-R,p.y+i); ray(p.x+R,p.y+i); }
  // wall fix: walls next to visible open cells
  vector<int> add;
  for(int y=1;y<MH-1;y++) for(int x=1;x<MW-1;x++){
    Cell& c=At(x,y); if(c.vis||!Opaque(x,y)) continue;
    int dx=x-p.x, dy=y-p.y; if(dx*dx+dy*dy>R*R+R) continue;
    for(int k=0;k<4;k++){ int nx=x+DX8[k], ny=y+DY8[k]; if(At(nx,ny).vis&&!Opaque(nx,ny)&&(abs(nx-p.x)+abs(ny-p.y))<(abs(x-p.x)+abs(y-p.y))+1){ add.push_back(Idx(x,y)); break; } }
  }
  for(int i:add){ M[i].vis=true; M[i].seen=true; }
}

int UnitAt(int x,int y){ for(size_t i=0;i<U.size();i++) if(U[i].alive&&U[i].x==x&&U[i].y==y) return (int)i; return -1; }

void DistMap(int gx,int gy,const Unit* u,vector<int>& out,bool ignoreUnits){
  out.assign(MW*MH,1<<28);
  if(!InB(gx,gy)) return;
  typedef std::pair<int,int> PII; std::priority_queue<PII,vector<PII>,std::greater<PII>> q;
  out[Idx(gx,gy)]=0; q.push({0,Idx(gx,gy)});
  vector<char> occ; if(!ignoreUnits){ occ.assign(MW*MH,0); for(auto& o:U) if(o.alive) occ[Idx(o.x,o.y)]=1; }
  while(!q.empty()){
    auto [d,i]=q.top(); q.pop(); if(d>out[i]) continue;
    int x=i%MW, y=i/MW;
    for(int k=0;k<8;k++){
      int nx=x+DX8[k], ny=y+DY8[k]; if(!InB(nx,ny)) continue;
      if(!CanStep(x,y,nx,ny,u)) continue;
      int c=1; if(At(nx,ny).t==T_DOOR) c=2; if(!ignoreUnits&&occ[Idx(nx,ny)]) c+=6;
      if(At(nx,ny).fire||At(nx,ny).gas>2) c+=3;
      int nd=d+c; int ni=Idx(nx,ny); if(nd<out[ni]){ out[ni]=nd; q.push({nd,ni}); }
    }
  }
}

// ================================================================ generation
static void CarveC(int x,int y){ if(InB(x,y)&&At(x,y).t==T_SPACE) At(x,y).t=T_GRATE; }
static void Corr(int x1,int y1,int x2,int y2){
  if(rng.chance(50)){ for(int x=std::min(x1,x2);x<=std::max(x1,x2);x++) CarveC(x,y1); for(int y=std::min(y1,y2);y<=std::max(y1,y2);y++) CarveC(x2,y); }
  else { for(int y=std::min(y1,y2);y<=std::max(y1,y2);y++) CarveC(x1,y); for(int x=std::min(x1,x2);x<=std::max(x1,x2);x++) CarveC(x,y2); }
}
static int BSP(int x,int y,int w,int h,int d){
  bool canH=w>=18, canV=h>=14;
  if(d<6&&(canH||canV)&&!(d>=3&&rng.chance(18))){
    bool vert = canH&&(!canV||(w>h?rng.chance(75):rng.chance(25)));
    int a,b;
    if(vert){ int s=rng.range(w*2/5,w*3/5); a=BSP(x,y,s,h,d+1); b=BSP(x+s,y,w-s,h,d+1); }
    else { int s=rng.range(h*2/5,h*3/5); a=BSP(x,y,w,s,d+1); b=BSP(x,y+s,w,h-s,d+1); }
    Corr(RR[a].cx(),RR[a].cy(),RR[b].cx(),RR[b].cy());
    return rng.chance(50)?a:b;
  }
  int rw=std::max(3,std::min(w-3,rng.range(5,13))), rh=std::max(3,std::min(h-3,rng.range(4,9)));
  int rx=x+rng.range(1,std::max(1,w-rw-2)), ry=y+rng.range(1,std::max(1,h-rh-2));
  RoomR r{rx,ry,rw,rh}; RR.push_back(r);
  for(int j=ry;j<ry+rh;j++) for(int i=rx;i<rx+rw;i++) if(InB(i,j)){ At(i,j).t=T_FLOOR; At(i,j).room=(int16_t)(RR.size()-1); }
  return (int)RR.size()-1;
}
static int ReachCount(int sx,int sy){
  vector<char> v(MW*MH,0); vector<int> st{Idx(sx,sy)}; v[Idx(sx,sy)]=1; int n=0;
  while(!st.empty()){ int i=st.back(); st.pop_back(); n++; int x=i%MW,y=i/MW;
    for(int k=0;k<4;k++){ int nx=x+DX8[k],ny=y+DY8[k]; if(!InB(nx,ny)||v[Idx(nx,ny)]) continue; Cell& c=At(nx,ny);
      bool pass=(c.t==T_FLOOR||c.t==T_GRATE||c.t==T_DOOR||c.t==T_DOOR_OPEN||c.t==T_DOOR_LOCKED||c.t==T_WATER||c.t==T_EXTRACT||c.t==T_RUBBLE)&&!PropBlocks(c.p);
      if(pass){ v[Idx(nx,ny)]=1; st.push_back(Idx(nx,ny)); } } }
  return n;
}
static bool IsT(int x,int y,int t){ return InB(x,y)&&At(x,y).t==t; }

void GenMission(uint32_t seed,int nodeType,int depth,int faction,bool boss){
  rng.seed(seed);
  for(auto& c:M) c=Cell();
  LOOT.clear(); BREACHES.clear(); PARTS.clear(); POPS.clear(); TRACERS.clear(); U.clear(); U.reserve(256); RR.clear(); LOGS.clear();
  BSP(2,2,MW-4,MH-4,0);
  // walls
  for(int y=0;y<MH;y++) for(int x=0;x<MW;x++) if(At(x,y).t==T_SPACE){
    for(int k=0;k<8;k++){ int nx=x+DX8[k],ny=y+DY8[k]; if(InB(nx,ny)&&(At(nx,ny).t==T_FLOOR||At(nx,ny).t==T_GRATE)){ At(x,y).t=T_WALL; break; } }
  }
  // doors
  for(int y=1;y<MH-1;y++) for(int x=1;x<MW-1;x++){
    if(At(x,y).t!=T_GRATE) continue;
    auto pass=[&](int a,int b){ int t=At(a,b).t; return t==T_FLOOR||t==T_GRATE; };
    bool ns=IsT(x,y-1,T_WALL)&&IsT(x,y+1,T_WALL)&&pass(x-1,y)&&pass(x+1,y)&&(IsT(x-1,y,T_FLOOR)||IsT(x+1,y,T_FLOOR));
    bool ew=IsT(x-1,y,T_WALL)&&IsT(x+1,y,T_WALL)&&pass(x,y-1)&&pass(x,y+1)&&(IsT(x,y-1,T_FLOOR)||IsT(x,y+1,T_FLOOR));
    bool near=false; for(int k=0;k<8;k++){ int t=At(x+DX8[k],y+DY8[k]).t; if(t==T_DOOR||t==T_DOOR_LOCKED) near=true; }
    if((ns||ew)&&!near&&rng.chance(80)) At(x,y).t = rng.chance(14)?T_DOOR_LOCKED:T_DOOR;
  }
  // windows, airlocks, vents
  vector<std::pair<int,int>> alk;
  int vents=0;
  for(int y=1;y<MH-1;y++) for(int x=1;x<MW-1;x++){
    if(At(x,y).t!=T_WALL) continue;
    for(int k=0;k<4;k++){
      int ix=x+DX8[k], iy=y+DY8[k], ox=x-DX8[k], oy=y-DY8[k];
      int px1=x+DY8[k], py1=y+DX8[k], px2=x-DY8[k], py2=y-DX8[k];
      bool perpWall=(IsT(px1,py1,T_WALL)||IsT(px1,py1,T_WINDOW))&&(IsT(px2,py2,T_WALL)||IsT(px2,py2,T_WINDOW));
      if(!perpWall) continue;
      int it=At(ix,iy).t;
      if((it==T_FLOOR||it==T_GRATE)&&IsT(ox,oy,T_SPACE)){
        if(it==T_FLOOR&&rng.chance(11)){ At(x,y).t=T_WINDOW; break; }
        alk.push_back({x,y});
      }
      int ot=InB(ox,oy)?At(ox,oy).t:T_SPACE;
      if((it==T_FLOOR||it==T_GRATE)&&(ot==T_FLOOR||ot==T_GRATE)&&At(ix,iy).room!=At(ox,oy).room&&vents<8&&rng.chance(30)){ At(x,y).t=T_VENT; vents++; break; }
    }
  }
  for(int i=0;i<2&&!alk.empty();i++){ int j=rng.range(0,(int)alk.size()-1); if(At(alk[j].first,alk[j].second).t==T_WALL) At(alk[j].first,alk[j].second).t=T_AIRLOCK; }
  // entry & objective rooms
  int entry=0; for(size_t i=0;i<RR.size();i++) if(RR[i].cx()<RR[entry].cx()) entry=(int)i;
  int ex=RR[entry].cx(), ey=RR[entry].cy();
  vector<int> dm; DistMap(ex,ey,nullptr,dm);
  int objR=entry, best=-1; for(size_t i=0;i<RR.size();i++){ int d=dm[Idx(RR[i].cx(),RR[i].cy())]; if(d<(1<<27)&&d>best){ best=d; objR=(int)i; } }
  // water
  for(size_t i=0;i<RR.size();i++){
    if((int)i==entry||!rng.chance(32)) continue;
    int wx=rng.range(RR[i].x,RR[i].x+RR[i].w-1), wy=rng.range(RR[i].y,RR[i].y+RR[i].h-1), n=rng.range(5,13);
    for(int s=0;s<n*3&&n>0;s++){ if(At(wx,wy).t==T_FLOOR){ At(wx,wy).t=T_WATER; n--; } int k=rng.range(0,3); int nx=wx+DX8[k],ny=wy+DY8[k]; if(InB(nx,ny)&&At(nx,ny).room==(int)i){ wx=nx; wy=ny; } }
  }
  // floor variation
  for(int y=0;y<MH;y++) for(int x=0;x<MW;x++){ Cell& c=At(x,y); uint32_t h=Hash(x+seed,y); c.var=(uint8_t)(h%100); }
  // player
  Unit p; p.x=ex; p.y=ey; p.team=0; p.def=-1; p.hp=pc.hp; p.maxhp=pc.maxhp; p.dx=(float)ex; p.dy=(float)ey; U.push_back(p);
  // extraction
  int px=ex, py=ey+1; if(At(px,py).t!=T_FLOOR){ px=ex+1; py=ey; } if(At(px,py).t!=T_FLOOR){ px=ex-1; py=ey; }
  At(px,py).t=T_EXTRACT; MS=Mission(); MS.exX=px; MS.exY=py;
  MS.depth=depth; MS.faction=faction; MS.type= boss?2:(rng.chance(55)?0:1);
  int maxTier=std::min(4,pc.sector+(depth>=4?1:0));
  // props
  int base=ReachCount(ex,ey);
  auto tryProp=[&](int roomI,int prop,bool wallAdj,int ps)->int{
    const RoomR& r=RR[roomI];
    for(int t=0;t<30;t++){
      int x=rng.range(r.x,r.x+r.w-1), y=rng.range(r.y,r.y+r.h-1);
      Cell& c=At(x,y); if(c.t!=T_FLOOR||c.p||(x==ex&&y==ey)) continue;
      bool nearDoor=false, adjW=false;
      for(int k=0;k<8;k++){ int t2=At(x+DX8[k],y+DY8[k]).t; if(t2==T_DOOR||t2==T_DOOR_LOCKED||t2==T_DOOR_OPEN||t2==T_GRATE||t2==T_EXTRACT) nearDoor=true; if(k<4&&(t2==T_WALL||t2==T_WINDOW)) adjW=true; }
      if(nearDoor||(wallAdj&&!adjW)) continue;
      c.p=(uint8_t)prop; c.ps=(uint8_t)ps;
      if(PropBlocks(prop)){ int n=ReachCount(ex,ey); if(n<base-1){ c.p=0; c.ps=0; continue; } base=n; }
      return Idx(x,y);
    }
    return -1;
  };
  // environment: picked per mission, weighted by who lives here
  { static const int EW[3][3]={{ENV_HULL,ENV_BIO,ENV_CRYO},{ENV_SCRAP,ENV_HULL,ENV_REACTOR},{ENV_FOUNDRY,ENV_REACTOR,ENV_CRYO}};
    MS.env=EW[std::max(0,std::min(2,faction))][rng.range(0,2)]; }
  int genRoom=-1; for(int t=0;t<20;t++){ int r=rng.range(0,(int)RR.size()-1); if(r!=entry){ genRoom=r; break; } }
  for(size_t i=0;i<RR.size();i++){
    const RoomR& r=RR[i]; int area=r.w*r.h;
    int crates=rng.range(0,std::max(1,area/18));
    for(int c=0;c<crates;c++){ int id=tryProp((int)i,PR_CRATE,rng.chance(60),0); if(id>=0){ int n=rng.range(1,2); for(int k=0;k<n;k++) LOOT[id].push_back(RandomLoot(maxTier,faction)); } }
    if((int)i!=entry){
      if(rng.chance(55)) tryProp((int)i,PR_BARREL,false,0);
      if(rng.chance(30)) tryProp((int)i,PR_BARREL,false,0);
      if(rng.chance(25)) tryProp((int)i,PR_GAS,true,0);
      if(rng.chance(30)) tryProp((int)i,PR_PIPE,true,0);
      if(rng.chance(35)) tryProp((int)i,PR_TERMINAL,true,0);
      if(rng.chance(12)) tryProp((int)i,PR_MEDST,true,0);
    }
    if((int)i!=entry){ // environment flavour that changes the tactics of the room
      const RoomR& rr=RR[i];
      auto openCell=[&](int& ox,int& oy){ for(int t=0;t<30;t++){ int x=rng.range(rr.x,rr.x+rr.w-1), y=rng.range(rr.y,rr.y+rr.h-1); if(At(x,y).t==T_FLOOR&&!At(x,y).p&&!(x==ex&&y==ey)){ ox=x; oy=y; return true; } } return false; };
      switch(MS.env){
        case ENV_CRYO: for(int k=rng.range(0,2);k<3;k++){ int x,y; if(openCell(x,y)){ At(x,y).t=T_WATER; for(int d=0;d<4;d++){ int nx=x+DX8[d],ny=y+DY8[d]; if(InB(nx,ny)&&At(nx,ny).t==T_FLOOR&&!At(nx,ny).p&&rng.chance(55)) At(nx,ny).t=T_WATER; } } } break;
        case ENV_BIO: if(rng.chance(50)) tryProp((int)i,PR_GAS,true,0); for(int k=0;k<4;k++){ int x,y; if(openCell(x,y)) At(x,y).decal=4; } if(rng.chance(35)) tryProp((int)i,PR_CORPSE,false,0); break;
        case ENV_FOUNDRY: if(rng.chance(60)) tryProp((int)i,PR_BARREL,false,0); if(rng.chance(50)) tryProp((int)i,PR_PIPE,true,0); for(int k=0;k<3;k++){ int x,y; if(openCell(x,y)) At(x,y).decal=2; } break;
        case ENV_SCRAP: if(rng.chance(70)) tryProp((int)i,PR_COVER,false,0); if(rng.chance(50)) tryProp((int)i,PR_COVER,false,0);
          if(rng.chance(40)){ int id=tryProp((int)i,PR_CRATE,false,0); if(id>=0) LOOT[id].push_back(RandomLoot(maxTier,faction)); } break;
        case ENV_REACTOR: if(rng.chance(45)) tryProp((int)i,PR_TERMINAL,true,0); if(rng.chance(35)) tryProp((int)i,PR_PIPE,true,0); break;
      }
    }
    if(rng.chance(40)) tryProp((int)i,PR_TABLE,false,0);
    if(rng.chance(30)){ int id=tryProp((int)i,PR_LOCKER,true,rng.chance(40)?1:0); if(id>=0){ int n=rng.range(1,3); for(int k=0;k<n;k++) LOOT[id].push_back(RandomLoot(std::min(4,maxTier+(rng.chance(25)?1:0)),faction)); } }
  }
  if(genRoom>=0) tryProp(genRoom,PR_GENERATOR,true,0);
  // core
  if(MS.type==0){ int id=-1; for(int t=0;t<5&&id<0;t++) id=tryProp(objR,PR_CORE,false,0); if(id<0){ At(RR[objR].cx(),RR[objR].cy()).p=PR_CORE; } MS.hasCore=true; }
  // enemies
  vector<int> roster;
  if(faction==F_MURMUR){ roster={E_HUSK,E_HUSK,E_HUSK,E_SPITTER,E_SPITTER,E_BLOATER}; if(depth+pc.sector>=3){ roster.push_back(E_STALKER); roster.push_back(E_WRETCH);} }
  else if(faction==F_REAVER){ roster={E_THUG,E_THUG,E_GUNNER,E_GUNNER,E_SCATTER}; if(depth+pc.sector>=3) roster.push_back(E_PYRO); }
  else { roster={E_DRONE,E_DRONE,E_HUNTER}; if(depth+pc.sector>=3) roster.push_back(E_WARDEN); }
  vector<int> mix;
  if(nodeType==N_DERELICT) mix={E_DRONE,E_HUSK,E_SPITTER};
  if(nodeType==N_STATION) mix={E_GUNNER,E_DRONE,E_THUG};
  int count=std::min(22,5+depth+pc.sector*2+(boss?2:0));
  auto place=[&](int def,int roomI,int team)->int{
    const RoomR& r=RR[roomI];
    for(int t=0;t<40;t++){
      int x=rng.range(r.x,r.x+r.w-1), y=rng.range(r.y,r.y+r.h-1);
      if(!Walkable(x,y,nullptr,false)||UnitAt(x,y)>=0||At(x,y).t==T_EXTRACT) continue;
      if(Dist(x,y,ex,ey)<10) continue;
      SpawnUnit(def,x,y,team,depth); return (int)U.size()-1;
    }
    return -1;
  };
  for(int i=0;i<count;i++){
    int roomI=rng.range(0,(int)RR.size()-1); if(roomI==entry) continue;
    int def=(!mix.empty()&&rng.chance(30))? mix[rng.range(0,(int)mix.size()-1)] : roster[rng.range(0,(int)roster.size()-1)];
    place(def,roomI,1);
    if(rng.chance(35)){ i++; place(roster[rng.range(0,(int)roster.size()-1)],roomI,1); }
  }
  int turrets = faction==F_MACHINE? rng.range(2,3) : (rng.chance(35)?1:0);
  for(int i=0;i<turrets;i++){ int roomI=rng.range(0,(int)RR.size()-1); if(roomI!=entry) place(E_TURRET,roomI,1); }
  if(!boss&&rng.chance(45)){ // a survivor hiding somewhere
    for(int t=0;t<20;t++){ int roomI=rng.range(0,(int)RR.size()-1); if(roomI==entry) continue; int si=place(E_SURVIVOR,roomI,0);
      if(si>=0){ U[si].seed=rng.next()&0xffffff; U[si].look=SurvivorLook(U[si].seed); U[si].aware=false; break; } } }
  if(boss){
    int bd = faction==F_MURMUR?E_BROOD: faction==F_REAVER?E_CHIEF:E_PRIME;
    int bi=place(bd,objR,1); if(bi<0){ SpawnUnit(bd,RR[objR].cx(),RR[objR].cy(),1,depth); bi=(int)U.size()-1; }
    U[bi].boss=true; MS.bossIdx=bi;
    if(pc.sector>=3&&bd==E_BROOD){ /* final boss gets more hp */ U[bi].maxhp=U[bi].hp=U[bi].hp*3/2; }
  }
  ComputeFOV();
}

// ================================================================ environment
void Alert(int x,int y,int radius){
  for(size_t i=1;i<U.size();i++){ Unit& u=U[i]; if(!u.alive||u.team!=1) continue;
    if(Dist(u.x,u.y,x,y)<=radius){ if(!u.aware) Pop(u.x,u.y,"!",P::acc); u.aware=true; u.lkx=x; u.lky=y; } }
}
void AddLoot(int x,int y,Inst it){
  if(it.id<0) return;
  int bx=x,by=y;
  if(!InB(x,y)||Solid(At(x,y).t)){ for(int k=0;k<8;k++){ int nx=x+DX8[k],ny=y+DY8[k]; if(InB(nx,ny)&&!Solid(At(nx,ny).t)){ bx=nx; by=ny; break; } } }
  Cell& c=At(bx,by); if(c.p==PR_NONE||c.p==PR_MINE) c.p=PR_LOOT;
  LOOT[Idx(bx,by)].push_back(it);
}
void AddGas(int x,int y,int r,int amt){ for(int j=-r;j<=r;j++) for(int i=-r;i<=r;i++){ int nx=x+i,ny=y+j; if(Air(nx,ny)&&i*i+j*j<=r*r+1&&LOS(x,y,nx,ny)) At(nx,ny).gas=(uint8_t)std::min(9,At(nx,ny).gas+amt); } }
void AddSmoke(int x,int y,int r,int amt){ for(int j=-r;j<=r;j++) for(int i=-r;i<=r;i++){ int nx=x+i,ny=y+j; if(Air(nx,ny)&&i*i+j*j<=r*r+1) At(nx,ny).smoke=(uint8_t)std::min(9,At(nx,ny).smoke+amt); } }
void AddFire(int x,int y,int r,int turns){ for(int j=-r;j<=r;j++) for(int i=-r;i<=r;i++){ int nx=x+i,ny=y+j; if(Air(nx,ny)&&At(nx,ny).t!=T_WATER&&i*i+j*j<=r*r+1&&LOS(x,y,nx,ny)) { At(nx,ny).fire=(uint8_t)std::max<int>(At(nx,ny).fire,turns); if(At(nx,ny).gas) IgniteGas(nx,ny); } } }

void IgniteGas(int x,int y){
  if(!InB(x,y)||!At(x,y).gas) return;
  vector<int> st{Idx(x,y)}; vector<int> cells; vector<char> v(MW*MH,0); v[Idx(x,y)]=1;
  while(!st.empty()){ int i=st.back(); st.pop_back(); cells.push_back(i); int cx=i%MW, cy=i/MW;
    for(int k=0;k<8;k++){ int nx=cx+DX8[k],ny=cy+DY8[k]; if(InB(nx,ny)&&!v[Idx(nx,ny)]&&At(nx,ny).gas>0){ v[Idx(nx,ny)]=1; st.push_back(Idx(nx,ny)); } } }
  Log("The gas ignites!",P::fire); SHAKE+=6;
  vector<int> hit;
  for(int i:cells){ int cx=i%MW, cy=i/MW; int g=M[i].gas; M[i].gas=0; M[i].fire=std::max<uint8_t>(M[i].fire,2); M[i].decal=2;
    Burst(cx*16+8.f,cy*16+8.f,4,P::fire,80,0.6f);
    int u=UnitAt(cx,cy); if(u>=0) DamageUnit(u,5+g,DT_FIRE,-1);
    if(M[i].p==PR_BARREL||M[i].p==PR_GAS) hit.push_back(i); }
  for(int i:hit) HitProp(i%MW,i/MW,20,DT_FIRE,-1);
}

void ShockWater(int x,int y,int dmg,int src){
  vector<int> cells;
  if(InB(x,y)&&At(x,y).t==T_WATER){
    vector<int> st{Idx(x,y)}; vector<char> v(MW*MH,0); v[Idx(x,y)]=1;
    while(!st.empty()){ int i=st.back(); st.pop_back(); cells.push_back(i); int cx=i%MW,cy=i/MW;
      for(int k=0;k<8;k++){ int nx=cx+DX8[k],ny=cy+DY8[k]; if(InB(nx,ny)&&!v[Idx(nx,ny)]&&At(nx,ny).t==T_WATER){ v[Idx(nx,ny)]=1; st.push_back(Idx(nx,ny)); } } }
    if(cells.size()>1) Log("Current arcs through the water!",P::shock);
  } else return;
  for(int i:cells){ M[i].elec=4; int u=UnitAt(i%MW,i/MW); if(u>=0) DamageUnit(u,dmg,DT_SHOCK,src); }
}

void StartBreach(int x,int y){
  for(auto& b:BREACHES) if(b.x==x&&b.y==y) return;
  BREACHES.push_back({x,y,5}); Log("HULL BREACH! Explosive decompression!",P::blood); SHAKE+=10;
}

bool IsElectronic(int x,int y){ int p=At(x,y).p; return p==PR_TERMINAL||p==PR_GENERATOR||p==PR_MEDST||p==PR_BARREL; }

void HitProp(int x,int y,int dmg,int dt,int src){
  Cell& c=At(x,y);
  switch(c.p){
    case PR_BARREL: c.p=0; Log("A fuel barrel explodes!",P::fire); Explode(x,y,2,14+MS.depth,DT_BLAST,true,src); break;
    case PR_GAS: c.p=0;
      if(dt==DT_FIRE||dt==DT_BLAST){ Log("The gas canister erupts in a fireball!",P::fire); AddGas(x,y,1,6); Explode(x,y,2,10,DT_FIRE,true,src); }
      else { Log("A gas canister ruptures. Toxic cloud!",P::toxic); AddGas(x,y,2,8); }
      break;
    case PR_PIPE: if(c.ps==0||c.ps==255){ if(c.ps==0){ c.ps=8; Log("The pipe bursts. Gas is leaking!",P::toxic); AddGas(x,y,0,4); } } break;
    case PR_CRATE: case PR_COVER: case PR_TABLE:
      if(dmg>=8&&rng.chance(dt==DT_BLAST?80:30)){ bool hasL=LOOT.count(Idx(x,y))&&!LOOT[Idx(x,y)].empty(); c.p=hasL?PR_LOOT:0; c.decal=2; Burst(x*16+8.f,y*16+8.f,8,{120,100,70,255},70); }
      break;
    case PR_TERMINAL: if(c.ps!=3){ c.ps=3; Burst(x*16+8.f,y*16+8.f,8,P::shock,90); } break;
    case PR_MEDST: c.ps=1; break;
    case PR_GENERATOR: c.ps++; Burst(x*16+8.f,y*16+8.f,6,P::shock,90);
      if(c.ps>=2||dt==DT_BLAST){ c.p=0; MS.lights=false; Log("The generator detonates. Lights out!",P::fire); Explode(x,y,2,14,DT_SHOCK,true,src); ComputeFOV(); }
      break;
    default: break;
  }
}

vector<Blast> BLASTS;
void Explode(int x,int y,int r,int dmg,int dt,bool fire,int src){
  SHAKE+=3+r*3;
  BLASTS.push_back({x+0.5f,y+0.5f,(float)r+0.8f,0,0.55f, dt==DT_SHOCK?Color{120,200,255,255}: dt==DT_TOX?Color{140,230,60,255}:Color{255,150,50,255}});
  for(int i=0;i<18+r*10;i++){ float a=frng.f()*6.283f, s=40+frng.f()*120; PARTS.push_back({x*16+8.f,y*16+8.f,cosf(a)*s,sinf(a)*s,0,0.4f+frng.f()*0.5f,(float)(1+frng.range(0,2)), frng.chance(50)?P::fire:Color{255,220,120,255}}); }
  for(int i=0;i<10;i++){ float a=frng.f()*6.283f, s=10+frng.f()*30; PARTS.push_back({x*16+8.f,y*16+8.f,cosf(a)*s,sinf(a)*s-20,0,1.0f+frng.f(),3,{60,58,56,255}}); }
  vector<int> chain; vector<int> hitU;
  for(int j=-r;j<=r;j++) for(int i=-r;i<=r;i++){
    int cx=x+i, cy=y+j; if(!InB(cx,cy)) continue; int d=std::max(abs(i),abs(j)); if(i*i+j*j>r*r+1) continue;
    if(d>0&&!LOS(x,y,cx,cy)) continue;
    Cell& c=At(cx,cy);
    int dd = r>0? dmg*(100-35*d/r)/100 : dmg;
    int u=UnitAt(cx,cy); if(u>=0) hitU.push_back(u*1000+dd);
    if(c.p==PR_BARREL||c.p==PR_GAS||c.p==PR_GENERATOR||c.p==PR_MINE) chain.push_back(Idx(cx,cy));
    else if(c.p) HitProp(cx,cy,dd,DT_BLAST,src);
    if((c.t==T_DOOR||c.t==T_DOOR_LOCKED||c.t==T_DOOR_OPEN)&&d<=1&&dmg>=10){ c.t=T_RUBBLE; }
    if(c.t==T_WINDOW){ c.t=T_WINDOW_BROKEN; StartBreach(cx,cy); }
    if(Air(cx,cy)){ if(fire&&c.t!=T_WATER&&rng.chance(65)) c.fire=std::max<uint8_t>(c.fire,3); if(d<=1) c.decal=2; c.smoke=std::max<uint8_t>(c.smoke,(uint8_t)(d==0?2:1)); }
    if(c.gas) c.fire=std::max<uint8_t>(c.fire,1);
  }
  for(int h:hitU){ int u=h/1000; if(u<(int)U.size()&&U[u].alive) DamageUnit(u,h%1000,dt,src); }
  for(int i:chain){ int cx=i%MW, cy=i/MW; Cell& c=At(cx,cy);
    if(c.p==PR_MINE){ c.p=0; Explode(cx,cy,1,14,DT_BLAST,false,src); }
    else HitProp(cx,cy,30,DT_BLAST,src); }
  for(int j=-r-1;j<=r+1;j++) for(int i=-r-1;i<=r+1;i++) if(InB(x+i,y+j)&&At(x+i,y+j).gas&&At(x+i,y+j).fire) IgniteGas(x+i,y+j);
  ComputeFOV();
}

static bool Anchored(const Unit& u){
  if(u.def<0) return pc.perk[P_ANCHOR];
  const EnemyDef& e=ENEMIES[u.def]; return (e.flags&(EF_STATIC|EF_BOSS))||u.def==E_WARDEN||u.def==E_BLOATER;
}

void EnvTick(){
  // ---- decompression
  for(size_t bi=0;bi<BREACHES.size();bi++){
    Breach& b=BREACHES[bi];
    vector<int> d(MW*MH,99); vector<int> q{Idx(b.x,b.y)}; d[Idx(b.x,b.y)]=0;
    for(size_t h=0;h<q.size();h++){ int i=q[h]; int cx=i%MW, cy=i/MW; if(d[i]>=10) continue;
      for(int k=0;k<8;k++){ int nx=cx+DX8[k],ny=cy+DY8[k]; if(Air(nx,ny)&&d[Idx(nx,ny)]==99){ d[Idx(nx,ny)]=d[i]+1; q.push_back(Idx(nx,ny)); } } }
    for(int i:q){ M[i].gas=0; M[i].smoke=0; M[i].fire=0; if(frng.chance(20)) PARTS.push_back({(i%MW)*16+8.f,(i/MW)*16+8.f,(b.x-(i%MW))*30.f,(b.y-(i/MW))*30.f,0,0.5f,1,{200,210,220,255}}); }
    for(size_t ui=0;ui<U.size();ui++){
      Unit& u=U[ui]; if(!u.alive||Anchored(u)) continue; int di=d[Idx(u.x,u.y)]; if(di>=99||di==0) continue;
      int pulls = di<=3?2:1;
      for(int p=0;p<pulls&&u.alive;p++){
        int cd=d[Idx(u.x,u.y)];
        if(cd<=1){
          if(ui==0){ Log("You are torn out through the breach into the void.",P::blood); u.hp=0; u.alive=false; GameOver("Sucked into the void"); }
          else { Log(ENEMIES[u.def].name+" is sucked out into the void!",P::acc); KillUnit((int)ui,0); }
          break;
        }
        int bx=-1,by=-1;
        for(int k=0;k<8;k++){ int nx=u.x+DX8[k],ny=u.y+DY8[k]; if(!InB(nx,ny)) continue; if(d[Idx(nx,ny)]<cd&&!PropBlocks(At(nx,ny).p)&&UnitAt(nx,ny)<0){ bx=nx; by=ny; break; } }
        if(bx<0) break; u.x=bx; u.y=by;
      }
    }
    b.t--;
    if(b.t<=0){ At(b.x,b.y).t=T_SHUTTER; Log("An emergency shutter slams over the breach.",P::dim); }
  }
  BREACHES.erase(std::remove_if(BREACHES.begin(),BREACHES.end(),[](const Breach& b){return b.t<=0;}),BREACHES.end());
  // ---- fire
  vector<int> burnProps;
  for(int i=0;i<MW*MH;i++){
    Cell& c=M[i]; if(!c.fire) continue; int x=i%MW, y=i/MW;
    int u=UnitAt(x,y); if(u>=0){ DamageUnit(u,rng.range(3,6),DT_FIRE,-1); if(u<(int)U.size()&&U[u].alive) U[u].burn=std::max(U[u].burn,2); }
    if(c.p==PR_CRATE||c.p==PR_TABLE||c.p==PR_CORPSE||c.p==PR_COVER){ if(rng.chance(30)){ c.p= (LOOT.count(i)&&!LOOT[i].empty())?PR_LOOT:0; c.decal=2; } }
    if(c.p==PR_BARREL||c.p==PR_GAS) burnProps.push_back(i);
    for(int k=0;k<4;k++){ int nx=x+DX8[k],ny=y+DY8[k]; if(!Air(nx,ny)) continue; Cell& n=At(nx,ny);
      if(n.gas) n.fire=std::max<uint8_t>(n.fire,1);
      else if(!n.fire&&n.t!=T_WATER&&(n.p==PR_CRATE||n.p==PR_TABLE||n.p==PR_CORPSE||n.p==PR_BARREL||n.p==PR_GAS)&&rng.chance(35)) n.fire=3; }
    c.fire--; c.decal=2;
  }
  for(int i:burnProps) if(M[i].p) HitProp(i%MW,i/MW,20,DT_FIRE,-1);
  for(int i=0;i<MW*MH;i++) if(M[i].gas&&M[i].fire){ IgniteGas(i%MW,i/MW); }
  // ---- gas
  for(int i=0;i<MW*MH;i++){ Cell& c=M[i]; if(c.p==PR_PIPE&&c.ps>0&&c.ps!=255){ AddGas(i%MW,i/MW,1,3); c.ps--; if(c.ps==0) c.ps=255; } }
  vector<uint8_t> g(MW*MH); for(int i=0;i<MW*MH;i++) g[i]=M[i].gas;
  for(int i=0;i<MW*MH;i++){
    if(M[i].gas<2) continue; int x=i%MW,y=i/MW;
    for(int k=0;k<4;k++){ int nx=x+DX8[k],ny=y+DY8[k]; if(!Air(nx,ny)) continue; int ni=Idx(nx,ny);
      if(M[ni].gas+1<M[i].gas&&g[i]>1&&rng.chance(60)){ g[ni]++; g[i]--; } }
  }
  for(int i=0;i<MW*MH;i++){ M[i].gas=g[i]; if(M[i].gas&&rng.chance(10)) M[i].gas--; if(M[i].smoke&&rng.chance(30)) M[i].smoke--; if(M[i].elec) M[i].elec=0; }
  for(size_t i=0;i<U.size();i++){ Unit& u=U[i]; if(!u.alive) continue; int gv=At(u.x,u.y).gas; if(gv<2) continue;
    if(i==0&&pc.perk[P_GAS_IMMUNE]) continue; if(u.def>=0&&(ENEMIES[u.def].flags&EF_MACHINE)) continue;
    if(u.def>=0&&ENEMIES[u.def].faction==F_MURMUR&&rng.chance(50)) continue;
    DamageUnit((int)i,1+gv/3,DT_TOX,-1); if(U[i].alive) U[i].poison=std::max(U[i].poison,1); }
  ComputeFOV();
}
