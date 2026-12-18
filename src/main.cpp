// VOIDHAUL - screens, ship hub, star map, events, mission UI, saves, main loop
#include "core.h"
#include "../engine/modhooks.h"
#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include <ctime>
#include <functional>
#include <map>
#ifdef _WIN32
#include <direct.h>
#endif

int gs=GS_MENU;
vector<Node> NODES;
const char* NODE_NAME[]={"Grey Mare","Ruin","Spire Block","Talon Outpost","Bloom Lab","Gwantso Trader","Distress Call","Ward Gate"};

enum OV{OV_NONE,OV_INV,OV_LOOT,OV_SHOP,OV_LEVEL,OV_CTX,OV_TERM,OV_PAUSE,OV_HELP,OV_TALK};
static int ov=OV_NONE;
static RenderTexture2D target;
static float T=0, camX=0, camY=0;
static int lootX=-1, lootY=-1;
static vector<Action> ctxActs; static float ctxX=0, ctxY=0;
static struct { bool on=false; int kind=0, arg=0, range=0; } TGT;
static int invScroll=0, stashScroll=0, codexScroll=0, codexTab=0, codexFilter=-1;
static vector<Inst> SHOP; static bool traderMode=false;
static string shipMsg; static float shipMsgT=0;
static void OpenTalk(int npc,uint32_t seed=0,int unit=-1);
static const char* NPC_NAME[NPC_COUNT]={"Ysolde Vane","Rivet","Doc Halloran","Squeak","Brannoc","Mother Dunna","Survivor"};
static const char* NPC_ROLE[NPC_COUNT]={"Pilot, Akma","Engineer, Castrani","Surgeon, Spireborn","Stowaway, Paleborn","Quartermaster, Legionary","Trader, Gwantso","Hiding in the dark"};
static const Color NPC_COL[NPC_COUNT]={{120,200,255,255},{255,190,80,255},{120,230,160,255},{220,170,120,255},{200,210,120,255},{230,150,230,255},{214,120,40,255}};
static string deathCause;
static int evId=0; static string evResult; static bool evDone=false;
static int crRace=0, crCls=0, crSub=0; static string crName="Vesk Halloran"; static bool nameActive=false;
static int hoverInfo=-1; // create screen hover
static bool autotest=false; static string autodir;
static bool trailerOn=false, wantTrailer=false, introSeen=false;
static struct Star{ float x,y,s,b; } STARS[220];
static int codexReturn=GS_MENU;
static int resultCredits=0, resultXP=0; static bool resultOK=false;

static void Msg(const string& s){ shipMsg=s; shipMsgT=4; }
static string SavePath(){
#ifdef _WIN32
  const char* a=getenv("APPDATA"); string d=string(a?a:".")+"\\Voidhaul"; _mkdir(d.c_str()); return d+"\\save.txt";
#elif __APPLE__
  const char* h=getenv("HOME"); string d=string(h?h:".")+"/Library/Application Support/Voidhaul"; mkdir(d.c_str(),0755); return d+"/save.txt";
#else
  const char* h=getenv("HOME"); string d=string(h?h:".")+"/.local/share/voidhaul"; mkdir((string(h?h:".")+"/.local").c_str(),0755); mkdir((string(h?h:".")+"/.local/share").c_str(),0755); mkdir(d.c_str(),0755); return d+"/save.txt";
#endif
}
static string SettingsPath(){ string p=SavePath(); size_t k=p.find_last_of("/\\"); return (k==string::npos?string(""):p.substr(0,k+1))+"settings.txt"; }
static void SaveSettings(){ FILE* f=fopen(SettingsPath().c_str(),"w"); if(!f) return; fprintf(f,"view3d %d\nmusic %d\nsfx %d\nintro %d\n",R3D_On()?1:0,(int)lroundf(MUS_Volume()*100),(int)lroundf(SFX_Volume()*100),introSeen?1:0); fclose(f); }
static void LoadSettings(){ R3D_Set(true); FILE* f=fopen(SettingsPath().c_str(),"r"); if(!f) return; char k[32]; int v; while(fscanf(f,"%31s %d",k,&v)==2) { if(string(k)=="view3d") R3D_Set(v!=0); if(string(k)=="music") MUS_SetVolume(v/100.f); if(string(k)=="sfx") SFX_SetVolume(v/100.f); if(string(k)=="intro") introSeen=v!=0; } fclose(f); }
static bool SaveExists(){ std::ifstream f(SavePath()); return f.good(); }

// ================================================================ sector
void GenSector(){
  NODES.clear(); rng.seed(pc.seed+pc.sector*7919);
  static const char* A[]={"Jade","Ossuary","Lantern","Vesper","Aurelian","Grief","Tiber","Saint Ilse","Bitter","Corvid","Neon","Ashfall","Widow","Lotus","Cinder","Hollow","Pale","Nadir","Orison","Rust"};
  static const char* B[]={"Block","Tier","Arcade","Spire","Hulk","Market","Deep","Relay","Yard","Forum","Cradle","Wake","Hold","Shrine","Verge","Crossing"};
  int idx=0;
  for(int col=0;col<7;col++){
    int n = (col==0||col==6)?1:rng.range(2,3);
    for(int r=0;r<n;r++){
      Node nd; nd.col=col; nd.row=r; nd.seed=Hash(pc.seed+pc.sector*131,idx++);
      nd.x=50.f+col*90; nd.y=196.f+(r-(n-1)/2.f)*84+rng.range(-12,12);
      if(col==0){ nd.type=N_START; nd.cleared=true; nd.visited=true; }
      else if(col==6) nd.type=N_GATE;
      else { int roll=rng.range(1,100); int hive=10+pc.sector*5;
        nd.type = roll<=25?N_DERELICT: roll<=45?N_STATION: roll<=65?N_OUTPOST: roll<=65+hive?N_HIVE: roll<=90?N_TRADER: N_BEACON; }
      switch(nd.type){
        case N_DERELICT: nd.faction=rng.chance(60)?F_MURMUR:F_MACHINE; break;
        case N_STATION: nd.faction=rng.chance(60)?F_MACHINE:F_REAVER; break;
        case N_OUTPOST: nd.faction=F_REAVER; break;
        case N_HIVE: nd.faction=F_MURMUR; break;
        case N_GATE: nd.faction= pc.sector==1?F_REAVER: pc.sector==2?F_MURMUR:F_MACHINE; break; // Dragonhead, Mother of Thorns, the Keonagma
        default: nd.faction=rng.range(0,2);
      }
      nd.name = nd.type==N_GATE? string("Ward Gate ")+(pc.sector==1?"Prima":pc.sector==2?"Secunda":"Tertia") : nd.type==N_START? "Grey Mare's berth" : string(A[rng.range(0,19)])+" "+B[rng.range(0,15)];
      NODES.push_back(nd);
    }
  }
  bool trader=false; for(auto& n:NODES) if(n.type==N_TRADER&&n.col>=2&&n.col<=4) trader=true;
  if(!trader) for(auto& n:NODES) if(n.col==3){ n.type=N_TRADER; break; }
  for(size_t i=0;i<NODES.size();i++){
    Node& a=NODES[i]; vector<int> nxt; for(size_t j=0;j<NODES.size();j++) if(NODES[j].col==a.col+1) nxt.push_back((int)j);
    if(nxt.empty()) continue;
    std::sort(nxt.begin(),nxt.end(),[&](int p,int q){ return fabsf(NODES[p].y-a.y)<fabsf(NODES[q].y-a.y); });
    a.links.push_back(nxt[0]); if(nxt.size()>1&&rng.chance(45)) a.links.push_back(nxt[1]);
  }
  for(size_t j=0;j<NODES.size();j++){ if(NODES[j].col==0) continue; bool has=false; for(auto& n:NODES) for(int l:n.links) if(l==(int)j) has=true;
    if(!has){ int best=-1; float bd=1e9; for(size_t i=0;i<NODES.size();i++) if(NODES[i].col==NODES[j].col-1){ float d=fabsf(NODES[i].y-NODES[j].y); if(d<bd){ bd=d; best=(int)i; } } if(best>=0) NODES[best].links.push_back((int)j); } }
}

// ================================================================ save / load
static void WriteInst(std::ostream& o,const Inst& i){ o<<i.id<<" "<<i.n<<" "<<i.mag<<" "; }
static bool FitsSlot(int id,int s);
static bool levelMode=false; // --level: a custom level from the engine; never touches the real save
static void SaveGame(){
  if(levelMode) return;
  std::ofstream f(SavePath()); if(!f) return;
  f<<"VOIDHAUL1\n"<<pc.name<<"\n";
  f<<pc.race<<" "<<pc.cls<<" "<<pc.sub<<" "<<pc.lvl<<" "<<pc.xp<<" "<<pc.hp<<" "<<pc.credits<<" "<<pc.fuel<<" "<<pc.ammo<<" "<<pc.sector<<" "<<pc.node<<" "<<pc.seed<<" "<<pc.kills<<" "<<pc.missions<<" "<<pc.aw<<" "<<pc.shopSeed<<"\n";
  for(int i=0;i<ST_COUNT;i++) f<<pc.bonus[i]<<" "; f<<"\n";
  for(int e=0;e<EQ_BASE;e++) WriteInst(f,pc.eq[e]); f<<"\n";
  f<<pc.pack.size()<<" "; for(auto& i:pc.pack) WriteInst(f,i); f<<"\n";
  f<<pc.stash.size()<<" "; for(auto& i:pc.stash) WriteInst(f,i); f<<"\n";
  f<<NODES.size()<<" "; for(auto& n:NODES) f<<n.visited<<" "<<n.cleared<<" "; f<<"\n";
  f<<"T "; for(int i=0;i<NPC_COUNT;i++) f<<pc.talk[i]<<" "<<pc.talkSec[i]<<" "; f<<"\n";
  f<<"C "; for(int e=EQ_BASE;e<EQ_COUNT;e++) WriteInst(f,pc.eq[e]); f<<"\n";
  f<<"K "<<pc.tp<<" "<<pc.sp<<" "; for(int i=0;i<CT_N;i++) f<<pc.tr[i]<<" "; for(int i=0;i<ST_N;i++) f<<pc.sr[i]<<" "; f<<"\n";
  f<<"B "<<pc.bloom<<"\n";
}
static bool LoadGame(){
  std::ifstream f(SavePath()); if(!f) return false; string hdr; std::getline(f,hdr); if(hdr!="VOIDHAUL1") return false;
  pc=Player(); std::getline(f,pc.name);
  f>>pc.race>>pc.cls>>pc.sub>>pc.lvl>>pc.xp>>pc.hp>>pc.credits>>pc.fuel>>pc.ammo>>pc.sector>>pc.node>>pc.seed>>pc.kills>>pc.missions>>pc.aw>>pc.shopSeed;
  for(int i=0;i<ST_COUNT;i++) f>>pc.bonus[i];
  auto rd=[&](Inst& i){ f>>i.id>>i.n>>i.mag; if(i.id>=(int)ITEMS.size()) i.id=-1; };
  for(int e=0;e<EQ_BASE;e++) rd(pc.eq[e]);
  size_t n; f>>n; for(size_t k=0;k<n;k++){ Inst i; rd(i); if(i.id>=0) pc.pack.push_back(i); }
  f>>n; for(size_t k=0;k<n;k++){ Inst i; rd(i); if(i.id>=0) pc.stash.push_back(i); }
  GenSector(); f>>n; for(size_t k=0;k<n&&k<NODES.size();k++){ int v,c; f>>v>>c; NODES[k].visited=v; NODES[k].cleared=c; }
  { string tag; if(f>>tag&&tag=="T") for(int i=0;i<NPC_COUNT;i++) f>>pc.talk[i]>>pc.talkSec[i]; }
  { string tag; if(f>>tag&&tag=="C") for(int e=EQ_BASE;e<EQ_COUNT;e++){ rd(pc.eq[e]); if(!FitsSlot(pc.eq[e].id,e)) pc.eq[e]=Inst(); } }
  { string tag; if(f>>tag&&tag=="K"){ f>>pc.tp>>pc.sp; for(int i=0;i<CT_N;i++) f>>pc.tr[i]; for(int i=0;i<ST_N;i++) f>>pc.sr[i]; if(!f){ pc=Player(); return false; } }
    else { pc.tp=std::max(0,pc.lvl-1); pc.sp=std::max(0,(pc.lvl-1)/2); } // saves from before talent trees: refund levels as points
    for(int i=0;i<CT_N;i++) pc.tr[i]=std::max(0,std::min(pc.tr[i],CTREE[std::max(0,std::min(4,pc.cls))][i].maxr));
    for(int i=0;i<ST_N;i++) pc.sr[i]=std::max(0,std::min(pc.sr[i],STREE[std::max(0,std::min(4,pc.cls))][pc.sub&1][i].maxr)); }
  { string tag; if(f>>tag&&tag=="B") f>>pc.bloom; pc.bloom=std::max(0,std::min(99,pc.bloom)); }
  if(pc.race<0||pc.race>=(int)RACES.size()||pc.cls<0||pc.cls>=(int)CLASSES.size()) return false;
  Recalc(); return true;
}

// ================================================================ run setup
static void NewRun(){
  pc=Player(); pc.name=crName.empty()?"Nameless":crName; pc.race=crRace; pc.cls=crCls; pc.sub=crSub;
  pc.seed=(uint32_t)(time(nullptr)^0x5eed); pc.shopSeed=pc.seed&0xffff;
  for(auto& k:CLASSES[pc.cls].kit){ int id=FindItem(k.first); if(id<0) continue; const ItemDef& d=ITEMS[id];
    if(d.kind==IK_WEAPON){ if(pc.eq[EQ_W1].id<0) pc.eq[EQ_W1]=MakeInst(id); else pc.eq[EQ_W2]=MakeInst(id); }
    else if(d.kind==IK_ARMOR) pc.eq[EQ_ARMOR]=MakeInst(id); else if(d.kind==IK_HELM) pc.eq[EQ_HELM]=MakeInst(id);
    else PackAdd(MakeInst(id,k.second)); }
  PackAdd(MakeInst(FindItem("Ammo Pack (S)"),2));
  if(RACES[pc.race].name=="Paleborn") PackAdd(MakeInst(FindItem("Salvaged Lockpick Set"),2));
  Recalc(); pc.hp=pc.maxhp; GenSector(); SaveGame();
  gs=GS_SHIP; ov=OV_NONE; Msg("Welcome aboard the Grey Mare, Captain "+pc.name+". Mind the Bloom.");
}
static void RollShop(){
  SHOP.clear(); Rng save=rng; rng.seed(pc.shopSeed*31+pc.sector);
  int mt=std::min(4,pc.sector+(traderMode?1:0));
  for(int i=0;i<(traderMode?14:10);i++){ Inst it=RandomLoot(mt,rng.range(0,2)); if(it.id>=0) SHOP.push_back(it); }
  rng=save;
}
static int Price(const ItemDef& d){ return std::max(5,d.value*(traderMode?85:100)/100); }

static void Deploy(){
  Node& n=NODES[pc.node]; int depth=std::max(1,n.col); bool boss=n.type==N_GATE;
  pc.usedPhase=false; pc.usedSecond=false; pc.firstTurn=true; for(int k=0;k<SKILL_SLOTS;k++) pc.cd[k]=0; for(int k=0;k<4;k++) pc.ccd[k]=0; pc.scanT=0;
  for(int b=0;b<B_COUNT;b++){ pc.buff[b]=0; pc.buffT[b]=0; }
  gs=GS_MISSION; Recalc();
  GenMission(n.seed+pc.missions*977,n.type,depth,n.faction,boss);
  MS.name=n.name; MS.reward=60+25*pc.sector+12*depth+(boss?250:0);
  phase=0; busy=0; PATH.clear(); hasPending=false; TGT.on=false; ov=OV_NONE;
  Recalc(); MS.turn=0; StartPlayerTurn();
  camX=U[0].x*16.f-VIEW_W/2; camY=U[0].y*16.f-VIEW_H/2;
  Log("Boarding "+n.name+". Hostiles: "+FACTION_NAME[MS.faction]+".",P::acc);
  Log(string("Environment: ")+ENV_NAME[MS.env]+". "+ENV_DESC[MS.env],P::steel);
  Log(MS.type==0?"Objective: recover the sealed data core, then reach extraction.":MS.type==1?"Objective: purge all hostiles, then extract.":"Objective: kill the commander, then extract.",P::gold);
}
void MissionComplete(bool ok){
  if(trailerOn) return;
  pc.hp=std::max(1,U[0].hp); resultOK=ok; resultCredits=0; resultXP=MS.xpGained;
  for(int b=0;b<B_COUNT;b++){ pc.buff[b]=0; pc.buffT[b]=0; }
  Node& n=NODES[pc.node];
  if(ok){ int saved=0; for(size_t i=1;i<U.size();i++) if(U[i].alive&&U[i].def==E_SURVIVOR&&U[i].team==2) saved++;
    if(saved){ MS.reward+=60*saved; GainXP(20*saved); }
    resultCredits=MS.reward; pc.credits+=MS.reward; n.cleared=true; pc.missions++; int bx=30+MS.depth*10; GainXP(bx); resultXP+=bx;
    if(n.type==N_GATE){ pc.sector++; if(pc.sector>3){ gs=GS_VICTORY; if(!levelMode) std::remove(SavePath().c_str()); return; } GenSector(); pc.node=0; } }
  if(pc.bloom>0) pc.bloom/=2; // Bloom fades once you're out of the magic
  pc.shopSeed++; Recalc(); gs=GS_RESULT; ov=OV_NONE;
}
void GameOver(const string& cause){ if(gs==GS_GAMEOVER||trailerOn) return; deathCause=cause; gs=GS_GAMEOVER; ov=OV_NONE; if(!levelMode) std::remove(SavePath().c_str()); }
void OpenTerminal(int x,int y){ termX=x; termY=y; ov=OV_TERM; }
void OpenLoot(int x,int y){ lootX=x; lootY=y; ov=OV_LOOT; }

// ================================================================ events
struct EvDef{ const char* title; const char* text; vector<string> opts; };
static const vector<EvDef> EVENTS={
 {"Drifting Pod","An escape pod tumbles past the viewport, its beacon still blinking an old Legion rescue code. Something inside is knocking.",{"Crack it open","Leave it to the dark"}},
 {"Triad Toll Gate","A Lantern Triad gunship slides alongside, red lanterns strung from its guns. \"Toll's sixty, little ship. Or we collect it from the wreck.\"",{"Pay 60 credits","Refuse and run","[Legionary] Challenge their champion"}},
 {"Bloom Storm","A Bloom storm rolls over the hull, violet and humming. The comms fill with a voice made of all five elements. It knows your name.",{"Listen","Rip out the comms wiring"}},
 {"Dead Freighter","A gutted Scrapper freighter hangs in the dark, cargo holds open. No life signs. Probably.",{"Scavenge it","Keep moving"}},
 {"Imperial Distress Call","A distress call in an Imperial code nobody has used since the Unmaking. Somebody, or something, wants company.",{"Answer it","Ignore it"}},
 {"Pen Runners","A battered shuttle hails you. Paleborn escapees from the Pale pens, brands scratched raw, begging for fuel to reach a free hold.",{"Give them a fuel cell","Turn them away","Sell their position to the Court"}},
 {"Gwantso Trade Barge","A Gwantso hold-barge rumbles past, lit like a cathedral. Its merchant strokes her tentacle beard and offers fuel and ammunition at fair Gwantso prices.",{"Buy 2 fuel (60 cr)","Buy 40 rounds (50 cr)","Wave them off"}},
 {"Ward-Ship Cordon","Sensors scream. A Court ward-ship has strung a net of burning Ninefold sigils across your route.",{"Push straight through","Burn fuel to detour"}},
 {"Lucina Time-Slip","Your own call-sign is broadcasting from a fold of Lucina's broken time. There you find a Grey Mare, vine-choked and decades old, with your body in the pilot seat.",{"Search the wreck","Burn it and leave"}},
 {"Akma Pilgrim","A lone Akma in a cracked lifeboat asks passage to the next node. The Court sigils on her wrists have been burned away.",{"Take her aboard","Leave her"}},
 {"Back-Alley Surgeon","A lantern-lit clinic ship with no registry. The surgeon smiles with too many teeth. \"Upgrades, captain? Cash only. No questions.\"",{"Buy an implant (120 cr)","Leave quickly"}},
};
static string Resolve(int id,int ch){
  auto dmg=[&](int v){ pc.hp=std::max(1,pc.hp-v); return " You lose "+std::to_string(v)+" HP."; };
  auto give=[&](int tier){ Inst it; for(int t=0;t<20;t++){ it=RandomLoot(tier,rng.range(0,2)); if(ITEMS[it.id].kind!=IK_AMMO) break; } if(!PackAdd(it)) pc.stash.push_back(it); return " You gain: "+ITEMS[it.id].name+"."; };
  switch(id){
    case 0: if(ch==0){ int r=rng.range(1,100); if(r<=50) return "Inside: a dead Talon officer and a sealed kit."+give(pc.sector+1); if(r<=80) return "A Bloomed bursts out clawing, crystals and all!"+dmg(8)+" You space it."; pc.credits+=60; return "A terrified survivor. You drop her at the next Spire Block. +60 credits."; } return "You let the pod tumble on.";
    case 1: if(ch==0){ if(pc.credits<60) return "You can't afford it. They shoot your engines for fun."+dmg(10); pc.credits-=60; return "You pay. They bow, mockingly, and peel away."; }
            if(ch==1){ if(rng.chance(50)){ pc.fuel=std::max(0,pc.fuel-1); return "You burn hard and escape, but it costs fuel."+dmg(6); } return "They lose interest. Lucky."; }
            pc.credits+=100; return "Their champion lasts eleven seconds against Legion drill. The Triad pays you 100 credits to forget their faces.";
    case 2: if(ch==0){ pc.bonus[ST_PSI]+=3; Recalc(); return "Raw magic floods you. You understand things you shouldn't. Permanent +3 Essence."+dmg(6)+give(2); } return "You tear out the wiring. Quiet. It feels like grief.";
    case 3: if(ch==0){ pc.fuel++; if(rng.chance(50)){ pc.ammo+=25; return "You drain its tanks (+1 fuel) and find loose ammo (+25 rounds)."; } return "You drain its tanks. +1 fuel."; } return "You leave it to rust.";
    case 4: if(ch==0){ if(rng.chance(60)){ PackAdd(MakeInst(FindItem("Med-Patch"),2)); PackAdd(MakeInst(FindItem("Trauma Kit"))); return "A dead Legion hospital ship. You take its supplies: 2 Med-Patches, 1 Trauma Kit."; } return "A Ward Wisp was waiting in the wreck. It fires before you crack it."+dmg(10); } return "You leave the past alone.";
    case 5: if(ch==0){ if(pc.fuel<1) return "You have no fuel to give. They understand."; pc.fuel--; string r=" They press a gift into your hands."+give(2); if(RACES[pc.race].name=="Paleborn") { pc.fuel++; r+=" A Paleborn elder recognises your pen-brand and refuels you."; } return "They weep and thank you."+r; }
            if(ch==1) return "You close the channel. Their shuttle drifts on.";
            pc.credits+=120; return "You sell them out. A Court ward-ship pays 120 credits. You don't sleep well.";
    case 6: if(ch==0){ if(pc.credits<60) return "Not enough credits."; pc.credits-=60; pc.fuel+=2; return "Two fuel cells, Gwantso-sealed."; }
            if(ch==1){ if(pc.credits<50) return "Not enough credits."; pc.credits-=50; pc.ammo+=40; return "Forty rounds of good Gwantso brass."; } return "The barge rumbles off.";
    case 7: if(ch==0) return "The sigils scorch the hull."+dmg(8); if(pc.fuel>0){ pc.fuel--; return "The detour costs a fuel cell."; } return "No fuel to detour. You push through."+dmg(8);
    case 8: if(ch==0){ pc.bonus[ST_HP]-=4; Recalc(); return "Your own corpse is wearing an Imperial Relic. You take it. Something in you is less, afterwards. -4 max HP permanently."+give(4); } return "You burn the wreck. Some futures should stay buried.";
    case 9: if(ch==0){ GainXP(45); return "She talks of the Thousand-Year Court all the way to the next node. You learn a lot. +45 XP."; } return "You leave her drifting.";
    case 10: if(ch==0){ if(pc.credits<120) return "\"No cash, no cutting.\""; pc.credits-=120;
               Inst it; for(int t=0;t<40;t++){ int id=TIERS[std::min(4,pc.sector+1)][rng.next()%TIERS[std::min(4,pc.sector+1)].size()]; if(ITEMS[id].kind==IK_IMPLANT||ITEMS[id].kind==IK_CYBER){ it=MakeInst(id); break; } }
               if(it.id<0) return "The surgeon shrugs. Out of stock. Refund."; if(!PackAdd(it)) pc.stash.push_back(it); return "Fresh from the vat: "+ITEMS[it.id].name+"."; }
             return "You leave before anyone offers to remove anything.";
  }
  return "";
}
static bool EvOptOK(int id,int ch){ if(id==1&&ch==2) return RACES[pc.race].name=="Legionary"; return true; }

static void Arrive(){
  Node& n=NODES[pc.node];
  if(n.type==N_TRADER){ gs=GS_SHIP; traderMode=true; RollShop(); OpenTalk(NPC_DUNNA); n.cleared=true; SaveGame(); return; }
  if(n.type==N_BEACON||n.cleared||n.type==N_START){ n.cleared=true; gs=GS_SHIP; SaveGame(); return; }
  gs=GS_BRIEF;
}
static void Jump(int to){
  Node& n=NODES[to];
  if(pc.fuel>0) pc.fuel--; else { pc.hp=std::max(1,pc.hp-pc.maxhp/4); Msg("No fuel. You limp on emergency burners and take damage."); }
  pc.node=to; n.visited=true; pc.hp=std::min(pc.maxhp,pc.hp+pc.maxhp/10);
  rng.seed(n.seed^0xBEEF);
  if(n.type==N_BEACON||(n.type!=N_GATE&&n.type!=N_TRADER&&rng.chance(45))){ evId=rng.range(0,(int)EVENTS.size()-1); evDone=false; evResult=""; gs=GS_EVENT; return; }
  Arrive();
}

