// VOIDHAUL engine - JSON data tables layered over the built-in tables (see gamedata.h).
//
// File shapes (all three):  { "_help": "...", "<items|enemies|classes>": [ {entry}, ... ] }
// (a bare top-level array of entries is accepted too). Entries are matched to built-in ones by "name"
// (case-insensitive); only the fields present override. Enum-like fields use readable names
// (kind, dt, faction, perk, flags), stat bonuses are objects keyed by short stat names (GD_STAT_KEY).
#include "gamedata.h"
#include "json.h"
#include <sys/stat.h>

std::vector<std::string> GD_ENEMY_MODEL;
int GD_BASE_ENEMIES=0;

// short stat keys used for "flat"/"pct" objects (index = Stat). Also used by the data editor.
const char* GD_STAT_KEY[ST_COUNT]={"hp","ap","acc","dodge","armor","mdmg","rdmg","crit","sight","stealth","hack","heal","rfire","rtox","rshock","psi"};
// enemy flag names (bit i = 1<<i)
const char* GD_FLAG_NAME[9]={"fly","static","explode","machine","boss","nodoor","spawner","ignite","hackable"};

static string Lower(const string& s){ string r=s; for(auto& c:r) c=(char)tolower((unsigned char)c); return r; }
static bool IEq(const string& a,const string& b){ return Lower(a)==Lower(b); }
static int Clamp(int v,int a,int b){ return v<a?a:(v>b?b:v); }

// ---------------------------------------------------------------- export
static const char* HELP_ITEMS=
  "VOIDHAUL item table. Entries are matched to built-in items by \"name\" (case-insensitive) and only the fields "
  "present override; delete fields (or whole entries) you do not change. An unknown name adds a new item "
  "(optional \"base\": name of an item to copy defaults from). Fields: name, desc, kind (Weapon Armor Helmet Implant "
  "Trinket Medical Drug Grenade Tool Ammo Fuel Cybernetic), tier 0-4, value, icon (sprite id), melee, dmin, dmax, range, ap, mag, "
  "acc, shots, aoe, dt (Kinetic Fire Shock Toxin Essence Blast), noise, flat/pct (stat bonuses keyed by hp ap acc dodge armor mdmg "
  "rdmg crit sight stealth hack heal rfire rtox rshock psi; a present object replaces all bonuses), perk (perk name or index), "
  "sub, power, dur, stack, cslot, ab. Fields equal to the defaults are omitted on export.";
static const char* HELP_ENEMIES=
  "VOIDHAUL enemy table. Entries are matched to built-in enemies by \"name\" (case-insensitive); only the fields present "
  "override. An unknown name adds a new enemy, copying unspecified fields from \"base\" (an enemy name, default Triad Enforcer). "
  "faction: The Bloomed | Lantern Triads | The Thousand-Year Court (or 0-2). dt: Kinetic Fire Shock Toxin Essence Blast. "
  "flags: any of fly static explode machine boss nodoor spawner ignite hackable. sprite: built-in sprite id. "
  "model: name of a .vmdl in models/ used to draw this enemy (\"\" = built-in look). apc = AP per attack.";
static const char* HELP_CLASSES=
  "VOIDHAUL class table. The 5 classes can be changed but not added (talent trees are fixed per class); entries are matched "
  "by \"name\" and only the fields present override. flat: stat bonuses keyed by hp ap acc dodge armor mdmg rdmg crit sight "
  "stealth hack heal rfire rtox rshock psi (a present object replaces all). skill: skill index (see skill_name, which is "
  "informational). kit: [[\"Item Name\", count], ...]. color: [r, g, b]. subs: the two subclasses (name, desc, skill, flat, perk).";

