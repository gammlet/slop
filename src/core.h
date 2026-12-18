// VOIDHAUL - shared declarations
#pragma once
#include "raylib.h"
#include <string>
#include <vector>
#include <map>
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
using std::string; using std::vector;

constexpr int VW=640, VH=360, TS=16, MW=60, MH=44;
constexpr int VIEW_W=448, VIEW_H=286;
constexpr int PACK_MAX=24;

// ---------------------------------------------------------------- RNG
struct Rng{
  uint64_t s=88172645463325252ULL;
  void seed(uint64_t v){ s=v*2654435761ULL+0x9E3779B97F4A7C15ULL; if(!s)s=1; next(); next(); }
  uint64_t next(){ s^=s<<13; s^=s>>7; s^=s<<17; return s; }
  int range(int a,int b){ if(b<=a) return a; return a+(int)(next()%(uint64_t)(b-a+1)); }
  bool chance(int p){ return range(1,100)<=p; }
  float f(){ return (float)((next()>>11)*(1.0/9007199254740992.0)); }
};
extern Rng rng, frng;
inline uint32_t Hash(uint32_t a,uint32_t b=0){ uint32_t h=a*0x9E3779B1u ^ (b*0x85EBCA6Bu+0x7F4A7C15u); h^=h>>16; h*=0x85EBCA6Bu; h^=h>>13; h*=0xC2B2AE35u; h^=h>>16; return h; }

// ---------------------------------------------------------------- palette
namespace P{
inline const Color bg{11,10,14,255}, panel{20,19,23,255}, panel2{31,28,32,255}, line{74,66,56,255},   // bronze-tinged frames over lacquer-dark panels
  ink{216,207,188,255}, dim{142,137,124,255}, faint{84,82,78,255}, acc{224,98,46,255},
  blood{170,34,30,255}, toxic{134,186,60,255}, psi{160,112,240,255}, shock{98,200,232,255},
  gold{224,186,82,255}, good{112,190,102,255}, fire{255,142,42,255}, steel{122,130,142,255};
}

// ---------------------------------------------------------------- stats & perks
enum Stat{ST_HP,ST_AP,ST_ACC,ST_DODGE,ST_ARMOR,ST_MDMG,ST_RDMG,ST_CRIT,ST_SIGHT,ST_STEALTH,ST_HACK,ST_HEAL,ST_RFIRE,ST_RTOX,ST_RSHOCK,ST_PSI,ST_COUNT};
extern const char* STAT_NAME[ST_COUNT];
extern const bool STAT_ISPCT[ST_COUNT];

enum Perk{P_NONE,P_VAMPIRIC,P_KILL_AP,P_EXPLODE_KILL,P_INCENDIARY,P_SHOCK,P_PHASE,P_KEYMASTER,P_VENTCRAWL,P_SECOND_WIND,
  P_SILENT,P_PIERCE,P_RICOCHET,P_REGEN,P_TOXBLOOD,P_THORNS,P_LUCKY,P_FLEET,P_SCAVENGER,P_AMMO_SAVER,P_BERSERK,P_FEARSOME,
  P_GAS_IMMUNE,P_FIRE_IMMUNE,P_ANCHOR,P_DOUBLE_TAP,P_CLEAVE,P_KNOCKBACK,P_EXECUTE,P_MURMUR_SIGHT,P_OVERCLOCK,P_CORROSIVE,
  P_STUN,P_HUNTER,P_MEDIC,P_GRENADIER,P_COOLDOWN,P_COUNT};
struct PerkDef{ const char* name; const char* noun; const char* desc; };
extern PerkDef PERKS[P_COUNT];

enum DmgType{DT_KIN,DT_FIRE,DT_SHOCK,DT_TOX,DT_PSI,DT_BLAST};
extern const char* DT_NAME[];

