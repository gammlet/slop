// VOIDHAUL - lore scenery: the backdrops that place every screen in the v2 setting.
// Capitolis at night (the Spires, the Crown, Lucina, Imperial ruins, Undertier neon and rain),
// the system for the star map, per-environment skies behind mission maps, the Bloom overlay,
// the laurel logo, star-map glyphs and the bronze panel ornaments. All procedural, no assets.
#include "core.h"

namespace {
float HF(int i,int s=77){ return (Hash((uint32_t)i,(uint32_t)s)&0xffff)/65535.f; }
Color Mx(Color a,Color b,float t){ t=std::max(0.f,std::min(1.f,t));
  return {(unsigned char)(a.r+(b.r-a.r)*t),(unsigned char)(a.g+(b.g-a.g)*t),(unsigned char)(a.b+(b.b-a.b)*t),(unsigned char)(a.a+(b.a-a.a)*t)}; }
Color Kc(Color c,float k){ auto f=[&](unsigned char v){ return (unsigned char)std::max(0.f,std::min(255.f,v*k)); }; return {f(c.r),f(c.g),f(c.b),c.a}; }
void Tri(Vector2 a,Vector2 b,Vector2 c,Color k){ DrawTriangle(a,b,c,k); DrawTriangle(a,c,b,k); }
void Leaf(Vector2 p,float ang,float len,Color c){ Vector2 d{cosf(ang),sinf(ang)}, n{-d.y,d.x};
  Vector2 tip{p.x+d.x*len,p.y+d.y*len}, m{p.x+d.x*len*0.45f,p.y+d.y*len*0.45f}; float w=len*0.32f;
  Tri(p,{m.x+n.x*w,m.y+n.y*w},tip,c); Tri(p,{m.x-n.x*w,m.y-n.y*w},tip,Kc(c,0.72f)); }

const Color NEON_P{255,70,170,255}, NEON_C{70,230,255,255}, LANTERN{255,70,40,255}, JADE{110,230,170,255}, BRONZE{176,128,66,255};

// a lit sphere with dithered terminator; pattern(x,y) returns the surface colour at a pixel
template<class F> void Sphere(float cx,float cy,float r,Vector2 L,F pattern){
  for(int y=(int)(cy-r);y<=(int)(cy+r);y++){ float dy=y+0.5f-cy; float hw=sqrtf(std::max(0.f,r*r-dy*dy));
    for(int x=(int)(cx-hw);x<(int)(cx+hw);x++){ if(x<-1||x>VW||y<-1||y>VH) continue; float dx=x+0.5f-cx;
      float l=(dx*L.x+dy*L.y)/r; float k= l>0.3f?1.f: l>-0.1f?0.74f: l>-0.45f?0.46f:0.22f;
      if(fabsf(l-0.3f)<0.05f&&((x+y)&1)) k=0.74f; if(fabsf(l+0.1f)<0.05f&&((x+y)&1)) k=0.46f;
      DrawPixel(x,y,Kc(pattern(x,y,dx/r,dy/r),k)); } } }

void Lucina(float cx,float cy,float r,float t){
  DrawCircleGradient((int)cx,(int)cy,r*2.1f,ColorAlpha({90,220,150,255},0.16f),BLANK);
  DrawCircleGradient((int)cx,(int)cy,r*1.5f,ColorAlpha({170,90,230,255},0.10f+0.04f*sinf(t*0.8f)),BLANK);
  Sphere(cx,cy,r,{-0.6f,-0.55f},[&](int x,int y,float,float)->Color{
    uint32_t h=Hash((uint32_t)(x/3+1000),(uint32_t)(y/3)); uint32_t h2=Hash((uint32_t)(x/7+77),(uint32_t)(y/6));
    Color c= h2%3==0? Color{44,96,60,255} : Color{62,132,78,255};
    if(h%11==0) c={96,170,104,255}; if(h%37==0) c={150,110,200,255};
    return c; });
  // the scar where the magic bomb fell, still glowing
  float p=0.6f+0.4f*sinf(t*1.7f);
  DrawCircleGradient((int)(cx+r*0.18f),(int)(cy+r*0.12f),r*0.4f,ColorAlpha({190,255,210,255},0.35f*p),BLANK);
  for(int i=0;i<6;i++){ float a=HF(i,9)*6.28f, d=HF(i,10)*r*0.3f; DrawPixel((int)(cx+r*0.18f+cosf(a)*d),(int)(cy+r*0.12f+sinf(a)*d),ColorAlpha({220,255,230,255},p)); }
}

// one arcology tower: tiered body, fence at the base, windows richer the higher you live
void Spire(float cx,float baseY,float topY,float w,Color body,int seed,float t,bool crown,float lights){
  float H=baseY-topY;
  for(int y=(int)topY;y<(int)baseY;y++){ float f=(y-topY)/H; float hw=w*(0.16f+0.34f*powf(f,0.8f));
    int tier=(int)((y-topY)/12); bool ring=((int)(y-topY))%12==0;
    if(ring){ hw+=2+f*3; DrawRectangle((int)(cx-hw),y,(int)(hw*2),1,Kc(body,1.6f)); continue; }
    DrawRectangle((int)(cx-hw),y,(int)(hw*2),1,body);
    DrawPixel((int)(cx+hw-1),y,Kc(body,1.35f));
    if(((int)(y-topY))%3==1&&lights>0){ for(int x=(int)(cx-hw)+2;x<(int)(cx+hw)-2;x+=3){ uint32_t hh=Hash((uint32_t)(x*13+seed),(uint32_t)(tier*7+y));
        if(hh%5>=2) continue; Color wc= f<0.35f? Color{200,240,230,255} : f<0.7f? Color{230,190,120,255} : ((hh>>8)%3==0? NEON_P : Color{255,150,80,255});
        float fl= (hh>>12)%9==0? (0.5f+0.5f*sinf(t*3+hh%31)) : 1.f; DrawPixel(x,y,ColorAlpha(wc,lights*fl*(0.45f+0.4f*((hh>>4)%3)/2.f))); } } }
  // the fence: every Spire is a reservation
  for(float x=cx-w*0.75f;x<cx+w*0.75f;x+=3) DrawLine((int)x,(int)baseY-6,(int)x,(int)baseY,Kc(body,1.25f));
  DrawLine((int)(cx-w*0.75f),(int)baseY-6,(int)(cx+w*0.75f),(int)baseY-6,Kc(body,1.5f));
  if(crown){ // the Crown: where the Keonagma live
    float p=0.7f+0.3f*sinf(t*1.3f), cw=w*0.42f;
    DrawCircleGradient((int)cx,(int)topY-4,w*1.3f,ColorAlpha({200,255,230,255},0.22f*p),BLANK);
    for(int i=0;i<5;i++){ float x=cx-cw+i*cw/2, hh= i==2?18.f: (i==1||i==3)?12.f:7.f;
      Tri({x-3,topY+1},{x+3,topY+1},{x,topY-hh},Mx({170,230,210,255},WHITE,0.4f*p)); }
    DrawRectangle((int)(cx-cw-3),(int)topY,(int)(cw*2+6),3,{230,240,235,255});
    // Ninefold script halo, slowly turning
    for(int i=0;i<27;i++){ float a=t*0.25f+i*6.2832f/27; float ex=cx+cosf(a)*w*0.95f, ey=topY-6+sinf(a)*5.f;
      if(sinf(a)<-0.2f) continue; DrawRectangle((int)ex,(int)ey,(i%3==0)?2:1,1,ColorAlpha(JADE,0.55f+0.3f*p)); } }
}

void Ruins(float baseY,float t){
  // the old Imperium underfoot: a broken colonnade and an arch, marble gone grey
  Color mar{58,54,64,255}, rim{110,104,112,255};
  for(int i=0;i<7;i++){ float x=18+i*24; float h= 52-((i*37)%5)*9.f; if(i==3) h=18;
    DrawRectangle((int)x,(int)(baseY-h),7,(int)h,mar); DrawRectangle((int)x+5,(int)(baseY-h),1,(int)h,rim);
    for(int f=1;f<7;f+=2) DrawRectangle((int)x+f,(int)(baseY-h)+3,1,(int)h-3,Kc(mar,0.8f));
    if(h>40){ DrawRectangle((int)x-2,(int)(baseY-h)-3,11,3,rim); } }
  DrawRectangle(14,(int)baseY-58,80,4,mar); DrawRectangle(14,(int)baseY-58,80,1,rim); // surviving architrave
  // arch
  DrawRing({214,baseY-34},14,22,180,360,24,mar); DrawRing({214,baseY-34},21,22,200,330,16,rim);
  DrawRectangle(192,(int)baseY-34,8,34,mar); DrawRectangle(228,(int)baseY-34,8,34,mar);
  DrawRectangle(188,(int)baseY-62,52,6,mar); DrawRectangle(188,(int)baseY-62,52,1,rim);
  TxC("SPQA",214,baseY-61,{96,90,98,255},5);
}

void Undertier(float topY,float t){
  // rooftops of the bottom tiers: dense, wet, lit by neon and paper lanterns
  float x=0; int i=0;
  while(x<VW){ float w=26+HF(i,3)*40, h=34+HF(i,4)*60; float y=VH-h-(topY>0?0:0);
    Color bc={(unsigned char)(14+HF(i,5)*8),(unsigned char)(11+HF(i,6)*6),(unsigned char)(20+HF(i,7)*10),255};
    DrawRectangle((int)x,(int)y,(int)w,(int)h,bc); DrawRectangle((int)x,(int)y,(int)w,1,Kc(bc,1.8f));
    if(HF(i,8)>0.5f){ DrawRectangle((int)(x+w*0.2f),(int)y-6,(int)(w*0.6f),6,Kc(bc,0.9f)); // pagoda-ish eave
      Tri({x+w*0.1f,y-6},{x+w*0.9f,y-6},{x+w*0.5f,y-11},Kc(bc,1.1f)); }
    for(int yy=(int)y+5;yy<VH-4;yy+=6) for(int xx=(int)x+3;xx<(int)(x+w)-3;xx+=5){ uint32_t hh=Hash((uint32_t)xx,(uint32_t)yy); if(hh%4) continue;
      DrawRectangle(xx,yy,2,2,ColorAlpha(hh%7==0?NEON_C:Color{240,170,90,255},0.55f)); }
    // neon sign
    if(HF(i,9)>0.35f){ bool pink=HF(i,10)>0.5f; Color nc= pink?NEON_P:NEON_C; float on= HF(i,11)>0.8f? (fmodf(t*3+i,4.f)<3.6f?1.f:0.2f) : 1.f;
      float sx=x+w*0.5f-3, sy=y+8; DrawRectangle((int)sx-1,(int)sy-1,8,24,ColorAlpha(nc,0.12f*on));
      DrawRectangleLines((int)sx,(int)sy,6,22,ColorAlpha(nc,0.85f*on));
      for(int k=0;k<3;k++){ int gy=(int)sy+3+k*6; DrawLine((int)sx+2,gy,(int)sx+4,gy,ColorAlpha(nc,on)); DrawPixel((int)sx+3,gy+2,ColorAlpha(nc,on)); }
      DrawCircleGradient((int)sx+3,(int)sy+11,16,ColorAlpha(nc,0.10f*on),BLANK); }
    x+=w+1; i++; }
  // lantern strings between the rooftops
  for(int s=0;s<5;s++){ float x0=40+s*130+HF(s,12)*30, x1=x0+90+HF(s,13)*40, y0=VH-82+HF(s,14)*24, y1=VH-78+HF(s,15)*24;
    for(int k=0;k<=24;k++){ float u=k/24.f; float px=x0+(x1-x0)*u, py=y0+(y1-y0)*u+sinf(u*3.1416f)*12; DrawPixel((int)px,(int)py,{40,30,36,255});
      if(k%4==2){ float fl=0.8f+0.2f*sinf(t*4+k+s*3); DrawCircleGradient((int)px,(int)py+3,6,ColorAlpha(LANTERN,0.25f*fl),BLANK);
        DrawRectangle((int)px-1,(int)py+1,3,4,Mx({200,40,30,255},{255,140,90,255},fl-0.8f)); DrawPixel((int)px,(int)py+1,{60,20,20,255}); } } }
}

void Rain(float t,float a,float W=VW,float H=VH,float px=1){
  for(int i=0;i<150;i++){ float sp=260+HF(i,20)*120; float x=fmodf(HF(i,21)*(W+60)+t*sp*0.25f,W+60)-30; float y=fmodf(HF(i,22)*(H+40)+t*sp,H+40)-20;
    DrawLineEx({x,y},{x-3*px,y+10*px},px,ColorAlpha({150,175,230,255},a*(0.5f+0.5f*HF(i,23)))); }
}
} // namespace

