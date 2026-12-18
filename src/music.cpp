// VOIDHAUL - adaptive soundtrack. Everything is synthesised live: a small polyphonic synth (polyBLEP saw/square,
// sine/FM keys, drums from noise and pitch sweeps, state-variable filters), a 16th-note sequencer that composes
// each piece from a seeded description (progression, groove masks, part styles), a ping-pong delay, a small
// Schroeder reverb, sidechain ducking and a soft-clip master. Two engines crossfade when the context changes
// (ship -> star map -> quiet tiers -> firefight -> boss ...). Runs in raylib's audio callback thread; the game
// thread only writes the atomics below.
#include "core.h"
#include <atomic>
#include <cstring>

namespace {
constexpr int SR=44100;
constexpr float TAU=6.28318530718f;
inline float MidiHz(float m){ return 440.f*powf(2.f,(m-69.f)/12.f); }
inline float Clamp(float v,float a,float b){ return v<a?a:(v>b?b:v); }

struct Rand{ uint32_t s=1; uint32_t n(){ s^=s<<13; s^=s>>17; s^=s<<5; return s; } float f(){ return (n()&0xffffff)/16777216.f; } int r(int a,int b){ return a+(int)(n()%(uint32_t)(b-a+1)); } bool c(float p){ return f()<p; } };

inline float Blep(float t,float dt){ if(t<dt){ t/=dt; return t+t-t*t-1.f; } if(t>1.f-dt){ t=(t-1.f)/dt; return t*t+t+t+1.f; } return 0.f; }

// ---------------------------------------------------------------- instruments
enum Ins{ I_BASS,I_SUB,I_PAD,I_DPAD,I_SPAD,I_ARP,I_SAWARP,I_EP,I_LEAD,I_HOOK,I_SCREAM,I_BELL,I_OMEN,I_KICK,I_SNARE,I_CLAP,I_CHH,I_OHH,I_RIM,I_TOM,I_CLANG,I_COUNT };
struct InsDef{ int osc; float a,d,s,r; float cut,cutEnv,cutDec,res; float gain,detune,drive,dly,rev; bool duck; };
// osc: 0 saw 1 square 2 sine 3 tri 4 supersaw 5 fm-keys 6 drum 7 fm-bell
const InsDef INS[I_COUNT]={
  /*BASS  */{0, .004f,.20f,.55f,.08f,  320,1500, 9,.35f, .42f,.004f,1.6f,.00f,.02f,true},
  /*SUB   */{2, .010f,.30f,.80f,.12f, 9000,   0, 1,.10f, .50f,0,1.0f,.00f,.00f,true},
  /*PAD   */{4, .90f,1.2f,.75f,1.6f,  1100, 600, 1,.15f, .10f,.012f,1.0f,.18f,.40f,true},
  /*DPAD  */{4, 1.6f,2.0f,.80f,2.2f,   520, 260,.4f,.30f, .12f,.008f,1.2f,.10f,.45f,true},
  /*SPAD  */{4, .02f,.40f,.70f,.40f,  1600, 900, 3,.20f, .09f,.010f,1.0f,.10f,.25f,true},
  /*ARP   */{1, .002f,.14f,.0f,.10f,   900,3200,16,.45f, .13f,0,1.0f,.45f,.25f,true},
  /*SAWARP*/{0, .002f,.11f,.0f,.08f,   700,4200,20,.55f, .12f,0,1.3f,.30f,.15f,true},
  /*EP    */{5, .004f,1.4f,.20f,.60f, 4200, 0, 1,.10f, .17f,0,1.0f,.22f,.35f,false},
  /*LEAD  */{3, .030f,.40f,.70f,.70f,  2400, 900, 3,.15f, .16f,0,1.0f,.45f,.45f,false},
  /*HOOK  */{4, .006f,.25f,.65f,.18f,  1700,3400, 7,.40f, .13f,.009f,1.4f,.33f,.25f,false},
  /*SCREAM*/{1, .010f,.20f,.80f,.20f,  2600,2600, 5,.55f, .11f,.006f,2.2f,.30f,.20f,false},
  /*BELL  */{7, .002f,1.8f,.00f,1.2f,  7000,   0, 1,.10f, .12f,0,1.0f,.40f,.55f,false},
  /*OMEN  */{0, .60f, 1.5f,.60f,1.8f,   700, 500,.6f,.50f, .12f,.005f,1.3f,.35f,.60f,false},
  /*KICK  */{6, 0,0,0,0, 0,0,0,0, .95f,0,1.0f,0,.02f,false},
  /*SNARE */{6, 0,0,0,0, 0,0,0,0, .42f,0,1.0f,.05f,.22f,false},
  /*CLAP  */{6, 0,0,0,0, 0,0,0,0, .40f,0,1.0f,.08f,.28f,false},
  /*CHH   */{6, 0,0,0,0, 0,0,0,0, .14f,0,1.0f,0,.05f,false},
  /*OHH   */{6, 0,0,0,0, 0,0,0,0, .14f,0,1.0f,.05f,.08f,false},
  /*RIM   */{6, 0,0,0,0, 0,0,0,0, .30f,0,1.0f,.10f,.20f,false},
  /*TOM   */{6, 0,0,0,0, 0,0,0,0, .55f,0,1.0f,.05f,.25f,false},
  /*CLANG */{7, .001f,2.2f,0,1.5f, 5000,0,1,.1f, .07f,0,1.0f,.50f,.70f,false},
};

struct Voice{ bool on=false; int ins=0; float f=0, ph[3]={0,0,0}, t=0, dur=0, vel=1, pan=0, lvlOff=0, lp=0, bp=0, mph=0, nz=0; uint32_t rs=1; float glide=0; };

// ---------------------------------------------------------------- song descriptions
enum Scale{ SC_MAJ,SC_MIN,SC_DOR,SC_PHR };
const int SCALES[4][7]={{0,2,4,5,7,9,11},{0,2,3,5,7,8,10},{0,2,3,5,7,9,10},{0,1,3,5,7,8,10}};
struct SongDef{
  const char* name; float bpm; int root; int scale; int prog[8]; float swing;
  uint16_t kick,snare,clap,chh,ohh,rim; int drumBar;
  int bass, arp, pad, keys, lead, leadBar; int loopLen, loopTo;
  float duck, drive, master; int dlySteps; float fb, rev; bool tape, heart, toms; uint32_t seed;
};
// masks: bit i = 16th step i
#define M(...) (uint16_t)(__VA_ARGS__)
const SongDef SONGS[MU_COUNT]={
  // MENU: "Voidhaul" - slow, wide, a little melancholic
  {"Voidhaul",88,50,SC_MIN,{0,5,2,6,0,5,3,4},0.f, M(1|1<<8),M(1<<12),0,M(0x4444),0,0,8, 1,3,1,0,1,4, 32,8, .25f,1.f,.85f,6,.38f,.35f,false,false,false,11},
  // SHIP: "Grey Mare at Rest" - warm swung lo-fi keys, soft drums, tape wobble
  {"Grey Mare at Rest",80,50,SC_MAJ,{0,5,3,4,0,5,1,4},.17f, M(1|1<<7|1<<10),0,0,M(0x5555),0,M(1<<4|1<<12),4, 1,0,1,1,1,16, 32,4, .0f,1.f,.85f,6,.32f,.30f,true,false,false,23},
  // MAP: "Lantern Lanes" - floating arps over a slow pulse
  {"Lantern Lanes",96,57,SC_DOR,{0,6,3,4,0,6,5,4},0.f, M(1|1<<8),0,0,0,M(1<<2|1<<6|1<<10|1<<14),0,8, 2,1,1,0,5,12, 32,8, .2f,1.f,.85f,6,.45f,.40f,false,false,false,37},
  // EXPLORE: "Undertier Rain" - drone, heartbeat, filtered pulse, dread
  {"Undertier Rain",100,40,SC_PHR,{0,0,1,0,0,0,6,1},0.f, 0,0,0,0,0,0,0, 2,0,2,0,4,4, 16,0, .0f,1.f,.9f,8,.40f,.55f,false,true,false,51},
  // COMBAT: "Ward Breach" - driving darksynth, four on the floor, sidechain pump
  {"Ward Breach",128,42,SC_MIN,{0,5,2,6,0,5,3,4},0.f, M(0x1111),0,M(1<<4|1<<12),M(0xffff),M(0x4444),0,0, 3,2,3,0,2,8, 32,4, .65f,1.35f,.6f,3,.30f,.15f,false,false,false,67},
  // BOSS: "Thousand-Year Court" - faster, harsher, phrygian menace
  {"Thousand-Year Court",140,36,SC_PHR,{0,1,0,6,0,1,5,6},0.f, M(0x1111|1<<14|1<<7),M(1<<4|1<<12),0,M(0xffff),M(0x4444),0,0, 3,2,3,0,3,8, 32,8, .7f,1.6f,.55f,3,.25f,.15f,false,false,true,89},
  // WIN: "Salvage Clear" - bright and relieved
  {"Salvage Clear",104,48,SC_MAJ,{0,4,5,3,0,4,3,4},.08f, M(1|1<<8|1<<10),M(1<<4|1<<12),0,M(0x5555),0,0,4, 1,1,1,1,5,4, 16,0, .2f,1.f,.85f,6,.35f,.35f,false,false,false,101},
  // LOSE: "Ash on the Pale" - slow, empty
  {"Ash on the Pale",66,45,SC_MIN,{0,5,3,4,0,5,6,0},0.f, 0,0,0,0,0,0,99, 1,0,2,0,1,2, 16,0, .0f,1.f,.85f,8,.45f,.65f,false,false,false,113},
};
#undef M

struct Note{ int step; int rel; int len; float vel; };

// ---------------------------------------------------------------- engine
struct Engine{
  int song=0; SongDef S{}; Rand rng; Voice V[40];
  double sampInStep=0; int step=0, bar=0; float stepLen=0; int lastBassNote=0;
  vector<Note> motifA, motifB, arpPat; int arpLen=0;
  // fx
  vector<float> dL,dR; int dPos=0, dLen=1; float dLp=0,dRp=0;
  static constexpr int NC=4, NA=2; vector<float> comb[2][NC]; int cPos[2][NC]={}; float cLp[2][NC]={}; vector<float> ap[2][NA]; int aPos[2][NA]={};
  float duckEnv=0, wow=0, wowPh=0, crackT=0;
  void Init(int s){
    song=s; S=SONGS[s]; rng.s=S.seed*2654435761u+7; for(auto& v:V) v.on=false;
    stepLen=SR*60.f/S.bpm/4.f; sampInStep=0; step=0; bar=0;
    dLen=(int)(stepLen*S.dlySteps); dL.assign(dLen+1,0); dR.assign(dLen+1,0); dPos=0; dLp=dRp=0;
    static const int CL[NC]={1557,1617,1491,1422}, AL[NA]={556,441};
    for(int c=0;c<2;c++){ for(int i=0;i<NC;i++){ comb[c][i].assign(CL[i]+c*23,0); cPos[c][i]=0; cLp[c][i]=0; } for(int i=0;i<NA;i++){ ap[c][i].assign(AL[i]+c*17,0); aPos[c][i]=0; } }
    duckEnv=0; wowPh=0;
    Compose(); Tick(); }
  // ---- composition: seeded motifs that follow the chord
  void Compose(){
    motifA.clear(); motifB.clear(); arpPat.clear();
    auto make=[&](vector<Note>& m,float density,int maxLen,bool syncop){
      int st=0, rel=rng.r(0,4);
      while(st<32){
        bool strong=(st%4)==0; float p= strong?density+0.25f:density*(syncop&&(st%2)?1.2f:0.7f);
        if(rng.c(p)){ int len=std::min(maxLen,rng.c(.5f)?2:(rng.c(.5f)?4:(rng.c(.4f)?6:1))); if(maxLen>=8&&rng.c(.25f)) len=8;
          int mv=rng.r(-2,2); if(rng.c(.2f)) mv=rng.c(.5f)?4:-3; rel=Clamp(rel+mv,-2,9); if(strong&&rng.c(.6f)) rel=(rel/2)*2; // chord tones on strong steps
          m.push_back({st,rel,len,0.75f+0.25f*strong}); st+=std::max(1,len); }
        else st+=syncop?1:2; } };
    float dens= S.lead==2?0.55f: S.lead==3?0.6f: S.lead==4?0.12f: S.lead==5?0.35f:0.3f;
    int ml= S.lead==1?8: S.lead==4?16: S.lead==5?6:4;
    make(motifA,dens,ml,S.lead==2||S.lead==3);
    motifB=motifA; for(size_t i=motifB.size()/2;i<motifB.size();i++) motifB[i].rel=Clamp(motifB[i].rel+rng.r(-2,2),-2,9);
    if(motifB.size()>1) motifB.back().rel=0;
    static const int UP[8]={0,2,4,7,9,7,4,2}, UPD[8]={0,4,2,7,4,9,7,11};
    for(int i=0;i<16;i++) arpPat.push_back({i,(S.arp==2?UPD:UP)[(i+(rng.r(0,1)?0:0))%8],1,(i%4==0)?1.f:0.7f});
  }
  int Deg(int d,int oct){ int o=0; while(d<0){ d+=7; o--; } o+=d/7; d%=7; return S.root+SCALES[S.scale][d]+12*(o+oct); }
  int Chord(){ return S.prog[bar%8]; }
  Voice* Alloc(){ Voice* best=&V[0]; float bt=-1; for(auto& v:V){ if(!v.on) return &v; float age=v.t-(v.t>v.dur?0:1000); if(age>bt){ bt=age; best=&v; } } return best; }
  void Play(int ins,float midi,float dur,float vel,float pan=0){ Voice* v=Alloc(); *v=Voice(); v->on=true; v->ins=ins; v->f=MidiHz(midi); v->dur=dur; v->vel=vel; v->pan=pan; v->rs=rng.n()|1;
    for(int i=0;i<3;i++) v->ph[i]=rng.f(); if(ins==I_KICK) duckEnv=1; }
  float StepSec(){ return stepLen/SR; }
  // ---- one 16th step of the arrangement
  void Tick(){
    int b=bar, st=step; int cd=Chord(); float s16=StepSec(); bool inDrums= b>=S.drumBar;
    int loopBar=b%S.loopLen; bool fill= (loopBar%8)==7 && st>=12;
    // drums
    if(inDrums){
      if((S.kick>>st)&1){ float v= (st%4==0)?1.f:0.75f; Play(I_KICK,36,0.5f,v); }
      if((S.snare>>st)&1) Play(I_SNARE,50,0.3f,0.9f);
      if((S.clap>>st)&1){ Play(I_CLAP,60,0.3f,0.9f); if(S.bpm>=120) Play(I_SNARE,50,0.25f,0.5f); }
      if((S.rim>>st)&1) Play(I_RIM,70,0.1f,0.8f,0.15f);
      if((S.chh>>st)&1){ float v=(st%4==2)?0.9f:(st%2?0.45f:0.65f); v*=0.8f+0.2f*rng.f(); Play(I_CHH,90,0.05f,v,0.25f); }
      if((S.ohh>>st)&1) Play(I_OHH,90,0.25f,0.8f,-0.2f);
      if(fill&&S.bpm>=120){ if(S.toms) Play(I_TOM,45+(15-st)*2,0.25f,0.9f,(st-13)*0.2f); else Play(I_SNARE,50,0.2f,0.35f+0.15f*(st-12)); }
      if(S.toms&&(st==3||st==11)&&rng.c(.5f)) Play(I_TOM,40,0.25f,0.7f,0.3f);
    }
    if(S.heart){ if(st==0) Play(I_KICK,33,0.4f,0.55f); if(st==3) Play(I_KICK,33,0.3f,0.35f);
      if(rng.c(0.10f)) Play(I_CHH,90,0.03f,0.25f+0.3f*rng.f(),rng.f()*2-1);
      if(st==0&&b%4==2) Play(I_CLANG,Deg(cd,1)+rng.r(0,1)*1,3.f,0.6f,rng.f()-0.5f); }
    if(S.tape&&inDrums&&(st==6||st==14)&&rng.c(.5f)) Play(I_CHH,90,0.02f,0.25f,-0.4f); // shaker ghost
    // bass
    int r0=Deg(cd,-1);
    switch(S.bass){
      case 1: if(st==0) Play(I_BASS,r0,s16*6,0.9f); if(st==10&&rng.c(.6f)) Play(I_BASS,rng.c(.5f)?r0+7:r0+12,s16*2,0.7f); if(st==14&&rng.c(.4f)) Play(I_BASS,Deg(S.prog[(b+1)%8],-1)-1,s16,0.6f);
        if(st==0) Play(I_SUB,r0-12,s16*8,0.6f); break;
      case 2: if(st%2==0) Play(I_BASS,r0,s16*1.6f,st%4==0?0.9f:0.65f); if(st==0) Play(I_SUB,r0-12,s16*14,0.7f); break;
      case 3: { static const int OCT[16]={0,0,12,0, 0,12,0,0, 0,0,12,0, 0,12,0,7}; int n=r0+OCT[st]; if(S.scale==SC_PHR&&st==14) n=r0+1;
        Play(I_BASS,n,s16*0.9f,st%4==0?1.f:0.75f); if(st==0) Play(I_SUB,r0-12,s16*15,0.8f); break; }
    }
    // pads / keys
    if(st==0){
      int c1=Deg(cd,0),c2=Deg(cd+2,0),c3=Deg(cd+4,0),c4=Deg(cd+6,0);
      if(S.pad==1){ Play(I_PAD,c1,s16*15,.6f,-.4f); Play(I_PAD,c2,s16*15,.5f,.4f); Play(I_PAD,c3,s16*15,.5f,0); if(S.scale==SC_MAJ) Play(I_PAD,c4,s16*15,.35f,.2f); }
      if(S.pad==2){ Play(I_DPAD,Deg(cd,-1),s16*15,.7f,-.3f); Play(I_DPAD,Deg(cd+4,-1),s16*15,.55f,.3f); if(b%2) Play(I_DPAD,Deg(cd+2,0),s16*15,.35f,0); }
      if(S.pad==3&&b>=4){ Play(I_SPAD,c1,s16*15,.6f,-.4f); Play(I_SPAD,c2,s16*15,.5f,.4f); Play(I_SPAD,c3,s16*15,.5f,0); }
    }
    if(S.keys==1){ int c1=Deg(cd,0),c2=Deg(cd+2,0),c3=Deg(cd+4,0),c4=Deg(cd+6,0);
      auto stab=[&](float d,float v){ Play(I_EP,c1,d,v,-.2f); Play(I_EP,c2,d,v*.85f,.1f); Play(I_EP,c3,d,v*.8f,.25f); Play(I_EP,c4,d,v*.7f,-.1f); };
      if(st==0) stab(s16*7,0.8f); if(st==7&&b%2==1) stab(s16*3,0.55f); if(st==10&&b%2==0) stab(s16*4,0.6f); }
    // arps
    if(S.arp&&b>=(S.arp==1?2:4)){ const Note& n=arpPat[st]; int ins= S.arp==2?I_SAWARP:I_ARP;
      bool play= S.arp==3? (st%2==0) : true;
      if(play){ int oct= S.arp==2?1:0; float pan= ((st%4)-1.5f)*0.25f; Play(ins,Deg(cd+0,oct)+ (n.rel), s16*(S.arp==1?1.5f:0.9f), n.vel,pan); } }
    // lead
    if(S.lead&&b>=S.leadBar){ int phrase=(b-S.leadBar)/2; bool rest= (S.lead==1||S.lead==5)? ((phrase/2)%2==1) : (phrase%4==3&&S.lead!=4);
      const vector<Note>& m= (phrase%2)?motifB:motifA; int pos=((b-S.leadBar)%2)*16+st;
      if(!rest) for(auto& n:m) if(n.step==pos){ int ins= S.lead==1?I_LEAD: S.lead==2?I_HOOK: S.lead==3?I_SCREAM: S.lead==4?I_OMEN:I_BELL;
        int oct= S.lead==4?0: S.lead==5?2:1; float midi=Deg(cd+n.rel,oct); if(S.lead==3&&S.scale==SC_PHR&&rng.c(.15f)) midi+=1;
        Play(ins,midi,s16*n.len*(S.lead==4?1.f:0.9f),n.vel,S.lead==5?0.3f:0.f);
        if(S.lead==2) Play(I_HOOK,midi-12,s16*n.len*0.9f,n.vel*0.5f,0.2f); } }
  }
  void Advance(){ step++; if(step>=16){ step=0; bar++; if(bar>=S.loopLen) bar=S.loopTo; } Tick(); }
  // ---- per-sample synthesis
  float Env(const InsDef& d,Voice& v){
    float t=v.t, e;
    if(t<v.dur){ if(t<d.a) e=t/std::max(1e-4f,d.a); else if(t<d.a+d.d) e=1-(1-d.s)*(t-d.a)/std::max(1e-4f,d.d); else e=d.s; v.lvlOff=e; }
    else { float rt=t-v.dur; e=v.lvlOff*(1-rt/std::max(1e-4f,d.r)); if(e<=0){ v.on=false; return 0; } }
    if(d.s<=0&&t>d.a+d.d&&t>v.dur+d.r){ v.on=false; return 0; }
    return e; }
  float Noise(Voice& v){ v.rs^=v.rs<<13; v.rs^=v.rs>>17; v.rs^=v.rs<<5; return (v.rs&0xffff)/32768.f-1.f; }
  float Drum(Voice& v,int ins){
    float t=v.t, o=0;
    switch(ins){
      case I_KICK: { float f=45+(v.f>60?0:0)+110*expf(-t*32)+ (v.f<40?-8:0); v.ph[0]+=f/SR; float a=expf(-t*(v.f<40?9.f:6.5f)); o=sinf(v.ph[0]*TAU)*a; o+=Noise(v)*expf(-t*400)*0.25f; if(t>0.6f) v.on=false; o=tanhf(o*1.6f); break; }
      case I_SNARE: { float n=Noise(v); v.bp+= (n-v.bp)*0.55f; float tone=sinf(v.ph[0]*TAU)*expf(-t*30); v.ph[0]+=185.f/SR; o=(n-v.bp*0.6f)*expf(-t*16)+tone*0.5f; if(t>0.4f) v.on=false; break; }
      case I_CLAP: { float n=Noise(v); v.bp+=(n-v.bp)*0.35f; float hp=n-v.bp; float env= t<0.03f? (fmodf(t,0.01f)<0.004f?1.f:0.3f) : expf(-(t-0.03f)*22); o=hp*env; if(t>0.4f) v.on=false; break; }
      case I_CHH: case I_OHH: { float n=Noise(v); v.lp+=(n-v.lp)*0.6f; float hp=n-v.lp; v.bp+=(hp-v.bp)*0.7f; o=(hp-v.bp*0.3f)*expf(-t*(ins==I_CHH?55.f:9.f)); if(t>(ins==I_CHH?0.12f:0.5f)) v.on=false; break; }
      case I_RIM: { v.ph[0]+=820.f/SR; v.ph[1]+=1650.f/SR; o=(sinf(v.ph[0]*TAU)+0.5f*sinf(v.ph[1]*TAU))*expf(-t*70)+Noise(v)*expf(-t*180)*0.4f; if(t>0.15f) v.on=false; break; }
      case I_TOM: { float f=v.f*0.5f*(1+0.6f*expf(-t*20)); v.ph[0]+=f/SR; o=sinf(v.ph[0]*TAU)*expf(-t*7)+Noise(v)*expf(-t*60)*0.2f; if(t>0.6f) v.on=false; break; }
    }
    return o; }
  void Voices(float& L,float& R,float& dly,float& rev,float wobble){
    float duckG=1-S.duck*duckEnv;
    for(auto& v:V){ if(!v.on) continue; const InsDef& d=INS[v.ins]; float o=0;
      if(d.osc==6){ o=Drum(v,v.ins); }
      else {
        float e=Env(d,v); if(!v.on) continue;
        float f=v.f*wobble; float dt=f/SR;
        auto saw=[&](float& ph,float fr){ float dtt=fr/SR; float s=2*ph-1-Blep(ph,dtt); ph+=dtt; if(ph>=1) ph-=1; return s; };
        auto sqr=[&](float& ph,float fr){ float dtt=fr/SR; float s=(ph<0.5f?1.f:-1.f)+Blep(ph,dtt)-Blep(fmodf(ph+0.5f,1.f),dtt); ph+=dtt; if(ph>=1) ph-=1; return s; };
        switch(d.osc){
          case 0: o=saw(v.ph[0],f); if(d.detune>0) o=0.6f*o+0.4f*saw(v.ph[1],f*(1+d.detune)); break;
          case 1: o=sqr(v.ph[0],f); if(d.detune>0) o=0.6f*o+0.4f*sqr(v.ph[1],f*(1+d.detune)); break;
          case 2: o=sinf(v.ph[0]*TAU); v.ph[0]+=dt; if(v.ph[0]>=1) v.ph[0]-=1; break;
          case 3: { float tri=4*fabsf(v.ph[0]-0.5f)-1; float vib=1+0.004f*sinf(v.t*5.5f*TAU)*Clamp(v.t*1.5f,0,1); v.ph[0]+=dt*vib; if(v.ph[0]>=1) v.ph[0]-=1; o=tri*0.7f+0.3f*sinf(v.ph[0]*TAU*2); break; }
          case 4: o=(saw(v.ph[0],f*(1-d.detune))+saw(v.ph[1],f)+saw(v.ph[2],f*(1+d.detune)))*0.45f; break;
          case 5: { float idx=2.2f*expf(-v.t*3.5f)+0.3f; v.mph+=dt; if(v.mph>=1) v.mph-=1; float m=sinf(v.mph*TAU)*idx; o=sinf(v.ph[0]*TAU+m); v.ph[0]+=dt; if(v.ph[0]>=1) v.ph[0]-=1; o+=0.15f*sinf(v.ph[0]*TAU*2); break; }
          case 7: { float idx=3.f*expf(-v.t*2.f); v.mph+=dt*(v.ins==I_CLANG?2.76f:3.5f); if(v.mph>=1) v.mph-=1; o=sinf(v.ph[0]*TAU+sinf(v.mph*TAU)*idx); v.ph[0]+=dt; if(v.ph[0]>=1) v.ph[0]-=1; break; }
        }
        if(d.drive>1.01f) o=tanhf(o*d.drive);
        // state-variable lowpass with envelope
        float fc=d.cut+d.cutEnv*expf(-v.t*d.cutDec);
        if(v.ins==I_BASS&&S.heart) fc*=0.5f+0.5f*(0.5f+0.5f*sinf((bar*16+step)/128.f*TAU));
        float fcoef=2*sinf(3.14159f*Clamp(fc,20,SR*0.2f)/SR), q=1.f-d.res*0.9f;
        float hp=o-v.lp-q*v.bp; v.bp+=fcoef*hp; v.lp+=fcoef*v.bp; o=v.lp;
        o*=e;
      }
      o*=d.gain*v.vel; if(d.duck) o*=duckG;
      float pl=0.5f-v.pan*0.5f, pr=0.5f+v.pan*0.5f; L+=o*pl*1.4f; R+=o*pr*1.4f; dly+=o*d.dly; rev+=o*d.rev;
      v.t+=1.f/SR; }
  }
  void Render(float* out,int frames){
    for(int i=0;i<frames;i++){
      sampInStep+=1; float sw= (step%2==0)? stepLen*(1+S.swing) : stepLen*(1-S.swing);
      if(sampInStep>=sw){ sampInStep-=sw; Advance(); }
      wowPh+=0.25f/SR; float wobble= S.tape? 1+0.0025f*sinf(wowPh*TAU)+0.001f*sinf(wowPh*TAU*7.3f) : 1.f;
      float L=0,R=0,dly=0,rev=0; Voices(L,R,dly,rev,wobble);
      duckEnv*=expf(-1.f/(SR*0.11f));
      // ping-pong delay with darkening feedback
      float dl=dL[dPos], dr=dR[dPos]; dLp+=(dl-dLp)*0.35f; dRp+=(dr-dRp)*0.35f;
      dL[dPos]=dly+dRp*S.fb; dR[dPos]=dLp*S.fb; dPos=(dPos+1)%dLen;
      L+=dl*0.6f; R+=dr*0.6f;
      // reverb (4 combs + 2 allpasses per side)
      for(int c=0;c<2;c++){ float in=rev*0.3f, acc=0;
        for(int k=0;k<NC;k++){ auto& b=comb[c][k]; float y=b[cPos[c][k]]; cLp[c][k]=y*0.6f+cLp[c][k]*0.4f; b[cPos[c][k]]=in+cLp[c][k]*0.84f; cPos[c][k]=(cPos[c][k]+1)%(int)b.size(); acc+=y; }
        for(int k=0;k<NA;k++){ auto& b=ap[c][k]; float y=b[aPos[c][k]]; float x=acc; b[aPos[c][k]]=x+y*0.5f; acc=y-x*0.5f; aPos[c][k]=(aPos[c][k]+1)%(int)b.size(); }
        if(c==0) L+=acc*S.rev; else R+=acc*S.rev; }
      if(S.tape){ crackT-=1.f/SR; if(crackT<=0){ crackT=0.05f+rng.f()*0.6f; float k=(rng.f()-0.5f)*0.04f; L+=k; R+=k; } float hiss=(rng.f()-0.5f)*0.004f; L+=hiss; R+=hiss; }
      L=tanhf(L*S.drive*S.master)*0.9f; R=tanhf(R*S.drive*S.master)*0.9f;
      out[i*2]=L; out[i*2+1]=R; }
  }
};
} // namespace