// ---------------------------------------------------------------- items
enum ItemKind{IK_WEAPON,IK_ARMOR,IK_HELM,IK_IMPLANT,IK_TRINKET,IK_MED,IK_DRUG,IK_GRENADE,IK_TOOL,IK_AMMO,IK_FUEL,IK_CYBER,IK_COUNT};
extern const char* IK_NAME[];
enum Buff{B_ACC,B_MDMG,B_CLOAK,B_ARMOR,B_REGEN,B_PSI,B_RTOX,B_RFIRE,B_SIGHT,B_COUNT};
enum Gren{G_FRAG,G_FIRE,G_EMP,G_GAS,G_SMOKE,G_FLASH,G_CRYO,G_VOID,G_CLUSTER,G_SHOCK};
enum Tool{TL_BREACH,TL_SPIKE,TL_LOCKPICK,TL_TORCH,TL_SCANNER,TL_DECOY,TL_COVER,TL_TURRET,TL_DRONE,TL_MINE};

struct ItemDef{
  int id=0; string name, desc; int kind=0, tier=0, value=10, icon=0;
  bool melee=false; int dmin=0,dmax=0,range=1,ap=2,mag=0,acc=0,shots=1,aoe=0,dt=0,noise=6;
  int flat[ST_COUNT]={}; int pct[ST_COUNT]={}; int perk=0; int cslot=-1, ab=0; // cybernetics: body slot + active ability
  int sub=0, power=0, dur=0, stack=1;
};
extern vector<ItemDef> ITEMS;
extern vector<int> TIERS[5];
struct Inst{ int id=-1, n=1, mag=0; };
int FindItem(const string& name);
Inst MakeInst(int id,int n=1);
Inst RandomLoot(int maxTier,int faction);
Color TierColor(int t);
string ItemStatText(const ItemDef& d);

// ---------------------------------------------------------------- races / classes / skills
enum TG{TG_SELF,TG_ENEMY,TG_TILE};
enum Skill{SK_NONE,SK_CHARGE,SK_BRACE,SK_DEMOLISH,SK_AIMED,SK_OVERWATCH,SK_FAN,SK_RHACK,SK_TURRET,SK_OVERLOAD,SK_PATCH,SK_ADRENAL,SK_TOXCLOUD,SK_SPIKE,SK_BLINK,SK_DOMINATE,
  SK_SLAM,SK_WARCRY,SK_IMMOVABLE,SK_BREACHBOMB,SK_RICOCHET,SK_STEADY,SK_KILLSHOT,SK_QUICKDRAW,SK_ARC,SK_BLACKOUT,
  SK_BARRICADE,SK_CLOAKFIELD,SK_DART,SK_TRIAGE,SK_STIMS,SK_ACID,SK_SCREAM,SK_GRAVITY,SK_SWAP,SK_HYSTERIA,SK_COUNT};
struct SkillDef{ const char* name; const char* desc; int ap, cd, range, tg; };
extern SkillDef SKILLS[SK_COUNT];
struct RaceDef{ string name, tag, lore, trait; int flat[ST_COUNT]={}; int pct[ST_COUNT]={}; vector<int> perks; int sprite=0; bool vent=false, mech=false; };
struct SubDef{ string name, desc; int skill=0; int flat[ST_COUNT]={}; int perk=0; };
struct ClassDef{ string name, tag, lore; int flat[ST_COUNT]={}; int skill=0; SubDef sub[2]; vector<std::pair<string,int>> kit; Color col; };
extern vector<RaceDef> RACES; extern vector<ClassDef> CLASSES;
// talent trees: class tree = 3 branches x 4 tiers (index branch*4+tier), subclass tree = 2 branches x 3 tiers (branch*3+tier)
enum TNK{TN_SKILL,TN_UP,TN_STAT,TN_PERK};
struct TNode{ const char* name; const char* desc; int kind, arg, v, maxr, cdm, apm, rngm, powm; };
constexpr int CT_N=12, ST_N=6, SKILL_SLOTS=5;
extern TNode CTREE[5][CT_N]; extern TNode STREE[5][2][ST_N];

