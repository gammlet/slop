// VOIDHAUL - player stats, attacks, skills, items, environment actions and enemy AI
#include "core.h"

Player pc; int phase=0; float busy=0; float SHAKE=0;
vector<Particle> PARTS; vector<Popup> POPS; vector<Tracer> TRACERS; vector<std::pair<string,Color>> LOGS;
vector<std::pair<int,int>> PATH; Action PENDING; bool hasPending=false; int termX=-1, termY=-1;
static int enemyIdx=1; static bool begun=false;
static const int DX8[8]={1,-1,0,0,1,1,-1,-1}, DY8[8]={0,0,1,-1,1,-1,1,-1};

void Log(const string& s,Color c){ LOGS.push_back({s,c}); if(LOGS.size()>80) LOGS.erase(LOGS.begin()); }
void Burst(float x,float y,int n,Color c,float spd,float life){ for(int i=0;i<n;i++){ float a=frng.f()*6.283f, s=spd*(0.3f+frng.f()); PARTS.push_back({x,y,cosf(a)*s,sinf(a)*s,0,life*(0.5f+frng.f()),1,c}); } }
void Pop(int x,int y,const string& s,Color c){ POPS.push_back({x*16+8.f,y*16.f,1.1f,s,c}); }
int TurnCount(){ return MS.turn; }
static string Name(int i){ return i==0? string("You") : ENEMIES[U[i].def].name; }

// ================================================================ stats
const ItemDef* Weapon(){ int id=pc.eq[pc.aw==0?EQ_W1:EQ_W2].id; return id>=0? &ITEMS[id] : nullptr; }
Inst& WeaponInst(){ return pc.eq[pc.aw==0?EQ_W1:EQ_W2]; }
// ---------------------------------------------------------------- talents
const TNode& TNodeOf(int tree,int idx){ return tree==0? CTREE[pc.cls][idx] : STREE[pc.cls][pc.sub][idx]; }
int& TRank(int tree,int idx){ return tree==0? pc.tr[idx] : pc.sr[idx]; }
int TreeSpent(int tree){ int n=0, N=tree==0?CT_N:ST_N; for(int i=0;i<N;i++) n+=TRank(tree,i); return n; }
bool TalentCanBuy(int tree,int idx,string* why){
  int N=tree==0?CT_N:ST_N, tiers=tree==0?4:3; if(idx<0||idx>=N){ if(why) *why=""; return false; }
  const TNode& n=TNodeOf(tree,idx); int tier=idx%tiers;
  if(TRank(tree,idx)>=n.maxr){ if(why) *why="Fully learned."; return false; }
  if(tier>0&&TRank(tree,idx-1)<=0){ if(why) *why="Learn "+string(TNodeOf(tree,idx-1).name)+" first."; return false; }
  int need= tree==0? 2*tier : tier; if(TreeSpent(tree)<need){ if(why) *why="Spend "+std::to_string(need)+" points in this tree first."; return false; }
  if((tree==0?pc.tp:pc.sp)<=0){ if(why) *why= tree==0?"No class points left.":"No subclass points left."; return false; }
  if(why) *why=""; return true; }
bool TalentBuy(int tree,int idx){ if(!TalentCanBuy(tree,idx)) return false; TRank(tree,idx)++; (tree==0?pc.tp:pc.sp)--; Recalc(); return true; }
static int SkillMod(int sk,int f){ int v=0;
  for(int t=0;t<2;t++){ int N=t==0?CT_N:ST_N; for(int i=0;i<N;i++){ int r=TRank(t,i); if(!r) continue; const TNode& n=TNodeOf(t,i); if(n.kind!=TN_UP||n.arg!=sk) continue;
      v+=r*(f==0?n.cdm:f==1?n.apm:f==2?n.rngm:n.powm); } }
  return v; }
int SkillAP(int sk){ int a=SKILLS[sk].ap; if(sk==SK_AIMED||sk==SK_RICOCHET||sk==SK_KILLSHOT){ const ItemDef* w=Weapon(); a=(w?w->ap:1)+(sk==SK_AIMED?1:sk==SK_KILLSHOT?2:1); } return std::max(0,a+SkillMod(sk,1)); }
int SkillCD(int sk){ return std::max(1,SKILLS[sk].cd+SkillMod(sk,0)-(pc.perk[P_COOLDOWN]?1:0)); }
int SkillRange(int sk){ return SKILLS[sk].range+SkillMod(sk,2); }
float SkillPow(int sk){ return 1+SkillMod(sk,3)/100.f; }
int SkillSlots(){ int n=2; for(int t=0;t<2;t++){ int N=t==0?CT_N:ST_N; for(int i=0;i<N;i++) if(TRank(t,i)&&TNodeOf(t,i).kind==TN_SKILL) n++; } return std::min(n,SKILL_SLOTS); }
int SkillOf(int slot){
  if(slot==0) return CLASSES[pc.cls].skill; if(slot==1) return CLASSES[pc.cls].sub[pc.sub].skill;
  int k=2; for(int t=0;t<2;t++){ int N=t==0?CT_N:ST_N; for(int i=0;i<N;i++) if(TRank(t,i)&&TNodeOf(t,i).kind==TN_SKILL){ if(k==slot) return TNodeOf(t,i).arg; k++; } }
  return SK_NONE; }
int XPNeed(){ return 50+pc.lvl*50; }

void Recalc(){
  bool inM = gs==GS_MISSION && !U.empty();
  if(inM) pc.hp=U[0].hp;
  const RaceDef& r=RACES[pc.race]; const ClassDef& c=CLASSES[pc.cls]; const SubDef& s=c.sub[pc.sub];
  int fl[ST_COUNT]={}, pc_[ST_COUNT]={};
  fl[ST_HP]=40; fl[ST_AP]=6; fl[ST_ACC]=60; fl[ST_DODGE]=5; fl[ST_CRIT]=5; fl[ST_SIGHT]=8; fl[ST_STEALTH]=5; fl[ST_HACK]=5;
  for(int i=0;i<ST_COUNT;i++){ fl[i]+=r.flat[i]+c.flat[i]+s.flat[i]+pc.bonus[i]; pc_[i]+=r.pct[i]; }
  fl[ST_HP]+=(pc.lvl-1)*4; fl[ST_ACC]+=(pc.lvl-1)*2;
  for(int i=0;i<P_COUNT;i++) pc.perk[i]=false;
  for(int p:r.perks) pc.perk[p]=true; if(s.perk) pc.perk[s.perk]=true;
  for(int t=0;t<2;t++){ int N=t==0?CT_N:ST_N; for(int i=0;i<N;i++){ int rk=TRank(t,i); if(!rk) continue; const TNode& n=TNodeOf(t,i);
      if(n.kind==TN_STAT) fl[n.arg]+=n.v*rk; else if(n.kind==TN_PERK) pc.perk[n.arg]=true; } }
  for(int e=0;e<EQ_COUNT;e++){
    if(pc.eq[e].id<0) continue; if((e==EQ_W1&&pc.aw!=0)||(e==EQ_W2&&pc.aw!=1)) continue;
    const ItemDef& d=ITEMS[pc.eq[e].id];
    for(int i=0;i<ST_COUNT;i++){ fl[i]+=d.flat[i]; pc_[i]+=d.pct[i]; }
    if(d.perk) pc.perk[d.perk]=true;
  }
  if(pc.bloom>=50){ fl[ST_PSI]+=10; fl[ST_ACC]-=5; } // Bloom: the magic feeds and fogs you
  fl[ST_ACC]+=pc.buff[B_ACC]; fl[ST_MDMG]+=pc.buff[B_MDMG]; fl[ST_ARMOR]+=pc.buff[B_ARMOR]; fl[ST_PSI]+=pc.buff[B_PSI];
  fl[ST_RTOX]+=pc.buff[B_RTOX]; fl[ST_RFIRE]+=pc.buff[B_RFIRE]; fl[ST_SIGHT]+=pc.buff[B_SIGHT]; if(pc.buff[B_CLOAK]) fl[ST_STEALTH]+=50;
  for(int i=0;i<ST_COUNT;i++) pc.st[i]=fl[i]*(100+pc_[i])/100;
  pc.st[ST_AP]=std::max(3,pc.st[ST_AP]); pc.st[ST_SIGHT]=std::max(3,pc.st[ST_SIGHT]); pc.st[ST_ARMOR]=std::max(0,pc.st[ST_ARMOR]); pc.st[ST_HP]=std::max(10,pc.st[ST_HP]);
  pc.maxhp=pc.st[ST_HP]; pc.hp=std::min(pc.hp,pc.maxhp);
  if(inM){ U[0].maxhp=pc.maxhp; U[0].hp=pc.hp; }
}

void GainXP(int x){
  if(RACES[pc.race].name=="Spireborn") x=x*115/100;
  pc.xp+=x; MS.xpGained+=x;
  while(pc.xp>=XPNeed()){ pc.xp-=XPNeed(); pc.lvl++; pc.pendingLevels++; pc.tp++; if(pc.lvl%2==1) pc.sp++;
    Log("LEVEL UP! Level "+std::to_string(pc.lvl)+": +1 class talent point"+(pc.lvl%2==1?string(", +1 subclass point"):string(""))+". Press K for talents.",P::gold); }
}
bool PackAdd(Inst it){
  if(it.id<0) return false; const ItemDef& d=ITEMS[it.id];
  if(d.stack>1) for(auto& p:pc.pack) if(p.id==it.id&&p.n<d.stack){ int mv=std::min(it.n,d.stack-p.n); p.n+=mv; it.n-=mv; if(it.n<=0) return true; }
  if((int)pc.pack.size()>=PACK_MAX) return false;
  pc.pack.push_back(it); return true;
}

// ================================================================ units
void SpawnUnit(int def,int x,int y,int team,int depth){
  if(U.size()>=250) return;
  Unit u; u.def=def; u.x=x; u.y=y; u.dx=(float)x; u.dy=(float)y; u.team=team;
  const EnemyDef& e=ENEMIES[def];
  float sc = team==1? 1+0.2f*(pc.sector-1)+0.05f*(depth-1) : 1+0.1f*(pc.lvl-1);
  u.maxhp=u.hp=std::max(1,(int)(e.hp*sc)); u.dmgBonus= team==1? (pc.sector-1)*2+depth/3 : pc.lvl/2;
  u.maxap=e.ap; u.aware= team!=1; u.face=frng.chance(50);
  U.push_back(u);
}
bool IsHostile(int i){ return i>0&&i<(int)U.size()&&U[i].alive&&U[i].team==1; }
bool IsAnchoredU(int i){ if(i==0) return pc.perk[P_ANCHOR]; const EnemyDef& e=ENEMIES[U[i].def]; return (e.flags&(EF_STATIC|EF_BOSS))||U[i].def==E_WARDEN; }

WStat UnitWeapon(const Unit& u){
  if(u.def<0){
    const ItemDef* w=Weapon();
    if(!w) return {true,1,3,1,1,1,0,DT_KIN,5,2};
    return {w->melee,w->dmin,w->dmax,w->range,w->ap,w->shots,w->aoe,w->dt,w->acc,pc.perk[P_SILENT]?0:w->noise};
  }
  const EnemyDef& e=ENEMIES[u.def];
  return {e.melee,e.dmin+u.dmgBonus,e.dmax+u.dmgBonus,e.range,e.apc,e.shots,e.aoe,e.dt,0,6};
}

int HitChance(const Unit& a,int tx,int ty,const WStat& w){
  int acc = (a.def<0? pc.st[ST_ACC] : ENEMIES[a.def].acc) + w.acc;
  int d=Dist(a.x,a.y,tx,ty); int ch;
  if(w.melee) ch=acc+10;
  else { int over=std::max(0,d-w.range); ch=acc-d*2-over*15; if(!MS.lights&&!(a.def>=0&&(ENEMIES[a.def].flags&EF_MACHINE))) ch-=10; }
  int ti=UnitAt(tx,ty);
  if(ti>=0){
    const Unit& t=U[ti];
    ch -= ti==0? pc.st[ST_DODGE] : ENEMIES[t.def].dodge;
    if(a.def<0&&!t.aware&&t.team==1) ch+=20;
    if(t.stun) ch+=25;
    if(!w.melee&&d>1){
      int sx=(tx>a.x)-(tx<a.x), sy=(ty>a.y)-(ty<a.y); int cx=tx-sx, cy=ty-sy;
      if(InB(cx,cy)){ const Cell& c=At(cx,cy);
        if(c.p==PR_COVER||(c.p==PR_TABLE&&c.ps==1)) ch-=35;
        else if((c.p>=PR_BUNK&&c.p<=PR_BENCH)||c.p==PR_CRATE||c.p==PR_TABLE||c.p==PR_BARREL||c.p==PR_LOCKER||c.p==PR_TERMINAL||c.p==PR_GENERATOR) ch-=20; }
    }
    if(ti==0&&pc.buff[B_CLOAK]) ch-=30;
  }
  return std::max(5,std::min(95,ch));
}

static Color DTCol(int dt){ switch(dt){ case DT_FIRE: return P::fire; case DT_SHOCK: return P::shock; case DT_TOX: return P::toxic; case DT_PSI: return P::psi; case DT_BLAST: return P::gold; } return P::ink; }

