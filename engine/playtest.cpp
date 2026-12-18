// VOIDHAUL engine - play-test: runs a level with the game's own rules (combat.cpp/world.cpp) and 3D renderer.
// Also provides the handful of functions the rule code normally gets from the game's main.cpp.
#include "editor.h"
#include "gamedata.h"
#include "modhooks.h"

int gs=GS_MENU;
static int ptOver=0; static string ptCause; static Level ptLevel; static int ptRace=0, ptCls=0, ptSub=0;
static vector<Action> ctx; static Vector2 ctxPos; static bool ctxOn=false;
static int tgtKind=-1, tgtArg=0, tgtRange=0; // -1 none, 1 skill slot, 2 cyber slot, 0 grenade pack index

// ---- what main.cpp provides to the rules
void GameOver(const string& cause){ if(gs!=GS_MISSION) return; ptCause=cause; ptOver=1; gs=GS_GAMEOVER; }
void MissionComplete(bool ok){ ptOver= ok?2:3; gs=GS_RESULT; }
void OpenTerminal(int x,int y){ termX=x; termY=y; TermAction(0); Log("Terminal: door locks released (play-test picks the first command).",P::shock); termX=-1; }
void OpenLoot(int x,int y){ auto it=LOOT.find(Idx(x,y)); if(it==LOOT.end()) return; int n=0;
  for(auto& i:it->second) if(i.id>=0&&PackAdd(i)){ n++; Log("Took "+ITEMS[i.id].name+".",TierColor(ITEMS[i.id].tier)); }
  it->second.erase(std::remove_if(it->second.begin(),it->second.end(),[](const Inst& i){ return i.id<0; }),it->second.end());
  if(n) it->second.clear(); if(n==0) Log("Nothing you can carry.",P::faint); }
void OpenSurvivorTalk(int unit){ if(unit>0&&unit<(int)U.size()){ U[unit].team=2; U[unit].aware=true; Log("The survivor joins you. Get them to extraction.",P::good); } }

void PlayStart(const Level& lv){
  string err=LV_Validate(lv); if(!err.empty()){ ui::Status("Cannot play: "+err,P::gold); TAB=TAB_LEVEL; return; }
  LEVEL_RESYNC=true; ptLevel=lv; LV_MakeCharacter(ptRace,ptCls,ptSub);
  pc.usedPhase=pc.usedSecond=false; pc.firstTurn=true; for(int k=0;k<SKILL_SLOTS;k++) pc.cd[k]=0; for(int k=0;k<4;k++) pc.ccd[k]=0;
  if(!LV_Apply(lv,&err)){ ui::Status("Cannot play: "+err,P::gold); TAB=TAB_LEVEL; return; }
  MOD_SetDecor(lv.decor);
  gs=GS_MISSION; phase=0; busy=0; PATH.clear(); hasPending=false; ptOver=0; ctxOn=false; tgtKind=-1;
  Recalc(); MS.turn=0; StartPlayerTurn();
  R3D_SetCamera({U[0].dx+0.5f,0.3f,U[0].dy+0.5f},0.6f,0.92f,9.f);
  Log("Play-test: "+lv.name+"  ("+OBJ_NAME[lv.objective]+")",P::acc);
  Log("LMB move/attack, RMB actions, Space end turn, R reload, Q/E/T/Y/U skills, Z/C rotate, Esc back to the editor.",P::steel);
  TAB=TAB_PLAY;
}

static void UpdateFX(float dt){
  for(auto& q:PARTS){ q.life+=dt; q.x+=q.vx*dt; q.y+=q.vy*dt; q.vx*=0.94f; q.vy*=0.94f; }
  PARTS.erase(std::remove_if(PARTS.begin(),PARTS.end(),[](const Particle& q){return q.life>=q.max;}),PARTS.end());
  for(auto& b:BLASTS) b.t+=dt; BLASTS.erase(std::remove_if(BLASTS.begin(),BLASTS.end(),[](const Blast& b){return b.t>=b.max;}),BLASTS.end());
  for(auto& q:POPS) q.life-=dt; POPS.erase(std::remove_if(POPS.begin(),POPS.end(),[](const Popup& q){return q.life<=0;}),POPS.end());
  for(auto& t:TRACERS) t.life-=dt; TRACERS.erase(std::remove_if(TRACERS.begin(),TRACERS.end(),[](const Tracer& t){return t.life<=0;}),TRACERS.end());
  SHAKE=std::max(0.f,SHAKE-dt*30);
}

