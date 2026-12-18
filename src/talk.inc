// VOIDHAUL - dialogue: crew aboard the Grey Mare, the trader, and survivors found on missions.
// Included by main.cpp (uses its screen state). Each NPC is a small state machine: talkNode picks the
// text and the options; options are lambdas that change the game and jump to another node.

struct TOpt{ string label; std::function<void()> fn; bool ok=true; };
static int talkNpc=-1, talkNode=0, talkUnit=-1; static uint32_t talkSeed=0;
static string talkText; static vector<TOpt> talkOpts; static float talkT=0; static bool talkDirty=true;
static std::map<uint32_t,int> survFlags; // per-survivor: 1 eyes checked, 2 known infected, 4 known clean
static const char* SURV_NAMES[]={"Tamsin Holt","Okoro Vey","Little Brannagh","Pell Ostrava","Juno Karsk","Dagny Moor","Reuben Ash","Ilse Varga","Corin Tal","Mags Okafor"};

static void OpenTalk(int npc,uint32_t seed,int unit){ talkNpc=npc; talkSeed=seed; talkUnit=unit; talkNode=0; talkDirty=true; talkT=0; ov=OV_TALK; }
void OpenSurvivorTalk(int unit){ if(unit<=0||unit>=(int)U.size()) return; OpenTalk(NPC_SURVIVOR,U[unit].seed,unit); }
static void TGo(int n){ talkNode=n; talkDirty=true; }
static void TEnd(){ ov=OV_NONE; talkNpc=-1; }
static void Opt(const string& l,std::function<void()> f,bool ok=true){ talkOpts.push_back({l,f,ok}); }
static int FavKey(){ return pc.sector*1000+pc.missions; }
static bool FavReady(int npc){ return pc.talkSec[npc]!=FavKey(); }
static void FavUse(int npc){ pc.talkSec[npc]=FavKey(); }
static bool Story(int npc){ if(pc.talk[npc]&2) return false; pc.talk[npc]|=2; GainXP(15); return true; }
static Inst RandKind(int kind,int maxTier){ vector<int> c; for(auto& d:ITEMS) if(d.kind==kind&&d.tier<=maxTier) c.push_back(d.id); if(c.empty()) return Inst(); return MakeInst(c[frng.range(0,(int)c.size()-1)]); }
static string Give(Inst it){
  if(it.id<0) return "nothing";
  string n=ITEMS[it.id].name+(it.n>1?" x"+std::to_string(it.n):"");
  if(!PackAdd(it)){ if(gs==GS_MISSION&&!U.empty()) AddLoot(U[0].x,U[0].y,it); else pc.stash.push_back(it); n+=" (no room - it's "+string(gs==GS_MISSION?"on the floor":"in the stash")+")"; }
  return n;
}
static void Back(){ Opt("Something else.",[]{ TGo(0); }); }

