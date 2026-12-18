// VOIDHAUL - pixel art atlas (hand-drawn sprite maps + procedural tiles) and UI primitives
#include "core.h"

static Image ATL;
static Texture2D ATLAS;
static bool MASKED[SP_COUNT];
constexpr int ACOLS=16;
Vector2 MV; bool LCLK=false, RCLK=false; float WHEEL=0;

static Color PC(char c){
  switch(c){
    case 'k': return {18,16,20,255};   case 'd': return {44,46,52,255};   case 'g': return {88,92,100,255};
    case 'l': return {150,154,162,255};case 'w': return {218,208,188,255};case 'r': return {128,56,30,255};
    case 'o': return {214,104,44,255}; case 'y': return {222,190,70,255}; case 'R': return {150,26,26,255};
    case 'p': return {206,146,124,255};case 's': return {178,128,96,255}; case 'b': return {96,66,46,255};
    case 'G': return {124,176,52,255}; case 'h': return {56,88,36,255};   case 'B': return {58,112,182,255};
    case 'c': return {96,204,224,255}; case 'v': return {150,96,226,255}; case 'V': return {72,42,112,255};
    case 'n': return {26,34,52,255};   case 'm': return {62,84,88,255};   case 'e': return {255,64,40,255};
    case 'E': return {130,244,255,255};case 'q': return {176,214,226,255};case 'x': return {90,16,18,255};
    case 'f': return {168,160,130,255};case '1': return {112,114,124,255};case 'a': return {128,56,30,255};
    case 'z': return {88,92,100,255};
    // v2 character colours: jade, crystal, Gwantso teal, bark, Akma white/pale skin, neon, ink
    case 'j': return {72,168,128,255}; case 'J': return {38,104,82,255}; case 'i': return {160,236,255,255};
    case 't': return {82,142,150,255}; case 'T': return {50,96,110,255}; case 'u': return {104,76,52,255}; case 'U': return {66,48,36,255};
    case 'W': return {238,238,232,255}; case 'A': return {236,228,226,255}; case 'P': return {255,80,170,255}; case 'K': return {10,8,16,255};
  }
  return {0,0,0,0};
}
static void CellXY(int id,int& x,int& y){ x=(id%ACOLS)*TS; y=(id/ACOLS)*TS; }

// draw a 16x16 map. ov = pairs "from to from to..." remaps palette letters
static void Spr(int id,const char* rows[16],const char* ov=nullptr,bool mask=false){
  int cx,cy; CellXY(id,cx,cy); int mx=0,my=0; if(mask){ CellXY(SP_COUNT+id,mx,my); MASKED[id]=true; }
  for(int y=0;y<16;y++){
    const char* r=rows[y]; int len=(int)strlen(r);
    for(int x=0;x<16&&x<len;x++){
      char ch=r[x]; if(ch=='.'||ch==' ') continue;
      if(ov) for(int i=0;ov[i]&&ov[i+1];i+=2) if(ov[i]==ch){ ch=ov[i+1]; break; }
      ImageDrawPixel(&ATL,cx+x,cy+y,PC(ch));
      if(mask && r[x]=='1') ImageDrawPixel(&ATL,mx+x,my+y,WHITE);
    }
  }
}
static void Fill(int id,int x,int y,int w,int h,Color c){ int cx,cy; CellXY(id,cx,cy); ImageDrawRectangle(&ATL,cx+x,cy+y,w,h,c); }
static void Px(int id,int x,int y,Color c){ int cx,cy; CellXY(id,cx,cy); if(x>=0&&y>=0&&x<16&&y<16) ImageDrawPixel(&ATL,cx+x,cy+y,c); }
static Color Sh(Color c,int d){ auto cl=[](int v){return (unsigned char)std::max(0,std::min(255,v));}; return {cl(c.r+d),cl(c.g+d),cl(c.b+d),255}; }

static void FloorBase(int id,Color base,uint32_t seed){
  for(int y=0;y<16;y++) for(int x=0;x<16;x++){ int n=(int)(Hash(seed+x,y*17)%7)-3; Px(id,x,y,Sh(base,n)); }
  for(int i=0;i<16;i++){ Px(id,i,0,Sh(base,12)); Px(id,0,i,Sh(base,8)); Px(id,i,15,Sh(base,-14)); Px(id,15,i,Sh(base,-12)); }
}