// ================================================================ inventory helpers
static int SlotFor(const ItemDef& d){
  switch(d.kind){
    case IK_WEAPON: if(pc.eq[EQ_W1].id<0) return EQ_W1; if(pc.eq[EQ_W2].id<0) return EQ_W2; return pc.aw==0?EQ_W1:EQ_W2;
    case IK_ARMOR: return EQ_ARMOR; case IK_HELM: return EQ_HELM;
    case IK_IMPLANT: if(pc.eq[EQ_IMP1].id<0) return EQ_IMP1; if(pc.eq[EQ_IMP2].id<0) return EQ_IMP2; return EQ_IMP1;
    case IK_CYBER: return EQ_CARM+std::max(0,std::min(3,d.cslot));
    case IK_TRINKET: if(pc.eq[EQ_TR1].id<0) return EQ_TR1; if(pc.eq[EQ_TR2].id<0) return EQ_TR2; return EQ_TR1;
  }
  return -1;
}
[[maybe_unused]] static void Equip(int i){
  if(i<0||i>=(int)pc.pack.size()) return; const ItemDef& d=ITEMS[pc.pack[i].id]; int s=SlotFor(d); if(s<0) return;
  if(gs==GS_MISSION){ if(U[0].ap<2){ Log("Need 2 AP to change gear.",P::acc); return; } U[0].ap-=2; }
  Inst old=pc.eq[s]; pc.eq[s]=pc.pack[i]; if(old.id>=0) pc.pack[i]=old; else pc.pack.erase(pc.pack.begin()+i);
  Recalc(); if(gs==GS_MISSION){ ComputeFOV(); Log("Equipped "+d.name+".",P::dim); }
}
[[maybe_unused]] static void Unequip(int s){
  if(pc.eq[s].id<0) return; if((int)pc.pack.size()>=PACK_MAX){ Log("Backpack full.",P::acc); Msg("Backpack full."); return; }
  pc.pack.push_back(pc.eq[s]); pc.eq[s]=Inst(); Recalc();
}

// ================================================================ drawing helpers
static void Stars(float spd){
  for(auto& s:STARS){ s.x-=s.s*spd*GetFrameTime(); if(s.x<0){ s.x+=VW; s.y=(float)frng.range(0,VH); }
    unsigned char b=(unsigned char)(s.b*(0.7f+0.3f*sinf(T*2+s.y))); DrawPixel((int)s.x,(int)s.y,{b,b,(unsigned char)std::min(255,b+20),255});
    if(s.s>30) DrawPixel((int)s.x+1,(int)s.y,{b,b,b,120}); }
}
static void Title(const string& s,float x,float y,int size=20){ Tx(s,x+1,y+1,BLACK,size); Tx(s,x,y,P::ink,size); }
static void ItemRow(const Inst& it,float x,float y,float w,bool hl,const string& right=""){
  const ItemDef& d=ITEMS[it.id];
  if(hl) DrawRectangle((int)x,(int)y,(int)w,17,P::panel2);
  DrawSpr(d.icon,x+1,y+0.5f,WHITE);
  string nm=d.name; while(TW(nm)>w-26-TW(right)&&nm.size()>4) nm=nm.substr(0,nm.size()-2); if(nm!=d.name) nm+=".";
  Tx(nm,x+20,y+4,TierColor(d.tier));
  string r=right; if(it.n>1) r="x"+std::to_string(it.n)+(r.empty()?"":"  "+r);
  if(!r.empty()) Tx(r,x+w-TW(r)-3,y+4,P::dim);
}
static const char* TIER_NAME[5]={"Common","Uncommon","Rare","Epic","Legendary"};
static void Tooltip(const Inst& it){
  if(it.id<0||it.id>=(int)ITEMS.size()) return;
  const ItemDef& d=ITEMS[it.id];
  string st=ItemStatText(d); int w=210;
  int lines=1; for(char c:st) if(c=='\n') lines++;
  int h=30+lines*11+ (int)(d.desc.size()/34+1)*11+14;
  float x=MV.x+14, y=MV.y+6; if(x+w>VW-4) x=MV.x-w-8; if(y+h>VH-4) y=VH-4-h; if(y<4) y=4;
  PanelR({x,y,(float)w,(float)h},{14,15,18,245},TierColor(d.tier));
  Tx(d.name,x+6,y+5,TierColor(d.tier));
  Tx(string(TIER_NAME[d.tier])+" "+IK_NAME[d.kind],x+6,y+16,P::faint);
  int yy=(int)y+30; yy+=TxWrap(st,x+6,(float)yy,w-12,P::ink);
  yy+=TxWrap(d.desc,x+6,(float)yy,w-12,P::dim);
  Tx("Value "+std::to_string(d.value)+" cr",x+6,(float)yy+2,P::gold);
}
static void Tri2(Vector2 a,Vector2 b,Vector2 c,Color k); static float H1(int i); static Color Sh(Color c,float k);
// the Grey Mare's white mare-head emblem (painted by hand, slightly crooked)
static void MareHead(float x,float y,float s,Color c){
  auto P_=[&](float u,float v){ return Vector2{x+u*s,y+v*s}; };
  Tri2(P_(0,0),P_(0.18f,0.22f),P_(-0.12f,0.3f),c);            // ear
  Tri2(P_(-0.12f,0.3f),P_(0.18f,0.22f),P_(0.62f,0.5f),c);     // brow to nose
  Tri2(P_(-0.12f,0.3f),P_(0.62f,0.5f),P_(0.58f,0.68f),c);     // muzzle
  Tri2(P_(-0.12f,0.3f),P_(0.58f,0.68f),P_(0.3f,0.62f),c);     // jaw
  Tri2(P_(-0.12f,0.3f),P_(0.3f,0.62f),P_(0.12f,1.0f),c);      // throat
  Tri2(P_(-0.12f,0.3f),P_(0.12f,1.0f),P_(-0.3f,1.0f),c);      // neck
  Tri2(P_(-0.12f,0.3f),P_(-0.3f,1.0f),P_(-0.26f,0.42f),c);    // mane
  DrawCircle((int)(x+0.2f*s),(int)(y+0.38f*s),std::max(1.f,s*0.04f),{30,30,34,255});
}
static void HullArt(float x,float y,float w,float h,bool interior){
  // the Grey Mare: an unregistered salvage cutter, nose to the right
  Color hull{78,80,86,255}, dark{36,37,42,255}, light{120,122,128,255};
  for(int i=0;i<3;i++){ float ey=y+h*(0.33f+i*0.13f); float f=0.6f+0.4f*sinf(T*12+i);
    DrawRectangle((int)(x-10*f),(int)ey,(int)(10*f),(int)(h*0.07f),ColorAlpha(P::shock,0.8f)); DrawRectangle((int)(x-20*f),(int)ey+2,(int)(10*f),(int)(h*0.07f)-4,ColorAlpha(P::shock,0.3f)); }
  DrawRectangle((int)x,(int)(y+h*0.28f),(int)(w*0.1f),(int)(h*0.44f),dark);
  DrawRectangle((int)(x+w*0.08f),(int)(y+h*0.18f),(int)(w*0.74f),(int)(h*0.64f),hull);
  Tri2({x+w*0.82f,y+h*0.18f},{x+w*0.82f,y+h*0.82f},{x+w,y+h*0.56f},hull);
  Tri2({x+w*0.82f,y+h*0.18f},{x+w,y+h*0.56f},{x+w*0.93f,y+h*0.4f},light);
  // dorsal fin and ventral keel
  Tri2({x+w*0.2f,y+h*0.18f},{x+w*0.46f,y+h*0.18f},{x+w*0.26f,y},dark);
  DrawRectangle((int)(x+w*0.22f),(int)(y+h*0.82f),(int)(w*0.4f),(int)(h*0.1f),dark);
  DrawRectangle((int)(x+w*0.08f),(int)(y+h*0.18f),(int)(w*0.74f),2,light);
  for(float sx=x+w*0.14f;sx<x+w*0.8f;sx+=w*0.07f) DrawLine((int)sx,(int)(y+h*0.2f),(int)sx,(int)(y+h*0.8f),Sh(hull,0.8f));
  DrawLine((int)(x+w*0.08f),(int)(y+h*0.5f),(int)(x+w*0.82f),(int)(y+h*0.5f),Sh(hull,0.85f));
  if(!interior){
    // warm portholes, the painted mare, the name, and the Talons' claw marks on the nose
    for(int i=0;i<9;i++){ float px=x+w*(0.14f+i*0.045f); DrawRectangle((int)px,(int)(y+h*0.3f),3,3,{20,20,24,255}); if(H1(i*7)<0.7f) DrawRectangle((int)px+1,(int)(y+h*0.3f)+1,1,1,{255,200,120,255}); }
    MareHead(x+w*0.6f,y+h*0.24f,h*0.4f,{226,222,210,255});
    Tx("GREY MARE",x+w*0.16f,y+h*0.6f,{214,208,192,255},std::max(10,(int)(h*0.1f)));
    for(int i=0;i<3;i++) DrawLineEx({x+w*(0.86f+i*0.03f),y+h*0.34f},{x+w*(0.83f+i*0.03f),y+h*0.7f},std::max(1.f,h*0.025f),{170,40,34,255});
    float sw=sinf(T*1.6f)*h*0.04f; float lx=x+w*0.42f, ly=y+h*0.92f;
    DrawLine((int)lx,(int)ly,(int)(lx+sw),(int)(ly+h*0.1f),{40,30,30,255});
    DrawCircleGradient((int)(lx+sw),(int)(ly+h*0.15f),h*0.14f,ColorAlpha({255,80,40,255},0.35f),BLANK);
    DrawEllipse((int)(lx+sw),(int)(ly+h*0.15f),(int)std::max(2.f,h*0.04f),(int)std::max(3.f,h*0.06f),{220,50,36,255});
  }
}

// ================================================================ screens: menu
static void ScreenMenu(){
  SceneSpires(T);
  // the Grey Mare slips out between the Spires
  { float lt=fmodf(T,46.f); float x=-180+lt*18, y=148-lt*1.6f; HullArt(x,y,120,48,false); }
  DrawRectangleGradientH(0,0,300,VH,ColorAlpha({6,5,10,255},0.75f),BLANK);
  LaurelLogo(150,44,T);
  Tx("A tactical salvage roguelike of the Spires",44,104,{214,196,160,255});
  Tx("Sixty years after the Unmaking",44,116,ColorAlpha(P::dim,0.9f));
  float y=144; bool has=SaveExists();
  if(Btn({40,y,170,22},"New captain")){ gs=GS_CREATE; } y+=28;
  if(Btn({40,y,170,22},"Continue",has)){ if(LoadGame()){ gs=GS_SHIP; Msg("Welcome back, Captain."); } } y+=28;
  if(Btn({40,y,170,22},"Codex")){ gs=GS_CODEX; codexScroll=0; codexReturn=GS_MENU; } y+=28;
  if(Btn({40,y,170,22},"Watch trailer")) wantTrailer=true; y+=28;
  if(Btn({40,y,170,22},"Quit")){ CloseWindow(); exit(0); }
  // the lore, one paragraph at a time, like a ticker under the lanterns
  vector<string> paras; { string L=LORE_MAIN; size_t i=0; while(i<L.size()){ size_t k=L.find("\n\n",i); paras.push_back(L.substr(i,k==string::npos?string::npos:k-i)); if(k==string::npos) break; i=k+2; } }
  int pi=((int)(T/9.f))%std::max(1,(int)paras.size()); float ph=fmodf(T,9.f); float a=std::min(1.f,std::min(ph/0.6f,(9.f-ph)/0.6f));
  Rectangle lr{248,258,380,88}; PanelR(lr,ColorAlpha({12,10,16,255},0.86f),{74,64,52,255});
  TxWrap(paras[pi],lr.x+10,lr.y+9,(int)lr.width-20,ColorAlpha({206,198,182,255},a),11);
  for(int i=0;i<(int)paras.size();i++) DrawRectangle((int)(lr.x+lr.width-12-((int)paras.size()-1-i)*7),(int)(lr.y+lr.height-7),4,2,i==pi?Color{255,70,170,255}:Color{80,70,60,255});
  DrawRectangle(36,290,178,28,ColorAlpha({6,5,10,255},0.8f));
  Tx(std::to_string(ITEMS.size())+" items  /  6 races",42,294,P::dim); Tx("5 classes, 10 subclasses",42,306,P::dim);
}

// ================================================================ create
static void ScreenCreate(){
  SceneSpires(T*0.5f,0.62f);
  Title("NEW CAPTAIN",16,10,20);
  hoverInfo=-1;
  Tx("RACE",16,38,P::acc);
  for(int i=0;i<(int)RACES.size();i++){ Rectangle r{16,50.f+i*22,140,19}; if(Hover(r)) hoverInfo=i; if(Btn(r,RACES[i].name,true)) crRace=i; if(crRace==i) DrawRectangleLinesEx(r,1,P::acc); }
  Tx("CLASS",164,38,P::acc);
  for(int i=0;i<(int)CLASSES.size();i++){ Rectangle r{164,50.f+i*22,140,19}; if(Hover(r)) hoverInfo=100+i; if(Btn(r,CLASSES[i].name,true,CLASSES[i].col)) { crCls=i; crSub=0; } if(crCls==i) DrawRectangleLinesEx(r,1,CLASSES[i].col); }
  Tx("SUBCLASS",312,38,P::acc);
  for(int i=0;i<2;i++){ Rectangle r{312,50.f+i*22,140,19}; if(Hover(r)) hoverInfo=200+i; if(Btn(r,CLASSES[crCls].sub[i].name,true,CLASSES[crCls].col)) crSub=i; if(crSub==i) DrawRectangleLinesEx(r,1,CLASSES[crCls].col); }
  Tx("NAME",312,102,P::acc);
  Rectangle nr{312,114,140,19}; PanelR(nr,P::panel,nameActive?P::acc:P::line); Tx(crName+(nameActive&&fmodf(T,1)<0.5f?"_":""),316,119,P::ink);
  if(LCLK&&Hover(nr)){ nameActive=true; EatClick(); } else if(LCLK) nameActive=false;
  if(nameActive){ int c; while((c=GetCharPressed())>0) if(c>=32&&c<127&&crName.size()<18) crName+=(char)c; if(IsKeyPressed(KEY_BACKSPACE)&&!crName.empty()) crName.pop_back(); }
  if(Btn({312,138,140,19},"Random name")){ static const char* F[]={"Vesk","Ilsa","Doran","Mira","Kett","Oren","Sable","Tamsin","Quill","Hask","Juno","Bram","Nyx","Corvin","Ash"}; static const char* L[]={"Halloran","Voss","Marrow","Kade","Tull","Ironbelly","Ninefingers","Reyes","Okonkwo","Varga","Sato","Blackwell","Duskmere"};
    crName=string(F[frng.range(0,14)])+" "+L[frng.range(0,12)]; }
  // preview
  PanelR({460,38,168,184});
  pc=Player(); pc.race=crRace; pc.cls=crCls; pc.sub=crSub; Recalc();
  int spr=RACES[crRace].sprite;
  DrawRectangle(504,52,80,80,{16,17,20,255});
  (void)spr; DrawPerson(RaceLook(crRace),508,58,CLASSES[crCls].col,false,3,sinf(T*2.2f)>0.3f?1:0);
  const int show[]={ST_HP,ST_AP,ST_ACC,ST_DODGE,ST_ARMOR,ST_MDMG,ST_RDMG,ST_HACK,ST_PSI,ST_STEALTH};
  for(int i=0;i<10;i++){ float yy=142.f+(i%5)*15; float xx=i<5?468:548; static const char* SN[ST_COUNT]={"HP","AP","Accuracy","Dodge","Armor","Melee","Ranged","Crit","Sight","Stealth","Hacking","Healing","rFire","rToxin","rShock","Essence"}; Tx(SN[show[i]],xx,yy,P::dim); string v=std::to_string(pc.st[show[i]])+(STAT_ISPCT[show[i]]?"%":""); Tx(v,xx+74-TW(v),yy,P::ink); }
  // description
  PanelR({16,230,612,96});
  string t1,t2,t3; int info=hoverInfo;
  if(info<0) info=0;
  if(info<100){ const RaceDef& r=RACES[hoverInfo>=0?info:crRace]; t1=r.name+"  -  "+r.tag; t2=r.lore; t3=r.trait; }
  else if(info<200){ const ClassDef& c=CLASSES[info-100]; t1=c.name+"  -  "+c.tag; t2=c.lore+"  Skill: "+SKILLS[c.skill].name+" - "+SKILLS[c.skill].desc; t3="Subclasses: "+c.sub[0].name+", "+c.sub[1].name; }
  else { const SubDef& s=CLASSES[crCls].sub[info-200]; t1=s.name; t2=s.desc; t3=string("Skill: ")+SKILLS[s.skill].name+" - "+SKILLS[s.skill].desc+(s.perk?string("  Perk: ")+PERKS[s.perk].name:""); }
  Tx(t1,24,238,P::gold); int h=TxWrap(t2,24,252,596,P::ink); TxWrap(t3,24,256.f+h,596,P::toxic);
  if(Btn({500,334,128,22},"Launch")){ NewRun(); }
  if(Btn({16,334,90,22},"Back")) gs=GS_MENU;
}

// ================================================================ codex
static void ScreenCodex(){
  SceneSpires(T*0.5f,0.66f);
  Title("CODEX",16,10,20);
  const char* tabs[]={"Lore","Races","Classes","Items","Bestiary","Perks"};
  for(int i=0;i<6;i++){ if(Btn({120.f+i*76,10,72,18},tabs[i])) { codexTab=i; codexScroll=0; } if(codexTab==i) DrawRectangle(120+i*76,27,72,2,P::acc); }
  if(Btn({560,334,68,20},"Back")||IsKeyPressed(KEY_ESCAPE)) gs=codexReturn;
  codexScroll=std::max(0,codexScroll-(int)WHEEL*3);
  PanelR({12,36,616,292});
  if(codexTab==0){ TxWrap(LORE_MAIN,24,48,590,P::ink,12); }
  if(codexTab==1){ int y=44-codexScroll*4; for(auto& r:RACES){ DrawPerson(RaceLook((int)(&r-&RACES[0])),14,(float)y-12,{170,170,180,255},false,2); Tx(r.name+"  -  "+r.tag,60,(float)y+2,P::gold); int h=TxWrap(r.lore,60,(float)y+14,560,P::ink); h+=TxWrap(r.trait,60,(float)y+16+h,560,P::toxic); y+=std::max(36,h+24); } }
  if(codexTab==2){ int y=44-codexScroll*4; for(auto& c:CLASSES){ Tx(c.name+"  -  "+c.tag,24,(float)y,c.col); int h=TxWrap(c.lore,24,(float)y+12,590,P::ink);
      y+=h+14; Tx(string("Skill: ")+SKILLS[c.skill].name+" - "+SKILLS[c.skill].desc,30,(float)y,P::dim); y+=12;
      for(int s=0;s<2;s++){ Tx(c.sub[s].name+": "+c.sub[s].desc,30,(float)y,P::ink); y+=11; Tx(string("   ")+SKILLS[c.sub[s].skill].name+" - "+SKILLS[c.sub[s].skill].desc,30,(float)y,P::faint); y+=12; } y+=8; } }
  if(codexTab==3){
    const char* fl[]={"All","Weapons","Armor","Helmets","Implants","Trinkets","Consumables"};
    for(int i=0;i<7;i++){ if(Btn({20.f+i*84,42,80,16},fl[i])){ codexFilter=i-1; codexScroll=0; } if(codexFilter==i-1) DrawRectangle(20+i*84,57,80,2,P::acc); }
    vector<int> list; for(auto& d:ITEMS){ bool ok= codexFilter<0 || (codexFilter<5 && d.kind==codexFilter) || (codexFilter==5 && d.kind>=IK_MED); if(ok) list.push_back(d.id); }
    Tx(std::to_string(list.size())+" of "+std::to_string(ITEMS.size())+" catalogued items. Hover for details, scroll to browse.",20,64,P::dim);
    int cols=3, rows=14; codexScroll=std::min(codexScroll,std::max(0,(int)list.size()/cols-rows+1));
    int hov=-1;
    for(int r=0;r<rows;r++) for(int c=0;c<cols;c++){ size_t k=(size_t)(codexScroll+r)*cols+c; if(k>=list.size()) break;
      Rectangle rr{20.f+c*202,78.f+r*17.5f,198,17}; bool h=Hover(rr); if(h) hov=list[k]; ItemRow(MakeInst(list[k]),rr.x,rr.y,rr.width,h); }
    if(hov>=0) Tooltip(MakeInst(hov));
  }
  if(codexTab==4){ int y=44-codexScroll*4; for(int i=0;i<E_DECOY;i++){ const EnemyDef& e=ENEMIES[i]; if(EnemyLook(i)>=0) DrawPerson(EnemyLook(i),14,(float)y-12,WHITE,false,2); else DrawSpr(e.sprite,20,(float)y,WHITE,false,2);
      Tx(e.name+"  ("+FACTION_NAME[e.faction]+")",60,(float)y+2,(e.flags&EF_BOSS)?P::gold:P::acc);
      Tx("HP "+std::to_string(e.hp)+"  AP "+std::to_string(e.ap)+"  Armor "+std::to_string(e.armor)+"  "+(e.melee?"Melee":"Range "+std::to_string(e.range))+"  "+DT_NAME[e.dt]+" "+std::to_string(e.dmin)+"-"+std::to_string(e.dmax),60,(float)y+14,P::dim);
      Tx(e.desc,60,(float)y+25,P::ink); y+=40; } }
  if(codexTab==5){ int y=44-codexScroll*4; for(int i=1;i<P_COUNT;i++){ Tx(PERKS[i].name,24,(float)y,P::psi); Tx(PERKS[i].desc,140,(float)y,P::ink); y+=13; }
    Tx("Perks come from races, subclasses, and items: weapons, armor, implants, Imperial Relics, Grafts and Sigils.",24,(float)y+6,P::dim); }
}

// ================================================================ ship hub (3/4 cutaway scene)
static Color Sh(Color c,float k){ auto f=[&](unsigned char v){ return (unsigned char)std::max(0.f,std::min(255.f,v*k)); }; return {f(c.r),f(c.g),f(c.b),c.a}; }
static Color Mix(Color a,Color b,float t){ t=std::max(0.f,std::min(1.f,t)); return {(unsigned char)(a.r+(b.r-a.r)*t),(unsigned char)(a.g+(b.g-a.g)*t),(unsigned char)(a.b+(b.b-a.b)*t),(unsigned char)(a.a+(b.a-a.a)*t)}; }
static Vector2 V(float x,float y){ return {x,y}; }
static Vector2 operator+(Vector2 a,Vector2 b){ return {a.x+b.x,a.y+b.y}; }
static Vector2 operator*(Vector2 a,float k){ return {a.x*k,a.y*k}; }
template<class F> static void ScanPoly(const vector<Vector2>& p,F col){
  float y0=1e9f,y1=-1e9f; for(auto& v:p){ y0=std::min(y0,v.y); y1=std::max(y1,v.y); }
  for(int y=(int)floorf(y0); y<(int)ceilf(y1); y++){ float yc=y+0.5f; float xs[32]; int n=0;
    for(size_t i=0;i<p.size()&&n<32;i++){ Vector2 a=p[i], b=p[(i+1)%p.size()]; if((a.y<=yc&&b.y>yc)||(b.y<=yc&&a.y>yc)) xs[n++]=a.x+(yc-a.y)/(b.y-a.y)*(b.x-a.x); }
    std::sort(xs,xs+n); for(int k=0;k+1<n;k+=2){ int xa=(int)roundf(xs[k]), xb=(int)roundf(xs[k+1]); if(xb>xa) col(y,xa,xb); } } }
static void FillPoly(const vector<Vector2>& p,Color c){ ScanPoly(p,[&](int y,int a,int b){ DrawRectangle(a,y,b-a,1,c); }); }
static void Tri2(Vector2 a,Vector2 b,Vector2 c,Color k){ DrawTriangle(a,b,c,k); DrawTriangle(a,c,b,k); }
static float H1(int i){ uint32_t h=(uint32_t)i*2654435761u; h^=h>>15; h*=2246822519u; h^=h>>13; return (h&0xffff)/65535.f; }

// hull geometry: front face outline (clockwise) and extrusion depth
static const vector<Vector2> HULL={{70,140},{120,124},{200,124},{214,112},{452,112},{470,124},{520,124},{600,170},{622,196},{600,218},{520,274},{120,274},{70,258}};
static const Vector2 HD{30,-26};
static const Vector2 RD{14,-12};   // room depth

static void Planet(){
  // Capitolis below: grey-blue world, the Pale's ash scar, the night side glittering with Spire lights
  float cx=96,cy=338,r=128;
  DrawCircleGradient((int)cx,(int)cy,r+16,ColorAlpha({90,120,200,255},0.14f),BLANK);
  for(int y=(int)(cy-r); y<(int)(cy+r); y++){ float dy=y+0.5f-cy; float hw=sqrtf(std::max(0.f,r*r-dy*dy)); int xa=(int)(cx-hw), xb=(int)(cx+hw);
    for(int x=xa;x<xb;x+=1){ float dx=x+0.5f-cx; float l=(dx*0.6f-dy*0.8f)/r; // -1..1
      uint32_t h=Hash((uint32_t)(x/4+900),(uint32_t)(y/3)); Color base= h%4==0? Color{74,80,96,255} : Color{54,60,78,255};
      float pd=sqrtf((dx-40)*(dx-40)+(dy+70)*(dy+70)); if(pd<46+(h%7)) base= h%3?Color{156,150,126,255}:Color{132,128,108,255}; // the Pale
      float k= l>0.25f?1.f: l>-0.15f?0.72f: l>-0.5f?0.48f:0.26f;
      if(fabsf(l-0.25f)<0.06f&&((x+y)&1)) k=0.72f; if(fabsf(l+0.15f)<0.06f&&((x+y)&1)) k=0.48f; if(fabsf(l+0.5f)<0.06f&&((x+y)&1)) k=0.26f;
      Color c=Sh(base,k);
      if(l<-0.2f&&h%9==0){ uint32_t g=h>>8; c= g%7==0? Color{255,80,170,255} : g%5==0? Color{80,220,255,255} : Color{255,196,120,255}; c=Sh(c,0.55f+0.3f*sinf(T*1.7f+(float)(g%13))); }
      DrawPixel(x,y,c); } }
  DrawRing({cx,cy},r,r+2,200,360,48,ColorAlpha({140,170,230,255},0.25f));
  // the Spires break the limb; Spire One wears the Crown
  for(int i=0;i<7;i++){ float a=(-62.f+i*9.f)*DEG2RAD; float lx=cx+cosf(a)*r, ly=cy+sinf(a)*r; float hh= i==3?30.f:8+H1(i+40)*10;
    Vector2 out{cosf(a),sinf(a)}; DrawLineEx({lx-out.x*2,ly-out.y*2},{lx+out.x*hh,ly+out.y*hh},i==3?3.f:1.5f,{44,48,62,255});
    if(i==3){ Vector2 t{lx+out.x*hh,ly+out.y*hh}; DrawCircleGradient((int)t.x,(int)t.y,14,ColorAlpha({200,255,230,255},0.4f+0.1f*sinf(T*1.3f)),BLANK); DrawRectangle((int)t.x-1,(int)t.y-1,3,3,{230,250,240,255}); }
    else if(H1(i)>0.4f) DrawPixel((int)(lx+out.x*hh),(int)(ly+out.y*hh),{255,120,90,255}); }
  // Lucina, the green moon, and its glowing scar
  DrawCircleGradient(566,58,22,ColorAlpha({100,230,150,255},0.18f),BLANK);
  DrawCircle(566,58,9,{40,90,56,255}); DrawCircle(568,56,7,{70,140,84,255}); DrawCircle(565,59,2,{150,110,200,255}); DrawCircle(570,54,2,{110,190,120,255});
  DrawPixel(567,57,ColorAlpha({220,255,230,255},0.6f+0.4f*sinf(T*1.7f)));
}