static void TalkYsolde(){
  bool first=!(pc.talk[NPC_YSOLDE]&1);
  switch(talkNode){
    case 0: { static const char* G[3]={"Course is plotted, Captain. Feel free to pretend you chose it.","The drive's whining again. I've decided it's singing. Badly.","Stars are where we left them. That's the good news."};
      talkText= first? "You're the new captain. I'm Ysolde. Yes, the ears are real. I fly, you shout directions, and we both pretend the hull isn't cracked. It's worked for every captain so far. Right up until it didn't." : G[pc.missions%3];
      Opt("Where can we go from here?",[]{ TGo(1); });
      Opt("Tell me about the Ward Gates.",[]{ TGo(2); });
      Opt(FavReady(NPC_YSOLDE)?"Can you stretch our fuel? (40 cr)":"Can you stretch our fuel? (wait for the next mission)",[]{ TGo(3); },FavReady(NPC_YSOLDE));
      if(!first) Opt("You still feel them, don't you? The Court.",[]{ TGo(4); });
      Opt("Back to work.",[]{ TEnd(); }); } break;
    case 1: { Node& n=NODES[pc.node]; string s="From here we can reach: ";
      bool tr=false,hv=false,gt=false; for(size_t i=0;i<n.links.size();i++){ Node& m=NODES[n.links[i]]; s+=(i?", ":"")+m.name+" ("+NODE_NAME[m.type]+")"; tr|=m.type==N_TRADER; hv|=m.type==N_HIVE; gt|=m.type==N_GATE; }
      if(n.links.empty()) s="Nothing past this point but the gate itself.";
      s+=". ";
      if(tr) s+="There's a trader on the way. Dunna, if we're lucky. She'll rob you, but politely. ";
      if(hv) s+="One of those is a Bloom Lab. I'd rather we didn't go. You'd rather we did, I expect. ";
      if(gt) s+="And the gate. Make sure we're ready before we knock. ";
      s+="We have fuel for "+std::to_string(pc.fuel)+" jumps.";
      talkText=s; Opt("Understood.",[]{ TGo(0); }); } break;
    case 2: talkText="Each gate is a Court seal, a thousand clauses of Ninefold Script saying who may pass. Nobody may, mostly. The seal is bound to a guardian. Kill the guardian and the contract reads as void, and the gate opens.";
      Opt("And past the third gate?",[]{ TGo(21); }); Back(); break;
    case 21: talkText="The Crown of Spire One. The Court itself. People I used to bow to, probably. ...So let's go and teach them to bow."; Back(); break;
    case 3: if(pc.credits>=40){ pc.credits-=40; pc.fuel++; FavUse(NPC_YSOLDE); talkText="I'll run the drive hot and skim what bleeds off. That's one more jump. Don't stand near the coolant line for a day or two. (+1 fuel)"; }
      else talkText="That's forty credits of coolant, Captain. We don't have forty credits. We have optimism, and optimism doesn't burn.";
      Back(); break;
    case 4: talkText="Every day. The Court's will sits behind my eyes like a held breath. Akma are bred to obey it. I stopped listening, once, and ran. I won't tell you why. Don't ask twice.";
      Opt("Is that why you fly?",[]{ TGo(41); }); Opt("Will you tell me if it gets louder?",[]{ TGo(42); }); break;
    case 41: talkText=string("Engines are loud. It helps.")+(Story(NPC_YSOLDE)?"  (You understand your pilot a little better. +15 XP)":""); Back(); break;
    case 42: talkText="...Yes. And if I don't, and I start calling you 'mortal', shoot me. Promise me that, Captain."; Opt("I promise.",[]{ TGo(0); }); break;
  }
}

static void TalkRivet(){
  bool ok=FavReady(NPC_RIVET); int tier=std::min(4,pc.sector+1);
  switch(talkNode){
    case 0: talkText= !(pc.talk[NPC_RIVET]&1)? "HAIL, CAPTAIN. Rivet is the engineer. Rivet is also the plumber, the electrician and the reason the toilet works. Please do not mention the toilet. The old machines can hear you." : "CAPTAIN. Hull integrity: adequate. Coffee integrity: compromised. The old machines are content. How may Rivet assist?";
      Opt(ok?"Can you improve my gear? (60 cr)":"Can you improve my gear? (wait for the next mission)",[]{ TGo(1); },ok);
      Opt(ok?"Rig me some grenades. (30 cr)":"Rig me some grenades. (wait for the next mission)",[]{ TGo(2); },ok);
      Opt("What were you before the Grey Mare?",[]{ TGo(3); });
      Opt("Carry on.",[]{ TEnd(); }); break;
    case 1: if(pc.credits>=60){ pc.credits-=60; FavUse(NPC_RIVET); talkText="Rivet has machined a small miracle: "+Give(RandKind(frng.chance(50)?IK_IMPLANT:IK_TRINKET,tier))+". The old machines have blessed it. Please do not lick it."; }
      else talkText="Insufficient credits. Rivet does not accept hugs as currency. Rivet has checked twice."; Back(); break;
    case 2: if(pc.credits>=30){ pc.credits-=30; FavUse(NPC_RIVET); string a=Give(RandKind(IK_GRENADE,tier)), b=Give(RandKind(IK_GRENADE,tier)); talkText="Two of them: "+a+" and "+b+". Rivet has labelled which end is the dangerous end. It is both ends."; }
      else talkText="Explosives cost money. Rivet could make them out of the coffee machine, but the coffee machine is family."; Back(); break;
    case 3: talkText="Rivet was born in Castra Lucina, under the Overgrowth. Sealed into this armor at age seven, like Rivet's mother and hers. The armor still works. Nobody remembers how. Rivet came out of the jungle to find someone who does.";
      Opt("Why \"Rivet\"?",[]{ TGo(31); }); Back(); break;
    case 31: talkText=string("The name-plate says RIVETIUS, OPTIO, LEGIO IX. Great-grandfather. The plate has lost some letters. So has the family. Rivet kept what was left.")+(Story(NPC_RIVET)?"  (+15 XP)":""); Back(); break;
  }
}