static void ProcTiles(){
  Color fb{40,42,47,255};
  FloorBase(SP_FLOOR,fb,11); for(int p : {2,13}) for(int q:{2,13}) { Px(SP_FLOOR,p,q,Sh(fb,22)); Px(SP_FLOOR,p+1,q+1,Sh(fb,-14)); }
  FloorBase(SP_FLOOR2,fb,23); for(int i=1;i<15;i++){ Px(SP_FLOOR2,7,i,Sh(fb,-12)); Px(SP_FLOOR2,8,i,Sh(fb,8)); Px(SP_FLOOR2,i,7,Sh(fb,-12)); Px(SP_FLOOR2,i,8,Sh(fb,8)); }
  FloorBase(SP_FLOOR3,{44,44,46,255},37);
  for(int y=1;y<15;y++) for(int x=1;x<15;x++) if(((x+y)%4==0)&&((x/4+y/4)%2==0)) Px(SP_FLOOR3,x,y,{60,60,64,255});
  for(int x=0;x<16;x++) for(int y=12;y<16;y++) Px(SP_FLOOR3,x,y,((x+y)/2)%2? Color{200,170,60,255}:Color{30,28,24,255});
  // grate
  for(int y=0;y<16;y++) for(int x=0;x<16;x++){ bool bar=(x%4==0)||(y%4==0); Px(SP_GRATE,x,y, bar? Sh({60,62,68,255},(int)(Hash(x,y)%5)) : Color{12,13,16,255}); }
  for(int i=0;i<16;i++){ Px(SP_GRATE,i,0,{80,82,90,255}); Px(SP_GRATE,i,15,{30,31,35,255}); }
  // wall top
  for(int y=0;y<16;y++) for(int x=0;x<16;x++){ int n=(int)(Hash(x+400,y)%5)-2; Px(SP_WALL,x,y,Sh({58,60,68,255},n)); }
  Fill(SP_WALL,2,2,12,12,{46,48,55,255}); for(int i=2;i<14;i++){ Px(SP_WALL,i,2,{70,72,80,255}); Px(SP_WALL,2,i,{66,68,76,255}); }
  // wall face
  for(int y=0;y<16;y++) for(int x=0;x<16;x++){ int n=(int)(Hash(x+500,y)%5)-2; Px(SP_WALLF,x,y,Sh({62,64,72,255},n)); }
  Fill(SP_WALLF,0,0,16,3,{86,88,98,255}); Fill(SP_WALLF,0,3,16,1,{40,41,46,255});
  for(int y=4;y<14;y++){ Px(SP_WALLF,7,y,{40,42,48,255}); Px(SP_WALLF,8,y,{78,80,90,255}); }
  Fill(SP_WALLF,0,13,16,3,{28,29,33,255}); Fill(SP_WALLF,2,9,3,2,{120,60,30,255});
  // door closed / locked
  for(int id:{SP_DOOR,SP_DOOR_LOCK}){
    Fill(id,0,0,16,16,{74,76,86,255}); Fill(id,0,0,16,2,{96,98,108,255}); Fill(id,0,14,16,2,{34,35,40,255});
    for(int y=2;y<14;y++){ Px(id,7,y,{30,30,34,255}); Px(id,8,y,{110,112,122,255}); }
    for(int x=0;x<16;x++) for(int y=6;y<10;y++) if(x!=7&&x!=8) Px(id,x,y,((x+y)/2)%2?Color{210,170,50,255}:Color{26,24,20,255});
  }
  Fill(SP_DOOR_LOCK,5,3,6,2,{230,40,30,255}); Px(SP_DOOR_LOCK,6,3,{255,140,120,255});
  Fill(SP_DOOR,5,3,6,2,{80,200,90,255});
  // door open
  FloorBase(SP_DOOR_OPEN,fb,61); Fill(SP_DOOR_OPEN,0,0,3,16,{74,76,86,255}); Fill(SP_DOOR_OPEN,13,0,3,16,{74,76,86,255});
  Fill(SP_DOOR_OPEN,2,0,1,16,{34,35,40,255}); Fill(SP_DOOR_OPEN,13,0,1,16,{34,35,40,255});
  // windows
  for(int id:{SP_WINDOW,SP_WINDOW_BRK}){ Fill(id,0,0,16,16,{70,72,82,255}); Fill(id,2,2,12,12,{14,26,40,255}); }
  for(int i=0;i<6;i++){ Px(SP_WINDOW,4+i,10-i,{90,140,170,255}); Px(SP_WINDOW,7+i,12-i,{60,100,130,255}); }
  Fill(SP_WINDOW_BRK,2,2,12,12,{4,4,8,255});
  for(int i:{2,3,4,11,12,13}) { Px(SP_WINDOW_BRK,i,2+(i%3),{90,140,170,255}); Px(SP_WINDOW_BRK,2+(i%3),i,{90,140,170,255}); }
  // vent
  for(int y=0;y<16;y++) for(int x=0;x<16;x++) Px(SP_VENT,x,y,{62,64,72,255});
  Fill(SP_VENT,0,0,16,3,{86,88,98,255}); Fill(SP_VENT,3,5,10,8,{20,20,24,255});
  for(int y=6;y<13;y+=2) Fill(SP_VENT,3,y,10,1,{96,98,108,255});
  // water
  for(int y=0;y<16;y++) for(int x=0;x<16;x++){ int n=(int)(Hash(x+700,y)%6); Px(SP_WATER,x,y,{(unsigned char)(22+n),(unsigned char)(54+n),(unsigned char)(64+n),255}); }
  for(int x=2;x<7;x++) Px(SP_WATER,x,4,{60,120,130,255}); for(int x=8;x<14;x++) Px(SP_WATER,x,10,{60,120,130,255}); for(int x=4;x<8;x++) Px(SP_WATER,x,13,{50,100,110,255});
  // airlock
  Fill(SP_AIRLOCK,0,0,16,16,{86,80,60,255}); Fill(SP_AIRLOCK,1,1,14,14,{60,58,52,255});
  for(int y=1;y<15;y++) for(int x=1;x<15;x++) if(((x+y)/3)%2==0) Px(SP_AIRLOCK,x,y,{196,150,40,255});
  Fill(SP_AIRLOCK,6,6,4,4,{230,40,30,255});
  Fill(SP_AIRLOCK_OPEN,0,0,16,16,{86,80,60,255}); Fill(SP_AIRLOCK_OPEN,2,2,12,12,{4,4,8,255});
  // extract pad
  FloorBase(SP_EXTRACT,{36,44,40,255},81);
  for(int y=0;y<16;y++) for(int x=0;x<16;x++){ float d=sqrtf((x-7.5f)*(x-7.5f)+(y-7.5f)*(y-7.5f)); if(d>5.5f&&d<7) Px(SP_EXTRACT,x,y,{110,200,100,255}); }
  for(int i=0;i<5;i++){ Px(SP_EXTRACT,7,4+i,{110,200,100,255}); Px(SP_EXTRACT,8,4+i,{110,200,100,255}); }
  for(int i=0;i<3;i++){ Px(SP_EXTRACT,5+i,6-i,{110,200,100,255}); Px(SP_EXTRACT,10-i,6-i,{110,200,100,255}); }
  // rubble
  FloorBase(SP_RUBBLE,{36,37,40,255},91);
  for(int i=0;i<26;i++){ int x=Hash(i,3)%15, y=Hash(i,9)%15; Px(SP_RUBBLE,x,y,{80,82,88,255}); Px(SP_RUBBLE,x+1,y,{56,58,64,255}); Px(SP_RUBBLE,x,y+1,{24,24,28,255}); }
  // shutter
  for(int y=0;y<16;y++) for(int x=0;x<16;x++) Px(SP_SHUTTER,x,y, y%3==0? Color{40,40,46,255}:Color{80,78,74,255});
  Fill(SP_SHUTTER,0,7,16,2,{210,110,40,255});
}