// ---------------------------------------------------------------- enemies
enum Faction{F_MURMUR,F_REAVER,F_MACHINE};
extern const char* FACTION_NAME[3];
enum EFlag{EF_FLY=1,EF_STATIC=2,EF_EXPLODE=4,EF_MACHINE=8,EF_BOSS=16,EF_NODOOR=32,EF_SPAWNER=64,EF_IGNITE=128,EF_HACKABLE=256};
struct EnemyDef{ string name; int faction,hp,ap,acc,dodge,armor; bool melee; int dmin,dmax,range,apc,shots,aoe,dt,sprite,xp,flags,sight; string desc; };
enum EID{E_HUSK,E_SPITTER,E_BLOATER,E_STALKER,E_WRETCH,E_BROOD,E_THUG,E_GUNNER,E_SCATTER,E_PYRO,E_CHIEF,E_DRONE,E_TURRET,E_WARDEN,E_HUNTER,E_PRIME,E_DECOY,E_AUTOTURRET,E_SURVIVOR,E_COUNT};
extern vector<EnemyDef> ENEMIES;

void BuildData();
extern const char* LORE_MAIN;
extern const char* LORE_ENDING;

// ---------------------------------------------------------------- sprites
enum Spr{SP_FLOOR,SP_FLOOR2,SP_FLOOR3,SP_GRATE,SP_WALL,SP_WALLF,SP_DOOR,SP_DOOR_OPEN,SP_DOOR_LOCK,SP_WINDOW,SP_WINDOW_BRK,SP_VENT,
  SP_WATER,SP_AIRLOCK,SP_AIRLOCK_OPEN,SP_EXTRACT,SP_RUBBLE,SP_SHUTTER,
  SP_CRATE,SP_BARREL,SP_GAS,SP_TERMINAL,SP_TERMINAL_OFF,SP_GENERATOR,SP_GENERATOR_OFF,SP_LOCKER,SP_LOCKER_OPEN,SP_MEDST,SP_MEDST_OFF,SP_PIPE,SP_PIPE_BRK,
  SP_TABLE,SP_TABLE_FLIP,SP_CORE,SP_CORPSE,SP_LOOT,SP_MINE,SP_COVER,
  SP_HUMAN,SP_KHARN,SP_SKRIT,SP_VEL,SP_CHASSIS,SP_GORVAK,
  SP_HUSK,SP_SPITTER,SP_BLOATER,SP_STALKER,SP_WRETCH,SP_BROOD,SP_THUG,SP_GUNNER,SP_SCATTER,SP_PYRO,SP_CHIEF,
  SP_DRONE,SP_TURRET,SP_MECH,SP_HUNTER,SP_PRIME,SP_DECOY,SP_AUTOTURRET,
  SP_I_BLADE,SP_I_PISTOL,SP_I_RIFLE,SP_I_SHOTGUN,SP_I_HEAVY,SP_I_ENERGY,SP_I_PSI,SP_I_ARMOR,SP_I_HELM,SP_I_IMPLANT,SP_I_TRINKET,
  SP_I_RELIC,SP_I_MED,SP_I_DRUG,SP_I_GREN,SP_I_TOOL,SP_I_AMMO,SP_I_FUEL,SP_I_CARM,SP_I_CLEG,SP_I_CCORE,SP_I_COPTIC,SP_COUNT};
void BuildArt();
void DrawSpr(int id,float x,float y,Color tint=WHITE,bool flip=false,float scale=1);
void DrawMask(int id,float x,float y,Color tint,bool flip=false,float scale=1);
bool HasMask(int id);
// detailed 24x24 characters + animated portraits (people.cpp)
enum LookId{LK_DRIFT,LK_KHARN,LK_SKRIT,LK_VEL,LK_CHASSIS,LK_GORVAK,
  LK_THUG,LK_GUNNER,LK_SCATTER,LK_PYRO,LK_CHIEF,LK_HUSK,LK_SPITTER,LK_WRETCH,LK_STALKER,
  LK_YSOLDE,LK_RIVET,LK_DOC,LK_SQUEAK,LK_BRANNOC,LK_DUNNA,LK_SURV0,LK_SURV1,LK_SURV2,LK_SURV3,LK_SURV4,LK_COUNT};