void SceneSpires(float t,float dim){
  DrawRectangleGradientV(0,0,VW,210,{5,5,14,255},{38,14,42,255});
  DrawRectangleGradientV(0,210,VW,150,{38,14,42,255},{12,7,16,255});
  for(int i=0;i<110;i++){ float x=HF(i,1)*VW, y=HF(i,2)*170; unsigned char b=(unsigned char)(50+HF(i,3)*110*(0.7f+0.3f*sinf(t*1.4f+i))); DrawPixel((int)x,(int)y,{b,b,(unsigned char)std::min(255,b+30),255}); }
  Lucina(548,64,28,t);
  // far towers in the smog, then Spire One with the Crown
  Spire(258,300,78,42,{26,20,38,255},3,t,false,0.55f);
  Spire(604,300,96,50,{24,19,36,255},5,t,false,0.5f);
  Spire(132,300,118,36,{24,19,34,255},7,t,false,0.45f);
  Spire(338,300,136,28,{22,18,32,255},9,t,false,0.4f);
  DrawRectangleGradientV(0,170,VW,130,BLANK,ColorAlpha({90,30,80,255},0.28f));
  Spire(452,306,30,72,{32,26,46,255},11,t,true,0.9f);
  Ruins(306,t);
  DrawRectangleGradientV(0,240,VW,70,BLANK,ColorAlpha({150,40,110,255},0.16f));
  Undertier(0,t);
  Rain(t,0.22f);
  if(dim>0) DrawRectangle(0,0,VW,VH,ColorAlpha(BLACK,dim));
}