static bool IsMech(int ui){ return ui>0&&ui<(int)U.size()&&U[ui].def>=0&&(ENEMIES[U[ui].def].flags&EF_MACHINE); }
void DamageUnit(int ti,int dmg,int dt,int src,bool crit,bool melee){
  if(ti<0||ti>=(int)U.size()) return; Unit& t=U[ti]; if(!t.alive) return;
  bool isP=ti==0;
  if(isP&&dmg>0) SFX_Play(SFX_HURT,0.8f);
  if(isP){
    if(dt==DT_KIN||dt==DT_BLAST) dmg=std::max(1,dmg-pc.st[ST_ARMOR]);
    else if(dt==DT_FIRE){ dmg = pc.perk[P_FIRE_IMMUNE]?0 : dmg*(100-std::min(90,pc.st[ST_RFIRE]))/100; }
    else if(dt==DT_TOX) dmg=dmg*(100-std::min(100,pc.st[ST_RTOX]))/100;
    else if(dt==DT_SHOCK) dmg=dmg*(100-std::min(90,pc.st[ST_RSHOCK]))/100;
    else if(dt==DT_PSI) dmg=dmg*(100-std::min(50,pc.st[ST_PSI]))/100;
    if(t.brace) dmg/=2;
    if(dt==DT_PSI&&dmg>1) AddBloom(dmg/2,"Essence burns into you");
  } else {
    const EnemyDef& e=ENEMIES[t.def];
    int arm=std::max(0,e.armor-t.armorDmg);
    if(dt==DT_KIN||dt==DT_BLAST) dmg=std::max(1,dmg-arm);
    if(e.flags&EF_MACHINE){ if(dt==DT_TOX) dmg=0; if(dt==DT_SHOCK) dmg=dmg*3/2; if(dt==DT_PSI) dmg/=2; }
    if(e.faction==F_MURMUR&&dt==DT_FIRE) dmg=dmg*13/10;
    if(src>=0&&src<(int)U.size()){ if(t.team==1&&!t.aware){ Pop(t.x,t.y,"!",P::acc); SFX_At(SFX_ALERT,t.x,t.y); } if(t.team==1){ t.aware=true; t.lkx=U[src].x; t.lky=U[src].y; } }
  }
  if(dmg<=0){ Pop(t.x,t.y,"immune",P::dim); return; }
  t.hp-=dmg; t.flash=0.25f;
  Pop(t.x,t.y,std::to_string(dmg)+(crit?"!":""),crit?P::gold:(isP?P::blood:DTCol(dt)));
  bool mech = isP? RACES[pc.race].mech : (ENEMIES[t.def].flags&EF_MACHINE)!=0;
  bool murm = !isP&&ENEMIES[t.def].faction==F_MURMUR;
  Color bc = mech? P::shock : murm? P::toxic : P::blood;
  Burst(t.x*16+8.f,t.y*16+8.f,4+dmg/3,bc,60,0.5f);
  if(!mech&&rng.chance(60)){ Cell& c=At(t.x,t.y); if(c.decal==0) c.decal=murm?4:1; }
  if(isP){ pc.hp=t.hp; SHAKE+=std::min(6,dmg/3+1); }
  if(src==0&&!isP&&pc.perk[P_VAMPIRIC]){ int h=std::max(1,dmg/5); U[0].hp=std::min(U[0].maxhp,U[0].hp+h); pc.hp=U[0].hp; }
  if(melee&&isP&&src>0&&src<(int)U.size()&&U[src].alive){
    if(pc.perk[P_THORNS]) DamageUnit(src,std::max(1,dmg*3/10),DT_KIN,0);
    if(pc.perk[P_TOXBLOOD]&&U[src].alive) U[src].poison=std::max(U[src].poison,3);
  }
  if(t.hp<=0){
    if(isP&&pc.perk[P_SECOND_WIND]&&!pc.usedSecond){ pc.usedSecond=true; t.hp=1; pc.hp=1; Log("Last Breath! You refuse to die.",P::gold); return; }
    KillUnit(ti,src);
  }
}

void KillUnit(int ti,int src){
  Unit& t=U[ti]; if(!t.alive) return; t.alive=false; t.hp=0;
  if(ti>0) SFX_At(IsMech(ti)?SFX_KILL_MECH:SFX_KILL_ORG,t.x,t.y);
  if(ti==0){ pc.hp=0; GameOver(src>0&&src<(int)U.size()? "Killed by a "+ENEMIES[U[src].def].name : "Killed in the dark"); return; }
  const EnemyDef& e=ENEMIES[t.def];
  int x=t.x, y=t.y;
  if(t.team==1||t.dom>0){
    Log(e.name+" is destroyed.",P::dim);
    if(t.def!=E_DECOY&&t.def!=E_AUTOTURRET){
      MS.kills++; pc.kills++; GainXP(e.xp);
      int mt=std::min(4,pc.sector+(t.boss?1:0));
      if(rng.chance(42)) AddLoot(x,y,RandomLoot(mt,e.faction));
      if(rng.chance(35)) AddLoot(x,y,MakeInst(FindItem("Ammo Pack (S)")));
      if(t.boss){ for(int i=0;i<3;i++) AddLoot(x,y,RandomLoot(4,e.faction)); MS.bossDead=true; Log("The "+e.name+" falls!",P::gold); SHAKE+=12; }
    }
  } else Log(e.name+" is destroyed.",P::dim);
  Cell& c=At(x,y);
  if(e.flags&EF_MACHINE){ Burst(x*16+8.f,y*16+8.f,16,P::shock,110,0.6f); c.decal=2; }
  else { Burst(x*16+8.f,y*16+8.f,14,e.faction==F_MURMUR?P::toxic:P::blood,80,0.7f); if(c.p==PR_NONE||c.p==PR_LOOT){ c.p=PR_CORPSE; } c.decal=e.faction==F_MURMUR?4:1; }
  if(e.flags&EF_EXPLODE){ Log("The "+e.name+" bursts in a cloud of spores!",P::toxic); AddGas(x,y,2,7); Explode(x,y,1,9,DT_TOX,false,-1); }
  if(src==0&&pc.perk[P_EXPLODE_KILL]&&!(e.flags&EF_EXPLODE)) Explode(x,y,1,6,DT_BLAST,false,0);
  if(src==0&&pc.perk[P_KILL_AP]){ U[0].ap+=2; Pop(U[0].x,U[0].y,"+2 AP",P::gold); }
}

static bool Eject(int ti,int nx,int ny){
  int t=At(nx,ny).t;
  if(t==T_WINDOW_BROKEN||t==T_AIRLOCK_OPEN||t==T_SPACE){
    if(ti==0){ Log("You tumble out into the void.",P::blood); U[0].alive=false; GameOver("Shoved into the void"); }
    else { Log(Name(ti)+" is hurled into the void!",P::acc); KillUnit(ti,0); }
    return true;
  }
  return false;
}
void Shove(int ai,int ti,int dist){
  Unit& t=U[ti]; Unit& a=U[ai];
  if(IsAnchoredU(ti)){ Pop(t.x,t.y,"anchored",P::dim); return; }
  int sx=(t.x>a.x)-(t.x<a.x), sy=(t.y>a.y)-(t.y<a.y); if(!sx&&!sy) sx=1;
  for(int s=0;s<dist&&t.alive;s++){
    int nx=t.x+sx, ny=t.y+sy; if(!InB(nx,ny)) break;
    if(Eject(ti,nx,ny)) return;
    if(At(nx,ny).t==T_WINDOW){ At(nx,ny).t=T_WINDOW_BROKEN; StartBreach(nx,ny); Log(Name(ti)+" smashes through the window!",P::acc); DamageUnit(ti,5,DT_KIN,ai); break; }
    int o=UnitAt(nx,ny);
    if(o>=0){ DamageUnit(ti,3,DT_KIN,ai); DamageUnit(o,3,DT_KIN,ai); break; }
    if(!Walkable(nx,ny,nullptr,false)){ int p=At(nx,ny).p; if(p==PR_BARREL||p==PR_GAS) HitProp(nx,ny,10,DT_KIN,ai); DamageUnit(ti,4,DT_KIN,ai); Pop(t.x,t.y,"slam",P::ink); break; }
    t.x=nx; t.y=ny;
    if(At(nx,ny).p==PR_MINE&&t.team!=0){ At(nx,ny).p=0; Explode(nx,ny,1,16,DT_BLAST,false,0); }
  }
}

// ================================================================ attacks
static int RollDamage(int ai,int ti,const WStat& w,bool& crit,bool forceCrit,float mul){
  Unit& a=U[ai]; int dmg=rng.range(w.dmin,w.dmax);
  if(ai==0){
    float m = 1+ (w.melee? pc.st[ST_MDMG] : pc.st[ST_RDMG])/100.f;
    if(w.dt==DT_PSI) m*=1+pc.st[ST_PSI]*2/100.f;
    int cc=pc.st[ST_CRIT]; crit = forceCrit||rng.chance(cc)||(pc.perk[P_LUCKY]&&rng.chance(cc));
    if(ti>=0&&U[ti].team==1&&!U[ti].aware){ crit=true; if(pc.perk[P_HUNTER]) m*=1.4f; }
    if(pc.perk[P_BERSERK]&&a.hp*100<a.maxhp*35) m*=1.5f;
    if(ti>=0&&pc.perk[P_EXECUTE]&&U[ti].hp*4<U[ti].maxhp) m*=2;
    dmg=(int)(dmg*m*mul+0.5f);
  } else { crit=rng.chance(5); }
  if(crit) dmg=dmg*7/4;
  return std::max(1,dmg);
}
static void OnHitPerks(int ti,int dmg){
  if(ti<0||!U[ti].alive) return; Unit& t=U[ti];
  if(pc.perk[P_INCENDIARY]&&rng.chance(35)) AddFire(t.x,t.y,0,3);
  if(pc.perk[P_SHOCK]){ DamageUnit(ti,4,DT_SHOCK,0); ShockWater(t.x,t.y,4,0); }
  if(!U[ti].alive) return;
  if(pc.perk[P_CORROSIVE]) t.armorDmg++;
  if(pc.perk[P_STUN]&&rng.chance(15)){ t.stun=std::max(t.stun,1); Pop(t.x,t.y,"stunned",P::shock); }
  if(pc.perk[P_FEARSOME]&&rng.chance(20)&&!t.boss){ t.panic=1; Pop(t.x,t.y,"panic",P::psi); }
  if(pc.perk[P_KNOCKBACK]) Shove(0,ti,1);
  (void)dmg;
}

static int WeaponSfx(int ai,const WStat& w){
  if(ai==0){ const ItemDef* wd=Weapon();
    if(!wd) return SFX_BLUNT;
    if(w.melee) return wd->icon==SP_I_BLADE? SFX_BLADE : SFX_BLUNT;
    if(w.dt==DT_FIRE) return SFX_FLAME; if(w.dt==DT_TOX) return SFX_SPIT; if(w.dt==DT_PSI) return SFX_PSI;
    switch(wd->icon){ case SP_I_PISTOL: return SFX_PISTOL; case SP_I_SHOTGUN: return SFX_SHOTGUN; case SP_I_HEAVY: return SFX_HEAVY; case SP_I_ENERGY: return SFX_ENERGY; case SP_I_PSI: return SFX_PSI; default: break; }
    return w.dt==DT_SHOCK? SFX_ENERGY : SFX_RIFLE; }
  const EnemyDef& e=ENEMIES[U[ai].def]; bool mech=(e.flags&EF_MACHINE)!=0;
  if(w.melee) return mech? SFX_BLUNT : (U[ai].def==E_THUG||U[ai].def==E_CHIEF? SFX_BLUNT : SFX_CLAW);
  if(w.dt==DT_FIRE) return SFX_FLAME; if(w.dt==DT_TOX) return SFX_SPIT; if(w.dt==DT_PSI) return SFX_PSI; if(w.dt==DT_SHOCK) return SFX_ENERGY;
  if(mech) return w.shots>1? SFX_RIFLE : SFX_ENERGY;
  return w.aoe>0||U[ai].def==E_SCATTER? SFX_SHOTGUN : (w.shots>1? SFX_RIFLE : SFX_PISTOL); }