static JVal StatObj(const int* a){
  JVal o=JVal::Obj(); for(int i=0;i<ST_COUNT;i++) if(a[i]) o.set(GD_STAT_KEY[i],a[i]); return o;
}
static JVal ItemJ(const ItemDef& d){
  static const ItemDef D;
  JVal o=JVal::Obj();
  o.set("name",d.name);
  if(!d.desc.empty()) o.set("desc",d.desc);
  o.set("kind",IK_NAME[Clamp(d.kind,0,IK_COUNT-1)]); o.set("tier",d.tier); o.set("value",d.value); o.set("icon",d.icon);
  if(d.melee!=D.melee) o.set("melee",d.melee);
#define F(f) if(d.f!=D.f) o.set(#f,d.f);
  F(dmin) F(dmax) F(range) F(ap) F(mag) F(acc) F(shots) F(aoe)
  if(d.dt!=D.dt) o.set("dt",DT_NAME[Clamp(d.dt,0,5)]);
  F(noise)
  JVal fl=StatObj(d.flat), pc=StatObj(d.pct);
  if(fl.size()) o.set("flat",fl); if(pc.size()) o.set("pct",pc);
  if(d.perk) o.set("perk",PERKS[Clamp(d.perk,0,P_COUNT-1)].name);
  F(sub) F(power) F(dur) F(stack) F(cslot) F(ab)
#undef F
  return o;
}
static JVal FlagsJ(int fl){ JVal a=JVal::Arr(); for(int i=0;i<9;i++) if(fl&(1<<i)) a.push(GD_FLAG_NAME[i]); return a; }
static JVal EnemyJ(const EnemyDef& e){
  JVal o=JVal::Obj();
  o.set("name",e.name); o.set("desc",e.desc); o.set("faction",FACTION_NAME[Clamp(e.faction,0,2)]);
  o.set("hp",e.hp); o.set("ap",e.ap); o.set("acc",e.acc); o.set("dodge",e.dodge); o.set("armor",e.armor);
  o.set("melee",e.melee); o.set("dmin",e.dmin); o.set("dmax",e.dmax); o.set("range",e.range); o.set("apc",e.apc);
  o.set("shots",e.shots); o.set("aoe",e.aoe); o.set("dt",DT_NAME[Clamp(e.dt,0,5)]); o.set("sprite",e.sprite);
  o.set("xp",e.xp); o.set("flags",FlagsJ(e.flags)); o.set("sight",e.sight); o.set("model","");
  return o;
}
static JVal ClassJ(const ClassDef& c){
  JVal o=JVal::Obj();
  o.set("name",c.name); o.set("tag",c.tag); o.set("lore",c.lore); o.set("flat",StatObj(c.flat));
  o.set("skill",c.skill); o.set("skill_name",SKILLS[Clamp(c.skill,0,SK_COUNT-1)].name);
  JVal kit=JVal::Arr(); for(auto& k:c.kit){ JVal e=JVal::Arr(); e.push(k.first); e.push(k.second); kit.push(e); }
  o.set("kit",kit);
  JVal col=JVal::Arr(); col.push((int)c.col.r); col.push((int)c.col.g); col.push((int)c.col.b); o.set("color",col);
  JVal subs=JVal::Arr();
  for(int i=0;i<2;i++){ const SubDef& s=c.sub[i]; JVal so=JVal::Obj();
    so.set("name",s.name); so.set("desc",s.desc); so.set("skill",s.skill); so.set("flat",StatObj(s.flat));
    so.set("perk",PERKS[Clamp(s.perk,0,P_COUNT-1)].name); subs.push(so); }
  o.set("subs",subs);
  return o;
}
static bool EnsureDir(const string& dir){
  struct stat st; if(stat(dir.c_str(),&st)==0) return S_ISDIR(st.st_mode);
  return mkdir(dir.c_str(),0755)==0;
}
bool GD_ExportDefaults(const string& dir, string* err){
  BuildData();   // the built-in tables, whatever was applied before
  GD_BASE_ENEMIES=(int)ENEMIES.size(); GD_ENEMY_MODEL.assign(ENEMIES.size(),"");
  if(!EnsureDir(dir)){ if(err) *err+="cannot create folder "+dir+"\n"; return false; }
  bool ok=true; string e;
  JVal it=JVal::Obj(); it.set("_help",HELP_ITEMS); JVal& ia=it.set("items",JVal::Arr()); for(auto& d:ITEMS) ia.push(ItemJ(d));
  if(!JSaveFile(dir+"/items.json",it,&e)){ ok=false; if(err) *err+=e+"\n"; }
  JVal en=JVal::Obj(); en.set("_help",HELP_ENEMIES); JVal& ea=en.set("enemies",JVal::Arr()); for(auto& d:ENEMIES) ea.push(EnemyJ(d));
  if(!JSaveFile(dir+"/enemies.json",en,&e)){ ok=false; if(err) *err+=e+"\n"; }
  JVal cl=JVal::Obj(); cl.set("_help",HELP_CLASSES); JVal& ca=cl.set("classes",JVal::Arr()); for(auto& d:CLASSES) ca.push(ClassJ(d));
  if(!JSaveFile(dir+"/classes.json",cl,&e)){ ok=false; if(err) *err+=e+"\n"; }
  return ok;
}

