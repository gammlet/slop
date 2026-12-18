// VOIDHAUL - high-res pixel world art for the 2D mission view.
// Every tile is painted from 32x32 source pixels. All static art (floors per environment x room theme,
// autotiled wall caps, wall faces with detail variants, doors, windows, water, decals and every prop
// state) is procedurally generated into one atlas at startup; per frame we composite a few atlas quads
// per tile and add small animated primitives (screens, lights, water, bubbles, beacons) on top.
// The world is drawn inside a zoom-2 Camera2D, so 32 source px land on 16 world units and every
// primitive placed on a 0.5 world-unit grid hits an exact pixel.
#include "core.h"

namespace {

// ================================================================ atlas canvas
constexpr int AW=2048, SCOLS=AW/32, SPITCH=48, AROWS=40;
std::vector<Color> PIX; int nslot=0, maxRow=0;
Texture2D TEX{};
struct Slot{ short x=0,y=0; };
struct Tgt{ Color* p=nullptr; int stride=0, ox=0, oy=0, w=0, h=0; } G;
std::vector<Color> TMP; int tmpW=0;

Slot NewSlot(){ int i=nslot++; if(i>=SCOLS*AROWS) i=SCOLS*AROWS-1; maxRow=std::max(maxRow,i/SCOLS); Slot s; s.x=(short)((i%SCOLS)*32); s.y=(short)((i/SCOLS)*SPITCH); return s; }
void Use(Slot s,int h=32){ G.p=PIX.data(); G.stride=AW; G.ox=s.x; G.oy=s.y; G.w=32; G.h=h; }
void UseTmp(int w,int h){ TMP.assign((size_t)w*h,BLANK); tmpW=w; G.p=TMP.data(); G.stride=w; G.ox=0; G.oy=0; G.w=w; G.h=h; }
void CopyTmp(int sx,int sy,Slot d){ for(int y=0;y<32;y++) for(int x=0;x<32;x++) PIX[(size_t)(d.y+y)*AW+d.x+x]=TMP[(size_t)(sy+y)*tmpW+sx+x]; }

inline unsigned char CL(int v){ return (unsigned char)(v<0?0:v>255?255:v); }
inline Color C(int r,int g,int b,int a=255){ return {CL(r),CL(g),CL(b),CL(a)}; }
inline Color SH(Color c,int d){ return C(c.r+d,c.g+d,c.b+d,c.a); }
inline Color MX(Color a,Color b,float t){ return C((int)lroundf(a.r+(b.r-a.r)*t),(int)lroundf(a.g+(b.g-a.g)*t),(int)lroundf(a.b+(b.b-a.b)*t),(int)lroundf(a.a+(b.a-a.a)*t)); }
inline Color AL(Color c,int a){ c.a=CL(a); return c; }
inline int HN(int x,int y,int s){ return (int)(Hash((uint32_t)(x*7919+s*104729+13),(uint32_t)(y*6151+s*31+7))%1000u); }
const Color INK{8,8,11,255};

void PX(int x,int y,Color c){
  if(c.a==0||x<0||y<0||x>=G.w||y>=G.h) return;
  Color& d=G.p[(size_t)(G.oy+y)*G.stride+G.ox+x];
  if(c.a==255||d.a==0){ d=c; return; }
  float a=c.a/255.f, db=d.a/255.f*(1-a), oa=a+db;
  d={CL((int)((c.r*a+d.r*db)/oa+0.5f)),CL((int)((c.g*a+d.g*db)/oa+0.5f)),CL((int)((c.b*a+d.b*db)/oa+0.5f)),CL((int)(oa*255+0.5f))};
}
Color GP(int x,int y){ if(x<0||y<0||x>=G.w||y>=G.h) return BLANK; return G.p[(size_t)(G.oy+y)*G.stride+G.ox+x]; }
void SETP(int x,int y,Color c){ if(x<0||y<0||x>=G.w||y>=G.h) return; G.p[(size_t)(G.oy+y)*G.stride+G.ox+x]=c; }
void RC(int x,int y,int w,int h,Color c){ for(int j=y;j<y+h;j++) for(int i=x;i<x+w;i++) PX(i,j,c); }
void HL(int x,int y,int w,Color c){ RC(x,y,w,1,c); }
void VL(int x,int y,int h,Color c){ RC(x,y,1,h,c); }
void RCO(int x,int y,int w,int h,Color c){ HL(x,y,w,c); HL(x,y+h-1,w,c); VL(x,y+1,h-2,c); VL(x+w-1,y+1,h-2,c); }
void LN(int x0,int y0,int x1,int y1,Color c){ int dx=abs(x1-x0), sx=x0<x1?1:-1, dy=-abs(y1-y0), sy=y0<y1?1:-1, e=dx+dy;
  for(int g=0;g<400;g++){ PX(x0,y0,c); if(x0==x1&&y0==y1) break; int e2=2*e; if(e2>=dy){ e+=dy; x0+=sx; } if(e2<=dx){ e+=dx; y0+=sy; } } }
void ELL(float cx,float cy,float rx,float ry,Color c){
  for(int y=(int)floorf(cy-ry);y<=(int)ceilf(cy+ry);y++) for(int x=(int)floorf(cx-rx);x<=(int)ceilf(cx+rx);x++){
    float dx=(x+0.5f-cx)/rx, dy=(y+0.5f-cy)/ry; if(dx*dx+dy*dy<=1) PX(x,y,c); } }
void DISC(float cx,float cy,float r,Color c){ ELL(cx,cy,r,r,c); }
void RING(float cx,float cy,float r0,float r1,Color c){
  for(int y=(int)floorf(cy-r1);y<=(int)ceilf(cy+r1);y++) for(int x=(int)floorf(cx-r1);x<=(int)ceilf(cx+r1);x++){
    float d=sqrtf((x+0.5f-cx)*(x+0.5f-cx)+(y+0.5f-cy)*(y+0.5f-cy)); if(d>=r0&&d<=r1) PX(x,y,c); } }
void SOFT(float cx,float cy,float rx,float ry,Color c,int amax){
  for(int y=(int)floorf(cy-ry);y<=(int)ceilf(cy+ry);y++) for(int x=(int)floorf(cx-rx);x<=(int)ceilf(cx+rx);x++){
    float dx=(x+0.5f-cx)/rx, dy=(y+0.5f-cy)/ry, d=dx*dx+dy*dy; if(d<1) PX(x,y,AL(c,(int)(amax*(1-d)))); } }
void NZ(int x,int y,int w,int h,Color b,int amp,int seed){ for(int j=y;j<y+h;j++) for(int i=x;i<x+w;i++) PX(i,j,SH(b,HN(i,j,seed)%(2*amp+1)-amp)); }
void BEV(int x,int y,int w,int h,Color b,int hi=14,int lo=-16){ RC(x,y,w,h,b); HL(x,y,w,SH(b,hi)); VL(x,y+1,h-1,SH(b,hi/2)); HL(x+1,y+h-1,w-1,SH(b,lo)); VL(x+w-1,y+1,h-2,SH(b,lo/2)); }
void BOLT(int x,int y,Color b){ PX(x,y,SH(b,34)); PX(x+1,y,SH(b,10)); PX(x,y+1,SH(b,-4)); PX(x+1,y+1,SH(b,-30)); }
void STRIPES(int x,int y,int w,int h,int per,Color a,Color b){ for(int j=y;j<y+h;j++) for(int i=x;i<x+w;i++) PX(i,j,(((i+j+64)/per)&1)?a:b); }
void GLYPH(int x,int y,uint32_t h,Color c){ int n=0; for(int k=0;k<15;k++) if((h>>k)&1){ PX(x+k%3,y+k/3,c); n++; } if(n<4){ VL(x+1,y,5,c); HL(x,y+2,3,c); } }
void CYLV(int x,int y,int w,int h,Color c,int amp=26){ for(int i=0;i<w;i++){ float t=(i+0.5f)/w; int d=(int)(amp*(0.55f-fabsf(t-0.36f)*1.9f)); VL(x+i,y,h,SH(c,d)); } }
void CYLH(int x,int y,int w,int h,Color c,int amp=26){ for(int j=0;j<h;j++){ float t=(j+0.5f)/h; int d=(int)(amp*(0.55f-fabsf(t-0.36f)*1.9f)); HL(x,y+j,w,SH(c,d)); } }
void SCUFFS(int W,int seed,int n){ for(int k=0;k<n;k++){ int x=HN(k,1,seed)%W, y=HN(k,2,seed)%W, l=3+HN(k,3,seed)%6, dir=HN(k,4,seed)%3;
  LN(x,y,x+l,y+(dir-1)*l/2,HN(k,5,seed)%2?C(255,255,255,16):C(0,0,0,34)); } }
void SEAMS(int x,int y,int w,int h,Color b){ HL(x,y,w,SH(b,-15)); VL(x,y,h,SH(b,-15)); HL(x+1,y+1,w-2,SH(b,5)); VL(x+1,y+1,h-2,SH(b,5)); HL(x+1,y+h-1,w-1,SH(b,-5)); VL(x+w-1,y+1,h-1,SH(b,-5)); }
void OUTLINE(Color oc){
  std::vector<uint8_t> a((size_t)G.w*G.h); for(int y=0;y<G.h;y++) for(int x=0;x<G.w;x++) a[(size_t)y*G.w+x]=GP(x,y).a;
  auto A=[&](int x,int y)->int{ return (x<0||y<0||x>=G.w||y>=G.h)?0:a[(size_t)y*G.w+x]; };
  for(int y=0;y<G.h;y++) for(int x=0;x<G.w;x++) if(!A(x,y)&&(A(x-1,y)>=140||A(x+1,y)>=140||A(x,y-1)>=140||A(x,y+1)>=140)) SETP(x,y,oc); }
void SHADOW(float cx,float cy,float rx,float ry,int amax){
  for(int y=(int)floorf(cy-ry);y<=(int)ceilf(cy+ry);y++) for(int x=(int)floorf(cx-rx);x<=(int)ceilf(cx+rx);x++){
    float dx=(x+0.5f-cx)/rx, dy=(y+0.5f-cy)/ry, d=dx*dx+dy*dy; if(d<1&&GP(x,y).a==0) SETP(x,y,C(0,0,0,(int)(amax*(1-d*d)))); } }

// ================================================================ palettes (kept in step with render3d ENVL)
struct EP{ Color fl,fl2,wall,wall2,trim,stripe,lamp,water,pipe,grime; };
const EP EPS[ENV_COUNT]={
  /*undertier*/ {{38,40,50,255},{48,42,54,255},{70,64,76,255},{60,64,74,255},{96,88,108,255},{255,64,176,255},{210,170,255,255},{30,28,58,255},{70,66,74,255},{14,10,18,255}},
  /*spire*/     {{208,210,206,255},{160,206,186,255},{224,226,220,255},{198,218,208,255},{206,170,86,255},{80,196,156,255},{226,242,255,255},{120,196,176,255},{214,178,90,255},{150,156,156,255}},
  /*overgrowth*/{{64,68,60,255},{52,80,56,255},{104,104,94,255},{88,96,84,255},{128,124,108,255},{180,100,255,255},{190,160,255,255},{44,70,64,255},{80,62,44,255},{22,30,20,255}},
  /*exile ark*/ {{80,62,50,255},{98,66,44,255},{98,74,60,255},{80,78,76,255},{152,120,76,255},{226,176,60,255},{255,168,90,255},{40,30,24,255},{132,76,44,255},{30,16,10,255}},
  /*the pale*/  {{166,160,142,255},{142,136,114,255},{172,166,148,255},{146,144,128,255},{114,106,86,255},{230,216,70,255},{255,238,140,255},{140,136,80,255},{110,104,88,255},{96,90,70,255}},
  /*essence*/   {{42,40,58,255},{48,52,82,255},{60,56,84,255},{52,54,78,255},{142,122,198,255},{170,90,255,255},{150,140,255,255},{70,40,150,255},{90,84,120,255},{16,10,26,255}}};

// ================================================================ atlas index
enum { FV_PLAIN,FV_PIPES,FV_CABLES,FV_VENT,FV_LIGHT,FV_SCREEN,FV_LOCKERS,FV_DAMAGE,FV_ENV,FV_SIGN, FV_EXT=FV_SIGN+RT_COUNT, FV_ENVB, FV_N };
Slot FLOOR[ENV_COUNT][RT_COUNT][4][4], GRATE[ENV_COUNT][3][2], CAP[ENV_COUNT][16], FACE[ENV_COUNT][FV_N];
Slot DOORH[ENV_COUNT][3], DOORV[ENV_COUNT][3], WINF[ENV_COUNT][2], WSTRIP[ENV_COUNT][2][3];
Slot SHUTF[ENV_COUNT], SHUTS[ENV_COUNT][3], VENTF[ENV_COUNT], VENTC[ENV_COUNT], ALKF[ENV_COUNT][2], ALKT[ENV_COUNT][2];
Slot WATER[ENV_COUNT][3], RUBBLE[ENV_COUNT][2], EXTRACT;
Slot RUG[3][16], HAZ, CABLE[3], DRAIN, PAPERS[2], BONES[2], OIL[2], ARROW[5], GRILLE, LSTRIP[2], CRACKS[2], SEAT[5], ENVD[ENV_COUNT][3];
Slot CRATE[3][2], BARREL[3], GASC[2], TERM[4], GEN[2], LOCKER[2][3], MEDST[2], PIPE[2][2], TABLE[3], CORE, CORPSE[2], LOOTP[2], MINE, COVER;
Slot BUNK[3][4], CONSOLE[2][4], SHELF[3], TANK[2], PLANTER[2], MACHINE[4], MACHINED, BENCH[2];

// face variant weights per room theme: plain pipes cables vent light screen lockers damage env sign
const uint8_t FW[RT_COUNT][10]={
  {30,12,10,8,14,4,2,6,10,4}, {30,4,4,6,14,4,20,4,8,6}, {28,6,4,12,16,4,4,4,10,12}, {28,10,8,6,12,2,4,8,10,12}, {30,4,2,6,16,14,6,2,6,14},
  {26,8,8,6,12,20,4,2,6,8}, {14,26,20,10,8,4,0,8,6,4}, {20,4,6,4,14,30,2,2,8,10}, {24,4,4,4,10,4,28,6,6,10}, {22,22,6,8,12,4,0,4,14,8}};

// ================================================================ floors (64x64 macro blocks, sliced into 4 tiles)
// abstract brush-stroke script (Ninefold-style glyph): strokes inside a w x h box
void STROKES(int x,int y,int w,int h,uint32_t s,Color c){
  int n=2+s%3; for(int i=0;i<n;i++){ uint32_t g=(s>>(i*5+2))&31;
    switch(g%5){
      case 0: HL(x,y+(int)((g>>3)%3)*(h-1)/2,w,c); break;
      case 1: VL(x+(int)((g>>3)%3)*(w-1)/2,y,h,c); break;
      case 2: if((g>>3)&1) LN(x,y,x+w-1,y+h-1,c); else LN(x+w-1,y,x,y+h-1,c); break;
      case 3: PX(x+((g>>3)&1?w-1:0),y+1,c); PX(x+((g>>3)&1?w-1:0),y+2,c); break;
      default: HL(x,y+h-1,w,c); VL(x,y,h,c); break; } }
}
void GLYPHCOL(int x,int y,int w,int rows,uint32_t s,Color c){ for(int r=0;r<rows;r++) STROKES(x,y+r*(w+1),w,w,Hash(s+r*13,r*7+1),c); }
Color NEON(int i){ return (i&1)? C(255,70,180) : C(60,228,255); }
void Crack2(int x,int y,int sd,int n,Color k){ for(int s=0;s<n;s++){ int nx=x+2+HN(s,1,sd)%4, ny=y+HN(s,2,sd)%7-3; LN(x,y,nx,ny,k); LN(x,y+1,nx,ny+1,C(255,255,255,24)); if(s==2) LN(nx,ny,nx+3,ny+4,k); x=nx; y=ny; } }
void Puddle(float cx,float cy,float rx,float ry,int sd){
  ELL(cx,cy,rx,ry,C(12,14,24,170)); ELL(cx,cy,rx-1.5f,ry-1,C(16,18,32,120));
  for(int k=0;k<2;k++){ Color nc=NEON(HN(k,1,sd)); int sx=(int)(cx-rx/2+HN(k,2,sd)%(int)std::max(1.f,rx)); VL(sx,(int)(cy-ry+2),(int)(ry*2-3),AL(nc,90)); VL(sx+1,(int)(cy-ry+3),(int)(ry*2-5),AL(nc,50)); }
  HL((int)(cx-rx+2),(int)(cy-ry+1),3,C(255,255,255,40)); }
void EnvAccent(int env,int sd){
  switch(env){
  case ENV_HULL: { Puddle(14+HN(1,1,sd)%36,14+HN(1,2,sd)%36,10,6,sd); for(int k=0;k<4;k++){ int x=HN(k,3,sd)%60, y=HN(k,4,sd)%60; RC(x,y,3,2,k%2?C(200,190,170,200):C(210,80,130,200)); } break; }
  case ENV_CRYO: { int cx=16+HN(2,1,sd)%32, cy=16+HN(2,2,sd)%32;
    for(int r=0;r<9;r++){ HL(cx-r,cy-8+r,r*2+1,C(214,176,86)); HL(cx-r,cy+8-r,r*2+1,C(214,176,86)); }
    for(int r=0;r<7;r++){ HL(cx-r,cy-6+r,r*2+1,C(150,204,178)); HL(cx-r,cy+6-r,r*2+1,C(150,204,178)); }
    for(int r=0;r<3;r++){ HL(cx-r,cy-2+r,r*2+1,C(214,176,86)); HL(cx-r,cy+2-r,r*2+1,C(214,176,86)); } break; }
  case ENV_BIO: { for(int k=0;k<3;k++){ float cx=8+HN(k,1,sd)%48, cy=8+HN(k,2,sd)%48; SOFT(cx,cy,7+HN(k,3,sd)%6,5+HN(k,4,sd)%4,C(54,104,44),110);
      for(int j=0;j<16;j++) PX((int)cx-5+HN(j,k,sd)%11,(int)cy-4+HN(j,k+9,sd)%9,HN(j,k,sd+1)%2?C(92,156,64):C(36,72,32)); }
    int x=HN(5,1,sd)%20, y=HN(5,2,sd)%64; for(int s=0;s<10;s++){ int nx=x+5+HN(s,3,sd)%3, ny=y+HN(s,4,sd)%5-2; LN(x,y,nx,ny,C(84,62,42)); LN(x,y+1,nx,ny+1,C(60,44,30)); LN(x,y-1,nx,ny-1,C(110,84,58)); x=nx; y=ny; }
    for(int k=0;k<5;k++){ int fx=4+HN(k,7,sd)%56, fy=4+HN(k,8,sd)%56; Color gc=k%3?C(190,120,255):C(120,255,170); SOFT(fx,fy,4,3,gc,60); PX(fx,fy,gc); PX(fx+1,fy,SH(gc,-40)); } break; }
  case ENV_FOUNDRY: { int x=6+HN(1,1,sd)%34, y=6+HN(1,2,sd)%38; Color pc=HN(1,3,sd)%2?C(124,72,42):C(90,90,88);
    BEV(x,y,20,14,pc,14,-20); BOLT(x+1,y+1,pc); BOLT(x+17,y+1,pc); BOLT(x+1,y+11,pc); BOLT(x+17,y+11,pc); SOFT(x+10,y+7,6,4,C(150,70,30),60);
    SOFT(12+HN(3,1,sd)%40,12+HN(3,2,sd)%40,9,7,C(8,6,4),110); break; }
  case ENV_SCRAP: { Crack2(4+HN(1,1,sd)%20,10+HN(1,2,sd)%44,sd,9,C(70,64,50,230)); Crack2(30+HN(2,1,sd)%20,6+HN(2,2,sd)%50,sd+3,6,C(70,64,50,230));
    SOFT(16+HN(3,1,sd)%32,16+HN(3,2,sd)%32,12,8,C(222,218,204),120); break; }
  case ENV_REACTOR: { int x=12+HN(1,1,sd)%40, y=12+HN(1,2,sd)%40; SOFT(x,y,14,14,C(150,90,255),40); RING(x,y,8,9.5f,C(170,110,255,220)); RING(x,y,5,5.8f,C(110,150,255,180));
    for(int i=0;i<8;i++){ float a=i*0.785f; PX(x+(int)(cosf(a)*7),y+(int)(sinf(a)*7),C(220,200,255)); } STROKES(x-2,y-2,5,5,Hash(sd,3),C(200,170,255)); break; }
  }
}
// lighter environment layer on every floor block (keeps the env readable in every room type)
void EnvOverlay(int env,int th,int sd){
  switch(env){
  case ENV_HULL: if(HN(1,9,sd)%3!=0) Puddle(10+HN(2,9,sd)%44,10+HN(3,9,sd)%44,6+HN(4,9,sd)%5,4+HN(5,9,sd)%3,sd+11); SCUFFS(64,sd+5,6);
    for(int y=0;y<64;y++) for(int x=0;x<64;x++) if(HN(x,y,sd+77)<30) PX(x,y,C(150,160,210,26)); break;
  case ENV_CRYO: if(th==RT_HALL||th==RT_BRIDGE||th==RT_QUARTERS||th==RT_MESS){ for(int o:{0,32}){ HL(0,o,64,C(214,176,86,200)); VL(o,0,64,C(214,176,86,200)); } }
    for(int k=0;k<2;k++){ int x=HN(k,1,sd+5)%50, y=HN(k,2,sd+5)%50; LN(x,y,x+10+HN(k,3,sd)%10,y+6+HN(k,4,sd)%8,C(150,150,150,60)); } break;
  case ENV_BIO: for(int k=0;k<2;k++) SOFT(8+HN(k,1,sd+9)%48,8+HN(k,2,sd+9)%48,8,5,C(50,96,40),70);
    if(HN(3,3,sd)%2){ int x=0,y=HN(4,4,sd)%64; for(int s=0;s<12;s++){ int nx=x+5+HN(s,3,sd+1)%3, ny=y+HN(s,4,sd+1)%5-2; LN(x,y,nx,ny,C(78,58,40)); LN(x,y+1,nx,ny+1,C(56,40,28)); x=nx; y=ny; } } break;
  case ENV_FOUNDRY: SOFT(12+HN(1,1,sd+3)%40,12+HN(1,2,sd+3)%40,9,6,C(130,62,26),70); break;
  case ENV_SCRAP: SOFT(10+HN(1,1,sd+3)%44,10+HN(1,2,sd+3)%44,12,8,C(220,216,200),90); if(HN(5,5,sd)%2) Crack2(4+HN(6,1,sd)%40,8+HN(6,2,sd)%48,sd+7,7,C(80,74,58,200)); break;
  case ENV_REACTOR: { Color vc=C(150,90,255,150); if(HN(1,1,sd)%2){ HL(0,1,64,vc); HL(0,2,64,C(90,50,180,90)); } else { VL(1,0,64,vc); VL(2,0,64,C(90,50,180,90)); } break; }
  }
}

void PaintFloor(int env,int th,int v){
  const EP& E=EPS[env]; int sd=env*1009+th*131+v*17; bool accent=v==3; if(v==3) v=2; else if(v==2) v=1; else if(v==1) v=3;
  UseTmp(64,64);
  switch(th){
  case RT_HALL: { Color b=E.fl; NZ(0,0,64,64,b,2,sd);
    if(v==0){ for(int p=0;p<2;p++){ SEAMS(p*32,0,32,64,b); for(int j:{3,30,59}){ BOLT(p*32+3,j,b); BOLT(p*32+27,j,b); } }
      for(int y=10;y<54;y+=5){ HL(40,y,16,SH(b,7)); HL(40,y+1,16,SH(b,-7)); } }
    else if(v==1){ for(int q=0;q<4;q++){ int ox=(q&1)*32, oy=(q>>1)*32; SEAMS(ox,oy,32,32,b); BOLT(ox+3,oy+3,b); BOLT(ox+27,oy+3,b); BOLT(ox+3,oy+27,b); BOLT(ox+27,oy+27,b); }
      BEV(38,38,20,20,SH(b,-3),9,-12); RCO(40,40,16,16,SH(b,-13)); HL(44,47,8,SH(b,16)); HL(44,48,8,SH(b,-16)); BOLT(41,41,b); BOLT(53,41,b); BOLT(41,53,b); BOLT(53,53,b); }
    else if(v==2){ for(int p=0;p<2;p++){ SEAMS(0,p*32,64,32,b); for(int i:{3,30,58}){ BOLT(i,p*32+3,b); BOLT(i,p*32+27,b); } } SCUFFS(64,sd,10); }
    else { SEAMS(0,0,64,64,b); HL(1,21,62,SH(b,-8)); HL(1,22,62,SH(b,4)); HL(1,43,62,SH(b,-8)); HL(1,44,62,SH(b,4)); for(int i:{3,59}) for(int j:{3,24,46,59}) BOLT(i,j,b); SOFT(20+HN(4,4,sd)%24,20+HN(5,5,sd)%24,14,9,C(0,0,0),14); }
    break; }
  case RT_QUARTERS: { Color b=MX(E.fl,C(110,84,60),0.45f);
    for(int s=0;s<8;s++){ Color sb=SH(b,HN(s,0,sd)%9-4); RC(0,s*8,64,8,sb);
      for(int k=0;k<5;k++){ int gx=HN(k,s,sd)%60, gy=s*8+2+HN(k,s+20,sd)%5; HL(gx,gy,3+HN(k,s+40,sd)%8,SH(sb,HN(k,s,sd+3)%2?4:-4)); }
      HL(0,s*8,64,SH(sb,-18)); HL(0,s*8+1,64,SH(sb,6));
      int j=4+(HN(s,1,sd)%20)+(s&1)*6; for(int jx:{0,j,j+32}) if(jx<63){ VL(jx,s*8+1,7,SH(sb,-16)); VL(jx+1,s*8+1,7,SH(sb,5)); PX(jx+3,s*8+4,SH(sb,-12)); } }
    if(v>=1) SOFT(32,30,26,18,C(255,236,210),14+v*5);
    if(v==2) SCUFFS(64,sd,8);
    break; }
  case RT_MESS: { Color a=MX(E.fl,C(140,136,124),0.42f), c2=MX(E.fl,C(38,40,44),0.35f); if(v==3){ a=MX(E.fl,C(150,128,100),0.42f); }
    for(int ty=0;ty<8;ty++) for(int tx=0;tx<8;tx++){ Color t=((tx+ty)&1)?a:c2; t=SH(t,HN(tx,ty,sd)%5-2); RC(tx*8,ty*8,8,8,t);
      HL(tx*8,ty*8,8,SH(t,-16)); VL(tx*8,ty*8,8,SH(t,-16)); HL(tx*8+1,ty*8+1,6,SH(t,5));
      if(HN(tx,ty,sd+1)<70){ PX(tx*8+6,ty*8+6,SH(t,-30)); PX(tx*8+7,ty*8+6,SH(t,-20)); PX(tx*8+6,ty*8+7,SH(t,-20)); } }
    if(v==1){ SOFT(20+HN(1,1,sd)%24,20+HN(1,2,sd)%24,8,5,C(96,62,30),80); SOFT(14+HN(2,1,sd)%36,14+HN(2,2,sd)%36,3,2,C(120,40,30),90); }
    if(v==2){ LN(8,52,30,40,C(16,16,18,170)); LN(30,40,38,45,C(16,16,18,170)); LN(30,40,33,30,C(16,16,18,150)); }
    break; }
  case RT_CARGO: { Color b=MX(E.fl,C(88,90,96),0.35f); NZ(0,0,64,64,b,2,sd);
    for(int j=1;j<62;j+=6) for(int i=((j/6)&1)*3+1;i<62;i+=6){ bool d=((i/3+j/6)&1);
      if(d){ LN(i,j+2,i+2,j,SH(b,18)); LN(i+1,j+2,i+2,j+1,SH(b,-14)); } else { LN(i,j,i+2,j+2,SH(b,18)); LN(i,j+1,i+1,j+2,SH(b,-14)); } }
    SEAMS(0,0,64,64,b); for(int i:{3,30,58}) for(int j:{3,30,58}) if(i!=30||j!=30) BOLT(i,j,b);
    if(v==1) for(int x=0;x<64;x++) if(HN(x,0,sd)%7) RC(x,54,1,3,C(196,162,52,150));
    if(v==2) for(int y=0;y<64;y++) if((y/3)%2==0){ RC(16,y,6,2,C(0,0,0,40)); RC(42,y,6,2,C(0,0,0,40)); }
    break; }
  case RT_MEDBAY: { Color b=MX(C(182,190,194),E.fl,0.28f);
    for(int ty=0;ty<4;ty++) for(int tx=0;tx<4;tx++){ Color t=SH(b,HN(tx,ty,sd)%7-3); RC(tx*16,ty*16,16,16,t);
      HL(tx*16,ty*16,16,SH(b,-32)); VL(tx*16,ty*16,16,SH(b,-32)); HL(tx*16+1,ty*16+1,14,SH(t,8)); VL(tx*16+1,ty*16+2,13,SH(t,5)); }
    if(v==2){ Color bl=C(64,124,200), bd=C(30,62,118); RC(27,15,10,34,bd); RC(15,27,34,10,bd); RC(28,16,8,32,bl); RC(16,28,32,8,bl); HL(28,16,8,SH(bl,34)); HL(16,28,32,SH(bl,24)); }
    if(v==1){ LN(36,4,44,12,SH(b,-46)); LN(44,12,42,20,SH(b,-46)); LN(44,12,50,14,SH(b,-40)); SOFT(12,44,6,4,C(150,40,36),50); }
    break; }
  case RT_LAB: { Color b=MX(C(142,152,160),E.fl,0.35f);
    for(int r=0;r<4;r++) for(int c=0;c<2;c++){ Color t=SH(b,HN(c,r,sd)%5-2); RC(c*32,r*16,32,16,t); SEAMS(c*32,r*16,32,16,t); }
    for(int y=0;y<64;y++) for(int x=0;x<64;x++) if(((x+y)%40)<3) PX(x,y,C(255,255,255,12));
    if(v==1){ Color g=MX(E.lamp,b,0.25f); HL(3,31,58,AL(g,190)); HL(3,32,58,AL(g,90)); HL(3,30,58,C(0,0,0,50)); }
    if(v==2){ BEV(26,22,12,8,SH(b,-26),8,-10); RC(29,25,2,2,INK); RC(33,25,2,2,INK); SOFT(46,46,7,4,C(60,160,140),40); }
    break; }
  case RT_ENGINE: { RC(0,0,64,64,C(10,10,12)); Color glow=MX(E.stripe,E.lamp,0.25f), body=C(36,36,40);
    auto condH=[&](int cy){ RC(0,cy-4,64,9,body); HL(0,cy-4,64,C(64,64,70)); HL(0,cy+4,64,C(18,18,20)); RC(0,cy-1,64,3,MX(glow,body,0.35f)); HL(0,cy,64,SH(glow,30)); for(int x=6;x<64;x+=16) RC(x,cy-5,3,11,C(56,56,60)); };
    auto condV=[&](int cx){ RC(cx-4,0,9,64,body); VL(cx-4,0,64,C(64,64,70)); VL(cx+4,0,64,C(18,18,20)); RC(cx-1,0,3,64,MX(glow,body,0.35f)); VL(cx,0,64,SH(glow,30)); for(int y=6;y<64;y+=16) RC(cx-5,y,11,3,C(56,56,60)); };
    condH(14); if(v==1) condV(32); condH(v==2?42:48);
    Color gb=MX(C(66,66,72),E.fl,0.3f);
    for(int y=0;y<64;y++) for(int x=0;x<64;x++){ if(x%4==0||y%4==0) PX(x,y,(y%4==0)?SH(gb,8):gb); else if(x%4==1||y%4==1) PX(x,y,C(0,0,0,110)); }
    RCO(0,0,64,64,SH(gb,-10)); HL(1,1,62,SH(gb,16)); VL(1,1,62,SH(gb,10)); for(int i:{3,59}) for(int j:{3,59}) BOLT(i,j,gb);
    break; }
  case RT_BRIDGE: { Color b=MX(C(30,34,46),E.fl,0.25f);
    for(int q=0;q<4;q++){ int ox=(q&1)*32, oy=(q>>1)*32; RC(ox,oy,32,32,SH(b,HN(q,0,sd)%5-2)); SEAMS(ox,oy,32,32,b); RCO(ox+4,oy+4,24,24,AL(E.trim,60)); }
    for(int y=0;y<64;y++) for(int x=0;x<64;x++) if(((x-y+64+sd%16)%56)<4) PX(x,y,C(255,255,255,14));
    if(v==1) for(int x=4;x<64;x+=8){ PX(x,31,MX(E.lamp,b,0.2f)); PX(x+1,31,MX(E.lamp,b,0.5f)); }
    if(v==2){ RING(32,32,9,10.5f,AL(E.trim,100)); LN(28,34,32,29,AL(E.trim,130)); LN(32,29,36,34,AL(E.trim,130)); }
    break; }
  case RT_ARMORY: { Color b=MX(C(46,46,52),E.fl,0.25f); NZ(0,0,64,64,b,2,sd);
    for(int cy=0;cy<8;cy++) for(int cx=0;cx<8;cx++){ int i=cx*8,j=cy*8;
      if((cx+cy)&1){ LN(i+2,j+5,i+5,j+2,SH(b,17)); LN(i+3,j+6,i+6,j+3,SH(b,-12)); } else { LN(i+2,j+2,i+5,j+5,SH(b,17)); LN(i+2,j+3,i+5,j+6,SH(b,-12)); } }
    SEAMS(0,0,64,64,b); Color red=C(150,38,34); if(v==0||v==3){ HL(2,60,60,AL(red,200)); HL(2,61,60,C(60,16,14,140)); } else { VL(60,2,60,AL(red,200)); VL(61,2,60,C(60,16,14,140)); }
    if(v==1){ STRIPES(48,6,12,12,4,C(200,196,188),red); RCO(48,6,12,12,INK); }
    if(v==2) SOFT(20+HN(1,1,sd)%24,20+HN(1,2,sd)%24,10,8,C(6,6,6),110);
    break; }
  case RT_HYDRO: default: { Color b=MX(C(66,82,68),E.fl,0.4f);
    for(int ty=0;ty<4;ty++) for(int tx=0;tx<4;tx++){ Color t=SH(b,HN(tx,ty,sd)%7-3); RC(tx*16,ty*16,16,16,t); HL(tx*16+1,ty*16+1,14,SH(t,6)); }
    for(int y=0;y<64;y++) for(int x=0;x<64;x++) if(x%16==0||y%16==0){ PX(x,y,SH(b,-24)); if(HN(x,y,sd)<240) PX(x,y,HN(x,y,sd+1)%2?C(72,124,50):C(48,92,38)); }
    SOFT(16+HN(1,1,sd)%32,16+HN(1,2,sd)%32,10,5,C(160,200,210),26); SOFT(16+HN(2,1,sd)%32,16+HN(2,2,sd)%32,6,3,C(160,200,210),30);
    if(v==2){ ELL(30,36,12,7,C(28,42,40)); ELL(30,35,11,6,C(40,62,60)); HL(24,32,6,C(255,255,255,60)); for(int k=0;k<10;k++) PX(18+HN(k,3,sd)%26,28+HN(k,4,sd)%16,C(80,140,52)); }
    break; }
  }
  // pull room-theme colours toward the environment palette
  if(th!=RT_HALL){ const float PULL[ENV_COUNT]={0.25f,0.5f,0.3f,0.3f,0.45f,0.35f}; float k=PULL[env]; for(int y=0;y<64;y++) for(int x=0;x<64;x++){ Color c=GP(x,y); SETP(x,y,MX(c,AL(E.fl,c.a),k)); } }
  EnvOverlay(env,th,sd+v*3);
  if(accent||(v==1&&env==ENV_BIO)) EnvAccent(env,sd+v);
  // whole-block tone drift so neighbouring blocks never read as identical boxes
  { int d=HN(sd,v,77)%7-3; if(d) for(int y=0;y<64;y++) for(int x=0;x<64;x++){ Color c=GP(x,y); SETP(x,y,SH(c,d)); } }
}

// ================================================================ grate corridors
void PaintGrate(int env,int o,int v){
  const EP& E=EPS[env]; int sd=env*77+o*13+v;
  RC(0,0,32,32,C(8,8,10));
  Color pc=E.pipe, pc2=MX(E.wall,C(124,128,136),0.4f);
  auto pipeV=[&](int x,int w,Color c){ CYLV(x,0,w,32,c,30); for(int y=4;y<32;y+=14) RC(x-1,y,w+2,2,SH(c,-34)); };
  auto pipeH=[&](int y,int w,Color c){ CYLH(0,y,32,w,c,30); for(int x=4;x<32;x+=14) RC(x,y-1,2,w+2,SH(c,-34)); };
  if(o==0||o==2){ pipeV(5,5,pc); pipeV(20,4,pc2); VL(14,0,32,C(116,40,34)); VL(15,0,32,C(60,24,20)); }
  if(o==1||o==2){ pipeH(5,5,pc); pipeH(20,4,pc2); HL(0,14,32,C(116,40,34)); HL(0,15,32,C(60,24,20)); }
  if(env==ENV_REACTOR){ if(o!=1) VL(21,0,32,C(170,90,255,220)); else HL(0,21,32,C(170,90,255,220)); }
  if(env==ENV_HULL){ if(o!=1){ VL(14,0,32,C(255,70,180,90)); } else HL(0,14,32,C(60,228,255,90)); for(int k=0;k<12;k++) PX(HN(k,1,sd)%32,HN(k,2,sd)%32,C(120,140,200,120)); }
  if(env==ENV_CRYO) for(int k=0;k<30;k++) PX(HN(k,1,sd)%32,HN(k,2,sd)%32,C(150,204,178,120));
  if(env==ENV_BIO) for(int k=0;k<40;k++) PX(HN(k,1,sd)%32,HN(k,2,sd)%32,HN(k,3,sd)%4==0?C(190,120,255):HN(k,3,sd)%2?C(70,130,50):C(110,170,60));
  if(env==ENV_SCRAP) for(int k=0;k<40;k++) PX(HN(k,1,sd)%32,HN(k,2,sd)%32,C(220,214,196,160));
  Color gb=MX(C(74,76,82),E.wall,0.35f);
  for(int y=0;y<32;y++) for(int x=0;x<32;x++){
    bool bar = o==1? (x%4==0||y%8==0) : o==0? (y%4==0||x%8==0) : (x%4==0||y%4==0);
    if(bar) PX(x,y,((o==1?x:y)%4==0)?SH(gb,(HN(x,y,sd)%5)+6):SH(gb,HN(x,y,sd)%5-2));
    else if((o==1&&x%4==1)||(o!=1&&y%4==1)) PX(x,y,C(0,0,0,120)); }
  if(v==1){ BEV(10,10,12,12,SH(gb,-6),12,-16); BOLT(11,11,gb); BOLT(19,11,gb); BOLT(11,19,gb); BOLT(19,19,gb); HL(13,16,6,SH(gb,-20)); }
}

// ================================================================ wall caps (autotiled) and faces
void PaintCap(int env,int m){
  const EP& E=EPS[env]; bool N=m&1, Ea=m&2, S=m&4, Wd=m&8; int h=S?12:32;
  const float CAPDK[ENV_COUNT]={0.55f,0.22f,0.5f,0.55f,0.32f,0.55f}; Color base=MX(E.wall,C(8,9,12),CAPDK[env]); NZ(0,0,32,h,base,2,m*13+env);
  int x0=Wd?4:0, x1=Ea?28:32, y0=N?4:0, y1=S?h-3:h;
  Color pl=SH(base,8); RC(x0,y0,x1-x0,y1-y0,pl);
  for(int y=y0;y<y1;y++) for(int x=x0;x<x1;x++) if(HN(x,y,m+env*31)<14) PX(x,y,SH(pl,-6));
  if(Wd) VL(x0,y0,y1-y0,SH(pl,12)); if(N) HL(x0,y0,x1-x0,SH(pl,12)); if(Ea) VL(x1-1,y0,y1-y0,SH(pl,-9)); if(S) HL(x0,y1-1,x1-x0,SH(pl,-9));
  bool vert=!S&&!N&&(Ea||Wd); // a wall running north-south
  if(vert){ for(int y=4;y<32;y+=8) BOLT(15,y,pl); } else if(h==32&&!Ea&&!Wd){ for(int x=4;x<32;x+=8) BOLT(x,15,pl); } else { for(int x=4;x<32;x+=8) BOLT(x,(y0+y1)/2,pl); }
  Color hi=MX(E.trim,base,0.3f);
  if(N){ HL(0,0,32,INK); HL(0,1,32,hi); }
  if(Wd){ VL(0,0,h,INK); VL(1,N?1:0,h-(N?1:0),hi); }
  if(Ea){ VL(31,0,h,INK); VL(30,N?1:0,h-(N?1:0),SH(hi,-36)); }
  if(S){ HL(0,h-2,32,SH(hi,8)); HL(0,h-1,32,MX(E.trim,C(255,255,255),0.15f)); if(Wd) PX(0,h-1,INK); if(Ea) PX(31,h-1,INK); }
  switch(env){
  case ENV_HULL: for(int k=0;k<3;k++){ int y=y0+2+HN(k,1,m+60)%std::max(1,y1-y0-3); HL(x0,y,x1-x0,k==1?C(110,30,30,200):C(20,20,24,200)); }
    if(HN(1,2,m+61)%3==0){ RC(10,y0+2,8,std::min(5,y1-y0-3),C(80,84,90)); DISC(14,y0+4,1.5f,C(30,30,34)); } break;
  case ENV_CRYO: { int a=x0+2,b=x1-3,c=y0+2,d=y1-3; if(b>a&&d>c){ HL(a,c,b-a+1,C(214,176,86)); HL(a,d,b-a+1,C(214,176,86)); VL(a,c,d-c+1,C(214,176,86)); VL(b,c,d-c+1,C(214,176,86)); } break; }
  case ENV_BIO: for(int k=0;k<40;k++){ int x=HN(k,1,m+50)%32, y=HN(k,2,m+50)%h; PX(x,y,HN(k,3,m)%2?C(66,120,50):C(48,96,40)); }
    if(N||S) for(int k=0;k<12;k++){ int x=HN(k,1,m+51)%32; PX(x,S?h-3:2,C(80,140,52)); PX(x+1,S?h-3:2,C(56,104,40)); }
    if(HN(2,2,m+52)%3==0){ int fx=6+HN(3,3,m)%20, fy=std::min(h-3,3+HN(4,4,m)%8); PX(fx,fy,C(190,120,255)); PX(fx+1,fy,C(160,90,230)); PX(fx,fy+1,C(120,255,170)); } break;
  case ENV_FOUNDRY: for(int k=0;k<3;k++){ int x=x0+HN(k,1,m+70)%std::max(1,x1-x0-8), y=y0+HN(k,2,m+70)%std::max(1,y1-y0-5); BEV(x,y,8,5,HN(k,3,m)%2?C(118,68,40):C(86,86,84),10,-14); } break;
  case ENV_SCRAP: for(int k=0;k<30;k++){ int x=HN(k,1,m+80)%32, y=HN(k,2,m+80)%h; PX(x,y,C(214,208,190,180)); } break;
  case ENV_REACTOR: { int y=(y0+y1)/2; if(vert) VL(15,0,h,C(150,90,255,170)); else HL(x0,y,x1-x0,C(150,90,255,170)); break; }
  }
}

void PaintSign(int th,int env){
  const EP& E=EPS[env]; int x=7,y=15,w=18,h=9;
  auto plate=[&](Color c){ BEV(x,y,w,h,c,16,-26); RCO(x-1,y-1,w+2,h+2,C(10,10,12,200)); };
  switch(th){
  case RT_MEDBAY: plate(C(214,218,222)); RC(x+7,y+2,4,5,C(190,40,36)); RC(x+6,y+3,6,3,C(190,40,36)); GLYPH(x+1,y+2,0x5A5A,C(60,110,190)); GLYPH(x+14,y+2,0x2D6B,C(60,110,190)); break;
  case RT_ENGINE: plate(C(206,170,48)); for(int i=0;i<5;i++) HL(x+9-i,y+2+i,1+i*2,C(24,22,18)); PX(x+9,y+4,C(206,170,48)); PX(x+9,y+5,C(206,170,48)); break;
  case RT_ARMORY: plate(C(150,36,32)); GLYPH(x+2,y+2,0x7B6F,C(230,220,210)); GLYPH(x+6,y+2,0x4F97,C(230,220,210)); GLYPH(x+11,y+2,0x3AD5,C(230,220,210)); break;
  case RT_LAB: plate(C(52,140,140)); RC(x+8,y+2,2,3,C(220,240,240)); RC(x+7,y+5,4,2,C(220,240,240)); HL(x+6,y+7,6,C(220,240,240)); GLYPH(x+2,y+2,0x1F3D,C(20,60,60)); break;
  case RT_BRIDGE: plate(C(40,70,130)); for(int i=0;i<4;i++){ PX(x+6+i,y+2+i,C(200,220,255)); PX(x+12-i,y+2+i,C(200,220,255)); } HL(x+3,y+7,12,C(140,170,230)); break;
  case RT_HYDRO: plate(C(60,130,60)); ELL(x+9,y+4,3,2,C(170,230,120)); VL(x+9,y+5,3,C(170,230,120)); PX(x+8,y+3,C(60,130,60)); break;
  case RT_CARGO: plate(C(200,110,40)); GLYPH(x+4,y+2,0x7B6F^0x1240,INK); GLYPH(x+9,y+2,0x73E7,INK); HL(x+2,y+7,14,C(60,30,10)); break;
  case RT_MESS: plate(C(190,150,70)); VL(x+6,y+2,5,INK); VL(x+8,y+2,5,INK); VL(x+10,y+2,5,INK); HL(x+6,y+5,5,INK); VL(x+8,y+6,1,INK); GLYPH(x+13,y+2,0x2AAA,INK); break;
  case RT_QUARTERS: plate(C(120,116,108)); GLYPH(x+2,y+2,0x7AAF,C(30,30,30)); GLYPH(x+6,y+2,0x2C97,C(30,30,30)); RC(x+12,y+3,4,3,C(70,90,120)); break;
  default: plate(MX(E.stripe,C(40,40,40),0.15f)); LN(x+3,y+4,x+8,y+4,INK); LN(x+6,y+2,x+8,y+4,INK); LN(x+6,y+6,x+8,y+4,INK); GLYPH(x+10,y+2,Hash(th,env)|0x1111,INK); GLYPH(x+14,y+2,Hash(env,th)|0x0202,INK); break;
  }
  for(int i=0;i<4;i++) HL(x+1+i*4,y+h+2,3,C(0,0,0,70));
}

void PaintEnvFace(int env,bool b,Color fb,int sd){
  constexpr int F=12;
  switch(env){
  case ENV_HULL:
    if(!b){ // vertical neon sign + small horizontal one
      Color n1=NEON(sd), n2=NEON(sd+1); RC(4,F+1,9,17,C(16,14,22)); RCO(5,F+2,7,15,n1); RCO(4,F+1,9,17,AL(n1,90)); GLYPHCOL(6,F+4,5,2,Hash(sd,1),MX(n1,C(255,255,255),0.5f));
      RC(16,F+3,13,8,C(16,14,22)); RCO(17,F+4,11,6,n2); for(int i=0;i<3;i++) STROKES(18+i*3,F+5,2,4,Hash(sd,i+5),MX(n2,C(255,255,255),0.5f));
      RC(17,F+12,9,6,C(196,60,64)); STROKES(18,F+13,4,4,Hash(sd,9),C(40,20,24)); STROKES(22,F+13,3,4,Hash(sd,10),C(40,20,24)); }
    else { // noodle stall: awning, counter, lanterns
      for(int x=0;x<32;x++) for(int y=F+1;y<F+5;y++) PX(x,y,((x/4)&1)?C(226,220,206):C(196,40,36)); HL(0,F+5,32,C(90,20,18));
      RC(0,F+10,32,8,C(84,50,40)); HL(0,F+10,32,C(150,128,100)); HL(0,F+11,32,C(110,90,70)); RC(10,F+12,12,5,C(150,36,30)); STROKES(12,F+13,3,3,Hash(sd,2),C(240,210,150)); STROKES(17,F+13,3,3,Hash(sd,3),C(240,210,150));
      for(int i=0;i<3;i++){ ELL(6+i*10,F+9,2.5f,1.2f,C(232,228,216)); HL(4+i*10,F+8,5,C(200,40,36)); }
      for(int lx:{3,28}){ VL(lx,F+5,2,C(30,24,20)); ELL(lx+0.5f,F+9,2,2.5f,C(236,50,36)); HL(lx-1,F+7,3,C(40,26,20)); HL(lx-1,F+11,3,C(40,26,20)); PX(lx,F+12,C(240,190,60)); } }
    break;
  case ENV_CRYO:
    if(!b){ RC(10,F+2,12,15,C(238,236,226)); RCO(10,F+2,12,15,C(200,196,184)); HL(9,F+1,14,C(214,176,86)); HL(9,F+2,14,C(170,136,60)); HL(9,F+17,14,C(214,176,86)); HL(9,F+18,14,C(170,136,60));
      GLYPHCOL(13,F+4,5,2,Hash(sd,4),C(30,32,40)); PX(19,F+15,C(190,40,36)); PX(20,F+15,C(190,40,36)); PX(19,F+14,C(190,40,36)); }
    else { for(int sx:{4,26}){ RC(sx,F+2,3,15,C(196,200,198)); VL(sx+1,F+3,13,C(220,240,255)); } DISC(16,F+8,6,C(214,176,86)); DISC(16,F+8,4.6f,C(150,204,178)); STROKES(14,F+6,5,5,Hash(sd,6),C(40,70,60)); }
    break;
  case ENV_BIO:
    if(!b){ for(int k=0;k<3;k++){ int vx=4+k*11+HN(k,1,sd)%4; for(int j=0;j<17;j++){ int dx=(int)(sinf(j*0.6f+k)*2); PX(vx+dx,F+j,C(52,104,40)); PX(vx+dx+1,F+j,C(36,76,30));
        if(j%4==2){ PX(vx+dx-1,F+j,C(96,170,62)); PX(vx+dx-2,F+j-1,C(110,190,70)); } } }
      for(int k=0;k<3;k++){ int fx=6+HN(k,5,sd)%20, fy=F+8+HN(k,6,sd)%8; ELL(fx,fy,2.5f,1,k%2?C(190,120,255):C(120,255,170)); HL(fx-2,fy+1,5,C(80,60,90)); } }
    else { LN(6,F,12,F+8,C(40,40,36)); LN(12,F+8,10,F+16,C(40,40,36)); LN(12,F+8,17,F+11,C(40,40,36));
      int x=24,y=F; for(int s=0;s<6;s++){ int nx=x-1+HN(s,1,sd)%3, ny=y+3; LN(x,y,nx,ny,C(84,62,42)); LN(x+1,y,nx+1,ny,C(70,50,34)); LN(x+2,y,nx+2,ny,C(60,44,30)); x=nx; y=ny; }
      for(int i=0;i<3;i++){ ELL(7+i*5,F+13-i*2,3,1.2f,C(190,120,255)); HL(4+i*5,F+14-i*2,6,C(100,60,140)); } }
    break;
  case ENV_FOUNDRY:
    if(!b){ HL(8,F+1,16,C(120,92,50)); RC(10,F+2,12,14,C(92,34,124)); VL(11,F+2,14,C(226,180,64)); VL(20,F+2,14,C(226,180,64)); HL(10,F+3,12,C(226,180,64));
      RC(10,F+16,5,2,C(66,24,90)); RC(17,F+16,5,2,C(66,24,90));
      Color g=C(226,180,64); VL(15,F+7,6,g); VL(16,F+7,6,g); PX(16,F+6,g); PX(17,F+6,g); LN(14,F+8,12,F+6,g); LN(17,F+8,19,F+6,g); LN(14,F+9,12,F+9,g); LN(17,F+9,19,F+9,g); PX(14,F+13,g); PX(17,F+13,g); }
    else { BEV(3,F+3,12,8,C(124,72,42),12,-18); BEV(17,F+6,11,9,C(88,88,86),12,-18); BOLT(4,F+4,C(124,72,42)); BOLT(12,F+4,C(124,72,42)); BOLT(18,F+7,C(88,88,86)); BOLT(25,F+13,C(88,88,86));
      for(int k=0;k<4;k++){ int rx=2+HN(k,1,sd)%28; for(int j=0;j<6;j++) PX(rx,F+8+j,C(140,70,30,150-j*20)); } }
    break;
  case ENV_SCRAP:
    if(!b){ RC(3,F+2,26,16,C(34,34,28)); HL(3,F+1,26,C(80,78,66)); HL(3,F+18,26,C(80,78,66)); ELL(14,F+13,5,4,C(58,54,48)); DISC(17,F+9,2.5f,C(64,60,54)); PX(17,F+9,C(230,230,120)); PX(19,F+9,C(230,230,120));
      for(int x=4;x<29;x+=3) VL(x,F+2,16,C(130,126,110)); PX(27,F,C(255,230,80)); PX(26,F,C(200,180,60)); }
    else { STRIPES(0,F+13,32,3,4,C(230,210,60),C(30,28,22));
      for(int r=0;r<7;r++){ HL(16-4-r/2,F+2+r,8+r,C(44,40,30)); HL(16-4-r/2,F+15-r,8+r,C(44,40,30)); } RING(16,F+8,4.5f,5.8f,C(255,226,70)); STROKES(14,F+6,5,5,Hash(sd,8),C(255,226,70)); }
    break;
  case ENV_REACTOR: default:
    if(!b){ RC(13,F+1,6,17,C(30,26,46)); GLYPHCOL(14,F+2,4,3,Hash(sd,2),C(200,170,255)); RING(6,F+8,3.5f,4.6f,C(170,110,255)); RING(26,F+8,3.5f,4.6f,C(110,160,255)); }
    else { for(int i=0;i<5;i++) HL(16-i,F+2+i*3,i*2+1,C(110,150,255)); RC(14,F+2,4,15,C(120,160,255)); VL(15,F+2,15,C(200,220,255)); SOFT(16,F+9,10,8,C(130,120,255),50); }
    break;
  }
}

void PaintFace(int env,int fv){
  const EP& E=EPS[env]; constexpr int F=12; int sd=env*131+fv*7;
  bool ext=fv==FV_EXT; Color fb= ext? MX(E.wall,C(10,10,14),0.35f) : ((fv&1)?E.wall2:E.wall);
  NZ(0,F,32,20,fb,2,sd);
  VL(0,F,20,SH(fb,-14)); VL(1,F,20,SH(fb,6)); VL(16,F,20,SH(fb,-14)); VL(17,F,20,SH(fb,6));
  HL(0,F,32,SH(fb,-30)); HL(0,F+1,32,SH(fb,-14));
  RC(0,28,32,4,SH(fb,-20)); HL(0,28,32,SH(fb,4)); HL(0,31,32,SH(fb,-38));
  for(int rx:{3,14,19,30}){ PX(rx,F+3,SH(fb,24)); PX(rx,F+4,SH(fb,-10)); PX(rx,26,SH(fb,24)); PX(rx,27,SH(fb,-10)); }
  if(ext){ for(int rx:{5,21}){ RC(rx,F+2,3,16,SH(fb,10)); VL(rx,F+2,16,SH(fb,22)); VL(rx+2,F+2,16,SH(fb,-12)); } HL(0,21,32,SH(fb,-16)); HL(0,22,32,SH(fb,8)); return; }
  switch(fv){
  case FV_PLAIN: BEV(3,F+4,11,10,SH(fb,4),9,-12); BEV(19,F+4,10,10,SH(fb,-3),9,-12); GLYPH(6,F+6,HN(env,fv,1)*37+0x111,SH(fb,-24)); HL(21,F+8,6,SH(fb,-20)); break;
  case FV_PIPES: { Color p1=E.pipe, p2=MX(E.wall,C(140,144,150),0.45f);
    CYLH(0,F+3,32,3,p1,34); CYLH(0,F+8,32,4,p2,30);
    for(int cx:{7,24}){ RC(cx,F+2,2,11,C(30,30,34)); PX(cx,F+2,C(70,70,76)); }
    RING(26.5f,F+9.5f,1.5f,3.2f,C(170,40,34)); PX(26,F+9,C(220,90,80)); break; }
  case FV_CABLES: { const Color cc[3]={C(40,40,46),C(130,42,36),C(176,146,52)};
    for(int k=0;k<3;k++) for(int x=0;x<32;x++){ float t=(x-15.5f)/15.5f; int y=F+3+k*2+(int)((3+k)*(1-t*t)); PX(x,y,cc[k]); PX(x,y+1,SH(cc[k],-30)); if(x%11==3) PX(x,y-1,SH(cc[k],30)); }
    RC(0,F+2,3,9,C(30,30,34)); RC(29,F+2,3,9,C(30,30,34)); RC(15,F+10,3,3,C(60,60,66)); break; }
  case FV_VENT: BEV(7,F+3,18,11,SH(fb,-8),10,-14); RC(9,F+5,14,7,C(12,12,14)); for(int y=F+5;y<F+12;y+=2) HL(9,y,14,SH(fb,-6)); SOFT(16,F+15,7,2,C(0,0,0),60);
    BOLT(8,F+4,fb); BOLT(22,F+4,fb); break;
  case FV_LIGHT: RC(8,F+2,16,5,C(32,32,36)); HL(8,F+2,16,C(70,70,76)); RC(10,F+3,12,2,MX(E.lamp,C(40,40,40),0.55f)); SOFT(16,F+9,13,6,E.lamp,26); break;
  case FV_SCREEN: BEV(8,F+2,16,12,C(34,36,42),12,-16); RC(9,F+3,14,9,C(8,18,22)); HL(9,F+3,14,C(30,50,56)); RC(14,F+14,4,1,C(30,30,34)); break;
  case FV_LOCKERS: { Color lc=MX(E.wall2,C(84,96,108),0.35f);
    for(int lx:{4,18}){ BEV(lx,F+2,11,15,lc,12,-18); for(int y=F+4;y<=F+8;y+=2) HL(lx+3,y,5,SH(lc,-26)); VL(lx+8,F+10,3,SH(lc,30)); GLYPH(lx+2,F+10,0x2D5B+lx,SH(lc,-30)); PX(lx+9,F+4,C(90,200,90)); } break; }
  case FV_DAMAGE: SOFT(9,F+7,6,4,C(0,0,0),80); LN(5,F+4,12,F+3,SH(fb,24)); SOFT(23,F+9,8,7,C(10,8,6),130);
    RC(20,F+4,5,4,C(6,6,6)); PX(21,F+8,C(200,50,40)); PX(21,F+9,C(200,50,40)); PX(23,F+8,C(210,180,60)); PX(23,F+9,C(210,180,60)); PX(23,F+10,C(210,180,60)); PX(22,F+8,C(60,110,200));
    LN(3,F+12,10,F+9,SH(fb,-30)); LN(10,F+9,13,F+13,SH(fb,-30)); break;
  case FV_ENV: case FV_ENVB: PaintEnvFace(env,fv==FV_ENVB,fb,sd); break;
  default: PaintSign(fv-FV_SIGN,env); break;
  }
  // environment grime on every face
  switch(env){
  case ENV_HULL: for(int k=0;k<3;k++){ int rx=2+HN(k,31,sd)%28; for(int j=0;j<5+HN(k,32,sd)%6;j++) PX(rx,F+3+j,C(10,8,14,140-j*12)); }
    if(fv!=FV_ENV&&fv!=FV_ENVB&&HN(3,3,sd)%3==0){ int px=3+HN(4,4,sd)%22; RC(px,F+5,6,8,HN(5,5,sd)%2?C(196,60,64):C(226,214,180)); STROKES(px+1,F+6,4,4,Hash(sd,9),C(40,20,24)); }
    for(int x=0;x<32;x++){ float t=(x-15.5f)/15.5f; PX(x,F+2+(int)(3*(1-t*t)),C(20,20,24)); } break;
  case ENV_CRYO: HL(0,F+2,32,C(214,176,86)); HL(0,26,32,C(214,176,86,200)); RC(0,28,32,3,C(150,204,178)); HL(0,28,32,C(190,228,210)); break;
  case ENV_BIO: for(int x=0;x<32;x++) if(HN(x,21,sd)<420) PX(x,29+HN(x,22,sd)%3,HN(x,23,sd)%2?C(66,124,46):C(44,86,34));
    for(int k=0;k<2;k++){ int vx=3+HN(k,24,sd)%26; int l=4+HN(k,25,sd)%10; for(int j=0;j<l;j++) PX(vx+(int)(sinf(j*0.7f+k)*1.5f),F+j,C(56,104,44)); }
    if(HN(6,6,sd)%2){ int fx=4+HN(7,7,sd)%24; PX(fx,27,C(190,120,255)); PX(fx+1,27,C(150,90,220)); PX(fx+3,26,C(120,255,170)); } break;
  case ENV_FOUNDRY: for(int k=0;k<3;k++){ int rx=2+HN(k,31,sd)%28; for(int j=0;j<7;j++) PX(rx,F+4+j,C(130,64,28,130-j*16)); }
    if(fv!=FV_ENV&&fv!=FV_ENVB&&HN(2,2,sd)%2){ int px=2+HN(3,3,sd)%20; Color pc=HN(4,4,sd)%2?C(124,72,42):C(90,90,88); BEV(px,F+3+HN(5,5,sd)%6,9,6,pc,12,-18); BOLT(px+1,F+4+HN(5,5,sd)%6,pc); } break;
  case ENV_SCRAP: RC(0,28,32,3,C(206,200,182)); for(int x=0;x<32;x++) if(HN(x,41,sd)<300) PX(x,27,C(214,208,190,200));
    if(fv%3==0&&fv!=FV_ENV&&fv!=FV_ENVB) STRIPES(0,25,32,2,4,C(230,210,60),C(30,28,22)); break;
  case ENV_REACTOR: HL(0,27,32,C(150,90,255,200)); HL(0,26,32,C(90,50,180,120)); break;
  default: break;
  }
}

// ================================================================ doors, windows, vents, airlocks, shutters
void PaintDoorH(int env,int st){ // overlay rows 12..31; 0 closed 1 locked 2 open
  const EP& E=EPS[env]; Color jamb=SH(E.wall,-8), leaf=MX(E.trim,E.wall,0.55f);
  BEV(0,12,4,20,jamb,10,-18); BEV(28,12,4,20,jamb,10,-18); BOLT(1,14,jamb); BOLT(29,14,jamb);
  if(st==2){ BEV(4,13,3,19,SH(leaf,-12),8,-16); BEV(25,13,3,19,SH(leaf,-12),8,-16); for(int y=13;y<18;y++) HL(7,y,18,C(0,0,0,90-(y-13)*18));
    RC(4,29,24,3,C(44,46,50)); HL(4,29,24,C(80,82,88)); for(int x=6;x<26;x+=4) PX(x,30,C(20,20,22)); return; }
  RC(4,12,24,2,C(16,16,20));
  BEV(4,14,12,18,leaf,12,-14); BEV(16,14,12,18,SH(leaf,-5),8,-14); VL(15,14,18,C(16,16,18)); VL(16,14,18,SH(leaf,14));
  STRIPES(5,23,10,3,6,C(204,168,50),C(28,26,22)); STRIPES(17,23,10,3,6,C(204,168,50),C(28,26,22));
  RC(7,16,5,2,C(12,18,26)); RC(20,16,5,2,C(12,18,26)); PX(8,16,C(110,150,180)); PX(21,16,C(110,150,180));
  HL(4,31,24,C(14,14,16));
  if(st==1){ RC(4,19,24,2,C(130,30,26)); HL(4,19,24,C(190,60,50)); RC(13,18,6,4,C(60,60,66)); RC(14,19,4,2,C(160,40,34)); }
}
void PaintDoorV(int env,int st){
  const EP& E=EPS[env]; Color jamb=SH(E.wall,-8), leaf=MX(E.trim,E.wall,0.55f);
  BEV(10,0,12,3,jamb,10,-18); BEV(10,29,12,3,jamb,10,-18);
  if(st==2){ BEV(11,3,10,4,SH(leaf,-10),10,-16); BEV(11,25,10,4,SH(leaf,-10),10,-16); VL(11,7,18,C(0,0,0,70)); VL(20,7,18,C(0,0,0,70)); RC(22,0,2,32,C(0,0,0,40)); return; }
  RC(22,0,2,32,C(0,0,0,80)); RC(9,0,1,32,C(0,0,0,50));
  BEV(11,3,10,13,leaf,12,-14); BEV(11,16,10,13,SH(leaf,-5),8,-14); HL(11,15,10,C(16,16,18)); HL(11,16,10,SH(leaf,14));
  STRIPES(12,8,8,3,6,C(204,168,50),C(28,26,22)); STRIPES(12,21,8,3,6,C(204,168,50),C(28,26,22));
  if(st==1){ RC(14,3,4,26,C(130,30,26)); VL(14,3,26,C(190,60,50)); RC(13,13,6,6,C(60,60,66)); RC(14,14,4,4,C(160,40,34)); }
}
void StarGlass(int x,int y,int w,int h,int sd,bool broken){
  for(int j=0;j<h;j++) for(int i=0;i<w;i++){ int n=HN(x+i,y+j,sd); Color c=broken?C(2,2,5):MX(C(8,14,30),C(20,12,36),(float)(i+j)/(w+h));
    if(n<14) c=C(200,210,230); else if(n<30) c=C(90,100,130); PX(x+i,y+j,c); }
  if(!broken){ for(int j=0;j<h;j++) for(int i=0;i<w;i++) if(((i+j+sd%7)%13)<2) PX(x+i,y+j,C(170,210,240,40)); }
  else for(int k=0;k<6;k++){ int sx=x+HN(k,1,sd)%w, sy=(k%2)?y:y+h-1; int l=2+HN(k,2,sd)%((k%2)?h:h); for(int j=0;j<l&&j<h;j++) PX(sx+(k%3==0?j/2:0),(k%2)?sy+j:sy-j,C(150,190,215,200-j*25)); }
}
void PaintWinStrip(int env,int br,int kind){ // 0 H short (cap rows 3..9), 1 H full (rows 10..21), 2 V (cols 11..20)
  int sd=env*19+br*7+kind; Color fr=C(26,26,30), frh=C(110,112,120);
  if(kind==0){ HL(0,3,32,fr); HL(0,9,32,fr); HL(0,2,32,frh); StarGlass(0,4,32,5,sd,br); }
  else if(kind==1){ RC(0,10,32,12,fr); HL(0,9,32,frh); StarGlass(0,11,32,10,sd,br); for(int x=7;x<32;x+=16) VL(x,11,10,fr); }
  else { RC(11,0,10,32,fr); VL(10,0,32,frh); StarGlass(12,0,8,32,sd,br); for(int y=7;y<32;y+=16) HL(12,y,8,fr); }
}
void PaintWinFace(int env,int br){
  const EP& E=EPS[env]; Color fb=E.wall; NZ(0,12,32,20,fb,2,env+91);
  HL(0,12,32,SH(fb,-30)); RC(0,28,32,4,SH(fb,-20)); HL(0,28,32,SH(fb,4)); HL(0,31,32,SH(fb,-38));
  BEV(2,14,28,14,C(30,30,34),12,-12); StarGlass(4,16,24,10,env*3+br,br); VL(15,16,10,C(30,30,34)); VL(16,16,10,C(60,62,68));
  if(br) for(int k=0;k<8;k++){ int sx=4+HN(k,5,env)%24; PX(sx,26-HN(k,6,env)%3,C(170,200,220)); }
}
void PaintShutF(int env){ const EP& E=EPS[env]; Color c=MX(E.wall,C(110,104,92),0.4f);
  for(int y=12;y<30;y++) HL(0,y,32,((y-12)%3==0)?SH(c,-26):((y-12)%3==1)?SH(c,14):c);
  STRIPES(0,12,3,18,6,C(204,168,50),C(28,26,22)); STRIPES(29,12,3,18,6,C(204,168,50),C(28,26,22)); RC(0,29,32,3,C(30,30,32)); RC(12,18,8,5,C(30,30,32)); RC(13,19,6,3,C(200,110,40)); }
void PaintShutS(int env,int kind){ const EP& E=EPS[env]; Color c=MX(E.wall,C(110,104,92),0.4f);
  if(kind==0){ for(int y=3;y<10;y++) HL(0,y,32,(y%2)?SH(c,10):SH(c,-18)); STRIPES(0,3,32,1,6,C(204,168,50),C(28,26,22)); }
  else if(kind==1){ for(int y=10;y<22;y++) HL(0,y,32,(y%2)?SH(c,10):SH(c,-18)); STRIPES(0,10,32,2,6,C(204,168,50),C(28,26,22)); STRIPES(0,20,32,2,6,C(204,168,50),C(28,26,22)); }
  else { for(int x=11;x<21;x++) VL(x,0,32,(x%2)?SH(c,10):SH(c,-18)); STRIPES(11,0,2,32,6,C(204,168,50),C(28,26,22)); STRIPES(19,0,2,32,6,C(204,168,50),C(28,26,22)); } }
void PaintVentF(int env){ const EP& E=EPS[env]; Color fb=E.wall; NZ(0,12,32,20,fb,2,env+7); HL(0,12,32,SH(fb,-30)); RC(0,28,32,4,SH(fb,-20)); HL(0,31,32,SH(fb,-38));
  BEV(4,14,24,15,SH(fb,-10),12,-16); RC(6,16,20,11,C(8,8,10)); for(int y=16;y<27;y+=2) for(int x=6;x<26;x++) PX(x,y,(x+y)%5?SH(fb,-4):SH(fb,-20)); BOLT(5,15,fb); BOLT(25,15,fb); BOLT(5,26,fb); BOLT(25,26,fb);
  STRIPES(4,29,24,2,4,C(190,150,50),C(28,26,22)); }
void PaintVentC(int env){ const EP& E=EPS[env]; Color c=MX(E.wall,C(8,9,12),0.3f);
  BEV(8,8,16,16,c,12,-16); RC(10,10,12,12,C(6,6,8)); for(int y=10;y<22;y+=2) HL(10,y,12,SH(c,4)); BOLT(9,9,c); BOLT(21,9,c); BOLT(9,21,c); BOLT(21,21,c); }
void PaintAlkF(int env,bool open){ Color hz=C(204,168,50), bk=C(28,26,22);
  RC(0,12,32,20,C(40,40,44)); STRIPES(0,12,32,3,6,hz,bk); STRIPES(0,12,3,20,6,hz,bk); STRIPES(29,12,3,20,6,hz,bk); HL(0,31,32,INK);
  if(open){ StarGlass(3,15,26,16,env+300,false); RC(3,15,3,16,C(70,72,78)); RC(26,15,3,16,C(70,72,78)); RC(3,15,26,2,C(0,0,0,120)); return; }
  BEV(3,15,26,16,C(92,94,100),14,-20); VL(15,15,16,C(30,30,34)); VL(16,15,16,C(130,132,140));
  RING(15.5f,22.5f,3,4.6f,C(60,62,68)); DISC(15.5f,22.5f,3,C(14,22,34)); PX(14,21,C(120,160,190)); BOLT(5,17,C(92,94,100)); BOLT(25,17,C(92,94,100)); BOLT(5,28,C(92,94,100)); BOLT(25,28,C(92,94,100)); }
void PaintAlkT(int env,bool open){ Color hz=C(204,168,50), bk=C(28,26,22);
  STRIPES(2,2,28,28,6,hz,bk); RCO(2,2,28,28,INK);
  if(open){ StarGlass(6,6,20,20,env+400,false); RCO(5,5,22,22,C(70,72,78)); return; }
  BEV(6,6,20,20,C(92,94,100),14,-20); HL(6,15,20,C(30,30,34)); HL(6,16,20,C(130,132,140)); VL(15,6,20,C(30,30,34)); BOLT(8,8,C(92,94,100)); BOLT(22,8,C(92,94,100)); BOLT(8,22,C(92,94,100)); BOLT(22,22,C(92,94,100)); }

// ================================================================ water, rubble, extract pad
void PaintWater(int env,int v){
  const EP& E=EPS[env]; Color w=E.water; int sd=env*53+v;
  for(int y=0;y<32;y++) for(int x=0;x<32;x++){ float s=sinf(x*0.38f+y*0.95f+v*2)+0.6f*sinf(x*0.13f-y*0.4f+v); PX(x,y,SH(w,(int)(s*4)+HN(x,y,sd)%3-1)); }
  for(int k=0;k<4;k++){ int x=HN(k,1,sd)%26, y=HN(k,2,sd)%30; HL(x,y,3+HN(k,3,sd)%5,SH(w,16)); }
  switch(env){
  case ENV_HULL: for(int k=0;k<3;k++){ Color nc=NEON(k+v); int x=3+HN(k,4,sd)%24; for(int y=2+HN(k,5,sd)%8;y<30;y+=2) HL(x+(y/2)%2,y,3,AL(nc,70)); } break;
  case ENV_CRYO: for(int k=0;k<3;k++){ int x=HN(k,4,sd)%26, y=HN(k,5,sd)%28; HL(x,y,6,C(230,250,245,90)); } if(v==0){ DISC(10+HN(1,6,sd)%12,10+HN(1,7,sd)%12,2.5f,C(240,200,210)); } break;
  case ENV_BIO: for(int k=0;k<22;k++) PX(HN(k,6,sd)%32,HN(k,7,sd)%32,HN(k,8,sd)%3==0?C(190,120,255):HN(k,8,sd)%2?C(70,110,40):C(96,140,50)); ELL(10+HN(1,9,sd)%12,10+HN(2,9,sd)%12,3,2,C(60,110,44)); break;
  case ENV_FOUNDRY: for(int k=0;k<3;k++){ int x=HN(k,9,sd)%20, y=4+HN(k,10,sd)%24; HL(x,y,8,C(120,60,140,60)); HL(x+2,y+1,8,C(60,140,90,50)); HL(x+4,y+2,6,C(200,130,40,50)); } break;
  case ENV_SCRAP: SOFT(16,16,12,10,C(200,200,90),40); for(int k=0;k<6;k++) PX(HN(k,9,sd)%32,HN(k,10,sd)%32,C(230,226,140)); break;
  case ENV_REACTOR: SOFT(16,16,12,10,C(170,110,255),60); for(int k=0;k<5;k++) PX(HN(k,9,sd)%32,HN(k,10,sd)%32,C(220,200,255)); break;
  default: break;
  }
}
void PaintRubble(int env,int v){
  const EP& E=EPS[env]; int sd=env*29+v*5; SOFT(16,18,15,12,C(30,28,26),120);
  for(int k=0;k<14;k++){ int x=2+HN(k,1,sd)%24, y=4+HN(k,2,sd)%22, w=3+HN(k,3,sd)%6, h=2+HN(k,4,sd)%5; Color c=SH(HN(k,5,sd)%2?E.wall:E.wall2,HN(k,6,sd)%20-6);
    RC(x,y+h,w,1,C(0,0,0,120)); BEV(x,y,w,h,c,16,-20); }
  for(int k=0;k<3;k++){ int x=4+HN(k,7,sd)%22, y=6+HN(k,8,sd)%18; LN(x,y,x+5+HN(k,9,sd)%5,y-3+HN(k,10,sd)%6,C(120,70,40)); }
  for(int k=0;k<30;k++) PX(HN(k,11,sd)%32,HN(k,12,sd)%32,C(110,106,100,160));
}
void PaintExtract(){
  RC(1,1,30,30,C(30,36,34)); RCO(1,1,30,30,C(14,16,16)); RING(16,16,10,12,C(90,180,90)); RING(16,16,12,13,C(30,60,34)); DISC(16,16,7,C(40,48,44));
  for(int i=0;i<4;i++){ PX(15-i+0,9+i,C(140,230,130)); PX(16+i,9+i,C(140,230,130)); }
  for(int c=0;c<4;c++){ int x=(c&1)?26:2, y=(c>>1)?26:2; HL(x,y+((c>>1)?3:0),4,C(204,168,50)); VL(x+((c&1)?3:0),y,4,C(204,168,50)); }
  RC(14,14,4,4,C(20,40,24)); }

// ================================================================ floor decals
void PaintRug(int col,int m){
  const Color base[3]={C(112,40,36),C(38,88,96),C(62,56,112)}, pat[3]={C(196,150,70),C(210,200,160),C(200,150,60)};
  Color b=base[col], p=pat[col]; bool N=m&1,E=m&2,S=m&4,W=m&8;
  int x0=W?2:0, x1=E?30:32, y0=N?2:0, y1=S?30:32;
  for(int y=y0;y<y1;y++) for(int x=x0;x<x1;x++){ Color c=SH(b,((x+y)&1)?2:-2); if(((x+y)%8==0)||((x-y+64)%8==0)) c=MX(c,p,0.45f); PX(x,y,c); }
  auto band=[&](int x,int y,int w,int h){ RC(x,y,w,h,p); };
  if(N){ band(x0,y0,x1-x0,2); HL(x0,y0+3,x1-x0,SH(b,-24)); for(int x=x0;x<x1;x+=2) PX(x,y0-1,AL(p,180)); }
  if(S){ band(x0,y1-2,x1-x0,2); HL(x0,y1-4,x1-x0,SH(b,-24)); for(int x=x0;x<x1;x+=2) PX(x,y1,AL(p,180)); }
  if(W){ band(x0,y0,2,y1-y0); VL(x0+3,y0,y1-y0,SH(b,-24)); }
  if(E){ band(x1-2,y0,2,y1-y0); VL(x1-4,y0,y1-y0,SH(b,-24)); }
  if(!N&&!S&&!E&&!W) RING(16,16,5,6.5f,AL(p,200));
}
void PaintDecals(){
  HAZ=NewSlot(); Use(HAZ); STRIPES(0,0,32,32,8,C(170,138,44,200),C(24,22,20,190)); for(int k=0;k<150;k++){ int x=HN(k,1,3)%32, y=HN(k,2,3)%32; SETP(x,y,BLANK); if(k%3==0) SETP(x+1,y,BLANK); }
  for(int k=0;k<3;k++){ CABLE[k]=NewSlot(); Use(CABLE[k]); }
  { Use(CABLE[0]); for(int x=0;x<32;x++){ int y1=13+(int)(2*sinf(x*3.14159f/32)), y2=19-(int)(2*sinf(x*3.14159f/32));
      HL(x,y1,1,C(34,34,38)); PX(x,y1+1,C(18,18,20)); PX(x,y1-1,C(70,70,76)); PX(x,y2,C(130,44,36)); PX(x,y2+1,C(70,22,18)); PX(x,y2-1,C(170,80,64)); PX(x,y1+3,C(0,0,0,60)); PX(x,y2+2,C(0,0,0,60)); }
    RC(14,11,4,10,C(50,52,56)); HL(14,11,4,C(90,92,98)); }
  { Use(CABLE[1]); for(int y=0;y<32;y++){ int x1=13+(int)(2*sinf(y*3.14159f/32)), x2=19-(int)(2*sinf(y*3.14159f/32));
      PX(x1,y,C(34,34,38)); PX(x1+1,y,C(18,18,20)); PX(x1-1,y,C(70,70,76)); PX(x2,y,C(130,44,36)); PX(x2+1,y,C(70,22,18)); PX(x2-1,y,C(170,80,64)); PX(x2+2,y,C(0,0,0,60)); }
    RC(11,14,10,4,C(50,52,56)); HL(11,14,10,C(90,92,98)); }
  { Use(CABLE[2]); RING(16,17,5,7,C(34,34,38)); RING(16,17,6,6.6f,C(70,70,76)); RING(16,17,2,3.5f,C(130,44,36)); LN(22,17,31,20,C(34,34,38)); LN(22,18,31,21,C(18,18,20)); SOFT(17,19,9,6,C(0,0,0),50); }
  DRAIN=NewSlot(); Use(DRAIN); SOFT(16,16,12,12,C(0,0,0),60); DISC(16,16,8,C(70,72,76)); DISC(16,16,7,C(20,20,22)); for(int y=10;y<23;y+=2) HL(10,y,13,C(84,86,92)); RING(16,16,7,8.4f,C(96,98,104));
  for(int v=0;v<2;v++){ PAPERS[v]=NewSlot(); Use(PAPERS[v]);
    for(int k=0;k<4-v;k++){ int x=3+HN(k,1,v+5)%18, y=3+HN(k,2,v+5)%18, sk=HN(k,3,v+5)%3-1; Color pc=k==0?C(206,200,180):C(186,182,166);
      for(int j=0;j<9;j++){ HL(x+sk*j/3,y+j,8,pc); } for(int j=2;j<8;j+=2) HL(x+1+sk*j/3,y+j,5,C(110,108,100)); PX(x+7+sk*3,y+8,C(0,0,0,80)); if(k==1&&v==0) RC(x+4,y+5,3,2,C(170,40,36)); } }
  for(int v=0;v<2;v++){ BONES[v]=NewSlot(); Use(BONES[v]); Color bc=C(204,194,166), bd=C(140,130,108); int sx=v?20:9, sy=v?18:11;
    DISC(sx,sy,4,bc); RC(sx-2,sy+2,5,3,bc); PX(sx-2,sy-1,INK); PX(sx-1,sy-1,INK); PX(sx+1,sy-1,INK); PX(sx+2,sy-1,INK); PX(sx,sy+1,bd); HL(sx-2,sy+4,5,bd);
    int ax=v?4:16, ay=v?8:20; LN(ax,ay,ax+10,ay+4,bc); LN(ax,ay+1,ax+10,ay+5,bd); DISC(ax,ay,1.5f,bc); DISC(ax+10,ay+4,1.5f,bc);
    for(int r=0;r<3;r++) LN(v?6:18,(v?20:6)+r*3,(v?11:24),(v?19:5)+r*3,bc); }
  for(int v=0;v<2;v++){ OIL[v]=NewSlot(); Use(OIL[v]); for(int k=0;k<4;k++) ELL(10+HN(k,1,v+9)%12,10+HN(k,2,v+9)%12,4+HN(k,3,v+9)%5,3+HN(k,4,v+9)%3,C(8,8,10,190));
    for(int k=0;k<6;k++){ int x=8+HN(k,5,v)%14, y=9+HN(k,6,v)%12; if(GP(x,y).a){ PX(x,y,C(120,80,150,120)); PX(x+1,y,C(70,140,110,110)); } } }
  for(int d=0;d<5;d++){ ARROW[d]=NewSlot(); Use(ARROW[d]); Color pc=C(214,208,190,200);
    if(d<4){ auto P2=[&](int x,int y){ int X=x,Y=y; if(d==1){ X=31-y; Y=x; } else if(d==2){ X=31-x; Y=31-y; } else if(d==3){ X=y; Y=31-x; } PX(X,Y,pc); };
      for(int y=8;y<26;y++) for(int x=13;x<19;x++) P2(x,y); for(int r=0;r<8;r++) for(int x=16-r;x<16+r;x++) P2(x,3+r); }
    else { Color yc=C(210,176,50,210); GLYPH(9,10,0x7B6F,yc); GLYPH(13,10,0x5E9B,yc); GLYPH(18,10,0x73CF,yc); for(int x=8;x<23;x++){ PX(x,8,yc); PX(x,17,yc); } }
    for(int k=0;k<40;k++) SETP(HN(k,1,d+20)%32,HN(k,2,d+20)%32,BLANK); }
  GRILLE=NewSlot(); Use(GRILLE); BEV(4,4,24,24,C(64,66,72),14,-18); RC(6,6,20,20,C(12,12,14)); for(int x=7;x<25;x+=3) VL(x,6,20,C(72,74,80)); BOLT(5,5,C(64,66,72)); BOLT(25,5,C(64,66,72)); BOLT(5,25,C(64,66,72)); BOLT(25,25,C(64,66,72));
  for(int k=0;k<2;k++){ LSTRIP[k]=NewSlot(); Use(LSTRIP[k]); if(k==0){ RC(0,13,32,6,C(30,32,36)); HL(0,13,32,C(64,66,72)); HL(0,18,32,C(12,12,14)); RC(0,15,32,2,C(70,80,90)); for(int x=7;x<32;x+=8) VL(x,14,4,C(20,20,22)); }
    else { RC(13,0,6,32,C(30,32,36)); VL(13,0,32,C(64,66,72)); VL(18,0,32,C(12,12,14)); RC(15,0,2,32,C(70,80,90)); for(int y=7;y<32;y+=8) HL(14,y,4,C(20,20,22)); } }
  for(int v=0;v<2;v++){ CRACKS[v]=NewSlot(); Use(CRACKS[v]); int x=v?26:4, y=v?6:24;
    for(int s=0;s<7;s++){ int nx=x+(v?-1:1)*(2+HN(s,1,v+30)%4), ny=y+(v?1:-1)*(1+HN(s,2,v+30)%4); LN(x,y,nx,ny,C(10,10,12,220)); LN(x+1,y+1,nx+1,ny+1,C(255,255,255,30));
      if(s==3){ LN(nx,ny,nx+(v?-4:4),ny+(v?-3:3),C(10,10,12,200)); } x=nx; y=ny; }
    if(v){ RC(8,20,5,4,C(10,10,12,200)); HL(8,24,5,C(255,255,255,30)); } }
  for(int v=0;v<5;v++){ SEAT[v]=NewSlot(); Use(SEAT[v]); Color fr=C(70,74,84), cu=C(116,62,44);
    SOFT(17,18,9,8,C(0,0,0),80);
    if(v==4){ DISC(16,16,6,SH(fr,-20)); DISC(16,15.5f,5,cu); DISC(15,14.5f,2,SH(cu,24)); continue; }
    BEV(10,10,12,12,cu,16,-20); RCO(9,9,14,14,SH(fr,-24));
    // backrest on the side away from what the seat faces (0 back at bottom, 1 back at top, 2 back at right, 3 back at left)
    if(v==0){ BEV(9,22,14,4,fr,14,-20); } else if(v==1){ BEV(9,6,14,4,fr,14,-20); } else if(v==2){ BEV(22,9,4,14,fr,14,-20); } else { BEV(6,9,4,14,fr,14,-20); } }
}
void PaintEnvDressing(int env,int k){
  int sd=env*17+k*3;
  switch(env){
  case ENV_HULL:
    if(k==0){ SOFT(16,18,9,6,C(0,0,0),70); ELL(13,16,5,3,C(232,228,216)); ELL(13,15.5f,4,2,C(200,150,70)); for(int i=0;i<4;i++) PX(11+i,15,C(240,220,150)); LN(15,10,20,17,C(150,100,60)); LN(16,10,21,17,C(170,120,70)); BEV(19,18,7,6,C(236,232,220),12,-20); HL(19,20,7,C(200,40,36)); }
    else if(k==1){ Puddle(16,16,11,7,sd); }
    else { ELL(14,16,4,5,C(196,44,34)); HL(10,13,9,C(60,30,24)); HL(10,19,9,C(60,30,24)); PX(14,21,C(240,190,60)); for(int j=0;j<4;j++){ int x=4+HN(j,1,sd)%24, y=4+HN(j,2,sd)%24; RC(x,y,3,2,j%2?C(200,190,170):C(210,80,130)); } } break;
  case ENV_CRYO:
    if(k==0){ DISC(16,16,7,C(214,176,86)); DISC(16,16,5.5f,C(150,204,178)); STROKES(14,14,5,5,Hash(sd,1),C(40,70,60)); }
    else if(k==1){ SOFT(16,18,7,4,C(0,0,0),50); ELL(16,17,5,3,C(214,176,86)); ELL(16,16,4,2,C(110,90,40)); for(int i=0;i<3;i++) VL(14+i*2,13,2,C(150,120,60)); }
    else { SOFT(16,16,12,8,C(226,242,255),70); } break;
  case ENV_BIO:
    if(k==0){ for(int j=0;j<5;j++){ int x=8+HN(j,1,sd)%16, y=8+HN(j,2,sd)%16; VL(x,y,3,C(200,194,214)); ELL(x+0.5f,y,2.5f,1.5f,j%3?C(190,120,255):C(170,100,240)); PX(x,y-1,C(240,220,255)); } }
    else if(k==1){ int x=0,y=14+HN(1,1,sd)%6; for(int s=0;s<8;s++){ int nx=x+4+HN(s,3,sd)%2, ny=y+HN(s,4,sd)%5-2; LN(x,y,nx,ny,C(84,62,42)); LN(x,y+1,nx,ny+1,C(60,44,30)); LN(x,y-1,nx,ny-1,C(110,84,58)); x=nx; y=ny; } }
    else { for(int j=0;j<4;j++){ int x=8+HN(j,1,sd)%16, y=10+HN(j,2,sd)%14; VL(x,y,3,C(170,200,170)); ELL(x+0.5f,y,2,1.3f,C(120,255,170)); PX(x,y-1,C(220,255,230)); } } break;
  case ENV_FOUNDRY:
    if(k==0){ SOFT(17,19,10,7,C(0,0,0),90); DISC(16,16,7,C(112,62,36)); RING(16,16,6,7,C(70,36,20)); DISC(16,16,5,C(40,18,10)); DISC(16,16,3.5f,C(255,120,30)); DISC(16,15,2,C(255,220,120)); }
    else if(k==1){ for(int j=0;j<5;j++){ int x=6+HN(j,1,sd)%16, y=6+HN(j,2,sd)%16; BEV(x,y,5+j%3,3+j%2,j%2?C(124,72,42):C(90,90,88),10,-16); } }
    else { SOFT(16,16,10,7,C(10,8,6),130); for(int j=0;j<5;j++) PX(8+HN(j,1,sd)%16,8+HN(j,2,sd)%16,C(255,120,40)); } break;
  case ENV_SCRAP:
    if(k==0){ RING(16,16,9,10.5f,C(230,210,60,220)); RING(16,16,6,6.8f,C(230,210,60,160)); for(int i=0;i<6;i++){ float a=i*1.047f; PX(16+(int)(cosf(a)*8),16+(int)(sinf(a)*8),C(255,240,140)); } STROKES(14,14,5,5,Hash(sd,1),C(230,210,60)); }
    else if(k==1){ SOFT(16,16,12,8,C(222,218,204),130); Crack2(4,16,sd,7,C(70,64,50,230)); }
    else { RC(8,10,16,12,C(60,58,50)); for(int x=8;x<24;x+=3) VL(x,10,12,C(130,126,110)); HL(8,10,16,C(150,146,130)); HL(8,21,16,C(40,38,32)); RC(20,8,3,2,C(255,230,80)); } break;
  case ENV_REACTOR: default:
    if(k==0){ RING(16,16,9,10.2f,C(170,110,255,230)); RING(16,16,6,6.8f,C(110,150,255,200)); STROKES(14,14,5,5,Hash(sd,1),C(200,170,255)); }
    else if(k==1){ for(int j=0;j<4;j++){ int x=10+HN(j,1,sd)%12, y=10+HN(j,2,sd)%12; for(int r=0;r<5;r++) HL(x-r/2,y+r,1+r/2*2,j%2?C(120,160,255):C(170,120,255)); } SOFT(16,18,8,4,C(150,120,255),60); }
    else { BEV(9,9,14,14,C(52,50,70),12,-16); RC(11,11,10,10,C(8,6,14)); RING(16,16,3,4,C(170,110,255)); } break;
  }
}

// ================================================================ props (32x48 slots; footprint rows 16..47)
void PropDone(float sx,float sy,float rx,float ry,int a=120){ OUTLINE(INK); SHADOW(sx,sy,rx,ry,a); }
void Box3(int x,int y,int w,int th,int fh,Color top,Color front){ BEV(x,y,w,th,top,14,-8); BEV(x,y+th,w,fh,front,10,-20); HL(x,y+th,w,SH(front,22)); }

void PaintCrate(int k,bool open){
  Color col=k==0?C(98,106,66):k==1?C(72,92,114):C(152,94,42), top=SH(col,14), front=SH(col,-12), fr=SH(col,-38);
  int x0=3,w=26,ty=20,th=11,fy=31,fh=13;
  if(!open){ BEV(x0,ty,w,th,top,16,-6); RCO(x0,ty,w,th,fr); HL(x0+1,ty+1,w-2,SH(top,16)); LN(x0+3,ty+2,x0+w-4,ty+th-3,SH(top,-16)); RC(x0+w/2-1,ty,2,th,fr); }
  else { for(int j=0;j<12;j++) HL(x0+1+(11-j)/5,8+j,w-2-((11-j)/5)*2,SH(top,j<2?18:4)); RCO(x0+1,8,w-2,12,fr); LN(x0+4,10,x0+w-5,18,SH(top,-16));
    RC(x0,ty,w,th,fr); RC(x0+2,ty+2,w-4,th-3,C(22,20,18)); for(int i=0;i<26;i++) PX(x0+3+HN(i,1,k)%(w-6),ty+3+HN(i,2,k)%(th-5),HN(i,3,k)%2?C(170,150,90):C(120,104,60));
    BEV(x0+7,ty+4,9,4,C(150,152,160),14,-20); }
  BEV(x0,fy,w,fh,front,8,-18); RC(x0,fy,3,fh,fr); RC(x0+w-3,fy,3,fh,fr); HL(x0,fy+6,w,fr); HL(x0,fy,w,SH(front,20));
  if(k==2) STRIPES(x0+9,fy+2,8,4,4,C(214,180,60),INK); else { GLYPH(x0+8,fy+1,0x7B6F+k,SH(front,30)); GLYPH(x0+12,fy+1,0x5E9B,SH(front,30)); }
  BOLT(x0,fy+1,fr); BOLT(x0+w-2,fy+1,fr); BOLT(x0,fy+fh-3,fr); BOLT(x0+w-2,fy+fh-3,fr);
  PropDone(18,44,15,4.5f);
}
void PaintBarrel(int k){
  Color col=k==0?C(156,42,34):k==1?C(52,84,136):C(184,152,42);
  CYLV(8,20,16,24,col,40); ELL(16,20,8,3.2f,SH(col,-30)); ELL(16,19.5f,7,2.6f,SH(col,22)); DISC(19,19,1.2f,C(60,60,64));
  for(int ry:{27,37}){ HL(8,ry,16,SH(col,-40)); HL(8,ry+1,16,SH(col,18)); }
  for(int i=0;i<4;i++){ HL(16-i,30+i,1+i*2,C(230,220,190)); HL(16-i,36-i,1+i*2,C(230,220,190)); } PX(16,32,INK); PX(16,33,INK);
  PropDone(17,44,10,3.5f);
}
void PaintGas(int k){
  Color col=k==0?C(70,140,82):C(190,170,60);
  CYLV(11,12,10,32,col,40); ELL(16,12,5,3,SH(col,10)); RC(14,5,4,6,C(150,152,160)); HL(12,4,8,C(170,40,34)); HL(12,5,8,C(110,20,18));
  STRIPES(11,26,10,4,4,C(220,200,80),INK); for(int i=0;i<3;i++) HL(15-i,34+i,1+i*2,C(230,220,200)); HL(11,43,10,SH(col,-50));
  PropDone(17,44,7,3);
}
void PaintTerminal(int st){
  Color body=C(72,76,86);
  BEV(10,36,12,9,SH(body,-12),10,-18); HL(10,44,12,INK);
  BEV(6,13,20,24,body,14,-20); BEV(7,15,18,14,C(34,36,44),10,-10);
  Color scr= st==0?C(46,24,12): st==1?C(10,40,20): C(10,12,14); RC(9,17,14,10,scr);
  if(st==3){ LN(10,18,20,26,C(200,210,220)); LN(16,17,13,26,C(160,170,180)); LN(15,21,22,19,C(140,150,160)); }
  if(st==2){ HL(9,17,14,C(30,34,38)); }
  Box3(5,30,22,3,3,SH(body,10),SH(body,-10)); for(int x=7;x<25;x+=2) PX(x,31,(x%6==1)?C(200,120,40):C(30,30,34));
  VL(24,6,8,C(110,112,120)); PX(24,5,st<2?C(255,90,60):C(80,40,30));
  PropDone(17,45,11,3.5f);
}
void PaintGenerator(bool on){
  Color body=C(80,86,96), coil=on?C(190,110,40):C(90,70,56);
  Box3(4,18,24,12,15,SH(body,8),body); DISC(16,24,5.5f,C(16,16,18)); RING(16,24,5,6.5f,SH(body,-20));
  for(int a=0;a<4;a++){ float an=a*1.571f+0.4f; LN(16,24,16+(int)(cosf(an)*5),24+(int)(sinf(an)*4),C(90,94,104)); }
  for(int cx:{1,25}){ CYLV(cx,12,6,28,C(70,72,80),30); for(int y=15;y<38;y+=4) HL(cx,y,6,coil); }
  STRIPES(6,38,20,4,6,C(204,168,50),INK); RC(8,32,6,4,C(20,20,22)); RC(18,32,6,4,C(20,20,22)); PX(10,33,on?C(80,220,90):C(40,50,40));
  PropDone(17,45,15,4);
}
void PaintLocker(int k,int st){
  Color lc=k==0?C(80,94,108):C(98,90,74);
  BEV(6,2,20,42,lc,14,-22); VL(16,3,40,SH(lc,-30)); VL(17,3,40,SH(lc,10));
  for(int y=6;y<=10;y+=2){ HL(8,y,6,SH(lc,-28)); HL(19,y,6,SH(lc,-28)); } VL(14,20,5,SH(lc,34)); VL(19,20,5,SH(lc,34));
  RC(9,13,5,3,C(200,196,180)); HL(10,14,3,C(60,60,60)); RC(7,43,3,2,C(30,30,32)); RC(22,43,3,2,C(30,30,32));
  if(st==2){ RC(17,3,9,40,C(16,18,20)); HL(17,16,9,SH(lc,-10)); HL(17,28,9,SH(lc,-10)); RC(19,18,5,9,C(150,70,40)); RC(19,30,4,8,C(70,80,70));
    for(int j=0;j<42;j++) HL(26,2+j,4-(j<3||j>38?2:0),SH(lc,j%7==0?-20:-6)); VL(29,4,38,SH(lc,-30)); }
  PropDone(17,45,11,3.5f);
}
void PaintMedSt(bool live){
  Color w=C(210,214,220);
  BEV(5,8,22,30,w,14,-34); RC(5,8,22,3,C(180,40,36)); RC(8,14,16,12,C(30,36,40));
  Color cr=live?C(80,220,150):C(70,80,80); RC(14,15,4,10,cr); RC(11,18,10,4,cr);
  RC(9,28,14,4,C(40,44,48)); HL(9,28,14,C(90,96,100)); LN(24,30,28,40,C(40,40,44)); RC(10,38,12,6,C(150,154,160)); HL(10,38,12,C(200,204,210));
  PropDone(17,45,11,3.5f);
}
void PaintPipe(bool vert,bool broken){
  Color pc=C(132,100,70), fl=C(96,90,84);
  if(!vert){
    for(int x=0;x<32;x++) if(!broken||x<11||x>20) CYLH(x,24,1,12,pc,40);
    for(int fx:{3,26}) BEV(fx,22,3,16,fl,14,-18);
    RC(6,36,4,8,C(50,50,54)); RC(22,36,4,8,C(50,50,54));
    if(!broken){ RING(16,21,3,4.6f,C(170,40,34)); LN(16,17,16,25,C(150,36,30)); LN(12,21,20,21,C(150,36,30)); VL(16,21,3,C(90,90,96)); }
    else { ELL(11,30,2,6,C(14,12,10)); ELL(21,30,2,6,C(14,12,10)); LN(10,24,13,22,SH(pc,20)); LN(21,36,19,38,SH(pc,-20)); }
  } else {
    for(int y=8;y<46;y++) if(!broken||y<22||y>31) CYLV(10,y,12,1,pc,40);
    for(int fy:{10,40}) BEV(8,fy,16,3,fl,14,-18);
    if(!broken){ RING(24,26,2.5f,4,C(170,40,34)); } else { ELL(16,22,6,2,C(14,12,10)); ELL(16,32,6,2,C(14,12,10)); }
  }
  PropDone(17,44,14,3.5f);
}
void PaintTable(int st){
  Color top=C(104,100,94), edge=C(64,60,56);
  if(st<2){ RC(5,39,3,6,C(40,40,44)); RC(24,39,3,6,C(40,40,44)); BEV(3,20,26,16,top,14,-10); BEV(3,36,26,4,edge,8,-14); HL(4,21,24,SH(top,18));
    if(st==0){ BEV(6,23,11,7,C(150,154,160),12,-16); DISC(10,26,2,C(220,214,200)); DISC(22,27,2.2f,C(180,60,40)); PX(22,26,C(240,200,180)); DISC(24,32,1.6f,C(200,200,210)); }
    else { RC(14,24,8,6,C(200,196,180)); HL(15,26,6,C(120,118,110)); BEV(6,30,6,4,C(30,34,40),8,-8); RC(7,31,4,2,C(70,200,190)); DISC(24,24,2,C(130,90,60)); } }
  else { RC(5,12,3,12,C(56,54,52)); RC(24,12,3,12,C(56,54,52)); PX(5,12,SH(edge,30)); PX(24,12,SH(edge,30));
    BEV(2,22,28,18,SH(top,-22),10,-14); HL(2,22,28,SH(top,10)); RCO(5,25,22,12,SH(top,-40)); LN(5,25,26,36,SH(top,-36)); RC(2,40,28,3,edge);
    DISC(8,44,1.6f,C(200,200,210)); }
  PropDone(17,44,15,4);
}
void PaintCore(){
  BEV(7,35,18,9,C(52,56,66),12,-20); HL(7,44,18,INK); RC(10,37,12,2,C(30,30,36));
  BEV(9,6,14,5,C(90,94,104),14,-20); BEV(9,31,14,5,C(90,94,104),14,-20);
  for(int x=10;x<22;x++){ float t=(x-10)/11.f; int d=(int)(50*(0.5f-fabsf(t-0.4f))); VL(x,11,20,C(50+d,170+d,210+d/2)); }
  VL(15,11,20,C(220,250,255)); VL(16,11,20,C(170,240,255)); for(int y=13;y<31;y+=4) HL(10,y,12,C(30,110,150));
  PropDone(17,45,10,3.5f);
}
void PaintCorpse(int k){
  Color suit=k==0?C(170,100,40):C(80,92,112), skin=C(196,150,120);
  for(int k=0;k<5;k++) ELL(9+HN(k,1,k+3)%16,33+HN(k,2,k+3)%8,4+HN(k,3,k)%4,2.5f+HN(k,4,k)%2,C(104,12,10,230)); SOFT(16,36,14,7,C(90,8,8),120); HL(10,36,6,C(170,60,50,160));
  if(k==0){ DISC(6,32,3.5f,skin); RC(3,29,6,2,C(70,50,36)); PX(5,32,INK); RC(10,28,11,8,suit); HL(10,28,11,SH(suit,26)); HL(10,35,11,SH(suit,-30)); RC(13,30,5,3,SH(suit,-22));
    RC(21,29,10,3,SH(suit,-14)); RC(21,33,9,3,SH(suit,-20)); RC(30,28,2,4,C(40,40,44)); RC(29,33,3,3,C(40,40,44));
    for(int i=0;i<6;i++){ RC(12+i/2,27-i,2,1,suit); RC(14-i/3,36+i,2,1,SH(suit,-10)); } RC(15,21,2,2,skin); RC(12,42,2,2,skin); }
  else { DISC(24,26,3.4f,C(150,160,170)); DISC(24,26,2.2f,C(30,50,70)); PX(23,25,C(140,180,210)); for(int i=0;i<10;i++) RC(21-i,28+i,6,2,suit); LN(10,36,4,40,suit); LN(12,38,10,44,suit); LN(25,30,29,36,suit); LN(18,30,14,26,suit); }
  PropDone(17,42,14,4,70);
}
void PaintLoot(int k){
  Color bag=k==0?C(74,84,60):C(70,62,90);
  ELL(13,37,9,5.5f,SH(bag,-14)); ELL(13,35.5f,8,4.5f,bag); LN(7,33,19,36,SH(bag,-30)); RC(11,30,4,3,SH(bag,20));
  BEV(18,29,9,8,C(124,112,80),14,-20); HL(18,32,9,C(84,74,50)); RC(21,30,3,2,C(210,176,60));
  CYLV(4,30,4,8,C(150,40,36),30); PX(5,30,C(230,220,200)); DISC(24,40,1.5f,C(220,186,80));
  PropDone(16,42,13,3.5f);
}
void PaintMine(){ ELL(16,36,8,4.5f,C(50,52,48)); ELL(16,35,7,3.5f,C(84,88,80)); RING(16,35,4,5,C(196,160,46)); DISC(16,35,2,C(60,20,18));
  for(int i=0;i<4;i++){ float an=i*1.571f+0.78f; PX(16+(int)(cosf(an)*8),35+(int)(sinf(an)*4.5f),C(150,150,150)); } PropDone(16,39,10,3,80); }
void PaintCover(){
  RC(7,14,2,16,C(60,62,66)); RC(23,14,2,16,C(60,62,66));
  for(int j=0;j<20;j++) HL(2+(j<3?0:0),22+j,28,j<2?C(150,156,150):C(92,98,92));
  RCO(2,22,28,20,C(40,44,40)); for(int i=0;i<3;i++){ int cx=7+i*9; LN(cx-3,30,cx,27,C(210,176,50)); LN(cx,27,cx+3,30,C(210,176,50)); LN(cx-3,31,cx,28,C(210,176,50)); LN(cx,28,cx+3,31,C(210,176,50)); }
  RC(10,34,12,2,C(14,14,16)); HL(2,41,28,C(50,54,50)); RC(3,42,4,3,C(50,50,54)); RC(25,42,4,3,C(50,50,54));
  PropDone(17,45,15,3.5f);
}
void PaintBunk(int k,int o){ // k 0/1 quarters blanket colour, 2 medical; o: pillow 0 top 1 bottom 2 left 3 right
  Color fr=k==2?C(170,176,184):C(80,84,94), bl=k==0?C(60,80,124):k==1?C(124,52,46):C(222,224,228), pil=k==2?C(160,200,230):C(214,208,196);
  auto MAP=[&](int x,int y,int& X,int& Y){ if(o==0){ X=x; Y=y; } else if(o==1){ X=x; Y=59-y; } else if(o==2){ X=y-12; Y=x+13; } else { X=43-y; Y=x+13; } };
  // painted in the "pillow at top" frame (x 5..26, y 12..43) and mapped to the requested orientation
  for(int y=12;y<44;y++) for(int x=5;x<27;x++){
    Color c=BLANK;
    if(x==5||x==26||y==12||y==43) c=SH(fr,-20);
    else if(y<16) c=(y==13)?SH(fr,20):fr;
    else if(y<23){ c=(x>7&&x<24)?((y==16)?SH(pil,14):pil):SH(bl,-30); if(x>7&&x<24&&y==22) c=SH(pil,-30); }
    else { c=(y==23)?SH(bl,20):(y==24?SH(bl,-20):bl); if(k!=2&&(x+y)%9==0) c=SH(bl,-8); if(x==6||x==25) c=SH(bl,-26); }
    int X,Y; MAP(x,y,X,Y); PX(X,Y,c); }
  if(k==2){ int X,Y; MAP(15,13,X,Y); RC(X-3,Y-1,7,3,C(30,36,40)); PX(X-2,Y,C(90,230,140)); }
  OUTLINE(INK); if(o>=2) SHADOW(17,44,15,4,110); else SHADOW(17,45,12,4,110);
}
void PaintConsole(bool broken,int o){ // o: 0 faces down (wall above) 1 faces up 2 faces left 3 faces right
  Color body=C(62,66,78), desk=C(84,88,100), scr=broken?C(10,10,12):C(8,26,34);
  if(o==0){ for(int m=0;m<3;m++){ int mx=2+m*10; BEV(mx,8,9,16,C(34,36,44),10,-12); RC(mx+1,10,7,11,scr); RC(mx+3,24,3,3,C(40,40,46));
      if(broken&&m!=1){ LN(mx+1,10,mx+7,20,C(180,190,200)); LN(mx+6,11,mx+2,18,C(140,150,160)); } }
    Box3(1,27,30,8,9,desk,body); for(int x=4;x<28;x+=2){ PX(x,29,C(30,30,36)); PX(x,31,(x%8==0)?C(200,140,50):C(30,30,36)); } RC(12,37,8,4,C(24,24,28)); }
  else if(o==1){ Box3(1,16,30,8,6,desk,body); for(int m=0;m<3;m++){ int mx=2+m*10; BEV(mx,28,9,12,C(40,42,50),10,-16); for(int y=31;y<38;y+=2) HL(mx+2,y,5,C(24,24,28)); } }
  else { bool L=o==2; int dx=L?4:10;
    Box3(dx,14,18,22,8,desk,body); for(int m=0;m<3;m++){ int my=12+m*10; int sx=L?22:6; BEV(sx,my,4,10,C(34,36,44),10,-12); RC(L?sx-1:sx+4,my+1,1,8,broken?C(30,30,30):C(60,170,190)); }
    for(int y=17;y<34;y+=2) HL(L?dx+3:dx+5,y,10,(y%6==1)?C(200,140,50):C(30,30,36)); }
  if(broken){ SOFT(16,22,10,6,C(0,0,0),110); }
  PropDone(17,45,15,4);
}
void PaintShelf(int k){
  Color post=C(90,94,102);
  for(int s=0;s<3;s++){ int sy=13+s*12;
    for(int i=0;i<4;i++){ int bx=6+i*5+HN(i,s,k)%2; int kind=HN(i,s,k+3)%4; int bh=4+HN(i,s,k+7)%5;
      if(kind==0) BEV(bx,sy-bh,5,bh,C(130,110,76),12,-20); else if(kind==1) BEV(bx,sy-bh,4,bh,C(70,96,120),12,-20);
      else if(kind==2){ CYLV(bx,sy-bh,4,bh,HN(i,s,k)%2?C(170,50,40):C(190,170,60),30); }
      else { BEV(bx,sy-3,5,3,C(60,64,70),10,-14); } }
    BEV(4,sy,24,2,C(110,114,122),14,-24); }
  RC(3,4,2,42,post); RC(27,4,2,42,post); VL(3,4,42,SH(post,26)); VL(28,4,42,SH(post,-26)); HL(3,4,26,SH(post,-10));
  PropDone(17,46,14,3.5f);
}
void PaintTank(int k){
  Color liq=k==0?C(60,170,150):C(150,190,60);
  BEV(5,36,22,9,C(60,64,74),12,-20); HL(5,44,22,INK); for(int x=8;x<25;x+=4) PX(x,40,C(90,200,140));
  for(int y=7;y<36;y++) for(int x=7;x<25;x++){ float t=(x-7)/17.f; int d=(int)(30*(0.5f-fabsf(t-0.4f))); PX(x,y,SH(MX(liq,C(10,20,20),0.45f),d)); }
  if(k==0){ DISC(16,16,3.5f,C(20,40,36)); ELL(16,24,4.5f,6,C(20,40,36)); LN(12,22,9,28,C(20,40,36)); LN(20,22,23,27,C(20,40,36)); LN(14,29,13,34,C(20,40,36)); LN(18,29,19,34,C(20,40,36)); PX(15,15,C(140,230,200)); PX(17,15,C(140,230,200)); }
  else { ELL(16,18,5,4,C(30,40,20)); for(int t=0;t<5;t++) for(int j=0;j<12;j++) PX(12+t*2+(int)(sinf(j*0.6f+t)*1.5f),21+j,C(30,40,20)); PX(15,17,C(255,200,60)); }
  VL(8,7,29,C(220,250,245,150)); VL(9,7,29,C(220,250,245,70)); VL(23,7,29,C(255,255,255,40)); HL(7,7,18,C(200,240,230,120));
  BEV(5,3,22,5,C(90,94,104),14,-20); RC(10,0,3,4,C(70,72,80)); RC(19,1,3,3,C(70,72,80));
  PropDone(17,45,12,3.5f);
}
void PaintPlanter(int k){
  Box3(2,30,28,4,10,C(90,94,100),C(70,74,82)); RC(4,31,24,3,C(64,46,30)); for(int x=4;x<28;x+=3) PX(x,32,C(90,66,44));
  HL(2,38,28,C(60,140,180)); for(int x=4;x<28;x+=6) PX(x,38,C(150,220,240));
  if(k==0){ for(int p=0;p<5;p++){ int cx=6+p*5; for(int l=0;l<6;l++){ float an=-2.6f+l*0.45f; int lx=cx+(int)(cosf(an)*5), ly=30+(int)(sinf(an)*9);
        LN(cx,31,lx,ly,C(50,110,48)); ELL(lx,ly,2,1.4f,(l+p)%2?C(84,166,70):C(60,140,58)); PX(lx-1,ly-1,C(150,220,110)); } } }
  else { for(int p=0;p<4;p++){ int cx=6+p*7; VL(cx,10+p%2*3,21,C(60,120,50)); VL(cx+1,10+p%2*3,21,C(40,90,40));
      for(int l=0;l<4;l++){ int ly=14+l*4+p%2*3; LN(cx,ly,cx+(l%2?3:-3),ly-2,C(84,160,64)); } DISC(cx+(p%2?2:-2),20+p%3*3,1.6f,p%2?C(210,60,50):C(220,190,60)); } }
  RC(1,4,30,3,C(50,44,60)); HL(1,4,30,C(90,80,100)); RC(3,5,26,1,C(150,80,170));
  PropDone(17,45,15,4);
}
void PaintMachine(int f,bool dmg){
  Color body=C(84,88,100), dark=C(44,46,54);
  BEV(1,14,30,12,SH(body,10),14,-10); BEV(1,26,30,18,body,10,-24); HL(1,26,30,SH(body,26));
  for(int p=0;p<2;p++){ int px=5+p*16; int off=dmg?(p?3:0):((f+p*2)%4); off=off==3?1:off; int top=6+off*2;
    RC(px,top,7,16-off*2,C(150,154,164)); VL(px,top,16-off*2,C(200,204,214)); VL(px+6,top,16-off*2,C(90,94,104)); BEV(px-1,top-2,9,3,C(70,72,80),12,-16); BEV(px-1,22,9,4,dark,8,-12); }
  RC(4,30,24,8,C(18,18,22)); for(int y=31;y<38;y+=2) HL(4,y,24,SH(body,-14)); STRIPES(1,41,30,3,6,C(204,168,50),INK);
  RC(12,15,8,6,C(24,24,28)); HL(12,15,8,C(70,72,80)); for(int i=0;i<3;i++) PX(13+i*3,18,C(40,40,44));
  if(dmg){ SOFT(10,32,9,7,C(4,4,4),150); SOFT(24,20,6,5,C(4,4,4),130); LN(18,28,24,36,C(20,20,22)); LN(24,36,22,40,C(20,20,22)); RC(22,31,3,2,C(255,140,40)); }
  PropDone(17,46,16,4);
}
void PaintBench(int k){
  Color top=C(112,102,86), front=C(72,66,58);
  RC(3,38,3,7,C(40,40,44)); RC(26,38,3,7,C(40,40,44)); Box3(2,20,28,12,8,top,front); for(int dx:{6,17}){ RCO(dx,33,9,5,SH(front,-24)); HL(dx+3,35,3,C(170,170,176)); }
  BEV(3,17,6,6,C(110,114,122),14,-20); RC(4,15,4,2,C(80,84,90));
  if(k==0){ LN(12,24,20,27,C(160,164,172)); DISC(20,27,1.5f,C(160,164,172)); RC(22,22,6,2,C(180,50,40)); HL(22,22,8,C(150,150,156)); RING(14,28,1,2.5f,C(200,170,60)); }
  else { RC(11,23,13,4,C(50,52,58)); HL(11,23,13,C(90,92,100)); RC(16,27,3,3,C(50,52,58)); RC(24,26,4,3,C(150,40,36)); for(int i=0;i<4;i++) PX(12+i*4,29,C(200,180,90)); }
  VL(27,8,12,C(80,84,90)); LN(27,8,22,12,C(80,84,90)); RC(20,12,4,2,C(60,62,70));
  PropDone(17,45,15,4);
}

// ================================================================ runtime helpers
int EnvI(){ return std::max(0,std::min(ENV_COUNT-1,MS.env)); }
inline Color Mul(Color c,Color sh){ return {(unsigned char)(c.r*sh.r/255),(unsigned char)(c.g*sh.g/255),(unsigned char)(c.b*sh.b/255),c.a}; }
inline bool Lit(Color sh){ return sh.g>=60; }
inline Color Em(Color c,Color sh,float boost=0.6f){ if(!Lit(sh)) return Mul(c,sh); return Mul(c,MX(sh,WHITE,boost)); }
inline Color Fa(Color c,float a){ return ColorAlpha(c,std::max(0.f,std::min(1.f,a))); }
void BL(Slot s,float px,float py,Color sh){ DrawTexturePro(TEX,{(float)s.x,(float)s.y,32,32},{px,py,16,16},{0,0},0,sh); }
void BLF(Slot s,float px,float py,Color sh,uint32_t h){ float w=(h&1)?-32.f:32.f, hh=(h&2)?-32.f:32.f; DrawTexturePro(TEX,{(float)s.x,(float)s.y,w,hh},{px,py,16,16},{0,0},0,sh); }
void BLP(Slot s,float px,float py,Color sh){ DrawTexturePro(TEX,{(float)s.x,(float)s.y,32,48},{px,py-8,16,24},{0,0},0,sh); }
// rectangles in source-pixel units relative to a tile (R) or a prop slot (RP, whose origin sits 16 px above the tile)
void R(float px,float py,float x,float y,float w,float h,Color c){ DrawRectangleRec({px+x*0.5f,py+y*0.5f,w*0.5f,h*0.5f},c); }
void RP(float px,float py,float x,float y,float w,float h,Color c){ R(px,py-8,x,y,w,h,c); }
void GradV(Rectangle r,Color top,Color bot){ DrawRectangleGradientEx(r,top,bot,bot,top); }
void GradH(Rectangle r,Color l,Color rr){ DrawRectangleGradientEx(r,l,l,rr,rr); }

int TT(int x,int y){ return InB(x,y)?At(x,y).t:T_SPACE; }
bool WallishT(int t){ return t==T_WALL||t==T_VENT||t==T_SHUTTER||t==T_AIRLOCK||t==T_AIRLOCK_OPEN||t==T_WINDOW||t==T_WINDOW_BROKEN||t==T_DOOR||t==T_DOOR_OPEN||t==T_DOOR_LOCKED; }
bool Wallish(int x,int y){ return WallishT(TT(x,y)); }
bool HasFace(int x,int y){ return Wallish(x,y)&&!Wallish(x,y+1); }
bool OpenT(int t){ return t==T_FLOOR||t==T_GRATE||t==T_WATER||t==T_EXTRACT||t==T_RUBBLE; }
int CapMask(int x,int y){ return (!Wallish(x,y-1)?1:0)|(!Wallish(x+1,y)?2:0)|(!Wallish(x,y+1)?4:0)|(!Wallish(x-1,y)?8:0); }
bool VertRun(int x,int y){ return Wallish(x,y-1)&&Wallish(x,y+1); }

Slot FloorAt(int x,int y,int rt){
  int env=EnvI(); rt=rt%RT_COUNT; uint32_t h=Hash((uint32_t)(x>>1)*911u+(uint32_t)rt*7u,(uint32_t)(y>>1)*353u+(uint32_t)env); int r=h%20; int v=r<7?0:r<13?1:r<17?2:3;
  return FLOOR[env][rt][v][(x&1)+(y&1)*2]; }
int FaceVariant(int x,int y,int rt){
  if(TT(x,y+1)==T_SPACE) return FV_EXT;
  { uint32_t e=Hash((uint32_t)x*71u+3u,(uint32_t)y*37u+9u)%100u; if(e<18) return FV_ENV; if(e<32) return FV_ENVB; }
  const uint8_t* w=FW[rt%RT_COUNT]; int sum=0; for(int i=0;i<10;i++) sum+=w[i];
  int r=(int)(Hash((uint32_t)x*13u+5u,(uint32_t)y*29u+11u)%(uint32_t)sum); for(int i=0;i<10;i++){ if(r<w[i]) return i==FV_SIGN?FV_SIGN+rt%RT_COUNT:i; r-=w[i]; } return FV_PLAIN; }

void FaceEnds(int x,int y,float px,float py,Color sh){
  const EP& E=EPS[EnvI()];
  if(!HasFace(x-1,y)){ if(!Wallish(x-1,y)){ R(px,py,0,12,1,20,Mul(INK,sh)); R(px,py,1,12,1,20,Mul(SH(E.trim,-20),sh)); } else GradH({px,py+6,2.5f,10},Fa(BLACK,0.5f),Fa(BLACK,0)); }
  if(!HasFace(x+1,y)){ if(!Wallish(x+1,y)){ R(px,py,31,12,1,20,Mul(INK,sh)); R(px,py,30,12,1,20,Mul(SH(E.wall,-24),sh)); } else GradH({px+13.5f,py+6,2.5f,10},Fa(BLACK,0),Fa(BLACK,0.5f)); }
}
Color ScreenCol(int rt){ switch(rt){ case RT_MEDBAY: return C(110,240,160); case RT_LAB: return C(110,230,240); case RT_BRIDGE: return C(120,170,255); case RT_ENGINE: return C(255,180,70); case RT_ARMORY: return C(255,110,90); default: return C(140,230,190); } }
void ScreenLines(float px,float py,float sx,float sy,float sw,int rows,Color col,Color sh,uint32_t h,float t,bool prop=false){
  int step=(int)(t*3+h%7);
  for(int i=0;i<rows;i++){ uint32_t q=Hash(h+(uint32_t)i*31u,(uint32_t)(step+i)); float w=1+(float)(q%(uint32_t)std::max(1.f,sw)); Color c=Em(col,sh); if(i==(step%rows)) c=Em(SH(col,60),sh);
    if(prop) RP(px,py,sx,sy+i*2,w,1,Fa(c,0.9f)); else R(px,py,sx,sy+i*2,w,1,Fa(c,0.9f)); }
}

void EnvFaceFX(int x,int y,float px,float py,Color sh,bool b,float t,uint32_t h){
  int env=EnvI(); if(!Lit(sh)) return; int sd=env*131+(b?FV_ENVB:FV_ENV)*7; constexpr int F=12;
  switch(env){
  case ENV_HULL:
    if(!b){ float on= h%5==0? ((fmodf(t*1.7f+h%13,3.1f)<0.1f)?0.2f:1.f) : 1.f; Color n1=Em(NEON(sd),sh,0.9f), n2=Em(NEON(sd+1),sh,0.9f);
      R(px,py,5,F+2,7,1,Fa(n1,on)); R(px,py,5,F+16,7,1,Fa(n1,on)); R(px,py,5,F+2,1,15,Fa(n1,on)); R(px,py,11,F+2,1,15,Fa(n1,on));
      R(px,py,2,F,13,21,Fa(n1,0.12f*on)); R(px,py,17,F+4,11,1,n2); R(px,py,17,F+9,11,1,n2); R(px,py,15,F+2,15,10,Fa(n2,0.1f+0.04f*sinf(t*3+x))); }
    else { for(int lx:{3,28}){ float a=0.6f+0.2f*sinf(t*2+lx+x); DrawCircleV({px+lx*0.5f+0.25f,py+(F+9)*0.5f},2.2f,Fa(Em(C(255,70,40),sh,0.9f),0.25f*a)); R(px,py,lx-1,F+8,3,3,Fa(Em(C(255,90,50),sh,0.9f),a)); } }
    break;
  case ENV_CRYO: if(b) for(int sx:{5,27}) R(px,py,sx,F+3,1,13,Em(C(226,244,255),sh,0.9f)); break;
  case ENV_BIO: { float a=0.5f+0.5f*sinf(t*1.3f+x*0.7f+y); if(b){ for(int i=0;i<3;i++) R(px,py,5+i*5,F+12-i*2,5,1,Fa(Em(C(200,140,255),sh,0.9f),0.5f+0.5f*a)); }
    else DrawCircleV({px+8,py+(F+11)*0.5f},5,Fa(Em(C(170,110,255),sh),0.08f*a)); break; }
  case ENV_SCRAP: if(!b){ R(px,py,26,F,2,1,fmodf(t*0.9f+h%7,1.4f)<0.9f?Em(C(255,230,80),sh,0.9f):Mul(C(80,70,20),sh)); }
    else { float a=0.5f+0.5f*sinf(t*2.2f+h%9); DrawRing({px+8,py+(F+8)*0.5f+0.25f},2.2f,2.9f,0,360,18,Fa(Em(C(255,226,70),sh,0.9f),0.4f+0.6f*a)); } break;
  case ENV_REACTOR:
    if(!b){ float a=0.5f+0.5f*sinf(t*2.4f+x); R(px,py,13,F+1,6,17,Fa(Em(C(170,120,255),sh),0.15f+0.15f*a));
      float r0=t*90+h%90; DrawRing({px+3,py+(F+8)*0.5f+0.25f},1.6f,2.3f,r0,r0+220,16,Fa(Em(C(190,140,255),sh,0.9f),0.9f)); DrawRing({px+13,py+(F+8)*0.5f+0.25f},1.6f,2.3f,-r0,-r0+220,16,Fa(Em(C(130,170,255),sh,0.9f),0.9f)); }
    else { float a=0.5f+0.5f*sinf(t*3+x); R(px,py,14,F+2,4,15,Fa(Em(C(160,190,255),sh,0.9f),0.3f+0.4f*a)); }
    break;
  default: break;
  }
}

void DrawWallFaceFX(int x,int y,float px,float py,Color sh,int fv,int rt,float t){
  const EP& E=EPS[EnvI()]; uint32_t h=Hash((uint32_t)x*3u+1u,(uint32_t)y*7u+3u);
  switch(fv){
  case FV_LIGHT: { bool flick=h%6==0; float on=flick?((fmodf(t*7+h%13,4.3f)<0.25f||fmodf(t*1.3f+h%5,3.f)<0.12f)?0.15f:1.f):1.f;
    Color lc=Em(E.lamp,sh,0.8f); R(px,py,10,15,12,2,Fa(lc,0.3f+0.7f*on)); if(on>0.5f&&Lit(sh)) R(px,py,9,17,14,1,Fa(lc,0.25f)); break; }
  case FV_SCREEN: ScreenLines(px,py,10,16,12,4,ScreenCol(rt),sh,h,t); break;
  case FV_LOCKERS: if(Lit(sh)){ R(px,py,13,16,1,1,Em(C(90,230,100),sh)); R(px,py,27,16,1,1,Em(C(90,230,100),sh)); } break;
  case FV_ENV: case FV_ENVB: EnvFaceFX(x,y,px,py,sh,fv==FV_ENVB,t,h); break;
  default: break;
  }
}

void DrawWater(int x,int y,float px,float py,Color sh,float t){
  int env=EnvI(); uint32_t wh=Hash(x,y*7); BLF(WATER[env][wh%3],px,py,sh,wh>>4);
  Color hi=Mul(SH(EPS[env].water,60),sh), lo=Mul(C(0,0,0,255),sh);
  auto dry=[&](int ax,int ay){ return TT(ax,ay)!=T_WATER; };
  if(dry(x,y-1)) GradV({px,py,16,2.5f},Fa(lo,0.55f),Fa(lo,0));
  if(dry(x,y+1)) R(px,py,0,31,32,1,Fa(hi,0.7f));
  if(dry(x-1,y)){ R(px,py,0,0,1,32,Fa(lo,0.4f)); R(px,py,1,0,1,32,Fa(hi,0.35f)); }
  if(dry(x+1,y)) R(px,py,31,0,1,32,Fa(hi,0.5f));
  if(!Lit(sh)) return;
  for(int k=0;k<2;k++){ uint32_t h=Hash((uint32_t)x*5u+(uint32_t)k,(uint32_t)y*11u); float ph=t*(1.1f+k*0.4f)+(h%100)*0.07f; float a=0.5f+0.5f*sinf(ph);
    float rx=2+(h%20)+sinf(ph*0.7f)*2, ry=4+((h>>8)%24); R(px,py,rx,ry,4+(h>>4)%4,1,Fa(Em(SH(EPS[env].water,90),sh,0.2f),0.5f*a)); }
}

} // namespace