void DoAttack(int ai,int tx,int ty,int accBonus,bool forceCrit,float dmgMul,bool freeShot){
  Unit& a=U[ai]; WStat w=UnitWeapon(a); bool isP=ai==0;
  if(isP&&!w.melee){ const ItemDef* wd=Weapon(); if(wd&&wd->mag>0){ Inst& wi=WeaponInst(); if(wi.mag<=0){ SFX_Play(SFX_EMPTY); Log("Click. Magazine empty - reload with R.",P::acc); return; }
      if(!(pc.perk[P_AMMO_SAVER]&&rng.chance(30))) wi.mag--; } }
  if(!freeShot) a.ap-=w.apc;
  if(tx!=a.x) a.face = tx<a.x;
  int shots=w.shots+((isP&&pc.perk[P_DOUBLE_TAP]&&!w.melee)?1:0);
  { int sf=WeaponSfx(ai,w); SFX_At(sf,a.x,a.y,shots,(ai>0&&IsMech(ai))?1.12f:1.f); }
  if(w.noise>0) Alert(a.x,a.y,w.noise);
  if(isP&&!w.melee&&w.noise>0) Alert(tx,ty,3);
  int ti0=UnitAt(tx,ty);
  if(ti0>=0&&U[ti0].team==1&&isP&&!U[ti0].aware&&!pc.perk[P_SILENT]) {}
  bool anyHit=false;
  for(int s=0;s<shots;s++){
    int ix=tx, iy=ty; int ti=UnitAt(tx,ty);
    bool hitWindow=false;
    if(!w.melee){
      auto l=Line(a.x,a.y,tx,ty);
      for(size_t k=1;k+1<l.size();k++){ int cx=l[k].first, cy=l[k].second;
        if(At(cx,cy).t==T_WINDOW){ ix=cx; iy=cy; hitWindow=true; break; }
        int o=UnitAt(cx,cy); if(o>=0&&o!=ai&&rng.chance(40)){ ix=cx; iy=cy; ti=o; break; } }
    }
    int ch=HitChance(a,ix,iy,w)+accBonus; ch=std::min(98,ch);
    bool hit=rng.chance(ch);
    if(hitWindow){ SFX_At(SFX_GLASS,ix,iy); At(ix,iy).t=T_WINDOW_BROKEN; StartBreach(ix,iy); TRACERS.push_back({a.x*16+8.f,a.y*16+8.f,ix*16+8.f,iy*16+8.f,0.15f,P::gold}); continue; }
    if(hit){
      anyHit=true; bool crit=false; int dmg=RollDamage(ai,ti,w,crit,forceCrit,dmgMul);
      if(ti>=0){
        SFX_At(IsMech(ti)||(ti==0&&RACES[pc.race].mech)?SFX_HIT_METAL:SFX_HIT_FLESH,U[ti].x,U[ti].y);
        DamageUnit(ti,dmg,w.dt,ai,crit,w.melee);
        if(isP) OnHitPerks(ti,dmg);
        if(isP&&w.melee&&pc.perk[P_CLEAVE]) for(int k=0;k<8;k++){ int o=UnitAt(a.x+DX8[k],a.y+DY8[k]); if(o>0&&o!=ti&&U[o].team==1) DamageUnit(o,dmg/2,w.dt,0,false,true); }
        if(isP&&!w.melee&&pc.perk[P_PIERCE]){ int sx=(tx>a.x)-(tx<a.x), sy=(ty>a.y)-(ty<a.y); for(int k=1;k<=3;k++){ int o=UnitAt(tx+sx*k,ty+sy*k); if(o>0){ DamageUnit(o,dmg*7/10,w.dt,0); break; } if(Opaque(tx+sx*k,ty+sy*k)) break; } }
      } else HitProp(ix,iy,dmg,w.dt,ai);
      if(w.dt==DT_SHOCK) ShockWater(ix,iy,dmg/2,ai);
      if(w.aoe>0){
        if(w.dt==DT_FIRE){ AddFire(ix,iy,w.aoe,3); for(int j=-w.aoe;j<=w.aoe;j++) for(int i=-w.aoe;i<=w.aoe;i++){ int o=UnitAt(ix+i,iy+j); if(o>=0&&o!=ti&&o!=ai) DamageUnit(o,dmg/2,DT_FIRE,ai); } }
        else if(w.dt==DT_TOX){ AddGas(ix,iy,w.aoe,5); }
        else Explode(ix,iy,w.aoe,dmg*2/3,w.dt,false,ai);
      }
      if(w.dt==DT_FIRE&&ti>=0&&U[ti].alive&&rng.chance(40)) U[ti].burn=std::max(U[ti].burn,2);
      if(w.dt==DT_TOX&&ti>=0&&U[ti].alive) U[ti].poison=std::max(U[ti].poison,2);
      if(!isP&&ENEMIES[a.def].flags&EF_IGNITE) AddFire(ix,iy,0,3);
    } else {
      if(ti>=0) Pop(U[ti].x,U[ti].y,"miss",P::dim);
      if(!w.melee) SFX_At(SFX_MISS,tx,ty);
      if(!w.melee){
        int ox=tx+rng.range(-1,1), oy=ty+rng.range(-1,1);
        int sx=ox-a.x, sy=oy-a.y; int ex=a.x+sx*3, ey=a.y+sy*3;
        auto l=Line(tx,ty,ex,ey); int steps=0; ix=tx; iy=ty;
        for(size_t k=1;k<l.size()&&steps<5;k++,steps++){ int cx=l[k].first, cy=l[k].second; if(!InB(cx,cy)) break; ix=cx; iy=cy;
          if(At(cx,cy).t==T_WINDOW){ At(cx,cy).t=T_WINDOW_BROKEN; StartBreach(cx,cy); break; }
          if(Opaque(cx,cy)) break;
          int o=UnitAt(cx,cy); if(o>=0&&o!=ai){ if(rng.chance(35)){ bool c2; DamageUnit(o,RollDamage(ai,o,w,c2,false,0.5f),w.dt,ai); } break; }
          int p=At(cx,cy).p; if(p==PR_BARREL||p==PR_GAS||p==PR_PIPE||p==PR_GENERATOR){ if(rng.chance(50)){ bool c2; HitProp(cx,cy,RollDamage(ai,-1,w,c2,false,1),w.dt,ai); } break; }
        }
        if(isP&&pc.perk[P_RICOCHET]){ for(size_t o=1;o<U.size();o++) if(IsHostile((int)o)&&(int)o!=ti&&Dist(U[o].x,U[o].y,tx,ty)<=3){ bool c2; DamageUnit((int)o,RollDamage(0,(int)o,w,c2,false,0.7f),w.dt,0); TRACERS.push_back({tx*16+8.f,ty*16+8.f,U[o].x*16+8.f,U[o].y*16+8.f,0.2f,P::gold}); break; } }
      }
    }
    if(!w.melee){ Color tc = w.dt==DT_FIRE?P::fire : w.dt==DT_SHOCK?P::shock : w.dt==DT_PSI?P::psi : w.dt==DT_TOX?P::toxic : Color{255,230,160,255};
      TRACERS.push_back({a.x*16+8.f+frng.range(-2,2),a.y*16+8.f+frng.range(-2,2),ix*16+8.f+frng.range(-3,3),iy*16+8.f+frng.range(-3,3),0.14f,tc});
      Burst(a.x*16+8.f+(a.face?-6:6),a.y*16+8.f,3,{255,220,120,255},40,0.15f); }
    else Burst(tx*16+8.f,ty*16+8.f,3,P::ink,40,0.2f);
  }
  if(isP&&anyHit&&w.melee) SHAKE+=2;
  busy=std::max(busy,0.18f);
}

// ================================================================ turns
// ================================================================ Bloom, time pockets, reality warp (LORE.md MECHANICS)
int AmbientBloom(int env){ return env==ENV_BIO?2 : env==ENV_SCRAP?2 : env==ENV_REACTOR?3 : 0; }
static void Mutate(){
  struct MS_{ int st,v; }; static const MS_ T[]={{ST_HP,6},{ST_ACC,5},{ST_DODGE,5},{ST_PSI,8},{ST_SIGHT,1},{ST_MDMG,10},{ST_RDMG,10},{ST_STEALTH,8},{ST_RTOX,15},{ST_CRIT,4}};
  const int N=sizeof(T)/sizeof(T[0]); int a=rng.range(0,N-1), b; do b=rng.range(0,N-1); while(b==a);
  pc.bonus[T[a].st]+=T[a].v; pc.bonus[T[b].st]-=T[b].v; pc.bloom=60;
  char buf[160]; snprintf(buf,sizeof buf,"You bloom! +%d%s %s, -%d%s %s. (Bloom falls to 60)",T[a].v,STAT_ISPCT[T[a].st]?"%":"",STAT_NAME[T[a].st],T[b].v,STAT_ISPCT[T[b].st]?"%":"",STAT_NAME[T[b].st]);
  Log(buf,P::psi); SFX_Play(SFX_PULSE,0.9f,0,0.7f);
  if(gs==GS_MISSION&&!U.empty()){ Pop(U[0].x,U[0].y,"BLOOM",P::psi); Burst(U[0].x*16+8.f,U[0].y*16+8.f,26,P::psi,90); }
  Recalc(); }
void AddBloom(int amt,const char* why){
  if(amt<=0) return; if(pc.race==1) amt=(amt+1)/2; // Gwantso shrug magic off
  int before=pc.bloom; pc.bloom=std::min(100,pc.bloom+amt);
  if(before<50&&pc.bloom>=50){ Log(string(why?string(why)+". ":"")+"Bloom 50: the magic sings in your blood (+10 Essence, -5 Accuracy).",P::psi); Recalc(); }
  if(before<80&&pc.bloom>=80) Log("Bloom 80: crystals itch under your skin. You are sickening.",P::toxic);
  if(pc.bloom>=100) Mutate(); }
struct TempWall{ int x,y,t; uint8_t old; };
static vector<TempWall> TWALLS;
void BloomTick(){
  if(gs!=GS_MISSION||U.empty()) return; Unit& p=U[0];
  AddBloom(AmbientBloom(MS.env));
  if(pc.bloom>=80&&p.hp>1){ p.hp--; pc.hp=p.hp; Pop(p.x,p.y,"-1 bloom",P::toxic); }
  bool ch=false; for(auto& w:TWALLS) if(--w.t<=0){ if(InB(w.x,w.y)&&At(w.x,w.y).t==T_WALL) At(w.x,w.y).t=w.old; ch=true; }
  TWALLS.erase(std::remove_if(TWALLS.begin(),TWALLS.end(),[](const TempWall& w){ return w.t<=0; }),TWALLS.end());
  if(ch) ComputeFOV(); }
static void TimePocket(int i){ Unit& u=U[i]; if(!InB(u.x,u.y)) return; int tz=At(u.x,u.y).tz; if(!tz) return;
  if(tz==1){ u.ap=std::max(1,u.ap-2); if(At(u.x,u.y).vis) Pop(u.x,u.y,"slowed",{120,170,255,255}); if(i==0) Log("Time thickens around you: -2 AP.",{120,170,255,255}); }
  else { u.ap+=2; if(At(u.x,u.y).vis) Pop(u.x,u.y,"quickened",P::gold); if(i==0) Log("Time races around you: +2 AP.",P::gold); } }
// the Keonagma unwrites the room around the player
static void RealityWarp(int i){
  Unit& u=U[i]; Unit& p=U[0];
  int bx=-1,by=-1; for(int t=0;t<60&&bx<0;t++){ int x=p.x+rng.range(-4,4), y=p.y+rng.range(-4,4); int d=Dist(x,y,p.x,p.y);
    if(d>=2&&d<=4&&Walkable(x,y,&u,false)&&UnitAt(x,y)<0&&LOS(x,y,p.x,p.y)){ bx=x; by=y; } }
  if(bx>=0){ Burst(u.x*16+8.f,u.y*16+8.f,20,P::psi,90); u.x=bx; u.y=by; u.dx=(float)bx; u.dy=(float)by; Burst(bx*16+8.f,by*16+8.f,20,P::psi,90); }
  static const char* EN[5]={"Fire","Water","Wood","Metal","Earth"}; int el=rng.range(0,4);
  for(int j=-2;j<=2;j++) for(int k=-2;k<=2;k++){ if(std::max(abs(j),abs(k))!=2) continue; int x=p.x+k, y=p.y+j; if(!InB(x,y)) continue; Cell& c=At(x,y);
    if(c.t!=T_FLOOR&&!(el==4&&c.t==T_WATER)) continue; if(UnitAt(x,y)>=0&&el==4) continue;
    switch(el){ case 0: AddFire(x,y,0,3); break; case 1: c.t=T_WATER; c.deco=0; break; case 2: AddGas(x,y,0,5); break;
      case 3: c.elec=4; { int o=UnitAt(x,y); if(o>=0) DamageUnit(o,6,DT_SHOCK,i); } break;
      case 4: if(!c.p){ TWALLS.push_back({x,y,3,c.t}); c.t=T_WALL; } break; } }
  SHAKE+=8; SFX_Play(SFX_PULSE,1.f,0,0.5f); SFX_Play(SFX_BREACH,0.6f);
  Log(string("The Keonagma rewrites the room in ")+EN[el]+"!",P::psi); ComputeFOV(); }

static void TickStatus(int i){
  Unit& u=U[i]; if(!u.alive) return;
  if(u.burn>0){ u.burn--; DamageUnit(i,3,DT_FIRE,-1); }
  if(!u.alive) return;
  if(u.poison>0){ u.poison--; DamageUnit(i,2,DT_TOX,-1); }
  if(!u.alive) return;
  if(u.bleed>0){ u.bleed--; if(!(i==0&&RACES[pc.race].mech)){ u.hp-=2; Pop(u.x,u.y,"2",P::blood); if(u.hp<=0) KillUnit(i,-1); } }
}

void StartPlayerTurn(){
  phase=0; MS.turn++;
  Unit& p=U[0]; if(!p.alive) return;
  p.brace=0; p.ow=0;
  TickStatus(0); if(!U[0].alive||gs!=GS_MISSION) return;
  if(pc.perk[P_REGEN]&&p.hp<p.maxhp) p.hp++;
  if(pc.buff[B_REGEN]) p.hp=std::min(p.maxhp,p.hp+pc.buff[B_REGEN]);
  pc.hp=p.hp;
  for(int i=0;i<SKILL_SLOTS;i++) if(pc.cd[i]>0) pc.cd[i]--;
  for(int i=0;i<4;i++) if(pc.ccd[i]>0) pc.ccd[i]--;
  bool ch=false; for(int b=0;b<B_COUNT;b++) if(pc.buffT[b]>0){ pc.buffT[b]--; if(pc.buffT[b]==0){ pc.buff[b]=0; ch=true; } }
  if(ch) Recalc();
  if(pc.scanT>0) pc.scanT--;
  p.ap=pc.st[ST_AP]+((pc.firstTurn&&pc.perk[P_OVERCLOCK])?2:0); pc.firstTurn=false;
  pc.moveFree=pc.perk[P_FLEET]?2:0;
  BloomTick(); if(!U[0].alive||gs!=GS_MISSION) return;
  TimePocket(0);
  if(p.stun>0){ p.stun--; p.ap=0; Log("You are stunned and lose your turn!",P::shock); }
  ComputeFOV();
}
void EndPlayerTurn(){
  if(phase!=0||gs!=GS_MISSION) return;
  PATH.clear(); hasPending=false;
  phase=1; EnvTick(); if(gs!=GS_MISSION) return;
  enemyIdx=1; begun=false;
}

static void UnitBegin(int i){
  Unit& u=U[i]; u.steps=0; TickStatus(i); if(!u.alive) return;
  u.ap=ENEMIES[u.def].ap; TimePocket(i);
  if(u.def==E_PRIME&&u.team==1&&u.aware&&MS.turn%2==0&&U[0].alive) RealityWarp(i);
  if(u.life>0){ u.life--; if(u.life==0){ u.alive=false; Log(ENEMIES[u.def].name+" powers down.",P::dim); return; } }
  if(u.stun>0){ u.stun--; u.ap=0; if(At(u.x,u.y).vis) Pop(u.x,u.y,"stunned",P::shock); }
  if(u.panic>0){ u.panic--; u.ap=0; if(At(u.x,u.y).vis) Pop(u.x,u.y,"cowers",P::psi); }
  if(u.dom>0){ u.dom--; if(u.dom==0){ u.team=1; u.aware=true; Log(ENEMIES[u.def].name+" shakes off your control!",P::psi); } }
}