static void TalkDoc(){
  bool ok=FavReady(NPC_DOC); int miss=pc.maxhp-pc.hp;
  switch(talkNode){
    case 0: talkText= pc.hp<pc.maxhp/2? "You look like a Glasshound chewed on you and spat out the bad parts. Sit down before you fall down." : (!(pc.talk[NPC_DOC]&1)? "Halloran. I'm the surgeon, the pharmacist, the Bloom purge and the morgue, depending on how your day goes. Sit. Don't bleed on the good floor." : "Sit. Don't bleed on the good floor.");
      Opt(ok?"Patch me up.":"Patch me up. (wait for the next mission)",[]{ TGo(1); },ok&&miss>0);
      Opt("Got anything stronger? (25 cr)",[]{ TGo(2); });
      { int cost=10+pc.bloom*2; Opt(pc.bloom>0? "Purge my Bloom. (Bloom "+std::to_string(pc.bloom)+", "+std::to_string(cost)+" cr)" : string("Purge my Bloom. (you're clean)"),[]{ TGo(5); },pc.bloom>0&&pc.credits>=cost); }
      Opt("What does the Bloom do to people?",[]{ TGo(3); });
      Opt("Why are you out here, Doc?",[]{ TGo(4); });
      Opt("Later.",[]{ TEnd(); }); break;
    case 1: { int h=std::min(miss,20+5*pc.sector); pc.hp+=h; FavUse(NPC_DOC); talkText="There. The stitches are ugly but they'll hold. (+"+std::to_string(h)+" HP) That one was free. The next one goes on your tab."; Back(); } break;
    case 2: if(pc.credits>=25){ pc.credits-=25; talkText="Here: "+Give(RandKind(IK_DRUG,std::min(4,pc.sector+1)))+". Don't mix it with anything. Especially not with me."; }
      else talkText="Twenty-five credits. I'm not running a charity. I'm running a very small, very tired hospital."; Back(); break;
    case 3: talkText="Magic soaks in like rain into concrete. A little and you see colours that aren't there. More and you grow crystal where skin should be. Too much and you're one of the Bloomed: all appetite, no person. Burn them. Fire still works on them. Fire works on most things."; Back(); break;
    case 4: talkText="I ran a clinic behind a noodle stall on Undertier Nine. Stitches, bullets, Bloom purges, no names. Then I purged a Triad Dragonhead's favourite nephew and the nephew didn't survive the purge. Out here nobody asks me for permits.";
      Opt("That's grim.",[]{ TGo(41); }); break;
    case 5: { int cost=10+pc.bloom*2; if(pc.credits>=cost&&pc.bloom>0){ pc.credits-=cost; pc.bloom=0; Recalc(); talkText="Lie still. This is going to feel like swallowing a cold coin the size of your head. ...There. Clean as a Spire window. (Bloom 0, -"+std::to_string(cost)+" cr)"; } else talkText="Come back when you've got something to purge, and the coin to pay for it."; Back(); } break;
    case 41: talkText=string("That's medicine, Captain.")+(Story(NPC_DOC)?"  (+15 XP)":""); Back(); break;
  }
}