void SceneSystem(float t,int sector){
  ClearBackground({4,5,10,255});
  // Bloom aurora: raw magic drifting between the worlds
  for(int i=0;i<5;i++){ float x=fmodf(80+i*150+t*(2+i),VW+240.f)-120, y=70+((i*97)%220);
    DrawCircleGradient((int)x,(int)y,110+i*14,ColorAlpha(i%2?Color{110,50,160,255}:Color{30,120,100,255},0.10f),BLANK); }
  for(int i=0;i<190;i++){ float x=HF(i,31)*VW, y=HF(i,32)*VH; unsigned char b=(unsigned char)(40+HF(i,33)*140*(0.7f+0.3f*sinf(t*1.3f+i))); DrawPixel((int)x,(int)y,{b,b,(unsigned char)std::min(255,b+25),255}); }
  // the sun's glare from beyond the left edge; Cinder close to it, the Ark Aquila in orbit
  DrawCircleGradient(-60,-40,230,ColorAlpha({255,200,140,255},0.20f),BLANK);
  auto label=[&](const char* s,float x,float y,Color c){ Tx(s,x,y,ColorAlpha(c,0.75f),10); };
  float cx=62, cy=64;
  DrawCircleGradient((int)cx,(int)cy,30,ColorAlpha({255,110,40,255},0.25f),BLANK);
  Sphere(cx,cy,12,{-0.7f,-0.6f},[&](int x,int y,float,float)->Color{ uint32_t h=Hash((uint32_t)(x/2+300),(uint32_t)(y/2)); return h%5==0?Color{255,170,70,255}:h%3==0?Color{120,40,24,255}:Color{170,70,36,255}; });
  DrawEllipseLines((int)cx,(int)cy,26,8,ColorAlpha({200,160,120,255},0.25f));
  { float a=t*0.35f; float ax=cx+cosf(a)*26, ay=cy+sinf(a)*8; bool front=sinf(a)>0;
    Color hull= front? Color{170,160,150,255}:Color{110,104,100,255};
    DrawRectangle((int)ax-6,(int)ay-1,12,3,hull); DrawRectangle((int)ax-3,(int)ay-2,5,1,hull); DrawPixel((int)ax+6,(int)ay,hull);
    DrawPixel((int)ax-1,(int)ay,{150,60,190,255}); DrawPixel((int)ax+1,(int)ay,{240,200,80,255});
    if(fmodf(t,1.2f)<0.2f) DrawPixel((int)ax-6,(int)ay-2,{255,90,80,255}); }
  label("CINDER",cx+32,cy-8,{230,140,90,255}); label("ARK AQUILA",cx+32,cy+3,{200,170,230,255});
  // Hadal: far, small and cold
  DrawCircleGradient(616,40,14,ColorAlpha({160,210,255,255},0.18f),BLANK);
  Sphere(616,40,5,{-0.7f,-0.3f},[&](int,int,float,float)->Color{ return {170,200,220,255}; });
  label("HADAL",584,50,{170,210,240,255});
  auto capitolis=[&](float px,float py,float r,bool spireOne){
    DrawCircleGradient((int)px,(int)py,r*1.12f,ColorAlpha({90,120,200,255},0.16f),BLANK);
    Sphere(px,py,r,{0.45f,-0.9f},[&](int x,int y,float nx,float ny)->Color{ uint32_t h=Hash((uint32_t)(x/4+500),(uint32_t)(y/3));
      Color c= h%4==0? Color{70,74,88,255} : Color{50,56,72,255};
      if(nx<-0.25f&&ny<-0.75f+nx*0.2f) c={150,146,124,255};      // the Pale: ash-white waste
      return c; });
    // the night side glitters: the Spires seen from orbit
    for(int i=0;i<160;i++){ float a=3.1416f+HF(i,41)*3.1416f, d=r*(0.55f+0.45f*HF(i,42)); float x=px+cosf(a)*d, y=py+sinf(a)*d;
      if(y>VH||x<0||x>VW) continue; Color lc= HF(i,43)>0.85f?NEON_P: HF(i,43)>0.7f?NEON_C:Color{255,200,120,255}; DrawPixel((int)x,(int)y,ColorAlpha(lc,0.35f+0.3f*sinf(t*2+i))); }
    // Spire needles break the limb
    for(int i=0;i<9;i++){ float a=-1.5708f+(i-4)*0.07f; float lx=px+cosf(a)*r, ly=py+sinf(a)*r; float hh=6+HF(i,44)*10; if(i==4&&spireOne) hh=r*0.55f;
      DrawLineEx({lx,ly+2},{lx,ly-hh},i==4&&spireOne?3.f:1.f,{70,70,92,255});
      if(i==4){ DrawCircleGradient((int)lx,(int)(ly-hh),spireOne?22.f:8.f,ColorAlpha({210,255,235,255},spireOne?0.5f:0.35f),BLANK); DrawPixel((int)lx,(int)(ly-hh),WHITE); } }
    // Pale experiment sites: warning lights out in the ash
    for(int i=0;i<4;i++){ float a=3.1416f+0.5f+i*0.18f, d=r*0.88f; float x=px+cosf(a)*d, y=py+sinf(a)*d; if(y>VH) continue;
      if(fmodf(t+i*0.4f,1.6f)<0.9f) DrawRectangle((int)x,(int)y,2,2,{240,230,90,255}); } };
  if(sector<=1){ capitolis(250,600,300,false); label("CAPITOLIS",360,320,{170,190,230,255}); label("THE PALE",60,318,{220,214,170,255});
    Lucina(606,294,16,t); label("LUCINA",580,314,{140,230,170,255}); }
  else if(sector==2){
    Lucina(330,690,380,t);
    for(int i=0;i<60;i++){ float x=HF(i,51)*VW, y=fmodf(330-HF(i,52)*60-t*(4+HF(i,53)*6),80.f)+250; DrawPixel((int)x,(int)y,ColorAlpha(i%3?JADE:Color{200,140,255,255},0.5f)); }
    label("LUCINA - THE OVERGROWTH",250,326,{150,240,180,255});
    capitolis(560,334,26,false); label("CAPITOLIS",536,302,{170,190,230,255}); }
  else { capitolis(330,640,350,true); label("THE CROWN OF SPIRE ONE",256,326,{220,250,235,255});
    Lucina(560,58,16,t); label("LUCINA",576,74,{140,230,170,255}); }
}

