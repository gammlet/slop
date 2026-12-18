// VOIDHAUL - detailed characters.
//  * 24x24 body sprites: hand-drawn MATERIAL maps; colour, rim light, shadow and outline are computed,
//    so every race/NPC/enemy variant gets consistent pixel shading from one map.
//  * 48x48 animated portraits: built procedurally every frame (sphere-lit head, dithered bands,
//    hue-shifted shadows) with blinking, breathing, eye movement, lip-sync and comm-screen effects.
#include "core.h"

// ---------------------------------------------------------------- body material maps (24x24)
// . empty  S skin  s skin-shadow  H hair  F fur  E eyes  G glow  W white  K black  C cloth  c cloth-dark
// A armour  M metal  N dark metal  L leather  B boots  P trousers  Y brass/gold  R blood/red  T bone/tusk
// J jade  j dark jade  X Bloom crystal (glows)  Q moss  q dark moss  D bark  O amber sap (glows)
enum PMap{PM_HUMAN,PM_KHARN,PM_SKRIT,PM_VEL,PM_CHASSIS,PM_GORVAK,PM_REAVER,PM_HUSK,PM_STALKER,PM_ADEPT,PM_SAP,PM_DRAGON,PM_COUNT};
static const char* PMAPS[PM_COUNT][24]={
{ // Spireborn: Undertier street jacket, high collar, neon trim
"........................",
"........................",
"..........HHHH..........",
".........HHHHHH.........",
".........HSSSSH.........",
".........SESSES.........",
".........SSSSSS.........",
"........cCSKKSCc........",
"........GcCssCcG........",
"........cCCLLCCc........",
".......cCCCLLGCCc.......",
"......CCCCCLLGCCCC......",
"......CCCCCLLGCCCC......",
"......C.CCCLLGCC.C......",
"......S.CCCCCGCC.S......",
"......S.LLLYYLLL.S......",
"......LLcCCCCCCcLL......",
"........GPPPPPPG........",
".........PPPPPP.........",
".........PP..PP.........",
".........PP..PP.........",
".........PP..PP.........",
"........BBB..BBB........",
"........................"},
{ // Gwantso squid-dwarf: mantle, ink eyes, brass circlet, tentacle beard
"........................",
"........................",
"..........SSSS..........",
".........SSsSSS.........",
"........SSSSSSsS........",
"........SSSSSSSS........",
"........YYYGGYYY........",
"........SKKSSKKS........",
"........SKKSSKKS........",
"........sSSSSSSs........",
".......AHHsHHsHHA.......",
".....AAHCHHCHHCHAA......",
".....AACHCHHCHCHAA......",
".....SSCHCCHCCHCSS......",
".....SSCCHCHCHCCSS......",
".....SS.LLLYYLLL.SS.....",
".....LL.PPPPPPPP.LL.....",
"........PPPPPPPP........",
"........PPP..PPP........",
"........PPP..PPP........",
".......BBBB..BBBB.......",
".......BBBB..BBBB.......",
"........................",
"........................"},
{ // Paleborn: escaped rat-thrall with Bloom crystals
"........................",
"..........X.............",
"..........XX..X.........",
"........FFXX.XFF........",
".......FSSF..FSSF.......",
".......FSSFFFFSSF.......",
"........FFFFFFFF........",
"........FEFFFFEF........",
"........FFFFFFFF........",
".........FFSSFF.........",
"..........FKKF..........",
".......XXYYYYYY.........",
"......XXcCCCCCCc........",
".......FcCCLLCCcFX......",
".......F.CCLLCC.F.......",
".......F.LLYYLL.F.......",
".......SS.PPPP.SS.......",
".........PPPPPP.........",
".........PP..PP.....FF..",
".........PP..PP....F....",
".........FF..FF...F.....",
"........FFF..FFFFF......",
"........................",
"........................"},
{ // Akma half-Elf: long pointed ears, luminous eyes, white robe with gold trim, panel in the wearer's colour
"........................",
"..........HHHH..........",
".........HHHHHH.........",
"......S..HYYYYH..S......",
".......SSHSGSSHSS.......",
".........SESSES.........",
".........HSSSSH.........",
".........HSKKSH.........",
".........H.SS.H.........",
"........WWYCCYWW........",
".......WWWWCCWWWW.......",
".......YWWWCCWWWY.......",
".......WWWWCCWWWW.......",
".......W.WWCCWW.W.......",
".......J.YYYYYY.J.......",
".......S.WWCCWW.S.......",
"........WWWCCWWW........",
"........WWWCCWWW........",
"........WWWCCWWW........",
"........WWWCCWWW........",
"........YYY..YYY........",
".........WW..WW.........",
".........YY..YY.........",
"........................"},
{ // Castrani: ancestral Imperial armour, sealed face-helm, overgrown with moss and vines
"........................",
"...........QQ...........",
".........QQYMMM.........",
".........MMMMMQ.........",
".........YYYYYY.........",
".........MEMMEM.........",
".........MMNNMM.........",
"..........MKKM..........",
"...........NN...........",
".......QQcCCCCcMM.......",
"......MQQCCCCCCMMM......",
"......NMMCCYYCCMQN......",
"......Q.MCCCCQCM.N......",
"......N.NCCQCCCN.Q......",
"......M.NNQYYNNN.M......",
".....MM..MMMMMM..MM.....",
".........MNNNNM.........",
".........QN..NM.........",
".........MQ..NM.........",
".........NN..NQ.........",
".........MN..NM.........",
"........NMM..MMN........",
"........NNN..NNN........",
"........................"},
{ // Legionary: crested galea, lorica segmentata, red cape and sash
"........................",
"...........RR...........",
"..........RRRR..........",
".........MMRRMM.........",
"........MMMMMMMM........",
"........YYYYYYYY........",
"........MSESSESM........",
"........MSSSSSSM........",
".........MSKKSM.........",
".......RAAsSSsAAR.......",
"......RAAAMMMMAAAR......",
".....RAAANNNNNNAAAR.....",
".....RSSMMMMMMMMSSR.....",
".....RSSNNNNNNNNSSR.....",
".....RSSMMMMMMMMSSR.....",
".....RSSRRRRRRRRSSR.....",
".....RLLCLCLCLCLCLR.....",
"......R.CCCCCCCC.R......",
"........SSS..SSS........",
"........MMS..SMM........",
"........MMS..SMM........",
".......LLLL..LLLL.......",
".......LLLL..LLLL.......",
"........................"},
{ // Triad gangster: top-knot, cloth mask with neon stripe, red-and-black street jacket
"........................",
"...........HH...........",
"..........HHHH..........",
".........HHHHHH.........",
".........HSSSSH.........",
".........SESSES.........",
".........KKKKKK.........",
".........KGGGGK.........",
"........NCKKKKCN........",
"........CCCNNCCC........",
".......CCCCNNCCCC.......",
"......CCCCCNNCCCCC......",
"......S.CCCNNCCC.S......",
"......S.CCCNNCCC.S......",
"......K.GNNYYNNG.K......",
"......S.NNNNNNNN.S......",
"........GPPPPPPG........",
".........PPPPPP.........",
".........PP..PP.........",
".........PP..PP.........",
".........PP..PP.........",
"........BBB..BBB........",
"........BBB..BBB........",
"........................"},
{ // Bloomed: magic-soaked human, crystals bursting out
"........................",
"...........X............",
"..........XX.X..........",
"..........HXHX..........",
".........HSSSH..........",
"........SSESSX..........",
"........SSSSSS..........",
"........SKWKWS..........",
".........SSSS...........",
".......XXcCCCCc.........",
"......XXcCCCCCCc........",
"......SCCRCCCCCSX.......",
".....SS.CCCCRCC.SX......",
"...XS..CCCCCCC..S.......",
"....SS..cCCcCCc...S.....",
"........PPPPPPP...SS....",
"........PPP.PPP.........",
"........PPP..PP.........",
".......PPP...PP.........",
".......PP....PP.........",
".......SS....PP.........",
"......SSS...BBB.........",
"........................",
"........................"},
{ // Glasshound: sleek eyeless glass beast (side view)
"........................",
"........................",
"........................",
"........................",
"........................",
"........................",
"..........X..X..........",
".........XX.XX.X...SS...",
"X.......SSSSSSSSS.SSSSS.",
".X....SSSSSSSSSSSSSSSSSS",
"..XSSSSGSGSGSSSSSSSsSKK.",
"....SSSGSGSGSSSSS..ss...",
".....sSSSSSSSSSSs.......",
".....sSs......sSs.......",
".....sS........sS.......",
"....sS.........sS.......",
"....sS........sS........",
"...sS.........sS........",
"...SS.........SS........",
"........................",
"........................",
"........................",
"........................",
"........................"},
{ // Unmade Adept: robed alchemist, crystal crown, floating motes
"..........X..X..........",
".........XX.XX.X........",
"........G.YYYYY.........",
".........cSSSSc.........",
".........cGSSGc.........",
".........cSSSSc.........",
"....G.....SKKS.....G....",
".........cCSSCc.........",
"........cCCCCCCc........",
".......cCCCYYCCCc.......",
"......cCCCCYYCCCCc......",
"......S.CCCYYCCC.S...G..",
"......G.CCCYYCCC.S......",
"........CCYYYYCC........",
"........CCCYYCCC........",
"...G...cCCCYYCCCc.......",
".......cCCCYYCCCc.......",
"......cCCCCYYCCCCc......",
"......cCCCCYYCCCCc......",
".....cCCCCCYYCCCCCc.....",
".....XcCCCCYYCCCCcX.....",
".....YYYYYYYYYYYYYY.....",
"........................",
"........................"},
{ // Sapspitter: bark-skinned wood-bloom with glowing sap sacs
"........................",
"........D.....D.........",
".........D...D..........",
"..........DDDQ..........",
".........DDDDDD.........",
".........DODDOD.........",
".........DDDDDD.........",
".........DKOOKD.........",
"......OO..DOKD..........",
".....OOODDDDDDDDQ.......",
".....OODDDDDDDDDQQ......",
"......DD.DDDDDD.DD......",
".....DD..DDODDD..DD.....",
".....D...DDDDDD...D.....",
"....DD....DDDD....DD....",
"....D.....DDDD.....D....",
"..........DDDD..........",
".........DD..DD.........",
".........DD..DD.........",
"........DD....DD........",
"........DD....DD........",
".......DDD....DDD.......",
"........................",
"........................"},
{ // Triad Dragonhead: stolen Akma war-plate, war-crown, red cape
"........................",
"........W......W........",
".........W.YY.W.........",
".........YYGGYY.........",
".........HSSSSH.........",
".........SESSES.........",
".........SSSSSS.........",
"..........SKKS..........",
".......R...SS...R.......",
"......RWWYWWWWYWWR......",
".....RWWWWWWWWWWWWR.....",
".....RYWWWWGGWWWWYR.....",
".....RSWWWWWWWWWWSR.....",
".....RS.RRWWWWRR.SR.....",
".....RY.WWRRRRWW.YR.....",
".....RY.YYYYYYYY.YR.....",
"......R.RWRWRWRW.R......",
".........PPPPPP.........",
".........PPPPPP.........",
".........PP..PP.........",
".........PP..PP.........",
"........WWW..WWW........",
"........BBB..BBB........",
"........................"},
};