// ================================================================ sound effects
// Each effect is a handful of layers (tone sweep / noise burst / FM metal / crackle), built on the audio thread
// from a request queued by the game thread. Positional: volume and pan from the tile offset to the player.
namespace {
struct Layer{ uint8_t w=0; float f0=0,f1=0,sw=.05f, att=.001f,dec=.1f,len=.3f, lp=0,hp=0, g=1, dly=0, vibR=0,vibD=0, fmR=0,fmI=0; };
struct Sfx{ bool on=false; int n=0; Layer L[10]; float t=0, vol=1, pan=0, pitch=1; float ph[10]={}, mph[10]={}, lpS[10]={}, hpS[10]={}; uint32_t rs=99; float maxLen=0; };
Sfx FX[32];
struct Req{ int id; float vol,pan,pitch; int count; };
Req QUEUE[128]; std::atomic<int> qHead{0}, qTail{0};
enum{ W_SIN,W_SQR,W_SAW,W_NOISE,W_METAL,W_CRACK };
Layer Tn(float f0,float f1,float sw,float dec,float g,float dly=0,int w=W_SIN){ Layer l; l.w=(uint8_t)w; l.f0=f0; l.f1=f1; l.sw=sw; l.dec=dec; l.len=dec*6+0.02f; l.g=g; l.dly=dly; return l; }
Layer Nz(float lp,float hp,float att,float dec,float g,float dly=0){ Layer l; l.w=W_NOISE; l.lp=lp; l.hp=hp; l.att=att; l.dec=dec; l.len=att+dec*6; l.g=g; l.dly=dly; return l; }
Layer Mt(float f,float ratio,float idx,float dec,float g,float dly=0){ Layer l; l.w=W_METAL; l.f0=l.f1=f; l.fmR=ratio; l.fmI=idx; l.dec=dec; l.len=dec*6; l.g=g; l.dly=dly; return l; }
Layer Cr(float lp,float dec,float g,float dly=0){ Layer l; l.w=W_CRACK; l.lp=lp; l.dec=dec; l.len=dec*5; l.g=g; l.dly=dly; return l; }
void Build(Sfx& x,int id,int count){
  auto add=[&](Layer l){ if(x.n<10) x.L[x.n++]=l; };
  auto burst=[&](float iv,auto fn){ int c=std::max(1,std::min(5,count)); for(int i=0;i<c;i++) fn(i*iv); };
  switch(id){
    case SFX_PISTOL: add(Nz(3800,150,.001f,.045f,1.0f)); add(Tn(190,55,.03f,.06f,.9f)); add(Nz(9000,3000,.0005f,.006f,.5f)); add(Nz(900,0,.01f,.16f,.30f)); break;
    case SFX_RIFLE: burst(.075f,[&](float d){ add(Nz(5200,200,.001f,.04f,.95f,d)); add(Tn(150,48,.025f,.055f,.85f,d)); }); add(Mt(2300,1.4f,2,.02f,.15f)); add(Nz(1100,0,.01f,.20f,.3f)); break;
    case SFX_SHOTGUN: add(Nz(2600,80,.001f,.12f,1.3f)); add(Tn(95,38,.05f,.13f,1.1f)); add(Nz(700,0,.02f,.3f,.35f));
      add(Tn(1400,1400,1,.012f,.25f,.38f,W_SQR)); add(Nz(4000,800,.001f,.03f,.35f,.40f)); add(Tn(1100,1100,1,.015f,.25f,.52f,W_SQR)); add(Mt(1800,1.4f,3,.04f,.2f,.53f)); break;
    case SFX_HEAVY: burst(.09f,[&](float d){ add(Nz(1900,60,.001f,.09f,1.2f,d)); add(Tn(80,32,.05f,.11f,1.2f,d)); }); add(Nz(500,0,.03f,.35f,.4f)); break;
    case SFX_ENERGY: burst(.11f,[&](float d){ add(Tn(2200,260,.06f,.10f,.45f,d,W_SAW)); add(Tn(4200,900,.03f,.05f,.30f,d)); }); add(Nz(8000,2500,.001f,.05f,.12f)); break;
    case SFX_PSI: { Layer a=Tn(280,880,.25f,.30f,.45f); a.att=.04f; a.vibR=24; a.vibD=.25f; add(a); add(Mt(660,1.5f,3,.4f,.18f)); Layer b=Tn(140,440,.3f,.35f,.3f); b.vibR=7; b.vibD=.1f; add(b); break; }
    case SFX_FLAME: add(Nz(1600,100,.03f,.30f,.9f)); add(Cr(2500,.25f,.25f)); add(Tn(70,50,.2f,.25f,.35f)); break;
    case SFX_SPIT: { add(Nz(1300,200,.01f,.10f,.6f)); Layer a=Tn(480,180,.08f,.12f,.4f); a.vibR=40; a.vibD=.3f; add(a); break; }
    case SFX_BLADE: add(Nz(7000,1400,.035f,.05f,.75f)); add(Mt(1250,2.71f,2.5f,.18f,.16f,.04f)); break;
    case SFX_CLAW: add(Nz(2500,500,.02f,.05f,.7f)); add(Nz(600,0,.001f,.07f,.6f,.05f)); add(Tn(130,60,.04f,.07f,.6f,.05f)); break;
    case SFX_BLUNT: add(Nz(5000,900,.03f,.04f,.4f)); add(Tn(110,50,.03f,.09f,1.0f,.04f)); add(Nz(700,0,.001f,.06f,.7f,.04f)); break;
    case SFX_HIT_FLESH: add(Nz(1000,80,.001f,.05f,.65f)); add(Tn(95,48,.03f,.06f,.6f)); add(Nz(400,0,.005f,.08f,.3f,.01f)); break;
    case SFX_HIT_METAL: add(Mt(880,2.41f,4,.13f,.4f)); add(Mt(1720,1.73f,2,.08f,.2f)); add(Nz(9000,3000,.0005f,.01f,.4f)); break;
    case SFX_MISS: add(Tn(2600,1150,.25f,.18f,.16f,.04f)); add(Nz(8000,2000,.001f,.01f,.15f,.04f)); break;
    case SFX_EXPLODE: add(Nz(900,20,.004f,.45f,1.5f)); add(Tn(62,26,.3f,.40f,1.5f)); add(Cr(4000,.25f,.35f)); add(Nz(3000,500,.001f,.05f,.6f));
      for(int i=0;i<4;i++) add(Nz(5000,1500,.001f,.01f,.12f,.25f+i*.09f)); break;
    case SFX_KILL_ORG: { Layer a=Tn(240,70,.25f,.22f,.5f); a.vibR=18; a.vibD=.12f; add(a); add(Nz(500,60,.02f,.18f,.6f)); add(Nz(300,0,.05f,.25f,.35f,.08f)); break; }
    case SFX_KILL_MECH: add(Mt(520,2.9f,5,.30f,.4f)); add(Nz(2000,200,.001f,.18f,.7f)); add(Tn(420,55,.35f,.5f,.3f,0,W_SQR)); add(Cr(6000,.3f,.2f,.05f)); break;
    case SFX_HURT: add(Tn(170,70,.06f,.10f,.8f)); add(Nz(800,0,.001f,.08f,.8f)); add(Tn(110,90,.1f,.06f,.25f,0,W_SQR)); break;
    case SFX_RELOAD: add(Tn(2100,2100,1,.007f,.22f,0,W_SQR)); add(Nz(4500,900,.001f,.025f,.35f,.10f)); add(Mt(1500,1.41f,2,.03f,.25f,.34f)); add(Nz(5000,1000,.001f,.02f,.35f,.34f)); add(Tn(1700,1700,1,.008f,.25f,.52f,W_SQR)); break;
    case SFX_EMPTY: add(Tn(3100,3100,1,.005f,.30f,0,W_SQR)); add(Tn(2600,2600,1,.004f,.2f,.09f,W_SQR)); break;
    case SFX_DOOR: { Layer a=Nz(450,40,.06f,.25f,.45f); add(a); add(Tn(85,70,.5f,.25f,.15f,0,W_SQR)); add(Mt(300,1.5f,2,.08f,.2f,.28f)); break; }
    case SFX_HACK: for(int i=0;i<5;i++) add(Tn(i%2?1650:1240,i%2?1650:1240,1,.035f,.18f,i*.075f,W_SQR)); add(Tn(2480,2480,1,.12f,.2f,.4f,W_SQR)); break;
    case SFX_DENIED: add(Tn(300,300,1,.08f,.3f,0,W_SQR)); add(Tn(220,220,1,.12f,.3f,.12f,W_SQR)); break;
    case SFX_LOOT: add(Nz(2400,300,.01f,.05f,.35f)); add(Nz(1800,300,.01f,.05f,.3f,.08f)); add(Mt(1900,1.41f,1.5f,.05f,.15f,.03f)); break;
    case SFX_HEAL: { Layer a=Tn(520,1250,.25f,.35f,.30f); a.att=.03f; add(a); Layer b=Tn(2600,2600,1,.4f,.08f,.05f); b.vibR=12; b.vibD=.02f; add(b); add(Tn(1560,1560,1,.3f,.08f,.12f)); break; }
    case SFX_THROW: add(Tn(2500,2500,1,.004f,.2f)); add(Nz(3000,500,.05f,.12f,.35f,.06f)); break;
    case SFX_CLICK: add(Tn(1900,1900,1,.005f,.12f,0,W_SQR)); break;
    case SFX_SHOCK: add(Cr(6000,.18f,.6f)); add(Tn(3200,180,.05f,.12f,.3f,0,W_SAW)); add(Tn(60,60,1,.15f,.25f,0,W_SQR)); break;
    case SFX_FIRE: add(Nz(1400,80,.08f,.35f,.7f)); add(Cr(3000,.3f,.2f)); break;
    case SFX_GLASS: add(Nz(9000,2500,.001f,.08f,.6f)); for(int i=0;i<6;i++) add(Mt(2400+i*530,1.9f+i*.17f,3,.12f+i*.03f,.10f,i*.035f)); break;
    case SFX_BREACH: add(Nz(700,20,.08f,.9f,1.0f)); add(Nz(4000,900,.2f,.8f,.35f)); add(Tn(50,30,.5f,.6f,.8f)); break;
    case SFX_DASH: add(Nz(3200,350,.03f,.10f,.75f)); add(Tn(320,950,.08f,.14f,.22f,0,W_SAW)); break;
    case SFX_LEAP: add(Tn(220,760,.15f,.18f,.25f,0,W_SAW)); add(Nz(2500,300,.05f,.15f,.4f)); add(Tn(85,38,.05f,.15f,1.2f,.32f)); add(Nz(800,0,.001f,.12f,.8f,.32f)); break;
    case SFX_SPRINT: add(Tn(380,820,.05f,.08f,.2f,0,W_SAW)); add(Tn(380,820,.05f,.08f,.2f,.12f,W_SAW)); add(Nz(2500,400,.02f,.1f,.35f)); break;
    case SFX_PUNCH: add(Nz(6000,1500,.001f,.04f,.5f)); add(Tn(105,42,.04f,.13f,1.4f,.03f)); add(Mt(700,1.41f,3,.09f,.35f,.03f)); add(Nz(900,0,.001f,.08f,.6f,.03f)); break;
    case SFX_GRAPPLE: add(Tn(1600,420,.18f,.22f,.25f,0,W_SAW)); add(Nz(5000,1500,.01f,.2f,.2f)); add(Mt(800,2.41f,4,.15f,.4f,.24f)); add(Tn(120,60,.05f,.08f,.6f,.24f)); break;
    case SFX_LASH: add(Nz(9000,3000,.015f,.03f,.7f)); add(Tn(2200,500,.04f,.05f,.3f,0,W_SAW)); add(Nz(1200,200,.001f,.05f,.5f,.03f)); break;
    case SFX_CANNON: add(Nz(1500,60,.002f,.22f,1.3f)); add(Tn(125,36,.08f,.2f,1.3f)); add(Mt(400,1.41f,2,.1f,.25f)); break;
    case SFX_OVERCLOCK: { Layer a=Tn(160,1700,.5f,.55f,.28f,0,W_SAW); a.att=.05f; add(a); add(Tn(55,55,1,.6f,.25f,0,W_SQR)); add(Cr(5000,.25f,.15f,.3f)); break; }
    case SFX_NANOHEAL: for(int i=0;i<4;i++){ Layer a=Tn(1500+i*450,1500+i*450,1,.35f,.09f,i*.06f); a.att=.05f; a.vibR=9+i*2; a.vibD=.01f; add(a); } add(Nz(9000,4000,.1f,.3f,.1f)); break;
    case SFX_PULSE: add(Cr(7000,.30f,.8f)); add(Tn(3500,120,.07f,.15f,.4f,0,W_SAW)); add(Tn(48,48,1,.3f,.4f,0,W_SQR)); add(Nz(600,40,.001f,.2f,.5f)); break;
    case SFX_THERMAL: add(Tn(1400,1380,1,.35f,.35f)); add(Tn(1400,1380,1,.3f,.15f,.38f)); add(Tn(1400,1380,1,.25f,.07f,.76f)); break;
    case SFX_SMARTLINK: for(int i=0;i<3;i++) add(Tn(2400,2400,1,.025f,.18f,i*.07f,W_SQR)); add(Tn(3200,3200,1,.15f,.2f,.24f,W_SQR)); break;
    case SFX_CLOAK: { Layer a=Tn(1300,180,.3f,.4f,.3f,0,W_SAW); a.vibR=30; a.vibD=.15f; add(a); add(Nz(9000,3000,.1f,.3f,.15f)); break; }
    case SFX_DEPLOY: add(Tn(300,900,.15f,.2f,.2f,0,W_SAW)); add(Mt(600,1.41f,2,.08f,.3f,.22f)); add(Tn(1800,1800,1,.05f,.2f,.35f,W_SQR)); add(Tn(2400,2400,1,.05f,.2f,.45f,W_SQR)); break;
    case SFX_ALERT: add(Tn(880,880,1,.06f,.18f,0,W_SQR)); add(Tn(1320,1320,1,.09f,.18f,.08f,W_SQR)); break;
    case SFX_STEP: add(Nz(1200,200,.001f,.025f,.18f)); add(Tn(90,60,.02f,.03f,.15f)); break;
  }
  x.maxLen=0; for(int i=0;i<x.n;i++) x.maxLen=std::max(x.maxLen,x.L[i].dly+x.L[i].len);
}
void SfxRender(float* out,int frames,float vol){
  while(qTail.load()!=qHead.load()){ int i=qTail.load(); Req r=QUEUE[i]; qTail=(i+1)%128;
    Sfx* x=&FX[0]; float best=-1; for(auto& f:FX){ if(!f.on){ x=&f; best=1e9f; break; } if(f.t>best){ best=f.t; x=&f; } }
    *x=Sfx(); x->on=true; x->vol=r.vol; x->pan=r.pan; x->pitch=r.pitch; x->rs=(uint32_t)(r.id*7919+qTail.load()*104729+1); Build(*x,r.id,r.count); }
  for(auto& x:FX){ if(!x.on) continue;
    for(int s=0;s<frames;s++){ float t=x.t, o=0;
      for(int i=0;i<x.n;i++){ Layer& l=x.L[i]; float lt=t-l.dly; if(lt<0||lt>l.len) continue;
        float e= lt<l.att? lt/std::max(1e-4f,l.att) : expf(-(lt-l.att)/std::max(1e-4f,l.dec));
        float f=(l.f1+(l.f0-l.f1)*expf(-lt/std::max(1e-4f,l.sw)))*x.pitch; if(l.vibR>0) f*=1+l.vibD*sinf(lt*l.vibR*TAU);
        float v=0;
        switch(l.w){
          case W_SIN: v=sinf(x.ph[i]*TAU); break;
          case W_SQR: v=x.ph[i]<0.5f?1.f:-1.f; break;
          case W_SAW: v=2*x.ph[i]-1; break;
          case W_METAL: { x.mph[i]+=f*l.fmR/SR; if(x.mph[i]>=1) x.mph[i]-=1; v=sinf(x.ph[i]*TAU+sinf(x.mph[i]*TAU)*l.fmI*e); break; }
          case W_NOISE: case W_CRACK: { x.rs^=x.rs<<13; x.rs^=x.rs>>17; x.rs^=x.rs<<5; float n=(x.rs&0xffff)/32768.f-1.f;
            if(l.w==W_CRACK&&((x.rs>>20)&7)>1) n*=0.05f;
            if(l.lp>0){ float a=1-expf(-TAU*l.lp*x.pitch/SR); x.lpS[i]+=(n-x.lpS[i])*a; n=x.lpS[i]; }
            if(l.hp>0){ float a=1-expf(-TAU*l.hp/SR); x.hpS[i]+=(n-x.hpS[i])*a; n=n-x.hpS[i]; }
            v=n*1.6f; break; }
        }
        if(l.w!=W_NOISE&&l.w!=W_CRACK){ x.ph[i]+=f/SR; if(x.ph[i]>=1) x.ph[i]-=1; }
        o+=v*e*l.g; }
      o=tanhf(o*0.8f)*x.vol*vol;
      out[s*2]+=o*(0.5f-x.pan*0.5f)*1.6f; out[s*2+1]+=o*(0.5f+x.pan*0.5f)*1.6f;
      x.t+=1.f/SR; if(x.t>x.maxLen){ x.on=false; break; } } }
}
} // namespace
static std::atomic<float> sfxVolume{0.8f};
void SFX_Play(int id,float vol,float pan,float pitch,int count){
  int h=qHead.load(), nx=(h+1)%128; if(nx==qTail.load()) return; QUEUE[h]={id,vol,pan,pitch,count}; qHead=nx; }