static bool StepToward(int i,int gx,int gy){
  Unit& u=U[i]; vector<int> dm; DistMap(gx,gy,&u,dm,false);
  int cur=dm[Idx(u.x,u.y)]; int bx=-1,by=-1,bd=cur;
  for(int k=0;k<8;k++){ int nx=u.x+DX8[k], ny=u.y+DY8[k]; if(!InB(nx,ny)) continue;
    if(!CanStep(u.x,u.y,nx,ny,&u)) continue; if(UnitAt(nx,ny)>=0) continue;
    int d=dm[Idx(nx,ny)]; if(d<bd){ bd=d; bx=nx; by=ny; } }
  if(bx<0){ u.ap=0; return false; }
  if(At(bx,by).t==T_DOOR){ At(bx,by).t=T_DOOR_OPEN; u.ap--; ComputeFOV(); return true; }
  if(bx!=u.x) u.face=bx<u.x;
  u.x=bx; u.y=by; u.ap--;
  Cell& c=At(bx,by);
  if(c.p==PR_MINE&&u.team!=0){ c.p=0; Log("A mine detonates!",P::fire); Explode(bx,by,1,16,DT_BLAST,false,0); }
  // overwatch
  if(U[0].ow&&u.alive&&u.team==1&&At(u.x,u.y).vis){ WStat w=UnitWeapon(U[0]); int d=Dist(U[0].x,U[0].y,u.x,u.y);
    if((w.melee&&d<=1)||(!w.melee&&d<=w.range+2&&LOS(U[0].x,U[0].y,u.x,u.y))){ U[0].ow=0; Log("Overwatch fire!",P::gold); DoAttack(0,u.x,u.y,0,false,1,true); } }
  return true;
}

static bool AIStep(int i){
  Unit& u=U[i]; if(!u.alive||u.ap<=0) return false;
  if(u.steps++>16){ u.ap=0; return false; }
  const EnemyDef& e=ENEMIES[u.def];
  if(u.def==E_DECOY) return false;
  WStat w=UnitWeapon(u);
  int tgt=-1, best=999;
  for(size_t j=0;j<U.size();j++){
    Unit& o=U[j]; if(!o.alive||(int)j==i) continue;
    bool opp = u.team==1? (o.team==0||o.team==2) : (o.team==1);
    if(!opp) continue;
    int sight=e.sight; if(!MS.lights&&!(e.flags&EF_MACHINE)) sight=std::max(3,sight/2);
    int d=Dist(u.x,u.y,o.x,o.y); if(d>sight||!LOS(u.x,u.y,o.x,o.y)) continue;
    if(u.team==1&&!u.aware){
      if(j==0){ int chn = d<=2?100 : 70-pc.st[ST_STEALTH]*2-(MS.lights?0:25); if(!rng.chance(chn)) continue; }
      u.aware=true; if(At(u.x,u.y).vis){ Pop(u.x,u.y,"!",P::acc); SFX_At(SFX_ALERT,u.x,u.y); }
      for(size_t k=1;k<U.size();k++) if(U[k].alive&&U[k].team==1&&Dist(U[k].x,U[k].y,u.x,u.y)<=5){ U[k].aware=true; U[k].lkx=o.x; U[k].lky=o.y; }
    }
    int score=d; if(o.def==E_DECOY) score-=4;
    if(score<best){ best=score; tgt=(int)j; }
  }
  if(u.team==1&&!u.aware){
    if((e.flags&EF_STATIC)||!rng.chance(35)){ u.ap=0; return false; }
    int k=rng.range(0,7); int nx=u.x+DX8[k], ny=u.y+DY8[k];
    if(CanStep(u.x,u.y,nx,ny,&u)&&UnitAt(nx,ny)<0&&At(nx,ny).t!=T_DOOR){ if(nx!=u.x) u.face=nx<u.x; u.x=nx; u.y=ny; }
    u.ap=0; return At(u.x,u.y).vis;
  }
  if(tgt>=0){
    Unit& t=U[tgt]; int d=Dist(u.x,u.y,t.x,t.y); if(u.team==1){ u.lkx=t.x; u.lky=t.y; }
    if((e.flags&EF_EXPLODE)&&d<=1){ Log("The "+e.name+" swells and bursts!",P::toxic); KillUnit(i,i); return true; }
    if((e.flags&EF_SPAWNER)&&u.ap>=2&&rng.chance(30)){
      for(int k=0;k<8;k++){ int nx=u.x+DX8[k], ny=u.y+DY8[k]; if(Walkable(nx,ny,nullptr,false)&&UnitAt(nx,ny)<0){ SpawnUnit(E_HUSK,nx,ny,1,MS.depth); U.back().aware=true; Log("A husk claws its way out of the Brood Mother!",P::toxic); break; } }
      u.ap-=2; return true;
    }
    if(w.melee){ if(d<=1){ if(u.ap>=w.apc){ DoAttack(i,t.x,t.y); return true; } u.ap=0; return false; } }
    else if(d<=w.range&&LOS(u.x,u.y,t.x,t.y)){ if(u.ap>=w.apc){ DoAttack(i,t.x,t.y); return true; } u.ap=0; return false; }
    if(e.flags&EF_STATIC){ u.ap=0; return false; }
    return StepToward(i,t.x,t.y);
  }
  if(u.team==1&&u.lkx>=0){ if(u.x==u.lkx&&u.y==u.lky){ u.lkx=-1; u.ap=0; return false; } return StepToward(i,u.lkx,u.lky); }
  if(u.team==2&&!(e.flags&EF_STATIC)&&Dist(u.x,u.y,U[0].x,U[0].y)>2) return StepToward(i,U[0].x,U[0].y);
  u.ap=0; return false;
}

static bool PlayerStep();
void UpdateTurns(float dt){
  busy-=dt;
  if(gs!=GS_MISSION||U.empty()) return;
  if(phase==0){
    if(busy>0) return;
    if(!PATH.empty()){ if(!PlayerStep()){ PATH.clear(); } return; }
    if(hasPending){ hasPending=false; if(Dist(U[0].x,U[0].y,PENDING.x,PENDING.y)<=1) DoAction(PENDING); return; }
    if(U[0].ap<=0&&pc.pendingLevels==0){ busy=0.15f; EndPlayerTurn(); }
    return;
  }
  int guard=0;
  while(busy<=0&&gs==GS_MISSION&&guard++<400){
    if(enemyIdx>=(int)U.size()){ StartPlayerTurn(); return; }
    Unit& u=U[enemyIdx];
    if(!u.alive||u.team==0){ enemyIdx++; begun=false; continue; }
    if(!begun){ UnitBegin(enemyIdx); begun=true; if(!U[enemyIdx].alive){ enemyIdx++; begun=false; continue; } }
    bool vis=At(U[enemyIdx].x,U[enemyIdx].y).vis;
    if(!AIStep(enemyIdx)){ enemyIdx++; begun=false; continue; }
    if(vis||At(U[enemyIdx].x,U[enemyIdx].y).vis) busy=0.11f;
  }
}

// ================================================================ player movement
vector<std::pair<int,int>> FindPath(int tx,int ty,int* cost){
  vector<std::pair<int,int>> path; if(cost) *cost=0;
  Unit& p=U[0]; if(!InB(tx,ty)||(tx==p.x&&ty==p.y)) return path;
  vector<int> dm; DistMap(tx,ty,&p,dm,false);
  int x=p.x, y=p.y; if(dm[Idx(x,y)]>=(1<<27)) return path;
  int guard=0;
  while(!(x==tx&&y==ty)&&guard++<200){
    int bx=-1,by=-1,bd=dm[Idx(x,y)];
    for(int k=0;k<8;k++){ int nx=x+DX8[k], ny=y+DY8[k]; if(!InB(nx,ny)||!CanStep(x,y,nx,ny,&p)) continue; int o=UnitAt(nx,ny); if(o>=0&&o!=0) continue; if(dm[Idx(nx,ny)]<bd){ bd=dm[Idx(nx,ny)]; bx=nx; by=ny; } }
    if(bx<0) break; x=bx; y=by; path.push_back({x,y}); if(cost) *cost += At(x,y).t==T_DOOR?2:1;
  }
  return path;
}
static int VisibleHostiles(){ int n=0; for(size_t i=1;i<U.size();i++) if(IsHostile((int)i)&&At(U[i].x,U[i].y).vis) n++; return n; }
bool PlayerMove(int nx,int ny){
  Unit& p=U[0];
  if(!InB(nx,ny)||UnitAt(nx,ny)>=0) return false;
  if(!CanStep(p.x,p.y,nx,ny,&p)) return false;
  int cost = pc.moveFree>0? 0:1; if(At(nx,ny).t==T_DOOR) cost++;
  if(p.ap<cost) return false;
  if(pc.moveFree>0) pc.moveFree--;
  p.ap-=cost;
  if(At(nx,ny).t==T_DOOR) At(nx,ny).t=T_DOOR_OPEN;
  if(nx!=p.x) p.face=nx<p.x;
  int before=VisibleHostiles();
  p.x=nx; p.y=ny;
  Cell& c=At(nx,ny);
  if(c.p==PR_CORE){ c.p=0; MS.gotCore=true; Log("You secure the data core. Get to extraction!",P::gold); }
  ComputeFOV();
  if(VisibleHostiles()>before){ PATH.clear(); hasPending=false; Log("Hostile spotted.",P::acc); }
  busy=0.07f;
  return true;
}
static bool PlayerStep(){
  auto nxt=PATH.front(); PATH.erase(PATH.begin());
  return PlayerMove(nxt.first,nxt.second);
}

void Reload(){
  const ItemDef* w=Weapon(); if(!w||w->mag<=0){ Log("Nothing to reload.",P::dim); return; }
  Inst& wi=WeaponInst(); int need=w->mag-wi.mag; if(need<=0){ Log("Magazine already full.",P::dim); return; }
  if(pc.ammo<=0){ Log("Out of ammunition!",P::blood); return; }
  if(gs==GS_MISSION){ if(U[0].ap<2){ Log("Need 2 AP to reload.",P::acc); return; } U[0].ap-=2; }
  int take=std::min(need,pc.ammo); wi.mag+=take; pc.ammo-=take; Log("Reloaded.",P::dim); SFX_Play(SFX_RELOAD); busy=0.2f;
}

// ================================================================ items
bool ItemNeedsTarget(const ItemDef& d){
  if(d.kind==IK_GRENADE) return true;
  if(d.kind==IK_TOOL) return !(d.sub==TL_SCANNER||d.sub==TL_DRONE);
  return false;
}
int ItemRange(const ItemDef& d){
  if(d.kind==IK_GRENADE) return 6+(pc.perk[P_GRENADIER]?2:0);
  if(d.kind==IK_TOOL){ if(d.sub==TL_DECOY) return 5; if(d.sub==TL_TURRET) return 2; if(d.sub==TL_SPIKE) return 3; return 1; }
  return 0;
}
static bool Demolish(int x,int y){
  Cell& c=At(x,y);
  if(PropBlocks(c.p)){ if(c.p==PR_BARREL||c.p==PR_GAS||c.p==PR_GENERATOR){ HitProp(x,y,30,DT_BLAST,0); return true; } c.p=(LOOT.count(Idx(x,y))&&!LOOT[Idx(x,y)].empty())?PR_LOOT:0; c.decal=2; Burst(x*16+8.f,y*16+8.f,10,{110,100,90,255},70); return true; }
  bool space=false; for(int k=0;k<4;k++){ int nx=x+DX8[k],ny=y+DY8[k]; if(InB(nx,ny)&&At(nx,ny).t==T_SPACE) space=true; }
  switch(c.t){
    case T_WALL: case T_SHUTTER: case T_VENT:
      if(space){ c.t=T_WINDOW_BROKEN; StartBreach(x,y); } else c.t=T_RUBBLE; break;
    case T_DOOR: case T_DOOR_LOCKED: case T_DOOR_OPEN: c.t=T_RUBBLE; break;
    case T_WINDOW: c.t=T_WINDOW_BROKEN; StartBreach(x,y); break;
    case T_AIRLOCK: c.t=T_AIRLOCK_OPEN; StartBreach(x,y); break;
    default: return false;
  }
  SHAKE+=5; Burst(x*16+8.f,y*16+8.f,16,{120,120,130,255},90,0.7f); Alert(x,y,8); ComputeFOV(); return true;
}
static void Consume(int idx){ if(idx<0||idx>=(int)pc.pack.size()) return; pc.pack[idx].n--; if(pc.pack[idx].n<=0) pc.pack.erase(pc.pack.begin()+idx); }
static int HealAmt(int base){ int h=base*(100+pc.st[ST_HEAL])/100; if(pc.perk[P_MEDIC]) h=h*3/2; return std::max(1,h); }