// ---------------------------------------------------------------- apply
struct Ctx{ string file; string* err; int warn=0;
  void W(const string& entry, const string& m){ if(err&&warn<40) *err+=file+": "+entry+": "+m+"\n"; warn++; } };

static int Ival(const JVal& v,int def){
  double d= v.t==JVal::NUM? v.n : v.t==JVal::BOOL? (v.b?1:0) : (double)def;
  if(std::isnan(d)) return def; d=std::max(-1e9,std::min(1e9,d)); return (int)std::lround(d);
}
// read an int field if present; returns true if it was present (and stored into out, clamped)
static bool GetI(const JVal& o,const char* k,int& out,int mn,int mx,Ctx& c,const string& nm){
  const JVal* v=o.get(k); if(!v) return false;
  if(!v->isNum()&&!v->isBool()){ c.W(nm,string("\"")+k+"\" should be a number"); return false; }
  out=Clamp(Ival(*v,out),mn,mx); return true;
}
static bool GetB(const JVal& o,const char* k,bool& out,Ctx& c,const string& nm){
  const JVal* v=o.get(k); if(!v) return false;
  if(v->isBool()) out=v->b; else if(v->isNum()) out=v->n!=0; else { c.W(nm,string("\"")+k+"\" should be true/false"); return false; }
  return true;
}
static bool GetS(const JVal& o,const char* k,string& out,Ctx& c,const string& nm){
  const JVal* v=o.get(k); if(!v) return false;
  if(!v->isStr()){ c.W(nm,string("\"")+k+"\" should be a string"); return false; }
  out=v->s; return true;
}
// enum: string name (case-insensitive, or unique prefix/substring) or number index
static bool GetE(const JVal& o,const char* k,int& out,int n,const char* const* names,Ctx& c,const string& nm){
  const JVal* v=o.get(k); if(!v) return false;
  auto name=[&](int i)->const char*{ return names[i]; };
  if(v->isNum()){ out=Clamp(Ival(*v,0),0,n-1); return true; }
  if(v->isStr()){
    string s=Lower(v->s);
    for(int i=0;i<n;i++) if(Lower(name(i))==s){ out=i; return true; }
    int hit=-1, cnt=0; for(int i=0;i<n;i++) if(!s.empty()&&Lower(name(i)).find(s)!=string::npos){ hit=i; cnt++; }
    if(cnt==1){ out=hit; return true; }
  }
  c.W(nm,string("unknown ")+k+" "+(v->isStr()?"\""+v->s+"\"":"value")); return false;
}
static bool GetStats(const JVal& o,const char* k,int* a,int lim,Ctx& c,const string& nm){
  const JVal* v=o.get(k); if(!v) return false;
  if(!v->isObj()){ c.W(nm,string("\"")+k+"\" should be an object like {\"hp\": 5}"); return false; }
  for(int i=0;i<ST_COUNT;i++) a[i]=0;
  for(auto& kv:v->o){
    int st=-1; string key=Lower(kv.first);
    for(int i=0;i<ST_COUNT;i++) if(key==GD_STAT_KEY[i]||key==Lower(STAT_NAME[i])) st=i;
    if(st<0){ c.W(nm,"unknown stat \""+kv.first+"\""); continue; }
    if(!kv.second.isNum()){ c.W(nm,"stat \""+kv.first+"\" should be a number"); continue; }
    a[st]=Clamp(Ival(kv.second,0),-lim,lim);
  }
  return true;
}
static const char* PerkName(int i){ return PERKS[i].name; }
static bool GetPerk(const JVal& o,const char* k,int& out,Ctx& c,const string& nm){
  static const char* names[P_COUNT]; static bool init=false;
  if(!init){ for(int i=0;i<P_COUNT;i++) names[i]=PerkName(i); init=true; }
  return GetE(o,k,out,P_COUNT,names,c,nm);
}
static bool GetSkill(const JVal& o,const char* k,int& out,Ctx& c,const string& nm){
  static const char* names[SK_COUNT]; static bool init=false;
  if(!init){ for(int i=0;i<SK_COUNT;i++) names[i]=SKILLS[i].name; init=true; }
  return GetE(o,k,out,SK_COUNT,names,c,nm);
}