static void Engines(){
  float cy[3]={162,199,236};
  for(int k=0;k<3;k++){ float c=cy[k]; float f=0.85f+0.15f*sinf(T*31+k*2.1f)+0.05f*sinf(T*7+k);
    // plume
    for(int l=5;l>=0;l--){ float len=(18+l*9)*f, w=4+l*2.2f; Color col=Mix({255,250,230,255},{40,140,255,255},l/5.f); col.a=(unsigned char)(200-l*30);
      Tri2({44,c-w},{44,c+w},{44-len,c},col); }
    DrawCircleGradient(40,(int)c,22*f,ColorAlpha({80,170,255,255},0.35f),ColorAlpha({80,170,255,255},0));
    // bell
    FillPoly({{72,c-11},{72,c+11},{46,c+16},{46,c-16}},{46,49,58,255});
    FillPoly({{72,c-11},{72,c-4},{46,c-6},{46,c-16}},{70,74,86,255});
    for(int i=0;i<3;i++) DrawLine(68-i*8,(int)c-12+i,68-i*8,(int)c+12-i,{30,32,38,255});
    DrawEllipse(46,(int)c,4,15,{20,24,34,255}); DrawEllipse(46,(int)c,2,12,Mix({120,200,255,255},WHITE,f-0.8f));
  }
}

static void HullBody(){
  Vector2 L{-0.45f,-0.89f}; Vector2 ctr{346,196};
  // extruded top faces (only those facing the camera)
  for(size_t i=0;i<HULL.size();i++){ Vector2 a=HULL[i], b=HULL[(i+1)%HULL.size()]; Vector2 e{b.x-a.x,b.y-a.y}; float len=sqrtf(e.x*e.x+e.y*e.y); Vector2 n{e.y/len,-e.x/len};
    Vector2 m{(a.x+b.x)/2-ctr.x,(a.y+b.y)/2-ctr.y}; if(n.x*m.x+n.y*m.y<0){ n.x=-n.x; n.y=-n.y; }
    if(n.x*HD.x+n.y*HD.y<=0) continue;
    float lit=0.62f+0.45f*std::max(0.f,n.x*L.x+n.y*L.y); Color c=Sh({112,118,132,255},lit);
    FillPoly({a,b,b+HD,a+HD},c);
    for(int k=1;k<3;k++) DrawLineV(a+HD*(k/3.f),b+HD*(k/3.f),Sh(c,0.86f));
    DrawLineV(a+HD,b+HD,Sh(c,1.25f)); DrawLineV(a,b,Sh(c,1.15f)); }
  // front face: vertical light gradient, plate seams, rivets, accent stripe
  ScanPoly(HULL,[&](int y,int a,int b){
    float t=(y-112)/(274-112.f); Color base=Mix({92,98,112,255},{36,39,48,255},t*t*0.6f+t*0.4f);
    int ry=(y-112)%14, band=(y-112)/14;
    if(ry==0){ DrawRectangle(a,y,b-a,1,Sh(base,0.58f)); return; }
    DrawRectangle(a,y,b-a,1,base);
    int off=(band%2)*22; for(int x=((a+off)/44+1)*44-off; x<b; x+=44) DrawPixel(x,y,Sh(base,0.66f));
    if(ry==2) for(int x=a+4;x<b-3;x+=8) DrawPixel(x,y,Sh(base,1.35f));
    if(ry==1) DrawRectangle(a,y,b-a,1,Sh(base,1.12f));
    if(y>=259&&y<=261) DrawRectangle(a+6,y,b-a-12,1,y==259?P::acc:Sh(P::acc,0.55f));
    if(y>=264&&y<=266) for(int x=a+10;x<b-10;x+=6) DrawRectangle(x,y,3,1,(x/6)%2?Color{200,170,40,255}:Color{30,30,30,255});
  });
  for(size_t i=0;i<HULL.size();i++) DrawLineV(HULL[i],HULL[(i+1)%HULL.size()],{18,20,24,255});
  // nose windshield
  vector<Vector2> glass={{566,160},{598,178},{598,206},{566,222}};
  ScanPoly(glass,[&](int y,int a,int b){ float t=(y-160)/62.f; DrawRectangle(a,y,b-a,1,Mix({40,110,140,255},{10,30,44,255},t)); });
  DrawLine(572,168,590,200,ColorAlpha(WHITE,0.35f)); DrawLine(576,166,594,198,ColorAlpha(WHITE,0.15f));
  for(size_t i=0;i<glass.size();i++) DrawLineV(glass[i],glass[(i+1)%glass.size()],{20,22,26,255});
  // superstructure stencil
  // hand-painted name, the mare, and the Talons' claw marks: no registry number, she isn't on anyone's books
  MareHead(230,112,13,{214,210,198,255});
  Tx("GREY MARE",250,115,{204,198,184,255});
  for(int i=0;i<3;i++) DrawLineEx({532+i*7.f,234},{526+i*7.f,254},2,{150,36,30,255});
  { float sw=sinf(T*1.5f)*1.5f; for(int k=0;k<4;k++){ float lx=170+k*96+sw, ly=279; DrawLine((int)(lx-sw),274,(int)lx,(int)ly,{50,40,40,255});
      DrawCircleGradient((int)lx,(int)ly+4,9,ColorAlpha({255,80,40,255},0.3f+0.05f*sinf(T*4+k)),BLANK);
      DrawRectangle((int)lx-2,(int)ly,5,7,{210,46,34,255}); DrawRectangle((int)lx-2,(int)ly,5,1,{60,24,20,255}); DrawRectangle((int)lx-2,(int)ly+6,5,1,{60,24,20,255}); DrawPixel((int)lx,(int)ly+3,{255,170,110,255}); } }
  // portholes along the upper band
  for(int x=158;x<=460;x+=20){ bool on=H1(x)<0.75f; DrawRectangle(x,126,3,3,{16,18,22,255}); if(on) DrawRectangle(x+1,127,1,1,Mix({255,200,120,255},{255,240,200,255},0.5f+0.5f*sinf(T*0.7f+x))); }
  // deck slab between decks
  DrawRectangle(144,190,324,6,{30,32,38,255}); for(int x=146;x<466;x+=12) DrawRectangle(x,192,6,2,{58,60,66,255});
  // landing struts
  for(int sx: {150,300,470}){ DrawLine(sx,274,sx-6,286,{40,42,48,255}); DrawLine(sx+1,274,sx-5,286,{70,74,84,255}); DrawRectangle(sx-12,286,14,3,{50,52,60,255}); }
}

static void TopDeck(){
  // radiator fins on the aft deck
  for(int i=0;i<6;i++){ float x=128+i*12; Vector2 a{x,124}, b=a+HD*0.85f; DrawLineEx(a+V(0,-1),b+V(0,-7),3,{140,70,52,255}); DrawLineV(a+V(1,-1),b+V(1,-7),{200,110,80,255}); }
  // grille on the superstructure roof
  for(float x=226;x<446;x+=10) DrawLineV({x,112},V(x,112)+HD*0.9f,{86,92,104,255});
  // cargo pods
  FillPoly({{330,108},{372,108},{384,98},{342,98}},{150,110,60,255}); FillPoly({{330,108},{372,108},{372,112},{330,112}},{100,72,40,255});
  // sensor dish (slowly rotating)
  float w=10*fabsf(sinf(T*0.4f))+2; DrawLine(268,104,268,92,{60,64,72,255}); DrawEllipse(268,88,(int)w,7,{170,176,188,255}); DrawEllipse(268,88,(int)std::max(1.f,w-3),4,{120,126,140,255}); DrawPixel(268,88,P::acc);
  // comm mast with blinking beacon
  DrawLine(432,100,432,62,{90,94,104,255}); for(int y=70;y<98;y+=8) DrawLine(428,y,436,y,{80,84,94,255});
  if(fmodf(T,1.4f)<0.18f){ DrawCircleGradient(432,61,8,ColorAlpha(P::blood,0.6f),ColorAlpha(P::blood,0)); DrawRectangle(431,60,3,3,{255,120,110,255}); } else DrawRectangle(431,60,3,3,{90,30,30,255});
  // dorsal turret, sweeping
  DrawEllipse(506,110,12,5,{60,64,74,255}); DrawEllipse(506,108,9,4,{96,102,116,255});
  float a=sinf(T*0.35f)*0.7f-0.3f; DrawLineEx({506,106},{506+cosf(a)*22,106+sinf(a)*9-4},3,{70,74,84,255}); DrawLineEx({506,105},{506+cosf(a)*22,105+sinf(a)*9-4},1,{140,146,160,255});
  // running lights
  bool blink=fmodf(T,1.0f)<0.5f;
  DrawRectangle(620,195,3,3,blink?Color{90,255,140,255}:Color{30,80,40,255}); if(blink) DrawCircleGradient(621,196,7,ColorAlpha(P::good,0.5f),ColorAlpha(P::good,0));
  DrawRectangle(98,128,3,3,!blink?Color{255,80,80,255}:Color{80,30,30,255});
  if(fmodf(T+0.3f,2.2f)<0.07f){ DrawCircleGradient(214,112,10,ColorAlpha(WHITE,0.7f),ColorAlpha(WHITE,0)); DrawCircleGradient(452,112,10,ColorAlpha(WHITE,0.7f),ColorAlpha(WHITE,0)); }
}

struct Room{ const char* name; const char* desc; Rectangle r; Color amb; };

static void RoomShell(const Room& rm,bool hov,bool en){
  float x0=rm.r.x,y0=rm.r.y,x1=x0+rm.r.width,y1=y0+rm.r.height, fy=y1+RD.y, bx=x0+RD.x;
  float lit= en? (hov?1.25f:1.f) : 0.6f;
  Color wall=Sh(Mix({46,50,60,255},rm.amb,0.12f),lit), side=Sh(wall,0.68f), floorc=Sh({58,60,66,255},lit);
  // back wall
  DrawRectangle((int)bx,(int)y0,(int)(x1-bx),(int)(fy-y0),wall);
  DrawRectangle((int)bx,(int)(y0+(fy-y0)*0.62f),(int)(x1-bx),(int)((fy-y0)*0.38f),Sh(wall,0.85f));
  for(float x=bx+16;x<x1;x+=18) DrawLine((int)x,(int)y0,(int)x,(int)fy,Sh(wall,0.8f));
  DrawLine((int)bx,(int)(y0+(fy-y0)*0.62f),(int)x1,(int)(y0+(fy-y0)*0.62f),Sh(wall,1.2f));
  // left wall + floor (oblique)
  FillPoly({{x0,y0},{bx,y0},{bx,fy},{x0,y1}},side);
  FillPoly({{x0,y1},{x1,y1},{x1,fy},{bx,fy}},floorc);
  for(int k=1;k<3;k++){ float yy=fy+k*4, xl=bx-RD.x*(k*4/(-RD.y)); DrawLine((int)xl,(int)yy,(int)x1,(int)yy,Sh(floorc,0.8f)); }
  for(float x=x0+8;x+RD.x<x1;x+=10) DrawLineV({x,y1},{x+RD.x,fy},Sh(floorc,0.8f));
  DrawLine((int)bx,(int)fy,(int)x1,(int)fy,Sh(wall,0.5f));
  // ceiling light + falloff
  Color L=en?rm.amb:Color{60,60,60,255}; float flick= hov?1.f:0.8f;
  DrawRectangle((int)bx+3,(int)y0+1,(int)(x1-bx)-6,2,Mix(L,WHITE,0.4f));
  for(int i=0;i<10;i++) DrawRectangle((int)bx,(int)y0+3+i,(int)(x1-bx),1,ColorAlpha(L,(0.16f-i*0.016f)*flick));
  // ambient occlusion in the upper-left corner
  for(int i=0;i<4;i++){ DrawRectangle((int)bx+i,(int)y0,1,(int)(fy-y0),ColorAlpha(BLACK,0.25f-i*0.06f)); DrawRectangle((int)bx,(int)y0+i,(int)(x1-bx),1,ColorAlpha(BLACK,0.3f-i*0.07f)); }
}
static void RoomFrame(const Room& rm,bool hov,bool en){
  Rectangle r=rm.r;
  DrawRectangleLinesEx({r.x-2,r.y-2,r.width+4,r.height+4},2,{20,22,26,255});
  DrawLine((int)r.x-2,(int)(r.y+r.height+2),(int)(r.x+r.width+2),(int)(r.y+r.height+2),{120,126,140,255});
  DrawLine((int)(r.x+r.width+2),(int)r.y-2,(int)(r.x+r.width+2),(int)(r.y+r.height+2),{100,106,120,255});
  if(hov&&en) DrawRectangleLinesEx({r.x-1,r.y-1,r.width+2,r.height+2},1,ColorAlpha(P::acc,0.7f+0.3f*sinf(T*6)));
  float tw=(float)TW(rm.name); float lx= tw+RD.x+8>r.width? r.x+(r.width-tw)/2-2 : r.x+RD.x+2;
  DrawRectangle((int)lx,(int)r.y+5,(int)tw+5,11,ColorAlpha({10,11,14,255},0.75f));
  Tx(rm.name,lx+3,r.y+6,en?(hov?WHITE:Sh(rm.amb,1.1f)):P::faint);
}

static void RoomBridge(const Room& rm,bool en){
  float bx=rm.r.x+RD.x, by=rm.r.y, x1=rm.r.x+rm.r.width, y1=rm.r.y+rm.r.height;
  Rectangle sc{bx+4,by+18,x1-bx-8,26}; DrawRectangleRec(sc,{6,9,16,255});
  for(int i=0;i<16;i++){ float sx=sc.x+fmodf(i*37+T*(6+i%3*5),sc.width), sy=sc.y+fmodf(i*53.f,sc.height); DrawPixel((int)sx,(int)sy,i%4?Color{180,190,220,255}:WHITE); }
  DrawCircle((int)(sc.x+sc.width-14),(int)(sc.y+13),7,{60,96,150,255}); DrawCircle((int)(sc.x+sc.width-12),(int)(sc.y+11),5,{90,140,200,255});
  for(int y=0;y<(int)sc.height;y+=2) DrawRectangle((int)sc.x,(int)sc.y+y,(int)sc.width,1,ColorAlpha(BLACK,0.25f));
  DrawRectangleLinesEx(sc,1,{80,86,98,255}); if(en) DrawRectangleLinesEx({sc.x-1,sc.y-1,sc.width+2,sc.height+2},1,ColorAlpha(P::shock,0.25f));
  // console desk
  float dx=rm.r.x+20, dy=y1-16; FillPoly({{dx,dy},{dx+50,dy},{dx+56,dy-5},{dx+6,dy-5}},{70,76,88,255}); DrawRectangle((int)dx,(int)dy,50,7,{40,44,52,255});
  for(int i=0;i<10;i++){ bool on=en&&H1(i+(int)(T*3)*13)>0.4f; DrawPixel((int)(dx+6+i*4),(int)(dy-3),on?(i%3?P::shock:P::acc):Color{30,40,50,255}); }
  DrawSpr(SP_TERMINAL,x1-20,y1-28,en?WHITE:GRAY);
}
static void RoomArmory(const Room& rm,bool en){
  float bx=rm.r.x+RD.x, by=rm.r.y, x1=rm.r.x+rm.r.width, y1=rm.r.y+rm.r.height;
  Rectangle rack{bx+4,by+16,52,20}; DrawRectangleRec(rack,{30,32,38,255}); DrawRectangleLinesEx(rack,1,{70,74,84,255});
  int icons[3]={SP_I_RIFLE,SP_I_PISTOL,SP_I_RIFLE}; for(int i=0;i<3;i++){ int ic= i<(int)pc.stash.size()? ITEMS[pc.stash[i].id].icon : icons[i]; DrawSpr(ic,rack.x+1+i*17,rack.y+2,en?WHITE:GRAY); }
  DrawSpr(SP_LOCKER,x1-36,y1-30,en?WHITE:GRAY); DrawSpr(SP_LOCKER,x1-20,y1-30,en?WHITE:GRAY);
  DrawSpr(SP_CRATE,rm.r.x+18,y1-22,en?WHITE:GRAY);
}
static void RoomMed(const Room& rm,bool en){
  float bx=rm.r.x+RD.x, by=rm.r.y, x1=rm.r.x+rm.r.width, y1=rm.r.y+rm.r.height;
  { Vector2 c{bx+14,by+21}; Color jc=en?Color{110,230,160,255}:Color{60,80,70,255}; DrawCircleLines((int)c.x,(int)c.y,7,jc); DrawCircleLines((int)c.x,(int)c.y,4,ColorAlpha(jc,0.6f));
    for(int i=0;i<5;i++){ float a=-1.5708f+i*1.2566f, b2=-1.5708f+(i+2)*1.2566f; DrawLineV({c.x+cosf(a)*7,c.y+sinf(a)*7},{c.x+cosf(b2)*7,c.y+sinf(b2)*7},ColorAlpha(jc,0.8f)); } }
  Rectangle mon{bx+40,by+16,30,16}; DrawRectangleRec(mon,{6,12,10,255}); DrawRectangleLinesEx(mon,1,{70,74,84,255});
  for(int i=0;i<28;i++){ float ph=fmodf(i*0.25f-T*3,7.f); int h= (ph>0&&ph<0.3f)?-6:(ph>0.3f&&ph<0.6f)?4:0; float bright=fmodf(i-T*14,28.f); bright=bright<0?bright+28:bright;
    DrawPixel((int)mon.x+1+i,(int)(mon.y+8+h),ColorAlpha(P::good,en?0.35f+0.65f*(bright/28.f):0.2f)); }
  float bx2=rm.r.x+20, by2=y1-17; DrawRectangle((int)bx2,(int)by2,36,4,{200,206,214,255}); DrawRectangle((int)bx2,(int)by2+4,36,2,{90,96,108,255}); DrawRectangle((int)bx2+1,(int)by2-2,8,2,{230,234,240,255});
  DrawLine((int)bx2+2,(int)by2+6,(int)bx2+2,(int)by2+10,{60,64,72,255}); DrawLine((int)bx2+33,(int)by2+6,(int)bx2+33,(int)by2+10,{60,64,72,255});
  DrawSpr(SP_MEDST,x1-22,y1-30,en?WHITE:GRAY);
}
static void RoomFab(const Room& rm,bool en){
  float bx=rm.r.x+RD.x, by=rm.r.y, x1=rm.r.x+rm.r.width, y1=rm.r.y+rm.r.height;
  // fabricator machine with glowing slot
  Rectangle m{x1-34,by+14,28,y1-by-24}; DrawRectangleRec(m,{56,60,70,255}); DrawRectangleLinesEx(m,1,{90,96,108,255});
  DrawRectangle((int)m.x+5,(int)m.y+12,18,6,en?Mix(P::acc,{255,220,120,255},0.5f+0.5f*sinf(T*4)):Color{60,40,30,255});
  // conveyor
  float cy=y1-8; DrawRectangle((int)rm.r.x+20,(int)cy,(int)(m.x-rm.r.x-20),4,{36,38,44,255});
  for(int i=0;i<8;i++){ float x=rm.r.x+20+fmodf(i*8+(en?T*12:0),m.x-rm.r.x-20); DrawRectangle((int)x,(int)cy+1,2,2,{80,84,94,255}); }
  // robot arm
  float a1=-1.2f+sinf(T*1.3f)*0.4f, a2=1.0f+sinf(T*1.3f+1)*0.6f; Vector2 base{bx+36,by+3}, j{base.x+cosf(a1+1.57f)*14,base.y+sinf(a1+1.57f)*14}, tip{j.x+cosf(a2+0.8f)*12,j.y+sinf(a2+0.8f)*12};
  DrawRectangle((int)base.x-4,(int)base.y-2,9,3,{80,84,94,255}); DrawLineEx(base,j,3,{150,110,50,255}); DrawLineEx(j,tip,2,{170,130,60,255}); DrawCircle((int)j.x,(int)j.y,2,{60,64,72,255});
  if(en&&sinf(T*1.3f)>0.5f) for(int i=0;i<5;i++){ float an=H1(i+(int)(T*20)*7)*6.28f, d=H1(i*3+(int)(T*20))*6; DrawPixel((int)(tip.x+cosf(an)*d),(int)(tip.y+sinf(an)*d),i%2?Color{255,230,140,255}:WHITE); }
  DrawSpr(SP_GENERATOR,rm.r.x+18,y1-30,en?WHITE:GRAY);
}
static void RoomQuarters(const Room& rm,bool en){
  float bx=rm.r.x+RD.x, by=rm.r.y, x1=rm.r.x+rm.r.width, y1=rm.r.y+rm.r.height;
  for(int k=0;k<2;k++){ float yy=by+18+k*13; DrawRectangle((int)bx+3,(int)yy,34,4,{90,70,60,255}); DrawRectangle((int)bx+3,(int)yy-2,34,2,{150,120,100,255}); DrawRectangle((int)bx+4,(int)yy-3,7,2,{220,220,214,255}); }
  DrawLine((int)bx+3,(int)by+14,(int)bx+3,(int)y1-12,{60,62,70,255}); DrawLine((int)bx+37,(int)by+14,(int)bx+37,(int)y1-12,{60,62,70,255});
  Rectangle po{bx+48,by+13,16,22}; DrawRectangle((int)po.x-2,(int)po.y-1,20,2,{150,110,60,255});
  DrawRectangleRec(po,{86,34,110,255}); Tri2({po.x,po.y+22},{po.x+8,po.y+17},{po.x+8,po.y+22},{40,40,48,255}); Tri2({po.x+8,po.y+17},{po.x+16,po.y+22},{po.x+8,po.y+22},{40,40,48,255});
  { float ex=po.x+8, ey=po.y+8; Color g{230,190,90,255}; Tri2({ex-6,ey-2},{ex,ey+1},{ex-3,ey+3},g); Tri2({ex+6,ey-2},{ex,ey+1},{ex+3,ey+3},g); DrawRectangle((int)ex-1,(int)ey-4,3,8,g); DrawPixel((int)ex,(int)ey-5,g); }
  DrawRectangle((int)po.x+1,(int)po.y+1,14,1,{200,160,80,255});
  DrawSpr(SP_TABLE,rm.r.x+58,y1-22,en?WHITE:GRAY);
  float px=x1-12, py=y1-14; DrawRectangle((int)px-3,(int)py,6,5,{110,70,50,255}); for(int i=0;i<7;i++) DrawPixel((int)(px-3+H1(i)*6),(int)(py-1-H1(i+9)*8),{80,170,90,255});
  if(en) DrawCircleGradient((int)px-20,(int)by+8,16,ColorAlpha({255,200,120,255},0.18f),ColorAlpha({255,200,120,255},0));
}
static void RoomAirlock(const Room& rm,bool en,bool ready){
  float bx=rm.r.x+RD.x, by=rm.r.y, x1=rm.r.x+rm.r.width, y1=rm.r.y+rm.r.height;
  Vector2 c{(bx+x1)/2,by+(y1-12-by)*0.48f};
  for(int s=0;s<12;s++) DrawRing(c,14,17,s*30.f,s*30.f+30,4,s%2?Color{30,30,30,255}:Color{200,170,40,255});
  DrawCircle((int)c.x,(int)c.y,14,{40,44,52,255}); DrawCircle((int)c.x,(int)c.y,10,{58,62,72,255});
  float spin= ready? T*2:0; for(int i=0;i<3;i++){ float a=spin+i*2.09f; DrawLineEx(c,{c.x+cosf(a)*10,c.y+sinf(a)*10},2,{30,32,38,255}); }
  Color beacon= ready? (fmodf(T,0.8f)<0.4f?P::acc:Color{120,40,20,255}) : Color{50,30,30,255};
  DrawRectangle((int)c.x-2,(int)by+4,5,3,beacon); if(ready) DrawCircleGradient((int)c.x,(int)by+5,14,ColorAlpha(P::acc,0.35f*(fmodf(T,0.8f)<0.4f)),ColorAlpha(P::acc,0));
  for(int x=(int)rm.r.x+2;x<(int)x1-2;x+=6) DrawRectangle(x,(int)y1-4,3,3,(x/6)%2?Color{200,170,40,255}:Color{30,30,30,255});
  // hanging EVA suit
  float sx=rm.r.x+4, sy=by+26; DrawRectangle((int)sx+2,(int)sy,6,4,{180,180,170,255}); DrawRectangle((int)sx+3,(int)sy+1,4,2,{60,120,150,255}); DrawRectangle((int)sx+1,(int)sy+4,8,10,{170,168,156,255}); DrawRectangle((int)sx+2,(int)sy+14,2,8,{150,148,140,255}); DrawRectangle((int)sx+6,(int)sy+14,2,8,{150,148,140,255});
}
static void RoomReactor(const Room& rm){
  // the alembic: a human drive that splits Essence into the five elements and burns them in turn
  float bx=rm.r.x+RD.x, by=rm.r.y, x1=rm.r.x+rm.r.width, y1=rm.r.y+rm.r.height;
  float cx=(bx+x1)/2, top=by+14, bot=y1-14; float pul=0.75f+0.25f*sinf(T*2.4f);
  static const Color EL5[5]={{255,120,50,255},{70,150,255,255},{210,214,224,255},{110,210,90,255},{200,150,80,255}}; // fire water metal wood earth
  int cur=((int)(T*0.8f))%5; Color glow=EL5[cur];
  DrawCircleGradient((int)cx,(int)((top+bot)/2),40,ColorAlpha(glow,0.16f*pul),ColorAlpha(glow,0));
  // glass column with the burning element rising through it
  for(int y=(int)top;y<(int)bot;y++){ float t=fmodf((y-top)/(bot-top)-T*0.5f,1.f); if(t<0) t+=1; int e=(cur+(int)(t*5))%5;
    Color c=Mix(Sh(EL5[e],0.55f),Mix(EL5[e],WHITE,0.5f),(0.5f+0.5f*sinf(t*6.28f*2))*pul); DrawRectangle((int)cx-5,y,10,1,c); DrawPixel((int)cx-6,y,{170,180,190,255}); DrawPixel((int)cx+5,y,{120,128,140,255}); }
  // bronze bands, each set with one element's stone
  int k=0; for(float y=top+4;y<bot;y+=16,k++){ DrawEllipse((int)cx,(int)y,10,3,{120,86,46,255}); DrawEllipseLines((int)cx,(int)y,10,3,{196,150,80,255}); DrawRectangle((int)cx+8,(int)y-1,3,3,EL5[k%5]); }
  // bulb on top, retort pipes, firebox below
  DrawCircle((int)cx,(int)top-2,7,{60,66,76,255}); DrawCircle((int)cx,(int)top-2,5,Mix(glow,WHITE,0.3f*pul)); DrawCircleLines((int)cx,(int)top-2,7,{196,150,80,255});
  DrawLineEx({cx+6,top-4},{x1-2,top+10},2,{150,110,60,255}); DrawLineEx({bx,top+40},{cx-10,top+34},2,{150,110,60,255});
  DrawRectangle((int)cx-14,(int)bot,28,6,{50,46,44,255}); for(int i=0;i<4;i++) DrawRectangle((int)cx-10+i*6,(int)bot+2,3,2,Mix({255,120,40,255},{255,220,120,255},0.5f+0.5f*sinf(T*9+i)));
}