void UseItemAt(int idx,int tx,int ty){
  if(idx<0||idx>=(int)pc.pack.size()) return;
  const ItemDef& d=ITEMS[pc.pack[idx].id]; bool inM=gs==GS_MISSION;
  int apc = d.kind==IK_AMMO?1 : d.kind==IK_DRUG&&d.sub<0 ? 0 : 2;
  if(inM&&U[0].ap<apc){ Log("Not enough AP.",P::acc); return; }
  auto spend=[&]{ if(inM) U[0].ap-=apc; Consume(idx); };
  if(d.name=="Gwantso Ink Draught"||d.name=="Leadroot Tonic"){ bool ink=d.name[0]=='G'; int v=ink?40:20; int had=pc.bloom; pc.bloom=std::max(0,pc.bloom-v);
    if(!ink){ pc.buff[B_RTOX]=20; pc.buffT[B_RTOX]=4; }
    Log("You drink the "+d.name+". Bloom "+std::to_string(had)+" -> "+std::to_string(pc.bloom)+".",P::good); if(inM) Pop(U[0].x,U[0].y,"-"+std::to_string(had-pc.bloom)+" bloom",P::good);
    apc=inM?1:0; spend(); Recalc(); return; }
  switch(d.kind){
    case IK_MED: { int h=HealAmt(d.power); if(inM){ U[0].hp=std::min(U[0].maxhp,U[0].hp+h); U[0].bleed=0; pc.hp=U[0].hp; Pop(U[0].x,U[0].y,"+"+std::to_string(h),P::good); } else pc.hp=std::min(pc.maxhp,pc.hp+h);
      Log("You use the "+d.name+" (+"+std::to_string(h)+" HP).",P::good); spend(); break; }
    case IK_DRUG:
      if(d.sub<0){ if(!inM){ Log("Save that for a fight.",P::dim); return; } U[0].ap+=d.power; Pop(U[0].x,U[0].y,"+"+std::to_string(d.power)+" AP",P::gold); }
      else { pc.buff[d.sub]=d.power; pc.buffT[d.sub]=d.dur+1;
        if(inM){ if(d.sub==B_RTOX) U[0].poison=0; if(d.sub==B_RFIRE){ U[0].burn=0; } if(d.sub==B_SIGHT) U[0].stun=0; }
        Recalc(); ComputeFOV(); }
      Log("You take the "+d.name+".",P::psi); spend(); break;
    case IK_AMMO: pc.ammo+=d.power; Log("+"+std::to_string(d.power)+" rounds.",P::dim); spend(); break;
    case IK_FUEL: if(inM){ Log("Fuel cells are used aboard the ship.",P::dim); return; } pc.fuel+=d.power; Log("+1 fuel.",P::gold); spend(); break;
    case IK_GRENADE: {
      if(!inM) return; int r=ItemRange(d); Unit& p=U[0];
      if(Dist(p.x,p.y,tx,ty)>r||!LOS(p.x,p.y,tx,ty)){ Log("Out of throwing range.",P::acc); return; }
      int rb=pc.perk[P_GRENADIER]?1:0, mk=d.power;
      TRACERS.push_back({p.x*16+8.f,p.y*16+8.f,tx*16+8.f,ty*16+8.f,0.25f,P::ink});
      Log("You throw the "+d.name+".",P::ink); SFX_Play(SFX_THROW); spend();
      switch(d.sub){
        case G_FRAG: Explode(tx,ty,1+rb,8+4*mk,DT_BLAST,false,0); break;
        case G_FIRE: AddFire(tx,ty,1+rb,3+mk); for(int j=-1-rb;j<=1+rb;j++) for(int i=-1-rb;i<=1+rb;i++){ int o=UnitAt(tx+i,ty+j); if(o>=0){ DamageUnit(o,4+mk,DT_FIRE,0); if(U[o].alive) U[o].burn=3; } } break;
        case G_EMP: Burst(tx*16+8.f,ty*16+8.f,30,P::shock,140); for(size_t o=0;o<U.size();o++) if(U[o].alive&&Dist(U[o].x,U[o].y,tx,ty)<=2+rb){ bool m=o==0?RACES[pc.race].mech:(ENEMIES[U[o].def].flags&EF_MACHINE); if(m){ DamageUnit((int)o,10+5*mk,DT_SHOCK,0); if(U[o].alive) U[o].stun=2; } } break;
        case G_GAS: AddGas(tx,ty,1+rb,6+mk); Alert(tx,ty,4); break;
        case G_SMOKE: AddSmoke(tx,ty,2+rb,5+mk); ComputeFOV(); break;
        case G_FLASH: Burst(tx*16+8.f,ty*16+8.f,30,WHITE,160); for(size_t o=0;o<U.size();o++) if(U[o].alive&&Dist(U[o].x,U[o].y,tx,ty)<=2+rb&&LOS(tx,ty,U[o].x,U[o].y)){ bool m=o==0?RACES[pc.race].mech:(ENEMIES[U[o].def].flags&EF_MACHINE); if(!m){ U[o].stun=std::max(U[o].stun,1+(mk>=3)); Pop(U[o].x,U[o].y,"blinded",WHITE); } } Alert(tx,ty,10); break;
        case G_CRYO: Burst(tx*16+8.f,ty*16+8.f,30,{180,230,255,255},90); for(int j=-1-rb;j<=1+rb;j++) for(int i=-1-rb;i<=1+rb;i++){ if(!InB(tx+i,ty+j)) continue; At(tx+i,ty+j).fire=0; int o=UnitAt(tx+i,ty+j); if(o>=0){ DamageUnit(o,3+2*mk,DT_KIN,0); if(U[o].alive){ U[o].stun=2; U[o].burn=0; } } } break;
        case G_VOID: {
          Burst(tx*16+8.f,ty*16+8.f,40,P::psi,-120,0.8f);
          for(int pass=0;pass<2;pass++) for(size_t o=0;o<U.size();o++){ Unit& u=U[o]; if(!u.alive||IsAnchoredU((int)o)) continue; int d=Dist(u.x,u.y,tx,ty); if(d==0||d>3+rb) continue;
            int nx=u.x+((tx>u.x)-(tx<u.x)), ny=u.y+((ty>u.y)-(ty<u.y)); if(Walkable(nx,ny,nullptr,false)&&UnitAt(nx,ny)<0){ u.x=nx; u.y=ny; } }
          for(size_t o=0;o<U.size();o++) if(U[o].alive&&Dist(U[o].x,U[o].y,tx,ty)<=1) DamageUnit((int)o,5+3*mk,DT_PSI,0);
          break; }
        case G_CLUSTER: for(int k=0;k<4;k++){ int cx=tx+rng.range(-2,2), cy=ty+rng.range(-2,2); if(InB(cx,cy)&&!Opaque(cx,cy)) Explode(cx,cy,1,5+3*mk,DT_BLAST,false,0); } break;
        case G_SHOCK: Burst(tx*16+8.f,ty*16+8.f,24,P::shock,120); for(int j=-1-rb;j<=1+rb;j++) for(int i=-1-rb;i<=1+rb;i++){ int o=UnitAt(tx+i,ty+j); if(o>=0) DamageUnit(o,6+3*mk,DT_SHOCK,0); }
          for(int j=-1-rb;j<=1+rb;j++) for(int i=-1-rb;i<=1+rb;i++) if(InB(tx+i,ty+j)&&At(tx+i,ty+j).t==T_WATER){ ShockWater(tx+i,ty+j,6+3*mk,0); j=99; break; } break;
      }
      Alert(tx,ty,8); busy=0.25f; break; }
    case IK_TOOL: {
      if(!inM){ Log("Tools are used on missions.",P::dim); return; }
      Unit& p=U[0]; int g=d.power;
      if(ItemNeedsTarget(d)&&Dist(p.x,p.y,tx,ty)>ItemRange(d)){ Log("Too far away.",P::acc); return; }
      Cell& c=At(tx,ty); int o=UnitAt(tx,ty);
      switch(d.sub){
        case TL_BREACH: if(o>=0||!Demolish(tx,ty)){ Log("Nothing to breach there.",P::dim); return; } Log("BOOM. The breach charge blows through.",P::fire); Explode(tx,ty,0,12,DT_BLAST,false,0); spend(); break;
        case TL_SPIKE:
          if(o>0&&(ENEMIES[U[o].def].flags&EF_HACKABLE)&&U[o].team==1){ U[o].team=2; Log("Spike in. The "+ENEMIES[U[o].def].name+" is yours now.",P::shock); spend(); break; }
          if(Dist(p.x,p.y,tx,ty)>1){ Log("Get adjacent to the device.",P::acc); return; }
          if(c.p==PR_TERMINAL&&c.ps==0){ c.ps=1; spend(); OpenTerminal(tx,ty); break; }
          if(c.t==T_DOOR_LOCKED){ c.t=T_DOOR; Log("Lock bypassed.",P::shock); spend(); break; }
          if(c.p==PR_LOCKER&&c.ps==1){ c.ps=0; Log("Locker unlocked.",P::shock); spend(); break; }
          Log("Nothing to hack there.",P::dim); return;
        case TL_LOCKPICK: case TL_TORCH:
          if(c.t==T_DOOR_LOCKED||(c.p==PR_LOCKER&&c.ps==1)){
            bool ok = d.sub==TL_TORCH || rng.chance(55+15*g);
            if(ok){ if(c.t==T_DOOR_LOCKED) c.t = d.sub==TL_TORCH? T_DOOR_OPEN : T_DOOR; else c.ps=0; Log(d.sub==TL_TORCH?"You cut through the lock.":"Click. Unlocked.",P::good); }
            else Log("The pick snaps in the lock.",P::acc);
            spend(); break; }
          Log("Nothing locked there.",P::dim); return;
        case TL_SCANNER: pc.scanT=2+2*g; Log("Motion scanner online.",P::shock); spend(); break;
        case TL_DECOY: if(!Walkable(tx,ty,nullptr,false)||o>=0){ Log("Can't place it there.",P::acc); return; } SpawnUnit(E_DECOY,tx,ty,0,1); U.back().maxhp=U.back().hp=8+6*g; Alert(tx,ty,12); Log("The decoy starts screaming on every channel.",P::shock); spend(); break;
        case TL_COVER: if(!Walkable(tx,ty,nullptr,false)||o>=0||c.p){ Log("Can't place it there.",P::acc); return; } c.p=PR_COVER; Log("Cover deployed.",P::dim); spend(); break;
        case TL_TURRET: if(!Walkable(tx,ty,nullptr,false)||o>=0){ Log("Can't place it there.",P::acc); return; } SpawnUnit(E_AUTOTURRET,tx,ty,2,1); U.back().life=4+3*g; Log("Turret deployed.",P::shock); spend(); break;
        case TL_DRONE: pc.buff[B_REGEN]=2+2*g; pc.buffT[B_REGEN]=5; Log("The med drone hovers over your shoulder.",P::good); spend(); break;
        case TL_MINE: if(!Walkable(tx,ty,nullptr,false)||o>=0||c.p){ Log("Can't place it there.",P::acc); return; } c.p=PR_MINE; Log("Mine armed.",P::fire); spend(); break;
      }
      busy=0.2f; break; }
    default: break;
  }
  ComputeFOV();
}