static const JVal* EntryArray(const JVal& doc,const char* key){
  if(doc.isArr()) return &doc;
  const JVal* a=doc.get(key); return (a&&a->isArr())? a : nullptr;
}
static bool LoadDoc(const string& path,const string& fname,const char* key,JVal& doc,const JVal*& arr,string* err){
  struct stat st; if(stat(path.c_str(),&st)!=0) return false;   // missing file: nothing to apply
  string e;
  if(!JLoadFile(path,doc,&e)){ if(err) *err+=fname+": "+e+" (file skipped)\n"; return false; }
  arr=EntryArray(doc,key);
  if(!arr){ if(err) *err+=fname+": expected {\""+string(key)+"\": [...]} or a top-level array (file skipped)\n"; return false; }
  return true;
}

static void ApplyItem(ItemDef& d,const JVal& o,Ctx& c){
  const string& nm=d.name;
  GetS(o,"desc",d.desc,c,nm);
  GetE(o,"kind",d.kind,IK_COUNT,IK_NAME,c,nm);
  GetI(o,"tier",d.tier,0,4,c,nm); GetI(o,"value",d.value,1,1000000,c,nm); GetI(o,"icon",d.icon,0,SP_COUNT-1,c,nm);
  GetB(o,"melee",d.melee,c,nm);
  GetI(o,"dmin",d.dmin,0,9999,c,nm); GetI(o,"dmax",d.dmax,0,9999,c,nm); if(d.dmax<d.dmin) d.dmax=d.dmin;
  GetI(o,"range",d.range,0,60,c,nm); GetI(o,"ap",d.ap,0,20,c,nm); GetI(o,"mag",d.mag,0,999,c,nm);
  GetI(o,"acc",d.acc,-200,200,c,nm); GetI(o,"shots",d.shots,0,20,c,nm); GetI(o,"aoe",d.aoe,0,10,c,nm);
  GetE(o,"dt",d.dt,6,DT_NAME,c,nm); GetI(o,"noise",d.noise,0,60,c,nm);
  GetStats(o,"flat",d.flat,9999,c,nm); GetStats(o,"pct",d.pct,9999,c,nm);
  GetPerk(o,"perk",d.perk,c,nm);
  GetI(o,"sub",d.sub,-1000,1000,c,nm); GetI(o,"power",d.power,-9999,9999,c,nm); GetI(o,"dur",d.dur,0,9999,c,nm);
  GetI(o,"stack",d.stack,1,9999,c,nm); GetI(o,"cslot",d.cslot,-1,64,c,nm); GetI(o,"ab",d.ab,0,1000,c,nm);
}
static void ApplyEnemy(EnemyDef& e,const JVal& o,Ctx& c){
  const string& nm=e.name;
  GetS(o,"desc",e.desc,c,nm);
  GetE(o,"faction",e.faction,3,FACTION_NAME,c,nm);
  GetI(o,"hp",e.hp,1,99999,c,nm); GetI(o,"ap",e.ap,0,20,c,nm); GetI(o,"acc",e.acc,0,200,c,nm);
  GetI(o,"dodge",e.dodge,0,95,c,nm); GetI(o,"armor",e.armor,0,99,c,nm); GetB(o,"melee",e.melee,c,nm);
  GetI(o,"dmin",e.dmin,0,9999,c,nm); GetI(o,"dmax",e.dmax,0,9999,c,nm); if(e.dmax<e.dmin) e.dmax=e.dmin;
  GetI(o,"range",e.range,0,60,c,nm); GetI(o,"apc",e.apc,0,20,c,nm); GetI(o,"shots",e.shots,0,20,c,nm);
  GetI(o,"aoe",e.aoe,0,10,c,nm); GetE(o,"dt",e.dt,6,DT_NAME,c,nm); GetI(o,"sprite",e.sprite,0,SP_COUNT-1,c,nm);
  GetI(o,"xp",e.xp,0,99999,c,nm); GetI(o,"sight",e.sight,0,40,c,nm);
  if(const JVal* f=o.get("flags")){
    if(f->isNum()) e.flags=Clamp(Ival(*f,0),0,511);
    else if(f->isArr()){ e.flags=0;
      for(auto& x:f->a){ int bit=-1; if(x.isStr()) for(int i=0;i<9;i++) if(IEq(x.s,GD_FLAG_NAME[i])) bit=i;
        if(bit<0) c.W(nm,"unknown flag "+(x.isStr()?"\""+x.s+"\"":string("value"))); else e.flags|=1<<bit; } }
    else c.W(nm,"\"flags\" should be an array like [\"fly\",\"machine\"]");
  }
}
static void ApplyClass(ClassDef& cd,const JVal& o,Ctx& c){
  const string& nm=cd.name;
  GetS(o,"tag",cd.tag,c,nm); GetS(o,"lore",cd.lore,c,nm);
  GetStats(o,"flat",cd.flat,999,c,nm);
  GetSkill(o,"skill",cd.skill,c,nm);
  if(const JVal* k=o.get("kit")){
    if(!k->isArr()) c.W(nm,"\"kit\" should be [[\"Item Name\", count], ...]");
    else { cd.kit.clear();
      for(auto& e:k->a){
        string item; int n=1;
        if(e.isStr()) item=e.s;
        else if(e.isArr()&&!e.a.empty()&&e.a[0].isStr()){ item=e.a[0].s; if(e.a.size()>1) n=Clamp(Ival(e.a[1],1),1,99); }
        else if(e.isObj()){ item=e.str("item",e.str("name")); n=Clamp(e.inum("count",1),1,99); }
        if(item.empty()){ c.W(nm,"bad kit entry"); continue; }
        int id=-1; for(auto& d:ITEMS) if(IEq(d.name,item)){ id=d.id; break; }
        if(id<0){ c.W(nm,"kit item \""+item+"\" does not exist (skipped)"); continue; }
        cd.kit.push_back({ITEMS[id].name,n});
      } }
  }
  if(const JVal* col=o.get("color")){
    if(col->isArr()&&col->a.size()>=3){ cd.col.r=(unsigned char)Clamp(Ival(col->a[0],0),0,255); cd.col.g=(unsigned char)Clamp(Ival(col->a[1],0),0,255); cd.col.b=(unsigned char)Clamp(Ival(col->a[2],0),0,255); cd.col.a=255; }
    else c.W(nm,"\"color\" should be [r, g, b]");
  }
  if(const JVal* subs=o.get("subs")){
    if(!subs->isArr()) c.W(nm,"\"subs\" should be an array of 2 objects");
    else for(size_t i=0;i<subs->a.size()&&i<2;i++){
      const JVal& so=subs->a[i]; if(!so.isObj()) continue; SubDef& s=cd.sub[i]; string sn=nm+"/"+s.name;
      GetS(so,"name",s.name,c,sn); GetS(so,"desc",s.desc,c,sn); GetSkill(so,"skill",s.skill,c,sn);
      GetStats(so,"flat",s.flat,999,c,sn); GetPerk(so,"perk",s.perk,c,sn);
    }
  }
}
static bool EntryName(const JVal& o,string& name,Ctx& c,size_t idx){
  if(!o.isObj()){ c.W("entry #"+std::to_string(idx),"not an object (skipped)"); return false; }
  name=o.str("name");
  if(name.empty()){ c.W("entry #"+std::to_string(idx),"missing \"name\" (skipped)"); return false; }
  return true;
}