struct Look{ int map; Color skin,hair,eye,glow,cloth; bool mask; };
static Look LOOKS[LK_COUNT];
static Texture2D PTEX;
constexpr int PS=24;

static Color Add(Color c,int d){ auto f=[&](int v){ return (unsigned char)std::max(0,std::min(255,v+d)); }; return {f(c.r),f(c.g),f(c.b),c.a}; }
static Color Mul(Color c,float k){ auto f=[&](int v){ return (unsigned char)std::max(0.f,std::min(255.f,v*k)); }; return {f(c.r),f(c.g),f(c.b),c.a}; }
static Color MixC(Color a,Color b,float t){ return {(unsigned char)(a.r+(b.r-a.r)*t),(unsigned char)(a.g+(b.g-a.g)*t),(unsigned char)(a.b+(b.b-a.b)*t),(unsigned char)(a.a+(b.a-a.a)*t)}; }

static Color MatColor(char m,const Look& L,bool& masked,bool& flat){
  masked=false; flat=false;
  switch(m){
    case 'S': return L.skin; case 's': return Mul(L.skin,0.78f); case 'H': case 'F': return L.hair;
    case 'E': flat=true; return L.eye; case 'G': flat=true; return L.glow; case 'W': return {226,222,210,255};
    case 'K': flat=true; return {22,16,22,255};
    case 'C': if(L.mask){ masked=true; return {205,205,205,255}; } return L.cloth;
    case 'c': if(L.mask){ masked=true; return {150,150,150,255}; } return Mul(L.cloth,0.72f);
    case 'A': return {76,80,92,255}; case 'M': return {152,158,170,255}; case 'N': return {46,50,60,255};
    case 'L': return {116,80,54,255}; case 'B': return {46,42,44,255}; case 'P': return {60,62,72,255};
    case 'Y': return {216,178,66,255}; case 'R': return {150,34,30,255}; case 'T': return {232,220,188,255};
    case 'J': return {72,168,128,255}; case 'j': return {38,104,82,255}; case 'Q': return {86,134,54,255}; case 'q': return {56,94,38,255};
    case 'D': return {104,76,52,255};
    case 'X': flat=true; return {160,236,255,255}; case 'O': flat=true; return {255,180,60,255};
  }
  return {0,0,0,0};
}