void SFX_At(int id,int x,int y,int count,float pitch){
  if(U.empty()){ SFX_Play(id,1,0,pitch,count); return; }
  float dx=(float)(x-U[0].x), dy=(float)(y-U[0].y), d=sqrtf(dx*dx+dy*dy);
  float vol=Clamp(1.1f-d/16.f,0.2f,1.f); float pan=Clamp(dx/9.f,-0.75f,0.75f);
  SFX_Play(id,vol,pan,pitch*(0.97f+0.06f*((Hash((uint32_t)(x*13+y*7),(uint32_t)qHead.load())%100)/100.f)),count); }
void SFX_SetVolume(float v){ sfxVolume=Clamp(v,0,1); }
float SFX_Volume(){ return sfxVolume.load(); }

// ---------------------------------------------------------------- mixer (audio thread owns engines)
static Engine ENG[2]; static int curE=0; static float fadeA=1, fadeB=0, fadeRate=1; static bool fading=false; static int playing=-1;
static std::atomic<int> wantCtx{-1}; static std::atomic<float> volume{0.6f}; static std::atomic<bool> audioOk{false};
static AudioStream STREAM{}; static float mixBuf[4096*2];
static void Callback(void* buf,unsigned int frames){
  float* out=(float*)buf; int want=wantCtx.load();
  if(want!=playing&&want>=0){
    float secs= (want==MU_COMBAT||want==MU_BOSS)? 0.8f : (playing==MU_COMBAT||playing==MU_BOSS)? 3.0f : 2.2f;
    if(playing<0){ ENG[curE].Init(want); fadeA=1; fading=false; }
    else { int n=1-curE; ENG[n].Init(want); curE=n; fading=true; fadeB=1; fadeA=0; fadeRate=1.f/(secs*SR); }
    playing=want; }
  if(playing<0){ memset(out,0,frames*2*sizeof(float)); { float sv=sfxVolume.load(); SfxRender(out,(int)frames,sv*sv); } return; }
  float vol=volume.load(); vol=vol*vol;
  unsigned int done=0;
  while(done<frames){ unsigned int n=std::min<unsigned int>(frames-done,4096);
    ENG[curE].Render(out+done*2,(int)n);
    if(fading){ ENG[1-curE].Render(mixBuf,(int)n);
      for(unsigned int i=0;i<n;i++){ fadeA=std::min(1.f,fadeA+fadeRate); fadeB=std::max(0.f,fadeB-fadeRate);
        out[(done+i)*2]=out[(done+i)*2]*fadeA+mixBuf[i*2]*fadeB; out[(done+i)*2+1]=out[(done+i)*2+1]*fadeA+mixBuf[i*2+1]*fadeB; }
      if(fadeB<=0) fading=false; }
    for(unsigned int i=0;i<n*2;i++) out[done*2+i]*=vol;
    done+=n; }
  { float sv=sfxVolume.load(); SfxRender(out,(int)frames,sv*sv); }
  for(unsigned int i=0;i<frames*2;i++) out[i]=Clamp(out[i],-1.f,1.f);
}