// ---------------------------------------------------------------- sprite maps
#define SP static const char*
SP S_HUMAN[16]={"................","......kkkk......",".....kbbbbk.....",".....kbsssk.....",".....kskskk.....",".....kdsssdk....","....kkPd11dPk...","...k1g11P1g1k...","...kg111P11gk...","...ks1g1P1g1sk..","...ksk1111ksk...","....kkPddPkk....",".....kdkkdk.....",".....kdk.kdk....",".....kbk.kbk....",".....kkk.kkk...."};
SP S_KHARN[16]={"................","................",".....kkkkkk.....","....kttttttk....","...kttTttTttk...","...kyyyccyyyk...","...ktKKttKKtk...","...ktKKttKKtk...","..kk1TtTtTtT1kk.",".k11gTkTkTkTg11k",".ks11T1T1T1T11sk",".ksk1T11T111ksk.","..kkddddddddkk..","...kdddkkdddk...","...kbbbk.kbbbk..","...kkkkk.kkkkk.."};
SP S_SKRIT[16]={".......i........","..kk..iik..kk...",".kpgk.....kgpk..",".kpggkkkkkggpk..","..kggggggggggk..","..kgekgggekggk..","...kgggggggppk..","..iikyyyyyykkk..",".iik1g1111g1k...","..kg11g11g11gk..","..kpk111111kpk..","...k.kddddk.k...",".....kdkkdk...kk",".....kgk.kgk.kpk",".....kpk.kpkkpk.",".....kkk.kkkkk.."};
SP S_VEL[16]={"......kkkk......",".....kllllk.....",".k..klyyyylk..k.",".kAkklAAAAlkkAk.","..kAAAEAAEAAAk..","...kklAAAAlkk...",".....klAAlk.....","....kkWyyWkk....","...kWWW11WWWk...","...kyWW11WWyk...","...kAkW11WkAk...","....kyyyyyyk....","....kWW11WWk....","....kWW11WWk....","....kWWkkWWk....","....kkk..kkk...."};
SP S_CHASSIS[16]={"......GG........",".....kGhkkk.....","....kggllggk....","....kyyyyyyk....","....kgoggogk....","....kggddggk....",".....kkddkk.....","...kkG1111gkk...","..kGh11yy11glk..","..kgk1G11h1kgk..","..kGk11G111kgk..","..kdk.kddk.kdk..",".....kgkkGk.....",".....kGk.kgk....","....kggk.kggk...","....kkkk.kkkk..."};
SP S_GORVAK[16]={"......kRRk......",".....kRRRRk.....","....kllRRllk....","....kyyyyyyk....","....klskkslk....","....klsssslk....",".....kssssk.....","..kRkllllllkRk..",".kRl1gggggg1lRk.",".kRl1llllll1lRk.",".kRs1gggggg1sRk.",".kRk1RRRRRR1kRk.","..k.kb1b1b1bk.k.","....kssk.kssk...","....kllk.kllk...","....kbbk.kbbk..."};
SP S_HUSK[16]={".......i........","......kkkki.....",".....kffffk.....",".....kfifik.....",".....kffffk.....","......kxxk......","..iikkffffkk....","..ikfkhhhhkfk...","..kf.khiihk.fk..","..kR.khhhhk.Rk..","..kk.kffffk.kk..",".....kh..hk.....",".....kf..fk.....","....kff..ffk....","....kkk..kkk....","................"};
SP S_SPITTER[16]={"...k......k.....","....ku...uk.....",".....kuuuuk.....","....kuyuuyuk....","....kuuuuuuk....","....kUkyykUk....","..kyykuuuukG....",".kyyykuuuuuGk...","..kkuuuuuuuuk...","..ku.kuuuuk.uk..",".ku..kuyuuk..uk.",".k...kuuuuk...k.",".....kuukuuk....",".....kuk.kuk....","....kuuk.kuuk...","....kkkk.kkkk..."};
SP S_BLOATER[16]={".....kkkkk......","...kkVVVVVkk....","..kVVvVVVvVVk...","..kkkkfffkkkk...",".kffvfffffvffk..","kfGffvffffvffGfk","kfffffvffvfffffk","kfvfffffffffvffk","kffffGfkkfGffffk",".kfvffffffffvfk.",".kffffGffffffk..","..kkffffffffkk..","....kUkkkkUk....","....kUk..kUk....","...kkkk..kkkk...","................"};
SP S_STALKER[16]={"................","................","................","................",".....i.i........","....iiiii..kk...","i..kqqqqqk.kqqk.",".ikqqcqcqqkqqqqk","..kqqcqcqqqqqkdk","...kqqqqqqqk.kk.","...kqk...kqk....","...kqk...kqk....","..kqk....kqk....","..kqk...kqk.....","..kik...kik.....","................"};
SP S_WRETCH[16]={"....i.i.i.i.....",".....iiiii......","....kyyyyyk.....","....kVqqqVk.....","....kVEqEVk.....",".c...kqqqk......","....kkVyyVkk....","...kVVvyyvVVk...","..kqkVVyyVVkqk..","..kE.kVyyVk..c..",".....kVyyVk.....","....kVVyyVVk....","....kVVyyVVk....","...kVVVyyVVVk...","...kyyyyyyyyk...","................"};
SP S_BROOD[16]={".k.kU..k..Uk.k..","..kUk.kUk.kUk...","...kUkkUkkUk....","..kUuuuuuuuUk...",".kuuwuyuyuwuuk..","kwuuukVvvVkuuuwk","kuuuukvVVvkuuuuk","kuwuukVvvVkuuwuk","kuuuuukvvkuuuuuk",".kuuwuuuuuuwuuk.",".kUuuuuuuuuuuUk.","..kUUuuuuuuUUk..",".kUk.kUUUUk.kUk.","kUk..kUkkUk..kUk","kk...kUk.kUk..kk",".....kkk.kkk...."};
SP S_REAVER[16]={"......kk........",".....kddk.......","....kddddk......","....kssssk......","....kskskk......","....kkkkkk......","....kkeekk......","...kkdaadkk.....","..kaadaadaak....","..kgaaddaagkzzz.","..ksaadaaaskzk..","..ks.kddek.sk...","....kddddk......","....kdkkdk......","....kdk.kdk.....","....kkk.kkk....."};
SP S_DRONE[16]={"................","......kkkk......","....kkjjjjkk....","...kjEjjjjEjk...","..kjjkkkkkkjjk..","..kjk..kk..kjk..",".kyjk.kwwk.kjyk.",".kyEk.kwwk.kEyk.",".kyjk..kk..kjyk.","..kjk......kjk..","..kjjkkkkkkjjk..","...kjEjjjjEjk...","....kkjjjjkk....","......kkkk......",".......E........","................"};
SP S_TURRET[16]={"......k.k.......",".....kjkjk......","....kJJJJJk.....","...kyWWWWWyk....","...kWWokoWWk....","...kyWWWWWyk....","....kJJJJJk.....",".....kjEjk......",".....kyyyk......",".....kjjEk......",".....kEjjk......",".....kyyyk......",".....kjEjk......","...kkWWWWWkk....","..kWWWWWWWWWk...","..kkkkkkkkkkk..."};
SP S_MECH[16]={"................","......kkkk......",".....kJWWJk.....",".....kJEEJk.....","..kkkkjjjjkkkk..",".kWWkjjjjjjkWWk.",".kWWkjEjEjjkWWk.",".kjjkjjEjEjkjjk.",".kjjkyyyyyykjjk.",".kWWkWWWWWWkWWk.",".kWWk.kjjk.kWWk.","..kk.kjjjjk.kk..",".....kjkkjk.....","....kjjk.kjjk...","...kWWWk.kWWWk..","...kkkkk.kkkkk.."};
SP S_HUNTER[16]={"......kkkk......",".....kllllk.....","kAk.kAEAAEAk.kAk",".kAkkAAAAAAkkAk.",".....kAkkAk.....","..k.kkJyyJkk.k..",".kw.kJJjjJJk.wk.","kw..kJkyykJk..wk","w...kAJJJJAk...w","....kkJyyJkk....",".....kJJJJk.....","....kJWkkWJk....","....kJk..kJk....","...kJk....kJk...","...kdk....kdk...","...kkk....kkk..."};
SP S_DECOY[16]={"................","................",".......kk.......","......kddk......",".....kRRRRk.....","....kReoeoRk....","....kRoooRRk....","....kReoeoRk....",".....kRRRRk.....","......kddk......",".......yk.......",".......kk.......","......kddk......",".....kd..dk.....","....kd....dk....","................"};
SP S_DRAGON[16]={"..k..kkkk..k....","..kWkyjjykWk....","...kWkbbkWk.....","....kssssk......","....kskskk......",".....kssk.......","..RkWWyyWWkR....",".RkWWWjjWWWkR...",".RkyWWWWWWykRzzz",".RksWRRRRWskRzk.",".Rks.kyyyk.skR..","..R.kWRWRk..R...","....kddddk......","....kdkkdk......","....kWk.kWk.....","....kkk.kkk....."};
SP S_PRIME[16]={".....yk.ky......","...yy.kkkk.yy...","..y..kAAAAk..y..",".AAkkAwAAwAkkAA.","..y.kAAAAAAk.y..","...yykkAAkkyy...","...kWWWvvWWWk...","..kWkWWvvWWkWk..",".kWk.kWyyWk.kWk.",".kA..kWvvWk..Ak.","....kWWvvWWk....","...kWWWvvWWWk...","..kWWWWvvWWWWk..",".kyyyyyyyyyyyyk.","................","...vv......vv..."};
SP S_CRATE[16]={"................","................",".kkkkkkkkkkkkkk.",".kgmmmmmmmmmmgk.",".kmkkkkkkkkkkmk.",".kmkmmmmmmmmkmk.",".kmkmyymmyymkmk.",".kmkmmmmmmmmkmk.",".kmkkkkkkkkkkmk.",".kmkmmmmmmmmkmk.",".kmkmmmmmmmmkmk.",".kmkmmmmmmmmkmk.",".kmkkkkkkkkkkmk.",".kgmmmmmmmmmmgk.",".kkkkkkkkkkkkkk.","................"};
SP S_BARREL[16]={"................","................",".....kkkkkk.....","....kRRRRRRk....","....kRlRRRRk....","....kkkkkkkk....","....kRyRRRRk....","....kRyykRRk....","....kRyyyRRk....","....kRRRRRRk....","....kkkkkkkk....","....kRlRRRRk....","....kRRRRRRk....",".....kkkkkk.....","................","................"};
SP S_GAS[16]={"................","......kkkk......","......kggk......",".....kkkkkk.....","....kGGGGGGk....","....kGwGGGGk....","....kGGhhGGk....","....kGhwwhGk....","....kGhwwhGk....","....kGGhhGGk....","....kGGGGGGk....","....kGwGGGGk....","....kGGGGGGk....",".....kkkkkk.....","................","................"};
SP S_TERM[16]={"................","...kkkkkkkkkk...","...kddddddddk...","...kdnnnnnndk...","...kdncGcGndk...","...kdnGcnnndk...","...kdncccGndk...","...kdnnnnnndk...","...kddddddddk...","...kkkkkkkkkk...","....kggggggk....","....kgldldgk....","....kggggggk....","....kkkkkkkk....","................","................"};
SP S_GEN[16]={"................",".kkkkkkkkkkkkkk.",".kggggggggggggk.",".kgkkkkkkkkkkgk.",".kgkcccccccckgk.",".kgkcEEEEEEckgk.",".kgkcccccccckgk.",".kgkkkkkkkkkkgk.",".kggyykggkyyggk.",".kgykykggkykygk.",".kggyykggkyyggk.",".kggggggggggggk.",".kddddddddddddk.",".kkkkkkkkkkkkkk.","................","................"};
SP S_LOCKER[16]={"...kkkkkkkkkk...","...kllllllllk...","...klkkkkkklk...","...klkddddklk...","...klkkkkkklk...","...klkddddklk...","...klkkkkkklk...","...kllllleelk...","...kllllllllk...","...klkkkkkklk...","...klkddddklk...","...klkkkkkklk...","...kllllllllk...","...kggggggggk...","...kkkkkkkkkk...","................"};
SP S_MEDST[16]={"................","...kkkkkkkkkk...","...kwwwwwwwwk...","...kwwwRRwwwk...","...kwwwRRwwwk...","...kwRRRRRRwk...","...kwRRRRRRwk...","...kwwwRRwwwk...","...kwwwRRwwwk...","...kwwwwwwwwk...","...kllllllllk...","...klccccEclk...","...kllllllllk...","...kkkkkkkkkk...","................","................"};
SP S_PIPE[16]={"................","................","kkkkkkkkkkkkkkkk","gllgggggggggllgg","gggggggggggggggg","dddddddddddddddd","kkkkkkkkkkkkkkkk","..kk........kk..","..kk........kk..","kkkkkkkkkkkkkkkk","mmGmmmmmmmmmmGmm","mmmmmmmmmmmmmmmm","hhhhhhhhhhhhhhhh","kkkkkkkkkkkkkkkk","................","................"};
SP S_PIPEB[16]={"................","................","kkkkkkkkkkkkkkkk","gllgggggggggllgg","gggggggggggggggg","dddddddddddddddd","kkkkkkkkkkkkkkkk","..kk...GG...kk..","..kk..G..G..kk..","kkkkkk.GG.kkkkkk","mmGmmk....kmmGmm","mmmmmk.G..kmmmmm","hhhhhk..G.khhhhh","kkkkkk....kkkkkk","................","................"};
SP S_TABLE[16]={"................","................","................","..kkkkkkkkkkkk..","..kbbbbbbbbbbk..","..kbrbbbbbbrbk..","..kbbbbbbbbbbk..","..kbbbbbbbbbbk..","..kkkkkkkkkkkk..","..kbk......kbk..","..kbk......kbk..","..kkk......kkk..","................","................","................","................"};
SP S_TABLEF[16]={"................","................","................","................","..kkkkkkkkkkkk..","..kbbbbbbbbbbk..","..kbrrrrrrrrbk..","..kbbbbbbbbbbk..","..kbrrrrrrrrbk..","..kbbbbbbbbbbk..","..kbbbbbbbbbbk..","..kkkkkkkkkkkk..","..kbk......kbk..","..kkk......kkk..","................","................"};
SP S_CORE[16]={"................","................","......kkkk......",".....kcEEck.....","....kcEwwEck....","....kEwwwwEk....","....kcEwwEck....",".....kcEEck.....","......kkkk......",".....kllllk.....","....klkddklk....","....kllllllk....","....kkkkkkkk....","................","................","................"};
SP S_CORPSE[16]={"................","................","................","................","................","......xxxx......","..kkk.xRRx......",".kssskkkkkkkk...",".ksksgggggddkkk.",".ksssggggggdkbk.","..kkkkkkkkkkkkk.",".....xRRRRx.....","......xxxx......","................","................","................"};
SP S_LOOT[16]={"................","................","................","................","................","................","......kkk.......",".....kyk........","....kbbbbk......","...kbbbbbbk.kkk.","...kbbybbbkkgdk.","...kbbbbbbkkddk.","....kkkkkk.kkk..","................","................","................"};
SP S_MINE[16]={"................","................","................","................","................","................","......kkkk......",".....kgeegk.....",".....kggggk.....","......kkkk......","................","................","................","................","................","................"};
// item icons
SP I_BLADE[16]={"................","............kk..","...........kwk..","..........kwlk..",".........kwlk...","........kwlk....",".......kwlk.....","......kwlk......",".....kwlk.......","..k.kwlk........","..kkklk.........","...kbk..........","..kbk.k.........",".kbk............",".kk.............","................"};
SP I_PISTOL[16]={"................","................","................","................","..kkkkkkkkkkk...","..kgllllllllk...","..kgggggggggk...","..kkkkdgkkkkk...","......kgdk......",".....kbbk.......",".....kbbk.......","....kbbk........","....kkkk........","................","................","................"};
SP I_RIFLE[16]={"................","................","................","................","................","kkkkkkkkkkkkkkk.","kbbbkggglllllllk","kbbbbgggggggggk.","kkkkkkkdgkkkkk..",".......kdk......","......kdk.......","......kk........","................","................","................","................"};
SP I_SHOTGUN[16]={"................","................","................","................","kkkkkkkkkkkkkkk.","kbbbkgggggggggkk","kbbbbggllllllllk","kbbbkgkbbbbkgggk","kkkkkkkbbbbkkkk.",".......kdk......","......kdk.......","......kk........","................","................","................","................"};
SP I_HEAVY[16]={"................","................","................","....kkkkkk......","...kggggggkkkkkk","kkkgkkkkgglllllk","kbbgkyykggggggkk","kbbgkkkkggkkkkk.","kkkggggggk......","...kkdkdkk......","....kdkdk.......","....kkkkk.......","................","................","................","................"};
SP I_ENERGY[16]={"................","................","................","................","....kkkkkkkk....","kkkkgcccccgkkkk.","kbbkgcEEEEcglllk","kbbkgcccccgkkkk.","kkkkkkdgkkkk....","......kdk.......",".....kdk........",".....kk.........","................","................","................","................"};
SP I_PSI[16]={".......k........",".......k........","......kyk.......","..v...kyk...v...",".v...kyyyk...v..","..v.kyyyyyk.v...","...kkkkkkkkk....","...kyoclGbyk....","...kyyyyyyyk....","....kyyyyyk.....",".....kkkkk......","......kyk.......",".....kyyyk......",".....kkkkk......","................","................"};
SP I_ARMOR[16]={"................","..kkkk....kkkk..",".kllllkkkkllllk.",".kgggglllllggggk","..kkgggggggggkk.","...klllllllllk..","...kgggggggggk..","...kkkkkkkkkkk..","...klllllllllk..","...kgggggggggk..","...kkkkkkkkkkk..","...klllyyllllk..","...kgggggggggk..","...kkkkkkkkkkk..","................","................"};
SP I_HELM[16]={"................","...kkkkkkkk.....","..kRRRRRRRRk....","...kkkkkkkk.....","....klllllk.....","...klggggglk....","...kgggggggk....","..kyyyyyyyyyk...","..kgkkgggkkgk...","..kgk.kgk.kgk...","..kgk.kgk.kgk...","..kggk.k.kggk...","...kgk...kgk....","....k.....k.....","................","................"};
SP I_IMPLANT[16]={"................",".....kkkkkk.....","...kkyyyyyykk...","..kyJJJJJJJJyk..","..kyJjjjjjjJyk..",".kyJJjJJJJjJJyk.",".kyJJjJiiJjJJyk.",".kyJJjJiiJjJJyk.",".kyJJjJJJJjJJyk.","..kyJjjjjjjJyk..","..kyJJJJJJJJyk..","...kkyyyyyykk...",".....kkkkkk.....","................","................","................"};
SP I_TRINKET[16]={"................",".....kkkkkk.....","....k......k....","...k........k...","...k........k...","....k......k....",".....kk..kk.....","......kyyk......",".....kjjjjk.....","....kjJjjJjk....","....kjjkkjjk....","....kjJjjJjk....",".....kjjjjk.....","......kkkk......",".......RR.......","......R..R......"};
SP I_RELIC[16]={"................","................","..k....kk....k..",".kyk..kyyk..kyk.",".kyyk.kyyk.kyyk.","..kyykyyyykyyk..","...kyyyvvyyyk...","....kyyvvyyk....",".....kyyyyk.....","......kyyk......",".....kykkyk.....","....kGk..kGk....","...kGGk..kGGk...","....kk....kk....","................","................"};
SP I_MED[16]={"................","......kkkk......",".....kuuuuk.....","......kRRk......","......kqqk......",".....kqqqqk.....","....kqjjjjqk....","...kqjjGjjjqk...","..kqjjGGjjjjqk..","..kqjjjjjjjjqk..","..kqwwwwwwwwqk..","..kqwRwRwRwwqk..","..kqjjjjjjjjqk..","...kqjjjjjjqk...","....kkkkkkkk....","................"};
SP I_DRUG[16]={"................","......kkkk......",".....kyyyyk.....","......kkkk......","......kqqk......",".....kqqqqk.....",".....kqiqqk.....",".....kooook.....",".....koyook.....",".....kooeok.....",".....kooook.....",".....koyook.....",".....kooook.....","......kkkk......","................","................"};
SP I_GREN[16]={"................","........kk......",".......kgk......","......kkkkk.....",".....kmmmmmk....","....kmhmmmhmk...","....kmmmmmmmk...","....khmmmmmhk...","....kmmmmmmmk...","....kmhmmmhmk...",".....kmmmmmk....","......kkkkk.....","................","................","................","................"};
SP I_TOOL[16]={"................","...kk...........","..kgk...........","..kglk..........","...kglk.........","....kglk........",".....kglk.......","......kglkk.....",".......kgyyk....",".......kyyyyk...","........kyyyyk..",".........kyyk...","..........kk....","................","................","................"};
SP I_AMMO[16]={"................","................","...kk.kk.kk.....","..kyyk.kyyk.....","..kyykkkyykkk...","..koookoookyyk..","..koookoookyyk..","..koookoookook..","..koookoookook..","..kbbbkbbbkook..","..kkkkkkkkkbbbk.","...........kkk..","................","................","................","................"};
SP I_FUEL[16]={"................","......kkkk......",".....kyyyyk.....","....kkkkkkkk....","....kyVVvVyk....","....kyVviVyk....","....kyvivvyk....","....kyviEvyk....","....kyvivvyk....","....kyVviVyk....","....kyVVvVyk....","....kkkkkkkk....",".....kyyyyk.....","......kkkk......","................","................"};
SP I_CARM[16]={"................",".kkkk...........","klllgk..........","klggggk.........","kgggcggk........",".kgggggk........","..kkcgglk.......","....kgglgk......",".....kglggk.....","......kgEggk....",".......kgggglk..","........kglkllk.",".........kk.klk.","............kk..","................","................"};
SP I_CLEG[16]={"................","....kkkkk.......","...kllgggk......","...klgggk.......","....kgcgk.......","....kgggk.......",".....kEk........","....kgggk.......","....klggk.......","....klggk.......","....kgcgk.......","....kgggk.......","...kgggggkk.....","..kllggggggk....","..kkkkkkkkkk....","................"};
SP I_CCORE[16]={"................","................","...kkk...kkk....","..kRRRk.kRRRk...",".kRwRRRkRRRRRk..",".kRRRRRRRRRRRk..",".kRRRRREERRRRk..","..kRRREwwERRk...","...kRRREERRk....","....kRRRRRk.....",".....kRRRk......","......kRk.......",".......k........","................","................","................"};
SP I_COPTIC[16]={"................","................","................","....kkkkkkk.....","..kkgggggggkk...",".kgglkkkkklggk..","kgglkeeeeeklggk.","kglkeeEwEeeklgk.","kglkeeEEEeeklgk.","kgglkeeeeeklggk.",".kgglkkkkklggk..","..kkgggggggkk...","....kkkkkkk.....","................","................","................"};
#undef SP