static void TalkSqueak(){
  bool ok=FavReady(NPC_SQUEAK);
  static const char* R[]={
    "Triads keep their lantern-oil barrels close to them. Squeak would shoot the barrels. From far away. Very far.",
    "Break a window and the outside eats whoever's standing next to it. Not you! Hold onto something.",
    "Bloomed hate fire. Everything hates fire, but Bloomed hate it extra.",
    "Water and shock guns are friends. Wet Triads are crispy Triads.",
    "Crack the totems! Totems don't care who they shoot. Only who holds the seal.",
    "Gas plus a spark goes boom. Squeak learned this the hard way. Squeak's whiskers grew back.",
    "Close the door behind you. Most things forget about you if they can't see you.",
    "Kick a table over and duck behind it. Tables are honest cover.",
    "Some survivors in the ruins are people. Some are... glittering. Look them in the eyes first.",
    "Dunna pays better than the Fabricator. And Dunna loves a haggle.",
    "Paleborn fit in vents. Other people don't. Squeak says this with love.",
    "Smoke blocks eyes. Throw smoke, walk past the turrets, feel clever."};
  switch(talkNode){
    case 0: talkText= !(pc.talk[NPC_SQUEAK]&1)? "Eep! Not a stowaway! Squeak is... ballast. Useful ballast! Squeak fits anywhere. Squeak knows things." : "Captain-boss! Squeak has rumours, Squeak has trinkets, and Squeak has stolen nothing. Promise.";
      Opt("Heard any rumours?",[]{ TGo(1); });
      Opt(ok?"Find me something useful. (25 cr)":"Find me something useful. (wait for the next mission)",[]{ TGo(2); },ok);
      Opt("Where did you come from?",[]{ TGo(3); });
      Opt("Get out of my bunk.",[]{ TGo(4); }); break;
    case 1: talkText=R[frng.range(0,11)]; Opt("Another one.",[]{ TGo(1); }); Back(); break;
    case 2: if(pc.credits>=25){ pc.credits-=25; FavUse(NPC_SQUEAK); talkText="Squeak found this: "+Give(RandomLoot(std::min(4,pc.sector+1),0))+". Squeak did not take it from anyone who will notice."; }
      else talkText="Twenty-five credits, Captain-boss! Squeak has expenses. Cheese is not free in space."; Back(); break;
    case 3: talkText="The pens in the Pale. The Elves made Squeak's kind to sniff out Bloom. Then they wanted to see how much Bloom Squeak could eat. Squeak grew a crystal. Then Squeak chewed through the fence and found your ship. Warm ship. Good ship.";
      Opt("You can stay.",[]{ TGo(31); }); Back(); break;
    case 31: talkText=string("!!! Squeak will be the best ballast you've ever had!")+(Story(NPC_SQUEAK)?"  (+15 XP)":""); Back(); break;
    case 4: talkText="Squeak was warming it for you!"; Opt("Out.",[]{ TEnd(); }); break;
  }
}