// ================================================================ build
void PXA_Build(){
  PIX.assign((size_t)AW*AROWS*SPITCH,BLANK); nslot=0; maxRow=0;
  for(int e=0;e<ENV_COUNT;e++){
    for(int th=0;th<RT_COUNT;th++) for(int v=0;v<4;v++){ PaintFloor(e,th,v); for(int q=0;q<4;q++){ FLOOR[e][th][v][q]=NewSlot(); CopyTmp((q&1)*32,(q>>1)*32,FLOOR[e][th][v][q]); } }
    for(int o=0;o<3;o++) for(int v=0;v<2;v++){ GRATE[e][o][v]=NewSlot(); Use(GRATE[e][o][v]); PaintGrate(e,o,v); }
    for(int m=0;m<16;m++){ CAP[e][m]=NewSlot(); Use(CAP[e][m]); PaintCap(e,m); }
    for(int f=0;f<FV_N;f++){ FACE[e][f]=NewSlot(); Use(FACE[e][f]); PaintFace(e,f); }
    for(int s=0;s<3;s++){ DOORH[e][s]=NewSlot(); Use(DOORH[e][s]); PaintDoorH(e,s); DOORV[e][s]=NewSlot(); Use(DOORV[e][s]); PaintDoorV(e,s); }
    for(int b=0;b<2;b++){ WINF[e][b]=NewSlot(); Use(WINF[e][b]); PaintWinFace(e,b); for(int k=0;k<3;k++){ WSTRIP[e][b][k]=NewSlot(); Use(WSTRIP[e][b][k]); PaintWinStrip(e,b,k); } }
    SHUTF[e]=NewSlot(); Use(SHUTF[e]); PaintShutF(e); for(int k=0;k<3;k++){ SHUTS[e][k]=NewSlot(); Use(SHUTS[e][k]); PaintShutS(e,k); }
    VENTF[e]=NewSlot(); Use(VENTF[e]); PaintVentF(e); VENTC[e]=NewSlot(); Use(VENTC[e]); PaintVentC(e);
    for(int o=0;o<2;o++){ ALKF[e][o]=NewSlot(); Use(ALKF[e][o]); PaintAlkF(e,o); ALKT[e][o]=NewSlot(); Use(ALKT[e][o]); PaintAlkT(e,o); }
    for(int v=0;v<3;v++){ WATER[e][v]=NewSlot(); Use(WATER[e][v]); PaintWater(e,v); } for(int v=0;v<2;v++){ RUBBLE[e][v]=NewSlot(); Use(RUBBLE[e][v]); PaintRubble(e,v); }
    for(int k=0;k<3;k++){ ENVD[e][k]=NewSlot(); Use(ENVD[e][k]); PaintEnvDressing(e,k); }
  }
  EXTRACT=NewSlot(); Use(EXTRACT); PaintExtract();
  for(int c=0;c<3;c++) for(int m=0;m<16;m++){ RUG[c][m]=NewSlot(); Use(RUG[c][m]); PaintRug(c,m); }
  PaintDecals();
  for(int k=0;k<3;k++) for(int o=0;o<2;o++){ CRATE[k][o]=NewSlot(); Use(CRATE[k][o],48); PaintCrate(k,o); }
  for(int k=0;k<3;k++){ BARREL[k]=NewSlot(); Use(BARREL[k],48); PaintBarrel(k); }
  for(int k=0;k<2;k++){ GASC[k]=NewSlot(); Use(GASC[k],48); PaintGas(k); }
  for(int s=0;s<4;s++){ TERM[s]=NewSlot(); Use(TERM[s],48); PaintTerminal(s); }
  for(int s=0;s<2;s++){ GEN[s]=NewSlot(); Use(GEN[s],48); PaintGenerator(s==0); }
  for(int k=0;k<2;k++) for(int s=0;s<3;s++){ LOCKER[k][s]=NewSlot(); Use(LOCKER[k][s],48); PaintLocker(k,s); }
  for(int s=0;s<2;s++){ MEDST[s]=NewSlot(); Use(MEDST[s],48); PaintMedSt(s==0); }
  for(int o=0;o<2;o++) for(int b=0;b<2;b++){ PIPE[o][b]=NewSlot(); Use(PIPE[o][b],48); PaintPipe(o==1,b==1); }
  for(int s=0;s<3;s++){ TABLE[s]=NewSlot(); Use(TABLE[s],48); PaintTable(s); }
  CORE=NewSlot(); Use(CORE,48); PaintCore();
  for(int k=0;k<2;k++){ CORPSE[k]=NewSlot(); Use(CORPSE[k],48); PaintCorpse(k); LOOTP[k]=NewSlot(); Use(LOOTP[k],48); PaintLoot(k); }
  MINE=NewSlot(); Use(MINE,48); PaintMine(); COVER=NewSlot(); Use(COVER,48); PaintCover();
  for(int k=0;k<3;k++) for(int o=0;o<4;o++){ BUNK[k][o]=NewSlot(); Use(BUNK[k][o],48); PaintBunk(k,o); }
  for(int b=0;b<2;b++) for(int o=0;o<4;o++){ CONSOLE[b][o]=NewSlot(); Use(CONSOLE[b][o],48); PaintConsole(b==1,o); }
  for(int k=0;k<3;k++){ SHELF[k]=NewSlot(); Use(SHELF[k],48); PaintShelf(k); }
  for(int k=0;k<2;k++){ TANK[k]=NewSlot(); Use(TANK[k],48); PaintTank(k); PLANTER[k]=NewSlot(); Use(PLANTER[k],48); PaintPlanter(k); BENCH[k]=NewSlot(); Use(BENCH[k],48); PaintBench(k); }
  for(int f=0;f<4;f++){ MACHINE[f]=NewSlot(); Use(MACHINE[f],48); PaintMachine(f,false); }
  MACHINED=NewSlot(); Use(MACHINED,48); PaintMachine(0,true);
  if(nslot>SCOLS*AROWS) TraceLog(LOG_WARNING,"PXA: atlas overflow (%d slots)",nslot);
  Image img{}; img.width=AW; img.height=(maxRow+1)*SPITCH; img.mipmaps=1; img.format=PIXELFORMAT_UNCOMPRESSED_R8G8B8A8; img.data=PIX.data();
  TEX=LoadTextureFromImage(img); SetTextureFilter(TEX,TEXTURE_FILTER_POINT); SetTextureWrap(TEX,TEXTURE_WRAP_CLAMP);
  PIX.clear(); PIX.shrink_to_fit(); TMP.clear(); TMP.shrink_to_fit();
}

