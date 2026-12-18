// VOIDHAUL engine - level format + loading levels into the game's state.
#include "level.h"
#include "gamedata.h"
#include <fstream>
#include <sstream>

const char* PROP_KEY[PR_COUNT]={"none","crate","barrel","gas","terminal","generator","locker","medstation","pipe","table","core","corpse","loot","mine","cover",
  "bunk","console","shelf","tank","planter","machine","bench"};
const char* TILE_NAME[16]={"Space","Floor","Grate","Wall","Door","Door (open)","Locked door","Window","Broken window","Vent","Water","Airlock","Airlock (open)","Extraction","Rubble","Shutter"};
const char  TILE_CHAR[16]={' ','.',':','#','+','/','X','=','~','v','w','A','a','E','%','S'};
const char* OBJ_NAME[3]={"Data core","Purge","Kill the boss"};

void Level::Clear(){ tile.assign(MW*MH,T_SPACE); theme.assign(MW*MH,RT_HALL); prop.assign(MW*MH,PR_NONE); units.clear(); decor.clear(); sx=sy=ex=ey=-1; }
int Level::UnitAt(int x,int y) const { for(size_t i=0;i<units.size();i++) if(units[i].x==x&&units[i].y==y) return (int)i; return -1; }
int Level::DecorAt(int x,int y) const { for(size_t i=0;i<decor.size();i++) if(decor[i].x==x&&decor[i].y==y) return (int)i; return -1; }