static Rectangle PV;
static bool Hovered(int& hx,int& hy){ if(!CheckCollisionPointRec(MV,PV)) return false; Vector2 gm{(MV.x-PV.x)*VIEW_W/PV.width,(MV.y-PV.y)*VIEW_H/PV.height}; return R3D_Pick(gm,hx,hy)&&InB(hx,hy); }
static void Input(int hx,int hy){
  if(ptOver||ctxOn) return;
  if(IsKeyPressed(KEY_ESCAPE)&&tgtKind>=0){ tgtKind=-1; return; }
  if(phase!=0||busy>0||!PATH.empty()) return;
  Unit& p=U[0];
  if(IsKeyPressed(KEY_SPACE)||IsKeyPressed(KEY_ENTER)){ EndPlayerTurn(); return; }
  if(IsKeyPressed(KEY_R)){ Reload(); return; }
  if(IsKeyPressed(KEY_X)){ pc.aw^=1; Recalc(); ComputeFOV(); return; }
  static const int SKEY[SKILL_SLOTS]={KEY_Q,KEY_E,KEY_T,KEY_Y,KEY_U};
  for(int s=0;s<SkillSlots();s++) if(IsKeyPressed(SKEY[s])){ int sk=SkillOf(s); if(SKILLS[sk].tg==TG_SELF) UseSkill(s,p.x,p.y); else { tgtKind=1; tgtArg=s; tgtRange=SkillRange(sk)?SkillRange(sk):12; } return; }
  if(IsKeyPressed(KEY_G)){ for(size_t i=0;i<pc.pack.size();i++) if(ITEMS[pc.pack[i].id].kind==IK_GRENADE){ tgtKind=0; tgtArg=(int)i; tgtRange=ItemRange(ITEMS[pc.pack[i].id]); break; } return; }
  if(IsKeyPressed(KEY_H)){ for(size_t i=0;i<pc.pack.size();i++) if(ITEMS[pc.pack[i].id].kind==IK_MED){ UseItemAt((int)i,p.x,p.y); break; } return; }
  int mdx=(IsKeyPressed(KEY_D)||IsKeyPressed(KEY_RIGHT))-(IsKeyPressed(KEY_A)||IsKeyPressed(KEY_LEFT)), mdy=(IsKeyPressed(KEY_S)||IsKeyPressed(KEY_DOWN))-(IsKeyPressed(KEY_W)||IsKeyPressed(KEY_UP));
  if(mdx||mdy){ R3D_RotateMove(mdx,mdy); int nx=p.x+mdx, ny=p.y+mdy; int o=UnitAt(nx,ny);
    if(o>0&&U[o].team==1){ for(auto& a:GetActions(nx,ny)) if(a.kind==AK_ATTACK){ DoAction(a); break; } }
    else if(!PlayerMove(nx,ny)){ for(auto& a:GetActions(nx,ny)) if(a.kind!=AK_MOVE&&a.ok&&a.kind!=AK_SMASHWIN&&a.kind!=AK_CYCLE){ DoAction(a); break; } }
    return; }
  if(hx<0) return;
  if(tgtKind>=0){
    if(RCLK){ tgtKind=-1; EatClick(); return; }
    if(LCLK){ EatClick(); if(tgtKind==1){ if(UseSkill(tgtArg,hx,hy)) tgtKind=-1; } else if(tgtKind==2){ if(UseCyber(tgtArg,hx,hy)) tgtKind=-1; } else { size_t b=pc.pack.size(); UseItemAt(tgtArg,hx,hy); if(pc.pack.size()!=b||busy>0) tgtKind=-1; } }
    return; }
  if(RCLK){ EatClick(); ctx=GetActions(hx,hy); if(!ctx.empty()){ ctxOn=true; ctxPos=MV; } return; }
  if(LCLK){ EatClick(); auto A=GetActions(hx,hy); if(A.empty()) return; int o=UnitAt(hx,hy);
    for(auto& a:A) if(a.kind==AK_ATTACK&&o>0){ DoAction(a); return; }
    for(auto& a:A) if(a.kind==AK_MOVE){ DoAction(a); return; }
    for(auto& a:A) if(a.kind!=AK_SMASHWIN&&a.kind!=AK_CYCLE&&a.kind!=AK_SHOVE&&a.kind!=AK_ATTACK){ DoAction(a); return; } }
}