// ================================================================ per-tile drawing
void PXA_Tile(int x,int y,float px,float py,Color sh){
  const Cell& c=At(x,y); int env=EnvI(); float t=(float)GetTime();
  switch(c.t){
  case T_FLOOR: BL(FloorAt(x,y,c.rt),px,py,sh);
    if(c.rt==RT_ENGINE&&Lit(sh)){ // glowing conduits beneath the engine-room grating pulse slowly
      int r=(int)(Hash((uint32_t)(x>>1)*911u+(uint32_t)RT_ENGINE*7u,(uint32_t)(y>>1)*353u+(uint32_t)env)%20u); int v=r<7?0:r<13?1:r<17?2:3;
      int row=(y&1)?(v==3?10:16):14; Color g=Em(MX(EPS[env].stripe,EPS[env].lamp,0.25f),sh,0.7f);
      for(int s=0;s<4;s++){ float a=0.25f+0.25f*sinf(t*2.2f-(x*4+s)*0.55f); R(px,py,s*8,row,8,1,Fa(g,a)); } }
    break;
  case T_GRATE: { bool l=OpenT(TT(x-1,y))||TT(x-1,y)==T_DOOR_OPEN||TT(x-1,y)==T_DOOR||TT(x-1,y)==T_DOOR_LOCKED, r=OpenT(TT(x+1,y))||TT(x+1,y)==T_DOOR_OPEN||TT(x+1,y)==T_DOOR||TT(x+1,y)==T_DOOR_LOCKED;
    bool u=OpenT(TT(x,y-1))||TT(x,y-1)==T_DOOR_OPEN||TT(x,y-1)==T_DOOR||TT(x,y-1)==T_DOOR_LOCKED, d=OpenT(TT(x,y+1))||TT(x,y+1)==T_DOOR_OPEN||TT(x,y+1)==T_DOOR||TT(x,y+1)==T_DOOR_LOCKED;
    int o=((u||d)&&!(l||r))?0:((l||r)&&!(u||d))?1:2; BL(GRATE[env][o][Hash(x*3,y)%5==0?1:0],px,py,sh);
    Color rl=Mul(MX(EPS[env].trim,C(90,94,104),0.5f),sh), rd=Mul(C(20,20,24,255),sh);
    if(Wallish(x-1,y)||TT(x-1,y)==T_SPACE){ R(px,py,0,0,3,32,rd); R(px,py,1,0,1,32,rl); }
    if(Wallish(x+1,y)||TT(x+1,y)==T_SPACE){ R(px,py,29,0,3,32,rd); R(px,py,30,0,1,32,rl); }
    if(Wallish(x,y-1)||TT(x,y-1)==T_SPACE){ R(px,py,0,0,32,3,rd); R(px,py,0,1,32,1,rl); }
    if(Wallish(x,y+1)||TT(x,y+1)==T_SPACE){ R(px,py,0,29,32,3,rd); R(px,py,0,30,32,1,rl); }
    break; }
  case T_WALL: { int m=CapMask(x,y); BL(CAP[env][m],px,py,sh);
    if(m&4){ int fv=FaceVariant(x,y,c.rt); BL(FACE[env][fv],px,py,sh); FaceEnds(x,y,px,py,sh); DrawWallFaceFX(x,y,px,py,sh,fv,c.rt,t); }
    break; }
  case T_DOOR: case T_DOOR_OPEN: case T_DOOR_LOCKED: {
    int st=c.t==T_DOOR?0:c.t==T_DOOR_LOCKED?1:2; bool v=VertRun(x,y);
    Color lc= st==0?C(90,240,110): st==1?C(255,50,40): C(255,180,60); bool blink= st==1? fmodf(t,1.2f)<0.8f : true; Color lcol=blink?Em(lc,sh,0.85f):Mul(SH(lc,-120),sh);
    if(v){ BL(FloorAt(x,y,c.rt),px,py,sh); BL(DOORV[env][st],px,py,sh); if(st==2) R(px,py,15,4,2,1,lcol); else R(px,py,15,5,2,2,lcol); }
    else { if(st==2) BL(FloorAt(x,y,c.rt),px,py,sh); BL(CAP[env][CapMask(x,y)|4],px,py,sh); BL(DOORH[env][st],px,py,sh); R(px,py,14,8,4,2,lcol); FaceEnds(x,y,px,py,sh); }
    break; }
  case T_WINDOW: case T_WINDOW_BROKEN: { int b=c.t==T_WINDOW_BROKEN; int m=CapMask(x,y); BL(CAP[env][m],px,py,sh);
    if(m&4){ BL(WSTRIP[env][b][0],px,py,sh); BL(WINF[env][b],px,py,sh); FaceEnds(x,y,px,py,sh); }
    else BL(WSTRIP[env][b][VertRun(x,y)?2:1],px,py,sh);
    if(!b&&Lit(sh)){ uint32_t h=Hash(x,y); if(fmodf(t*0.7f+h%10,6.f)<0.15f) R(px,py,(m&4)?6+h%20:14,(m&4)?18+h%6:5+h%20,1,1,Em(WHITE,sh)); }
    break; }
  case T_VENT: { int m=CapMask(x,y); BL(CAP[env][m],px,py,sh); if(m&4){ BL(VENTF[env],px,py,sh); FaceEnds(x,y,px,py,sh); } else BL(VENTC[env],px,py,sh); break; }
  case T_SHUTTER: { int m=CapMask(x,y); BL(CAP[env][m],px,py,sh); if(m&4){ BL(SHUTS[env][0],px,py,sh); BL(SHUTF[env],px,py,sh); FaceEnds(x,y,px,py,sh); } else BL(SHUTS[env][VertRun(x,y)?2:1],px,py,sh); break; }
  case T_AIRLOCK: case T_AIRLOCK_OPEN: { int o=c.t==T_AIRLOCK_OPEN; int m=CapMask(x,y); BL(CAP[env][m],px,py,sh);
    bool on=fmodf(t*(o?4.f:1.5f),1.f)<0.5f; Color lc=on?Em(o?C(255,170,40):C(255,50,40),sh,0.9f):Mul(C(80,20,16,255),sh);
    if(m&4){ BL(ALKF[env][o],px,py,sh); R(px,py,14,9,4,2,lc); FaceEnds(x,y,px,py,sh); } else { BL(ALKT[env][o],px,py,sh); R(px,py,3,3,2,2,lc); R(px,py,27,27,2,2,lc); }
    break; }
  case T_WATER: DrawWater(x,y,px,py,sh,t); break;
  case T_EXTRACT: { BL(FloorAt(x,y,c.rt),px,py,sh); BL(EXTRACT,px,py,sh);
    float ph=fmodf(t*0.8f,1.f); Color g=Em(C(120,255,120),sh,0.8f);
    DrawRing({px+8,py+8},2+ph*5.5f,2.5f+ph*5.5f,0,360,24,Fa(g,(1-ph)*0.8f));
    R(px,py,15,15,2,2,fmodf(t,0.8f)<0.4f?g:Mul(C(40,90,40,255),sh)); break; }
  case T_RUBBLE: BL(FloorAt(x,y,c.rt),px,py,sh); BLF(RUBBLE[env][Hash(x,y)%2],px,py,sh,Hash(y,x)); break;
  default: break;
  }
}