static string NoSpace(string s){ for(auto& c:s) if(c==' '||c=='\t') c='_'; return s.empty()?"_":s; }
bool LV_Save(const Level& lv,const string& path){
  std::ofstream f(path,std::ios::binary); if(!f) return false;
  f<<"# VOIDHAUL level. Map glyphs:"; for(int i=0;i<16;i++) f<<" '"<<TILE_CHAR[i]<<"'="<<TILE_NAME[i]; f<<"\n# themes: 0-9 = ";
  for(int i=0;i<RT_COUNT;i++) f<<i<<" "<<RT_NAME[i]<<(i+1<RT_COUNT?", ":"\n");
  f<<"vlevel 1\nname "<<lv.name<<"\nenv "<<lv.env<<"\nobjective "<<lv.objective<<"\nlights "<<(lv.lights?1:0)<<"\ndepth "<<lv.depth<<"\n";
  f<<"start "<<lv.sx<<" "<<lv.sy<<"\nextract "<<lv.ex<<" "<<lv.ey<<"\nsize "<<MW<<" "<<MH<<"\ntiles\n";
  for(int y=0;y<MH;y++){ string row; for(int x=0;x<MW;x++){ int t=lv.tile[lv.I(x,y)]; row+= t<16? TILE_CHAR[t] : ' '; } f<<"|"<<row<<"|\n"; }
  f<<"themes\n";
  for(int y=0;y<MH;y++){ string row; for(int x=0;x<MW;x++) row+=(char)('0'+std::min(9,(int)lv.theme[lv.I(x,y)])); f<<row<<"\n"; }
  f<<"props\n"; for(int i=0;i<MW*MH;i++) if(lv.prop[i]&&lv.prop[i]<PR_COUNT) f<<i%MW<<" "<<i/MW<<" "<<PROP_KEY[lv.prop[i]]<<"\n";
  f<<"units\n"; for(auto& u:lv.units) f<<u.x<<" "<<u.y<<" "<<NoSpace(u.enemy)<<" "<<u.team<<" "<<(u.boss?1:0)<<"\n";
  f<<"decor\n"; for(auto& d:lv.decor) f<<d.x<<" "<<d.y<<" "<<NoSpace(d.model)<<" "<<d.yaw<<" "<<(d.solid?1:0)<<"\n";
  f<<"end\n"; return (bool)f;
}
static string Under2Space(string s){ for(auto& c:s) if(c=='_') c=' '; return s; }
bool LV_Load(Level& out,const string& path,string* err){
  std::ifstream f(path,std::ios::binary); if(!f){ if(err) *err="cannot open "+path; return false; }
  Level lv; string line, sect; int row=0; bool header=false;
  while(std::getline(f,line)){
    if(!line.empty()&&line.back()=='\r') line.pop_back();
    if(line.empty()||line[0]=='#') continue;
    if(line=="tiles"||line=="themes"||line=="props"||line=="units"||line=="decor"){ sect=line; row=0; continue; }
    if(line=="end") break;
    if(sect=="tiles"){ if(row<MH){ string r=line; if(!r.empty()&&r[0]=='|') r=r.substr(1); for(int x=0;x<MW&&x<(int)r.size();x++){ if(r[x]=='|') break; int t=T_SPACE; for(int k=0;k<16;k++) if(TILE_CHAR[k]==r[x]) t=k; lv.tile[lv.I(x,row)]=(uint8_t)t; } } row++; continue; }
    if(sect=="themes"){ if(row<MH) for(int x=0;x<MW&&x<(int)line.size();x++){ int t=line[x]-'0'; lv.theme[lv.I(x,row)]=(uint8_t)(t>=0&&t<RT_COUNT?t:0); } row++; continue; }
    std::istringstream ls(line);
    if(sect=="props"){ int x,y; string k; if(ls>>x>>y>>k&&InB(x,y)) for(int p=1;p<PR_COUNT;p++) if(k==PROP_KEY[p]) lv.prop[lv.I(x,y)]=(uint8_t)p; continue; }
    if(sect=="units"){ LvUnit u; int b=0; if(ls>>u.x>>u.y>>u.enemy&&InB(u.x,u.y)){ ls>>u.team>>b; u.boss=b!=0; u.enemy=Under2Space(u.enemy); lv.units.push_back(u); } continue; }
    if(sect=="decor"){ LvDecor d; int s=0; if(ls>>d.x>>d.y>>d.model&&InB(d.x,d.y)){ ls>>d.yaw>>s; d.solid=s!=0; lv.decor.push_back(d); } continue; }
    string kw; ls>>kw;
    if(kw=="vlevel") header=true;
    else if(kw=="name"){ string n; std::getline(ls,n); size_t a=n.find_first_not_of(' '); lv.name= a==string::npos?"untitled":n.substr(a); }
    else if(kw=="env"){ ls>>lv.env; lv.env=std::max(0,std::min(ENV_COUNT-1,lv.env)); }
    else if(kw=="objective"){ ls>>lv.objective; lv.objective=std::max(0,std::min(2,lv.objective)); }
    else if(kw=="lights"){ int v=1; ls>>v; lv.lights=v!=0; }
    else if(kw=="depth"){ ls>>lv.depth; lv.depth=std::max(1,std::min(9,lv.depth)); }
    else if(kw=="start") ls>>lv.sx>>lv.sy; else if(kw=="extract") ls>>lv.ex>>lv.ey;
  }
  if(!header){ if(err) *err=path+": not a vlevel file"; return false; }
  out=lv; return true;
}

static bool Walk(int t){ return t==T_FLOOR||t==T_GRATE||t==T_DOOR||t==T_DOOR_OPEN||t==T_DOOR_LOCKED||t==T_WATER||t==T_EXTRACT||t==T_RUBBLE||t==T_AIRLOCK_OPEN; }
string LV_Validate(const Level& lv){
  if(lv.sx<0||!InB(lv.sx,lv.sy)) return "Place a player start (Start tool).";
  if(lv.ex<0||!InB(lv.ex,lv.ey)) return "Place an extraction point (Extract tool).";
  if(!Walk(lv.tile[lv.I(lv.sx,lv.sy)])) return "The player start must be on a floor tile.";
  if(!Walk(lv.tile[lv.I(lv.ex,lv.ey)])) return "The extraction point must be on a floor tile.";
  if(lv.objective==0){ bool core=false; for(auto p:lv.prop) core|=p==PR_CORE; if(!core) return "Objective 'Data core' needs a core prop."; }
  if(lv.objective==2){ bool b=false; for(auto& u:lv.units) b|=u.boss; if(!b) return "Objective 'Kill the boss' needs a unit marked as boss."; }
  return "";
}