enum NPCId{NPC_YSOLDE,NPC_RIVET,NPC_DOC,NPC_SQUEAK,NPC_BRANNOC,NPC_DUNNA,NPC_SURVIVOR,NPC_COUNT};
void BuildPeople();
int RaceLook(int race); int EnemyLook(int def); int SurvivorLook(uint32_t seed); bool LookMasked(int look);
void DrawPerson(int look,float x,float y,Color maskCol,bool flip=false,float scale=1,int breath=0,Color tint=WHITE);
void DrawPortrait(int npc,uint32_t seed,float x,float y,int scale,bool talking,float t);

// text & widgets (virtual coords)
void Tx(const string& s,float x,float y,Color c=P::ink,int size=10);
void TxC(const string& s,float cx,float y,Color c=P::ink,int size=10);
int TW(const string& s,int size=10);
int TxWrap(const string& s,float x,float y,int w,Color c=P::ink,int lh=11);
void PanelR(Rectangle r,Color fill=P::panel,Color edge=P::line);
bool Btn(Rectangle r,const string& label,bool enabled=true,Color hl=P::acc);
void Bar(float x,float y,float w,float h,float v,float mx,Color c);
bool Hover(Rectangle r);
extern bool UIBLOCK; // true while drawing the screen underneath an open overlay
extern Vector2 MV; extern bool LCLK, RCLK; extern float WHEEL;
inline void EatClick(){ LCLK=false; RCLK=false; }

// ---------------------------------------------------------------- world
enum Tile:uint8_t{T_SPACE,T_FLOOR,T_GRATE,T_WALL,T_DOOR,T_DOOR_OPEN,T_DOOR_LOCKED,T_WINDOW,T_WINDOW_BROKEN,T_VENT,T_WATER,T_AIRLOCK,T_AIRLOCK_OPEN,T_EXTRACT,T_RUBBLE,T_SHUTTER};
enum Prop:uint8_t{PR_NONE,PR_CRATE,PR_BARREL,PR_GAS,PR_TERMINAL,PR_GENERATOR,PR_LOCKER,PR_MEDST,PR_PIPE,PR_TABLE,PR_CORE,PR_CORPSE,PR_LOOT,PR_MINE,PR_COVER,
  PR_BUNK,PR_CONSOLE,PR_SHELF,PR_TANK,PR_PLANTER,PR_MACHINE,PR_BENCH,PR_COUNT};
// room themes: set per room by GenMission, read by both renderers for floor/wall style
enum RoomTheme:uint8_t{RT_HALL,RT_QUARTERS,RT_MESS,RT_CARGO,RT_MEDBAY,RT_LAB,RT_ENGINE,RT_BRIDGE,RT_ARMORY,RT_HYDRO,RT_COUNT};
// non-blocking floor decoration (Cell.deco); purely visual
enum Deco:uint8_t{DC_NONE,DC_RUG,DC_HAZARD,DC_CABLE,DC_DRAIN,DC_PAPERS,DC_BONES,DC_OIL,DC_ARROW,DC_GRILLE,DC_LIGHTSTRIP,DC_CRACKS,DC_SEAT,DC_COUNT};
extern const char* RT_NAME[RT_COUNT];
struct Cell{ uint8_t t=T_SPACE,p=0,ps=0,fire=0,gas=0,smoke=0,decal=0,elec=0,var=0,rt=0,deco=0,tz=0; /* tz: Overgrowth time pocket 1=slow 2=fast */ bool seen=false,vis=false; int16_t room=-1; };
extern Cell M[MW*MH];
inline bool InB(int x,int y){ return x>=0&&y>=0&&x<MW&&y<MH; }
inline Cell& At(int x,int y){ return M[y*MW+x]; }
inline int Idx(int x,int y){ return y*MW+x; }
extern std::map<int,vector<Inst>> LOOT;