void PXA_Deco(int x,int y,float px,float py,Color sh){
  const Cell& c=At(x,y); int env=EnvI(); float t=(float)GetTime();
  bool floorish=c.t==T_FLOOR||c.t==T_GRATE||c.t==T_EXTRACT||c.t==T_RUBBLE||c.t==T_WATER;
  if(!floorish) return;
  // contact shadows under walls give the 3/4 view its depth
  if(Wallish(x,y-1)) GradV({px,py,16,3.5f},Fa(BLACK,0.45f),Fa(BLACK,0));
  if(Wallish(x-1,y)&&!Wallish(x-1,y+1)) GradH({px,py,2,16},Fa(BLACK,0.25f),Fa(BLACK,0));
  if(Wallish(x+1,y)&&!Wallish(x+1,y+1)) GradH({px+14,py,2,16},Fa(BLACK,0),Fa(BLACK,0.25f));
  uint32_t h=Hash((uint32_t)x*31u+7u,(uint32_t)y*17u+3u);
  auto same=[&](int ax,int ay){ return InB(ax,ay)&&At(ax,ay).deco==c.deco; };
  switch(c.deco){
  case DC_RUG: { int m=(!same(x,y-1)?1:0)|(!same(x+1,y)?2:0)|(!same(x,y+1)?4:0)|(!same(x-1,y)?8:0); BL(RUG[(uint32_t)(c.room+7)%3u][m],px,py,sh); break; }
  case DC_HAZARD: BL(HAZ,px,py,sh); if(!same(x,y-1)) R(px,py,0,0,32,1,Mul(INK,sh)); if(!same(x,y+1)) R(px,py,0,31,32,1,Mul(INK,sh)); break;
  case DC_CABLE: { bool hz=same(x-1,y)||same(x+1,y), vt=same(x,y-1)||same(x,y+1); BL(CABLE[hz?0:vt?1:(h%3==0?2:h%2)],px,py,sh); break; }
  case DC_DRAIN: BL(DRAIN,px,py,sh); break;
  case DC_PAPERS: BLF(PAPERS[h%2],px,py,sh,h>>3); break;
  case DC_BONES: BLF(BONES[h%2],px,py,sh,h>>3); break;
  case DC_OIL: BLF(OIL[h%2],px,py,sh,h>>3); break;
  case DC_ARROW: BL(ARROW[h%5],px,py,sh); break;
  case DC_GRILLE: BL(GRILLE,px,py,sh); break;
  case DC_LIGHTSTRIP: { bool vt=(same(x,y-1)||same(x,y+1))&&!(same(x-1,y)||same(x+1,y)); BL(LSTRIP[vt?1:0],px,py,sh);
    Color lc=Em(EPS[env].lamp,sh,0.8f);
    for(int s=0;s<4;s++){ float a=0.55f+0.45f*sinf(t*3.f-(vt?y*4+s:x*4+s)*0.8f); if(vt) R(px,py,15,s*8,2,7,Fa(lc,a)); else R(px,py,s*8,15,7,2,Fa(lc,a)); } break; }
  case DC_CRACKS: BLF(CRACKS[h%2],px,py,sh,h>>3); break;
  case DC_SEAT: { int o=4; if(InB(x,y-1)&&At(x,y-1).p) o=0; else if(InB(x,y+1)&&At(x,y+1).p) o=1; else if(InB(x-1,y)&&At(x-1,y).p) o=2; else if(InB(x+1,y)&&At(x+1,y).p) o=3; BL(SEAT[o],px,py,sh); break; }
  default:
    if(c.t==T_FLOOR&&!c.p&&h%6==0){ int k=(h>>8)%3; bool sym=(env==ENV_FOUNDRY||env==ENV_SCRAP||env==ENV_REACTOR||env==ENV_CRYO)&&k==0; if(sym) BL(ENVD[env][k],px,py,sh); else BLF(ENVD[env][k],px,py,sh,h>>5);
      if(Lit(sh)){
        float a=0.5f+0.5f*sinf(t*2.2f+h%17);
        if(env==ENV_FOUNDRY&&k==0){ float f=0.7f+0.3f*sinf(t*13+h%7); DrawCircleV({px+8,py+8},2.f*f,Fa(Em(C(255,200,90),sh,0.9f),0.9f)); DrawCircleV({px+8,py+8},5.5f,Fa(Em(C(255,120,30),sh),0.15f*f));
          for(int e=0;e<3;e++){ float ph=fmodf(t*1.2f+e*0.33f+(h%10)*0.1f,1.f); R(px,py,15+sinf(ph*9+e)*3,14-ph*24,1,1,Fa(Em(C(255,170,60),sh,0.9f),1-ph)); } }
        if(env==ENV_FOUNDRY&&k==2) for(int e=0;e<3;e++){ float b2=0.5f+0.5f*sinf(t*5+e*2.1f+h%9); R(px,py,6+HN(e,1,(int)(h%97))%20,6+HN(e,2,(int)(h%97))%20,1,1,Fa(Em(C(255,150,50),sh,0.9f),b2)); }
        if(env==ENV_REACTOR&&k==0){ DrawRing({px+8,py+8},4.3f,5.1f,t*60,t*60+250,20,Fa(Em(C(180,130,255),sh,0.9f),0.5f+0.5f*a)); DrawCircleV({px+8,py+8},6,Fa(Em(C(150,100,255),sh),0.08f*a)); }
        if(env==ENV_REACTOR&&k==2) for(int e=0;e<4;e++){ float ph=fmodf(t*0.7f+e*0.25f+(h%10)*0.1f,1.f); R(px,py,15+sinf(ph*6+e)*4,16-ph*26,1,1,Fa(Em(e%2?C(170,120,255):C(120,170,255),sh,0.9f),1-ph)); }
        if(env==ENV_SCRAP&&k==0){ DrawRing({px+8,py+8},4.4f,5.2f,0,360,24,Fa(Em(C(255,226,70),sh,0.9f),0.25f+0.5f*a)); }
        if(env==ENV_BIO&&k!=1) DrawCircleV({px+8,py+8},6,Fa(Em(k==0?C(180,110,255):C(110,255,170),sh),0.1f+0.08f*a));
        if(env==ENV_HULL&&k==1){ uint32_t q=Hash(h,(uint32_t)(t*2)); if(q%3==0) R(px,py,8+q%16,10+(q>>4)%12,3,1,Fa(Em(NEON(q>>8),sh,0.9f),0.6f)); }
        if(env==ENV_CRYO&&k==1) for(int e=0;e<3;e++){ float ph=fmodf(t*0.35f+e*0.33f+(h%10)*0.1f,1.f); DrawCircleV({px+8+sinf(ph*5+e)*1.5f,py+7-ph*9},0.6f+ph*1.6f,Fa(Mul(C(230,230,240,255),sh),0.35f*(1-ph))); }
      } }
    break;
  }
}