static void TalkBrannoc(){
  bool ok=FavReady(NPC_BRANNOC); int xp=20+10*pc.sector;
  switch(talkNode){
    case 0: talkText= !(pc.talk[NPC_BRANNOC]&1)? "Brannoc, late of the Talons. I keep the guns clean and the crew alive, in that order. You give the orders. I'll tell you which ones are stupid." : "Captain. The armory is in order. Mostly. Someone has been chewing the cable ties.";
      Opt(ok?"Teach me something.":"Teach me something. (wait for the next mission)",[]{ TGo(1); },ok);
      Opt("I need ammo. (15 cr for 20)",[]{ TGo(2); });
      Opt("Tell me about the Talons.",[]{ TGo(3); });
      Opt("Dismissed.",[]{ TEnd(); }); break;
    case 1: GainXP(xp); FavUse(NPC_BRANNOC); talkText="Again. Shield up. Again. ...Good. You fight like someone who wants to live. That's the only style that matters. (+"+std::to_string(xp)+" XP)"; Back(); break;
    case 2: if(pc.credits>=15){ pc.credits-=15; pc.ammo+=20; talkText="Twenty rounds. Count them back to me when you're done. Empty casings are fine. (+20 ammo)"; }
      else talkText="No credits, no rounds. I like you, Captain. I don't like you that much."; Back(); break;
    case 3: talkText="Twenty years with the Talons on the Ark Aquila. Ninety-one sorties against the Court. You don't win ninety-one sorties, Captain. You just don't lose them. Then the Doves won a vote, and I bought a shuttle with my teeth.";
      Opt("With your teeth?",[]{ TGo(31); }); Back(); break;
    case 31: talkText=string("Gold teeth. The Senate pays its heroes in gold teeth, when it pays at all. I kept two.")+(Story(NPC_BRANNOC)?"  (+15 XP)":""); Back(); break;
  }
}

static void TalkDunna(){
  bool ok=FavReady(NPC_DUNNA);
  switch(talkNode){
    case 0: talkText= !(pc.talk[NPC_DUNNA]&1)? "Welcome, welcome, star-child. Wipe your boots, the Bloom gets into everything. Mother Dunna has what you need, and a few things you don't know you need yet." : "Back again, dearie? Good. My beard was twitching, and it's never wrong about customers. My prices are fair. Mostly.";
      Opt("Show me your wares.",[]{ talkNpc=-1; traderMode=true; ov=OV_SHOP; });
      Opt(ok?"Let's haggle.":"Let's haggle. (she's still smirking from last time)",[]{ TGo(1); },ok);
      Opt("Any news from Hadal?",[]{ TGo(2); });
      Opt("Goodbye.",[]{ TEnd(); }); break;
    case 1: { FavUse(NPC_DUNNA); int ch=45+(RACES[pc.race].name=="Gwantso"?35:0);
      if(frng.chance(ch)){ static const int K[3]={IK_MED,IK_DRUG,IK_GRENADE}; talkText="Hah! Either you have Gwantso blood or Gwantso nerve. Take this, on the house: "+Give(RandKind(K[frng.range(0,2)],std::min(4,pc.sector+1)))+"."; }
      else talkText="Mother Dunna has haggled with Triad Dragonheads and Court auditors, little one. Sit down. Have some tea. Pay full price.";
      Back(); } break;
    case 2: talkText="Hadal is cold and quiet, the way we like it. The Court sends envoys, we serve them cold tea, they leave. But the Spires buy more ink-draughts every month. Something up there is blooming. So I sell guns to people who walk towards it. People like you, dearie."; Back(); break;
  }
}