static void Drone(bool front){
  float a=T*0.22f; float s=sinf(a); if((s>0)!=front) return;
  float x=346+cosf(a)*300, y=196+s*108; float k=front?1.f:0.6f;
  DrawRectangle((int)x-3,(int)y-1,7,3,Sh({150,156,170,255},k)); DrawRectangle((int)x-1,(int)y-2,3,1,Sh({200,206,220,255},k));
  DrawPixel((int)x+(cosf(a+1.57f)>0?-4:4),(int)y,P::shock);
  if(fmodf(T,0.6f)<0.1f) DrawPixel((int)x,(int)y-3,P::blood);
}

static Vector2 shipPos{500,226}; static int shipFace=0;
static void ScreenShip(){
  ClearBackground(P::bg); Stars(30);
  Node& cur=NODES[pc.node];
  bool canDeploy = !cur.cleared && cur.type!=N_TRADER && cur.type!=N_BEACON && cur.type!=N_START;
  Room rooms[]={
    {"BRIDGE","Star map: choose the next destination.",{474,150,80,78},P::shock},
    {"ARMORY","Inventory, equipment and the ship's stash.",{270,134,108,54},{220,150,80,255}},
    {"MED BAY","Heal to full for 2 credits per HP.",{270,198,108,54},{120,230,160,255}},
    {"FABRICATOR","Buy and sell gear. Stock refreshes after each mission.",{150,134,108,54},P::acc},
    {"QUARTERS","Codex: lore, races, classes, items, bestiary.",{150,198,108,54},{255,200,130,255}},
    {"AIRLOCK",canDeploy?"Deploy to the current destination.":"Nothing to board here. Travel first.",{84,164,52,88},{255,120,90,255}},
  };
  Room reactor{"ALEMBIC","",{390,134,72,118},{230,180,100,255}};
  Planet();
  for(int i=0;i<3;i++) DrawCircleGradient(200+i*170,120+i*30,90,ColorAlpha(i%2?Color{90,60,140,255}:Color{40,70,130,255},0.07f),ColorAlpha(BLACK,0));
  Drone(false); Engines(); HullBody(); TopDeck();
  string desc; int hov=-1;
  for(int i=0;i<6;i++) if(Hover(rooms[i].r)) hov=i;
  for(int i=0;i<6;i++){ bool en= i!=5||canDeploy; bool h=hov==i;
    RoomShell(rooms[i],h,en);
    switch(i){ case 0: RoomBridge(rooms[i],en); break; case 1: RoomArmory(rooms[i],en); break; case 2: RoomMed(rooms[i],en); break;
      case 3: RoomFab(rooms[i],en); break; case 4: RoomQuarters(rooms[i],en); break; case 5: RoomAirlock(rooms[i],en,canDeploy); break; } }
  RoomShell(reactor,false,true); RoomReactor(reactor);
  // crew aboard: click to talk
  struct Crew{ int npc,look,room; float fx; };
  static const Crew crew[]={{NPC_YSOLDE,LK_YSOLDE,0,50},{NPC_BRANNOC,LK_BRANNOC,1,54},{NPC_DOC,LK_DOC,2,70},{NPC_RIVET,LK_RIVET,3,60},{NPC_SQUEAK,LK_SQUEAK,4,84}};
  int npcHov=-1;
  for(int c=0;c<5;c++){ const Rectangle& r=rooms[crew[c].room].r; float fx=r.x+crew[c].fx, fy=r.y+r.height-4;
    if(Hover({fx-9,fy-24,18,25})) npcHov=c; }
  for(int c=0;c<5;c++){ const Rectangle& r=rooms[crew[c].room].r; float fx=r.x+crew[c].fx, fy=r.y+r.height-4;
    DrawEllipse((int)fx,(int)fy,6,2,ColorAlpha(BLACK,0.4f));
    int br= sinf(T*2.1f+c*1.3f)>0.4f?1:0; bool flip= shipPos.x<fx;
    if(crew[c].npc==NPC_SQUEAK&&fmodf(T+1.7f,5.f)<0.5f) fy-=fabsf(sinf(T*20))*2;
    DrawPerson(crew[c].look,fx-12,fy-22,WHITE,flip,1,br);
    if(npcHov==c){ BeginBlendMode(BLEND_ADDITIVE); DrawPerson(crew[c].look,fx-12,fy-22,WHITE,flip,1,br,ColorAlpha(WHITE,0.25f)); EndBlendMode();
      string nm=NPC_NAME[crew[c].npc]; float tw=(float)TW(nm); DrawRectangle((int)(fx-tw/2-3),(int)fy-36,(int)tw+6,11,ColorAlpha({8,9,11,255},0.85f)); TxC(nm,fx,fy-35,NPC_COL[crew[c].npc]); }
    else if(!(pc.talk[crew[c].npc]&1)&&fmodf(T,1.4f)<1.0f) TxC("!",fx,fy-32,P::gold); }
  // captain walks toward the room under the cursor
  { int tr= hov>=0?hov:-1; static int last=0; if(tr>=0) last=tr; Rectangle r=rooms[last].r; Vector2 tg{r.x+r.width*0.32f,r.y+r.height-5};
    float dx=tg.x-shipPos.x; if(fabsf(dx)>1) shipFace= dx<0; shipPos.x+=(tg.x-shipPos.x)*std::min(1.f,GetFrameTime()*5); shipPos.y+=(tg.y-shipPos.y)*std::min(1.f,GetFrameTime()*5);
    float bob= fabsf(dx)>2? fabsf(sinf(T*10))*1.5f : 0;
    DrawEllipse((int)shipPos.x,(int)shipPos.y,6,2,ColorAlpha(BLACK,0.4f));
    DrawPerson(RaceLook(pc.race),shipPos.x-12,shipPos.y-22-bob,CLASSES[pc.cls].col,shipFace,1,fabsf(dx)>2?0:(sinf(T*2)>0.3f?1:0)); }
  for(int i=0;i<6;i++) RoomFrame(rooms[i],hov==i,i!=5||canDeploy);
  RoomFrame(reactor,false,true);
  if(canDeploy) Tx("READY",rooms[5].r.x+RD.x+3,rooms[5].r.y+rooms[5].r.height-24,fmodf(T,1)<0.6f?P::acc:P::blood);
  Drone(true);
  if(npcHov>=0){ desc="Talk to "+string(NPC_NAME[crew[npcHov].npc])+", "+NPC_ROLE[crew[npcHov].npc]+"."; if(LCLK){ EatClick(); OpenTalk(crew[npcHov].npc); } }
  else if(hov>=0){ Room& rm=rooms[hov]; bool en= hov!=5||canDeploy; desc=rm.desc;
    if(LCLK&&en){ EatClick();
      if(hov==0) gs=GS_STARMAP;
      if(hov==1){ ov=OV_INV; invScroll=stashScroll=0; }
      if(hov==2){ int miss=pc.maxhp-pc.hp; if(miss<=0) Msg("You're already patched up."); else { int cost=miss*2; if(pc.credits>=cost){ pc.credits-=cost; pc.hp=pc.maxhp; Msg("Fully healed for "+std::to_string(cost)+" credits."); } else { int h2=pc.credits/2; pc.hp+=h2; pc.credits-=h2*2; Msg("Partially healed (+"+std::to_string(h2)+" HP). Out of credits."); } SaveGame(); } }
      if(hov==3){ traderMode=false; RollShop(); ov=OV_SHOP; }
      if(hov==4){ gs=GS_CODEX; codexScroll=0; codexReturn=GS_SHIP; }
      if(hov==5) gs=GS_BRIEF;
    } }
  // top bar (drawn last so the mast never covers it)
  PanelR({0,0,VW,22},P::panel,P::line);
  Tx(pc.name+"  Lv "+std::to_string(pc.lvl)+" "+RACES[pc.race].name+" "+CLASSES[pc.cls].sub[pc.sub].name,6,6,P::ink);
  Bar(260,6,90,9,(float)pc.hp,(float)pc.maxhp,P::blood); Tx(std::to_string(pc.hp)+"/"+std::to_string(pc.maxhp),354,6,P::ink);
  Tx("CR "+std::to_string(pc.credits),410,6,P::gold); Tx("FUEL "+std::to_string(pc.fuel),470,6,pc.fuel>0?P::shock:P::blood); Tx("AMMO "+std::to_string(pc.ammo),530,6,P::ink); Tx("S"+std::to_string(pc.sector),612,6,P::acc);
  PanelR({0,300,VW,60});
  Tx("Docked at: "+cur.name+"  ("+NODE_NAME[cur.type]+")",8,306,P::ink);
  Tx(desc.empty()?"Click a room. Esc: menu.":desc,8,320,P::dim);
  if(shipMsgT>0){ shipMsgT-=GetFrameTime(); Tx(shipMsg,8,336,P::gold); }
  { bool pts=pc.tp>0||pc.sp>0; if(Btn({VW-112,304,104,20},pts?"Talents [K] !":"Talents [K]",true,pts?P::gold:P::acc)&&ov==OV_NONE) ov=OV_LEVEL; }
  if(ov==OV_NONE&&IsKeyPressed(KEY_K)) ov=OV_LEVEL;
  if(ov==OV_NONE&&IsKeyPressed(KEY_I)) ov=OV_INV;
  if(ov==OV_NONE&&IsKeyPressed(KEY_M)) gs=GS_STARMAP;
}

// ================================================================ star map
static void ScreenStarmap(){
  SceneSystem(T,pc.sector);
  DrawRectangleGradientV(0,0,VW,40,ColorAlpha(BLACK,0.6f),BLANK);
  Title("SECTOR "+std::to_string(pc.sector)+" OF 3",16,10,20);
  Tx("Fuel "+std::to_string(pc.fuel)+"   Each jump costs 1 fuel. Reach the Ward Gate to break through.",180,16,P::dim);
  Node& cur=NODES[pc.node];
  for(auto& n:NODES) for(int l:n.links){ Node& m=NODES[l]; bool act=(&n==&cur);
    if(act){ DrawLineEx({n.x,n.y},{m.x,m.y},3.f,ColorAlpha({255,70,170,255},0.25f)); DrawLineEx({n.x,n.y},{m.x,m.y},1.5f,ColorAlpha({255,120,200,255},0.9f)); }
    else { float L=sqrtf((m.x-n.x)*(m.x-n.x)+(m.y-n.y)*(m.y-n.y)); for(float d=0;d<L;d+=5){ float u=d/L, u2=std::min(1.f,(d+3)/L); DrawLineEx({n.x+(m.x-n.x)*u,n.y+(m.y-n.y)*u},{n.x+(m.x-n.x)*u2,n.y+(m.y-n.y)*u2},1,ColorAlpha({150,120,80,255},0.55f)); } } }
  int hov=-1;
  for(size_t i=0;i<NODES.size();i++){
    Node& n=NODES[i]; bool reach=false; for(int l:cur.links) if(l==(int)i) reach=true;
    Color c = n.type==N_GATE?Color{230,60,50,255}: n.type==N_HIVE?P::toxic: n.type==N_TRADER?P::gold: n.type==N_BEACON?Color{255,90,60,255}: n.type==N_STATION?Color{150,190,230,255}: n.type==N_OUTPOST?P::acc: n.type==N_START?Color{220,220,214,255}: P::steel;
    float r = n.type==N_GATE?11:8; bool h=CheckCollisionPointCircle(MV,{n.x,n.y},r+4); if(h) hov=(int)i;
    if(reach){ DrawCircleGradient((int)n.x,(int)n.y,r+10,ColorAlpha({255,70,170,255},0.22f+0.08f*sinf(T*4)),BLANK); DrawCircleLines((int)n.x,(int)n.y,r+4+sinf(T*4)*1.5f,{255,90,180,255}); }
    // a bronze medallion with the place's pictogram
    DrawCircle((int)n.x,(int)n.y,r+1,{14,12,12,255}); DrawRing({n.x,n.y},r-1.5f,r+0.5f,0,360,28,n.cleared?Color{80,64,44,255}:Color{176,130,70,255});
    DrawCircle((int)n.x,(int)n.y,r-2,n.cleared?Color{20,19,20,255}:Color{26,22,24,255});
    if(h) DrawRing({n.x,n.y},r-1.5f,r+0.5f,0,360,28,{255,220,150,255});
    NodeGlyph(n.type,n.x,n.y,n.cleared?ColorAlpha(c,0.4f):c,T);
    if((int)i==pc.node){ DrawPerson(RaceLook(pc.race),n.x-12,n.y-36+sinf(T*3)*2,CLASSES[pc.cls].col); }
    TxC(n.cleared&&n.type!=N_START?"cleared":"",n.x,n.y+r+3,P::faint);
    if(h&&reach&&LCLK){ EatClick(); Jump((int)i); return; }
  }
  if(hov>=0){ Node& n=NODES[hov]; float x=std::min(n.x+16,(float)VW-200), y=std::min(n.y-10,(float)VH-80);
    PanelR({x,y,190,64},{14,15,18,240},P::acc); Tx(n.name,x+6,y+6,P::ink); Tx(NODE_NAME[n.type],x+6,y+18,P::gold);
    if(n.type!=N_TRADER&&n.type!=N_BEACON&&n.type!=N_START) { Tx(string("Hostiles: ")+FACTION_NAME[n.faction],x+6,y+30,P::dim); Tx("Threat: "+string(n.col+pc.sector*2,'*'),x+6,y+42,P::blood); }
    else Tx(n.type==N_TRADER?"Buy and sell gear.":n.type==N_BEACON?"Something is calling.":"",x+6,y+30,P::dim); }
  { static const char* LG[]={"Grey Mare","Ruin","Spire","Outpost","Bloom Lab","Trader","Call","Ward Gate"};
    static const Color LC[]={{200,200,200,255},{122,130,142,255},{110,140,200,255},{224,98,46,255},{134,186,60,255},{224,186,82,255},{255,90,60,255},{170,34,30,255}};
    DrawRectangle(8,334,516,20,ColorAlpha(BLACK,0.55f)); float lx=18; for(int i=0;i<8;i++){ NodeGlyph(i,lx,344,LC[i],T); Tx(LG[i],lx+9,339,P::dim); lx+=18+TW(LG[i]); } }
  if(Btn({540,332,88,22},"Back to ship")||IsKeyPressed(KEY_ESCAPE)) gs=GS_SHIP;
}

// ================================================================ event / brief / result
static void ScreenEvent(){
  SceneSpires(T,0.6f);
  const EvDef& e=EVENTS[evId];
  PanelR({60,40,520,280});
  Title(e.title,76,52,20);
  int h=TxWrap(e.text,76,84,488,P::ink,12);
  float y=96.f+h;
  if(!evDone){ for(size_t i=0;i<e.opts.size();i++){ bool ok=EvOptOK(evId,(int)i); if(Btn({76,y,488,22},e.opts[i],ok)){ evResult=Resolve(evId,(int)i); evDone=true; } y+=28; } }
  else { TxWrap(evResult,76,y,488,P::gold,12); if(Btn({440,288,124,22},"Continue")) Arrive(); }
}
static void ScreenBrief(){
  SceneSpires(T,0.6f);
  Node& n=NODES[pc.node];
  PanelR({60,40,520,280});
  Title(n.name,76,52,20);
  Tx(string(NODE_NAME[n.type])+"  -  "+FACTION_NAME[n.faction],76,80,P::acc);
  static const char* desc[]={"","An Unmaking-era ruin with its lanterns still lit. Salvage crews don't come back from these.","A Court-run Spire block. Its ward-grid never got the order to stand down.","A Talon outpost that went quiet. Whoever holds it now bolted it shut with stolen hull plate.","An Elf experiment site. Crystal growth covers every corridor, the walls breathe, and the Bloom is thick here.","","","The ward gate's guardian waits at its anchor. Kill it to break through to the next sector."};
  int h=TxWrap(desc[n.type],76,98,488,P::ink,12);
  float y=110.f+h;
  Tx("Threat level "+std::to_string(n.col)+"   /   Reward "+std::to_string(60+25*pc.sector+12*std::max(1,n.col)+(n.type==N_GATE?250:0))+" credits",76,y,P::gold); y+=18;
  TxWrap("Tactics: shoot barrels and gas, flip tables for cover, close doors to break sight, hack terminals to seize turrets or kill the lights. Shatter a window and the void does the rest - just not while you're standing next to it.",76,y,488,P::dim,12);
  if(Btn({420,288,144,22},n.type==N_GATE?"Assault the gate":"Deploy")) Deploy();
  if(Btn({76,288,120,22},"Back to ship")) gs=GS_SHIP;
}
static void ScreenResult(){
  SceneSpires(T,0.6f);
  PanelR({120,60,400,240});
  Title(resultOK?"MISSION COMPLETE":"MISSION ABORTED",136,74,20);
  float y=110;
  Tx("Location: "+MS.name,136,y,P::ink); y+=16;
  Tx("Hostiles killed: "+std::to_string(MS.kills),136,y,P::ink); y+=16;
  Tx("Credits earned: "+std::to_string(resultCredits),136,y,P::gold); y+=16;
  Tx("Experience: "+std::to_string(resultXP),136,y,P::psi); y+=16;
  Tx("Turns taken: "+std::to_string(MS.turn),136,y,P::dim); y+=22;
  TxWrap(resultOK?"The Grey Mare's grapples let go. You pull away from the ruin with your haul.":"You fall back to the Grey Mare empty-handed. The contract stays open.",136,y,368,P::dim,12);
  if(Btn({380,266,124,22},"Return to ship")){ gs=GS_SHIP; SaveGame(); }
}
static void ScreenEnd(bool win){
  SceneSpires(T,win?0.35f:0.7f);
  PanelR({80,40,480,280});
  Title(win?"EVERY SPIRE SAW IT":"YOUR RUN ENDS",96,54,20);
  int h=TxWrap(win?LORE_ENDING:("Captain "+pc.name+" - "+deathCause+".\n\nThe Grey Mare drifts on without you, its lanterns still lit, waiting for the next salvage crew to find it."),96,86,448,P::ink,12);
  float y=100.f+h;
  Tx("Level "+std::to_string(pc.lvl)+"   Kills "+std::to_string(pc.kills)+"   Missions "+std::to_string(pc.missions)+"   Sector "+std::to_string(std::min(3,pc.sector)),96,y,P::gold);
  if(Btn({400,288,144,22},"Main menu")){ gs=GS_MENU; U.clear(); }
}

// ================================================================ mission rendering
static Color Shade(float b){ Color tint{255,255,255,255};
  static const Color ET[ENV_COUNT]={{220,236,255,255},{200,232,255,255},{220,255,200,255},{255,220,180,255},{255,236,210,255},{255,206,200,255}}; tint=ET[std::max(0,std::min(ENV_COUNT-1,MS.env))];
  b=std::max(0.f,std::min(1.f,b)); return {(unsigned char)(tint.r*b),(unsigned char)(tint.g*b),(unsigned char)(tint.b*b),255}; }

static int hx=-1, hy=-1;
static vector<std::pair<int,int>> PV3; static vector<bool> PV3ok;
// ---- adaptive music: pick the piece for what the player is doing right now
static float combatHold=0;
static void UpdateMusic(float dt){
  int ctx=MU_MENU;
  switch(gs){
    case GS_SHIP: ctx=MU_SHIP; break;
    case GS_STARMAP: case GS_EVENT: case GS_BRIEF: ctx=MU_MAP; break;
    case GS_RESULT: case GS_VICTORY: ctx=MU_WIN; break;
    case GS_GAMEOVER: ctx=MU_LOSE; break;
    case GS_MISSION: {
      bool fight=false, boss=false;
      if(!U.empty()) for(size_t i=1;i<U.size();i++){ const Unit& u=U[i]; if(!u.alive||u.team!=1||!u.aware) continue;
        if(u.def==E_DECOY||u.def==E_AUTOTURRET) continue;
        bool near=Dist(u.x,u.y,U[0].x,U[0].y)<=12; if(At(u.x,u.y).vis||near){ fight=true; if(u.boss) boss=true; } }
      if(fight) combatHold=7.f; else combatHold=std::max(0.f,combatHold-dt);
      ctx= boss? MU_BOSS : (combatHold>0? MU_COMBAT : MU_EXPLORE);
      if(MUS_Get()==MU_BOSS&&combatHold>0&&ctx==MU_COMBAT) ctx=MU_BOSS;
      break; }
    default: ctx=MU_MENU;
  }
  if(ctx!=MUS_Get()) MUS_Set(ctx);
}
static void MissionBanner(){
  string tb = phase==0? "TURN "+std::to_string(MS.turn)+"  -  YOUR MOVE" : "HOSTILE ACTIVITY";
  Tx(tb,8,6,phase==0?P::ink:P::blood);
  if(!MS.lights) Tx("LIGHTS OUT",8,17,P::faint);
  if(!BREACHES.empty()&&fmodf(T,0.8f)<0.5f) Tx("! DECOMPRESSION !",VIEW_W/2-50,6,P::blood);
  if(TGT.on){ string s=TGT.kind==2? string("Target: ")+CYBER[CyberAbOf(TGT.arg)].name : TGT.kind==1? string("Target: ")+SKILLS[SkillOf(TGT.arg)].name : string("Target: ")+(TGT.arg<(int)pc.pack.size()?ITEMS[pc.pack[TGT.arg].id].name:"item"); s+="   (right-click to cancel)"; TxC(s,VIEW_W/2,VIEW_H-16,P::acc); }
}
// path preview data shared by both renderers
static void ComputePathPreview(){
  PV3.clear(); PV3ok.clear(); if(U.empty()) return; Unit& p=U[0];
  if(!(phase==0&&ov==OV_NONE&&hx>=0&&!TGT.on)) return;
  int o=UnitAt(hx,hy); if(!(o<0&&Walkable(hx,hy,&p)&&At(hx,hy).seen)) return;
  int cost=0; auto pth=FindPath(hx,hy,&cost); int acc=0, free=pc.moveFree;
  for(auto& q:pth){ int c=(free>0?0:1)+(At(q.first,q.second).t==T_DOOR?1:0); if(free>0) free--; acc+=c; PV3.push_back(q); PV3ok.push_back(acc<=p.ap); }
}
static float pxOX=0, pxOY=0; static RenderTexture2D PXRT{};
static Vector2 ProjW(Vector3 w,bool* on){
  if(R3D_On()) return R3D_Project(w,on);
  Vector2 s{w.x*16-pxOX, w.z*16-pxOY-w.y*16};
  if(on) *on= s.x>=0&&s.y>=0&&s.x<VIEW_W&&s.y<VIEW_H; return s; }