void LaurelLogo(float cx,float y,float t){
  const char* s="VOIDHAUL"; int sz=40; float w=(float)TW(s,sz), x=cx-w/2;
  // laurel branches curving up either side
  float rx=w*0.5f+20, ry=34, ay=y+14;
  for(int side=-1;side<=1;side+=2) for(int i=0;i<12;i++){ float ph=0.38f+i*0.125f;
    Vector2 p{cx+side*rx*sinf(ph),ay+ry*cosf(ph)}; float tx=side*rx*cosf(ph), ty=-ry*sinf(ph); float ta=atan2f(ty,tx);
    Color lc= Mx({110,140,64,255},{214,176,96,255},0.55f+0.35f*sinf(i*0.9f));
    Leaf(p,ta+0.65f,7,lc); Leaf(p,ta-0.65f,7,Kc(lc,0.85f));
    if(i<11){ float ph2=ph+0.125f; DrawLineV(p,{cx+side*rx*sinf(ph2),ay+ry*cosf(ph2)},{100,76,40,255}); } }
  DrawCircle((int)cx,(int)(ay+ry*cosf(0.38f))+2,2,{150,30,30,255});
  // engraved bronze lettering
  Tx(s,x+2,y+3,{20,12,8,255},sz); Tx(s,x+1,y+1,{96,64,34,255},sz); Tx(s,x,y,BRONZE,sz);
  float sh=fmodf(t*0.35f,3.f)*w*1.2f-w*0.1f; // a slow glint across the metal
  if(sh>8&&sh<w) for(int i=0;i<3;i++) DrawLine((int)(x+sh+i),(int)y+2,(int)(x+sh+i-8),(int)y+sz-4,ColorAlpha({255,230,170,255},0.18f));
  DrawRectangle((int)x,(int)(y+sz+3),(int)w,1,ColorAlpha(BRONZE,0.8f));
  DrawRectangle((int)(cx-3),(int)(y+sz+1),6,5,{20,14,10,255}); DrawRectangle((int)(cx-2),(int)(y+sz+2),4,3,NEON_P);
}

