// VOIDHAUL engine - data editor tab: edits data/items.json, enemies.json, classes.json as JSON documents
// (list + form), saves them and applies them on top of the built-in tables (gamedata.cpp).
#include "editor.h"
#include "gamedata.h"
#include "json.h"

extern const char* GD_STAT_KEY[ST_COUNT];   // gamedata.cpp
extern const char* GD_FLAG_NAME[9];

namespace{
enum{ DF_ITEMS, DF_ENEMIES, DF_CLASSES, DF_N };
struct DFile{
  const char* fname; const char* key; const char* title; const char* noun;
  JVal doc; bool loaded=false, dirty=false; string err;
  int sel=-1, lscroll=0; float fscroll=0, contentH=0;
};
DFile FILES[DF_N]={
  {"items.json","items","Items","item"},
  {"enemies.json","enemies","Enemies","enemy"},
  {"classes.json","classes","Classes","class"},
};
int CUR=DF_ITEMS;
bool INITED=false;
string FILTER;
std::map<string,float> NUMS;      // stable float storage for ui::Num (it keys widgets by address)
std::map<string,int> PICKS;       // stable cycler state (stat/flag/field to add)
string PENDING; double PENDING_T=0;

const float ROWH=13, ROWG=2;
const char* PERK_NAMES[P_COUNT];
const char* SKILL_NAMES[SK_COUNT];

string Lower(string s){ for(auto& c:s) c=(char)tolower((unsigned char)c); return s; }
string DataDir(){ return ProjPath("data"); }
string FilePath(const DFile& f){ return DataDir()+"/"+f.fname; }
bool Exists(const string& p){ return FileExists(p.c_str()); }

JVal* Entries(DFile& f){
  if(!f.loaded) return nullptr;
  if(f.doc.isArr()) return &f.doc;
  JVal* a=f.doc.get(f.key); return (a&&a->isArr())? a : nullptr;
}
JVal* Selected(DFile& f){ JVal* a=Entries(f); if(!a||f.sel<0||f.sel>=(int)a->a.size()) return nullptr; return &a->a[f.sel]; }

void Load(DFile& f){
  f.doc=JVal(); f.loaded=false; f.dirty=false; f.err.clear(); f.fscroll=0;
  string p=FilePath(f);
  if(!Exists(p)) return;
  string e;
  if(!JLoadFile(p,f.doc,&e)){ f.err=e; return; }
  if(!f.doc.isArr()&&!(f.doc.get(f.key)&&f.doc.get(f.key)->isArr())){ f.err=string("expected {\"")+f.key+"\": [...]}"; return; }
  f.loaded=true;
  JVal* a=Entries(f); if(f.sel>=(int)a->a.size()) f.sel=(int)a->a.size()-1; if(f.sel<0&&!a->a.empty()) f.sel=0;
}
void LoadAll(){ for(auto& f:FILES) Load(f); NUMS.clear(); }
bool AnyDirty(){ for(auto& f:FILES) if(f.dirty) return true; return false; }
bool SaveAll(string& msg){
  MakeDirectory(DataDir().c_str());
  bool ok=true;
  for(auto& f:FILES){ if(!f.loaded||!f.dirty) continue; string e;
    if(JSaveFile(FilePath(f),f.doc,&e)) f.dirty=false; else { ok=false; msg+=e+" "; } }
  return ok;
}
// a destructive action needs a second click within 3 s
bool Confirm(const string& act, const string& warn){
  if(PENDING==act&&GetTime()-PENDING_T<3){ PENDING.clear(); return true; }
  PENDING=act; PENDING_T=GetTime(); ui::Status(warn+" - click again to confirm",P::gold); return false;
}
string FirstLine(const string& s, int* more){
  int n=0; for(char c:s) if(c=='\n') n++;
  size_t p=s.find('\n'); if(more) *more=std::max(0,n-1);
  return p==string::npos? s : s.substr(0,p);
}
void DoApply(){
  string msg; bool ok=SaveAll(msg);
  if(!ok){ ui::Status("Save failed: "+msg,P::blood); return; }
  string err; int n=GD_Apply(DataDir(),&err);
  if(err.empty()) ui::Status("Saved and applied "+std::to_string(n)+" entries ("+std::to_string(ITEMS.size())+" items, "+std::to_string(ENEMIES.size())+" enemies)");
  else { int more=0; string l=FirstLine(err,&more); ui::Status("Applied "+std::to_string(n)+". "+l+(more?" (+"+std::to_string(more)+" more, see console)":""),P::gold); printf("%s",err.c_str()); }
}
void DoExport(){
  bool any=false; for(auto& f:FILES) if(Exists(FilePath(f))) any=true;
  if(any&&!Confirm("export","Overwrite data/*.json with the built-in tables?")) return;
  string err;
  if(!GD_ExportDefaults(DataDir(),&err)){ ui::Status("Export failed: "+FirstLine(err,nullptr),P::blood); return; }
  GD_Apply(DataDir(),nullptr);
  LoadAll(); ui::Status("Exported built-in tables to "+DataDir());
}
bool NameTaken(JVal& arr, const string& n){ string l=Lower(n); for(auto& e:arr.a) if(Lower(e.str("name"))==l) return true; return false; }
string UniqueName(JVal& arr, const string& base){
  if(!NameTaken(arr,base)) return base;
  for(int i=2;;i++){ string n=base+" "+std::to_string(i); if(!NameTaken(arr,n)) return n; }
}
void NewEntry(bool dup){
  DFile& f=FILES[CUR]; JVal* arr=Entries(f);
  if(!arr){ ui::Status("No file loaded - press Export defaults first",P::gold); return; }
  if(CUR==DF_CLASSES){ ui::Status("Classes are fixed (5 talent trees); edit the existing ones",P::gold); return; }
  JVal* src=Selected(f); JVal e;
  if(src&&src->isObj()){
    e=*src; string sn=src->str("name");
    if(!e.has("base")&&!sn.empty()){ e.set("base",sn); }      // inherit fields not listed from the source entry
    e.set("name",UniqueName(*arr,dup? sn+" copy" : "New "+sn));
    if(CUR==DF_ENEMIES&&!e.has("model")) e.set("model","");
    // keep "name" first
    for(size_t i=0;i<e.o.size();i++) if(e.o[i].first=="name"&&i){ auto kv=e.o[i]; e.o.erase(e.o.begin()+i); e.o.insert(e.o.begin(),kv); break; }
  } else if(CUR==DF_ITEMS){
    e=JVal::Obj(); e.set("name",UniqueName(*arr,"New item")); e.set("kind","Weapon"); e.set("tier",0); e.set("value",10); e.set("icon",(int)SP_I_BLADE);
  } else {
    e=JVal::Obj(); e.set("name",UniqueName(*arr,"New enemy")); e.set("base","Triad Enforcer"); e.set("model","");
  }
  int at= (dup&&src)? f.sel+1 : (int)arr->a.size();
  arr->a.insert(arr->a.begin()+at,e); f.sel=at; f.dirty=true; f.fscroll=0; FILTER.clear();
  ui::Status(string(dup?"Duplicated":"Added")+" \""+e.str("name")+"\"");
}
void DeleteEntry(){
  DFile& f=FILES[CUR]; JVal* arr=Entries(f); JVal* s=Selected(f); if(!arr||!s) return;
  string n=s->str("name");
  if(!Confirm("del:"+std::to_string(CUR)+":"+n,"Remove \""+n+"\" from "+f.fname+"?")) return;
  arr->a.erase(arr->a.begin()+f.sel); if(f.sel>=(int)arr->a.size()) f.sel=(int)arr->a.size()-1;
  f.dirty=true;
  ui::Status("Removed \""+n+"\" ("+(CUR==DF_CLASSES||n.empty()?"built-in values are used again":"a built-in entry of that name stays, unmodified")+")");
}

// ---------------------------------------------------------------- form
struct Form{ float x, w, top, bot, y; bool changed=false; Rectangle clip{}; };
void Scissor(Rectangle r){ BeginScissorMode((int)(r.x*ui::S),(int)(r.y*ui::S),(int)(r.width*ui::S),(int)(r.height*ui::S)); }
// text field clipped to its own box (long descriptions would spill over the row), then back to the form clip
bool ClippedText(Form& f, Rectangle r, string& s, const char* hint){ Scissor(r); bool c=ui::Text(r,s,hint); Scissor(f.clip); return c; }
bool Vis(const Form& f){ return f.y>=f.top-0.5f&&f.y+ROWH<=f.bot+0.5f; }
void Next(Form& f){ f.y+=ROWH+ROWG; }

struct EnumInfo{ const char* const* names; int n; bool asString; };
bool EnumFor(int file, const string& key, EnumInfo& ei){
  if(key=="kind"){ ei={IK_NAME,IK_COUNT,true}; return true; }
  if(key=="dt"){ ei={DT_NAME,6,true}; return true; }
  if(key=="faction"){ ei={FACTION_NAME,3,true}; return true; }
  if(key=="perk"){ ei={PERK_NAMES,P_COUNT,true}; return true; }
  if(key=="skill"){ ei={SKILL_NAMES,SK_COUNT,false}; return true; }
  return false;
}
int EnumIndex(const JVal& v, const EnumInfo& ei){
  if(v.isNum()) return std::max(0,std::min(ei.n-1,(int)lround(v.n)));
  if(v.isStr()){ string l=Lower(v.s); for(int i=0;i<ei.n;i++) if(Lower(ei.names[i])==l) return i;
    for(int i=0;i<ei.n;i++) if(!l.empty()&&Lower(ei.names[i]).find(l)!=string::npos) return i; }
  return 0;
}
void NumRange(const string& key, float& mn, float& mx){
  mn=-99999; mx=99999;
  if(key=="tier"){ mn=0; mx=4; } else if(key=="hp"&&CUR==DF_ENEMIES){ mn=1; }
  else if(key=="value"||key=="stack"){ mn=1; } else if(key=="cslot"){ mn=-1; mx=64; }
  else if(key=="icon"||key=="sprite"){ mn=0; mx=SP_COUNT-1; }
  else if(key=="dodge"){ mn=0; mx=95; }
}
bool NumBox(Rectangle r, const string& path, double& v, float mn, float mx){
  float& f=NUMS[path]; f=(float)v;
  if(ui::Num(r,"",f,1,mn,mx,0)){ v=f; return true; }
  return false;
}
bool XBtn(float x, float y){ return Btn({x,y,12,ROWH},"x",true,P::blood); }

JVal DefaultFor(int file, const string& key){
  static const char* ZERO_KEYS[]={"tier","dmin","dmax","mag","acc","aoe","sub","power","dur","ab","armor","dodge","xp"};
  for(auto k:ZERO_KEYS) if(key==k) return JVal(0);
  if(key=="kind") return JVal("Weapon"); if(key=="dt") return JVal("Kinetic"); if(key=="faction") return JVal("Lantern Triads");
  if(key=="perk") return JVal("None"); if(key=="melee") return JVal(false);
  if(key=="flat"||key=="pct") return JVal::Obj(); if(key=="flags"||key=="kit") return JVal::Arr();
  if(key=="color"){ JVal c=JVal::Arr(); c.push(200); c.push(200); c.push(200); return c; }
  if(key=="value") return JVal(10); if(key=="range"||key=="shots"||key=="stack") return JVal(1); if(key=="ap") return JVal(file==DF_ENEMIES?4:2);
  if(key=="noise") return JVal(6); if(key=="cslot") return JVal(-1); if(key=="hp") return JVal(20); if(key=="apc") return JVal(2);
  if(key=="sight") return JVal(8); if(key=="skill") return JVal(0); if(key=="icon"||key=="sprite") return JVal(0);
  if(key=="base") return JVal(file==DF_ENEMIES?"Triad Enforcer":"");
  return JVal("");
}
const vector<const char*>& KnownFields(int file){
  static const vector<const char*> I={"desc","kind","tier","value","icon","melee","dmin","dmax","range","ap","mag","acc","shots","aoe","dt","noise","flat","pct","perk","sub","power","dur","stack","cslot","ab","base"};
  static const vector<const char*> E={"desc","faction","hp","ap","acc","dodge","armor","melee","dmin","dmax","range","apc","shots","aoe","dt","sprite","xp","flags","sight","model","base"};
  static const vector<const char*> C={"tag","lore","flat","skill","kit","color"};
  return file==DF_ITEMS? I : file==DF_ENEMIES? E : C;
}

void Fields(Form& f, JVal& obj, int depth, const string& path);

// one key/value row (plus extra rows for containers). Returns true if the user asked to remove it.
bool FieldRow(Form& f, const string& key, JVal& v, int depth, const string& path, bool removable){
  float lx=f.x+depth*10, wx=f.x+92, ww=f.w-92-(removable?16:0), xx=f.x+f.w-12;
  bool remove=false; EnumInfo ei;
  auto label=[&](const string& s){ Tx(s,lx,f.y+2,P::dim); };
  if(key=="skill_name"){                                   // informational, follows "skill"
    if(Vis(f)){ label(key); Tx(v.isStr()?v.s:"",wx+3,f.y+2,P::faint); } Next(f); return false; }
  if((v.isStr()||v.isNum())&&EnumFor(CUR,key,ei)){
    if(Vis(f)){ label(key); int i=EnumIndex(v,ei);
      if(ui::Cycle({wx,f.y,ww,ROWH},"",i,ei.n,ei.names)){ v= ei.asString? JVal(ei.names[i]) : JVal(i); f.changed=true; }
      if(removable&&XBtn(xx,f.y)) remove=true; }
    Next(f); return remove;
  }
  switch(v.t){
    case JVal::BOOL:
      if(Vis(f)){ label(key); if(ui::Toggle({wx,f.y,ww,ROWH},v.b?"true":"false",v.b)) f.changed=true; if(removable&&XBtn(xx,f.y)) remove=true; }
      Next(f); return remove;
    case JVal::NUM: {
      if(Vis(f)){ label(key); float mn,mx; NumRange(key,mn,mx); if(NumBox({wx,f.y,ww,ROWH},path,v.n,mn,mx)) f.changed=true; if(removable&&XBtn(xx,f.y)) remove=true; }
      Next(f); return remove; }
    case JVal::STR: case JVal::NUL: {
      if(v.isNull()){ v=JVal(""); }
      if(Vis(f)){ label(key); if(ClippedText(f,{wx,f.y,ww,ROWH},v.s,key=="model"?"(built-in look)":nullptr)) f.changed=true; if(removable&&XBtn(xx,f.y)) remove=true; }
      Next(f); return remove; }
    case JVal::OBJ: {
      bool stats= key=="flat"||key=="pct";
      if(Vis(f)){ label(key);
        if(stats){ int& pick=PICKS[path]; float cw=ww-40;
          ui::Cycle({wx,f.y,cw,ROWH},"",pick,ST_COUNT,GD_STAT_KEY);
          if(Btn({wx+cw+2,f.y,38,ROWH},"+ add")){ if(!v.has(GD_STAT_KEY[pick])){ v.set(GD_STAT_KEY[pick],0); f.changed=true; } else ui::Status(string(GD_STAT_KEY[pick])+" is already listed",P::gold); }
        }
        if(removable&&XBtn(xx,f.y)) remove=true; }
      Next(f);
      if(stats){
        int rm=-1;
        for(size_t i=0;i<v.o.size();i++){ auto& kv=v.o[i];
          float sx=f.x+(depth+1)*10;
          if(Vis(f)){
            int st=-1; for(int k=0;k<ST_COUNT;k++) if(Lower(kv.first)==GD_STAT_KEY[k]) st=k;
            Tx(st>=0? string(STAT_NAME[st]) : kv.first+" ?",sx,f.y+2,st>=0?P::ink:P::blood);
            if(!kv.second.isNum()) kv.second=JVal(0);
            if(NumBox({wx,f.y,f.w-92-16,ROWH},path+"/"+kv.first,kv.second.n,-999,999)) f.changed=true;
            if(XBtn(xx,f.y)) rm=(int)i;
          }
          Next(f);
        }
        if(rm>=0){ v.o.erase(v.o.begin()+rm); f.changed=true; }
      } else Fields(f,v,depth+1,path);
      return remove; }
    case JVal::ARR: {
      if(key=="color"){
        if(Vis(f)){ label(key); while(v.a.size()<3) v.a.push_back(JVal(0));
          float cw=(ww-20)/3;
          for(int i=0;i<3;i++){ if(!v.a[i].isNum()) v.a[i]=JVal(0); if(NumBox({wx+i*(cw+2),f.y,cw,ROWH},path+"/"+std::to_string(i),v.a[i].n,0,255)) f.changed=true; }
          Color c{(unsigned char)v.a[0].n,(unsigned char)v.a[1].n,(unsigned char)v.a[2].n,255};
          DrawRectangle((int)(wx+ww-14),(int)f.y,14,(int)ROWH,c); DrawRectangleLines((int)(wx+ww-14),(int)f.y,14,(int)ROWH,P::line);
          if(removable&&XBtn(xx,f.y)) remove=true; }
        Next(f); return remove;
      }
      if(key=="flags"){
        if(Vis(f)){ label(key); int& pick=PICKS[path]; float cw=ww-40;
          ui::Cycle({wx,f.y,cw,ROWH},"",pick,9,GD_FLAG_NAME);
          if(Btn({wx+cw+2,f.y,38,ROWH},"+ add")){ bool has=false; for(auto& x:v.a) if(x.isStr()&&Lower(x.s)==GD_FLAG_NAME[pick]) has=true;
            if(!has){ v.a.push_back(JVal(GD_FLAG_NAME[pick])); f.changed=true; } }
          if(removable&&XBtn(xx,f.y)) remove=true; }
        Next(f);
        int rm=-1;
        for(size_t i=0;i<v.a.size();i++){
          if(Vis(f)){ int fi=0; for(int k=0;k<9;k++) if(v.a[i].isStr()&&Lower(v.a[i].s)==GD_FLAG_NAME[k]) fi=k;
            if(ui::Cycle({wx,f.y,f.w-92-16,ROWH},"",fi,9,GD_FLAG_NAME)){ v.a[i]=JVal(GD_FLAG_NAME[fi]); f.changed=true; }
            if(XBtn(xx,f.y)) rm=(int)i; }
          Next(f);
        }
        if(rm>=0){ v.a.erase(v.a.begin()+rm); f.changed=true; }
        return remove;
      }
      if(key=="kit"){
        if(Vis(f)){ label(key);
          if(Btn({wx+ww-50,f.y,50,ROWH},"+ add")){ JVal e=JVal::Arr(); e.push("Med-Patch"); e.push(1); v.a.push_back(e); f.changed=true; }
          if(removable&&XBtn(xx,f.y)) remove=true; }
        Next(f);
        int rm=-1;
        for(size_t i=0;i<v.a.size();i++){
          JVal& e=v.a[i];
          if(!e.isArr()){ JVal n=JVal::Arr(); n.push(e.isStr()?e.s:string("Med-Patch")); n.push(1); e=n; }
          while(e.a.size()<2) e.a.push_back(e.a.empty()? JVal("Med-Patch") : JVal(1));
          if(!e.a[0].isStr()) e.a[0]=JVal("Med-Patch"); if(!e.a[1].isNum()) e.a[1]=JVal(1);
          if(Vis(f)){
            float tw=f.w-92-16-42;
            bool known=FindItem(e.a[0].s)>=0;
            if(!known){ bool ci=false; string l=Lower(e.a[0].s); for(auto& d:ITEMS) if(Lower(d.name)==l){ ci=true; break; } known=ci; }
            Tx(known?"":"?",f.x+(depth+1)*10+70,f.y+2,P::blood);
            if(ClippedText(f,{wx,f.y,tw,ROWH},e.a[0].s,"item name")) f.changed=true;
            if(NumBox({wx+tw+2,f.y,40,ROWH},path+"/"+std::to_string(i),e.a[1].n,1,99)) f.changed=true;
            if(XBtn(xx,f.y)) rm=(int)i; }
          Next(f);
        }
        if(rm>=0){ v.a.erase(v.a.begin()+rm); f.changed=true; }
        return remove;
      }
      // generic array: objects get a header + their fields, scalars a row each
      if(Vis(f)){ label(key+" ["+std::to_string(v.a.size())+"]"); if(removable&&XBtn(xx,f.y)) remove=true; }
      Next(f);
      for(size_t i=0;i<v.a.size();i++){
        string p=path+"/"+std::to_string(i);
        if(v.a[i].isObj()){
          if(Vis(f)) Tx("#"+std::to_string(i+1)+" "+v.a[i].str("name"),f.x+(depth+1)*10,f.y+2,P::acc);
          Next(f); Fields(f,v.a[i],depth+2,p);
        } else FieldRow(f,"#"+std::to_string(i+1),v.a[i],depth+1,p,false);
      }
      return remove; }
  }
  return remove;
}
void Fields(Form& f, JVal& obj, int depth, const string& path){
  int rm=-1;
  for(size_t i=0;i<obj.o.size();i++){
    const string key=obj.o[i].first;
    bool removable= !(depth==0&&key=="name");
    if(FieldRow(f,key,obj.o[i].second,depth,path+"/"+key,removable)) rm=(int)i;
    if(key=="skill"&&depth>=0){ JVal* sn=obj.get("skill_name"); JVal* sk=obj.get("skill");
      if(sn&&sk&&sk->isNum()){ int s=std::max(0,std::min(SK_COUNT-1,(int)lround(sk->n))); if(sn->s!=SKILLS[s].name) *sn=JVal(SKILLS[s].name); } }
  }
  if(rm>=0){ obj.o.erase(obj.o.begin()+rm); f.changed=true; }
}

void DrawForm(Rectangle r){
  DFile& df=FILES[CUR]; JVal* e=Selected(df);
  PanelR(r);
  if(!e){ Tx(Entries(df)? "Select an entry on the left." : "",r.x+8,r.y+8,P::dim); return; }
  if(!e->isObj()){ Tx("This entry is not an object; fix it in a text editor.",r.x+8,r.y+8,P::blood); return; }
  // header
  string nm=e->str("name");
  bool builtin=false;
  if(CUR==DF_ITEMS) builtin=FindItem(nm)>=0; else if(CUR==DF_ENEMIES){ int i=GD_FindEnemy(nm); builtin=i>=0&&i<GD_BASE_ENEMIES; } else builtin=true;
  Tx(nm.empty()?"(no name)":nm,r.x+8,r.y+5,WHITE);
  Tx(builtin? "overrides built-in" : (CUR==DF_CLASSES? "unknown class: ignored" : "new entry"),r.x+r.width-8-TW(builtin? "overrides built-in" : (CUR==DF_CLASSES? "unknown class: ignored" : "new entry")),r.y+5,builtin?P::faint:P::good);
  ui::Sep(r.x+4,r.y+17,r.width-8);
  Rectangle body{r.x+4,r.y+20,r.width-8,r.height-24};
  // add-field row at the bottom
  vector<const char*> missing; for(auto k:KnownFields(CUR)) if(!e->has(k)) missing.push_back(k);
  if(!missing.empty()){
    body.height-=ROWH+4; float y=body.y+body.height+3;
    int& pick=PICKS["addfield"]; if(pick>=(int)missing.size()) pick=0;
    Tx("add field",body.x+4,y+2,P::dim);
    ui::Cycle({body.x+92,y,body.width-92-64,ROWH},"",pick,(int)missing.size(),missing.data());
    if(Btn({body.x+body.width-62,y,62,ROWH},"Add field")){ e->set(missing[pick],DefaultFor(CUR,missing[pick])); df.dirty=true; df.fscroll=1e6f; }
  }
  // wheel scroll takes priority over number fields when the form overflows
  float maxS=std::max(0.f,df.contentH-body.height);
  if(ui::InRect(body)&&WHEEL!=0&&maxS>0){ df.fscroll-=WHEEL*(ROWH+ROWG)*3; WHEEL=0; }
  df.fscroll=std::max(0.f,std::min(maxS,df.fscroll));
  Form f; f.x=body.x+4; f.w=body.width-10; f.top=body.y; f.bot=body.y+body.height; f.y=body.y-df.fscroll;
  float y0=f.y;
  f.clip=body; Scissor(body);
  string path=std::to_string(CUR)+"/"+std::to_string(df.sel);
  Fields(f,*e,0,path);
  EndScissorMode();
  df.contentH=f.y-y0;
  if(maxS>0){ float th=std::max(10.f,body.height*body.height/df.contentH); float ty=body.y+(body.height-th)*(df.fscroll/maxS);
    DrawRectangle((int)(body.x+body.width-3),(int)ty,2,(int)th,P::faint); }
  if(f.changed) df.dirty=true;
}
}