void MUS_Init(){
  InitAudioDevice(); if(!IsAudioDeviceReady()) return;
  SetAudioStreamBufferSizeDefault(2048);
  STREAM=LoadAudioStream(SR,32,2); SetAudioStreamCallback(STREAM,Callback); PlayAudioStream(STREAM); audioOk=true;
}
void MUS_Shutdown(){ if(audioOk){ StopAudioStream(STREAM); UnloadAudioStream(STREAM); CloseAudioDevice(); audioOk=false; } }
void MUS_Set(int ctx){ wantCtx=ctx; }
int MUS_Get(){ return wantCtx.load(); }
void MUS_SetVolume(float v){ volume=Clamp(v,0,1); }
float MUS_Volume(){ return volume.load(); }
const char* MUS_Name(int ctx){ return ctx>=0&&ctx<MU_COUNT? SONGS[ctx].name : ""; }
// offline render for testing / checking levels: writes a 16-bit stereo WAV, returns peak and rms
bool MUS_RenderWav(int ctx,float seconds,const char* path,float* peak,float* rms){
  static Engine E; E.Init(ctx); int n=(int)(seconds*SR); vector<float> buf(n*2);
  for(int i=0;i<n;i+=4096) E.Render(buf.data()+i*2,std::min(4096,n-i));
  double s2=0; float pk=0; for(float x:buf){ pk=std::max(pk,fabsf(x)); s2+=x*x; } if(peak) *peak=pk; if(rms) *rms=(float)sqrt(s2/buf.size());
  Wave w{}; w.frameCount=n; w.sampleRate=SR; w.sampleSize=32; w.channels=2; w.data=RL_MALLOC(buf.size()*sizeof(float)); memcpy(w.data,buf.data(),buf.size()*sizeof(float)); WaveFormat(&w,SR,16,2);
  bool ok=ExportWave(w,path); UnloadWave(w); return ok; }