// ================================================================ skills
bool UseSkill(int slot,int tx,int ty){
  if(slot<0||slot>=SkillSlots()) return false;
  int sk=SkillOf(slot); if(sk==SK_NONE) return false; const SkillDef& s=SKILLS[sk]; Unit& p=U[0];
  if(pc.cd[slot]>0){ Log(string(s.name)+" is recharging.",P::acc); return false; }
  int apc=SkillAP(sk); const int rg=SkillRange(sk); const float pw=SkillPow(sk);
  if(p.ap<apc){ Log("Not enough AP.",P::acc); return false; }
  int d=Dist(p.x,p.y,tx,ty); int o=UnitAt(tx,ty); bool vis=InB(tx,ty)&&At(tx,ty).vis;
  bool ok=true;
  switch(sk){
    case SK_CHARGE: {
      if(!IsHostile(o)||!vis||d>rg){ Log("Pick a visible enemy within 4.",P::acc); return false; }
      auto l=Line(p.x,p.y,tx,ty);
      for(size_t k=1;k+1<l.size();k++){ int cx=l[k].first, cy=l[k].second; if(!Walkable(cx,cy,&p,false)||UnitAt(cx,cy)>=0) { Log("The charge path is blocked.",P::acc); return false; } }
      for(size_t k=1;k+1<l.size();k++){ p.x=l[k].first; p.y=l[k].second; }
      int dmg=(int)(rng.range(6,10)*(1+pc.st[ST_MDMG]/100.f)*1.5f*pw);
      Log("You slam into the "+ENEMIES[U[o].def].name+"!",P::acc); SHAKE+=6;
      DamageUnit(o,dmg,DT_KIN,0,false,true); if(U[o].alive){ U[o].stun=1; Shove(0,o,2); }
      Alert(p.x,p.y,6); break; }
    case SK_BRACE: p.brace=1; Log("You brace yourself.",P::steel); break;
    case SK_DEMOLISH: if(d!=1||!Demolish(tx,ty)){ Log("Pick an adjacent wall, door or object.",P::acc); return false; } Log("You smash straight through.",P::acc); break;
    case SK_AIMED: {
      const ItemDef* w=Weapon(); if(!w||w->melee){ Log("Aimed Shot needs a ranged weapon.",P::acc); return false; }
      if(!IsHostile(o)||!vis||!LOS(p.x,p.y,tx,ty)){ Log("Pick a visible enemy.",P::acc); return false; }
      DoAttack(0,tx,ty,35,true,pw,true); break; }
    case SK_OVERWATCH: p.ow=1; Log("You settle into overwatch.",P::gold); break;
    case SK_FAN: {
      const ItemDef* w=Weapon(); if(!w||w->melee){ Log("Needs a ranged weapon.",P::acc); return false; }
      int n=0; for(size_t i=1;i<U.size();i++) if(IsHostile((int)i)&&At(U[i].x,U[i].y).vis&&Dist(p.x,p.y,U[i].x,U[i].y)<=w->range&&LOS(p.x,p.y,U[i].x,U[i].y)){ if(w->mag>0&&WeaponInst().mag<=0) break; DoAttack(0,U[i].x,U[i].y,-10,false,1,true); n++; }
      if(!n){ Log("No targets in range.",P::acc); return false; } Log("You fan the hammer!",P::gold); break; }
    case SK_RHACK: {
      if(d>rg||!vis){ Log("Pick a visible device within 7.",P::acc); return false; }
      Cell& c=At(tx,ty);
      if(o>0&&(ENEMIES[U[o].def].flags&EF_HACKABLE)&&U[o].team==1){ U[o].team=2; Log("Remote override: the "+ENEMIES[U[o].def].name+" now fights for you.",P::shock); }
      else if(c.p==PR_TERMINAL&&c.ps<=1){ c.ps=1; OpenTerminal(tx,ty); }
      else if(c.t==T_DOOR_LOCKED){ c.t=T_DOOR; Log("Lock released.",P::shock); }
      else if(c.p==PR_LOCKER&&c.ps==1){ c.ps=0; Log("Locker released.",P::shock); }
      else { Log("Nothing hackable there.",P::acc); return false; }
      break; }
    case SK_TURRET: if(d>rg||!Walkable(tx,ty,nullptr,false)||o>=0){ Log("Pick an empty tile within 2.",P::acc); return false; } SpawnUnit(E_AUTOTURRET,tx,ty,2,1); U.back().life=(int)(8*pw); Log("Auto-turret deployed.",P::shock); break;
    case SK_OVERLOAD: {
      if(d>rg||!vis){ Log("Pick a visible device within 7.",P::acc); return false; }
      Cell& c=At(tx,ty);
      if(o>0&&(ENEMIES[U[o].def].flags&EF_MACHINE)){ Log("You overload the "+ENEMIES[U[o].def].name+"'s core!",P::shock); DamageUnit(o,(int)((20+pc.st[ST_HACK]/2)*pw),DT_SHOCK,0); Explode(tx,ty,1,8,DT_SHOCK,false,0); }
      else if(c.p==PR_TERMINAL||c.p==PR_MEDST){ c.p=0; Log("The console explodes!",P::shock); Explode(tx,ty,1,12,DT_SHOCK,true,0); }
      else if(c.p==PR_GENERATOR||c.p==PR_BARREL||c.p==PR_GAS){ HitProp(tx,ty,30,DT_BLAST,0); }
      else { Log("Nothing electronic there.",P::acc); return false; }
      break; }
    case SK_PATCH: { int h=HealAmt((int)(p.maxhp*35/100*pw)); p.hp=std::min(p.maxhp,p.hp+h); p.bleed=p.burn=p.poison=0; pc.hp=p.hp; Pop(p.x,p.y,"+"+std::to_string(h),P::good); Log("Field patch applied.",P::good); break; }
    case SK_ADRENAL: { int g=(int)lroundf(3*pw); p.ap+=g; Pop(p.x,p.y,"+"+std::to_string(g)+" AP",P::gold); } Log("Adrenaline floods your veins.",P::gold); break;
    case SK_TOXCLOUD: if(d>rg||!LOS(p.x,p.y,tx,ty)){ Log("Out of range.",P::acc); return false; } AddGas(tx,ty,pw>1?2:1,(int)(8*pw)); Log("Toxin cloud released.",P::toxic); break;
    case SK_SPIKE: {
      if(!IsHostile(o)||!vis||d>rg||!LOS(p.x,p.y,tx,ty)){ Log("Pick a visible enemy within 8.",P::acc); return false; }
      int dmg=(int)((rng.range(8,12)+pc.st[ST_PSI]/2)*pw); Burst(tx*16+8.f,ty*16+8.f,14,P::psi,80);
      TRACERS.push_back({p.x*16+8.f,p.y*16+8.f,tx*16+8.f,ty*16+8.f,0.2f,P::psi});
      DamageUnit(o,dmg,DT_PSI,0); if(U[o].alive&&rng.chance(20)){ U[o].stun=1; Pop(tx,ty,"stunned",P::psi); } break; }
    case SK_BLINK: if(d>rg||!vis||!Walkable(tx,ty,&p,false)||o>=0){ Log("Pick a visible open tile within 5.",P::acc); return false; }
      Burst(p.x*16+8.f,p.y*16+8.f,16,P::psi,80); p.x=tx; p.y=ty; p.dx=(float)tx; p.dy=(float)ty; Burst(tx*16+8.f,ty*16+8.f,16,P::psi,80); break;
    case SK_DOMINATE:
      if(!IsHostile(o)||!vis||d>rg||U[o].boss){ Log("Pick a visible, non-boss enemy within 6.",P::acc); return false; }
      U[o].team=2; U[o].dom=(int)lroundf(3*pw); Log("The "+ENEMIES[U[o].def].name+"'s mind is yours.",P::psi); Burst(tx*16+8.f,ty*16+8.f,16,P::psi,60); break;
    // ---- talent-tree abilities
    case SK_SLAM: { int n=0; for(size_t i=1;i<U.size();i++) if(IsHostile((int)i)&&Dist(p.x,p.y,U[i].x,U[i].y)<=rg){ int dmg=(int)(rng.range(8,12)*(1+pc.st[ST_MDMG]/100.f)*pw);
        DamageUnit((int)i,dmg,DT_KIN,0,false,true); if(U[i].alive){ U[i].stun=std::max(U[i].stun,1); Pop(U[i].x,U[i].y,"stunned",P::steel); } n++; }
      SHAKE+=8; Burst(p.x*16+8.f,p.y*16+8.f,26,{170,160,140,255},110,0.6f); Alert(p.x,p.y,8); Log(n?"You slam the deck - the shockwave floors them.":"You slam the deck. Nothing in reach.",P::acc); break; }
    case SK_WARCRY: { int n=0; for(size_t i=1;i<U.size();i++) if(IsHostile((int)i)&&!U[i].boss&&Dist(p.x,p.y,U[i].x,U[i].y)<=rg&&At(U[i].x,U[i].y).vis){ U[i].panic=std::max(U[i].panic,1); Pop(U[i].x,U[i].y,"panic",P::psi); n++; }
      pc.buff[B_ARMOR]=(int)lroundf(2*pw); pc.buffT[B_ARMOR]=3; Recalc(); Alert(p.x,p.y,10); Log("You roar. "+std::to_string(n)+" foes falter.",P::acc); break; }
    case SK_IMMOVABLE: p.brace=1; pc.buff[B_ARMOR]=(int)lroundf(3*pw); pc.buffT[B_ARMOR]=4; Recalc(); Log("You plant your feet. Nothing moves you.",P::steel); break;
    case SK_BREACHBOMB: if(d>rg||!vis||(!LOS(p.x,p.y,tx,ty)&&!Opaque(tx,ty))){ Log("Pick a visible tile within 4.",P::acc); return false; }
      if(d<=1){ Log("Too close - you'd catch the blast.",P::acc); return false; }
      if(Opaque(tx,ty)) Demolish(tx,ty); Explode(tx,ty,1,(int)(14*pw),DT_BLAST,false,0); Log("The breach bomb goes off.",P::fire); break;
    case SK_RICOCHET: case SK_KILLSHOT: case SK_QUICKDRAW: {
      const ItemDef* w=Weapon(); if(!w||w->melee){ Log("Needs a ranged weapon.",P::acc); return false; }
      if(!IsHostile(o)||!vis||!LOS(p.x,p.y,tx,ty)||d>w->range){ Log("Pick a visible enemy in weapon range.",P::acc); return false; }
      if(sk!=SK_QUICKDRAW&&w->mag>0&&WeaponInst().mag<=0){ SFX_Play(SFX_EMPTY); Log("Magazine empty - reload with R.",P::acc); return false; }
      if(sk==SK_QUICKDRAW){ Inst& wi=WeaponInst(); if(w->mag>0){ int need=w->mag-wi.mag, got=std::min(need,pc.ammo); wi.mag+=got; pc.ammo-=got; SFX_Play(SFX_RELOAD); }
        DoAttack(0,tx,ty,0,false,pw,true); Log("Quickdraw!",P::gold); break; }
      if(sk==SK_KILLSHOT){ DoAttack(0,tx,ty,25,true,2.f*pw,true); Log("Killshot.",P::gold); break; }
      DoAttack(0,tx,ty,10,false,pw,true);
      { int best=-1,bd=99; for(size_t i=1;i<U.size();i++) if((int)i!=o&&IsHostile((int)i)&&At(U[i].x,U[i].y).vis){ int dd=Dist(tx,ty,U[i].x,U[i].y); if(dd<=4+SkillMod(sk,2)&&dd<bd&&LOS(tx,ty,U[i].x,U[i].y)){ bd=dd; best=(int)i; } }
        if(best>=0){ TRACERS.push_back({tx*16+8.f,ty*16+8.f,U[best].x*16+8.f,U[best].y*16+8.f,0.2f,P::gold}); int dmg=(int)(rng.range(w->dmin,w->dmax)*(1+pc.st[ST_RDMG]/100.f)*0.8f*pw); DamageUnit(best,dmg,w->dt,0); Log("The round ricochets!",P::gold); } }
      break; }
    case SK_STEADY: pc.buff[B_ACC]=(int)lroundf(25*pw); pc.buffT[B_ACC]=3; Recalc(); Log("You slow your breathing. The world holds still.",P::gold); break;
    case SK_ARC: if(!IsHostile(o)||!vis||d>rg||!LOS(p.x,p.y,tx,ty)){ Log("Pick a visible enemy in range.",P::acc); return false; }
      TRACERS.push_back({p.x*16+8.f,p.y*16+8.f,tx*16+8.f,ty*16+8.f,0.3f,P::shock}); Burst(tx*16+8.f,ty*16+8.f,16,P::shock,90);
      DamageUnit(o,(int)((10+pc.st[ST_HACK]/4)*pw),DT_SHOCK,0); ShockWater(tx,ty,(int)(6*pw),0); break;
    case SK_BLACKOUT: { int n=0; for(size_t i=1;i<U.size();i++) if(IsHostile((int)i)&&Dist(p.x,p.y,U[i].x,U[i].y)<=rg){
        bool mech=(ENEMIES[U[i].def].flags&EF_MACHINE)!=0; if(mech||rng.chance(30)){ U[i].stun=std::max(U[i].stun,mech?(int)lroundf(2*pw):1); Pop(U[i].x,U[i].y,"stunned",P::shock); n++; } }
      Burst(p.x*16+8.f,p.y*16+8.f,30,P::shock,140,0.5f); Log("EMP pulse: "+std::to_string(n)+" targets disabled.",P::shock); break; }
    case SK_BARRICADE: if(d>rg||d<1||!Walkable(tx,ty,nullptr,false)||o>=0||At(tx,ty).p){ Log("Pick an empty tile within 2.",P::acc); return false; }
      At(tx,ty).p=PR_CRATE; At(tx,ty).ps=0; Burst(tx*16+8.f,ty*16+8.f,10,{150,140,120,255},60); Log("Barricade up.",P::steel); break;
    case SK_CLOAKFIELD: pc.buff[B_CLOAK]=1; pc.buffT[B_CLOAK]=3; Recalc(); Log("You fold the light around you.",P::psi); break;
    case SK_DART: if(!IsHostile(o)||!vis||d>rg||!LOS(p.x,p.y,tx,ty)){ Log("Pick a visible enemy in range.",P::acc); return false; }
      TRACERS.push_back({p.x*16+8.f,p.y*16+8.f,tx*16+8.f,ty*16+8.f,0.2f,P::toxic}); DamageUnit(o,(int)(rng.range(6,9)*pw),DT_TOX,0); if(U[o].alive) U[o].poison=std::max(U[o].poison,4); break;
    case SK_TRIAGE: { int h=HealAmt((int)(p.maxhp*20/100*pw)); p.hp=std::min(p.maxhp,p.hp+h); pc.hp=p.hp; Pop(p.x,p.y,"+"+std::to_string(h),P::good);
      for(size_t i=1;i<U.size();i++) if(U[i].alive&&U[i].team!=1&&Dist(p.x,p.y,U[i].x,U[i].y)<=rg){ int a=std::max(1,(int)(U[i].maxhp/2*pw)); U[i].hp=std::min(U[i].maxhp,U[i].hp+a); Pop(U[i].x,U[i].y,"+"+std::to_string(a),P::good); }
      Burst(p.x*16+8.f,p.y*16+8.f,20,P::good,70); Log("Triage field deployed.",P::good); break; }
    case SK_STIMS: pc.buff[B_ACC]=(int)lroundf(20*pw); pc.buffT[B_ACC]=4; pc.buff[B_MDMG]=(int)lroundf(25*pw); pc.buffT[B_MDMG]=4; Recalc(); Log("Stims hit your bloodstream.",P::gold); break;
    case SK_ACID: if(d>rg||!vis||!LOS(p.x,p.y,tx,ty)){ Log("Pick a visible tile within 5.",P::acc); return false; }
      for(size_t i=1;i<U.size();i++) if(U[i].alive&&U[i].team==1&&Dist(tx,ty,U[i].x,U[i].y)<=1){ DamageUnit((int)i,(int)(rng.range(8,12)*pw),DT_TOX,0); if(U[i].alive) U[i].armorDmg+=3; }
      Burst(tx*16+8.f,ty*16+8.f,22,{160,230,60,255},80); Log("The flask shatters in a hiss of acid.",P::toxic); break;
    case SK_SCREAM: { int n=0; for(size_t i=1;i<U.size();i++) if(IsHostile((int)i)&&Dist(p.x,p.y,U[i].x,U[i].y)<=rg){ DamageUnit((int)i,(int)((6+pc.st[ST_PSI]/4)*pw),DT_PSI,0);
        if(U[i].alive&&rng.chance(30)){ U[i].stun=std::max(U[i].stun,1); Pop(U[i].x,U[i].y,"stunned",P::psi); } n++; }
      Burst(p.x*16+8.f,p.y*16+8.f,34,P::psi,130,0.6f); SHAKE+=4; Log(n?"You scream with the Murmur's voice.":"Your scream echoes through empty decks.",P::psi); break; }
    case SK_GRAVITY: { if(d>rg||!vis){ Log("Pick a visible tile in range.",P::acc); return false; }
      int R=3+(pw>1?1:0), n=0;
      for(int pass=0;pass<2;pass++) for(size_t i=1;i<U.size();i++){ Unit& u=U[i]; if(!IsHostile((int)i)||Dist(tx,ty,u.x,u.y)>R||IsAnchoredU((int)i)) continue;
        int sx=(tx>u.x)-(tx<u.x), sy=(ty>u.y)-(ty<u.y); int nx=u.x+sx, ny=u.y+sy; if((sx||sy)&&Walkable(nx,ny,&u,false)&&UnitAt(nx,ny)<0){ u.x=nx; u.y=ny; }
        if(pass==1){ u.stun=std::max(u.stun,1); n++; } }
      Burst(tx*16+8.f,ty*16+8.f,30,P::psi,-90,0.7f); Log("Space folds inward - "+std::to_string(n)+" caught.",P::psi); break; }
    case SK_SWAP: { if(o<=0||!U[o].alive||!vis||d>rg||IsAnchoredU(o)){ Log("Pick a visible creature within 6.",P::acc); return false; }
      Unit& t=U[o]; std::swap(p.x,t.x); std::swap(p.y,t.y); p.dx=(float)p.x; p.dy=(float)p.y; t.dx=(float)t.x; t.dy=(float)t.y;
      if(IsHostile(o)){ t.stun=std::max(t.stun,1); Pop(t.x,t.y,"stunned",P::psi); } Burst(p.x*16+8.f,p.y*16+8.f,16,P::psi,80); Burst(t.x*16+8.f,t.y*16+8.f,16,P::psi,80); break; }
    case SK_HYSTERIA: { int n=0; for(size_t i=1;i<U.size();i++) if(IsHostile((int)i)&&!U[i].boss&&At(U[i].x,U[i].y).vis){ U[i].panic=std::max(U[i].panic,2); Pop(U[i].x,U[i].y,"panic",P::psi); n++; }
      if(!n){ Log("No minds in sight.",P::acc); return false; } Log("Terror floods "+std::to_string(n)+" minds.",P::psi); break; }
    default: ok=false;
  }
  if(!ok) return false;
  { static const int SKS[SK_COUNT]={SFX_CLICK,SFX_DASH,SFX_DEPLOY,SFX_PUNCH,SFX_SMARTLINK,SFX_SMARTLINK,SFX_RIFLE,SFX_HACK,SFX_DEPLOY,SFX_PULSE,SFX_HEAL,SFX_OVERCLOCK,SFX_SPIT,SFX_PSI,SFX_CLOAK,SFX_PSI,
      SFX_PUNCH,SFX_ALERT,SFX_DEPLOY,SFX_THROW,SFX_SMARTLINK,SFX_SMARTLINK,SFX_SMARTLINK,SFX_RELOAD,SFX_SHOCK,SFX_PULSE,SFX_DEPLOY,SFX_CLOAK,SFX_SPIT,SFX_HEAL,SFX_OVERCLOCK,SFX_SPIT,SFX_PSI,SFX_PSI,SFX_PSI,SFX_PSI};
    if(sk!=SK_FAN&&sk!=SK_AIMED) SFX_Play(SKS[sk]); }
  p.ap-=apc; pc.cd[slot]=SkillCD(sk);
  if(pc.cls==4) AddBloom(4); // Alchemists split raw magic with their own bodies
  ComputeFOV(); busy=std::max(busy,0.2f);
  return true;
}