static float UnitTopW(int i){ if(R3D_On()) return R3D_UnitTop(i); return U[i].boss?1.7f:1.12f; }
static void DrawMission3DOverlay(){
  ClearBackground(BLANK);
  Unit& p=U[0];
  for(size_t i=0;i<U.size();i++){ Unit& u=U[i]; if(!u.alive) continue;
    // keep the 2D interpolation running: the 3D renderer reads dx/dy (the pixel world pass does its own)
    if(R3D_On()){ u.dx+=(u.x-u.dx)*std::min(1.f,GetFrameTime()*16); u.dy+=(u.y-u.dy)*std::min(1.f,GetFrameTime()*16); u.flash-=GetFrameTime(); }
    bool vis=At(u.x,u.y).vis||i==0; if(!vis) continue;
    bool on=false; Vector2 s=ProjW({u.dx+0.5f,UnitTopW((int)i)+0.12f,u.dy+0.5f},&on); if(!on) continue;
    float px=floorf(s.x-8), py=floorf(s.y);
    if(i>0&&(u.hp<u.maxhp||(hx==u.x&&hy==u.y))) Bar(px,py-3,16,3,(float)u.hp,(float)u.maxhp,u.team==1?P::blood:P::shock);
    if(i>0&&u.team==1&&!u.aware) Tx("?",px+12,py-11,P::faint);
    if(u.stun) DrawRectangle((int)px+1,(int)py+1,2,2,P::gold); if(u.burn) DrawRectangle((int)px+4,(int)py+1,2,2,P::fire); if(u.poison) DrawRectangle((int)px+7,(int)py+1,2,2,P::toxic);
    if(i==0&&u.ow) Tx("OW",px,py-10,P::gold);
    if(u.def==E_SURVIVOR&&u.team==0&&i>0&&fmodf(T,1.2f)<0.8f) Tx("?",px+6,py-12,P::gold);
  }
  for(auto& q:POPS){ bool on=false; Vector2 s=ProjW({q.x/16,R3D_On()?1.3f:0.f,q.y/16},&on); if(!on) continue; float a=std::min(1.f,q.life*2); float y=s.y-(1.1f-q.life)*16;
    TxC(q.s,s.x+1,y+1,ColorAlpha(BLACK,a)); TxC(q.s,s.x,y,ColorAlpha(q.c,a)); }
  if(!PV3.empty()){ int acc=0,free=pc.moveFree; for(auto& q:PV3){ acc+=(free>0?0:1)+(At(q.first,q.second).t==T_DOOR?1:0); if(free>0) free--; }
    bool on=false; Vector2 s=ProjW({hx+0.5f,0.15f,hy+0.5f},&on); if(on) TxC(std::to_string(acc)+" AP",s.x,s.y-16,acc<=p.ap?P::good:P::blood); }
  if(hx>=0&&ov==OV_NONE){ int o=UnitAt(hx,hy);
    if(o>0&&At(hx,hy).vis&&phase==0){ const EnemyDef& e=ENEMIES[U[o].def]; WStat w=UnitWeapon(p); string s=e.name+(U[o].team==2?" (ally)":"");
      if(U[o].team==1){ int hc=HitChance(p,hx,hy,w); bool can=(w.melee&&Dist(p.x,p.y,hx,hy)<=1)||(!w.melee&&LOS(p.x,p.y,hx,hy)); s+=can? "  "+std::to_string(hc)+"%":"  no shot"; }
      bool on=false; Vector2 sp=ProjW({U[o].dx+0.5f,UnitTopW(o)*0.6f,U[o].dy+0.5f},&on);
      float wx=sp.x+14, wy=sp.y-12; if(wx+TW(s)+8>VIEW_W) wx=sp.x-TW(s)-22; wy=std::max(2.f,std::min((float)VIEW_H-26,wy));
      PanelR({wx,wy,(float)TW(s)+8,24},{12,12,14,230},P::line); Tx(s,wx+4,wy+3,P::ink);
      Tx("HP "+std::to_string(U[o].hp)+"/"+std::to_string(U[o].maxhp)+(U[o].aware?"":"  unaware"),wx+4,wy+13,P::dim); } }
  if(R3D_On()) DrawRectangleGradientV(0,0,VIEW_W,20,ColorAlpha(BLACK,0.5f),BLANK);
  else { DrawRectangleGradientV(0,0,VIEW_W,24,ColorAlpha(BLACK,0.6f),BLANK); DrawRectangleGradientV(0,VIEW_H-24,VIEW_W,24,BLANK,ColorAlpha(BLACK,0.6f));
    DrawRectangleGradientH(0,0,24,VIEW_H,ColorAlpha(BLACK,0.6f),BLANK); DrawRectangleGradientH(VIEW_W-24,0,24,VIEW_H,BLANK,ColorAlpha(BLACK,0.6f)); }
  BloomOverlay(pc.bloom,(float)VIEW_W,(float)VIEW_H,T);
  MissionBanner();
  { const char* hint=R3D_On()?"[Z][C] rotate  wheel zoom  F3 pixel view":"F3 3D view"; Tx(hint,VIEW_W-TW(hint)-6,VIEW_H-11,ColorAlpha(P::faint,0.8f)); }
}
// ---- pixel view: the world is drawn into PXRT at 2x the view size (32 source px per tile) under a
// zoom-2 Camera2D, so all world coordinates stay 16/tile. Text, bars and tooltips are drawn by the
// shared overlay at 1x on the UI layer, exactly like the 3D view.
static void DrawMissionWorld(){
  ClearBackground(BLACK);
  Unit& p=U[0];
  float tx=p.dx*16+8-VIEW_W/2.f, ty=p.dy*16+8-VIEW_H/2.f;
  camX+=(tx-camX)*std::min(1.f,GetFrameTime()*8); camY+=(ty-camY)*std::min(1.f,GetFrameTime()*8);
  float sx=SHAKE>0?frng.range(-100,100)/100.f*std::min(SHAKE,8.f):0, sy=SHAKE>0?frng.range(-100,100)/100.f*std::min(SHAKE,8.f):0;
  float ox=floorf((camX-sx)*2)/2, oy=floorf((camY-sy)*2)/2; pxOX=ox; pxOY=oy;
  int x0=std::max(0,(int)(ox/16)-1), y0=std::max(0,(int)(oy/16)-1), x1=std::min(MW-1,(int)((ox+VIEW_W)/16)+1), y1=std::min(MH-1,(int)((oy+VIEW_H)/16)+2);
  int R=pc.st[ST_SIGHT]; if(!MS.lights) R=std::max(3,R-3);
  // beyond the map edge: the sky of wherever this job is (Undertier rain, Spire clouds, Overgrowth motes, Cinder's glow, Pale ash, the Well's script-rings)
  EnvBackdrop(MS.env,(float)VIEW_W,(float)VIEW_H,T,ox*0.5f,oy*0.5f,0.5f);
  auto shadeAt=[&](int x,int y,const Cell& c)->Color{ float b; if(c.vis){ float d=sqrtf((float)((x-p.x)*(x-p.x)+(y-p.y)*(y-p.y)))/std::max(1,R); b=1-0.6f*powf(d,1.5f); if(!MS.lights) b*=0.68f; b=std::max(0.3f,b); } else b=0.2f; return Shade(b); };
  // tiles
  for(int y=y0;y<=y1;y++) for(int x=x0;x<=x1;x++){
    const Cell& c=At(x,y); if(c.t==T_SPACE||!c.seen) continue;
    Color sh=shadeAt(x,y,c); float px=x*16-ox, py=y*16-oy; float b=sh.g/255.f;
    PXA_Tile(x,y,px,py,sh);
    if(c.t!=T_WATER) PXA_Deco(x,y,px,py,sh);
    if(c.tz) PXA_TimePocket(c.tz,px,py,(float)GetTime());
    if(c.decal==1||c.decal==4){ uint32_t h=Hash(x,y*3); Color dc=c.decal==1?Color{(unsigned char)(110*b),(unsigned char)(12*b),(unsigned char)(10*b),255}:Color{(unsigned char)(60*b),(unsigned char)(100*b),(unsigned char)(20*b),255};
      for(int k=0;k<14;k++){ float ddx=(float)((h>>(k*3))%20)/2+3, ddy=(float)((h>>(k*2+5))%20)/2+3; DrawRectangleRec({px+ddx,py+ddy,0.5f+0.5f*(k%3==0)+0.5f*(k%4==1),0.5f+0.5f*(k%2)},dc); } }
    if(c.decal==2){ DrawCircle((int)px+8,(int)py+8,6.5f,ColorAlpha(BLACK,0.28f)); DrawCircle((int)px+8,(int)py+8,4,ColorAlpha(BLACK,0.25f)); }
  }
  // props (row order so tall props overlap the row above)
  for(int y=y0;y<=y1;y++) for(int x=x0;x<=x1;x++){
    const Cell& c=At(x,y); if(c.t==T_SPACE||!c.seen) continue;
    Color sh=shadeAt(x,y,c); float px=x*16-ox, py=y*16-oy;
    if(c.p) PXA_Prop(x,y,px,py,sh);
    PXA_WallTop(x,y,px,py,sh);
    if(c.vis){
      if(c.gas){ for(int k=0;k<3;k++){ float wv=sinf(T*1.3f+x*0.8f+y*1.1f+k*2.1f); DrawRectangleRec({px+k*1.5f,py+3+k*4+wv,16-k*3.f,5},ColorAlpha(P::toxic,std::min(0.4f,c.gas*0.04f+0.04f))); } DrawRectangle((int)px,(int)py,16,16,ColorAlpha(P::toxic,std::min(0.3f,c.gas*0.03f))); }
      if(c.smoke){ for(int k=0;k<3;k++){ float wv=sinf(T*0.9f+x*1.3f+y*0.7f+k*1.7f); DrawCircle((int)(px+4+k*4+wv*2),(int)(py+5+(k%2)*5),4.5f+wv,ColorAlpha({80,82,88,255},std::min(0.45f,c.smoke*0.07f))); } }
      if(c.elec&&fmodf(T*20,2)<1){ DrawRectangle((int)px,(int)py,16,16,ColorAlpha(P::shock,0.3f)); uint32_t h=Hash(x,y+(int)(T*20)); float ax=px+2+h%12, ay=py+2; for(int k=0;k<4;k++){ float bx=ax+((int)((h>>(k*4))%7)-3), by=ay+3.5f; DrawLineEx({ax,ay},{bx,by},0.5f,WHITE); ax=bx; ay=by; } }
      if(c.fire){ for(int k=0;k<9;k++){ float fx=px+1.5f+(Hash(x*5+k,y)%26)/2.f, fy=py+13-fmodf(T*20+k*3+Hash(x,y+k)%7,12); float sz=k%3==0?1.5f:1; DrawRectangleRec({fx,fy,sz,sz*1.5f},k%3==0?Color{255,240,160,255}:k%2?P::fire:Color{255,200,70,255}); }
        DrawRectangleGradientV((int)px,(int)py+6,16,10,BLANK,ColorAlpha(P::fire,0.55f)); }
      if(c.p==PR_CORE){ BeginBlendMode(BLEND_ADDITIVE); DrawCircle((int)px+8,(int)py+7,6+sinf(T*4)*1.5f,ColorAlpha(P::shock,0.25f)); EndBlendMode(); }
      if((c.p==PR_TERMINAL&&c.ps<2)||(c.p==PR_CONSOLE&&c.ps!=3)){ BeginBlendMode(BLEND_ADDITIVE); DrawCircle((int)px+8,(int)py+6,9,ColorAlpha(c.p==PR_CONSOLE?P::shock:P::toxic,0.07f)); EndBlendMode(); }
    }
  }
  // fire glow
  BeginBlendMode(BLEND_ADDITIVE);
  for(int y=y0;y<=y1;y++) for(int x=x0;x<=x1;x++) if(At(x,y).vis&&At(x,y).fire) DrawCircleGradient((int)(x*16-ox+8),(int)(y*16-oy+8),26,ColorAlpha(P::fire,0.18f+0.05f*sinf(T*9+x)),BLANK);
  EndBlendMode();
  for(auto& br:BREACHES) if(At(br.x,br.y).seen&&fmodf(T,0.6f)<0.3f) DrawRectangleLinesEx({br.x*16-ox,br.y*16-oy,16,16},0.5f,P::blood);
  if(TGT.on){ for(int y=y0;y<=y1;y++) for(int x=x0;x<=x1;x++) if(At(x,y).vis&&Dist(x,y,p.x,p.y)<=TGT.range&&!Opaque(x,y)) DrawRectangle((int)(x*16-ox),(int)(y*16-oy),16,16,ColorAlpha(P::acc,0.10f)); }
  // path preview dots
  for(size_t k=0;k<PV3.size();k++){ float qx=PV3[k].first*16-ox, qy=PV3[k].second*16-oy; Color pc2=PV3ok[k]?P::good:P::blood; DrawRectangleRec({qx+6,qy+6,4,4},ColorAlpha(BLACK,0.5f)); DrawRectangleRec({qx+6.5f,qy+6.5f,3,3},pc2); }
  // units
  for(size_t i=0;i<U.size();i++){
    Unit& u=U[i]; if(!u.alive) continue;
    u.dx+=(u.x-u.dx)*std::min(1.f,GetFrameTime()*16); u.dy+=(u.y-u.dy)*std::min(1.f,GetFrameTime()*16); u.flash-=GetFrameTime();
    bool vis=At(u.x,u.y).vis||i==0; bool sensed=false;
    if(!vis&&i>0){ int d=Dist(u.x,u.y,p.x,p.y); if(pc.scanT>0||(pc.perk[P_MURMUR_SIGHT]&&d<=8)) sensed=true; if(!sensed) continue; }
    float px=u.dx*16-ox, py=u.dy*16-oy, bob=(u.def>=0&&(ENEMIES[u.def].flags&EF_FLY))?sinf(T*4+i)*2-2:0;
    if(sensed){ DrawRectangleLinesEx({px+2,py+2,12,12},0.5f,ColorAlpha(P::blood,0.6f+0.3f*sinf(T*6))); continue; }
    int spr = i==0? RACES[pc.race].sprite : ENEMIES[u.def].sprite;
    int look = i==0? RaceLook(pc.race) : (u.look>=0? u.look : EnemyLook(u.def));
    float sc = u.boss?1.5f:1.f; float bx=px-(sc-1)*8, by=py-(sc-1)*14+bob;
    DrawEllipse((int)px+8,(int)py+14,6.5f*sc,2.5f,ColorAlpha(BLACK,0.45f));
    if(u.team!=0||i==0){ Color rc= i==0?CLASSES[pc.cls].col: u.team==1?P::blood:P::shock; DrawEllipseLines((int)px+8,(int)py+14,7*sc,3,ColorAlpha(rc,0.35f)); }
    Color tint=WHITE; if(i==0&&pc.buff[B_CLOAK]) tint=ColorAlpha(WHITE,0.45f);
    if(look>=0){ float lx=px+8-12*sc, ly=py+14-22*sc+bob; int br= sinf(T*2.2f+i*1.7f)>0.45f?1:0; Color mc= i==0?CLASSES[pc.cls].col:WHITE;
      DrawPerson(look,lx,ly,mc,u.face,sc,br,tint);
      if(u.flash>0){ BeginBlendMode(BLEND_ADDITIVE); DrawPerson(look,lx,ly,WHITE,u.face,sc,br,ColorAlpha(WHITE,u.flash*3)); EndBlendMode(); } }
    else {
      DrawSpr(spr,bx,by,tint,u.face,sc);
      if(i==0) DrawMask(spr,bx,by,ColorAlpha(CLASSES[pc.cls].col,tint.a/255.f),u.face,sc);
      if(u.flash>0){ BeginBlendMode(BLEND_ADDITIVE); DrawSpr(spr,bx,by,ColorAlpha(WHITE,u.flash*3),u.face,sc); EndBlendMode(); } }
    if(i==0&&u.brace) DrawRectangleLinesEx({px,py,16,16},0.5f,P::steel);
  }
  // fx
  for(auto& t:TRACERS){ DrawLineEx({t.x1-ox,t.y1-oy},{t.x2-ox,t.y2-oy},1.f,ColorAlpha(t.c,std::min(1.f,t.life*8))); DrawLineEx({t.x1-ox,t.y1-oy},{t.x2-ox,t.y2-oy},0.5f,ColorAlpha(WHITE,std::min(1.f,t.life*6))); }
  BeginBlendMode(BLEND_ADDITIVE);
  for(auto& q:PARTS){ float a=1-q.life/q.max; float s2=std::max(0.5f,q.size*0.75f); DrawRectangleRec({q.x-ox,q.y-oy,s2,s2},ColorAlpha(q.c,a)); }
  for(auto& b:BLASTS){ float f=b.t/b.max; DrawCircleLines((int)(b.x*16-ox+8),(int)(b.y*16-oy+8),b.r*16*f,ColorAlpha(b.c,1-f)); DrawCircleGradient((int)(b.x*16-ox+8),(int)(b.y*16-oy+8),b.r*12*(0.5f+f),ColorAlpha(b.c,0.4f*(1-f)),BLANK); }
  EndBlendMode();
  if(hx>=0&&ov==OV_NONE) DrawRectangleLinesEx({hx*16-ox,hy*16-oy,16,16},0.5f,ColorAlpha(TGT.on?P::acc:P::ink,0.8f));
}
static void PX_Render(){
  if(PXRT.id==0){ PXRT=LoadRenderTexture(VIEW_W*2,VIEW_H*2); SetTextureFilter(PXRT.texture,TEXTURE_FILTER_POINT); }
  BeginTextureMode(PXRT); Camera2D c{}; c.zoom=2; BeginMode2D(c); DrawMissionWorld(); EndMode2D(); EndTextureMode();
}
static void DrawMission(){ DrawMission3DOverlay(); }

static bool SideBtn(Rectangle r,const string& l,bool en=true){ return Btn(r,l,en); }
static void DrawSidebar(){
  Unit& p=U[0];
  PanelR({VIEW_W,0,VW-VIEW_W,VH},P::panel,P::line);
  float x=VIEW_W+8, y=6;
  Tx(pc.name,x,y,P::ink); y+=11;
  Tx(RACES[pc.race].name+" "+CLASSES[pc.cls].sub[pc.sub].name+"  Lv"+std::to_string(pc.lvl),x,y,CLASSES[pc.cls].col); y+=12;
  Bar(x,y,176,4,(float)pc.xp,(float)XPNeed(),P::psi); y+=8;
  Tx("HP",x,y,P::dim); Bar(x+18,y,120,10,(float)p.hp,(float)p.maxhp,P::blood); Tx(std::to_string(p.hp)+"/"+std::to_string(p.maxhp),x+142,y+1,P::ink); y+=14;
  Tx("AP",x,y,P::dim); for(int i=0;i<std::max(p.ap,pc.st[ST_AP]);i++){ Color c= i<p.ap? P::gold : P::faint; DrawRectangle((int)x+18+i*11,(int)y,9,9,c); }
  { Color bc= pc.bloom>=80? P::toxic : pc.bloom>=50? P::psi : Color{150,120,200,255}; Tx("BLOOM",x+112,y+1,bc); Bar(x+146,y+1,30,8,(float)pc.bloom,100.f,bc);
    if(Hover({x+112,y,64,10})) Tx("Bloom "+std::to_string(pc.bloom)+"/100: 50+ Essence up, Accuracy down; 80+ sickness; 100 mutates",x-300,y+12,P::psi); } y+=14;
  if(pc.moveFree>0){ Tx("Fleet: "+std::to_string(pc.moveFree)+" free steps",x,y,P::good); y+=11; }
  // weapons
  for(int k=0;k<2;k++){
    int slot=k==0?EQ_W1:EQ_W2; bool act=pc.aw==k; Rectangle r{x-2,y,180,30}; DrawRectangleRec(r,act?P::panel2:P::panel); DrawRectangleLinesEx(r,1,act?P::acc:P::line);
    if(pc.eq[slot].id>=0){ const ItemDef& d=ITEMS[pc.eq[slot].id]; DrawSpr(d.icon,x,y+7);
      string nm=d.name; while(TW(nm)>152&&nm.size()>4) nm.pop_back(); Tx(nm,x+20,y+4,TierColor(d.tier));
      string s=std::to_string(d.dmin)+"-"+std::to_string(d.dmax)+(d.shots>1?"x"+std::to_string(d.shots):"")+"  "+std::to_string(d.ap)+"AP"+(d.melee?"":"  r"+std::to_string(d.range));
      if(d.mag) s+="  "+std::to_string(pc.eq[slot].mag)+"/"+std::to_string(d.mag);
      Tx(s,x+20,y+16,P::dim); }
    else Tx(k==0?"Fists":"- empty -",x+20,y+10,P::faint);
    if(Hover(r)&&LCLK&&!act&&phase==0){ EatClick(); pc.aw=k; Recalc(); ComputeFOV(); }
    y+=33;
  }
  Tx("Ammo reserve "+std::to_string(pc.ammo),x,y,P::dim); y+=13;
  // skills
  for(int s=0;s<2;s++){
    int sk=SkillOf(s); const SkillDef& d=SKILLS[sk]; Rectangle r{x-2,y,180,24}; bool ready=pc.cd[s]==0;
    bool h=Hover(r); DrawRectangleRec(r,h?P::panel2:P::panel); DrawRectangleLinesEx(r,1,TGT.on&&TGT.kind==1&&TGT.arg==s?P::acc:P::line);
    Tx(string(s==0?"[Q] ":"[E] ")+d.name,x+2,y+3,ready?P::ink:P::faint);
    int apc=SkillAP(sk);
    Tx(ready? std::to_string(apc)+" AP" : "cooldown "+std::to_string(pc.cd[s]),x+2,y+13,ready?P::dim:P::blood);
    if(h){ PanelR({VIEW_W-220.f,y,214,40},{12,12,14,240},P::line); TxWrap(d.desc,VIEW_W-216.f,y+4,206,P::ink); }
    if(h&&LCLK&&phase==0){ EatClick(); if(d.tg==TG_SELF) UseSkill(s,p.x,p.y); else { TGT.on=true; TGT.kind=1; TGT.arg=s; TGT.range=SkillRange(sk)?SkillRange(sk):12; } }
    y+=27;
  }
  // abilities learned from the talent trees: compact row, keys T / Y / U
  if(SkillSlots()>2){ static const char* KN[3]={"T","Y","U"}; float bw=58;
    for(int s=2;s<SkillSlots();s++){ int sk=SkillOf(s); const SkillDef& d=SKILLS[sk]; Rectangle r{x-2+(s-2)*(bw+3),y,bw,22}; bool h=Hover(r), rdy=pc.cd[s]==0;
      DrawRectangleRec(r,h?P::panel2:P::panel); DrawRectangleLinesEx(r,1,TGT.on&&TGT.kind==1&&TGT.arg==s?P::acc:P::line);
      Tx(KN[s-2],r.x+3,r.y+2,P::gold); string nm=d.name; if(TW(nm)>bw-14){ // shorten to a whole word if one fits, else abbreviate "Barric."
        string best, w; for(size_t i=0;i<=nm.size();i++){ if(i==nm.size()||nm[i]==' '||nm[i]=='-'){ if(TW(w)<=bw-14&&w.size()>best.size()) best=w; w.clear(); } else w+=nm[i]; }
        if(best.size()>=3) nm=best; else { while(TW(nm+".")>bw-14&&nm.size()>3) nm.pop_back(); nm+="."; } } Tx(nm,r.x+11,r.y+2,rdy?P::ink:P::faint);
      Tx(rdy? std::to_string(SkillAP(sk))+"AP" : "cd "+std::to_string(pc.cd[s]),r.x+11,r.y+12,rdy?P::dim:P::blood);
      if(h){ PanelR({VIEW_W-220.f,y,214,40},{12,12,14,240},P::line); TxWrap(string(d.name)+": "+d.desc,VIEW_W-216.f,y+4,206,P::ink); }
      if(h&&LCLK&&phase==0){ EatClick(); if(d.tg==TG_SELF) UseSkill(s,p.x,p.y); else { TGT.on=true; TGT.kind=1; TGT.arg=s; TGT.range=SkillRange(sk)?SkillRange(sk):12; } } }
    y+=25; }
  // cybernetics: four compact buttons, keys 1-4
  { float bw=43; for(int k=0;k<4;k++){ Rectangle r{x-2+k*(bw+2.33f),y,bw,22}; int ab=CyberAbOf(k); bool h=Hover(r); bool rdy=ab&&pc.ccd[k]==0;
      DrawRectangleRec(r,h&&ab?P::panel2:P::panel); Color ec= ab? (TGT.on&&TGT.kind==2&&TGT.arg==k?P::acc:TierColor(ITEMS[pc.eq[EQ_CARM+k].id].tier)) : P::line; DrawRectangleLinesEx(r,1,ColorAlpha(ec,ab?1:0.5f));
      Tx(std::to_string(k+1),r.x+3,r.y+2,ab?P::gold:P::faint);
      if(ab){ Tx(CYBER[ab].shortn,r.x+11,r.y+2,rdy?P::ink:P::faint); Tx(rdy? std::to_string(CYBER[ab].ap)+"AP" : "cd "+std::to_string(pc.ccd[k]),r.x+11,r.y+12,rdy?P::dim:P::blood); }
      else Tx(CSLOT_NAME[k],r.x+11,r.y+7,ColorAlpha(P::faint,0.6f));
      if(h&&ab){ const CyberDef& c=CYBER[ab]; PanelR({VIEW_W-220.f,y,214,40},{12,12,14,240},P::line); TxWrap(string(c.name)+": "+c.desc,VIEW_W-216.f,y+4,206,P::ink); }
      if(h&&ab&&LCLK&&phase==0){ EatClick(); if(CYBER[ab].tg==TG_SELF) UseCyber(k,p.x,p.y); else { TGT.on=true; TGT.kind=2; TGT.arg=k; TGT.range=CyberRange(k); } } }
    y+=25; }
  // status
  string st; if(p.stun) st+="Stunned "; if(p.burn) st+="Burning "; if(p.poison) st+="Poisoned "; if(p.bleed) st+="Bleeding "; if(p.brace) st+="Braced ";
  for(int b=0;b<B_COUNT;b++) if(pc.buffT[b]>0){ static const char* BN[]={"Focus","Rage","Cloak","Ironhide","Regen","Essence","Antitox","Cool","Clarity"}; st+=string(BN[b])+" "; }
  if(pc.scanT) st+="Scanner ";
  if(!st.empty()){ TxWrap(st,x,y,176,P::toxic); y+=12; }
  // objective
  y+=2; Tx("OBJECTIVE",x,y,P::acc); y+=11;
  string ob = MS.type==0? (MS.gotCore?"Core secured. Reach extraction.":"Find the data core.") : MS.type==1? (ObjectiveDone()?"Area purged. Reach extraction.":"Purge all hostiles.") : (MS.bossDead?"Commander dead. Extract.":"Kill the commander.");
  y+=TxWrap(ob,x,y,176,ObjectiveDone()?P::good:P::ink);
  // minimap
  // minimap: 2px per tile when it fits above the buttons, otherwise a cropped window around the player
  { float top=y+4, bottom=VH-54; int ms=2; int vh=std::min(MH,(int)((bottom-top)/ms)); if(vh<MH/2){ ms=1; vh=std::min(MH,(int)(bottom-top)); }
    int vw=std::min(MW,176/ms); int ox0=std::max(0,std::min(MW-vw,p.x-vw/2)), oy0=std::max(0,std::min(MH-vh,p.y-vh/2));
    float mx=x+(176-vw*ms)/2.f; y=std::max(top,bottom-vh*ms-2);
    DrawRectangle((int)mx-1,(int)y-1,vw*ms+2,vh*ms+2,BLACK);
    for(int yy=oy0;yy<oy0+vh;yy++) for(int xx=ox0;xx<ox0+vw;xx++){ const Cell& c=At(xx,yy); if(!c.seen||c.t==T_SPACE) continue; Color col= Opaque(xx,yy)?Color{74,76,84,255}:Color{36,38,43,255}; if(c.t==T_EXTRACT) col=P::good; if(c.p==PR_CORE) col=P::shock; DrawRectangle((int)mx+(xx-ox0)*ms,(int)y+(yy-oy0)*ms,ms,ms,col); }
    for(size_t i=1;i<U.size();i++) if(IsHostile((int)i)&&At(U[i].x,U[i].y).vis){ int ux=U[i].x-ox0, uy=U[i].y-oy0; if(ux>=0&&uy>=0&&ux<vw&&uy<vh) DrawRectangle((int)mx+ux*ms,(int)y+uy*ms,ms,ms,P::blood); }
    if(fmodf(T,0.8f)<0.6f) DrawRectangle((int)mx+(p.x-ox0)*ms-1,(int)y+(p.y-oy0)*ms-1,ms+1,ms+1,P::gold); }
  // buttons
  float by=VH-50;
  if(SideBtn({x-2,by,58,18},"Inv [I]")) ov=OV_INV;
  if(SideBtn({x+60,by,58,18},"Reload")) Reload();
  if(SideBtn({x+122,by,58,18},"Swap [X]")){ pc.aw^=1; Recalc(); ComputeFOV(); }
  if(SideBtn({x-2,by+22,120,20},phase==0?"End turn [Space]":"...",phase==0)) EndPlayerTurn();
  if(SideBtn({x+122,by+22,58,20},"Help")) ov=OV_HELP;
}
static void DrawLog(){
  PanelR({0,VIEW_H,VIEW_W,VH-VIEW_H},P::panel,P::line);
  int n=(int)LOGS.size(); int lines=6;
  for(int i=0;i<lines&&i<n;i++){ auto& l=LOGS[n-1-i]; string t=l.first; if(TW(t)>VIEW_W-12){ while(t.size()>4&&TW(t+"...")>VIEW_W-12) t.pop_back(); t+="..."; } Tx(t,6,VH-13.f-i*11,ColorAlpha(l.second,1-i*0.13f)); }
}

// ================================================================ overlays
// ---- drag & drop paper-doll inventory
enum DArea{DA_NONE,DA_PACK,DA_EQ,DA_STASH};
static struct { bool on=false; int area=DA_NONE, idx=-1; Vector2 start{0,0}; bool moved=false; } DRAG;
static const int ESLOT_KIND[EQ_COUNT]={IK_WEAPON,IK_WEAPON,IK_ARMOR,IK_HELM,IK_IMPLANT,IK_IMPLANT,IK_TRINKET,IK_TRINKET,IK_CYBER,IK_CYBER,IK_CYBER,IK_CYBER};
static const int ESLOT_GHOST[EQ_COUNT]={SP_I_RIFLE,SP_I_PISTOL,SP_I_ARMOR,SP_I_HELM,SP_I_IMPLANT,SP_I_IMPLANT,SP_I_TRINKET,SP_I_TRINKET,SP_I_CARM,SP_I_CLEG,SP_I_CCORE,SP_I_COPTIC};
// slot positions around the silhouette (doll centre column x 232..416)
static const Vector2 ESLOT_POS[EQ_COUNT]={{244,92},{308,226},{372,92},{308,46},{244,138},{372,138},{244,184},{372,184},{226,230},{266,230},{350,230},{390,230}};
static const Vector2 ESLOT_BODY[EQ_COUNT]={{300,140},{324,190},{340,120},{324,86},{304,118},{344,118},{306,168},{342,168},{292,130},{312,184},{324,124},{330,94}};