// exact (case-insensitive) name, else a unique substring match ("Drone" -> "Sentry Drone")
static int FindEnemyLoose(const string& name){
  int i=GD_FindEnemy(name); if(i>=0||name.empty()) return i;
  string l=Lower(name); int hit=-1, cnt=0;
  for(int k=0;k<(int)ENEMIES.size();k++) if(Lower(ENEMIES[k].name).find(l)!=string::npos){ hit=k; cnt++; }
  return cnt==1? hit : -1;
}

int GD_Apply(const string& dir, string* err){
  BuildData();
  GD_BASE_ENEMIES=(int)ENEMIES.size(); GD_ENEMY_MODEL.assign(ENEMIES.size(),"");
  int applied=0;
  // ---- items
  { JVal doc; const JVal* arr=nullptr;
    if(LoadDoc(dir+"/items.json","items.json","items",doc,arr,err)){
      Ctx c{"items.json",err};
      std::map<string,int> byName; for(auto& d:ITEMS){ string k=Lower(d.name); if(!byName.count(k)) byName[k]=d.id; }
      for(size_t i=0;i<arr->a.size();i++){ const JVal& o=arr->a[i]; string name; if(!EntryName(o,name,c,i)) continue;
        auto f=byName.find(Lower(name));
        if(f!=byName.end()){ ApplyItem(ITEMS[f->second],o,c); applied++; continue; }
        ItemDef d;
        string base=o.str("base"); if(!base.empty()){ auto b=byName.find(Lower(base)); if(b!=byName.end()) d=ITEMS[b->second]; else c.W(name,"base item \""+base+"\" not found"); }
        d.name=name; d.id=(int)ITEMS.size(); ApplyItem(d,o,c);
        ITEMS.push_back(d); byName[Lower(name)]=d.id; applied++;
      }
      for(int t=0;t<5;t++) TIERS[t].clear();
      for(auto& d:ITEMS){ d.tier=Clamp(d.tier,0,4); TIERS[d.tier].push_back(d.id); }
    } }
  // ---- enemies
  { JVal doc; const JVal* arr=nullptr;
    if(LoadDoc(dir+"/enemies.json","enemies.json","enemies",doc,arr,err)){
      Ctx c{"enemies.json",err};
      for(size_t i=0;i<arr->a.size();i++){ const JVal& o=arr->a[i]; string name; if(!EntryName(o,name,c,i)) continue;
        int idx=GD_FindEnemy(name);
        if(idx<0){
          int b=E_THUG; string base=o.str("base");
          if(!base.empty()){ int bi=FindEnemyLoose(base); if(bi>=0) b=bi; else c.W(name,"base enemy \""+base+"\" not found, using Triad Enforcer Thug"); }
          EnemyDef e=ENEMIES[b]; e.name=name; ENEMIES.push_back(e);
          GD_ENEMY_MODEL.push_back(b<(int)GD_ENEMY_MODEL.size()? GD_ENEMY_MODEL[b] : string());
          idx=(int)ENEMIES.size()-1;
        }
        ApplyEnemy(ENEMIES[idx],o,c);
        GetS(o,"model",GD_ENEMY_MODEL[idx],c,name);
        applied++;
      }
    } }
  // ---- classes
  { JVal doc; const JVal* arr=nullptr;
    if(LoadDoc(dir+"/classes.json","classes.json","classes",doc,arr,err)){
      Ctx c{"classes.json",err};
      for(size_t i=0;i<arr->a.size();i++){ const JVal& o=arr->a[i]; string name; if(!EntryName(o,name,c,i)) continue;
        int idx=-1; for(int k=0;k<(int)CLASSES.size();k++) if(IEq(CLASSES[k].name,name)) idx=k;
        if(idx<0){ c.W(name,"unknown class (classes can be changed but not added)"); continue; }
        ApplyClass(CLASSES[idx],o,c); applied++;
      }
    } }
  return applied;
}

int GD_FindEnemy(const string& name){
  string l=Lower(name);
  for(int i=0;i<(int)ENEMIES.size();i++) if(Lower(ENEMIES[i].name)==l) return i;
  return -1;
}