void BuildArt(){
  int rows=(2*SP_COUNT+ACOLS-1)/ACOLS;
  ATL=GenImageColor(ACOLS*TS,rows*TS,BLANK);
  ProcTiles();
  Spr(SP_HUMAN,S_HUMAN,nullptr,true); Spr(SP_KHARN,S_KHARN,nullptr,true); Spr(SP_SKRIT,S_SKRIT,nullptr,true);
  Spr(SP_VEL,S_VEL,nullptr,true); Spr(SP_CHASSIS,S_CHASSIS,nullptr,true); Spr(SP_GORVAK,S_GORVAK,nullptr,true);
  Spr(SP_HUSK,S_HUSK); Spr(SP_SPITTER,S_SPITTER); Spr(SP_BLOATER,S_BLOATER); Spr(SP_STALKER,S_STALKER); Spr(SP_WRETCH,S_WRETCH); Spr(SP_BROOD,S_BROOD);
  Spr(SP_THUG,S_REAVER,"aRzg"); Spr(SP_GUNNER,S_REAVER,"adzg"); Spr(SP_SCATTER,S_REAVER,"arzl"); Spr(SP_PYRO,S_REAVER,"arzoeo"); Spr(SP_CHIEF,S_DRAGON);
  Spr(SP_DRONE,S_DRONE); Spr(SP_TURRET,S_TURRET); Spr(SP_MECH,S_MECH); Spr(SP_HUNTER,S_HUNTER); Spr(SP_PRIME,S_PRIME); Spr(SP_DECOY,S_DECOY);
  Spr(SP_AUTOTURRET,S_TURRET,"eEgB");
  Spr(SP_CRATE,S_CRATE); Spr(SP_COVER,S_CRATE,"mlyg"); Spr(SP_BARREL,S_BARREL); Spr(SP_GAS,S_GAS);
  Spr(SP_TERMINAL,S_TERM); Spr(SP_TERMINAL_OFF,S_TERM,"cRGxnk");
  Spr(SP_GENERATOR,S_GEN); Spr(SP_GENERATOR_OFF,S_GEN,"cdEn");
  Spr(SP_LOCKER,S_LOCKER); Spr(SP_LOCKER_OPEN,S_LOCKER,"eGdk");
  Spr(SP_MEDST,S_MEDST); Spr(SP_MEDST_OFF,S_MEDST,"RgcdEd");
  Spr(SP_PIPE,S_PIPE); Spr(SP_PIPE_BRK,S_PIPEB);
  Spr(SP_TABLE,S_TABLE); Spr(SP_TABLE_FLIP,S_TABLEF); Spr(SP_CORE,S_CORE); Spr(SP_CORPSE,S_CORPSE); Spr(SP_LOOT,S_LOOT); Spr(SP_MINE,S_MINE);
  Spr(SP_I_BLADE,I_BLADE); Spr(SP_I_PISTOL,I_PISTOL); Spr(SP_I_RIFLE,I_RIFLE); Spr(SP_I_SHOTGUN,I_SHOTGUN); Spr(SP_I_HEAVY,I_HEAVY);
  Spr(SP_I_ENERGY,I_ENERGY); Spr(SP_I_PSI,I_PSI); Spr(SP_I_ARMOR,I_ARMOR); Spr(SP_I_HELM,I_HELM); Spr(SP_I_IMPLANT,I_IMPLANT);
  Spr(SP_I_TRINKET,I_TRINKET); Spr(SP_I_RELIC,I_RELIC); Spr(SP_I_MED,I_MED); Spr(SP_I_DRUG,I_DRUG); Spr(SP_I_GREN,I_GREN);
  Spr(SP_I_TOOL,I_TOOL); Spr(SP_I_AMMO,I_AMMO); Spr(SP_I_FUEL,I_FUEL);
  Spr(SP_I_CARM,I_CARM); Spr(SP_I_CLEG,I_CLEG); Spr(SP_I_CCORE,I_CCORE); Spr(SP_I_COPTIC,I_COPTIC);
  ATLAS=LoadTextureFromImage(ATL);
  SetTextureFilter(ATLAS,TEXTURE_FILTER_POINT);
}