static bool FitsSlot(int id,int s){ if(id<0) return false; const ItemDef& d=ITEMS[id]; return d.kind==ESLOT_KIND[s]&&(d.kind!=IK_CYBER||d.cslot==s-EQ_CARM); }
static Inst* AreaItem(int area,int idx){
  if(area==DA_PACK&&idx>=0&&idx<(int)pc.pack.size()) return &pc.pack[idx];
  if(area==DA_STASH&&idx>=0&&idx<(int)pc.stash.size()) return &pc.stash[idx];
  if(area==DA_EQ&&idx>=0&&idx<EQ_COUNT&&pc.eq[idx].id>=0) return &pc.eq[idx];
  return nullptr;
}
static void Fail(const string& s){ if(gs==GS_MISSION) Log(s,P::acc); else Msg(s); }
static bool PayGear(){ if(gs!=GS_MISSION) return true; if(U[0].ap<2){ Fail("Need 2 AP to change gear."); return false; } U[0].ap-=2; return true; }
static void AfterGear(){ Recalc(); if(gs==GS_MISSION) ComputeFOV(); }

// move an item from (area,idx) into equipment slot s, swapping whatever was there back to the source
static void DropOnSlot(int area,int idx,int s){
  Inst* it=AreaItem(area,idx); if(!it) return;
  if(!FitsSlot(it->id,s)){ Fail(string("That doesn't fit the ")+EQ_NAME[s]+" slot."); return; }
  if(area==DA_EQ){ if(idx==s) return; std::swap(pc.eq[idx],pc.eq[s]); if(pc.eq[idx].id>=0&&!FitsSlot(pc.eq[idx].id,idx)) std::swap(pc.eq[idx],pc.eq[s]); AfterGear(); return; }
  if(!PayGear()) return;
  Inst nw=*it, old=pc.eq[s]; pc.eq[s]=nw;
  vector<Inst>& src= area==DA_PACK? pc.pack : pc.stash;
  if(old.id>=0) src[idx]=old; else src.erase(src.begin()+idx);
  AfterGear();
}
static void DropOnPack(int area,int idx,int at){
  Inst* it=AreaItem(area,idx); if(!it) return;
  if(area==DA_PACK){ if(at<0||at>=(int)pc.pack.size()) at=(int)pc.pack.size()-1; if(at==idx) return; Inst v=pc.pack[idx]; pc.pack.erase(pc.pack.begin()+idx); pc.pack.insert(pc.pack.begin()+std::min(at,(int)pc.pack.size()),v); return; }
  if((int)pc.pack.size()>=PACK_MAX){ Fail("Backpack full."); return; }
  Inst v=*it;
  if(area==DA_EQ){ if(gs==GS_MISSION&&!PayGear()) return; pc.eq[idx]=Inst(); AfterGear(); }
  else pc.stash.erase(pc.stash.begin()+idx);
  if(at>=0&&at<=(int)pc.pack.size()) pc.pack.insert(pc.pack.begin()+at,v); else pc.pack.push_back(v);
}
static void DropOnStash(int area,int idx){
  Inst* it=AreaItem(area,idx); if(!it||area==DA_STASH) return; Inst v=*it;
  if(area==DA_EQ){ pc.eq[idx]=Inst(); AfterGear(); } else pc.pack.erase(pc.pack.begin()+idx);
  pc.stash.push_back(v);
}
static void DropOnFloor(int area,int idx){
  Inst* it=AreaItem(area,idx); if(!it||gs!=GS_MISSION) return; Inst v=*it;
  if(area==DA_EQ){ if(!PayGear()) return; pc.eq[idx]=Inst(); AfterGear(); } else if(area==DA_PACK) pc.pack.erase(pc.pack.begin()+idx); else return;
  AddLoot(U[0].x,U[0].y,v); Log("Dropped "+ITEMS[v.id].name+".",P::dim);
}

static void Cell32(float x,float y,const Inst* it,bool hl,int ghost=-1,bool dim=false){
  Color edge = it? TierColor(ITEMS[it->id].tier) : P::line;
  DrawRectangle((int)x,(int)y,32,32,hl?P::panel2:Color{14,15,18,255});
  if(it){ int t=ITEMS[it->id].tier; if(t>0) DrawRectangleGradientV((int)x+1,(int)y+1,30,30,BLANK,ColorAlpha(edge,0.10f+0.05f*t));
    if(t>=4){ float s=fmodf(T*0.8f+x*0.01f,2.f)*40-8; BeginBlendMode(BLEND_ADDITIVE); for(int k=0;k<4;k++){ int yy=(int)(s-k); if(yy>0&&yy<31) DrawRectangle((int)x+1,(int)y+yy,30,1,ColorAlpha(edge,0.18f-k*0.04f)); } EndBlendMode(); }
    if(t>0) DrawTriangle({x+31,y+1},{x+31-3-t*2.f,y+1},{x+31,y+4+t*2.f},edge); }
  DrawRectangleLinesEx({x,y,32,32},1,hl?WHITE:ColorAlpha(edge,it?0.85f:1));
  if(it){ DrawSpr(ITEMS[it->id].icon,x,y,dim?ColorAlpha(WHITE,0.25f):WHITE,false,2);
    if(it->n>1){ string n=std::to_string(it->n); Tx(n,x+31-TW(n),y+22,P::ink); } }
  else if(ghost>=0) DrawSpr(ghost,x,y,ColorAlpha(WHITE,0.08f),false,2);
}

static void OvInventory(){
  bool ship=gs!=GS_MISSION;
  DrawRectangle(0,0,VW,VH,ColorAlpha(BLACK,0.6f));
  Rectangle panel{12,10,616,340}; PanelR(panel);
  Title(ship?"ARMORY":"INVENTORY",22,16,10);
  Tx("CR "+std::to_string(pc.credits)+"   AMMO "+std::to_string(pc.ammo)+"   FUEL "+std::to_string(pc.fuel)+(ship?"":"   gear swaps cost 2 AP"),110,16,P::dim);
  if(!DRAG.on&&(Btn({560,14,60,16},"Close")||IsKeyPressed(KEY_ESCAPE)||IsKeyPressed(KEY_I)||IsKeyPressed(KEY_TAB))){ ov=OV_NONE; return; }
  bool down=IsMouseButtonDown(MOUSE_BUTTON_LEFT), released=IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
  int hovArea=DA_NONE, hovIdx=-1; Inst tipv; bool hasTip=false;

  // ---- backpack grid 6x4
  Tx("BACKPACK "+std::to_string(pc.pack.size())+"/"+std::to_string(PACK_MAX),22,36,P::acc);
  for(int i=0;i<PACK_MAX;i++){
    float x=22+(i%6)*33.f, y=48+(i/6)*33.f; Rectangle r{x,y,32,32}; bool h=Hover(r);
    const Inst* it= i<(int)pc.pack.size()? &pc.pack[i] : nullptr;
    if(h){ hovArea=DA_PACK; hovIdx=i; if(it){ tipv=*it; hasTip=true; } }
    Cell32(x,y,it,h&&(it||DRAG.on),-1,DRAG.on&&DRAG.area==DA_PACK&&DRAG.idx==i);
  }
  TxWrap(ship? "Drag items onto the body slots to equip, into the stash to store. Click: equip / use. Right-click: send to stash."
             : "Drag items onto the body slots to equip, or outside this window to drop them. Click: equip / use. Right-click: drop.",22,186,196,P::faint,11);
  string perks; for(int i=1;i<P_COUNT;i++) if(pc.perk[i]) perks+=string(PERKS[i].name)+", ";
  if(!perks.empty()){ perks.resize(perks.size()-2); Tx("PERKS",22,248,P::acc); TxWrap(perks,22,260,196,P::psi,11); }

  // ---- paper doll
  Tx("EQUIPMENT",232,36,P::acc);
  int spr=RACES[pc.race].sprite; float bob=sinf(T*1.5f)*1.5f;
  DrawRectangle(276,80,96,120,ColorAlpha(CLASSES[pc.cls].col,0.05f));
  for(int e=0;e<EQ_COUNT;e++){ Vector2 a{ESLOT_POS[e].x+16,ESLOT_POS[e].y+16}; DrawLineEx(a,ESLOT_BODY[e],1,ColorAlpha(pc.eq[e].id>=0?TierColor(ITEMS[pc.eq[e].id].tier):P::line,0.5f)); }
  // silhouette: dark body with a class-colour rim light
  (void)spr; int lk=RaceLook(pc.race); Color cc=CLASSES[pc.cls].col;
  for(int k=0;k<4;k++){ float ox=(k==0)-(k==1), oy=(k==2)-(k==3); DrawPerson(lk,276+ox*2,100+bob+oy*2,ColorAlpha(cc,0.4f),false,4,0,ColorAlpha(cc,0.4f)); }
  DrawPerson(lk,276,100+bob,Color{(unsigned char)(cc.r*0.55f),(unsigned char)(cc.g*0.55f),(unsigned char)(cc.b*0.55f),255},false,4,0,{120,126,140,255});
  bool overDoll=Hover({276,96,96,96});
  for(int e=0;e<EQ_COUNT;e++){
    float x=ESLOT_POS[e].x, y=ESLOT_POS[e].y; Rectangle r{x,y,32,32}; bool h=Hover(r);
    const Inst* it= pc.eq[e].id>=0? &pc.eq[e] : nullptr;
    bool fits = DRAG.on&&AreaItem(DRAG.area,DRAG.idx)&&FitsSlot(AreaItem(DRAG.area,DRAG.idx)->id,e);
    if(fits) DrawRectangle((int)x-2,(int)y-2,36,36,ColorAlpha(P::good,0.25f+0.15f*sinf(T*6)));
    if(h){ hovArea=DA_EQ; hovIdx=e; if(it){ tipv=*it; hasTip=true; } }
    Cell32(x,y,it,h,ESLOT_GHOST[e],DRAG.on&&DRAG.area==DA_EQ&&DRAG.idx==e);
    if(e==EQ_W1+pc.aw) DrawRectangle((int)x,(int)y+33,32,2,P::acc);
    TxC(EQ_NAME[e],x+16,y+35,h?P::ink:P::faint);
  }
  // doll stats
  float sy=276; Unit* pu = U.empty()?nullptr:&U[0];
  Tx("HP "+std::to_string(pu&&!ship?pu->hp:pc.hp)+"/"+std::to_string(pc.maxhp),236,sy,P::blood);
  Tx("AP "+std::to_string(pc.st[ST_AP]),330,sy,P::gold); Tx("ARM "+std::to_string(pc.st[ST_ARMOR]),376,sy,P::steel);
  Tx("ACC "+std::to_string(pc.st[ST_ACC])+"  DOD "+std::to_string(pc.st[ST_DODGE])+"  CRT "+std::to_string(pc.st[ST_CRIT])+"%",236,sy+12,P::dim);
  Tx("MEL +"+std::to_string(pc.st[ST_MDMG])+"%  RNG +"+std::to_string(pc.st[ST_RDMG])+"%  ESS "+std::to_string(pc.st[ST_PSI]),236,sy+24,P::dim);
  Tx("HCK "+std::to_string(pc.st[ST_HACK])+"  STL "+std::to_string(pc.st[ST_STEALTH])+"  SGT "+std::to_string(pc.st[ST_SIGHT]),236,sy+36,P::dim);
  Tx("rFIRE "+std::to_string(pc.st[ST_RFIRE])+"%  rTOX "+std::to_string(pc.st[ST_RTOX])+"%",236,sy+48,P::dim);

  // ---- right column: stash (ship) or detail (mission)
  if(ship){
    Tx("SHIP STASH "+std::to_string(pc.stash.size()),426,36,P::acc);
    Rectangle sr{424,48,198,264}; if(Hover(sr)) stashScroll=std::max(0,std::min(stashScroll-(int)WHEEL,std::max(0,((int)pc.stash.size()+5)/6-7)));
    int start=stashScroll*6;
    for(int i=0;i<48;i++){
      int k=start+i; float x=424+(i%6)*33.f, y=48+(i/6)*33.f; if(y>300) break; Rectangle r{x,y,32,32}; bool h=Hover(r);
      const Inst* it= k<(int)pc.stash.size()? &pc.stash[k] : nullptr;
      if(h){ hovArea=DA_STASH; hovIdx=k; if(it){ tipv=*it; hasTip=true; } }
      Cell32(x,y,it,h&&(it||DRAG.on),-1,DRAG.on&&DRAG.area==DA_STASH&&DRAG.idx==k);
    }
    if(pc.stash.size()>42) Tx("scroll for more",426,322,P::faint);
  } else {
    Tx("STATUS",426,36,P::acc);
    TxWrap("Grenades and tools: click to aim them on the map. Medkits and drugs apply instantly.",426,50,190,P::dim,11);
    float y=100; for(int b=0;b<B_COUNT;b++) if(pc.buffT[b]>0){ static const char* BN[]={"Focus","Rage","Cloak","Ironhide","Regen","Essence","Antitox","Coolant","Clarity"}; Tx(string(BN[b])+" - "+std::to_string(pc.buffT[b])+" turns",426,y,P::psi); y+=11; }
    Rectangle dz{424,250,196,62}; bool hz=DRAG.on&&Hover(dz);
    DrawRectangleRec(dz,hz?ColorAlpha(P::blood,0.25f):P::panel); DrawRectangleLinesEx(dz,1,hz?P::blood:P::line);
    TxC("Drop on the floor",522,276,hz?P::ink:P::faint);
  }

  // ---- drag logic
  if(LCLK&&hovArea!=DA_NONE&&AreaItem(hovArea,hovIdx)){ EatClick(); DRAG.on=true; DRAG.area=hovArea; DRAG.idx=hovIdx; DRAG.start=MV; DRAG.moved=false; }
  if(DRAG.on){
    if(fabsf(MV.x-DRAG.start.x)+fabsf(MV.y-DRAG.start.y)>4) DRAG.moved=true;
    Inst* it=AreaItem(DRAG.area,DRAG.idx);
    if(!it){ DRAG.on=false; }
    else if(released||!down){
      int a=DRAG.area, i=DRAG.idx; DRAG.on=false;
      if(!DRAG.moved){
        // plain click
        if(a==DA_EQ) DropOnPack(a,i,-1);
        else if(a==DA_STASH) DropOnPack(a,i,-1);
        else { const ItemDef& d=ITEMS[it->id];
          if(d.kind<=IK_TRINKET) DropOnSlot(a,i,SlotFor(d));
          else if(ItemNeedsTarget(d)){ if(!ship){ TGT.on=true; TGT.kind=0; TGT.arg=i; TGT.range=ItemRange(d); ov=OV_NONE; return; } }
          else UseItemAt(i,U.empty()?0:U[0].x,U.empty()?0:U[0].y); }
      } else {
        if(hovArea==DA_EQ) DropOnSlot(a,i,hovIdx);
        else if(hovArea==DA_PACK) DropOnPack(a,i,hovIdx);
        else if(hovArea==DA_STASH&&ship) DropOnStash(a,i);
        else if(overDoll&&ITEMS[it->id].kind<=IK_TRINKET&&a!=DA_EQ) DropOnSlot(a,i,SlotFor(ITEMS[it->id]));
        else if(!ship&&(!Hover(panel)||Hover({424,250,196,62}))) DropOnFloor(a,i);
      }
    } else {
      DrawSpr(ITEMS[it->id].icon,MV.x-16,MV.y-16,ColorAlpha(WHITE,0.9f),false,2);
      hasTip=false;
    }
  }
  if(RCLK&&!DRAG.on&&hovArea==DA_PACK&&AreaItem(DA_PACK,hovIdx)){ EatClick(); if(ship) DropOnStash(DA_PACK,hovIdx); else DropOnFloor(DA_PACK,hovIdx); hasTip=false; }
  if(hasTip) Tooltip(tipv);
}
static void OvLoot(){
  DrawRectangle(0,0,VW,VH,ColorAlpha(BLACK,0.55f));
  PanelR({60,30,520,300}); int key=Idx(lootX,lootY); auto& L=LOOT[key];
  Title("CONTAINER",72,38,10); Tx("Click to move items. Taking is free.",160,38,P::dim);
  Inst tipv; bool hasTip=false;
  for(int i=0;i<14&&i<(int)L.size();i++){ Rectangle r{70,56.f+i*18,240,17}; bool h=Hover(r); ItemRow(L[i],r.x,r.y,r.width,h); if(h){ tipv=L[i]; hasTip=true; }
    if(h&&LCLK){ EatClick(); if(PackAdd(L[i])){ Log("Took "+ITEMS[L[i].id].name+".",P::dim); L.erase(L.begin()+i); } else Log("Backpack full.",P::acc); break; } }
  if(L.empty()) Tx("Empty.",74,60,P::faint);
  Tx("BACKPACK "+std::to_string(pc.pack.size())+"/"+std::to_string(PACK_MAX),330,44,P::acc);
  for(int i=0;i<14&&i<(int)pc.pack.size();i++){ Rectangle r{326,56.f+i*18,244,17}; bool h=Hover(r); ItemRow(pc.pack[i],r.x,r.y,r.width,h); if(h){ tipv=pc.pack[i]; hasTip=true; }
    if(h&&LCLK){ EatClick(); L.push_back(pc.pack[i]); pc.pack.erase(pc.pack.begin()+i); break; } }
  bool close=false;
  if(Btn({70,304,100,20},"Take all")){ for(size_t i=0;i<L.size();){ if(PackAdd(L[i])) L.erase(L.begin()+i); else { Log("Backpack full.",P::acc); break; } } }
  if(Btn({470,304,100,20},"Close")||IsKeyPressed(KEY_ESCAPE)) close=true;
  if(hasTip) Tooltip(tipv);
  if(close){ ov=OV_NONE; if(L.empty()){ LOOT.erase(key); if(At(lootX,lootY).p==PR_LOOT) At(lootX,lootY).p=0; } }
}
static void OvShop(){
  DrawRectangle(0,0,VW,VH,ColorAlpha(BLACK,0.6f));
  PanelR({12,10,616,340});
  Title(traderMode?"TRADER":"FABRICATOR",22,16,10); Tx("Credits "+std::to_string(pc.credits),130,16,P::gold);
  if(Btn({560,14,60,16},"Close")||IsKeyPressed(KEY_ESCAPE)){ ov=OV_NONE; return; }
  Inst tipv; bool hasTip=false;
  Tx("FOR SALE",22,36,P::acc);
  for(int i=0;i<(int)SHOP.size()&&i<14;i++){ Rectangle r{20,48.f+i*18,290,17}; bool h=Hover(r); const ItemDef& d=ITEMS[SHOP[i].id]; int pr=Price(d);
    ItemRow(SHOP[i],r.x,r.y,r.width,h,std::to_string(pr)+" cr"); if(h){ tipv=SHOP[i]; hasTip=true; }
    if(h&&LCLK){ EatClick(); if(pc.credits<pr) Msg("Not enough credits."); else { Inst it=SHOP[i]; if(!PackAdd(it)) pc.stash.push_back(it); pc.credits-=pr; SHOP.erase(SHOP.begin()+i); Msg("Bought "+d.name+"."); } break; } }
  float y=310;
  if(Btn({20,y,92,18},"30 ammo 35cr",pc.credits>=35)){ pc.credits-=35; pc.ammo+=30; }
  if(Btn({116,y,92,18},"Fuel 45cr",pc.credits>=45)){ pc.credits-=45; pc.fuel++; }
  if(Btn({212,y,98,18},"Med-Patch 25cr",pc.credits>=25)){ pc.credits-=25; Inst it=MakeInst(FindItem("Med-Patch")); if(!PackAdd(it)) pc.stash.push_back(it); }
  Tx("SELL FROM BACKPACK (half value)",324,36,P::acc);
  for(int i=0;i<16&&i<(int)pc.pack.size();i++){ Rectangle r{322,48.f+i*18,296,17}; bool h=Hover(r); const ItemDef& d=ITEMS[pc.pack[i].id]; int pr=std::max(1,d.value/2)*pc.pack[i].n;
    ItemRow(pc.pack[i],r.x,r.y,r.width,h,"+"+std::to_string(pr)); if(h){ tipv=pc.pack[i]; hasTip=true; }
    if(h&&LCLK){ EatClick(); pc.credits+=pr; pc.pack.erase(pc.pack.begin()+i); break; } }
  if(shipMsgT>0) Tx(shipMsg,324,336,P::gold);
  if(hasTip) Tooltip(tipv);
}
// ---------------------------------------------------------------- talents: class tree / subclass tree
static int talentTab=0;
static string TNodeLine(const TNode& n){
  switch(n.kind){
    case TN_SKILL: return "NEW ABILITY";
    case TN_UP: return string("Upgrade: ")+SKILLS[n.arg].name;
    case TN_STAT: return "+"+std::to_string(n.v)+(STAT_ISPCT[n.arg]?"% ":" ")+STAT_NAME[n.arg]+" per rank";
    default: return string("Perk: ")+PERKS[n.arg].name; } }
static string TNodeDesc(const TNode& n){
  switch(n.kind){
    case TN_SKILL: { const SkillDef& d=SKILLS[n.arg]; return string(n.desc)+"\n"+d.desc+"  ("+std::to_string(d.ap)+" AP, cooldown "+std::to_string(d.cd)+(d.range?", range "+std::to_string(d.range):string(""))+")"; }
    case TN_UP: return n.desc;
    case TN_STAT: return "+"+std::to_string(n.v)+(STAT_ISPCT[n.arg]?"% ":" ")+STAT_NAME[n.arg]+" per rank.";
    default: return string(PERKS[n.arg].name)+": "+PERKS[n.arg].desc; } }