static void Sidebar(Rectangle a){
  PanelR(a); float x=a.x+6, y=a.y+5, w=a.width-12; Unit& p=U[0];
  Tx("PLAY-TEST",x,y,P::acc); Tx(MS.name,x+66,y,P::dim); y+=13;
  Tx(RACES[pc.race].name+" "+CLASSES[pc.cls].name,x,y,CLASSES[pc.cls].col); y+=12;
  Tx("HP",x,y,P::dim); Bar(x+16,y,w-60,9,(float)p.hp,(float)p.maxhp,P::blood); Tx(std::to_string(p.hp)+"/"+std::to_string(p.maxhp),x+w-40,y,P::ink); y+=13;
  Tx("AP",x,y,P::dim); for(int i=0;i<std::max(p.ap,pc.st[ST_AP]);i++) DrawRectangle((int)x+16+i*10,(int)y,8,8,i<p.ap?P::gold:P::faint); y+=13;
  const ItemDef* wd=Weapon(); Tx(wd?wd->name:"Fists",x,y,wd?TierColor(wd->tier):P::faint); y+=11;
  if(wd&&wd->mag) { Tx("mag "+std::to_string(WeaponInst().mag)+"/"+std::to_string(wd->mag)+"   ammo "+std::to_string(pc.ammo),x,y,P::dim); y+=11; }
  y+=2; static const char* KEYS="QETYU";
  for(int s=0;s<SkillSlots();s++){ int sk=SkillOf(s); string l=string(1,KEYS[s])+" "+SKILLS[sk].name+(pc.cd[s]?" ("+std::to_string(pc.cd[s])+")":"");
    if(Btn({x,y,w,12},l,pc.cd[s]==0&&phase==0&&!ptOver)){ if(SKILLS[sk].tg==TG_SELF) UseSkill(s,p.x,p.y); else { tgtKind=1; tgtArg=s; tgtRange=SkillRange(sk)?SkillRange(sk):12; } } y+=13; }
  y+=3;
  string goal= MS.type==0? (MS.gotCore?"Core secured - extract!":"Find the data core") : MS.type==1? "Purge all hostiles" : (MS.bossDead?"Boss down - extract!":"Kill the boss");
  if(ObjectiveDone()&&MS.type==1) goal="Area clear - extract!";
  Tx("Turn "+std::to_string(MS.turn)+"   "+goal,x,y,P::gold); y+=13;
  if(Btn({x,y,w/2-2,14},"End turn [Spc]",phase==0&&!ptOver)) EndPlayerTurn();
  if(Btn({x+w/2+2,y,w/2-2,14},"Restart")) PlayStart(ptLevel); y+=17;
  vector<const char*> rn, cn; for(auto& r:RACES) rn.push_back(r.name.c_str()); for(auto& c:CLASSES) cn.push_back(c.name.c_str());
  if(ui::Cycle({x,y,w,12},"Race",ptRace,(int)rn.size(),rn.data())) PlayStart(ptLevel); y+=14;
  if(ui::Cycle({x,y,w,12},"Class",ptCls,(int)cn.size(),cn.data())) PlayStart(ptLevel); y+=16;
  ui::Sep(x,y,w); y+=4;
  // log (newest at the bottom)
  { float bottom=a.y+a.height-22; int start=(int)LOGS.size(); float need=0; // newest entries that fit, word-wrapped
    while(start>0){ int words=TW(LOGS[start-1].first); float h=10.f*(1+words/(int)std::max(1.f,w-8)); if(y+need+h>bottom) break; need+=h; start--; }
    for(int i=start;i<(int)LOGS.size();i++) y+=TxWrap(LOGS[i].first,x,y,(int)w,LOGS[i].second,10); }
  if(Btn({x,a.y+a.height-18,w,14},"Back to editor [Esc]")) TAB=TAB_LEVEL;
}