struct Unit{
  int x=0,y=0,hp=1,maxhp=1,ap=0,maxap=0,def=-1,team=1;
  bool alive=true, aware=false; int lkx=-1,lky=-1;
  int stun=0,burn=0,poison=0,bleed=0,dom=0,brace=0,ow=0,panic=0,armorDmg=0,life=-1,steps=0;
  float dx=0,dy=0,flash=0; bool face=false; int look=-1; uint32_t seed=0; bool boss=false; float hpScale=1; int dmgBonus=0;
};
extern vector<Unit> U;

struct Mission{ int type=0,faction=0,depth=1; string name,brief; bool hasCore=false,gotCore=false; int exX=0,exY=0;
  int env=0; bool lights=true; int turn=0,reward=0,kills=0,bossIdx=-1; bool bossDead=false; bool over=false; int lootValue=0; int xpGained=0; };
extern Mission MS;
struct Breach{ int x,y,t; };
extern vector<Breach> BREACHES;

void GenMission(uint32_t seed,int nodeType,int depth,int faction,bool boss);
bool Opaque(int x,int y);
bool PropBlocks(int p);
bool Walkable(int x,int y,const Unit* u,bool allowDoor=true);
bool CanStep(int x,int y,int nx,int ny,const Unit* u);
bool LOS(int x1,int y1,int x2,int y2);
vector<std::pair<int,int>> Line(int x1,int y1,int x2,int y2);
void ComputeFOV();
int UnitAt(int x,int y);
void DistMap(int gx,int gy,const Unit* u,vector<int>& out,bool ignoreUnits=true);
void EnvTick();
void Explode(int x,int y,int r,int dmg,int dt,bool fire,int src=-1);
void IgniteGas(int x,int y);
void ShockWater(int x,int y,int dmg,int src);
void StartBreach(int x,int y);
void AddGas(int x,int y,int r,int amt);
void AddSmoke(int x,int y,int r,int amt);
void AddFire(int x,int y,int r,int turns);
void HitProp(int x,int y,int dmg,int dt,int src);
void AddLoot(int x,int y,Inst it);
void Alert(int x,int y,int radius);
int Dist(int x1,int y1,int x2,int y2);
bool IsElectronic(int x,int y);
void AddBloom(int amt,const char* why=nullptr); int AmbientBloom(int env); void BloomTick(); // magic-radiation exposure

// ---------------------------------------------------------------- player
enum Eq{EQ_W1,EQ_W2,EQ_ARMOR,EQ_HELM,EQ_IMP1,EQ_IMP2,EQ_TR1,EQ_TR2,EQ_CARM,EQ_CLEG,EQ_CCORE,EQ_COPTIC,EQ_COUNT};
constexpr int EQ_BASE=EQ_CARM; // slots before this are in the original save layout
extern const char* EQ_NAME[EQ_COUNT];
struct Player{
  string name="Nameless"; int race=0,cls=0,sub=0,lvl=1,xp=0,hp=40,maxhp=40;
  Inst eq[EQ_COUNT]; int aw=0; vector<Inst> pack, stash;
  int credits=150,fuel=7,ammo=60; int bonus[ST_COUNT]={}; int cd[SKILL_SLOTS]={};
  int st[ST_COUNT]={}; bool perk[P_COUNT]={}; int buff[B_COUNT]={}, buffT[B_COUNT]={};
  int kills=0, missions=0; bool usedPhase=false, usedSecond=false; int sector=1,node=0; uint32_t seed=1;
  int talk[NPC_COUNT]={}, talkSec[NPC_COUNT]={}; // dialogue flags + sector of last favour
  int tr[CT_N]={}, sr[ST_N]={}, tp=0, sp=0; // talent ranks (class / subclass tree) and unspent points
  int ccd[4]={}; // cybernetic ability cooldowns (arm, leg, core, optic)
  int bloom=0; // magic exposure 0-100 (LORE.md: Bloom)
  int scanT=0, moveFree=0, pendingLevels=0; bool firstTurn=false; int shopSeed=1; int regenT=0;
};
extern Player pc;
void Recalc();
const ItemDef* Weapon();
Inst& WeaponInst();
int XPNeed();
void GainXP(int x);
bool PackAdd(Inst it);
int SkillOf(int slot); int SkillSlots();
int SkillAP(int sk); int SkillCD(int sk); int SkillRange(int sk); float SkillPow(int sk);
int TreeSpent(int tree); bool TalentCanBuy(int tree,int idx,string* why=nullptr); bool TalentBuy(int tree,int idx);
const TNode& TNodeOf(int tree,int idx); int& TRank(int tree,int idx);