void PXA_Prop(int x,int y,float px,float py,Color sh){
  const Cell& c=At(x,y); float t=(float)GetTime(); uint32_t h=Hash((uint32_t)x*13u+1u,(uint32_t)y*7u+5u);
  switch(c.p){
  case PR_CRATE: BLP(CRATE[h%3][c.ps?1:0],px,py,sh); break;
  case PR_BARREL: BLP(BARREL[h%3],px,py,sh); break;
  case PR_GAS: BLP(GASC[h%2],px,py,sh); break;
  case PR_TERMINAL: { int s=std::min<int>(c.ps,3); BLP(TERM[s],px,py,sh);
    if(s==0){ ScreenLines(px,py,10,18,10,3,C(255,150,60),sh,h,t,true); bool on=fmodf(t,1.f)<0.6f; RP(px,py,15,24,3,2,on?Em(C(255,60,40),sh):Mul(C(90,20,16,255),sh)); }
    else if(s==1) ScreenLines(px,py,10,18,12,5,C(110,255,150),sh,h,t,true);
    else if(s==3&&Lit(sh)&&fmodf(t*3+h%5,2.3f)<0.15f){ RP(px,py,12+h%8,20,1,1,Em(C(200,230,255),sh)); RP(px,py,13+h%8,21,1,1,Em(C(255,220,120),sh)); }
    break; }
  case PR_GENERATOR: { bool on=c.ps!=9; BLP(GEN[on?0:1],px,py,sh);
    if(on){ float a=0.5f+0.5f*sinf(t*6); for(int cx:{1,25}) for(int yy=15;yy<38;yy+=4) RP(px,py,cx,yy,6,1,Fa(Em(C(255,170,60),sh,0.8f),0.4f+0.6f*a));
      float an=t*9; for(int k=0;k<2;k++){ float a2=an+k*1.571f; DrawLineEx({px+8+cosf(a2)*2.5f,py-8+12+sinf(a2)*2},{px+8-cosf(a2)*2.5f,py-8+12-sinf(a2)*2},0.5f,Mul(C(120,124,134,255),sh)); } }
    break; }
  case PR_LOCKER: { int s=c.ps==1?0:c.ps==2?2:1; BLP(LOCKER[h%2][s==2?2:0],px,py,sh); if(s!=2) RP(px,py,20,24,2,1,Em(s==0?C(255,60,40):C(90,240,110),sh)); break; }
  case PR_MEDST: { bool live=c.ps==0; BLP(MEDST[live?0:1],px,py,sh); if(live&&Lit(sh)){ float a=0.3f+0.3f*sinf(t*3); RP(px,py,11,15,10,10,Fa(Em(C(120,255,180),sh),a*0.5f)); } break; }
  case PR_PIPE: { bool vert=(InB(x,y-1)&&At(x,y-1).p==PR_PIPE)||(InB(x,y+1)&&At(x,y+1).p==PR_PIPE); bool br=c.ps!=0; BLP(PIPE[vert?1:0][br?1:0],px,py,sh);
    if(br&&c.ps!=255&&Lit(sh)) for(int k=0;k<3;k++){ float ph=fmodf(t*1.5f+k*0.33f,1.f); DrawCircleV({px+8+(vert?ph*5:0)+k*0.5f,py-8+(vert?13:15)-ph*6},0.8f+ph*2.5f,Fa(Mul(P::toxic,sh),0.5f*(1-ph))); }
    break; }
  case PR_TABLE: BLP(TABLE[c.ps==1?2:h%2],px,py,sh); break;
  case PR_CORE: { BLP(CORE,px,py,sh); Color g=Em(C(150,240,255),sh,0.9f);
    for(int k=0;k<3;k++){ float ph=fmodf(t*0.7f+k/3.f,1.f); RP(px,py,10,30-ph*19,12,1,Fa(g,0.8f*(1-fabsf(ph-0.5f)*2))); }
    RP(px,py,15,11,2,20,Fa(g,0.4f+0.3f*sinf(t*4))); break; }
  case PR_CORPSE: BLP(CORPSE[h%2],px,py,sh); break;
  case PR_LOOT: { BLP(LOOTP[h%2],px,py,sh); if(Lit(sh)){ float ph=fmodf(t*0.9f+(h%10)*0.1f,2.f); if(ph<0.3f){ float s=ph<0.15f?ph/0.15f:(0.3f-ph)/0.15f; float gx=px+(20+h%6)*0.5f, gy=py-8+(30+(h>>3)%6)*0.5f; Color g=Em(C(255,240,180),sh);
        DrawRectangleRec({gx-s*1.5f,gy,s*3.f+0.5f,0.5f},g); DrawRectangleRec({gx,gy-s*1.5f,0.5f,s*3.f+0.5f},g); } } break; }
  case PR_MINE: { BLP(MINE,px,py,sh); bool on=fmodf(t*1.6f,1.f)<0.25f; RP(px,py,15,34,2,2,on?Em(C(255,40,30),sh,0.95f):Mul(C(80,14,10,255),sh)); if(on&&Lit(sh)) DrawCircleV({px+8,py-8+17.5f},2.5f,Fa(Em(C(255,40,30),sh),0.25f)); break; }
  case PR_COVER: BLP(COVER,px,py,sh); break;
  case PR_BUNK: { int o=0; if(Wallish(x,y-1)) o=0; else if(Wallish(x,y+1)) o=1; else if(Wallish(x-1,y)) o=2; else if(Wallish(x+1,y)) o=3;
    int k=c.ps==1?2:(int)(h%2); BLP(BUNK[k][o],px,py,sh);
    if(k==2&&Lit(sh)&&fmodf(t*1.2f+h%5,1.f)<0.2f){ float mx=o==0?13:o==1?13:o==2?0:28, my=o==0?13:o==1?46:o==2?28:28; RP(px,py,mx,my,2,1,Em(C(120,255,160),sh)); }
    break; }
  case PR_CONSOLE: { int o=0; if(Wallish(x,y-1)) o=0; else if(Wallish(x+1,y)) o=2; else if(Wallish(x-1,y)) o=3; else if(Wallish(x,y+1)) o=1;
    bool br=c.ps==3; BLP(CONSOLE[br?1:0][o],px,py,sh);
    if(!br){ Color sc=ScreenCol(c.rt);
      if(o==0){ for(int m=0;m<3;m++) ScreenLines(px,py,3+m*10,11,6,5,m==1?C(255,190,90):sc,sh,h+(uint32_t)m*77u,t,true); bool on=fmodf(t*2+h%3,1.f)<0.5f; RP(px,py,26,31,2,1,on?Em(C(255,70,50),sh):Mul(C(70,20,16,255),sh)); }
      else if(o>=2){ bool L=o==2; for(int m=0;m<3;m++){ float a=0.6f+0.4f*sinf(t*3+m*2+h%5); RP(px,py,L?21:10,13+m*10,1,8,Fa(Em(sc,sh),a)); } } }
    else if(Lit(sh)&&fmodf(t*2.7f+h%7,2.f)<0.18f){ for(int k=0;k<3;k++) RP(px,py,6+(h>>k)%20,12+k*3+(h>>4)%4,1,1,Em(k%2?C(255,230,140):C(180,220,255),sh)); }
    break; }
  case PR_SHELF: BLP(SHELF[h%3],px,py,sh); break;
  case PR_TANK: { int k=MS.env==ENV_BIO?1:(int)(h%2); BLP(TANK[k],px,py,sh); Color lq=k==0?C(140,255,230):C(220,255,120);
    if(Lit(sh)){ RP(px,py,7,7,18,29,Fa(Em(lq,sh),0.10f+0.05f*sinf(t*2+h%7)));
      for(int b=0;b<4;b++){ float ph=fmodf(t*0.45f+b*0.27f+(h%10)*0.1f,1.f); float bx=9+((h>>(b*3))%13)+sinf(t*3+b)*1.f; RP(px,py,bx,35-ph*27,1+(b%2),1+(b%2),Fa(Em(C(220,255,250),sh),0.8f*(1-ph*0.6f))); } }
    break; }
  case PR_PLANTER: { BLP(PLANTER[(MS.env==ENV_BIO||h%3==0)?1:0],px,py,sh); if(Lit(sh)) RP(px,py,3,5,26,1,Em(C(220,120,255),sh,0.8f)); break; }
  case PR_MACHINE: { bool dmg=c.ps==3; if(dmg) BLP(MACHINED,px,py,sh); else BLP(MACHINE[(int)(t*6+h%4)%4],px,py,sh);
    if(!dmg){ for(int i=0;i<3;i++){ bool on=fmodf(t*(1.5f+i*0.7f)+i,1.f)<0.5f; RP(px,py,13+i*3,18,1,1,on?Em(i==1?C(255,80,60):C(110,255,130),sh,0.9f):Mul(C(40,40,44,255),sh)); } }
    else if(Lit(sh)){ for(int k=0;k<2;k++){ float ph=fmodf(t*0.5f+k*0.5f,1.f); DrawCircleV({px+6+k*4+sinf(ph*5)*1.5f,py-8+8-ph*8},1+ph*3,Fa(Mul(C(60,60,64,255),sh),0.5f*(1-ph))); }
      if(fmodf(t*3.1f+h%5,2.f)<0.2f) RP(px,py,22+(h%3),31,1,1,Em(C(255,230,140),sh)); }
    break; }
  case PR_BENCH: BLP(BENCH[h%2],px,py,sh); break;
  default: break;
  }
}