bool HasMask(int id){ return id>=0&&id<SP_COUNT&&MASKED[id]; }
void DrawSpr(int id,float x,float y,Color tint,bool flip,float scale){
  int cx,cy; CellXY(id,cx,cy);
  Rectangle src{(float)cx,(float)cy,flip?-16.f:16.f,16.f};
  DrawTexturePro(ATLAS,src,{floorf(x),floorf(y),16*scale,16*scale},{0,0},0,tint);
}
void DrawMask(int id,float x,float y,Color tint,bool flip,float scale){
  if(!HasMask(id)) return; int cx,cy; CellXY(SP_COUNT+id,cx,cy);
  Rectangle src{(float)cx,(float)cy,flip?-16.f:16.f,16.f};
  DrawTexturePro(ATLAS,src,{floorf(x),floorf(y),16*scale,16*scale},{0,0},0,tint);
}

// ---------------------------------------------------------------- text & widgets
void Tx(const string& s,float x,float y,Color c,int size){ DrawTextEx(GetFontDefault(),s.c_str(),{floorf(x),floorf(y)},(float)size,(float)size/10.f,c); }
int TW(const string& s,int size){ return (int)MeasureTextEx(GetFontDefault(),s.c_str(),(float)size,(float)size/10.f).x; }
void TxC(const string& s,float cx,float y,Color c,int size){ Tx(s,cx-TW(s,size)/2,y,c,size); }
int TxWrap(const string& s,float x,float y,int w,Color c,int lh){
  int lines=0; size_t i=0;
  while(i<=s.size()){
    size_t nl=s.find('\n',i); string para=s.substr(i,nl==string::npos?string::npos:nl-i);
    string line; size_t j=0;
    while(j<=para.size()){
      size_t sp=para.find(' ',j); string word=para.substr(j,sp==string::npos?string::npos:sp-j);
      string trial=line.empty()?word:line+" "+word;
      if(TW(trial)>w && !line.empty()){ Tx(line,x,y+lines*lh,c); lines++; line=word; } else line=trial;
      if(sp==string::npos) break; j=sp+1;
    }
    Tx(line,x,y+lines*lh,c); lines++;
    if(nl==string::npos) break; i=nl+1;
  }
  return lines*lh;
}
bool UIBLOCK=false;
bool Hover(Rectangle r){ return !UIBLOCK&&CheckCollisionPointRec(MV,r); }
void PanelR(Rectangle r,Color fill,Color edge){
  DrawRectangleRec(r,fill); DrawRectangleLinesEx(r,1,edge);
  DrawRectangle((int)r.x+1,(int)r.y+1,(int)r.width-2,1,ColorAlpha(WHITE,0.04f));
  // bronze corner brackets (Imperial fittings) and a lantern-red rivet top centre on big panels
  Ornament(r,{150,110,60,255});
  if(r.width>=160&&r.height>=60){ DrawRectangle((int)(r.x+r.width/2)-2,(int)r.y-1,5,3,{30,20,18,255}); DrawRectangle((int)(r.x+r.width/2)-1,(int)r.y,3,1,{230,60,40,255}); }
}
bool Btn(Rectangle r,const string& label,bool enabled,Color hl){
  bool h=enabled&&Hover(r);
  DrawRectangleRec(r,h?P::panel2:P::panel); DrawRectangleLinesEx(r,1,h?hl:P::line);
  if(h){ DrawRectangle((int)r.x,(int)r.y,2,(int)r.height,hl); DrawRectangle((int)(r.x+r.width)-2,(int)r.y,2,(int)r.height,ColorAlpha(hl,0.5f)); }
  else if(enabled){ DrawPixel((int)r.x+1,(int)r.y+1,{150,110,60,255}); DrawPixel((int)(r.x+r.width)-2,(int)r.y+1,{150,110,60,255}); DrawPixel((int)r.x+1,(int)(r.y+r.height)-2,{150,110,60,255}); DrawPixel((int)(r.x+r.width)-2,(int)(r.y+r.height)-2,{150,110,60,255}); }
  TxC(label,r.x+r.width/2,r.y+(r.height-10)/2+1,enabled?(h?WHITE:P::ink):P::faint);
  if(h&&LCLK){ EatClick(); SFX_Play(SFX_CLICK,0.6f); return true; }
  return false;
}
void Bar(float x,float y,float w,float h,float v,float mx,Color c){
  DrawRectangle((int)x,(int)y,(int)w,(int)h,{8,8,10,255});
  float f=mx>0?std::max(0.f,std::min(1.f,v/mx)):0; DrawRectangle((int)x+1,(int)y+1,(int)((w-2)*f),(int)h-2,c);
  for(int i=4;i<w;i+=5) DrawRectangle((int)x+i,(int)y+1,1,(int)h-2,ColorAlpha(BLACK,0.35f));
}