// ---------------------------------------------------------------- combat
struct WStat{ bool melee; int dmin,dmax,range,apc,shots,aoe,dt,acc,noise; };
WStat UnitWeapon(const Unit& u);
int HitChance(const Unit& a,int tx,int ty,const WStat& w);
void DoAttack(int ai,int tx,int ty,int accBonus=0,bool forceCrit=false,float dmgMul=1,bool freeShot=false);
void DamageUnit(int ti,int dmg,int dt,int src,bool crit=false,bool melee=false);
void KillUnit(int ti,int src);
void Shove(int ai,int ti,int dist);
void StartPlayerTurn();
void EndPlayerTurn();
void UpdateTurns(float dt);
void UseItemAt(int packIdx,int tx,int ty);
bool ItemNeedsTarget(const ItemDef& d);
int ItemRange(const ItemDef& d);
bool UseSkill(int slot,int tx,int ty);
void SpawnUnit(int def,int x,int y,int team,int depth);
bool PlayerMove(int nx,int ny);
void Reload();
bool IsHostile(int i);
extern int phase; // 0 player 1 enemies
extern float busy;
extern vector<std::pair<int,int>> PATH;
vector<std::pair<int,int>> FindPath(int tx,int ty,int* cost=nullptr);
enum AK{AK_MOVE,AK_ATTACK,AK_SHOVE,AK_OPEN,AK_CLOSE,AK_HACK,AK_FORCE,AK_SEARCH,AK_KICK,AK_FLIP,AK_USEMED,AK_SHUTDOWN,AK_CYCLE,
  AK_SMASHWIN,AK_RUPTURE,AK_TAKECORE,AK_EXTRACT,AK_ABORT,AK_PHASE,AK_USETERM,AK_WHISPER,AK_TALK};
struct Action{ string label; int ap=0; bool ok=true; bool adj=false; int kind=0; int x=0,y=0; };
vector<Action> GetActions(int x,int y);
void DoAction(const Action& a);
extern Action PENDING; extern bool hasPending;
void TermAction(int opt);
bool ObjectiveDone();
int HackChance();
int TurnCount();
bool IsAnchoredU(int i);
extern int termX, termY;

// ---------------------------------------------------------------- fx & log
struct Particle{ float x,y,vx,vy,life,max,size; Color c; };
struct Popup{ float x,y,life; string s; Color c; };
struct Tracer{ float x1,y1,x2,y2,life; Color c; };
extern vector<Particle> PARTS; extern vector<Popup> POPS; extern vector<Tracer> TRACERS; extern float SHAKE;
void Log(const string& s,Color c=P::ink);
extern vector<std::pair<string,Color>> LOGS;
void Burst(float x,float y,int n,Color c,float spd=60,float life=0.5f);
void Pop(int x,int y,const string& s,Color c);