static void OvLevel(){
  pc.pendingLevels=0;
  static float lastT=-9; bool fresh= T-lastT>0.12f; lastT=T; // the key that opened it must not also close it
  const ClassDef& c=CLASSES[pc.cls]; const SubDef& sd=c.sub[pc.sub];
  DrawRectangle(0,0,VW,VH,{10,8,12,255});
  { // the alchemist's wheel: five elements, the generating cycle round the rim and the controlling star inside
    static const Color EL5[5]={{255,120,50,255},{110,210,90,255},{200,150,80,255},{210,214,224,255},{70,150,255,255}}; // fire wood earth metal water
    Vector2 c{VW/2.f,196}; float R=128; Vector2 pt[5]; for(int i=0;i<5;i++){ float a=-1.5708f+i*1.2566f+T*0.02f; pt[i]={c.x+cosf(a)*R,c.y+sinf(a)*R*0.82f}; }
    DrawRing(c,R*0.98f,R,0,360,64,ColorAlpha({150,110,60,255},0.12f));
    for(int i=0;i<5;i++){ DrawLineEx(pt[i],pt[(i+1)%5],1,ColorAlpha(EL5[i],0.10f)); DrawLineEx(pt[i],pt[(i+2)%5],1,ColorAlpha(EL5[i],0.06f));
      DrawCircleGradient((int)pt[i].x,(int)pt[i].y,26,ColorAlpha(EL5[i],0.07f),BLANK); DrawCircleLines((int)pt[i].x,(int)pt[i].y,12,ColorAlpha(EL5[i],0.16f)); }
    // Ninefold script running down both margins
    for(int col=0;col<2;col++) for(int k=0;k<26;k++){ float x= col? VW-12.f : 4.f, y=36+k*12; uint32_t h=Hash((uint32_t)k,(uint32_t)col+5);
      for(int j=0;j<3;j++) if((h>>j)&1) DrawRectangle((int)x+j*3,(int)y+(int)((h>>(j+4))%6),2,1,ColorAlpha({110,230,170,255},0.18f)); DrawRectangle((int)x+3,(int)y,1,8,ColorAlpha({110,230,170,255},0.10f)); } }
  PanelR({0,0,VW,30},P::panel,P::line);
  Title("TALENTS",10,6,20);
  Tx(c.name+" / "+sd.name+"   Lv "+std::to_string(pc.lvl),112,11,c.col);
  if(Btn({VW-60,5,52,20},"Close")||(!fresh&&(IsKeyPressed(KEY_ESCAPE)||IsKeyPressed(KEY_K)))){ ov=OV_NONE; if(gs==GS_SHIP) SaveGame(); return; }
  for(int t=0;t<2;t++){ string lb= t==0? "Class tree ("+std::to_string(pc.tp)+")" : "Subclass tree ("+std::to_string(pc.sp)+")";
    Rectangle r{316.f+t*132,5,128,20}; bool on=talentTab==t; DrawRectangleRec(r,on?P::panel2:P::panel); DrawRectangleLinesEx(r,1,on?c.col:P::line);
    bool pts= t==0?pc.tp>0:pc.sp>0; TxC(lb,r.x+r.width/2,r.y+6,pts?P::gold:(on?P::ink:P::dim));
    if(Hover(r)&&LCLK){ EatClick(); talentTab=t; } }
  if(IsKeyPressed(KEY_TAB)) talentTab^=1;
  int tree=talentTab, tiers= tree==0?4:3, br= tree==0?3:2;
  float bw=172, bh=40, colW= tree==0?200.f:250.f, x0= tree==0? 44.f : VW/2.f-colW+ (colW-bw)/2.f, y0=tree==0?62.f:72.f, rowH= tree==0?60.f:72.f;
  if(tree==0){ Tx("Earn 1 class point every level. Deeper tiers need points spent in this tree.",26,38,P::dim); }
  else { Tx(sd.name+": "+sd.desc,26,38,c.col); Tx("Earn 1 subclass point every second level.",26,50,P::dim); }
  int hovT=-1;
  for(int b=0;b<br;b++) for(int t=0;t<tiers;t++){ int idx=b*tiers+t; const TNode& n=TNodeOf(tree,idx); int rk=TRank(tree,idx);
    float x=x0+b*colW, y=y0+t*rowH; Rectangle r{x,y,bw,bh};
    if(t>0){ Color lc= rk>0? c.col : TRank(tree,idx-1)>0? P::steel : P::line; DrawRectangle((int)(x+bw/2-1),(int)(y-(rowH-bh)),2,(int)(rowH-bh),lc); }
    bool can=TalentCanBuy(tree,idx), h=Hover(r);
    Color bg= rk>0? Mix(P::panel,c.col,0.22f) : P::panel; if(h) bg=Mix(bg,WHITE,0.06f);
    DrawRectangleRec(r,bg);
    Color bc= rk>=n.maxr? c.col : can? (fmodf(T,1)<0.6f?P::gold:Mix(P::gold,P::panel,0.5f)) : rk>0? Mix(c.col,P::line,0.4f) : P::line;
    DrawRectangleLinesEx(r,1,bc); Ornament(r,rk>0?Color{200,150,80,255}:Color{120,90,52,255}); if(n.kind==TN_SKILL) DrawRectangleLinesEx({r.x-2,r.y-2,r.width+4,r.height+4},1,ColorAlpha(bc,0.5f));
    const char* tag= n.kind==TN_SKILL?"NEW": n.kind==TN_UP?"UP": n.kind==TN_STAT?"+":"PERK";
    Color tc= n.kind==TN_SKILL?P::gold: n.kind==TN_UP?P::shock: n.kind==TN_STAT?P::good:P::psi;
    DrawRectangle((int)x+1,(int)y+1,26,bh-2,ColorAlpha(tc,rk>0?0.35f:0.15f)); TxC(tag,x+14,y+bh/2-4,tc);
    string nm=n.name; Tx(nm,x+32,y+6,rk>0||can?P::ink:P::dim);
    string ln=TNodeLine(n); while(TW(ln)>bw-38&&ln.size()>4) ln.pop_back(); Tx(ln,x+32,y+18,P::faint);
    for(int k=0;k<n.maxr;k++) DrawRectangle((int)(x+32+k*9),(int)(y+bh-8),7,4,k<rk?c.col:P::line);
    if(h){ hovT=idx; if(LCLK){ EatClick(); if(TalentBuy(tree,idx)){ SFX_Play(SFX_LOOT,0.8f); if(gs==GS_MISSION){ ComputeFOV(); } } else SFX_Play(SFX_DENIED,0.6f); } } }
  for(int t=1;t<tiers;t++){ int need= tree==0?2*t:t; Tx(std::to_string(need)+(need==1?" pt":" pts"),tree==0?6.f:x0-48,y0+t*rowH+16,TreeSpent(tree)>=need?P::faint:ColorAlpha(P::blood,0.8f)); }
  // detail panel
  PanelR({8,VH-50,VW-16,44},P::panel,P::line);
  if(hovT>=0){ const TNode& n=TNodeOf(tree,hovT); string why; bool can=TalentCanBuy(tree,hovT,&why);
    Tx(string(n.name)+"   rank "+std::to_string(TRank(tree,hovT))+"/"+std::to_string(n.maxr),14,VH-46,P::ink);
    TxWrap(TNodeDesc(n),14,VH-35,VW-200,P::dim);
    Tx(can?"Click to learn":why,VW-180,VH-46,can?P::gold:P::blood); }
  else Tx("Hover a talent for details. Click to spend a point. Tab switches trees.  Abilities you learn go on T / Y / U.",14,VH-40,P::faint);
}
static void OvContext(){
  float w=40; for(auto& a:ctxActs) w=std::max(w,(float)TW(a.label)+50); float h=ctxActs.size()*16.f+4;
  float x=std::min(ctxX,VW-w-2), y=std::min(ctxY,VH-h-2);
  PanelR({x,y,w,h},{12,13,16,245},P::acc);
  for(size_t i=0;i<ctxActs.size();i++){ Action& a=ctxActs[i]; Rectangle r{x+2,y+2+i*16.f,w-4,15}; bool hv=Hover(r);
    bool ok=a.ok||(a.adj&&Dist(U[0].x,U[0].y,a.x,a.y)>1);
    if(hv) DrawRectangleRec(r,P::panel2);
    Tx(a.label,r.x+4,r.y+3,ok?(hv?WHITE:P::ink):P::faint); if(a.ap) Tx(std::to_string(a.ap)+" AP",r.x+r.width-30,r.y+3,P::gold);
    if(hv&&LCLK){ EatClick(); ov=OV_NONE; if(ok) DoAction(a); return; } }
  if(LCLK||RCLK||IsKeyPressed(KEY_ESCAPE)){ EatClick(); ov=OV_NONE; }
}
static void OvTerminal(){
  DrawRectangle(0,0,VW,VH,ColorAlpha(BLACK,0.6f));
  PanelR({120,60,400,240},{8,14,10,255},P::toxic);
  Tx("COURT WARD TERMINAL  //  SEALS CRACKED",134,70,P::toxic);
  Tx("One command before the wards reseal:",134,86,{90,140,80,255});
  const char* opts[]={"Release all door locks","Seize turrets, totems and wisps","Kill the lights (darkness, stealth)","Cycle every airlock (vents rooms to space)","Download deck plans (reveal map)","Sound the alarm (reveal all hostiles, draw them here)"};
  for(int i=0;i<6;i++){ if(Btn({134,104.f+i*28,372,24},string("> ")+opts[i],true,P::toxic)){ TermAction(i); ov=OV_NONE; return; } }
  if(IsKeyPressed(KEY_ESCAPE)){ ov=OV_NONE; termX=-1; }
}
static void OvHelp(){
  DrawRectangle(0,0,VW,VH,ColorAlpha(BLACK,0.7f)); PanelR({60,24,520,312});
  Title("FIELD MANUAL",76,34,20);
  const char* t=
   "Left click: move / attack / default action.   Right click: every action for that tile.\n"
   "WASD or arrows: step.   Space: end turn.   R: reload.   X: swap weapon.   Q / E / T / Y / U: skills.   K: talents.\n"
   "I or Tab: inventory.   G: throw first grenade.   H: use first medkit.   Esc: cancel / menu.\n"
   "1 2 3 4: cybernetic abilities (arm, leg, core, optic).   F3 or V: switch 3D / pixel view.   3D: Z / C rotate 90 deg, middle-drag orbit, wheel zoom.\n\n"
   "Every action costs AP. Moving is 1 AP per tile, opening a door adds 1. Enemies act after you.\n\n"
   "Use the ship against them: shoot fuel barrels (red) to explode them, rupture gas pipes and canisters then ignite "
   "the cloud, kick barrels into crowds, flip tables for full cover, close doors to break line of sight, shut down the "
   "generator to kill the lights and turrets, hack terminals to seize turrets or open locks, electrify water with "
   "shock weapons, shove enemies into fire, gas or through windows. Breaking a window or cycling an airlock vents "
   "the room into space and drags everything not bolted down out with it.\n\n"
   "Unaware enemies (marked ?) take automatic critical hits. Stealth and darkness keep you hidden.";
  TxWrap(t,76,62,488,P::ink,12);
  if(Btn({460,306,104,22},"Close")||IsKeyPressed(KEY_ESCAPE)) ov=OV_NONE;
}
static void OvPause(){
  DrawRectangle(0,0,VW,VH,ColorAlpha(BLACK,0.6f)); PanelR({220,90,200,208});
  Title("PAUSED",236,100,20);
  if(Btn({236,130,168,22},"Resume")) ov=OV_NONE;
  if(Btn({236,158,168,22},"Field manual")) ov=OV_HELP;
  if(gs==GS_MISSION){ if(Btn({236,186,168,22},"Quit to menu (lose mission)")){ ov=OV_NONE; gs=GS_MENU; U.clear(); } }
  else if(Btn({236,186,168,22},"Save & quit to menu")){ SaveGame(); ov=OV_NONE; gs=GS_MENU; }
  if(Btn({236,242,168,22},R3D_On()?"View: 3D  (F3)":"View: Pixel  (F3)")){ R3D_Set(!R3D_On()); SaveSettings(); }
  { static const float LV[6]={0,.25f,.45f,.6f,.8f,1.f}; auto next=[&](float v){ for(int i=0;i<6;i++) if(LV[i]>v+0.01f) return LV[i]; return 0.f; };
    string m="Music: "+std::to_string((int)lroundf(MUS_Volume()*100))+"%  (M)", f="Sound FX: "+std::to_string((int)lroundf(SFX_Volume()*100))+"%";
    PanelR({220,300,200,54});
    if(Btn({236,306,82,20},m.substr(0,m.find("  ")))){ MUS_SetVolume(next(MUS_Volume())); SaveSettings(); }
    if(Btn({322,306,82,20},f)){ SFX_SetVolume(next(SFX_Volume())); SaveSettings(); }
    TxC(string("Now playing: ")+MUS_Name(MUS_Get()),320,334,P::faint); }
  if(Btn({236,214,168,22},"Quit game")){ if(gs!=GS_MISSION) SaveGame(); CloseWindow(); exit(0); }
}

// ================================================================ mission input
static void MissionInput(){
  if(ov!=OV_NONE||U.empty()) return;
  Unit& p=U[0];
  if(IsKeyPressed(KEY_ESCAPE)){ if(TGT.on) TGT.on=false; else if(!PATH.empty()){ PATH.clear(); hasPending=false; } else ov=OV_PAUSE; return; }
  if(IsKeyPressed(KEY_I)||IsKeyPressed(KEY_TAB)){ ov=OV_INV; return; }
  if(IsKeyPressed(KEY_F1)||IsKeyPressed(KEY_SLASH)){ ov=OV_HELP; return; }
  if(phase!=0||busy>0||!PATH.empty()) return;
  if(pc.pendingLevels>0){ ov=OV_LEVEL; return; }
  if(IsKeyPressed(KEY_SPACE)||IsKeyPressed(KEY_ENTER)){ EndPlayerTurn(); return; }
  if(IsKeyPressed(KEY_R)){ Reload(); return; }
  if(IsKeyPressed(KEY_X)){ pc.aw^=1; Recalc(); ComputeFOV(); return; }
  if(IsKeyPressed(KEY_K)){ ov=OV_LEVEL; return; }
  { static const int SKEY[SKILL_SLOTS]={KEY_Q,KEY_E,KEY_T,KEY_Y,KEY_U};
    for(int s=0;s<SkillSlots();s++) if(IsKeyPressed(SKEY[s])){ int sk=SkillOf(s); const SkillDef& d=SKILLS[sk]; if(d.tg==TG_SELF) UseSkill(s,p.x,p.y); else { TGT.on=true; TGT.kind=1; TGT.arg=s; TGT.range=SkillRange(sk)?SkillRange(sk):12; } return; } }
  for(int k=0;k<4;k++) if(IsKeyPressed(KEY_ONE+k)){ int ab=CyberAbOf(k); if(!ab){ Log(string("No active cyberware in the ")+CSLOT_NAME[k]+" slot.",P::faint); return; }
    if(CYBER[ab].tg==TG_SELF) UseCyber(k,p.x,p.y); else { TGT.on=true; TGT.kind=2; TGT.arg=k; TGT.range=CyberRange(k); } return; }
  if(IsKeyPressed(KEY_G)){ for(size_t i=0;i<pc.pack.size();i++) if(ITEMS[pc.pack[i].id].kind==IK_GRENADE){ TGT.on=true; TGT.kind=0; TGT.arg=(int)i; TGT.range=ItemRange(ITEMS[pc.pack[i].id]); break; } return; }
  if(IsKeyPressed(KEY_H)){ for(size_t i=0;i<pc.pack.size();i++) if(ITEMS[pc.pack[i].id].kind==IK_MED){ UseItemAt((int)i,p.x,p.y); break; } return; }
  int mdx=0,mdy=0;
  if(IsKeyPressed(KEY_W)||IsKeyPressed(KEY_UP)) mdy=-1; if(IsKeyPressed(KEY_S)||IsKeyPressed(KEY_DOWN)) mdy=1;
  if(IsKeyPressed(KEY_A)||IsKeyPressed(KEY_LEFT)) mdx=-1; if(IsKeyPressed(KEY_D)||IsKeyPressed(KEY_RIGHT)) mdx=1;
  if((mdx||mdy)&&R3D_On()) R3D_RotateMove(mdx,mdy);
  if(mdx||mdy){ int nx=p.x+mdx, ny=p.y+mdy; int o=UnitAt(nx,ny);
    if(o>0&&U[o].team==1){ auto A=GetActions(nx,ny); for(auto& a:A) if(a.kind==AK_ATTACK){ DoAction(a); break; } }
    else if(!PlayerMove(nx,ny)){ auto A=GetActions(nx,ny); for(auto& a:A) if(a.kind!=AK_MOVE&&a.ok&&a.kind!=AK_SMASHWIN&&a.kind!=AK_CYCLE){ DoAction(a); break; } }
    return; }
  if(hx<0) return;
  if(TGT.on){
    if(RCLK){ TGT.on=false; EatClick(); return; }
    if(LCLK){ EatClick(); if(TGT.kind==2){ if(UseCyber(TGT.arg,hx,hy)) TGT.on=false; } else if(TGT.kind==1){ if(UseSkill(TGT.arg,hx,hy)) TGT.on=false; } else { int before=(int)pc.pack.size(); UseItemAt(TGT.arg,hx,hy); if((int)pc.pack.size()!=before||busy>0) TGT.on=false; } }
    return;
  }
  if(RCLK){ EatClick(); ctxActs=GetActions(hx,hy); if(!ctxActs.empty()){ ctxX=MV.x; ctxY=MV.y; ov=OV_CTX; } return; }
  if(LCLK){ EatClick();
    auto A=GetActions(hx,hy); if(A.empty()) return;
    int o=UnitAt(hx,hy);
    for(auto& a:A) if(a.kind==AK_ATTACK&&o>0){ DoAction(a); return; }
    for(auto& a:A) if(a.kind==AK_MOVE){ DoAction(a); return; }
    for(auto& a:A) if(a.kind!=AK_SMASHWIN&&a.kind!=AK_CYCLE&&a.kind!=AK_SHOVE&&a.kind!=AK_ATTACK){ DoAction(a); return; }
  }
}

static void UpdateFX(float dt){
  for(auto& q:PARTS){ q.life+=dt; q.x+=q.vx*dt; q.y+=q.vy*dt; q.vx*=0.94f; q.vy*=0.94f; }
  PARTS.erase(std::remove_if(PARTS.begin(),PARTS.end(),[](const Particle& q){return q.life>=q.max;}),PARTS.end());
  for(auto& b:BLASTS) b.t+=dt; BLASTS.erase(std::remove_if(BLASTS.begin(),BLASTS.end(),[](const Blast& b){return b.t>=b.max;}),BLASTS.end());
  for(auto& q:POPS) q.life-=dt; POPS.erase(std::remove_if(POPS.begin(),POPS.end(),[](const Popup& q){return q.life<=0;}),POPS.end());
  for(auto& t:TRACERS) t.life-=dt; TRACERS.erase(std::remove_if(TRACERS.begin(),TRACERS.end(),[](const Tracer& t){return t.life<=0;}),TRACERS.end());
  SHAKE=std::max(0.f,SHAKE-dt*30);
}

// ================================================================ autotest (screenshots + fuzzing)
static void Shot(const string& name){
  Image img=LoadImageFromTexture(target.texture); ImageFlipVertical(&img); ImageResizeNN(&img,VW*2,VH*2);
  if(gs==GS_MISSION&&!U.empty()){ Image bg=GenImageColor(VW*2,VH*2,BLACK); Image d3; if(R3D_On()) d3=R3D_Snapshot(); else { d3=LoadImageFromTexture(PXRT.texture); ImageFlipVertical(&d3); } ImageResize(&d3,VIEW_W*2,VIEW_H*2);
    ImageDraw(&bg,d3,{0,0,(float)d3.width,(float)d3.height},{0,0,(float)d3.width,(float)d3.height},WHITE);
    ImageDraw(&bg,img,{0,0,(float)img.width,(float)img.height},{0,0,(float)img.width,(float)img.height},WHITE); UnloadImage(d3); UnloadImage(img); img=bg; }
  ImageFormat(&img,PIXELFORMAT_UNCOMPRESSED_R8G8B8);
  ExportImage(img,(autodir+"/"+name).c_str()); UnloadImage(img);
}
#include "talk.inc"
#include "trailer.inc"
static int AF=0;
static void AutoStep(){
  AF++;
  if(AF==3){ crRace=2; crCls=0; crSub=1; crName="Test Captain"; }
  if(AF==5) gs=GS_CREATE;
  if(AF==8) Shot("01_create.png");
  if(AF==10){ crRace=1; crCls=2; crSub=0; NewRun(); }
  if(AF==14) Shot("02_ship.png");
  if(AF==15){ for(int k=0;k<9;k++) pc.stash.push_back(MakeInst(TIERS[k%5][k*37%TIERS[k%5].size()])); ov=OV_INV; }
  if(AF==16){ Shot("02b_armory.png");
    int ok=0; size_t st=pc.stash.size(), pk=pc.pack.size();
    DropOnStash(DA_PACK,0); ok+= pc.stash.size()==st+1;           // pack -> stash
    DropOnPack(DA_STASH,(int)pc.stash.size()-1,0); ok+= pc.pack.size()==pk; // stash -> pack
    DropOnPack(DA_EQ,EQ_HELM,-1); ok+= pc.eq[EQ_HELM].id<0;       // unequip by drag
    DropOnSlot(DA_PACK,(int)pc.pack.size()-1,EQ_HELM); ok+= pc.eq[EQ_HELM].id>=0; // re-equip
    DropOnSlot(DA_PACK,0,EQ_ARMOR);                                // wrong slot: must refuse
    DropOnSlot(DA_EQ,EQ_W1,EQ_W2); DropOnSlot(DA_EQ,EQ_W1,EQ_W2);  // swap weapons twice
    printf("DRAGTEST %d/4\n",ok); ov=OV_NONE; }
  if(AF==17) gs=GS_STARMAP;
  if(AF==20) Shot("03_starmap.png");
  if(AF==22){ pc.node=1; NODES[1].type=N_DERELICT; NODES[1].faction=F_MURMUR; Deploy(); }
  if(AF==37) R3D_Set(false);
  if(AF==39){ Shot("04a_mission_pixel.png"); R3D_Set(true); }
  if(AF==40) Shot("04_mission.png");
  if(AF==41&&gs==GS_MISSION){ // exercise every survivor dialogue branch, infected (seed%3==0) and clean
    int ok=0; for(uint32_t seed: {3u,4u}) for(int node: {0,1,2,3,4,5}){
      int sx=-1,sy=-1; for(int k=0;k<8&&sx<0;k++){ static const int DXA[8]={1,-1,0,0,1,1,-1,-1}, DYA[8]={0,0,1,-1,1,-1,1,-1}; int nx=U[0].x+DXA[k], ny=U[0].y+DYA[k]; if(Walkable(nx,ny,nullptr,false)&&UnitAt(nx,ny)<0){ sx=nx; sy=ny; } }
      if(sx<0) break; SpawnUnit(E_SURVIVOR,sx,sy,0,1); int ui=(int)U.size()-1; U[ui].seed=seed; U[ui].look=SurvivorLook(seed);
      pc.pack.push_back(MakeInst(FindItem("Med-Patch")));
      talkNpc=NPC_SURVIVOR; talkSeed=seed; talkUnit=ui; talkNode=node; talkOpts.clear(); TalkSurvivor();
      for(auto& o:talkOpts) if(o.ok&&o.label!="..."&&node==2){ o.fn(); break; }
      ok++; if(U[ui].alive&&U[ui].team!=2){ U[ui].alive=false; } }
    TEnd(); printf("TALKTEST %d/12\n",ok); fflush(stdout); }
  if(AF==41&&gs==GS_MISSION){ // fire every cybernetic ability against a real target
    const char* names[]={"Piston Arm","Grapple Arm","Mono-Lash Arm","Cannon Arm","Dash Servos","Jump-Jack Legs","Sprint Tendons","Overclock Heart","Nanite Heart","Tesla Core","Thermal Optic","Smart-Link Optic","Ghost Optic"};
    static const int DXA[8]={1,-1,0,0,1,1,-1,-1}, DYA[8]={0,0,1,-1,1,-1,1,-1};
    int ok=0, n=0;
    { int best=-1,bx=U[0].x,by=U[0].y; for(int y=0;y<MH;y++) for(int x=0;x<MW;x++){ if(!Walkable(x,y,nullptr,false)||UnitAt(x,y)>=0) continue; int sc2=0;
        for(int j=-3;j<=3;j++) for(int i=-3;i<=3;i++) if(Walkable(x+i,y+j,nullptr,false)&&UnitAt(x+i,y+j)<0) sc2++; if(sc2>best){ best=sc2; bx=x; by=y; } }
      U[0].x=bx; U[0].y=by; U[0].dx=(float)bx; U[0].dy=(float)by; ComputeFOV(); }
    for(const char* nm: names){ int id=FindItem(string(nm)+" Mk III"); if(id<0){ printf("missing %s\n",nm); continue; } n++;
      const ItemDef& d=ITEMS[id]; int sl=d.cslot; pc.eq[EQ_CARM+sl]=MakeInst(id); Recalc(); pc.ccd[sl]=0; U[0].ap=30; ComputeFOV();
      int tx=U[0].x, ty=U[0].y, spawned=-1; int tg=CYBER[d.ab].tg; int want= d.ab==CA_PUNCH||d.ab==CA_LASH? 1 : (d.ab==CA_GRAPPLE||d.ab==CA_SMARTLINK)? 3 : (d.ab==CA_DASH||d.ab==CA_LEAP||d.ab==CA_CANNON)? 2 : 0;
      if(want>0){ bool found=false; for(int w2=want;w2>=std::max(1,want-1)&&!found;w2--) for(int k=0;k<8&&!found;k++){ int ok2=1; for(int s2=1;s2<=w2;s2++){ int nx=U[0].x+DXA[k]*s2, ny=U[0].y+DYA[k]*s2; if(!Walkable(nx,ny,nullptr,false)||UnitAt(nx,ny)>=0||!At(nx,ny).vis) ok2=0; }
          if(ok2){ tx=U[0].x+DXA[k]*w2; ty=U[0].y+DYA[k]*w2; found=true; } } if(!found){ printf("CYBERTEST no room for %s\n",nm); continue; } }
      bool needFoe= d.ab==CA_PUNCH||d.ab==CA_LASH||d.ab==CA_GRAPPLE||d.ab==CA_SMARTLINK;
      if(needFoe){ SpawnUnit(E_HUSK,tx,ty,1,1); spawned=(int)U.size()-1; U[spawned].hp=U[spawned].maxhp=500; }
      if(d.ab==CA_LASH||tg==TG_SELF){ tx=U[0].x; ty=U[0].y; }
      bool r=UseCyber(sl,tx,ty); if(r) ok++; else printf("CYBERTEST fail %s\n",nm);
      if(spawned>=0) U[spawned].alive=false; }
    pc.eq[EQ_CARM]=MakeInst(FindItem("Piston Arm Saint-Grade")); pc.eq[EQ_CLEG]=MakeInst(FindItem("Dash Servos Mk II"));
    pc.eq[EQ_CCORE]=MakeInst(FindItem("Nanite Heart Mk III")); pc.eq[EQ_COPTIC]=MakeInst(FindItem("Thermal Optic Mk I"));
    for(int k=0;k<4;k++) pc.ccd[k]=0; pc.buff[B_CLOAK]=0; pc.buffT[B_CLOAK]=0; Recalc(); U[0].hp=U[0].maxhp; ComputeFOV();
    printf("CYBERTEST %d/%d\n",ok,n); fflush(stdout); }
  if(AF==41&&gs==GS_MISSION){ // learn every talent of every class/subclass and fire every ability against a real target
    static const int DXA[8]={1,-1,0,0,1,1,-1,-1}, DYA[8]={0,0,1,-1,1,-1,1,-1};
    int scls=pc.cls, ssub=pc.sub, ok=0, n=0;
    auto freeAt=[&](int dist,int& ox,int& oy){ for(int w2=dist;w2>=1;w2--) for(int k=0;k<8;k++){ bool good=true; for(int s2=1;s2<=w2;s2++){ int nx=U[0].x+DXA[k]*s2, ny=U[0].y+DYA[k]*s2; if(!Walkable(nx,ny,nullptr,false)||UnitAt(nx,ny)>=0||(At(nx,ny).p&&s2==w2)||!At(nx,ny).vis||!LOS(U[0].x,U[0].y,nx,ny)) good=false; }
        if(good){ ox=U[0].x+DXA[k]*w2; oy=U[0].y+DYA[k]*w2; return true; } } return false; };
    for(int cl=0;cl<5;cl++) for(int sb=0;sb<2;sb++){
      pc.cls=cl; pc.sub=sb; for(int i=0;i<CT_N;i++) pc.tr[i]=0; for(int i=0;i<ST_N;i++) pc.sr[i]=0; pc.tp=pc.sp=99;
      for(int pass=0;pass<30;pass++){ for(int i=0;i<CT_N;i++) TalentBuy(0,i); for(int i=0;i<ST_N;i++) TalentBuy(1,i); }
      Recalc(); U[0].hp=U[0].maxhp=99999; const ItemDef* gun=Weapon(); if(gun&&gun->mag) WeaponInst().mag=gun->mag;
      for(int s=0;s<SkillSlots();s++){ int sk=SkillOf(s); const SkillDef& d=SKILLS[sk]; n++;
        for(int k=0;k<SKILL_SLOTS;k++) pc.cd[k]=0; U[0].ap=40; pc.buff[B_CLOAK]=pc.buffT[B_CLOAK]=0; Recalc(); ComputeFOV();
        int tx=U[0].x, ty=U[0].y;
        for(int y2=U[0].y-6;y2<=U[0].y+6;y2++) for(int x2=U[0].x-6;x2<=U[0].x+6;x2++) if(InB(x2,y2)){ Cell& c2=At(x2,y2); if(c2.p==PR_CORPSE||c2.p==PR_LOOT) c2.p=0; c2.fire=0; c2.gas=0; c2.smoke=0; }
        if(d.tg==TG_SELF){ int ex,ey; if(freeAt(2,ex,ey)){ SpawnUnit(E_THUG,ex,ey,1,1); U.back().aware=true; ComputeFOV(); } }
        if(d.tg!=TG_SELF){ int want= sk==SK_BREACHBOMB||sk==SK_ACID||sk==SK_GRAVITY? 3 : sk==SK_BARRICADE||sk==SK_DEMOLISH||sk==SK_TURRET? 1 : 2;
          if(!freeAt(want,tx,ty)){ printf("TALENTTEST no room for %s\n",d.name); continue; }
          if(d.tg==TG_ENEMY||sk==SK_RHACK||sk==SK_OVERLOAD){ SpawnUnit(sk==SK_RHACK||sk==SK_OVERLOAD?E_DRONE:E_THUG,tx,ty,1,1); U.back().aware=true; }
          if(sk==SK_DEMOLISH){ At(tx,ty).p=PR_CRATE; } ComputeFOV(); }
        bool r=UseSkill(s,tx,ty); if(r) ok++; else printf("TALENTTEST fail %s (class %d sub %d)\n",d.name,cl,sb);
        for(size_t i=1;i<U.size();i++) if(U[i].team!=0||U[i].def==E_AUTOTURRET) U[i].alive=false;
        if(InB(tx,ty)&&(At(tx,ty).p==PR_CRATE)) At(tx,ty).p=0;
        U[0].brace=0; }
    }
    pc.cls=scls; pc.sub=ssub; for(int i=0;i<CT_N;i++) pc.tr[i]=0; for(int i=0;i<ST_N;i++) pc.sr[i]=0; pc.tp=pc.sp=0;
    for(int k=0;k<SKILL_SLOTS;k++) pc.cd[k]=0; for(int b=0;b<B_COUNT;b++){ pc.buff[b]=0; pc.buffT[b]=0; } Recalc(); U[0].hp=U[0].maxhp; ComputeFOV();
    printf("TALENTTEST %d/%d\n",ok,n); fflush(stdout); }
  if(AF==42){ ov=OV_INV; }
  if(AF==46) Shot("05_inventory.png");
  if(AF==48){ ov=OV_NONE; for(int k=0;k<6;k++) pc.pack.push_back(MakeInst(TIERS[3][k*17%TIERS[3].size()])); }
  if(AF==1400&&gs==GS_MISSION){ pc.tp=pc.sp=99; for(int pass=0;pass<30;pass++){ for(int i=0;i<CT_N;i++) TalentBuy(0,i); for(int i=0;i<ST_N;i++) TalentBuy(1,i); } pc.tp=pc.sp=0; Recalc(); }
  if(AF==1404&&gs==GS_MISSION) Shot("16_mission_talents.png");
  if(AF>50&&AF<2400&&gs==GS_MISSION){
    U[0].hp=U[0].maxhp; pc.hp=U[0].hp; pc.pendingLevels=0; ov=OV_NONE;
    if(phase==0&&busy<=0&&PATH.empty()){
      int r=frng.range(0,9); Unit& p=U[0];
      int tgt=-1; for(size_t i=1;i<U.size();i++) if(IsHostile((int)i)&&At(U[i].x,U[i].y).vis){ tgt=(int)i; break; }
      if(r<4&&tgt>0){ WStat w=UnitWeapon(p); if(p.ap>=w.apc&&(!w.melee||Dist(p.x,p.y,U[tgt].x,U[tgt].y)<=1)&&LOS(p.x,p.y,U[tgt].x,U[tgt].y)) DoAttack(0,U[tgt].x,U[tgt].y); else PATH=FindPath(U[tgt].x+frng.range(-1,1),U[tgt].y+frng.range(-1,1)); }
      else if(r<6){ int tx=p.x+frng.range(-8,8), ty=p.y+frng.range(-8,8); PATH=FindPath(tx,ty); if(PATH.size()>6) PATH.resize(6); }
      else if(r==6){ int tx=p.x+frng.range(-3,3), ty=p.y+frng.range(-3,3); auto A=GetActions(tx,ty); if(!A.empty()){ auto a=A[frng.range(0,(int)A.size()-1)]; if(a.kind!=AK_EXTRACT&&a.kind!=AK_ABORT) DoAction(a); } }
      else if(r==7&&!pc.pack.empty()){ int k=frng.range(0,(int)pc.pack.size()-1); const ItemDef& d=ITEMS[pc.pack[k].id]; if(d.kind>=IK_MED){ int tx=tgt>0?U[tgt].x:p.x+2, ty=tgt>0?U[tgt].y:p.y; UseItemAt(k,tx,ty); } }
      else if(r==8){ int s=frng.range(0,SkillSlots()-1); UseSkill(s,tgt>0?U[tgt].x:p.x+1,tgt>0?U[tgt].y:p.y); }
      else EndPlayerTurn();
      if(ov==OV_TERM){ TermAction(frng.range(0,5)); ov=OV_NONE; }
      if(ov==OV_LOOT) ov=OV_NONE;
    }
  }
  if(AF==600) Shot("06_mission_mid.png");
  { static vector<int> LU; static const int DXA[8]={1,-1,0,0,1,1,-1,-1}, DYA[8]={0,0,1,-1,1,-1,1,-1};
    if(AF==604&&gs==GS_MISSION){ // close-up lineup of models around the player
      int defs[]={E_SURVIVOR,E_GUNNER,E_HUSK,E_STALKER,E_BLOATER,E_DRONE,E_WARDEN,E_SURVIVOR}; int k=0;
      for(int d:defs){ for(;k<8;k++){ int x=U[0].x+DXA[k], y=U[0].y+DYA[k]; if(Walkable(x,y,nullptr,false)&&UnitAt(x,y)<0){ SpawnUnit(d,x,y,2,1); U.back().seed=k*7+1; if(d==E_SURVIVOR) U.back().look=SurvivorLook(k*3+1); LU.push_back((int)U.size()-1); k++; break; } } }
      R3D_Zoom(5.f); }
    if(AF==612) Shot("06b_closeup.png");
    if(AF==614){ for(int i:LU) if(i<(int)U.size()) U[i].alive=false; LU.clear(); R3D_Zoom(9.f); } }
  if(AF==1460) R3D_Turn(1);
  if(AF==1500) Shot("07_mission_late.png");
  if(AF==1503&&gs==GS_MISSION){ for(int j=1;j<=2;j++) for(int i=-1;i<=1;i++){ int x=U[0].x+i, y=U[0].y+j; if(InB(x,y)&&At(x,y).t==T_FLOOR&&!At(x,y).p&&UnitAt(x,y)<0){ At(x,y).t=T_WATER; At(x,y).deco=DC_CABLE; } } }
  for(int e=0;e<ENV_COUNT;e++){ if(AF==1504+e*6&&gs==GS_MISSION) MS.env=e; if(AF==1508+e*6&&gs==GS_MISSION) Shot("13_env_"+std::to_string(e)+".png"); }
  if(AF==1502) R3D_Turn(-1);
  if(AF==1540&&gs==GS_MISSION){ R3D_Set(false); for(int y=0;y<MH;y++) for(int x=0;x<MW;x++) if(Dist(x,y,U[0].x,U[0].y)<=16) At(x,y).seen=true; }
  for(int e=0;e<ENV_COUNT;e++){ if(AF==1542+e*6&&gs==GS_MISSION) MS.env=e; if(AF==1546+e*6&&gs==GS_MISSION) Shot("14_px_env_"+std::to_string(e)+".png"); }
  if(AF==1580) R3D_Set(true);
  { static int keon=-1; // lore mechanics: the Keonagma's reality warp and Overgrowth time pockets
    if(AF==1600&&gs==GS_MISSION){ MS.env=ENV_BIO; U[0].maxhp=U[0].hp=999; for(int j=-3;j<=3;j++) for(int i=-3;i<=3;i++) if(InB(U[0].x+i,U[0].y+j)&&At(U[0].x+i,U[0].y+j).t==T_FLOOR) At(U[0].x+i,U[0].y+j).tz=1;
      for(int r=3;r<=6&&keon<0;r++) for(int k=0;k<8&&keon<0;k++){ static const int DXA[8]={1,-1,0,0,1,1,-1,-1}, DYA[8]={0,0,1,-1,1,-1,1,-1}; int x=U[0].x+DXA[k]*r, y=U[0].y+DYA[k]*r;
        if(Walkable(x,y,nullptr,false)&&UnitAt(x,y)<0&&LOS(x,y,U[0].x,U[0].y)){ SpawnUnit(E_PRIME,x,y,1,3); keon=(int)U.size()-1; U[keon].aware=true; U[keon].maxhp=U[keon].hp=9999; At(x,y).tz=2; } } }
    if(AF==1690&&gs==GS_MISSION){ bool warp=false, tz=false; for(auto& l:LOGS){ if(l.first.find("rewrites the room")!=string::npos) warp=true; if(l.first.find("Time ")==0) tz=true; }
      printf("LORETEST warp=%d timepocket=%d keonagma=%d\n",warp,tz,keon>=0); fflush(stdout); }
    if(AF==1692&&gs==GS_MISSION) Shot("15_keonagma.png");
    if(AF==1694&&gs==GS_MISSION){ if(keon>=0&&keon<(int)U.size()) U[keon].alive=false; U[0].maxhp=U[0].hp=pc.maxhp; } }
  if(AF==2400){ if(gs==GS_MISSION) MissionComplete(true); }
  if(AF==2404) Shot("08_result.png");
  if(AF==2406){ gs=GS_CODEX; codexTab=3; }
  if(AF==2410) Shot("09_codex.png");
  if(AF==2412){ gs=GS_MENU; }
  if(AF==2416) Shot("10_menu.png");
  for(int k=0;k<NPC_COUNT;k++){ int b=2418+k*12; if(AF==b){ gs=GS_SHIP; OpenTalk(k,12345,-1); } if(AF==b+9) talkT=999; if(AF==b+11){ Shot("11_talk_"+std::to_string(k)+".png"); TEnd(); } }
  if(AF==2418+NPC_COUNT*12+4) Shot("12_ship_crew.png");
  { const int TB=2418+NPC_COUNT*12+6;
  if(AF==TB+0){ gs=GS_SHIP; pc.tp=6; pc.sp=3; for(int i:{0,4,8,1,2}) TalentBuy(0,i); TalentBuy(1,0); talentTab=0; ov=OV_LEVEL; }
  if(AF==TB+3) Shot("15_talents_class.png");
  if(AF==TB+4){ talentTab=1; }
  if(AF==TB+7) Shot("15b_talents_sub.png");
  if(AF==TB+8){ pc.cls=4; pc.sub=1; for(int i=0;i<CT_N;i++) pc.tr[i]=0; for(int i=0;i<ST_N;i++) pc.sr[i]=0; pc.tp=9; pc.sp=4; for(int i:{0,4,8,1,5,2,6}) TalentBuy(0,i); for(int i:{0,3,1}) TalentBuy(1,i); talentTab=0; Recalc(); }
  if(AF==TB+11) Shot("15c_talents_void.png");
  if(AF==TB+12){ talentTab=1; }
  if(AF==TB+15) Shot("15d_talents_void_sub.png");
  if(AF==TB+16){ ov=OV_NONE; }
  }
  if(AF==2418+NPC_COUNT*12+26){ printf("AUTOTEST OK items=%zu kills=%d turns=%d lvl=%d\n",ITEMS.size(),pc.kills,MS.turn,pc.lvl); fflush(stdout); CloseWindow(); exit(0); }
}