void NodeGlyph(int type,float x,float y,Color c,float t){
  switch(type){
    case N_START: { // the Grey Mare
      DrawRectangle((int)x-5,(int)y-1,8,3,c); Tri({x+3,y-2},{x+3,y+2},{x+6,y},c); DrawRectangle((int)x-3,(int)y-3,4,2,Kc(c,0.8f)); DrawPixel((int)x-6,(int)y,NEON_C); break; }
    case N_DERELICT: { // a broken Imperial column
      DrawRectangle((int)x-4,(int)y-4,3,9,c); DrawRectangle((int)x+1,(int)y,3,5,c); DrawRectangle((int)x-5,(int)y-5,6,1,c); DrawRectangle((int)x-5,(int)y+5,11,1,Kc(c,0.8f)); DrawPixel((int)x+3,(int)y-1,c); break; }
    case N_STATION: { // a fenced Spire
      Tri({x-3,y+5},{x+3,y+5},{x,y-6},c); DrawRectangle((int)x-4,(int)y+1,9,1,Kc(c,1.2f)); DrawRectangle((int)x-3,(int)y-2,7,1,Kc(c,1.2f)); DrawPixel((int)x,(int)y-7,WHITE); break; }
    case N_OUTPOST: { // Talon claw marks
      for(int i=-1;i<=1;i++) DrawLine((int)(x+1+i*3),(int)y-4,(int)(x-1+i*3),(int)y+4,c); break; }
    case N_HIVE: { // Bloom crystals
      Tri({x,y-6},{x-3,y},{x+3,y},c); Tri({x-3,y},{x+3,y},{x,y+5},Kc(c,0.7f)); Tri({x-5,y-1},{x-7,y+3},{x-3,y+3},Kc(c,0.85f)); Tri({x+5,y-2},{x+3,y+3},{x+7,y+3},Kc(c,0.85f)); break; }
    case N_TRADER: { // a Gwantso coin with a square hole
      DrawCircle((int)x,(int)y,5,c); DrawCircleLines((int)x,(int)y,4,Kc(c,0.6f)); DrawRectangle((int)x-1,(int)y-1,3,3,{20,16,12,255}); break; }
    case N_BEACON: { // a paper lantern, swinging
      float s=sinf(t*2.5f)*1.2f; DrawLine((int)x,(int)y-6,(int)(x+s),(int)y-4,c); DrawEllipse((int)(x+s),(int)y,4,4,c); DrawRectangle((int)(x+s)-2,(int)y-5,5,1,{40,20,20,255}); DrawRectangle((int)(x+s)-2,(int)y+4,5,1,{40,20,20,255});
      DrawLine((int)(x+s)-3,(int)y,(int)(x+s)+3,(int)y,Kc(c,0.7f)); break; }
    case N_GATE: { // a Ward Gate: a ring of Ninefold script
      DrawRing({x,y},5,6.5f,0,360,24,c); for(int i=0;i<9;i++){ float a=t*0.8f+i*6.2832f/9; DrawLineEx({x+cosf(a)*7,y+sinf(a)*7},{x+cosf(a)*9,y+sinf(a)*9},1,c); }
      DrawCircle((int)x,(int)y,2,Mx(c,WHITE,0.5f+0.5f*sinf(t*3))); break; }
  }
}