static void BuildLook(Image& img,int id){
  const Look& L=LOOKS[id]; const char* const* mp=PMAPS[L.map];
  auto at=[&](int x,int y)->char{ if(x<0||y<0||x>=PS||y>=PS) return '.'; const char* r=mp[y]; return x<(int)strlen(r)?r[x]:'.'; };
  int bottom=0; for(int y=0;y<PS;y++) for(int x=0;x<PS;x++) if(at(x,y)!='.') bottom=y;
  int sh=22-bottom; // feet always on row 22
  int ox=id*PS;
  for(int y=0;y<PS;y++) for(int x=0;x<PS;x++){
    char m=at(x,y); int ty=y+sh; if(ty<0||ty>=PS) continue;
    if(m=='.'){ // outline: empty pixel touching the silhouette
      if(at(x-1,y)!='.'||at(x+1,y)!='.'||at(x,y-1)!='.'||at(x,y+1)!='.') ImageDrawPixel(&img,ox+x,ty,{16,12,20,255});
      continue; }
    bool masked,flat; Color c=MatColor(m,L,masked,flat);
    int d=0;
    if(!flat){
      if(at(x,y-1)=='.') d+=24; else if(at(x,y-1)!=m) d+=6;
      if(at(x-1,y)=='.') d+=10;
      if(at(x+1,y)=='.') d-=16;
      if(at(x,y+1)=='.') d-=22; else if(at(x,y+1)!=m) d-=10;
      d+=(int)(8-y*0.6f)+(int)((11-x)*0.6f);
    } else if(m=='E'||m=='G'||m=='X'||m=='O') d=10;
    Color col= masked? Add({205,205,205,255},(int)(d*1.4f)) : Add(c,d);
    if(masked) col=m=='c'? Add({150,150,150,255},(int)(d*1.4f)) : col;
    ImageDrawPixel(&img,ox+x,ty,col);
    if(masked) ImageDrawPixel(&img,ox+x,PS+ty,col);
  }
}

void BuildPeople(){
  auto K=[&](int id,int map,Color skin,Color hair,Color eye,Color glow,Color cloth,bool mask){ LOOKS[id]={map,skin,hair,eye,glow,cloth,mask}; };
  Color none{0,0,0,0};
  K(LK_DRIFT,PM_HUMAN,{208,154,122,255},{40,34,40,255},{40,52,80,255},{255,70,170,255},none,true);        // Spireborn
  K(LK_KHARN,PM_KHARN,{82,142,150,255},{60,104,124,255},{12,10,20,255},{110,190,255,255},none,true);         // Gwantso
  K(LK_SKRIT,PM_SKRIT,{214,142,144,255},{178,172,170,255},{230,40,40,255},{150,236,255,255},none,true);      // Paleborn
  K(LK_VEL,PM_VEL,{236,230,228,255},{232,236,246,255},{130,255,200,255},{120,240,190,255},none,true);        // Akma
  K(LK_CHASSIS,PM_CHASSIS,{150,150,132,255},none,{255,190,90,255},{255,190,90,255},none,true);               // Castrani
  K(LK_GORVAK,PM_GORVAK,{196,142,108,255},{50,40,34,255},{60,50,40,255},none,none,true);                     // Legionary
  K(LK_THUG,PM_REAVER,{214,170,132,255},{24,22,26,255},none,{255,50,70,255},{168,28,34,255},false);          // Triad Enforcer
  K(LK_GUNNER,PM_REAVER,{196,150,116,255},{20,20,24,255},none,{255,60,60,255},{40,36,42,255},false);         // Triad Gunner
  K(LK_SCATTER,PM_REAVER,{220,176,140,255},{30,26,26,255},none,{255,120,60,255},{120,20,26,255},false);      // Triad Shotgunner
  K(LK_PYRO,PM_REAVER,{180,130,100,255},{40,30,24,255},none,{255,160,50,255},{110,40,28,255},false);         // Lantern Burner
  K(LK_CHIEF,PM_DRAGON,{206,160,124,255},{20,18,22,255},{40,30,30,255},{130,255,200,255},{160,24,28,255},false); // Triad Dragonhead
  K(LK_HUSK,PM_HUSK,{150,152,164,255},{60,62,70,255},{170,240,255,255},{150,236,255,255},{96,92,84,255},false); // Bloomed
  K(LK_SPITTER,PM_SAP,{112,84,58,255},{80,112,50,255},{255,190,60,255},{255,176,50,255},{112,84,58,255},false); // Sapspitter
  K(LK_WRETCH,PM_ADEPT,{176,170,184,255},{70,60,90,255},{230,200,255,255},{200,150,255,255},{76,44,100,255},false); // Unmade Adept
  K(LK_STALKER,PM_STALKER,{186,222,238,255},none,none,{140,230,255,255},none,false);                         // Glasshound
  K(LK_YSOLDE,PM_VEL,{234,228,226,255},{34,38,52,255},{130,255,200,255},{120,240,190,255},{52,128,108,255},false);
  K(LK_RIVET,PM_CHASSIS,{176,150,104,255},none,{255,190,80,255},{255,190,80,255},{150,110,60,255},false);
  K(LK_DOC,PM_HUMAN,{200,150,120,255},{170,170,176,255},{40,60,60,255},{90,230,255,255},{206,210,214,255},false);
  K(LK_SQUEAK,PM_SKRIT,{220,150,150,255},{168,150,136,255},{30,20,20,255},{150,236,255,255},{110,80,58,255},false);
  K(LK_BRANNOC,PM_GORVAK,{176,124,96,255},{120,110,100,255},{60,50,40,255},none,{110,48,40,255},false);
  K(LK_DUNNA,PM_KHARN,{96,132,156,255},{150,128,176,255},{12,10,20,255},{255,210,120,255},{120,60,120,255},false);
  Color jump{214,120,40,255};
  K(LK_SURV0,PM_HUMAN,{180,130,100,255},{40,32,30,255},{50,40,30,255},{90,230,255,255},jump,false);
  K(LK_SURV1,PM_KHARN,{86,140,148,255},{60,100,118,255},{12,10,20,255},{110,190,255,255},jump,false);
  K(LK_SURV2,PM_SKRIT,{214,142,144,255},{170,162,158,255},{30,20,20,255},{150,236,255,255},jump,false);
  K(LK_SURV3,PM_VEL,{230,226,224,255},{220,226,236,255},{130,255,200,255},{120,240,190,255},jump,false);
  K(LK_SURV4,PM_GORVAK,{190,136,104,255},{60,46,36,255},{60,50,40,255},none,jump,false);
  Image img=GenImageColor(LK_COUNT*PS,PS*2,BLANK);
  for(int i=0;i<LK_COUNT;i++) BuildLook(img,i);
  PTEX=LoadTextureFromImage(img); SetTextureFilter(PTEX,TEXTURE_FILTER_POINT); UnloadImage(img);
}

int RaceLook(int race){ static const int L[6]={LK_DRIFT,LK_KHARN,LK_SKRIT,LK_VEL,LK_CHASSIS,LK_GORVAK}; return (race>=0&&race<6)?L[race]:LK_DRIFT; }
int EnemyLook(int def){
  switch(def){ case E_HUSK: return LK_HUSK; case E_SPITTER: return LK_SPITTER; case E_STALKER: return LK_STALKER; case E_WRETCH: return LK_WRETCH;
    case E_THUG: return LK_THUG; case E_GUNNER: return LK_GUNNER; case E_SCATTER: return LK_SCATTER; case E_PYRO: return LK_PYRO; case E_CHIEF: return LK_CHIEF; }
  return -1;
}
int SurvivorLook(uint32_t seed){ return LK_SURV0+(int)(seed%5); }
bool LookMasked(int look){ return look>=0&&look<LK_COUNT&&LOOKS[look].mask; }