// ---------------------------------------------------------------- sector
enum NodeT{N_START,N_DERELICT,N_STATION,N_OUTPOST,N_HIVE,N_TRADER,N_BEACON,N_GATE};
extern const char* NODE_NAME[];
struct Node{ int col=0,row=0,type=0,faction=0; bool visited=false,cleared=false; vector<int> links; float x=0,y=0; uint32_t seed=0; string name; };
extern vector<Node> NODES;
void GenSector();

// ---------------------------------------------------------------- game state
enum GS{GS_MENU,GS_CREATE,GS_CODEX,GS_SHIP,GS_STARMAP,GS_EVENT,GS_BRIEF,GS_MISSION,GS_RESULT,GS_GAMEOVER,GS_VICTORY};
extern int gs;
void OpenTerminal(int x,int y);
void OpenLoot(int x,int y);
void OpenSurvivorTalk(int unit);
void GameOver(const string& cause);
void MissionComplete(bool success);

// people.cpp
void LookInfo(int id,int* map,Color* skin,Color* hair,Color* eye,Color* glow,Color* cloth,bool* mask);
// render3d.cpp - low-poly 3D mission view
// ---- audio (music.cpp): adaptive synth soundtrack + synthesised sound effects
enum MusicCtx{MU_MENU,MU_SHIP,MU_MAP,MU_EXPLORE,MU_COMBAT,MU_BOSS,MU_WIN,MU_LOSE,MU_COUNT};
enum SfxId{SFX_PISTOL,SFX_RIFLE,SFX_SHOTGUN,SFX_HEAVY,SFX_ENERGY,SFX_PSI,SFX_FLAME,SFX_SPIT,SFX_BLADE,SFX_CLAW,SFX_BLUNT,
  SFX_HIT_FLESH,SFX_HIT_METAL,SFX_MISS,SFX_EXPLODE,SFX_KILL_ORG,SFX_KILL_MECH,SFX_HURT,SFX_RELOAD,SFX_EMPTY,SFX_DOOR,SFX_HACK,SFX_DENIED,
  SFX_LOOT,SFX_HEAL,SFX_THROW,SFX_CLICK,SFX_SHOCK,SFX_FIRE,SFX_GLASS,SFX_BREACH,
  SFX_DASH,SFX_LEAP,SFX_SPRINT,SFX_PUNCH,SFX_GRAPPLE,SFX_LASH,SFX_CANNON,SFX_OVERCLOCK,SFX_NANOHEAL,SFX_PULSE,SFX_THERMAL,SFX_SMARTLINK,SFX_CLOAK,
  SFX_DEPLOY,SFX_ALERT,SFX_STEP,SFX_COUNT};