void EnvBackdrop(int env,float W,float H,float t,float sx,float sy,float px){
  auto wrap=[](float v,float m){ v=fmodf(v,m); return v<0?v+m:v; };
  switch(env){
    case ENV_HULL: { // Undertier: the next tier's underside, neon through the rain
      DrawRectangleGradientV(0,0,(int)W,(int)H,{16,8,24,255},{34,12,34,255});
      for(int i=0;i<26;i++){ float bw=W*(0.04f+HF(i,61)*0.05f), x=wrap(HF(i,62)*W*1.6f-sx*0.4f,W*1.6f)-W*0.3f, top=H*(0.15f+HF(i,63)*0.5f);
        DrawRectangle((int)x,(int)top,(int)bw,(int)(H-top),{8,4,14,255}); DrawRectangle((int)x,(int)top,(int)bw,(int)std::max(1.f,px),{60,30,70,255});
        for(int k=0;k<6;k++){ uint32_t h=Hash((uint32_t)i,(uint32_t)k); float wy=top+(h%100)/100.f*(H-top), wx=x+((h>>8)%100)/100.f*bw;
          Color nc= h%3==0?NEON_P: h%3==1?NEON_C:Color{255,170,90,255}; DrawRectangle((int)wx,(int)wy,(int)std::max(1.f,2*px),(int)((3+h%5)*px),ColorAlpha(nc,0.6f)); } }
      for(int i=0;i<10;i++){ float x=wrap(HF(i,64)*W*1.4f-sx*0.6f,W*1.4f)-W*0.2f, y=H*(0.2f+HF(i,65)*0.6f); float fl=0.8f+0.2f*sinf(t*4+i);
        DrawCircleGradient((int)x,(int)y,10*px,ColorAlpha(LANTERN,0.3f*fl),BLANK); DrawRectangle((int)(x-px),(int)(y-1.5f*px),(int)(2*px+1),(int)(3*px+1),ColorAlpha({255,90,60,255},fl)); }
      Rain(t,0.18f,W,H,px); break; }
    case ENV_CRYO: { // Spire Tier: above the smog, cold sky and the other Spires
      DrawRectangleGradientV(0,0,(int)W,(int)H,{16,22,36,255},{52,60,76,255});
      for(int i=0;i<40;i++){ float x=wrap(HF(i,66)*W-sx*0.1f,W), y=HF(i,67)*H*0.4f; DrawRectangle((int)x,(int)y,(int)std::max(1.f,px),(int)std::max(1.f,px),ColorAlpha(WHITE,0.4f)); }
      for(int i=0;i<6;i++){ float x=wrap(HF(i,68)*W*1.5f-sx*0.25f,W*1.5f)-W*0.25f, w=W*0.02f+HF(i,69)*W*0.02f, top=H*(0.1f+HF(i,70)*0.3f);
        DrawRectangle((int)(x-w/2),(int)top,(int)w,(int)(H-top),{70,80,96,255}); DrawRectangle((int)(x-w/2),(int)top,(int)std::max(1.f,px),(int)(H-top),{110,120,136,255});
        DrawCircleGradient((int)x,(int)top,w*1.6f,ColorAlpha(JADE,0.3f),BLANK); }
      for(int i=0;i<7;i++){ float y=H*(0.62f+i*0.06f), x=wrap(HF(i,71)*W-sx*0.3f-t*3*px,W*1.5f)-W*0.25f;
        DrawEllipse((int)x,(int)y,(int)(W*0.4f),(int)(H*0.05f),ColorAlpha({150,160,176,255},0.22f)); }
      break; }
    case ENV_BIO: { // Overgrowth: jungle dark and drifting motes
      DrawRectangleGradientV(0,0,(int)W,(int)H,{6,18,14,255},{22,8,30,255});
      for(int i=0;i<18;i++){ float x=wrap(HF(i,72)*W*1.3f-sx*0.5f,W*1.3f)-W*0.15f, len=H*(0.2f+HF(i,73)*0.5f);
        for(float y=0;y<len;y+=px){ float wx=x+sinf(y*0.05f/px+i)*3*px; DrawRectangle((int)wx,(int)y,(int)std::max(1.f,px),(int)std::max(1.f,px),{18,40,26,255}); } }
      for(int i=0;i<70;i++){ float x=wrap(HF(i,74)*W-sx*0.7f+sinf(t*0.6f+i)*6*px,W), y=wrap(HF(i,75)*H-t*(6+HF(i,76)*10)*px-sy*0.7f,H);
        Color mc= i%3?JADE:Color{200,130,255,255}; DrawCircleGradient((int)x,(int)y,3*px,ColorAlpha(mc,0.35f),BLANK); DrawRectangle((int)x,(int)y,(int)std::max(1.f,px),(int)std::max(1.f,px),ColorAlpha(mc,0.9f)); }
      break; }
    case ENV_FOUNDRY: { // Exile Ark: in orbit over Cinder
      DrawRectangleGradientV(0,0,(int)W,(int)H,{3,4,9,255},{10,5,8,255});
      for(int i=0;i<180;i++){ float x=wrap(HF(i,77)*W*1.2f-sx*0.3f,W*1.2f), y=wrap(HF(i,78)*H*1.2f-sy*0.3f,H*1.2f); unsigned char b=(unsigned char)(70+HF(i,79)*150*(0.7f+0.3f*sinf(t*1.3f+i)));
        DrawRectangle((int)x,(int)y,(int)std::max(1.f,px),(int)std::max(1.f,px),{b,b,(unsigned char)std::min(255,b+30),255}); }
      float cx=W*0.78f-sx*0.05f, cy=H*1.55f, r=H*0.85f;
      DrawCircleGradient((int)cx,(int)cy,r*1.15f,ColorAlpha({255,110,40,255},0.35f),BLANK);
      DrawCircle((int)cx,(int)cy,r,{70,24,14,255}); DrawCircleLines((int)cx,(int)cy,r,{240,130,60,255});
      DrawCircle((int)cx,(int)cy,r-2*px,{90,30,16,255}); DrawCircle((int)cx,(int)cy+(int)(3*px),r-3*px,{62,20,12,255});
      break; }
    case ENV_SCRAP: { // The Pale: ash under a sick yellow sky
      DrawRectangleGradientV(0,0,(int)W,(int)H,{52,48,30,255},{20,19,14,255});
      DrawCircleGradient((int)(W*0.7f-sx*0.05f),(int)(H*0.18f),H*0.5f,ColorAlpha({240,230,130,255},0.22f),BLANK);
      for(int i=0;i<8;i++){ float x=wrap(HF(i,80)*W*1.4f-sx*0.35f,W*1.4f)-W*0.2f, top=H*(0.35f+HF(i,81)*0.3f);
        DrawRectangle((int)x,(int)top,(int)std::max(1.f,px),(int)(H-top),{60,56,40,255}); if(fmodf(t+i*0.37f,1.8f)<1.0f) DrawCircleGradient((int)x,(int)top,4*px,ColorAlpha({255,230,80,255},0.8f),BLANK); }
      for(int i=0;i<110;i++){ float x=wrap(HF(i,82)*W+t*8*px-sx*0.8f,W), y=wrap(HF(i,83)*H+t*(5+HF(i,84)*6)*px-sy*0.8f,H);
        DrawRectangle((int)x,(int)y,(int)std::max(1.f,px),(int)std::max(1.f,px),ColorAlpha({220,214,190,255},0.5f)); }
      break; }
    default: { // Essence Well: violet void and turning script-rings
      DrawRectangleGradientV(0,0,(int)W,(int)H,{20,6,36,255},{4,2,12,255});
      for(int r=0;r<5;r++){ float cx=wrap(HF(r,85)*W*1.3f-sx*0.3f,W*1.3f)-W*0.15f, cy=H*(0.2f+HF(r,86)*0.6f)-sy*0.2f, rx=W*(0.06f+HF(r,87)*0.08f), ry=rx*0.35f;
        Color rc= r%2?Color{150,110,255,255}:Color{90,170,255,255};
        for(int k=0;k<36;k++){ float a=t*(0.3f+r*0.1f)*(r%2?1:-1)+k*6.2832f/36; if(k%4==3) continue; float ex=cx+cosf(a)*rx, ey=cy+sinf(a)*ry;
          DrawRectangle((int)ex,(int)ey,(int)std::max(1.f,px*(k%3==0?2:1)),(int)std::max(1.f,px),ColorAlpha(rc,0.45f)); } }
      for(int i=0;i<60;i++){ float x=wrap(HF(i,88)*W-sx*0.6f,W), y=wrap(HF(i,89)*H-t*(10+HF(i,90)*10)*px,H); DrawRectangle((int)x,(int)y,(int)std::max(1.f,px),(int)std::max(1.f,px),ColorAlpha({200,170,255,255},0.7f)); }
      break; }
  }
}