// ================================================================ main

// windowless logic test: item text for every item + drag/drop fuzz, no save file touched
extern "C" { int glfwInit(void); void* glfwGetPrimaryMonitor(void); }
static int MapDump(int seed,int fac){
  BuildData(); pc=Player(); Recalc(); pc.hp=pc.maxhp; GenMission((uint32_t)seed,0,1,fac,false);
  const char* PC=" CbgTGLm-tKx*~#BcSVPEW"; // prop glyphs by PR_ index
  int cnt[RT_COUNT]={0};
  for(int y=0;y<MH;y++){ string row; for(int x=0;x<MW;x++){ const Cell& c=At(x,y); char ch=' ';
      switch(c.t){ case T_FLOOR: ch= c.deco? ".rh~d,bo>%lks"[c.deco] : '.'; break; case T_GRATE: ch=':'; break; case T_WALL: ch='#'; break; case T_DOOR: case T_DOOR_OPEN: ch='+'; break; case T_DOOR_LOCKED: ch='X'; break;
        case T_WATER: ch='w'; break; case T_WINDOW: ch='='; break; case T_VENT: ch='v'; break; case T_EXTRACT: ch='E'; break; case T_AIRLOCK: ch='A'; break; default: ch=c.t==T_SPACE?' ':'?'; }
      if(c.p&&c.p<PR_COUNT) ch=PC[c.p]; if(UnitAt(x,y)==0) ch='@'; row+=ch; }
    printf("%s\n",row.c_str()); }
  std::map<int,int> rooms; for(int i=0;i<MW*MH;i++) if(M[i].room>=0) rooms[M[i].room]=M[i].rt; for(auto& kv:rooms) cnt[kv.second]++;
  printf("env=%s rooms:",ENV_NAME[MS.env]); for(int i=0;i<RT_COUNT;i++) if(cnt[i]) printf(" %s=%d",RT_NAME[i],cnt[i]); printf("\n");
  return 0; }
static int LogicTest(){
  BuildData(); size_t chars=0;
  for(auto& d:ITEMS) chars+=ItemStatText(d).size();
  int fails=0; Rng r; r.seed(1234);
  auto count=[&](){ int n=(int)pc.pack.size()+(int)pc.stash.size(); for(int e=0;e<EQ_COUNT;e++) n+=pc.eq[e].id>=0; return n; };
  for(int run=0;run<30;run++){
    pc=Player(); pc.race=run%6; pc.cls=run%5; pc.sub=run%2; gs=GS_SHIP;
    for(auto& k:CLASSES[pc.cls].kit){ int id=FindItem(k.first); if(id<0){ printf("missing kit item %s\n",k.first.c_str()); fails++; continue; } PackAdd(MakeInst(id,k.second)); }
    for(int k=0;k<20;k++) pc.stash.push_back(RandomLoot(1+run%5,run%4));
    Recalc(); int before=count();
    for(int step=0;step<4000;step++){
      int op=r.range(0,4), a=r.range(1,3), i= a==DA_EQ? r.range(0,EQ_COUNT-1) : r.range(0,30);
      if(op==0) DropOnSlot(a,i,r.range(0,EQ_COUNT-1)); else if(op==1) DropOnPack(a,i,r.range(-1,30)); else if(op==2) DropOnStash(a,i);
      for(int e=0;e<EQ_COUNT;e++) if(pc.eq[e].id>=0&&!FitsSlot(pc.eq[e].id,e)){ printf("bad slot %d\n",e); fails++; pc.eq[e]=Inst(); }
      if((int)pc.pack.size()>PACK_MAX){ printf("pack overflow\n"); fails++; break; }
    }
    if(count()!=before){ printf("item count %d -> %d (run %d)\n",before,count(),run); fails++; }
  }
  // talent trees: every node buyable in order, every upgrade targets a skill the character actually has, 5 distinct skills
  for(int cl=0;cl<5;cl++) for(int sb=0;sb<2;sb++){
    pc=Player(); pc.cls=cl; pc.sub=sb; gs=GS_SHIP; pc.tp=pc.sp=99;
    if(TalentCanBuy(0,3)){ printf("tier gate missing class %d\n",cl); fails++; }
    for(int pass=0;pass<30;pass++){ for(int i=0;i<CT_N;i++) TalentBuy(0,i); for(int i=0;i<ST_N;i++) TalentBuy(1,i); }
    for(int t=0;t<2;t++) for(int i=0;i<(t?ST_N:CT_N);i++) if(TRank(t,i)!=TNodeOf(t,i).maxr){ printf("node %s not learnable\n",TNodeOf(t,i).name); fails++; }
    if(SkillSlots()!=SKILL_SLOTS){ printf("class %d sub %d has %d skills\n",cl,sb,SkillSlots()); fails++; }
    vector<int> have; for(int s=0;s<SkillSlots();s++){ int sk=SkillOf(s); if(sk==SK_NONE||std::count(have.begin(),have.end(),sk)){ printf("bad skill slot %d\n",s); fails++; } have.push_back(sk); }
    for(int t=0;t<2;t++) for(int i=0;i<(t?ST_N:CT_N);i++){ const TNode& nd=TNodeOf(t,i); if(nd.kind==TN_UP&&!std::count(have.begin(),have.end(),nd.arg)){ printf("upgrade %s targets a missing skill\n",nd.name); fails++; } }
    Recalc(); if(SkillCD(SkillOf(0))<1){ printf("cooldown below 1\n"); fails++; }
  }
  { // Bloom (LORE.md): thresholds, mutation, Gwantso halving, purge tonics
    pc=Player(); pc.race=0; pc.cls=0; gs=GS_SHIP; Recalc(); int acc0=pc.st[ST_ACC], ess0=pc.st[ST_PSI];
    AddBloom(55); if(pc.bloom!=55||pc.st[ST_ACC]!=acc0-5||pc.st[ST_PSI]!=ess0+10){ printf("bloom50 fail %d %d %d\n",pc.bloom,pc.st[ST_ACC],pc.st[ST_PSI]); fails++; }
    int bsum=0; for(int i=0;i<ST_COUNT;i++) bsum+=abs(pc.bonus[i]);
    AddBloom(60); int bsum2=0; for(int i=0;i<ST_COUNT;i++) bsum2+=abs(pc.bonus[i]); if(pc.bloom!=60||bsum2<=bsum){ printf("mutation fail %d\n",pc.bloom); fails++; }
    pc=Player(); pc.race=1; AddBloom(20); if(pc.bloom!=10){ printf("gwantso bloom fail %d\n",pc.bloom); fails++; }
    for(const char* nm: {"Gwantso Ink Draught","Leadroot Tonic"}){ int id=FindItem(nm); if(id<0){ printf("missing %s\n",nm); fails++; continue; }
      pc=Player(); pc.bloom=70; Recalc(); pc.pack.push_back(MakeInst(id)); UseItemAt(0,0,0); if(pc.bloom>=70||!pc.pack.empty()){ printf("%s fail bloom=%d\n",nm,pc.bloom); fails++; } }
    if(AmbientBloom(ENV_SCRAP)<=0||AmbientBloom(ENV_HULL)!=0){ printf("ambient fail\n"); fails++; }
    pc=Player(); gs=GS_MENU; }
  printf("LOGICTEST %s items=%zu text=%zu fails=%d\n",fails?"FAIL":"OK",ITEMS.size(),chars,fails);
  return fails?1:0;
}
int main(int argc,char** argv){
  for(int i=1;i<argc;i++) if(string(argv[i])=="--logictest") return LogicTest();
  for(int i=1;i+1<argc;i++) if(string(argv[i])=="--musicdump"){ int bad=0; for(int c=0;c<MU_COUNT;c++){ float pk=0,rms=0; string path=string(argv[i+1])+"/mu_"+std::to_string(c)+".wav"; MUS_RenderWav(c,40.f,path.c_str(),&pk,&rms);
      printf("%-20s peak %.2f rms %.3f\n",MUS_Name(c),pk,rms); if(pk<0.05f||rms<0.01f) bad++; }
      bool sok=SFX_RenderWav((string(argv[i+1])+"/sfx_all.wav").c_str()); return (bad||!sok)?1:0; }
  for(int i=1;i+2<argc;i++) if(string(argv[i])=="--mapdump") return MapDump(atoi(argv[i+1]),atoi(argv[i+2]));
  for(int i=1;i<argc;i++) if(string(argv[i])=="--autotest"&&i+1<argc){ autotest=true; autodir=argv[i+1]; }
  string recDir; for(int i=1;i+1<argc;i++) if(string(argv[i])=="--record-trailer") recDir=argv[i+1];
  bool forceTrailer=false; for(int i=1;i<argc;i++) if(string(argv[i])=="--trailer") forceTrailer=true;
  // raylib segfaults if macOS gives us no display (screen asleep/locked): bail out cleanly instead
  if(!glfwInit()||!glfwGetPrimaryMonitor()){ fprintf(stderr,"VOIDHAUL: no display available (is the screen asleep or locked?)\n"); return 2; }
  SetConfigFlags(FLAG_WINDOW_RESIZABLE|FLAG_VSYNC_HINT|((autotest||!recDir.empty())?FLAG_WINDOW_HIDDEN:0));
  InitWindow(VW*2,VH*2,"VOIDHAUL");
  SetWindowMinSize(VW,VH); SetExitKey(KEY_NULL); SetTargetFPS(60);
  if(!autotest&&recDir.empty()) MUS_Init();
  BuildData(); BuildArt(); PXA_Build(); BuildPeople(); LoadSettings(); R3D_Init();
  target=LoadRenderTexture(VW,VH); SetTextureFilter(target.texture,TEXTURE_FILTER_POINT);
  for(auto& s:STARS){ s.x=(float)frng.range(0,VW); s.y=(float)frng.range(0,VH); s.s=(float)frng.range(4,60); s.b=(float)frng.range(60,230); }
  if(!recDir.empty()){ RunTrailer(true,recDir); CloseWindow(); return 0; }
  // engine mods: --mod DIR loads JSON data + models, --level FILE plays a level made in the editor
  { string modDir, levelFile; for(int i=1;i+1<argc;i++){ if(string(argv[i])=="--mod") modDir=argv[i+1]; if(string(argv[i])=="--level") levelFile=argv[i+1]; }
    if(!modDir.empty()) printf("%s\n",MOD_LoadIntoGame(modDir).c_str());
    if(!levelFile.empty()){ Level lv; string err;
      if(!LV_Load(lv,levelFile,&err)){ fprintf(stderr,"VOIDHAUL: %s\n",err.c_str()); CloseWindow(); return 1; }
      levelMode=true; LV_MakeCharacter(0,0,0); GenSector(); pc.node=0;
      if(!LV_Apply(lv,&err)){ fprintf(stderr,"VOIDHAUL: level not playable: %s\n",err.c_str()); CloseWindow(); return 1; }
      MOD_SetDecor(lv.decor); gs=GS_MISSION; R3D_Set(true); phase=0; busy=0; PATH.clear(); hasPending=false; TGT.on=false; ov=OV_NONE;
      Recalc(); MS.turn=0; StartPlayerTurn(); camX=U[0].x*16.f-VIEW_W/2; camY=U[0].y*16.f-VIEW_H/2; introSeen=true;
      Log("Custom level: "+lv.name+".  "+OBJ_NAME[lv.objective]+", then extract.",P::acc); } }
  if(!autotest&&!levelMode&&(forceTrailer||!introSeen)) wantTrailer=true;
  while(!WindowShouldClose()){
    if(wantTrailer){ wantTrailer=false; RunTrailer(false); if(!introSeen){ introSeen=true; SaveSettings(); } continue; }
    float dt=std::min(GetFrameTime(),0.05f); if(autotest) dt=1/30.f; T+=dt;
    int W=GetScreenWidth(), H=GetScreenHeight(); float sc=std::min((float)W/VW,(float)H/VH); if(sc>=1) sc=floorf(sc);
    float offX=(W-VW*sc)/2, offY=(H-VH*sc)/2;
    Vector2 m=GetMousePosition(); MV={(m.x-offX)/sc,(m.y-offY)/sc};
    LCLK=IsMouseButtonPressed(MOUSE_BUTTON_LEFT); RCLK=IsMouseButtonPressed(MOUSE_BUTTON_RIGHT); WHEEL=GetMouseWheelMove();
    if(IsKeyPressed(KEY_F11)||(IsKeyDown(KEY_LEFT_ALT)&&IsKeyPressed(KEY_ENTER))) ToggleBorderlessWindowed();
    UpdateFX(dt);
    UpdateMusic(dt);
    if(IsKeyPressed(KEY_M)&&ov!=OV_TERM){ static float lastVol=0.6f; if(MUS_Volume()>0){ lastVol=MUS_Volume(); MUS_SetVolume(0); } else MUS_SetVolume(lastVol); SaveSettings(); }
    if(gs==GS_MISSION){
      if(ov==OV_NONE&&(IsKeyPressed(KEY_F3)||IsKeyPressed(KEY_V))){ R3D_Set(!R3D_On()); SaveSettings(); }
      hx=hy=-1; if(MV.x>=0&&MV.x<VIEW_W&&MV.y>=0&&MV.y<VIEW_H){
        if(R3D_On()){ int tx,ty; if(R3D_Pick(MV,tx,ty)){ hx=tx; hy=ty; } }
        else { hx=(int)floorf((MV.x+camX)/16); hy=(int)floorf((MV.y+camY)/16); }
        if(hx>=0&&!InB(hx,hy)) hx=hy=-1; }
      if(R3D_On()&&ov==OV_NONE) R3D_Input(MV.x>=0&&MV.x<VIEW_W&&MV.y>=0&&MV.y<VIEW_H?WHEEL:0);
      UpdateTurns(dt);
      if(!R3D_On()&&!U.empty()){ ComputePathPreview(); PX_Render(); }
      if(R3D_On()&&!U.empty()){ ComputePathPreview(); R3D_Render((int)std::max(1.f,sc),hx,hy,PV3,PV3ok,TGT.on,TGT.range,ov==OV_NONE); }
    }
    BeginTextureMode(target);
    UIBLOCK= ov!=OV_NONE;
    switch(gs){
      case GS_MENU: ScreenMenu(); break;
      case GS_CREATE: ScreenCreate(); break;
      case GS_CODEX: ScreenCodex(); break;
      case GS_SHIP: ScreenShip(); if(ov==OV_NONE&&IsKeyPressed(KEY_ESCAPE)) ov=OV_PAUSE; if(ov==OV_NONE&&pc.pendingLevels>0) ov=OV_LEVEL; break;
      case GS_STARMAP: ScreenStarmap(); break;
      case GS_EVENT: ScreenEvent(); break;
      case GS_BRIEF: ScreenBrief(); break;
      case GS_RESULT: ScreenResult(); break;
      case GS_GAMEOVER: ScreenEnd(false); break;
      case GS_VICTORY: ScreenEnd(true); break;
      case GS_MISSION:
        DrawMission(); DrawSidebar(); DrawLog();
        if(ov==OV_NONE) MissionInput();
        break;
    }
    { static int prevOv=OV_NONE; if(ov!=prevOv&&prevOv==OV_NONE) LCLK=false; prevOv=ov; }
    UIBLOCK=false;
    switch(ov){
      case OV_INV: OvInventory(); break; case OV_LOOT: OvLoot(); break; case OV_SHOP: OvShop(); break; case OV_LEVEL: OvLevel(); break;
      case OV_CTX: OvContext(); break; case OV_TERM: OvTerminal(); break; case OV_PAUSE: OvPause(); break; case OV_HELP: OvHelp(); break; case OV_TALK: OvTalk(); break;
    }
    if(ov==OV_SHOP&&gs!=GS_SHIP) ov=OV_NONE;
    EndTextureMode();
    BeginDrawing(); ClearBackground(BLACK);
    if(gs==GS_MISSION&&R3D_On()&&!U.empty()) R3D_DrawToScreen({offX,offY,VIEW_W*sc,VIEW_H*sc});
    if(gs==GS_MISSION&&!R3D_On()&&!U.empty()&&PXRT.id) DrawTexturePro(PXRT.texture,{0,0,(float)PXRT.texture.width,-(float)PXRT.texture.height},{offX,offY,VIEW_W*sc,VIEW_H*sc},{0,0},0,WHITE);
    DrawTexturePro(target.texture,{0,0,(float)VW,-(float)VH},{offX,offY,VW*sc,VH*sc},{0,0},0,WHITE);
    // CRT post: scanlines + vignette
    for(int y=(int)offY;y<offY+VH*sc;y+=(int)std::max(2.f,sc)) DrawRectangle((int)offX,y,(int)(VW*sc),1,ColorAlpha(BLACK,0.16f));
    int vg=(int)(40*sc);
    DrawRectangleGradientV((int)offX,(int)offY,(int)(VW*sc),vg,ColorAlpha(BLACK,0.35f),BLANK);
    DrawRectangleGradientV((int)offX,(int)(offY+VH*sc-vg),(int)(VW*sc),vg,BLANK,ColorAlpha(BLACK,0.35f));
    EndDrawing();
    if(autotest) AutoStep();
  }
  MUS_Shutdown(); CloseWindow();
  return 0;
}