void LV_MakeCharacter(int race,int cls,int sub){
  pc=Player(); pc.name="Tester"; pc.race=std::max(0,std::min((int)RACES.size()-1,race)); pc.cls=std::max(0,std::min((int)CLASSES.size()-1,cls)); pc.sub=sub&1;
  for(auto& k:CLASSES[pc.cls].kit){ int id=FindItem(k.first); if(id<0) continue; const ItemDef& d=ITEMS[id];
    if(d.kind==IK_WEAPON){ if(pc.eq[EQ_W1].id<0) pc.eq[EQ_W1]=MakeInst(id); else pc.eq[EQ_W2]=MakeInst(id); }
    else if(d.kind==IK_ARMOR) pc.eq[EQ_ARMOR]=MakeInst(id); else if(d.kind==IK_HELM) pc.eq[EQ_HELM]=MakeInst(id);
    else PackAdd(MakeInst(id,k.second)); }
  int ammo=FindItem("Ammo Pack (S)"); if(ammo>=0) PackAdd(MakeInst(ammo,2));
  Recalc(); pc.hp=pc.maxhp;
}

bool LV_Apply(const Level& lv,string* err){
  string v=LV_Validate(lv); if(!v.empty()){ if(err) *err=v; return false; }
  for(auto& c:M) c=Cell();
  LOOT.clear(); BREACHES.clear(); PARTS.clear(); POPS.clear(); TRACERS.clear(); BLASTS.clear(); U.clear(); U.reserve(256); LOGS.clear();
  rng.seed(Hash(lv.sx*977+lv.sy,lv.ex*31+lv.ey)^(uint32_t)lv.units.size());
  for(int y=0;y<MH;y++) for(int x=0;x<MW;x++){ Cell& c=At(x,y); int i=lv.I(x,y);
    c.t=lv.tile[i]; c.rt=lv.theme[i]<RT_COUNT?lv.theme[i]:0; c.p=lv.prop[i]<PR_COUNT?lv.prop[i]:0; c.var=(uint8_t)(Hash(x,y)%100);
    if(c.t==T_EXTRACT) c.t=T_FLOOR; }
  // rooms: flood-fill connected floor areas (doors split rooms) so room-based dressing works
  int16_t room=0; vector<int> st;
  for(int i=0;i<MW*MH;i++){ Cell& c=M[i]; if(c.room>=0||!(c.t==T_FLOOR||c.t==T_GRATE||c.t==T_WATER||c.t==T_RUBBLE)) continue;
    st.assign(1,i); c.room=room;
    while(!st.empty()){ int k=st.back(); st.pop_back(); int x=k%MW, y=k/MW; static const int DX[4]={1,-1,0,0}, DY[4]={0,0,1,-1};
      for(int d=0;d<4;d++){ int nx=x+DX[d], ny=y+DY[d]; if(!InB(nx,ny)) continue; Cell& n=At(nx,ny);
        if(n.room<0&&(n.t==T_FLOOR||n.t==T_GRATE||n.t==T_WATER||n.t==T_RUBBLE)){ n.room=room; st.push_back(Idx(nx,ny)); } } }
    room++; }
  // decor: solid decorations block movement like furniture (the model hook draws them; built-in art is hidden)
  for(auto& d:lv.decor) if(d.solid&&InB(d.x,d.y)&&!At(d.x,d.y).p){ At(d.x,d.y).p=PR_MACHINE; At(d.x,d.y).ps=3; }
  // player + mission
  Unit p; p.x=lv.sx; p.y=lv.sy; p.team=0; p.def=-1; p.hp=pc.hp; p.maxhp=pc.maxhp; p.dx=(float)p.x; p.dy=(float)p.y; U.push_back(p);
  MS=Mission(); MS.name=lv.name; MS.env=lv.env; MS.lights=lv.lights; MS.depth=lv.depth; MS.type=lv.objective; MS.exX=lv.ex; MS.exY=lv.ey;
  At(lv.ex,lv.ey).t=T_EXTRACT; MS.reward=100;
  for(auto pp:lv.prop) if(pp==PR_CORE) MS.hasCore=true;
  int maxTier=std::min(4,pc.sector+(lv.depth>=4?1:0)); int fcount[3]={0,0,0};
  for(int i=0;i<MW*MH;i++){ int pp=M[i].p; if(pp==PR_CRATE||pp==PR_LOCKER){ int n=rng.range(1,pp==PR_LOCKER?3:2); for(int k=0;k<n;k++) LOOT[i].push_back(RandomLoot(maxTier,rng.range(0,2))); } }
  for(auto& u:lv.units){ int def=GD_FindEnemy(u.enemy); if(def<0||!InB(u.x,u.y)||UnitAt(u.x,u.y)>=0) continue;
    SpawnUnit(def,u.x,u.y,u.team,lv.depth); if((int)U.size()<2) continue; Unit& nu=U.back();
    if(def==E_SURVIVOR){ nu.seed=Hash(u.x,u.y)&0xffffff; nu.look=SurvivorLook(nu.seed); nu.aware=false; }
    if(u.boss){ nu.boss=true; MS.bossIdx=(int)U.size()-1; }
    if(u.team==1) fcount[std::max(0,std::min(2,ENEMIES[def].faction))]++; }
  MS.faction= fcount[1]>fcount[0]&&fcount[1]>=fcount[2]?1 : fcount[2]>fcount[0]?2 : 0;
  ComputeFOV();
  return true;
}