void BloomOverlay(int bloom,float W,float H,float t){
  if(bloom<25) return;
  float k=std::min(1.f,(bloom-25)/75.f), p=0.85f+0.15f*sinf(t*2.2f);
  Color vio{150,90,230,255}, cry{170,240,255,255};
  int e=(int)(16+40*k);
  DrawRectangleGradientV(0,0,(int)W,e,ColorAlpha(vio,0.32f*k*p),BLANK); DrawRectangleGradientV(0,(int)H-e,(int)W,e,BLANK,ColorAlpha(vio,0.32f*k*p));
  DrawRectangleGradientH(0,0,e,(int)H,ColorAlpha(vio,0.32f*k*p),BLANK); DrawRectangleGradientH((int)W-e,0,e,(int)H,BLANK,ColorAlpha(vio,0.32f*k*p));
  // crystal growth creeping in from the edges
  int n=(int)(10+30*k);
  for(int i=0;i<n;i++){ int side=i%4; float u=HF(i,91); float len=(6+HF(i,92)*22)*k*(0.9f+0.1f*sinf(t*1.5f+i)); float wd=2+HF(i,93)*3;
    Vector2 b0,b1,tip;
    if(side==0){ float x=u*W; b0={x-wd,0}; b1={x+wd,0}; tip={x+(HF(i,94)-0.5f)*8,len}; }
    else if(side==1){ float x=u*W; b0={x-wd,H}; b1={x+wd,H}; tip={x+(HF(i,94)-0.5f)*8,H-len}; }
    else if(side==2){ float y=u*H; b0={0,y-wd}; b1={0,y+wd}; tip={len,y+(HF(i,94)-0.5f)*8}; }
    else { float y=u*H; b0={W,y-wd}; b1={W,y+wd}; tip={W-len,y+(HF(i,94)-0.5f)*8}; }
    Tri(b0,b1,tip,ColorAlpha(i%3?vio:cry,0.45f+0.25f*k)); DrawLineV(b0,tip,ColorAlpha(WHITE,0.35f*k)); }
  if(bloom>=80) DrawRectangle(0,0,(int)W,(int)H,ColorAlpha({120,220,90,255},0.05f+0.04f*sinf(t*5)));
}

void Ornament(Rectangle r,Color c){
  if(r.width<40||r.height<24) return;
  float L=std::min(10.f,std::min(r.width,r.height)/4);
  float xs[2]={r.x,r.x+r.width-1}, ys[2]={r.y,r.y+r.height-1};
  for(int i=0;i<2;i++) for(int j=0;j<2;j++){ float x=xs[i], y=ys[j]; float dx=i?-1:1, dy=j?-1:1;
    DrawRectangle((int)(i?x-L+1:x),(int)y,(int)L,1,c); DrawRectangle((int)x,(int)(j?y-L+1:y),1,(int)L,c);
    DrawRectangle((int)(x+dx*2-(i?1:0)),(int)(y+dy*2-(j?1:0)),2,2,Kc(c,1.25f)); }
}