bool PlayTab(Rectangle area){
  if(U.empty()) return false;
  float dt=std::min(GetFrameTime(),0.05f);
  Rectangle side{area.x+area.width-170,area.y,170,area.height};
  Rectangle mid{area.x,area.y,side.x-area.x-1,area.height};
  float asp=(float)VIEW_W/VIEW_H; float w=mid.width, h=w/asp; if(h>mid.height){ h=mid.height; w=h*asp; } PV={mid.x+(mid.width-w)/2,mid.y+(mid.height-h)/2,w,h};
  if(IsKeyPressed(KEY_ESCAPE)&&tgtKind<0&&!ctxOn){ gs=GS_MENU; return false; }
  UpdateFX(dt); UpdateTurns(dt);
  int hx=-1,hy=-1; if(!Hovered(hx,hy)){ hx=hy=-1; }
  if(CheckCollisionPointRec(MV,PV)) R3D_Input(WHEEL);
  vector<std::pair<int,int>> path; vector<bool> ok;
  if(hx>=0&&tgtKind<0&&phase==0&&!ptOver&&UnitAt(hx,hy)<=0){ int cost=0; path=FindPath(hx,hy,&cost); int ap=U[0].ap; int acc=0; for(size_t i=0;i<path.size();i++){ acc++; ok.push_back(acc<=ap+pc.moveFree); } }
  R3D_Render(3,hx,hy,path,ok,tgtKind>=0,tgtRange,true);
  Camera2D c2{}; c2.zoom=(float)ui::S; BeginMode2D(c2);
  DrawRectangleRec(mid,{2,2,4,255}); R3D_DrawToScreen(PV);
  // floating combat text
  for(auto& q:POPS){ bool on; Vector2 s=R3D_Project({q.x/16,1.2f+(1.1f-q.life)*0.6f,q.y/16+0.5f},&on); if(!on) continue; s.x=PV.x+s.x*PV.width/VIEW_W; s.y=PV.y+s.y*PV.height/VIEW_H; TxC(q.s,s.x,s.y,q.c); }
  // enemy HP bars
  for(size_t i=1;i<U.size();i++){ Unit& u=U[i]; if(!u.alive||!At(u.x,u.y).vis) continue; bool on; Vector2 s=R3D_Project({u.dx+0.5f,R3D_UnitTop((int)i)+0.15f,u.dy+0.5f},&on); if(!on) continue;
    s.x=PV.x+s.x*PV.width/VIEW_W; s.y=PV.y+s.y*PV.height/VIEW_H; Bar(s.x-10,s.y,20,3,(float)u.hp,(float)u.maxhp,u.team==1?P::blood:P::shock); }
  if(hx>=0){ int o=UnitAt(hx,hy); if(o>0&&U[o].alive){ const EnemyDef& e=ENEMIES[U[o].def]; string s=e.name+"  "+std::to_string(U[o].hp)+"/"+std::to_string(U[o].maxhp);
      if(U[o].team==1){ int hc=HitChance(U[0],hx,hy,UnitWeapon(U[0])); s+="   hit "+std::to_string(hc)+"%"; } Tx(s,PV.x+4,PV.y+4,WHITE); } }
  Sidebar(side);
  if(ctxOn){ float cw=150, ch=(float)ctx.size()*13+4; Rectangle r{std::min(ctxPos.x,PV.x+PV.width-cw),std::min(ctxPos.y,PV.y+PV.height-ch),cw,ch}; PanelR(r,P::panel,P::acc);
    for(size_t i=0;i<ctx.size();i++){ string l=ctx[i].label+(ctx[i].ap?"  "+std::to_string(ctx[i].ap)+"AP":""); if(Btn({r.x+2,r.y+2+i*13.f,cw-4,12},l,ctx[i].ok)){ Action a=ctx[i]; ctxOn=false; DoAction(a); break; } }
    if(ctxOn&&(LCLK||RCLK||IsKeyPressed(KEY_ESCAPE))){ ctxOn=false; EatClick(); } }
  if(ptOver){ Rectangle r{PV.x+PV.width/2-120,PV.y+PV.height/2-34,240,68}; PanelR(r,P::panel,ptOver==2?P::good:P::blood);
    TxC(ptOver==1?"KILLED":ptOver==2?"EXTRACTED - MISSION COMPLETE":"MISSION ABORTED",r.x+120,r.y+8,ptOver==2?P::good:P::blood,10);
    if(ptOver==1) TxC(ptCause,r.x+120,r.y+22,P::dim);
    if(Btn({r.x+10,r.y+44,105,16},"Restart")) PlayStart(ptLevel);
    if(Btn({r.x+125,r.y+44,105,16},"Back to editor")) TAB=TAB_LEVEL; }
  Input(hx,hy);
  EndMode2D();
  return TAB==TAB_PLAY;
}