// ================================================================ environment actions
int HackChance(){ return std::max(5,std::min(95,30+pc.st[ST_HACK]*2)); }
static int ForceChance(){ const ItemDef* w=Weapon(); return std::max(5,std::min(90,25+pc.st[ST_MDMG]+((w&&w->melee)?15:0))); }
bool ObjectiveDone(){
  if(MS.type==0) return MS.gotCore;
  if(MS.type==2) return MS.bossDead;
  for(size_t i=1;i<U.size();i++) if(IsHostile((int)i)&&!(ENEMIES[U[i].def].flags&EF_STATIC)) return false;
  return true;
}

vector<Action> GetActions(int x,int y){
  vector<Action> A; if(!InB(x,y)||U.empty()) return A;
  Unit& p=U[0]; Cell& c=At(x,y); int d=Dist(p.x,p.y,x,y); bool vis=c.vis;
  auto add=[&](const string& l,int ap,int kind,bool adj,bool ok=true){ Action a; a.label=l; a.ap=ap; a.kind=kind; a.adj=adj; a.x=x; a.y=y; a.ok=ok&&p.ap>=ap; A.push_back(a); };
  int o=UnitAt(x,y);
  WStat w=UnitWeapon(p);
  if(o>0&&vis){
    const EnemyDef& e=ENEMIES[U[o].def];
    if(U[o].team==1){
      int hc=HitChance(p,x,y,w);
      if(w.melee) add("Attack "+e.name+" ("+std::to_string(hc)+"%)",w.apc,AK_ATTACK,true);
      else add("Shoot "+e.name+" ("+std::to_string(hc)+"%)",w.apc,AK_ATTACK,false,LOS(p.x,p.y,x,y));
    }
    if(U[o].def==E_SURVIVOR&&U[o].team==0) add("Talk to the survivor",0,AK_TALK,true);
    add("Shove "+e.name,2,AK_SHOVE,true);
  }
  if(!vis&&!c.seen) return A;
  switch(c.t){
    case T_DOOR: add("Open door",1,AK_OPEN,true); break;
    case T_DOOR_OPEN: if(o<0&&!c.p) add("Close door",1,AK_CLOSE,true); break;
    case T_DOOR_LOCKED:
      if(pc.perk[P_KEYMASTER]) add("Whisper the lock open",1,AK_WHISPER,true);
      add("Hack lock ("+std::to_string(HackChance())+"%)",2,AK_HACK,true);
      add("Force door ("+std::to_string(ForceChance())+"%, loud)",3,AK_FORCE,true); break;
    case T_WINDOW: add("Smash window - HULL BREACH",3,AK_SMASHWIN,true); if(!w.melee&&vis) add("Shoot window - HULL BREACH",w.apc,AK_ATTACK,false); break;
    case T_AIRLOCK: add("Cycle airlock - VENT ROOM",2,AK_CYCLE,true); break;
    case T_EXTRACT: if(d==0){ if(ObjectiveDone()) add("Extract to the Grey Mare",0,AK_EXTRACT,false); else add("Abort mission (no reward)",0,AK_ABORT,false); } break;
    case T_WALL: if(pc.perk[P_PHASE]&&!pc.usedPhase&&d==1){ int bx=x+(x-p.x), by=y+(y-p.y); if(Walkable(bx,by,&p,false)&&UnitAt(bx,by)<0) add("Ghoststep through the wall",2,AK_PHASE,true); } break;
    default: break;
  }
  switch(c.p){
    case PR_TERMINAL: if(c.ps==0) add("Hack terminal ("+std::to_string(HackChance())+"%)",2,AK_HACK,true); else if(c.ps==1) add("Use terminal",1,AK_USETERM,true); break;
    case PR_GENERATOR: if(c.ps<9) add("Shut down generator (lights out)",2,AK_SHUTDOWN,true); break;
    case PR_CRATE: add(c.ps?"Search crate (again)":"Search crate",c.ps?1:2,AK_SEARCH,true); add("Kick crate",2,AK_KICK,true); break;
    case PR_COVER: add("Kick cover",2,AK_KICK,true); break;
    case PR_BARREL: add("Kick barrel",2,AK_KICK,true); break;
    case PR_GAS: add("Kick gas canister",2,AK_KICK,true); break;
    case PR_LOCKER: if(c.ps==1){ if(pc.perk[P_KEYMASTER]) add("Whisper the lock open",1,AK_WHISPER,true); add("Hack locker ("+std::to_string(HackChance())+"%)",2,AK_HACK,true); add("Force locker ("+std::to_string(ForceChance())+"%)",3,AK_FORCE,true); } else add("Search locker",c.ps==2?1:2,AK_SEARCH,true); break;
    case PR_CORPSE: case PR_LOOT: if(LOOT.count(Idx(x,y))&&!LOOT[Idx(x,y)].empty()) add("Search",1,AK_SEARCH,true); break;
    case PR_BUNK: case PR_SHELF: case PR_BENCH: if(LOOT.count(Idx(x,y))&&!LOOT[Idx(x,y)].empty()) add(c.p==PR_BUNK?"Search bunk":c.p==PR_SHELF?"Search shelves":"Search workbench",1,AK_SEARCH,true); break;
    case PR_TANK: add("Smash specimen tank",2,AK_KICK,true); break;
    case PR_TABLE: if(c.ps==0) add("Flip table (full cover)",2,AK_FLIP,true); add("Kick table",2,AK_KICK,true); break;
    case PR_MEDST: if(c.ps==0) add("Use med station",2,AK_USEMED,true); break;
    case PR_PIPE: if(c.ps==0) add("Rupture gas pipe",2,AK_RUPTURE,true); break;
    case PR_CORE: add("Take data core",1,AK_TAKECORE,true); break;
    default: break;
  }
  if(o<0&&!w.melee&&vis&&(c.p==PR_BARREL||c.p==PR_GAS||c.p==PR_PIPE||c.p==PR_GENERATOR||c.p==PR_TERMINAL||c.p==PR_TANK||c.p==PR_MACHINE||c.p==PR_CONSOLE||(c.t==T_WATER&&w.dt==DT_SHOCK)))
    add("Shoot it ("+std::to_string(HitChance(p,x,y,w))+"%)",w.apc,AK_ATTACK,false,LOS(p.x,p.y,x,y));
  if(o<0&&Walkable(x,y,&p)&&d>0){ int cost=0; auto pth=FindPath(x,y,&cost); if(!pth.empty()) add("Move here ("+std::to_string(cost)+" AP)",0,AK_MOVE,false); }
  return A;
}

static void KickProp(int x,int y){
  Unit& p=U[0]; int sx=(x>p.x)-(x<p.x), sy=(y>p.y)-(y<p.y);
  Cell& c=At(x,y); int prop=c.p, ps=c.ps; int key=Idx(x,y);
  if(prop==PR_TANK){ HitProp(x,y,10,DT_KIN,0); return; }
  int cx=x, cy=y;
  for(int s=0;s<3;s++){
    int nx=cx+sx, ny=cy+sy; if(!InB(nx,ny)) break;
    int o=UnitAt(nx,ny); if(o>=0){ DamageUnit(o,5,DT_KIN,0); Pop(nx,ny,"bonk",P::ink); break; }
    if(!Walkable(nx,ny,nullptr,false)||At(nx,ny).p) break;
    cx=nx; cy=ny; if(At(cx,cy).fire) break;
  }
  if(cx==x&&cy==y){ Log("It won't budge.",P::dim); return; }
  c.p=0; c.ps=0; At(cx,cy).p=(uint8_t)prop; At(cx,cy).ps=(uint8_t)ps;
  if(LOOT.count(key)){ LOOT[Idx(cx,cy)]=LOOT[key]; LOOT.erase(key); }
  Log("You kick it across the deck.",P::dim);
  if(At(cx,cy).fire&&(prop==PR_BARREL||prop==PR_GAS)) HitProp(cx,cy,20,DT_FIRE,0);
}

void DoAction(const Action& a){
  Unit& p=U[0]; if(phase!=0) return;
  if(a.adj&&Dist(p.x,p.y,a.x,a.y)>1){
    int bx=-1,by=-1,bc=999;
    for(int k=0;k<8;k++){ int nx=a.x+DX8[k], ny=a.y+DY8[k]; if(!Walkable(nx,ny,&p)||(UnitAt(nx,ny)>=0&&!(nx==p.x&&ny==p.y))) continue; int cst=0; auto pth=FindPath(nx,ny,&cst); if(!pth.empty()&&cst<bc){ bc=cst; bx=nx; by=ny; } }
    if(bx<0){ Log("Can't reach that.",P::acc); return; }
    PATH=FindPath(bx,by); PENDING=a; hasPending=true; return;
  }
  if(p.ap<a.ap){ Log("Not enough AP.",P::acc); return; }
  Cell& c=At(a.x,a.y);
  switch(a.kind){
    case AK_MOVE: PATH=FindPath(a.x,a.y); return;
    case AK_ATTACK: {
      WStat w=UnitWeapon(p); int d=Dist(p.x,p.y,a.x,a.y);
      if(w.melee&&d>1){ Action b=a; b.adj=true; DoAction(b); return; }
      if(!w.melee&&!LOS(p.x,p.y,a.x,a.y)){ Log("No line of fire.",P::acc); return; }
      DoAttack(0,a.x,a.y); return; }
    case AK_SHOVE: { int o=UnitAt(a.x,a.y); if(o<=0) return; p.ap-=2; Shove(0,o,1+(pc.perk[P_KNOCKBACK]?1:0)); Alert(p.x,p.y,3); busy=0.15f; return; }
    case AK_OPEN: c.t=T_DOOR_OPEN; p.ap-=1; SFX_At(SFX_DOOR,a.x,a.y); break;
    case AK_CLOSE: c.t=T_DOOR; p.ap-=1; SFX_At(SFX_DOOR,a.x,a.y,1,0.85f); break;
    case AK_TALK: { int o=UnitAt(a.x,a.y); if(o>0) OpenSurvivorTalk(o); return; }
    case AK_WHISPER: if(c.t==T_DOOR_LOCKED) c.t=T_DOOR_OPEN; else c.ps=0; p.ap-=1; Log("The lock sighs open.",P::psi); break;
    case AK_HACK: {
      p.ap-=2; bool ok=rng.chance(HackChance()); SFX_Play(SFX_HACK); if(!ok) SFX_Play(SFX_DENIED,0.9f);
      if(c.p==PR_TERMINAL){ if(ok){ c.ps=1; OpenTerminal(a.x,a.y); } else { c.ps=3; Log("ACCESS DENIED. Alarm triggered!",P::blood); Alert(a.x,a.y,14); } }
      else if(c.p==PR_LOCKER){ if(ok){ c.ps=0; Log("Locker unlocked.",P::shock); } else { Log("Hack failed.",P::acc); Alert(a.x,a.y,5); } }
      else if(c.t==T_DOOR_LOCKED){ if(ok){ c.t=T_DOOR; Log("Lock bypassed.",P::shock); } else { Log("Hack failed. The lock buzzes angrily.",P::acc); Alert(a.x,a.y,6); } }
      break; }
    case AK_FORCE: { p.ap-=3; bool ok=rng.chance(ForceChance()); Alert(a.x,a.y,9); SFX_At(ok?SFX_KILL_MECH:SFX_HIT_METAL,a.x,a.y);
      if(ok){ if(c.t==T_DOOR_LOCKED) c.t=T_RUBBLE; else c.ps=0; Log("You wrench it open with a shriek of metal.",P::acc); SHAKE+=3; }
      else Log("It holds. Everyone heard that.",P::acc); break; }
    case AK_SEARCH: {
      p.ap-=a.ap;
      if((c.p==PR_CRATE||c.p==PR_LOCKER)&&c.ps!=2&&!(c.p==PR_CRATE&&c.ps==1)){ if(pc.perk[P_SCAVENGER]) LOOT[Idx(a.x,a.y)].push_back(RandomLoot(std::min(4,pc.sector+1),MS.faction)); c.ps = c.p==PR_LOCKER?2:1; }
      SFX_At(SFX_LOOT,a.x,a.y); OpenLoot(a.x,a.y); break; }
    case AK_KICK: p.ap-=2; SFX_At(SFX_BLUNT,a.x,a.y); KickProp(a.x,a.y); Alert(p.x,p.y,4); break;
    case AK_FLIP: p.ap-=2; c.ps=1; SFX_At(SFX_BLUNT,a.x,a.y,1,0.8f); Log("You flip the table for cover.",P::dim); break;
    case AK_USEMED: { p.ap-=2; c.ps=1; SFX_Play(SFX_HEAL); int h=HealAmt(p.maxhp/2); p.hp=std::min(p.maxhp,p.hp+h); p.bleed=p.poison=p.burn=0; pc.hp=p.hp; Pop(p.x,p.y,"+"+std::to_string(h),P::good); Log("The med station whirs and stitches you up.",P::good); break; }
    case AK_SHUTDOWN: { p.ap-=2; c.ps=9; MS.lights=false; Log("Generator offline. Darkness. Security turrets go dead.",P::dim);
      for(size_t i=1;i<U.size();i++) if(U[i].alive&&U[i].def==E_TURRET&&U[i].team==1) U[i].stun=999; break; }
    case AK_CYCLE: p.ap-=2; c.t=T_AIRLOCK_OPEN; StartBreach(a.x,a.y); break;
    case AK_SMASHWIN: p.ap-=3; SFX_At(SFX_GLASS,a.x,a.y); c.t=T_WINDOW_BROKEN; StartBreach(a.x,a.y); break;
    case AK_RUPTURE: p.ap-=2; c.ps=8; Log("You wrench the valve off. Gas hisses out.",P::toxic); AddGas(a.x,a.y,0,4); break;
    case AK_TAKECORE: p.ap-=1; c.p=0; MS.gotCore=true; Log("You secure the data core. Get to extraction!",P::gold); break;
    case AK_EXTRACT: MissionComplete(true); return;
    case AK_ABORT: MissionComplete(false); return;
    case AK_PHASE: { int bx=a.x+(a.x-p.x), by=a.y+(a.y-p.y); p.ap-=2; pc.usedPhase=true; Burst(p.x*16+8.f,p.y*16+8.f,12,P::psi,60); p.x=bx; p.y=by; Log("You step through the wall like smoke.",P::psi); break; }
    case AK_USETERM: OpenTerminal(a.x,a.y); return;
  }
  ComputeFOV(); busy=std::max(busy,0.12f);
}