static void TurnHusk(int ui){
  if(ui<=0||ui>=(int)U.size()||!U[ui].alive) return; Unit& u=U[ui];
  u.def=E_HUSK; u.team=1; u.aware=true; u.look=-1; u.maxhp=u.hp=ENEMIES[E_HUSK].hp+6; u.maxap=ENEMIES[E_HUSK].ap; u.flash=0.4f;
  Burst(u.x*16+8.f,u.y*16+8.f,16,P::toxic); Log("The survivor starts to bloom...",P::blood); Pop(u.x,u.y,"!!",P::blood); SHAKE=std::max(SHAKE,3.f);
}
static void TalkSurvivor(){
  uint32_t s=talkSeed; bool infected=(s%3)==0; string name=SURV_NAMES[s%10]; int& fl=survFlags[s];
  bool live=talkUnit>0&&talkUnit<(int)U.size()&&U[talkUnit].alive&&U[talkUnit].def==E_SURVIVOR&&U[talkUnit].team==0;
  bool hasMed=false; for(auto& it:pc.pack) if(ITEMS[it.id].kind==IK_MED) hasMed=true;
  switch(talkNode){
    case 0: talkText= !(fl&8)? "Don't shoot! Please, I'm not one of them. I've been hiding in here for... I don't know. Days?" : "You came back. Are we leaving? Tell me we're leaving."; fl|=8;
      Opt("Who are you?",[]{ TGo(1); });
      if(!(fl&1)) Opt("Look them in the eye.",[]{ TGo(2); });
      Opt(hasMed?"Take this medkit.":"Take this medkit. (you have no medkit)",[]{ TGo(3); },hasMed&&live);
      Opt("Stick with me. We fight our way out.",[]{ TGo(4); },live);
      Opt("Hand over your gear.",[]{ TGo(5); },live);
      Opt("Stay hidden. I'll come back for you.",[]{ TEnd(); }); break;
    case 1: talkText=name+". I ran cargo through this place. The others started glowing in their sleep. Then they stopped sleeping."+(infected?" It was beautiful, actually. You'd understand if you saw it.":" I locked myself in. I could hear them through the wall all night, chiming like glass."); Back(); break;
    case 2: { fl|=1; bool sees= pc.race==3||pc.cls==4||frng.chance(55);
      if(sees&&infected){ fl|=2; talkText="Their pupils glitter. Fine crystal is creeping across the whites of their eyes, pulsing to something you can't feel. Whatever "+name+" was, the Bloom is already inside."; Opt("End it, quickly.",[]{ if(talkUnit>0&&talkUnit<(int)U.size()&&U[talkUnit].alive){ KillUnit(talkUnit,0); GainXP(15); Log("You end it before the Bloom does.",P::dim); } TEnd(); }); Opt("Back away slowly.",[]{ TEnd(); }); }
      else if(sees){ fl|=4; talkText="Scared, exhausted and human. Whatever is out there, it isn't in here."; Back(); }
      else { talkText="You can't tell. Their eyes are bloodshot and darting around. That could mean anything."; Back(); } } break;
    case 3: { for(size_t i=0;i<pc.pack.size();i++) if(ITEMS[pc.pack[i].id].kind==IK_MED){ if(--pc.pack[i].n<=0) pc.pack.erase(pc.pack.begin()+i); break; }
      if(infected){ talkText="They take the medkit, and smile, and the smile keeps going. \"The Bloom says thank you.\""; TurnHusk(talkUnit); Opt("...",[]{ TEnd(); }); }
      else { GainXP(15); talkText="Thank you. Thank you. Here, I took this off the block warden before... before. You'll use it better than me: "+Give(RandomLoot(std::min(4,pc.sector+1),MS.faction))+". (+15 XP)"; fl|=4; Back(); } } break;
    case 4: if(infected){ talkText="\"Yes. Together. All of us, together...\""; TurnHusk(talkUnit); Opt("...",[]{ TEnd(); }); }
      else { Unit& u=U[talkUnit]; u.team=2; u.aware=true; talkText="All right. All right! I can shoot. I think I can shoot. Get me to the extraction point and I'll make it worth your while."; Log(name+" joins you.",P::shock); Opt("Stay close.",[]{ TEnd(); }); } break;
    case 5: if(infected){ talkText="They stop shaking. They stand up straight, very slowly, and start to glow."; TurnHusk(talkUnit); Opt("...",[]{ TEnd(); }); }
      else { Unit& u=U[talkUnit]; AddLoot(u.x,u.y,RandomLoot(std::min(4,pc.sector+1),MS.faction)); u.alive=false; talkText="\"Take it. Just... take it.\" They drop a bag and bolt into the dark. You feel slightly worse about yourself."; Log(name+" drops their gear and runs.",P::dim); Opt("Leave.",[]{ TEnd(); }); } break;
  }
}