void MUS_Init(); void MUS_Shutdown(); void MUS_Set(int ctx); int MUS_Get(); void MUS_SetVolume(float v); float MUS_Volume(); const char* MUS_Name(int ctx);
bool MUS_RenderWav(int ctx,float seconds,const char* path,float* peak,float* rms);
void SFX_Play(int id,float vol=1,float pan=0,float pitch=1,int count=1);
void SFX_At(int id,int x,int y,int count=1,float pitch=1);   // positional, relative to the player
void SFX_SetVolume(float v); float SFX_Volume(); bool SFX_RenderWav(const char* path);
void MUS_Capture(float* out,int frames); void MUS_Reset(); bool MUS_SaveWav(const float* stereo,int frames,const char* path);
// high-res pixel world art (pixhd.cpp). Drawn inside a 2x zoomed Camera2D: world units are the
// usual 16 per tile, but every tile is painted from 32x32 source pixels.
void PXA_Build();
void PXA_Tile(int x,int y,float px,float py,Color shade);   // floor/wall/door/etc for cell (x,y), autotiled from neighbours
void PXA_TimePocket(int tz,float px,float py,float t);   // Overgrowth time pocket overlay (pixel view)
void PXA_Deco(int x,int y,float px,float py,Color shade);   // Cell.deco + environment floor dressing (drawn after tiles)
void PXA_Prop(int x,int y,float px,float py,Color shade);   // Cell.p (all props incl. furniture), may overhang upwards
void PXA_WallTop(int x,int y,float px,float py,Color shade);// optional pass after props: wall caps/overhangs for depth
bool R3D_On(); void R3D_Set(bool v); void R3D_Init();
void R3D_Input(float wheel); void R3D_RotateMove(int& dx,int& dy);
void R3D_Render(int scale,int hx,int hy,const vector<std::pair<int,int>>& path,const vector<bool>& pathOk,bool tgtOn,int tgtRange,bool showHover);
void R3D_DrawToScreen(Rectangle dst); Vector2 R3D_Project(Vector3 w,bool* onScreen); bool R3D_Pick(Vector2 mv,int& tx,int& ty);
void R3D_Cine(bool on,Vector3 pos,Vector3 tgt,float fov); void R3D_FixedDt(float dt);
float R3D_UnitTop(int i); void R3D_Turn(int d); void R3D_Zoom(float d); Image R3D_Snapshot();
// engine/mod hooks (null = built-in art). pass: 0 solid, 1 emissive, 2 translucent. Prop/unit hooks return true when they drew
// the thing themselves (built-in art is then skipped); the prop hook is called at the tile origin, the unit hook inside the unit's transform.
extern bool (*R3D_PropHook)(int x,int y,int pass); extern bool (*R3D_UnitHook)(int unit,int pass); extern void (*R3D_SceneHook)(int pass);
Shader R3D_GetShader(); Color R3D_Shade(Color c); // the lighting shader, and fog-of-war/hit-flash tint for hook drawing
void R3D_SetCamera(Vector3 target,float yaw,float pitch,float dist); // jump the mission camera (editor preview)

// ---------------------------------------------------------------- cybernetics
enum CyberAb{CA_NONE,CA_DASH,CA_LEAP,CA_SPRINT,CA_PUNCH,CA_GRAPPLE,CA_LASH,CA_CANNON,CA_OVERCLOCK,CA_NANOHEAL,CA_PULSE,CA_THERMAL,CA_SMARTLINK,CA_CLOAK,CA_COUNT};
struct CyberDef{ const char* name; const char* shortn; const char* desc; int ap, cd, range, tg, slot; };
extern CyberDef CYBER[CA_COUNT];
extern const char* CSLOT_NAME[4];
int CyberAbOf(int slot);          // ability of the item in cyber slot 0..3, or CA_NONE
int CyberPower(int slot);         // 1..4 (Mk)
int CyberRange(int slot);
bool UseCyber(int slot,int tx,int ty);
// ---------------------------------------------------------------- environments
enum Env{ENV_HULL,ENV_CRYO,ENV_BIO,ENV_FOUNDRY,ENV_SCRAP,ENV_REACTOR,ENV_COUNT};
extern const char* ENV_NAME[ENV_COUNT]; extern const char* ENV_DESC[ENV_COUNT];
struct Blast{ float x,y,r,t,max; Color c; };   // explosion shockwaves for the 3D view (tile units)
extern vector<Blast> BLASTS;

// ---------------------------------------------------------------- lore scenery (scenery.cpp)
void SceneSpires(float t,float dim=0);      // Capitolis at night: Lucina, the Spires and the Crown, Imperial ruins, Undertier neon, rain
void SceneSystem(float t,int sector);       // star map sky: Capitolis, Lucina, Cinder with the Ark Aquila, Hadal
void LaurelLogo(float cx,float y,float t);  // "VOIDHAUL" in bronze between laurel branches
void NodeGlyph(int type,float x,float y,Color c,float t); // star map pictograms per NodeT
void EnvBackdrop(int env,float W,float H,float t,float sx,float sy,float px); // what lies past the map edge, per Env
void BloomOverlay(int bloom,float W,float H,float t); // crystal growth at the screen edges as Bloom rises
void Ornament(Rectangle r,Color c);         // bronze corner brackets for panels