void LV_Demo(Level& lv){
  lv.Clear(); lv.name="Demo Outpost"; lv.env=ENV_HULL; lv.objective=1;
  auto room=[&](int x0,int y0,int w,int h,int th){ for(int y=y0;y<y0+h;y++) for(int x=x0;x<x0+w;x++){ bool edge=x==x0||y==y0||x==x0+w-1||y==y0+h-1; int i=lv.I(x,y);
      if(edge){ if(lv.tile[i]==T_SPACE) lv.tile[i]=T_WALL; } else { lv.tile[i]=T_FLOOR; lv.theme[i]=(uint8_t)th; } } };
  room(4,4,10,8,RT_CARGO); room(13,5,12,6,RT_HALL); room(24,3,11,10,RT_ENGINE);
  lv.tile[lv.I(13,8)]=T_DOOR; lv.tile[lv.I(24,8)]=T_DOOR;
  for(int x=14;x<24;x++) lv.theme[lv.I(x,7)]=RT_HALL;
  lv.prop[lv.I(6,6)]=PR_CRATE; lv.prop[lv.I(7,6)]=PR_CRATE; lv.prop[lv.I(11,9)]=PR_BARREL; lv.prop[lv.I(18,6)]=PR_COVER; lv.prop[lv.I(31,5)]=PR_GENERATOR;
  lv.prop[lv.I(27,10)]=PR_TERMINAL; lv.prop[lv.I(32,10)]=PR_LOCKER;
  for(int x=20;x<23;x++) lv.tile[lv.I(x,9)]=T_WATER;
  lv.sx=6; lv.sy=9; lv.ex=5; lv.ey=10;
  lv.units.push_back({19,8,"Bloomed",1,false}); lv.units.push_back({29,7,"Triad Enforcer",1,false}); lv.units.push_back({28,10,"Triad Gunner",1,false});
}