// x,y = top-left of the 24x24 cell. breath lifts the upper body by one pixel (it stretches, like a breath).
void DrawPerson(int look,float x,float y,Color maskCol,bool flip,float scale,int breath,Color tint){
  if(look<0||look>=LK_COUNT) return;
  x=floorf(x); y=floorf(y); float sx=(float)(look*PS);
  auto part=[&](float row,float rows,float dy,bool mask){
    Rectangle src{sx,(mask?PS:0)+row,flip?-(float)PS:(float)PS,rows};
    Color c= mask? Color{(unsigned char)(maskCol.r*tint.r/255),(unsigned char)(maskCol.g*tint.g/255),(unsigned char)(maskCol.b*tint.b/255),tint.a} : tint;
    DrawTexturePro(PTEX,src,{x,y+(row+dy)*scale,PS*scale,rows*scale},{0,0},0,c); };
  bool m=LOOKS[look].mask;
  if(breath<=0){ part(0,PS,0,false); if(m) part(0,PS,0,true); return; }
  part(12,12,0,false); if(m) part(12,12,0,true);
  part(0,13,-(float)breath,false); if(m) part(0,13,-(float)breath,true);
}

// ---------------------------------------------------------------- portraits (48x48, procedural, animated)
namespace {
constexpr int PW=48;
struct Canvas{ Color p[PW*PW];
  void clear(){ for(auto& c:p) c={0,0,0,0}; }
  void set(int x,int y,Color c){ if(x>=0&&y>=0&&x<PW&&y<PW) p[y*PW+x]=c; }
  Color get(int x,int y) const { return (x<0||y<0||x>=PW||y>=PW)?Color{0,0,0,0}:p[y*PW+x]; }
  bool has(int x,int y) const { return get(x,y).a>0; }
  void outline(Color oc){ static Color tmp[PW*PW]; for(int i=0;i<PW*PW;i++) tmp[i]=p[i];
    for(int y=0;y<PW;y++) for(int x=0;x<PW;x++){ if(tmp[y*PW+x].a) continue;
      auto f=[&](int a,int b){ return a>=0&&b>=0&&a<PW&&b<PW&&tmp[b*PW+a].a; };
      if(f(x-1,y)||f(x+1,y)||f(x,y-1)||f(x,y+1)) p[y*PW+x]=oc; } }
};
const int BAYER[4][4]={{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
float H(uint32_t a,uint32_t b=0){ uint32_t h=a*374761393u+b*668265263u; h=(h^(h>>13))*1274126177u; return ((h^(h>>16))&0xffff)/65535.f; }
// 4 tone bands with ordered dithering; shadows lean cool, highlights lean warm
Color Lit(Color base,float k,int x,int y){
  float v=k*3.2f+(BAYER[y&3][x&3]/16.f-0.5f)*0.45f; int b=std::max(0,std::min(3,(int)floorf(v)));
  static const float mul[4]={0.50f,0.72f,0.95f,1.15f};
  Color c=Mul(base,mul[b]);
  if(b==0) c=MixC(c,{34,26,64,255},0.28f); if(b==1) c=MixC(c,{40,34,70,255},0.10f); if(b==3) c=MixC(c,{255,236,206,255},0.12f);
  c.a=255; return c;
}
float Sphere(float nx,float ny){ float nz=sqrtf(std::max(0.f,1-nx*nx-ny*ny)); float l=-0.48f*nx-0.52f*ny+0.70f*nz; return std::max(0.f,std::min(1.f,l*0.95f+0.12f)); }

enum Role{RO_PILOT,RO_MECH,RO_DOC,RO_RAT,RO_QM,RO_TRADER,RO_SURV};
struct PDef{ int kind; int role; Color skin,hair,eye,glow,cloth,cloth2,bg; uint32_t seed; };

PDef MakeDef(int npc,uint32_t seed){
  PDef d{}; d.seed=seed+npc*7919;
  switch(npc){
    case NPC_YSOLDE: d={3,RO_PILOT,{234,228,226,255},{34,38,52,255},{60,210,160,255},{120,240,190,255},{222,224,218,255},{52,128,108,255},{10,30,28,255},d.seed}; break;
    case NPC_RIVET: d={4,RO_MECH,{176,150,104,255},{0,0,0,0},{255,190,80,255},{255,190,80,255},{150,140,112,255},{60,60,64,255},{16,26,14,255},d.seed}; break;
    case NPC_DOC: d={0,RO_DOC,{204,152,122,255},{176,176,182,255},{50,80,80,255},{90,230,255,255},{214,218,222,255},{70,120,140,255},{12,30,26,255},d.seed}; break;
    case NPC_SQUEAK: d={2,RO_RAT,{176,160,148,255},{176,160,148,255},{24,16,16,255},{150,236,255,255},{110,80,58,255},{150,60,40,255},{30,20,16,255},d.seed}; break;
    case NPC_BRANNOC: d={5,RO_QM,{184,130,100,255},{120,112,104,255},{60,50,40,255},{0,0,0,0},{170,174,182,255},{168,30,32,255},{30,16,40,255},d.seed}; break;
    case NPC_DUNNA: d={1,RO_TRADER,{96,138,160,255},{156,130,184,255},{12,10,20,255},{255,210,120,255},{120,60,120,255},{200,150,60,255},{30,14,30,255},d.seed}; break;
    default: { static const int kinds[5]={0,1,2,3,5}; int k=kinds[seed%5];
      static const Color skins[5]={{186,134,104,255},{84,140,148,255},{176,164,156,255},{232,226,224,255},{190,136,104,255}};
      static const Color hairs[5]={{50,36,30,255},{60,104,124,255},{176,164,156,255},{220,226,236,255},{60,46,36,255}};
      int s=(int)(seed%5);
      d={k,RO_SURV,skins[s],hairs[s],{60,50,40,255},{150,140,255,255},{214,120,40,255},{90,90,96,255},{28,20,14,255},d.seed};
      if(k==3){ d.eye={60,210,160,255}; d.glow={120,240,190,255}; } if(k==2){ d.eye={20,14,14,255}; d.glow={150,236,255,255}; } if(k==1) d.eye={12,10,20,255}; if(k==5) d.eye={60,50,40,255}; if(k==0) d.glow={255,70,170,255};
    }
  }
  return d;
}

void DrawBody(Canvas& B,const PDef& d,float t){
  // neck
  float nw= d.kind==5? 8.5f : d.kind==1? 6.5f : 5.f;
  for(int y=26;y<38;y++) for(int x=0;x<PW;x++){ float dx=x+0.5f-24; if(fabsf(dx)>nw) continue; float nx=dx/(nw+1); B.set(x,y,Lit(d.kind==4?Color{120,124,134,255}:d.skin,Sphere(nx,0.2f)*0.8f,x,y)); }
  // shoulders + torso
  for(int y=32;y<PW;y++){
    float hw= y<38? 11.f+(y-32)*2.3f : 23.f;
    hw=std::min(hw,23.f);
    for(int x=0;x<PW;x++){ float dx=x+0.5f-24; if(fabsf(dx)>hw) continue;
      float nx=dx/(hw+1.5f), ny= y<37? -0.45f : 0.1f+(y-38)*0.03f;
      Color base=d.cloth;
      // V neckline + lapels
      float vn=4.6f-(y-32)*0.75f; float lap=fabsf(fabsf(dx)-(3.8f+(y-32)*0.55f));
      if(fabsf(dx)<vn&&y<38){ base= d.role==RO_MECH? Color{60,62,70,255} : d.skin; }
      else if(lap<0.9f&&y<44&&d.role!=RO_MECH) base=d.cloth2;
      B.set(x,y,Lit(base,Sphere(nx*0.9f,ny),x,y));
    } }
  auto px=[&](int x,int y,Color c,float k=0.8f){ B.set(x,y,Lit(c,k,x,y)); };
  if(d.kind==0) for(int y=27;y<35;y++) for(int x=0;x<PW;x++){ float dx=fabsf(x+0.5f-24); float in=nw-0.5f+(y-27)*0.35f; // high street collar
    if(dx>in&&dx<in+2.6f){ px(x,y,d.cloth2.a?d.cloth2:Mul(d.cloth,0.7f),dx<in+1.3f?0.45f:0.8f); if(y==27&&d.glow.a) B.set(x,y,d.glow); } }
  auto crys=[&](int x,int y,int h){ for(int i=0;i<h;i++){ B.set(x,y-i,MixC({120,220,250,255},WHITE,i*0.12f)); if(i<h-1) B.set(x+1,y-i,{90,180,220,255}); } };
  switch(d.role){
    case RO_PILOT: for(int i=0;i<4;i++){ px(9+i,39,{220,180,70,255},0.9f); px(35+i,39,{220,180,70,255},0.9f); }
      for(int y=41;y<44;y++) for(int x=30;x<33;x++) B.set(x,y,MixC(d.glow,WHITE,0.2f*(0.5f+0.5f*sinf(t*3)))); break;
    case RO_MECH: for(int y=35;y<48;y+=4) for(int x=4;x<44;x++) if(B.has(x,y)&&fabsf(x-24.f)>5) px(x,y,{150,110,56,255},0.6f);       // lorica plates, bronze edges
      for(int i=0;i<40;i++){ int x=(int)(4+H(d.seed,i+300)*40), y=(int)(33+H(d.seed,i+340)*14); float m=fabsf(x-12.f)+fabsf(y-37.f)*1.5f; if(B.has(x,y)&&(m<9||(x>34&&y<38))) px(x,y,i%3?Color{86,134,54,255}:Color{56,94,38,255},0.6f+0.3f*H(d.seed,i)); } // moss
      for(int i=0;i<22;i++){ int x=30+i/2, y=46-i; if(B.has(x,y)) px(x,y,{64,104,44,255},0.7f); if(i%5==2&&B.has(x+1,y)) px(x+1,y,{110,160,62,255},0.9f); } // vine
      { float g=0.5f+0.5f*sinf(t*4); for(int y=44;y<48;y++) for(int x=22;x<27;x++) B.set(x,y,MixC(d.glow,WHITE,g*0.5f)); } break;
    case RO_DOC: for(int y=40;y<46;y++) for(int x=31;x<36;x++) if((x==33)||(y==42||y==43)) B.set(x,y,{190,40,40,255});
      for(int i=0;i<14;i++){ float a=3.14f*i/13; int x=(int)(24+cosf(a)*8), y=(int)(33+sinf(a)*6); B.set(x,y,{40,44,50,255}); }
      B.set(17,39,{150,156,170,255}); B.set(17,40,{150,156,170,255}); break;
    case RO_RAT: crys(8,36,4); crys(11,35,3); crys(38,37,3);
      for(int x=19;x<29;x++){ B.set(x,35,{220,180,60,255}); B.set(x,36,{150,110,40,255}); } B.set(24,37,{230,200,100,255}); B.set(24,38,{180,140,60,255});
      for(int y=41;y<45;y++) for(int x=12;x<16;x++) px(x,y,d.cloth2,0.7f); for(int y=43;y<47;y++) for(int x=32;x<36;x++) px(x,y,{70,90,110,255},0.6f); break;
    case RO_QM: for(int y=38;y<48;y+=3) for(int x=0;x<PW;x++) if(B.has(x,y)&&fabsf(x-24.f)<17) px(x,y,{110,114,124,255},0.5f);           // lorica bands
      for(int y=32;y<48;y++) for(int x=0;x<PW;x++){ float dx=fabsf(x+0.5f-24); if(B.has(x,y)&&dx>19) px(x,y,d.cloth2,0.4f+0.3f*(x<24)); }  // red cape at the edges
      for(int s=-1;s<=1;s+=2) for(int l=2;l>=0;l--) for(int y=31;y<44;y++) for(int x=0;x<PW;x++){ float ex=(x+0.5f-(24+s*(14+l*2.5f)))/(7.f-l*0.6f), ey=(y+0.5f-(35+l*2.6f))/(3.6f-l*0.3f);
        if(ex*ex+ey*ey<=1) B.set(x,y,Lit(l%2?Color{150,154,164,255}:Color{186,190,198,255},Sphere(ex,ey),x,y)); }                 // segmented pauldrons
      for(int x=10;x<38;x++) for(int y=44;y<46;y++) if(B.has(x,y)) px(x,y,d.cloth2,0.75f-0.2f*(y-44));                      // red sash
      px(24,44,{220,180,70,255},0.9f); break;
    case RO_TRADER: for(int y=34;y<42;y++) for(int x=0;x<PW;x++) if(B.has(x,y)&&fabsf(x-24.f)>4) px(x,y,{150,70,40,255},Sphere((x-24)/22.f,-0.3f));
      for(int i=0;i<9;i++){ float a=0.5f+2.14f*i/8; B.set((int)(24+cosf(a)*9),(int)(36+sinf(a)*5),i%2?Color{240,200,90,255}:Color{80,200,190,255}); } break;
    case RO_SURV: for(int i=0;i<10;i++){ int x=(int)(6+H(d.seed,i)*36), y=(int)(37+H(d.seed,i+40)*10); if(B.has(x,y)) B.set(x,y,i<3?Color{110,24,24,255}:Color{60,40,24,255}); }
      for(int y=38;y<46;y++) B.set(14,y,{40,30,20,255}); break;
  }
  B.outline({12,8,16,255});
}

void DrawHead(Canvas& Hc,const PDef& d,float t,bool talking){
  const float RX[6]={7.6f,9.4f,7.6f,6.8f,8.6f,8.0f}, RY[6]={9.6f,10.6f,8.2f,11.f,9.6f,9.6f}, CY[6]={20.f,19.f,22.f,19.f,20.f,21.f};
  int k=d.kind; float cx=24, cy=CY[k], rx=RX[k], ry=RY[k];
  float blinkT=fmodf(t+H(d.seed)*5,4.2f+H(d.seed,1)); bool blink=blinkT<0.14f;
  int look= (int)floorf(H(d.seed,(uint32_t)(t/2.7f))*3)-1;
  float tk=fmodf(t*9.5f,1.f); int mouth= talking? (H(d.seed,(uint32_t)(t*9.5f))<0.25f?0:(tk<0.5f?2:1)) : 0;
  auto inHead=[&](float x,float y)->bool{ float ex=(x+0.5f-cx)/rx, ey=(y+0.5f-cy)/ry;
    if(k==4) return powf(fabsf(ex),3.2f)+powf(fabsf(ey),3.2f)<=1;
    if(ey>0.35f&&(k==0||k==3)) ex*=1+(ey-0.35f)*0.55f;
    if(ey>0.2f&&k==2) ex*=1+(ey-0.2f)*0.35f;
    return ex*ex+ey*ey<=1; };
  auto litAt=[&](int x,int y,Color c,float bias=0){ float ex=(x+0.5f-cx)/rx, ey=(y+0.5f-cy)/ry; Hc.set(x,y,Lit(c,std::min(1.f,Sphere(ex*0.95f,ey*0.95f)+bias),x,y)); };
  // ears (behind head)
    if(k==3) for(int s=-1;s<=1;s+=2) for(int y=0;y<PW;y++) for(int x=0;x<PW;x++){ // long pointed half-Elf ears
    float bx=cx+s*(rx-0.5f), by=cy+0.5f, tx=cx+s*(rx+8.5f), ty=cy-8.f; float ax=tx-bx, ay=ty-by, L=sqrtf(ax*ax+ay*ay); ax/=L; ay/=L;
    float qx=x+0.5f-bx, qy=y+0.5f-by; float u=(qx*ax+qy*ay)/L, v=fabsf(-qx*ay+qy*ax); if(u<0||u>1) continue; float hw=2.6f*(1-u)+0.3f;
    if(v<hw) Hc.set(x,y,Lit(v<hw*0.45f&&u<0.7f?Mul(d.skin,0.8f):d.skin,0.35f+0.35f*(s<0)+0.2f*(1-u),x,y)); }
  if(k==0) for(int s=-1;s<=1;s+=2) for(int y=0;y<PW;y++) for(int x=0;x<PW;x++){
    float ecx=cx+s*(rx+0.3f), ecy=cy+1, erx=1.8f, ery=2.8f; if(k==5){ ecx=cx+s*(rx+1); ecy=cy-1; ery=2.f; } if(k==3){ ery=3.5f; erx=1.4f; ecy=cy-1; }
    float ex=(x+0.5f-ecx)/erx, ey=(y+0.5f-ecy)/ery; if(k==5&&y<ecy) ex*=1+(ecy-y)*0.25f;
    if(ex*ex+ey*ey<=1) Hc.set(x,y,Lit(d.skin,0.35f+0.3f*(s<0),x,y)); }
  if(k==2) for(int s=-1;s<=1;s+=2){ float twitch= (H(d.seed,(uint32_t)(t*1.3f)+s*99)<0.15f)?1.f:0.f;
    for(int y=0;y<PW;y++) for(int x=0;x<PW;x++){ float ecx=cx+s*8.5f, ecy=cy-8+twitch; float dd=hypotf(x+0.5f-ecx,y+0.5f-ecy);
      if(dd<5.f) Hc.set(x,y,Lit(d.hair,0.4f+0.25f*(s<0),x,y)); if(dd<3.f) Hc.set(x,y,Lit({220,150,150,255},0.5f,x,y)); } }
  // head
  for(int y=0;y<PW;y++) for(int x=0;x<PW;x++) if(inHead((float)x,(float)y)) litAt(x,y,d.skin);
  // ---- hair / headgear
  switch(k){
    case 0: for(int y=0;y<PW;y++) for(int x=0;x<PW;x++) if(inHead((float)x,(float)y)){ float ex=(x+0.5f-cx)/rx, ey=(y+0.5f-cy)/ry;
        float line= d.role==RO_DOC? -0.5f+0.06f*sinf(x*1.7f) : -0.32f+0.14f*H(d.seed,x);
        if(ey<line||(fabsf(ex)>0.86f&&ey<0.05f)) litAt(x,y,d.hair,0.05f); }
      if(d.role==RO_SURV) for(int i=0;i<6;i++){ int x=(int)(cx-6+i*2.3f); Hc.set(x,(int)(cy-ry),Lit(d.hair,0.7f,x,0)); } break;
    case 1: // Gwantso: mantle spots, brass circlet with an anti-magic lens (trader: head-wrap above it)
      for(int i=0;i<6;i++){ int x=(int)(cx-6+H(d.seed,i+50)*12), y=(int)(cy-ry+2+H(d.seed,i+60)*5); if(inHead((float)x,(float)y)){ litAt(x,y,Mul(d.skin,0.72f)); litAt(x+1,y,Mul(d.skin,0.72f)); } }
      for(int y=0;y<PW;y++) for(int x=0;x<PW;x++) if(inHead((float)x,(float)y)){ float ey=(y+0.5f-cy)/ry;
        if(d.role==RO_TRADER&&ey<-0.45f) litAt(x,y,{120,60,120,255},0.1f);
        if(fabsf(ey+0.33f)<0.07f) litAt(x,y,{200,160,70,255},0.15f); }
      if(d.role==RO_TRADER){ for(int i=0;i<7;i++) Hc.set((int)(cx-6+i*2),(int)(cy-ry*0.62f),i%2?Color{240,200,90,255}:Color{80,200,190,255}); }
      else { float fl=0.75f+0.25f*sinf(t*3); for(int y=-1;y<=0;y++) for(int x=-1;x<=0;x++) Hc.set((int)cx+x,(int)(cy-ry*0.33f)+y,MixC({110,190,255,255},WHITE,fl*0.4f)); }
      break;
    case 2: for(int y=0;y<PW;y++) for(int x=0;x<PW;x++){ float ex=(x+0.5f-cx)/4.6f, ey=(y+0.5f-(cy+4.5f))/3.4f; if(ex*ex+ey*ey<=1) litAt(x,y,MixC(d.skin,WHITE,0.28f),0.1f); }
      break;
    case 3: for(int y=0;y<PW;y++) for(int x=0;x<PW;x++){ float ex=(x+0.5f-cx)/(rx+2.6f), ey=(y+0.5f-(cy+1))/(ry+1.6f); bool in=inHead((float)x,(float)y);
        float hx=(x+0.5f-cx)/rx, hy=(y+0.5f-cy)/ry;
        bool cap= in&&(hy<-0.42f+0.1f*sinf(x*0.9f)||(fabsf(hx)>0.78f&&hy<0.2f));
        bool fall= !in&&y>cy-ry&&y<cy+ry+8&&fabsf(x+0.5f-cx)<rx+3.f&&fabsf(x+0.5f-cx)>rx-2.f&&(ex*ex+ey*ey<=1.0f||y>cy);
        bool top= !in&&ex*ex+ey*ey<=1.f&&y<cy;
        if(cap||fall||top){ float strand=((x*7+y/3)%5==0)?-0.25f:0.f; Hc.set(x,y,Lit(d.hair,std::max(0.f,std::min(1.f,0.55f+0.35f*(x<cx)+strand-(y-cy)*0.02f)),x,y)); } }
      break;
    case 4: // Castrani: Imperial face-helm, bronze brow band, crest ridge, moss and a creeping vine
      for(int y=0;y<PW;y++) for(int x=0;x<PW;x++) if(inHead((float)x,(float)y)){ float ey=(y+0.5f-cy)/ry; if(fabsf(ey+0.45f)<0.07f) litAt(x,y,{170,128,70,255},0.1f); else if(x==(int)cx&&ey<-0.5f) litAt(x,y,Mul(d.skin,1.15f),0.2f); }
      for(int y=(int)(cy-ry)-2;y<(int)(cy-ry)+2;y++) for(int x=(int)cx-1;x<=(int)cx;x++) litAt(x,y,{170,128,70,255},0.2f);
      for(int i=0;i<46;i++){ float a=H(d.seed,i+700)*3.2f, r=H(d.seed,i+760)*4.5f; int x=(int)(cx-3+cosf(a)*r*1.4f), y=(int)(cy-ry+1+sinf(a)*r*0.6f); if(i>30){ x=(int)(cx+rx-2-H(d.seed,i)*3); y=(int)(cy-2+H(d.seed,i+9)*8); }
        if(inHead((float)x,(float)y)||y<cy-ry+2) Hc.set(x,y,Lit(i%3?Color{86,134,54,255}:Color{56,94,38,255},0.4f+0.5f*H(d.seed,i+800),x,y)); }
      for(int i=0;i<16;i++){ int x=(int)(cx-rx+1+i*0.35f), y=(int)(cy+6-i); Hc.set(x,y,{64,104,44,255}); if(i%5==1) Hc.set(x-1,y,{110,160,62,255}); }
      Hc.set((int)(cx-rx+5),(int)(cy-5),{226,150,255,255});
      break;
    case 5: { // Legionary: steel galea with brass brow band, cheek guards and a red crest
      Color st={176,180,190,255};
      for(int y=0;y<PW;y++) for(int x=0;x<PW;x++){ float ex=(x+0.5f-cx)/rx, ey=(y+0.5f-cy)/ry; bool in=inHead((float)x,(float)y);
        float gx=(x+0.5f-cx)/(rx+1.2f), gy=(y+0.5f-cy)/(ry+1.2f); bool shell= gx*gx+gy*gy<=1;
        if(shell&&ey<-0.3f) Hc.set(x,y,Lit(st,Sphere(gx,gy),x,y));
        if(shell&&fabsf(ey+0.33f)<0.08f) Hc.set(x,y,Lit({214,176,70,255},Sphere(gx,gy)+0.1f,x,y));
        if(shell&&!in&&ey>=-0.3f&&ey<0.5f) Hc.set(x,y,Lit(st,0.5f,x,y));
        if(in&&fabsf(ex)>0.78f&&ey>-0.3f&&ey<0.55f) litAt(x,y,st,-0.1f); }
      for(int y=0;y<PW;y++) for(int x=0;x<PW;x++){ float ex=(x+0.5f-cx)/5.5f, ey=(y+0.5f-(cy-ry-1.5f))/4.f; if(ex*ex+ey*ey<=1&&y<cy-ry+1){ bool br=((x+(int)(t*2))%2)==0; Hc.set(x,y,Lit(br?Color{180,34,34,255}:Color{140,24,26,255},0.35f+0.5f*(1-ey),x,y)); } }
      for(int i=0;i<5;i++) Hc.set((int)cx-2+i,(int)cy+6,MixC(d.skin,d.hair,0.5f));
      } break;
  }
  // ---- eyes
  int ey= k==5? (int)cy-1 : (k==3? (int)cy+1 : (int)cy);
  if(k==4){ // visor
    for(int y=ey-2;y<=ey+1;y++) for(int x=(int)(cx-rx+1.5f);x<=(int)(cx+rx-1.5f);x++) Hc.set(x,y,{20,22,28,255});
    float sweep=cx+sinf(t*1.6f)*(rx-3); for(int x=(int)(cx-rx+2);x<=(int)(cx+rx-2);x++){ float g=std::max(0.f,1-fabsf(x-sweep)/3.f); Hc.set(x,ey-1,MixC(Mul(d.eye,0.55f),WHITE,g*0.7f)); if(g>0.5f) Hc.set(x,ey,Mul(d.eye,0.7f)); }
    if(blink) for(int x=(int)(cx-rx+2);x<=(int)(cx+rx-2);x++) Hc.set(x,ey-1,Mul(d.eye,0.3f));
  } else for(int s=-1;s<=1;s+=2){
    int ex0= (int)cx+(s<0?-5:2);
    if(blink){ for(int i=(k==1?-1:0);i<(k==1?4:3);i++) Hc.set(ex0+i,ey,Mul(d.skin,0.55f)); continue; }
    if(k==1){ for(int yy=-2;yy<=1;yy++) for(int i=-1;i<=3;i++) if(!((yy==-2||yy==1)&&(i==-1||i==3))) Hc.set(ex0+i,ey+yy,{12,10,20,255}); Hc.set(ex0+(s<0?0:1)+(look>0),ey-1,{230,240,255,255}); continue; }
    if(k==2){ Hc.set(ex0+1,ey,d.eye); Hc.set(ex0+2,ey,d.eye); Hc.set(ex0+1,ey-1,d.eye); Hc.set(ex0+2,ey-1,d.eye); Hc.set(ex0+1+(look>0),ey-1,WHITE); continue; }
    if(k==3){ for(int i=0;i<3;i++){ Hc.set(ex0+i,ey,d.eye); Hc.set(ex0+i,ey-1,Mul(d.eye,1.3f)); } Hc.set(ex0+1+look,ey-1,MixC(d.glow,WHITE,0.4f)); continue; }
    for(int i=0;i<3;i++) Hc.set(ex0+i,ey,{232,228,220,255});
    Hc.set(ex0+1+look,ey,d.eye); if(k!=5) Hc.set(ex0+1+look,ey-1,Mul(d.skin,0.5f));
    for(int i=0;i<3;i++) Hc.set(ex0+i,ey-1, k==5? Mul(d.skin,0.45f) : Mul(d.skin,0.6f));
    if(k==0||k==5) for(int i=0;i<3;i++) Hc.set(ex0+i,ey-2+(talking&&mouth==2?-1:0),Mul(d.hair.a?d.hair:d.skin,0.8f));
  }
  if(d.role==RO_DOC&&!blink) for(int s=-1;s<=1;s+=2){ int ex0=(int)cx+(s<0?-6:1); for(int i=0;i<5;i++){ Hc.set(ex0+i,ey-2,{40,40,46,255}); Hc.set(ex0+i,ey+2,{40,40,46,255}); } Hc.set(ex0,ey-1,{40,40,46,255}); Hc.set(ex0+4,ey-1,{40,40,46,255}); Hc.set(ex0,ey+1,{40,40,46,255}); Hc.set(ex0+4,ey+1,{40,40,46,255}); Hc.set(ex0+3,ey+1,{200,230,240,255}); }
  // ---- glow markings (Vel'Sari)
  if(k==3){ float g=0.45f+0.55f*(0.5f+0.5f*sinf(t*2.1f)); Color gc=MixC(Mul(d.glow,0.6f),d.glow,g);
    for(int x=(int)(cx-rx+1);x<=(int)(cx+rx-1);x++) Hc.set(x,(int)cy-6,{220,184,80,255}); Hc.set((int)cx,(int)cy-6,gc); Hc.set((int)cx-1,(int)cy-6,gc); Hc.set((int)cx,(int)cy-7,gc); Hc.set((int)cx-1,(int)cy-5,Mul(gc,0.7f)); Hc.set((int)cx-5,ey+3,gc); Hc.set((int)cx+4,ey+3,gc); Hc.set((int)cx-5,ey+4,gc); Hc.set((int)cx+4,ey+4,gc); }
  // ---- nose
  if(k==0||k==3||k==5){ Hc.set((int)cx,(int)cy+2,Mul(d.skin,0.7f)); Hc.set((int)cx,(int)cy+3,Mul(d.skin,0.55f)); Hc.set((int)cx-1,(int)cy+1,Mul(d.skin,1.12f)); if(k==5){ Hc.set((int)cx+1,(int)cy+3,Mul(d.skin,0.5f)); Hc.set((int)cx-1,(int)cy+3,Mul(d.skin,0.5f)); } }
  if(k==2){ Hc.set((int)cx,(int)cy+2,{230,140,150,255}); Hc.set((int)cx-1,(int)cy+2,{200,110,120,255}); Hc.set((int)cx,(int)cy+1,{255,200,200,255});
    for(int s=-1;s<=1;s+=2) for(int i=0;i<7;i++){ Hc.set((int)cx+s*(3+i),(int)cy+4-i/4,ColorAlpha({220,210,200,255},0.9f)); Hc.set((int)cx+s*(3+i),(int)cy+6+i/4,ColorAlpha({200,190,180,255},0.9f)); } }
  // ---- mouth
  int my=(int)cy+(k==2?6:(k==5?5:(k==1?5:5)));
  if(k==4){ for(int r=0;r<3;r++) for(int x=(int)cx-3;x<=(int)cx+3;x++) Hc.set(x,my+r, r%2?Color{30,32,38,255}:(talking&&mouth>0?MixC(Mul(d.eye,0.5f),d.eye,mouth/2.f):Color{70,74,84,255})); }
  else if(k!=1){
    Color lip= k==1? Color{60,30,30,255} : MixC(Mul(d.skin,0.5f),{110,40,40,255},0.4f);
    if(mouth==0){ for(int x=(int)cx-2;x<=(int)cx+1;x++) Hc.set(x,my,lip); if(k!=1) for(int x=(int)cx-1;x<=(int)cx;x++) Hc.set(x,my+1,Mul(d.skin,1.08f)); }
    else { for(int x=(int)cx-2;x<=(int)cx+1;x++) Hc.set(x,my,(x>=cx-1&&x<=cx&&k!=1)?Color{226,220,206,255}:lip);
      for(int r=1;r<=mouth;r++) for(int x=(int)cx-1-(r==1);x<=(int)cx+(r==1);x++) Hc.set(x,my+r,{44,12,18,255}); }
    if(k==2){ Hc.set((int)cx-1,my+1+mouth,{240,236,220,255}); Hc.set((int)cx,my+1+mouth,{240,236,220,255}); }
  }
  if(k==1){ // tentacle beard: eight swaying, curling tentacles
    for(int i=0;i<8;i++){ float a=-1.f+2.f*i/7.f; float x0=cx+a*6.5f, y0=cy+3.f+fabsf(a)*1.5f, L=11.f+(1-fabsf(a))*6.f;
      Color tc= i%2? d.hair : Mul(d.hair,0.85f);
      for(int j=0;j<=36;j++){ float u=j/36.f; float sw=sinf(t*1.8f+i*0.9f+u*3.f)*2.2f*u;
        float x=x0+a*4.f*u+sw+(a<0?-1:1)*3.f*u*u*u, y=y0+L*u-4.f*u*u*u*u; float w=1.9f*(1-u)+0.6f;
        for(int yy=(int)(y-w);yy<=(int)(y+w);yy++) for(int xx=(int)(x-w);xx<=(int)(x+w);xx++){ float dx=(xx+0.5f-x)/w, dy=(yy+0.5f-y)/w; if(dx*dx+dy*dy<=1)
          Hc.set(xx,yy,Lit(u>0.85f?MixC(tc,{230,150,170,255},0.4f):tc,std::max(0.f,std::min(1.f,0.55f-dx*0.45f-dy*0.1f)),xx,yy)); } } } }
  if(k==2) for(int i=0;i<3;i++){ int x=(int)cx-3+i*3, y=(int)(cy-ry)+1-(i==1); for(int j=0;j<3+(i==1);j++){ Hc.set(x,y-j,MixC({120,220,250,255},WHITE,j*0.15f)); if(j<2) Hc.set(x+1,y-j,{90,180,220,255}); } }
  Hc.outline({12,8,16,255});
}
} // namespace

void DrawPortrait(int npc,uint32_t seed,float x,float y,int s,bool talking,float t){
  PDef d=MakeDef(npc,seed);
  static Canvas B,Hd; B.clear(); Hd.clear(); DrawBody(B,d,t); DrawHead(Hd,d,t,talking);
  int breath= sinf(t*2.1f+H(d.seed)*6)>0.35f?1:0;
  int nod= talking&&H(d.seed,(uint32_t)(t*2.5f)+500)<0.3f?1:0;
  int hx= (H(d.seed,(uint32_t)(t/3.1f)+900)<0.2f)?(H(d.seed,(uint32_t)(t/3.1f)+901)<0.5f?-1:1):0;
  bool glitch=H(d.seed,(uint32_t)(t*3)+77)<0.06f; int gy=(int)(H(d.seed,(uint32_t)(t*3)+78)*48), gs=(H(d.seed,(uint32_t)(t*3)+79)<0.5f?-2:2);
  float band=fmodf(t*22,80.f)-10;
  for(int py=0;py<PW;py++){ int shx= glitch&&abs(py-gy)<3? gs:0;
    for(int pxx=0;pxx<PW;pxx++){
      float vig=1-0.35f*(powf(fabsf(pxx-23.5f)/24,2)+powf(fabsf(py-23.5f)/24,2));
      Color c=Mul(MixC(d.bg,Mul(d.bg,1.9f),1-py/48.f),vig);
      c=Add(c,(int)(H(pxx+py*48,(uint32_t)(t*14))*8)-4);
      Color b=B.get(pxx-shx,py+breath); if(b.a) c=b;
      Color h=Hd.get(pxx-hx-shx,py+breath-nod); if(h.a) c=MixC(c,h,h.a/255.f);
      if(py%2) c=Mul(c,0.86f);
      if(fabsf(py-band)<1.5f) c=Add(c,14);
      if(glitch&&abs(py-gy)<3) c=MixC(c,{120,220,255,255},0.15f);
      DrawRectangle((int)x+pxx*s,(int)y+py*s,s,s,c);
    } }
}

void LookInfo(int id,int* map,Color* skin,Color* hair,Color* eye,Color* glow,Color* cloth,bool* mask){
  if(id<0||id>=LK_COUNT) id=0; const Look& L=LOOKS[id]; *map=L.map; *skin=L.skin; *hair=L.hair; *eye=L.eye; *glow=L.glow; *cloth=L.cloth; *mask=L.mask; }