void DataShotSetup(){ CUR=DF_ENEMIES; FILES[DF_ENEMIES].sel=0; }
void DataTab(Rectangle area){
  if(!INITED){
    INITED=true;
    for(int i=0;i<P_COUNT;i++) PERK_NAMES[i]=PERKS[i].name;
    for(int i=0;i<SK_COUNT;i++) SKILL_NAMES[i]=SKILLS[i].name;
    LoadAll();
  }
  DFile& df=FILES[CUR];
  float x=area.x+4, y=area.y+4, R=area.x+area.width-4;
  // ---- top row: file tabs + actions
  for(int i=0;i<DF_N;i++){
    string t=string(FILES[i].title)+(FILES[i].dirty?" *":"");
    if(ui::Tab({x+i*74.f,y,72,16},t,CUR==i)){ CUR=i; FILTER.clear(); }
  }
  float bx=R;
  auto rbtn=[&](float w,const char* label)->bool{ bx-=w; bool c=Btn({bx,y,w,16},label); bx-=3; return c; };
  if(rbtn(48,"Apply")) DoApply();
  if(rbtn(44,"Save")){ string m; bool any=AnyDirty(); if(SaveAll(m)) ui::Status(any?"Saved to "+DataDir():"Nothing to save"); else ui::Status("Save failed: "+m,P::blood); }
  if(rbtn(50,"Reload")){ if(!AnyDirty()||Confirm("reload","Discard unsaved changes?")){ LoadAll(); ui::Status("Reloaded "+DataDir()); } }
  if(rbtn(96,"Export defaults")) DoExport();
  if(!ui::Typing()&&(IsKeyDown(KEY_LEFT_SUPER)||IsKeyDown(KEY_LEFT_CONTROL)||IsKeyDown(KEY_RIGHT_SUPER)||IsKeyDown(KEY_RIGHT_CONTROL))&&IsKeyPressed(KEY_S)){
    string m; if(SaveAll(m)) ui::Status("Saved to "+DataDir()); else ui::Status("Save failed: "+m,P::blood); }
  y+=21;
  float H=area.y+area.height-4-y;
  // ---- left: filter + list + entry buttons
  float LW=std::min(220.f,area.width*0.32f);
  Rectangle left{x,y,LW,H};
  PanelR(left);
  ui::Text({x+4,y+4,LW-8,14},FILTER,"filter by name...");
  JVal* arr=Entries(df);
  Rectangle lr{x+4,y+22,LW-8,H-22-34};
  if(arr){
    vector<string> labels; vector<int> map; string fl=Lower(FILTER); int selRow=-1;
    for(size_t i=0;i<arr->a.size();i++){ string n=arr->a[i].str("name","(no name)");
      if(!fl.empty()&&Lower(n).find(fl)==string::npos) continue;
      if((int)i==df.sel) selRow=(int)labels.size();
      map.push_back((int)i); labels.push_back(n); }
    int c=ui::List(lr,labels,selRow,df.lscroll,12);
    if(c>=0&&c<(int)map.size()&&map[c]!=df.sel){ df.sel=map[c]; df.fscroll=0; }
    Tx(std::to_string(labels.size())+"/"+std::to_string(arr->a.size()),x+LW-6-TW(std::to_string(labels.size())+"/"+std::to_string(arr->a.size())),y+H-31,P::faint);
  } else {
    DrawRectangleRec(lr,{14,15,18,255}); DrawRectangleLinesEx(lr,1,P::line);
    if(!df.err.empty()){ Tx(string(df.fname)+" has an error:",lr.x+6,lr.y+6,P::blood); TxWrap(df.err,lr.x+6,lr.y+20,(int)lr.width-12,P::ink); TxWrap("Fix it in a text editor, then press Reload.",lr.x+6,lr.y+60,(int)lr.width-12,P::dim); }
    else { Tx(string("No data/")+df.fname,lr.x+6,lr.y+6,P::dim); TxWrap("Press \"Export defaults\" to write the built-in tables as editable JSON.",lr.x+6,lr.y+20,(int)lr.width-12,P::dim); }
  }
  float bw=(LW-8-4)/3, by=y+H-18;
  bool canAdd=arr&&CUR!=DF_CLASSES;
  if(Btn({x+4,by,bw,14},"New",canAdd)) NewEntry(false);
  if(Btn({x+4+bw+2,by,bw,14},"Duplicate",canAdd&&Selected(df))) NewEntry(true);
  if(Btn({x+4+2*(bw+2),by,bw,14},"Delete",arr&&Selected(df),P::blood)) DeleteEntry();
  // ---- right: form
  DrawForm({x+LW+4,y,R-(x+LW+4),H});
}