void TermAction(int opt){
  if(termX<0) return; Cell& c=At(termX,termY); c.ps=2;
  switch(opt){
    case 0: { int n=0; for(auto& m:M) if(m.t==T_DOOR_LOCKED){ m.t=T_DOOR; n++; } Log("Door locks released: "+std::to_string(n)+".",P::shock); break; }
    case 1: { int n=0; for(size_t i=1;i<U.size();i++) if(U[i].alive&&(U[i].def==E_TURRET||U[i].def==E_DRONE)&&U[i].team==1){ U[i].team=2; U[i].stun=0; n++; } Log("Security grid seized: "+std::to_string(n)+" units now friendly.",P::shock); break; }
    case 2: MS.lights=false; Log("Lights killed. The ship goes dark.",P::dim); break;
    case 3: { for(int i=0;i<MW*MH;i++) if(M[i].t==T_AIRLOCK){ M[i].t=T_AIRLOCK_OPEN; StartBreach(i%MW,i/MW); } Log("All airlocks cycled. Hold on to something.",P::blood); break; }
    case 4: for(auto& m:M) if(m.t!=T_SPACE) m.seen=true; Log("Deck plans downloaded.",P::shock); break;
    case 5: { for(size_t i=1;i<U.size();i++) if(U[i].alive&&U[i].team==1&&!U[i].aware){ U[i].aware=true; U[i].lkx=termX; U[i].lky=termY; } pc.scanT=std::max(pc.scanT,4); Log("Ship-wide alarm sounded. Everything is coming here - and you can see it all.",P::acc); break; }
  }
  termX=-1; ComputeFOV();
}

// ================================================================ cybernetics
int CyberAbOf(int slot){ if(slot<0||slot>3) return CA_NONE; const Inst& it=pc.eq[EQ_CARM+slot]; return it.id>=0? ITEMS[it.id].ab : CA_NONE; }
int CyberPower(int slot){ const Inst& it=pc.eq[EQ_CARM+slot]; return it.id>=0? std::max(1,ITEMS[it.id].power) : 1; }
int CyberRange(int slot){ int ab=CyberAbOf(slot), p=CyberPower(slot);
  switch(ab){ case CA_DASH: return 2+p; case CA_LEAP: return 3+(p>=3); case CA_GRAPPLE: return 4+p; case CA_PUNCH: return 1; case CA_CANNON: return 6; case CA_SMARTLINK: return 30; }
  return CYBER[ab].range; }
static void Trail(int x,int y,Color c){ Burst(x*16+8.f,y*16+8.f,5,c,30,0.5f); }
bool UseCyber(int slot,int tx,int ty){
  int ab=CyberAbOf(slot); if(!ab){ Log(string("No active cyberware in the ")+CSLOT_NAME[slot]+" slot.",P::acc); return false; }
  const CyberDef& c=CYBER[ab]; Unit& p=U[0]; int pw=CyberPower(slot), rng_=CyberRange(slot);
  if(pc.ccd[slot]>0){ Log(string(c.name)+" is recharging ("+std::to_string(pc.ccd[slot])+").",P::acc); return false; }
  if(p.ap<c.ap){ Log("Not enough AP.",P::acc); return false; }
  bool inb=InB(tx,ty); int d=inb?Dist(p.x,p.y,tx,ty):99; int o=inb?UnitAt(tx,ty):-1; bool vis=inb&&At(tx,ty).vis;
  int apc=c.ap;
  switch(ab){
    case CA_DASH: {
      if(!inb||d<1||d>rng_||!vis){ Log("Pick an open tile in a straight line within "+std::to_string(rng_)+".",P::acc); return false; }
      int dx=tx-p.x, dy=ty-p.y; if(!(dx==0||dy==0||abs(dx)==abs(dy))){ Log("Dash only goes in straight lines (8 directions).",P::acc); return false; }
      int sx=(dx>0)-(dx<0), sy=(dy>0)-(dy<0); int cx=p.x, cy=p.y;
      for(int k=0;k<d;k++){ int nx=cx+sx, ny=cy+sy; if(!Walkable(nx,ny,&p,false)||UnitAt(nx,ny)>=0) break; cx=nx; cy=ny; Trail(cx,cy,P::shock); }
      if(cx==p.x&&cy==p.y){ Log("Something blocks the dash.",P::acc); return false; }
      p.x=cx; p.y=cy; p.face= sx<0; Log("Servos scream: you dash "+std::to_string(Dist(cx,cy,cx-sx*0,cy))+" tiles.",P::shock); Alert(p.x,p.y,3); break; }
    case CA_LEAP: {
      if(!inb||d<1||d>rng_||!At(tx,ty).seen||!Walkable(tx,ty,&p,false)||o>=0){ Log("Pick an open tile within "+std::to_string(rng_)+".",P::acc); return false; }
      p.face= tx<p.x; p.x=tx; p.y=ty; SHAKE+=4; Burst(tx*16+8.f,ty*16+12.f,14,{200,200,210,255},70,0.5f);
      int hit=0; for(size_t i=1;i<U.size();i++) if(U[i].alive&&IsHostile((int)i)&&Dist(U[i].x,U[i].y,tx,ty)<=1){ U[i].stun=std::max(U[i].stun,1); DamageUnit((int)i,3+3*pw,DT_KIN,0); hit++; }
      Log(hit? "You crash down among them!" : "You land in a crouch.",P::shock); Alert(tx,ty,6); break; }
    case CA_SPRINT: pc.moveFree+=2+pw; Log("Sprint tendons engage: "+std::to_string(2+pw)+" free steps.",P::good); break;
    case CA_PUNCH: {
      if(!inb||d!=1){ Log("Pick an adjacent target.",P::acc); return false; }
      if(o>0&&U[o].team!=0){ int dmg=(int)(rng.range(8,12)*(1+0.35f*(pw-1))*(1+pc.st[ST_MDMG]/100.f));
        Log("PISTON PUNCH! The "+ENEMIES[U[o].def].name+" flies backwards.",P::acc); SHAKE+=5; U[o].flash=0.3f;
        DamageUnit(o,dmg,DT_KIN,0,false,true); if(U[o].alive) Shove(0,o,2); }
      else if(Demolish(tx,ty)){ Log("Your fist goes straight through it.",P::acc); SHAKE+=4; }
      else { Log("Nothing there to punch.",P::acc); return false; }
      Alert(p.x,p.y,6); break; }
    case CA_GRAPPLE: {
      if(!IsHostile(o)||!vis||d>rng_||!LOS(p.x,p.y,tx,ty)){ Log("Pick a visible enemy within "+std::to_string(rng_)+".",P::acc); return false; }
      if(d<=1){ Log("They're already in your face.",P::acc); return false; }
      auto l=Line(U[o].x,U[o].y,p.x,p.y); int fx=U[o].x, fy=U[o].y;
      for(size_t k=1;k+1<l.size();k++){ int nx=l[k].first, ny=l[k].second; if(!Walkable(nx,ny,&U[o],false)||UnitAt(nx,ny)>=0) break; fx=nx; fy=ny; Trail(nx,ny,P::steel); }
      U[o].x=fx; U[o].y=fy; U[o].stun=std::max(U[o].stun,1); U[o].aware=true; TRACERS.push_back({p.x*16+8.f,p.y*16+8.f,fx*16+8.f,fy*16+8.f,0.25f,P::steel});
      Log("The grapple line snaps taut and reels the "+ENEMIES[U[o].def].name+" in.",P::steel); break; }
    case CA_LASH: {
      int n=0; for(size_t i=1;i<U.size();i++) if(U[i].alive&&IsHostile((int)i)&&Dist(U[i].x,U[i].y,p.x,p.y)<=1){ DamageUnit((int)i,5+3*pw,DT_KIN,0,false,true); if(U[i].alive) U[i].bleed=std::max(U[i].bleed,2); n++; }
      if(!n){ Log("Nobody within reach of the wire.",P::acc); return false; }
      Burst(p.x*16+8.f,p.y*16+8.f,16,{230,240,255,255},110,0.3f); Log("The mono-lash hums through "+std::to_string(n)+(n>1?" targets.":" target."),P::acc); break; }
    case CA_CANNON: {
      if(!inb||d>rng_||!vis||!LOS(p.x,p.y,tx,ty)){ Log("Pick a visible tile within 6.",P::acc); return false; }
      TRACERS.push_back({p.x*16+8.f,p.y*16+8.f,tx*16+8.f,ty*16+8.f,0.2f,P::fire}); Log("KA-THUNK. The arm cannon fires.",P::fire);
      Explode(tx,ty,1,10+5*pw,DT_BLAST,false,0); Alert(p.x,p.y,10); break; }
    case CA_OVERCLOCK: { int g=2+pw/2; p.ap+=g; p.hp=std::max(1,p.hp-3); pc.hp=p.hp; Log("Overclock: +"+std::to_string(g)+" AP. Your chest burns.",P::gold); Burst(p.x*16+8.f,p.y*16+6.f,10,P::blood,50,0.4f); break; }
    case CA_NANOHEAL: { int h=p.maxhp*(20+8*pw)/100; p.hp=std::min(p.maxhp,p.hp+h); pc.hp=p.hp; p.burn=p.poison=p.bleed=0; Log("Nanites flush your system: +"+std::to_string(h)+" HP.",P::good); Burst(p.x*16+8.f,p.y*16+6.f,12,P::good,40,0.6f); break; }
    case CA_PULSE: {
      int n=0; for(size_t i=1;i<U.size();i++) if(U[i].alive&&U[i].team!=2&&U[i].team!=0&&Dist(U[i].x,U[i].y,p.x,p.y)<=2){ DamageUnit((int)i,6+3*pw,DT_SHOCK,0); if(U[i].alive) U[i].stun=std::max(U[i].stun,1); n++; }
      for(int y=p.y-2;y<=p.y+2;y++) for(int x=p.x-2;x<=p.x+2;x++) if(InB(x,y)&&At(x,y).t==T_WATER) At(x,y).elec=std::max<uint8_t>(At(x,y).elec,2);
      BLASTS.push_back({p.x+0.5f,p.y+0.5f,2.6f,0,0.5f,{120,200,255,255}}); Burst(p.x*16+8.f,p.y*16+8.f,24,P::shock,140,0.35f); SHAKE+=3;
      Log("Tesla pulse! "+std::to_string(n)+" caught in the arc.",P::shock); Alert(p.x,p.y,7); break; }
    case CA_THERMAL: pc.scanT=std::max(pc.scanT,2+pw); Log("Thermal sweep: heat signatures everywhere.",P::fire); break;
    case CA_SMARTLINK: {
      const ItemDef* w=Weapon(); if(!w||w->melee){ Log("Smart-Link needs a ranged weapon.",P::acc); return false; }
      if(!IsHostile(o)||!vis||!LOS(p.x,p.y,tx,ty)){ Log("Pick a visible enemy.",P::acc); return false; }
      if(p.ap<w->ap){ Log("Not enough AP to fire.",P::acc); return false; }
      DoAttack(0,tx,ty,30+10*pw,true,1,false); apc=0; break; }
    case CA_CLOAK: pc.buff[B_CLOAK]=1; pc.buffT[B_CLOAK]=1+(pw>=3); Recalc(); Log("Ghost weave: you fade from sight.",P::psi); break;
  }
  { int sf=-1; switch(ab){ case CA_DASH: sf=SFX_DASH; break; case CA_LEAP: sf=SFX_LEAP; break; case CA_SPRINT: sf=SFX_SPRINT; break; case CA_PUNCH: sf=SFX_PUNCH; break;
      case CA_GRAPPLE: sf=SFX_GRAPPLE; break; case CA_LASH: sf=SFX_LASH; break; case CA_CANNON: sf=SFX_CANNON; break; case CA_OVERCLOCK: sf=SFX_OVERCLOCK; break;
      case CA_NANOHEAL: sf=SFX_NANOHEAL; break; case CA_PULSE: sf=SFX_PULSE; break; case CA_THERMAL: sf=SFX_THERMAL; break; case CA_SMARTLINK: sf=SFX_SMARTLINK; break; case CA_CLOAK: sf=SFX_CLOAK; break; }
    if(sf>=0) SFX_Play(sf); }
  p.ap-=apc; if(p.ap<0) p.ap=0;
  const Inst& it=pc.eq[EQ_CARM+slot]; pc.ccd[slot]=std::max(1,ITEMS[it.id].dur);
  ComputeFOV(); return true;
}