static void OvTalk(){
  if(talkNpc<0){ if(ov==OV_TALK) ov=OV_NONE; return; }
  if(talkDirty){ talkOpts.clear(); talkText.clear(); int npc=talkNpc;
    switch(npc){ case NPC_YSOLDE: TalkYsolde(); break; case NPC_RIVET: TalkRivet(); break; case NPC_DOC: TalkDoc(); break; case NPC_SQUEAK: TalkSqueak(); break;
      case NPC_BRANNOC: TalkBrannoc(); break; case NPC_DUNNA: TalkDunna(); break; case NPC_SURVIVOR: TalkSurvivor(); break; }
    if(npc<NPC_COUNT) pc.talk[npc]|=1;
    talkDirty=false; talkT=0;
    if(talkNpc<0||ov!=OV_TALK) return; }
  talkT+=GetFrameTime();
  DrawRectangle(0,0,VW,VH,ColorAlpha(BLACK,0.6f));
  Color nc=NPC_COL[talkNpc];
  Rectangle pr{20,118,600,230}; PanelR(pr); DrawRectangle((int)pr.x,(int)pr.y,(int)pr.width,2,ColorAlpha(nc,0.6f));
  float px=30,py=128;
  DrawRectangle((int)px-4,(int)py-4,152,152,{6,7,9,255}); DrawRectangleLinesEx({px-4,py-4,152,152},1,ColorAlpha(nc,0.7f));
  size_t shown=std::min(talkText.size(),(size_t)(talkT*75)); bool typing=shown<talkText.size();
  DrawPortrait(talkNpc,talkSeed,px,py,3,typing,T);
  for(int c=0;c<4;c++){ float cx= c%2? px+147:px-5, cy= c/2? py+147:py-5; DrawRectangle((int)cx-(c%2?3:0),(int)cy,4,1,nc); DrawRectangle((int)cx,(int)cy-(c/2?3:0),1,4,nc); }
  if(fmodf(T,1.2f)<0.8f){ DrawCircle((int)px+134,(int)py+7,2,P::blood); } Tx("LIVE",px+106,py+3,ColorAlpha(WHITE,0.6f));
  Tx(NPC_NAME[talkNpc],px-2,py+152,nc); Tx(talkNpc==NPC_SURVIVOR?SURV_NAMES[talkSeed%10]:NPC_ROLE[talkNpc],px-2,py+164,P::dim);
  TxWrap(talkText.substr(0,shown)+(typing&&fmodf(T,0.4f)<0.2f?"_":""),192,130,416,P::ink,12);
  bool skip=IsKeyPressed(KEY_SPACE)||IsKeyPressed(KEY_ENTER);
  if(typing){ if(LCLK||skip){ talkT=999; EatClick(); } return; }
  int n=(int)talkOpts.size(), choose=-1; float ys=pr.y+pr.height-10-n*17;
  DrawLine(192,(int)ys-6,608,(int)ys-6,P::line);
  for(int i=0;i<n;i++){ Rectangle r{192,ys+i*17,416,16}; bool en=talkOpts[i].ok; bool h=en&&Hover(r);
    if(h) DrawRectangleRec(r,ColorAlpha(nc,0.12f)); if(h) DrawRectangle((int)r.x,(int)r.y,2,16,nc);
    Tx(std::to_string(i+1)+".",r.x+6,r.y+3,en?nc:P::faint); Tx(talkOpts[i].label,r.x+22,r.y+3,en?(h?WHITE:P::ink):P::faint);
    if(h&&LCLK){ EatClick(); choose=i; }
    if(en&&IsKeyPressed(KEY_ONE+i)) choose=i; }
  if(IsKeyPressed(KEY_ESCAPE)){ TEnd(); return; }
  if(choose>=0){ auto fn=talkOpts[choose].fn; fn(); if(gs==GS_SHIP) SaveGame(); }
}