void PXA_WallTop(int,int,float,float,Color){}

// Overgrowth time pocket overlay for the pixel view: a translucent dome over one tile (world 16x16 at px,py).
// tz 1 = slow (cold blue, slow ripples), 2 = fast (warm gold, quick flicker). Draw after the tile's floor/deco.
void PXA_TimePocket(int tz,float px,float py,float t){
  if(tz<=0) return; bool slow= tz==1; float ph=fmodf(px*0.37f+py*0.71f,6.283f);
  Color base= slow? C(120,180,255) : C(255,198,80), hi=MX(base,C(255,255,255),0.5f);
  float fl= slow? 0.5f+0.5f*sinf(t*0.7f+ph) : 0.5f+0.5f*sinf(t*19.f+ph)*sinf(t*7.3f+ph*2);
  Vector2 c{px+8,py+8};
  DrawCircleV(c,7.5f,Fa(base,0.10f+0.08f*fl));
  DrawCircleV({px+6.5f,py+5.5f},3.5f,Fa(hi,0.08f+0.05f*fl));
  for(int i=0;i<3;i++){ float u=fmodf(t*(slow?0.22f:1.8f)+i/3.f+ph,1.f); float r=0.8f+u*6.4f; DrawRing(c,r,r+0.5f,0,360,28,Fa(hi,0.55f*(1-u))); }
  DrawRing(c,7.f,7.5f,0,360,32,Fa(base,0.35f+0.25f*fl));
  for(int i=0;i<5;i++){ float a= slow? i*1.257f+t*0.25f+ph : i*1.257f+t*(5.f+i)+ph; float r=2.f+(i%3)*1.6f; float yy= slow? sinf(t*0.5f+i)*0.6f : 0.f;
    DrawRectangleRec({c.x+cosf(a)*r-0.25f,c.y+sinf(a)*r*0.8f+yy-0.25f,0.5f,0.5f},Fa(hi,slow?0.8f:0.6f+0.4f*fl)); }
}