// offline: every sound effect in sequence, 0.9 s apart; prints per-effect peak
bool SFX_RenderWav(const char* path){
  const int per=(int)(0.9f*SR); int n=per*SFX_COUNT; vector<float> buf(n*2,0.f); int quiet=0;
  for(int id=0;id<SFX_COUNT;id++){ SFX_Play(id,1,0,1,3); SfxRender(buf.data()+id*per*2,per,0.64f);
    float pk=0; for(int i=id*per*2;i<(id+1)*per*2;i++) pk=std::max(pk,fabsf(buf[i])); if(pk<0.03f) quiet++; printf("sfx %2d peak %.2f\n",id,pk); }
  for(auto& x:buf) x=Clamp(x,-1,1);
  Wave w{}; w.frameCount=n; w.sampleRate=SR; w.sampleSize=32; w.channels=2; w.data=RL_MALLOC(buf.size()*sizeof(float)); memcpy(w.data,buf.data(),buf.size()*sizeof(float)); WaveFormat(&w,SR,16,2);
  ExportWave(w,path); UnloadWave(w); return quiet==0; }

// offline capture (trailer recording): run the real mixer on the game thread, no audio device needed
void MUS_Capture(float* out,int frames){ Callback(out,(unsigned int)frames); }
void MUS_Reset(){ playing=-1; wantCtx=-1; fading=false; }
bool MUS_SaveWav(const float* stereo,int frames,const char* path){
  Wave w{}; w.frameCount=frames; w.sampleRate=SR; w.sampleSize=32; w.channels=2; w.data=RL_MALLOC((size_t)frames*2*sizeof(float)); memcpy(w.data,stereo,(size_t)frames*2*sizeof(float)); WaveFormat(&w,SR,16,2);
  bool ok=ExportWave(w,path); UnloadWave(w); return ok; }
