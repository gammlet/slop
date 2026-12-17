// VOIDHAUL - low-poly 3D renderer for missions.
// Same game state as the pixel view; only the presentation changes. Everything is built from raylib
// primitives (cubes, cylinders, low-ring spheres) drawn through one shader that gives:
//   * flat, faceted shading from screen-space derivatives (the classic low-poly look)
//   * a sun + up to 16 point lights (player lamp, fires, screens, the core, muzzle flashes)
//   * fog of war baked into vertex colours per tile (seen / visible / distance falloff)
// The scene is drawn in three passes: opaque, emissive (screens, eyes, fire) and translucent (gas, smoke, glass).
#include "core.h"
#include "rlgl.h"

static bool on3d=false, ready=false;
static Shader SH; static int locSun,locAmb,locN,locLP,locLC,locLR,locEmit,locCam,locSnap,locFog,locFogR;
static RenderTexture2D RT{}; static int rtScale=0; constexpr int PS1_RES=2;
static Camera3D CAM{}; static float camYaw=0.6f, camYawT=0.6f, camDist=9.f, camPitch=0.92f; static Vector3 camTgt{0,0,0};
static int PASS=0; enum{K_SOLID,K_EMIT,K_TRANS};
static vector<float> UYAW, UWALK; static float DOORA[MW*MH];
static float TT=0;

bool R3D_On(){ return on3d; }
void R3D_Set(bool v){ on3d=v; }

static const char* VS=R"(#version 330
in vec3 vertexPosition; in vec2 vertexTexCoord; in vec4 vertexColor;
uniform mat4 mvp; uniform vec2 snapRes;
out vec3 fragPos; out vec4 fragColor;
void main(){ fragPos=vertexPosition; fragColor=vertexColor; vec4 p=mvp*vec4(vertexPosition,1.0);
  // PS1-style vertex snapping: positions land on a coarse screen grid, so geometry wobbles as the camera moves
  if(p.w>0.0){ p.xy=floor(p.xy/p.w*snapRes+0.5)/snapRes*p.w; }
  gl_Position=p; })";
static const char* FS=R"(#version 330
in vec3 fragPos; in vec4 fragColor;
uniform vec3 sunDir; uniform vec3 ambient; uniform int nLights;
uniform vec3 lightPos[16]; uniform vec3 lightCol[16]; uniform float lightRad[16];
uniform float emissive; uniform vec3 camPos; uniform vec3 fogCol; uniform vec2 fogRange;
out vec4 finalColor;
const float BAYER[16]=float[16](0.,8.,2.,10.,12.,4.,14.,6.,3.,11.,1.,9.,15.,7.,13.,5.);
void main(){
  vec3 n=normalize(cross(dFdx(fragPos),dFdy(fragPos)));
  if(dot(n,camPos-fragPos)<0.0) n=-n;
  vec3 L=ambient+max(dot(n,-sunDir),0.0)*vec3(0.30,0.31,0.38)+max(n.y,0.0)*0.06;
  for(int i=0;i<16;i++){ if(i>=nLights) break; vec3 d=lightPos[i]-fragPos; float dist=length(d);
    float a=clamp(1.0-dist/lightRad[i],0.0,1.0); a*=a; L+=lightCol[i]*a*(0.25+0.75*max(dot(n,d/max(dist,0.001)),0.0)); }
  vec3 c=fragColor.rgb*(L+vec3(emissive));
  float f=clamp((length(camPos-fragPos)-fogRange.x)/(fogRange.y-fogRange.x),0.0,0.8);
  c=mix(c,fogCol,f*(1.0-emissive*0.6));
  ivec2 q=ivec2(mod(gl_FragCoord.xy,4.0)); float b=BAYER[q.y*4+q.x]/16.0-0.47;
  c=floor(clamp(c,0.0,1.0)*31.0+b+0.5)/31.0;
  finalColor=vec4(c,fragColor.a);
})";

void R3D_Init(){
  if(ready) return;
  SH=LoadShaderFromMemory(VS,FS);
  locSun=GetShaderLocation(SH,"sunDir"); locAmb=GetShaderLocation(SH,"ambient"); locN=GetShaderLocation(SH,"nLights");
  locLP=GetShaderLocation(SH,"lightPos"); locLC=GetShaderLocation(SH,"lightCol"); locLR=GetShaderLocation(SH,"lightRad");
  locEmit=GetShaderLocation(SH,"emissive"); locCam=GetShaderLocation(SH,"camPos");
  locSnap=GetShaderLocation(SH,"snapRes"); locFog=GetShaderLocation(SH,"fogCol"); locFogR=GetShaderLocation(SH,"fogRange");
  ready=true;
}

// ---------------------------------------------------------------- primitive helpers (pass-filtered)
static Color Mx(Color a,Color b,float t){ t=std::max(0.f,std::min(1.f,t)); return {(unsigned char)(a.r+(b.r-a.r)*t),(unsigned char)(a.g+(b.g-a.g)*t),(unsigned char)(a.b+(b.b-a.b)*t),(unsigned char)(a.a+(b.a-a.a)*t)}; }
static Color Dk(Color c,float k){ return {(unsigned char)std::min(255.f,c.r*k),(unsigned char)std::min(255.f,c.g*k),(unsigned char)std::min(255.f,c.b*k),c.a}; }
static float flashK=0;
static float curVis=1;
static Color F(Color c){ if(flashK>0) c=Mx(c,WHITE,flashK); if(curVis<0.999f) c={(unsigned char)(c.r*curVis),(unsigned char)(c.g*curVis),(unsigned char)(c.b*curVis),c.a}; return c; }
static void Box(float x,float y,float z,float w,float h,float l,Color c,int k=K_SOLID){ if(k!=PASS) return; DrawCube({x,y,z},w,h,l,F(c)); }
static void Cyl(float x,float y,float z,float rt,float rb,float h,int sl,Color c,int k=K_SOLID){ if(k!=PASS) return; DrawCylinder({x,y,z},rt,rb,h,sl,F(c)); }
static void Sph(float x,float y,float z,float r,int rings,int sl,Color c,int k=K_SOLID){ if(k!=PASS) return; DrawSphereEx({x,y,z},r,rings,sl,F(c)); }
// Faceted frustum ("PS1 limb"): n-sided prism from y to y+h, elliptical cross sections (rx,rz) bottom -> top.
// topDX/topDZ shear the top ring (bent limbs, forward-leaning heads). n=4 gives a box-ish block, n=5-6 reads as a limb.
static void Frust(float x,float y,float z,float rxB,float rzB,float rxT,float rzT,float h,int n,Color c,int k=K_SOLID,float topDX=0,float topDZ=0){
  if(k!=PASS) return; Color cc=F(c); n=std::max(3,std::min(12,n)); rlCheckRenderBatchLimit(n*12);
  rlBegin(RL_TRIANGLES); rlColor4ub(cc.r,cc.g,cc.b,cc.a);
  float a0=PI/n;
  for(int i=0;i<n;i++){ float a=a0+i*2*PI/n, b=a0+(i+1)*2*PI/n;
    float b0x=x+cosf(a)*rxB, b0z=z+sinf(a)*rzB, b1x=x+cosf(b)*rxB, b1z=z+sinf(b)*rzB;
    float t0x=x+topDX+cosf(a)*rxT, t0z=z+topDZ+sinf(a)*rzT, t1x=x+topDX+cosf(b)*rxT, t1z=z+topDZ+sinf(b)*rzT;
    rlVertex3f(b0x,y,b0z); rlVertex3f(t0x,y+h,t0z); rlVertex3f(t1x,y+h,t1z);
    rlVertex3f(b0x,y,b0z); rlVertex3f(t1x,y+h,t1z); rlVertex3f(b1x,y,b1z);
    rlVertex3f(x,y,z); rlVertex3f(b1x,y,b1z); rlVertex3f(b0x,y,b0z);
    if(rxT>0.0001f||rzT>0.0001f){ rlVertex3f(x+topDX,y+h,z+topDZ); rlVertex3f(t0x,y+h,t0z); rlVertex3f(t1x,y+h,t1z); } }
  rlEnd();
}
// limb hanging down from the current pivot: top radius at the pivot, bottom radius at the far end
static void Limb(float len,float rTop,float rBot,int n,Color c,float bendZ=0,int k=K_SOLID){ Frust(0,-len,0,rBot,rBot*0.95f,rTop,rTop*0.95f,len,n,c,k,0,-bendZ); }
static void Push(float x,float y,float z,float yawDeg=0,float sx=1,float sy=1,float sz=1){ rlPushMatrix(); rlTranslatef(x,y,z); if(yawDeg!=0) rlRotatef(yawDeg,0,1,0); if(sx!=1||sy!=1||sz!=1) rlScalef(sx,sy,sz); }
static void Pop(){ rlPopMatrix(); }
static void Rot(float deg,float ax,float ay,float az){ rlRotatef(deg,ax,ay,az); }
static float Hf(int a,int b){ return (Hash(a*31+7,b*17+3)%1000)/1000.f; }

// ---------------------------------------------------------------- map
static bool WallLike(int t){ return t==T_WALL||t==T_VENT||t==T_SHUTTER||t==T_AIRLOCK||t==T_WINDOW||t==T_WINDOW_BROKEN; }
static bool Cut(float x,float z){ // walls between the camera and the player become stubs so you can always see in
  if(U.empty()) return false; float px=U[0].dx+0.5f, pz=U[0].dy+0.5f;
  float fx=sinf(camYaw), fz=cosf(camYaw); float vx=x-px, vz=z-pz; float along=vx*fx+vz*fz; float perp=fabsf(vx*fz-vz*fx);
  return along>0.2f&&along<8.f&&perp<1.6f+along*0.55f;
}
static float z_hack(int y){ return y+0.85f; }
struct EnvLook{ Color floor,floor2,wall,wall2,trim,stripe,lamp; Vector3 amb,sunCol; Color fog; float fogNear,fogFar; };
static const EnvLook ENVL[ENV_COUNT]={
  /*hull*/    {{58,61,68,255},{70,66,56,255},{70,74,84,255},{64,68,78,255},{100,104,116,255},{180,90,40,255},{200,225,255,255},{0.30f,0.31f,0.37f},{0.30f,0.31f,0.38f},{6,8,14,255},9,22},
  /*cryo*/    {{78,92,106,255},{96,112,128,255},{96,110,128,255},{84,98,116,255},{215,232,245,255},{110,190,255,255},{170,220,255,255},{0.34f,0.40f,0.50f},{0.32f,0.38f,0.48f},{26,38,54,255},8,20},
  /*bio*/     {{50,60,46,255},{40,70,38,255},{60,72,58,255},{52,66,50,255},{96,128,74,255},{150,235,60,255},{170,255,120,255},{0.22f,0.30f,0.20f},{0.24f,0.32f,0.22f},{8,18,8,255},7,19},
  /*foundry*/ {{64,54,48,255},{90,60,40,255},{82,68,58,255},{72,60,52,255},{126,100,74,255},{255,140,40,255},{255,170,90,255},{0.36f,0.26f,0.18f},{0.42f,0.28f,0.18f},{30,12,6,255},8,20},
  /*scrap*/   {{68,62,54,255},{60,70,64,255},{88,78,64,255},{64,82,80,255},{130,116,90,255},{220,190,60,255},{255,220,160,255},{0.32f,0.30f,0.26f},{0.34f,0.31f,0.26f},{18,15,10,255},9,22},
  /*reactor*/ {{50,50,60,255},{40,60,70,255},{62,60,74,255},{56,54,68,255},{112,100,124,255},{255,60,50,255},{255,120,110,255},{0.20f,0.19f,0.26f},{0.26f,0.20f,0.26f},{22,6,10,255},8,20}};
static const EnvLook& EL(){ return ENVL[std::max(0,std::min(ENV_COUNT-1,MS.env))]; }
static Color FloorCol(const Cell& c,int x,int y){
  float n=Hf(x,y)*0.08f-0.04f; const EnvLook& E=EL(); Color b=E.floor;
  if(c.t==T_GRATE) b={40,42,48,255}; if(c.var>=94&&c.t==T_FLOOR) b=E.floor2;
  if(MS.env==ENV_BIO&&Hash(x*3,y*7)%5==0) b=Mx(b,{40,90,30,255},0.6f);   // moss
  if(MS.env==ENV_SCRAP&&Hash(x*5,y)%4==0) b=Mx(b,{110,70,40,255},0.35f); // rust plates if(c.t==T_EXTRACT) b={40,90,60,255};
  if(c.t==T_RUBBLE) b={64,60,56,255};
  if((x+y)%2) n+=0.025f;
  return Dk(b,1+n);
}
// per-environment set dressing on full-height walls
static void EnvWall(int x,int y,float cx,float cz,float H){
  uint32_t h=Hash(x*13+1,y*7+3);
  switch(MS.env){
    case ENV_CRYO: Box(cx,H+0.07f,cz,1.0f,0.05f,1.0f,{235,245,255,255}); if(h%3==0) for(int i=0;i<3;i++) Frust(x+0.2f+i*0.3f,H-0.25f-(h>>(i*3))%3*0.05f,cz,0,0,0.05f,0.05f,0.25f+(h>>(i*3))%3*0.05f,4,{200,230,255,200},K_TRANS); break;
    case ENV_BIO: if(h%3==0) for(int i=0;i<2;i++){ float len=0.4f+((h>>(i*4))%5)*0.12f; Frust(x+0.25f+i*0.5f,H-len,cz,0.015f,0.015f,0.04f,0.04f,len,4,{60,110,44,255}); }
      if(h%7==0) Sph(cx,H-0.1f,cz,0.08f,2,5,{170,255,90,255},K_EMIT); break;
    case ENV_FOUNDRY: if(h%4==0) Box(cx,0.06f,cz,1.02f,0.05f,1.02f,{255,110,30,255},K_EMIT); break;
    case ENV_SCRAP: if(h%3==0) Box(cx,0.6f,cz,1.02f,0.3f+(h%3)*0.1f,0.5f,(h%2)?Color{150,70,50,255}:Color{60,120,110,255}); if(h%5==0) Box(cx,0.9f,cz,1.03f,0.06f,0.8f,{230,80,140,255}); break;
    case ENV_REACTOR: if(h%6==0){ Push(cx,H-0.12f,cz,TT*220+h%90); Box(0,0,0,1.06f,0.08f,0.12f,{255,50,40,255},K_EMIT); Pop(); } break;
  }
}
static void DrawTile(int x,int y){
  const Cell& c=At(x,y); float cx=x+0.5f, cz=y+0.5f; int t=c.t;
  bool cut=Cut(cx,cz);
  // floor slab under everything walkable (slightly inset so seams read as panel lines)
  if(t!=T_WALL&&t!=T_SPACE){
    if(t==T_WATER){ Box(cx,-0.06f,cz,0.98f,0.1f,0.98f,{34,40,48,255}); float w=sinf(TT*2+x*0.7f+y)*0.012f; Box(cx,-0.03f+w,cz,0.98f,0.02f,0.98f,MS.env==ENV_CRYO?Color{150,210,240,190}:MS.env==ENV_BIO?Color{90,140,50,180}:Color{50,110,150,170},K_TRANS); }
    else { Box(cx,-0.05f,cz,0.97f,0.1f,0.97f,FloorCol(c,x,y));
      uint32_t fh=Hash(x*9+2,y*5+1);
      if(MS.env==ENV_FOUNDRY&&fh%9==0){ Push(cx,0.012f,cz,(float)(fh%180)); Box(0,0,0,0.7f,0.012f,0.04f,{255,(unsigned char)(120+(int)(40*sinf(TT*3+x))),30,255},K_EMIT); Pop(); }
      if(MS.env==ENV_CRYO&&fh%4==0) Box(x+0.3f+(fh%5)*0.08f,0.012f,y+0.3f+((fh>>3)%5)*0.08f,0.35f,0.012f,0.3f,{220,240,255,255});
      if(MS.env==ENV_REACTOR&&c.t==T_GRATE) Box(cx,-0.11f,cz,0.85f,0.01f,0.85f,{80,220,255,255},K_EMIT);
      if(MS.env==ENV_BIO&&fh%11==0){ for(int i=0;i<3;i++) Frust(x+0.25f+i*0.22f,0,y+0.3f+(i%2)*0.3f,0.03f,0.03f,0,0,0.12f+i*0.05f,4,{90,160,60,255}); } }
    if(t==T_GRATE){ for(int i=0;i<4;i++) Box(x+0.18f+i*0.21f,0.005f,cz,0.04f,0.02f,0.9f,{70,74,82,255}); Box(cx,-0.12f,cz,0.9f,0.02f,0.9f,{20,22,26,255}); }
    if(c.t==T_FLOOR&&c.var>=94){ for(int i=0;i<5;i++) Box(x+0.1f+i*0.2f,0.012f,z_hack(y),0.08f,0.012f,0.25f,i%2?Color{200,170,50,255}:Color{30,30,30,255}); }
    if(t==T_EXTRACT){ Box(cx,0.01f,cz,0.7f,0.02f,0.7f,{60,220,120,255},K_EMIT); Push(cx,0.25f+sinf(TT*2)*0.05f,cz,TT*60); Box(0,0,0,0.5f,0.02f,0.04f,{90,255,150,255},K_EMIT); Box(0,0,0,0.04f,0.02f,0.5f,{90,255,150,255},K_EMIT); Pop(); }
    if(t==T_RUBBLE){ for(int i=0;i<4;i++) Box(x+0.2f+Hf(x+i,y)*0.6f,0.06f,y+0.2f+Hf(x,y+i)*0.6f,0.12f+Hf(i,x)*0.1f,0.1f,0.14f,{80,76,70,255}); }
  }
  // decals
  // decals sit clearly above the floor top (y=0): vertex snapping makes near-coplanar faces z-fight
  if(c.decal==1||c.decal==4){ Color dc= c.decal==1? Color{100,14,12,255}:Color{70,110,30,255}; for(int k=0;k<5;k++) Box(x+0.2f+Hf(x*3+k,y)*0.6f,0.012f,y+0.2f+Hf(x,y*3+k)*0.6f,0.08f+Hf(k,x)*0.12f,0.012f,0.08f+Hf(y,k)*0.12f,dc); }
  if(c.decal==2){ Push(cx,0.012f,cz,Hf(x,y)*90); Frust(0,0,0,0.38f,0.32f,0.36f,0.3f,0.012f,7,{34,30,28,255}); Pop(); }
  // walls and wall-like tiles
  float H= cut? 0.22f : 1.3f;
  switch(t){
    case T_WALL: { const EnvLook& E=EL(); Color wc= (Hf(x,y)<0.5f)? E.wall:E.wall2;
      if(cut){ Box(cx,H/2,cz,1.0f,H,1.0f,Dk(wc,0.5f)); Box(cx,H+0.01f,cz,0.98f,0.02f,0.98f,{26,28,34,255}); Box(cx,H+0.02f,cz-0.47f,1.0f,0.02f,0.06f,{150,120,50,255}); break; }
      Box(cx,H/2,cz,1.0f,H,1.0f,wc); Box(cx,H+0.03f,cz,1.0f,0.06f,1.0f,E.trim);
      EnvWall(x,y,cx,cz,H);
      if(!cut){ Box(cx,0.12f,cz,1.01f,0.06f,1.01f,{36,38,44,255});
        uint32_t h=Hash(x,y);
        if(h%5==0) Box(cx,0.85f,cz,1.01f,0.05f,1.01f,E.stripe);
        else if(h%5==1) Box(cx,1.02f,cz,1.015f,0.04f,1.015f,E.lamp,K_EMIT);
        if((x+y)%2==0){ Box(x+0.06f,H/2,cz,0.12f,H,1.03f,{56,60,70,255}); Box(cx,H/2,y+0.06f,1.03f,H,0.12f,{56,60,70,255}); }
        if(Hash(x+9,y)%7==0){ Box(cx,0.55f,cz,1.02f,0.16f,0.34f,{40,44,52,255}); Box(cx,0.6f,cz,1.025f,0.03f,0.08f,fmodf(TT+h%7,3.f)<2.6f?Color{90,255,140,255}:Color{30,60,40,255},K_EMIT); }
        if(Hash(x,y+5)%9==0){ Box(cx,0.35f,cz,1.03f,0.08f,1.03f,{120,96,60,255}); } } } break;
    case T_VENT: Box(cx,H/2,cz,1,H,1,{64,68,78,255}); if(!cut){ Box(cx,0.3f,cz,1.01f,0.3f,0.5f,{20,22,26,255}); for(int i=0;i<3;i++) Box(cx,0.2f+i*0.1f,cz,1.02f,0.025f,0.5f,{90,94,104,255}); } break;
    case T_SHUTTER: Box(cx,H/2,cz,1,H,1,{90,86,70,255}); for(int i=0;i<5;i++) Box(cx,0.15f+i*0.22f,cz,1.01f,0.08f,1.01f,i%2?Color{200,170,50,255}:Color{40,38,34,255}); break;
    case T_AIRLOCK: case T_AIRLOCK_OPEN: { Box(cx,H/2,cz,1,H,1,{80,82,92,255}); if(!cut){ bool op=t==T_AIRLOCK_OPEN; Box(cx,0.55f,cz,1.01f,0.9f,0.6f,op?Color{10,10,14,255}:Color{170,140,50,255}); if(!op) for(int i=0;i<4;i++) Box(cx,0.2f+i*0.22f,cz,1.02f,0.08f,0.6f,{40,38,34,255}); Box(cx,1.1f,cz,1.02f,0.06f,0.2f,op?P::blood:Color{255,160,60,255},K_EMIT); } } break;
    case T_WINDOW: case T_WINDOW_BROKEN: { Box(cx,0.2f,cz,1,0.4f,1,{66,70,80,255}); if(!cut){ Box(cx,1.25f,cz,1,0.1f,1,{66,70,80,255});
      if(t==T_WINDOW) Box(cx,0.8f,cz,0.92f,0.8f,0.92f,{120,190,230,70},K_TRANS);
      else for(int i=0;i<4;i++) Box(x+0.2f+Hf(x+i,y)*0.6f,0.45f+Hf(i,y)*0.15f,y+0.2f+Hf(x,y+i)*0.6f,0.1f,0.12f,0.04f,{120,190,230,120},K_TRANS); } } break;
    case T_DOOR: case T_DOOR_OPEN: case T_DOOR_LOCKED: {
      bool alongX = (InB(x-1,y)&&WallLike(At(x-1,y).t))||(InB(x+1,y)&&WallLike(At(x+1,y).t));
      float& a=DOORA[Idx(x,y)]; float tgt= t==T_DOOR_OPEN?1.f:0.f; a+=(tgt-a)*std::min(1.f,GetFrameTime()*8);
      float dh= cut?0.22f:1.2f; Color dc= t==T_DOOR_LOCKED? Color{120,70,60,255}:Color{96,100,112,255};
      for(int s=-1;s<=1;s+=2){ float off=s*(0.25f+a*0.42f); float w=0.5f-a*0.3f;
        if(alongX) Box(cx+off,dh/2,cz,w,dh,0.18f,dc); else Box(cx,dh/2,cz+off,0.18f,dh,w,dc); }
      if(!cut){ Color lc= t==T_DOOR_LOCKED?Color{255,60,40,255}: t==T_DOOR?Color{80,255,120,255}:Color{60,120,80,255};
        if(alongX) Box(cx,1.28f,cz,0.3f,0.06f,0.22f,lc,K_EMIT); else Box(cx,1.28f,cz,0.22f,0.06f,0.3f,lc,K_EMIT);
        if(alongX) Box(cx,1.3f,cz,1.0f,0.08f,0.3f,{70,74,84,255}); else Box(cx,1.3f,cz,0.3f,0.08f,1.0f,{70,74,84,255}); } } break;
  }
}

static void DrawProp(int x,int y){
  const Cell& c=At(x,y); if(!c.p) return; float cx=x+0.5f, cz=y+0.5f;
  switch(c.p){
    case PR_CRATE: Push(cx,0,cz,Hf(x,y)*30-15); Box(0,0.25f,0,0.62f,0.5f,0.62f,{150,104,52,255}); Box(0,0.25f,0,0.64f,0.08f,0.64f,{90,62,34,255}); Box(0,0.25f,0,0.08f,0.52f,0.64f,{90,62,34,255}); Pop(); break;
    case PR_COVER: Push(cx,0,cz,Hf(x,y)<0.5f?0:90); Box(0,0.22f,0,0.85f,0.44f,0.3f,{96,100,108,255}); Box(0,0.46f,0,0.87f,0.05f,0.32f,{200,170,50,255}); Pop(); break;
    case PR_BARREL: Cyl(cx,0,cz,0.22f,0.22f,0.62f,8,{170,40,30,255}); Cyl(cx,0.2f,cz,0.23f,0.23f,0.06f,8,{220,180,60,255}); Cyl(cx,0.62f,cz,0.18f,0.22f,0.04f,8,{120,30,24,255}); break;
    case PR_GAS: Cyl(cx,0,cz,0.17f,0.17f,0.7f,6,{80,150,60,255}); Cyl(cx,0.7f,cz,0.04f,0.17f,0.12f,6,{60,110,46,255}); Box(cx,0.86f,cz,0.08f,0.05f,0.08f,{180,180,190,255}); break;
    case PR_TERMINAL: { bool live=c.ps<2; Push(cx,0,cz,Hf(x,y)*360); Box(0,0.4f,0,0.5f,0.8f,0.3f,{70,74,84,255}); Box(0,0.62f,0.16f,0.4f,0.26f,0.02f,live?(c.ps==1?Color{80,200,255,255}:Color{80,240,120,255}):Color{20,24,28,255},live?K_EMIT:K_SOLID);
      Box(0,0.38f,0.2f,0.46f,0.05f,0.16f,{50,54,62,255}); Pop(); } break;
    case PR_GENERATOR: { bool live=c.ps!=9; Box(cx,0.3f,cz,0.72f,0.6f,0.72f,{78,82,94,255}); Cyl(cx,0.6f,cz,0.18f,0.18f,0.3f,6,{110,114,126,255});
      Sph(cx,0.95f,cz,0.12f+(live?0.02f*sinf(TT*6):0),2,6,live?Color{110,240,255,255}:Color{40,50,60,255},live?K_EMIT:K_SOLID);
      for(int i=0;i<4;i++) Box(cx+(i%2?0.37f:-0.37f),0.3f,cz+(i<2?0.2f:-0.2f),0.03f,0.4f,0.05f,{200,170,50,255}); } break;
    case PR_LOCKER: { bool open=c.ps!=1; Push(cx,0,cz,Hf(x,y)<0.5f?0:90); Box(0,0.52f,0,0.5f,1.04f,0.36f,{80,96,112,255}); if(open) Box(0.18f,0.52f,0.3f,0.05f,0.96f,0.4f,{90,106,122,255}); else Box(0,0.52f,0.185f,0.02f,0.9f,0.01f,{40,44,52,255}); Pop(); } break;
    case PR_MEDST: { bool live=!c.ps; Box(cx,0.45f,cz,0.5f,0.9f,0.34f,{210,214,220,255}); Box(cx,0.62f,cz+0.175f,0.08f,0.24f,0.01f,{200,40,40,255}); Box(cx,0.62f,cz+0.175f,0.24f,0.08f,0.01f,{200,40,40,255});
      Box(cx,0.92f,cz,0.3f,0.04f,0.2f,live?Color{120,255,170,255}:Color{40,40,40,255},live?K_EMIT:K_SOLID); } break;
    case PR_PIPE: { bool broken=c.ps!=0; if(!broken) Box(cx,0.3f,cz,1.0f,0.14f,0.14f,{130,96,60,255}); else { Box(x+0.2f,0.3f,cz,0.4f,0.14f,0.14f,{130,96,60,255}); Box(x+0.8f,0.3f,cz,0.4f,0.14f,0.14f,{130,96,60,255});
        for(int i=0;i<3;i++) Box(cx+sinf(TT*9+i)*0.08f,0.3f+fmodf(TT*1.5f+i*0.33f,1.f)*0.4f,cz,0.06f,0.06f,0.06f,{200,220,210,140},K_TRANS); }
      Box(x+0.06f,0.3f,cz,0.06f,0.2f,0.2f,{90,70,46,255}); Box(x+0.94f,0.3f,cz,0.06f,0.2f,0.2f,{90,70,46,255}); } break;
    case PR_TABLE: if(!c.ps){ Box(cx,0.42f,cz,0.8f,0.06f,0.6f,{120,86,56,255}); for(int i=0;i<4;i++) Box(cx+(i%2?0.34f:-0.34f),0.2f,cz+(i<2?0.24f:-0.24f),0.06f,0.4f,0.06f,{70,52,36,255}); }
      else { Box(cx,0.32f,cz+0.25f,0.8f,0.6f,0.06f,{120,86,56,255}); for(int i=0;i<2;i++) Box(cx+(i?0.34f:-0.34f),0.4f,cz,0.06f,0.06f,0.4f,{70,52,36,255}); } break;
    case PR_CORE: { Box(cx,0.15f,cz,0.5f,0.3f,0.5f,{60,64,74,255}); Push(cx,0.75f+sinf(TT*2)*0.06f,cz,TT*70); Sph(0,0,0,0.22f,2,4,{110,220,255,255},K_EMIT); Pop();
      Push(cx,0.75f,cz,-TT*40); Box(0,0,0,0.7f,0.02f,0.04f,{140,230,255,180},K_TRANS); Box(0,0,0,0.04f,0.02f,0.7f,{140,230,255,180},K_TRANS); Pop(); } break;
    case PR_CORPSE: Push(cx,0,cz,Hf(x,y)*360); Box(0,0.06f,0,0.32f,0.12f,0.7f,{80,70,64,255}); Box(0,0.08f,0.42f,0.2f,0.14f,0.2f,{150,120,100,255}); Box(0.22f,0.05f,0.05f,0.1f,0.08f,0.4f,{80,70,64,255}); Box(0,0.012f,0,0.7f,0.012f,0.9f,{90,14,12,255}); Pop(); break;
    case PR_LOOT: { float b=0.5f+0.5f*sinf(TT*3+x); Push(cx,0,cz,Hf(x,y)*90); Box(0,0.12f,0,0.34f,0.24f,0.26f,{110,90,60,255}); Box(0,0.25f,0,0.36f,0.03f,0.28f,{200,170,60,255}); Pop();
      Box(cx,0.42f+b*0.05f,cz,0.08f,0.08f,0.08f,Mx({200,160,60,255},{255,230,120,255},b),K_EMIT); } break;
    case PR_MINE: Cyl(cx,0,cz,0.2f,0.22f,0.06f,8,{50,54,60,255}); Box(cx,0.08f,cz,0.06f,0.03f,0.06f,fmodf(TT,1.f)<0.5f?Color{255,40,30,255}:Color{80,20,20,255},K_EMIT); break;
  }
}

static void DrawHazards(int x,int y){
  const Cell& c=At(x,y); if(!c.vis) return; float cx=x+0.5f, cz=y+0.5f;
  if(c.gas){ float h=std::min(1.2f,0.2f+c.gas*0.08f); Box(cx,h/2,cz,1,h,1,{110,200,60,(unsigned char)std::min(120,30+c.gas*8)},K_TRANS); }
  if(c.smoke){ for(int k=0;k<2;k++){ float h=0.5f+k*0.4f+sinf(TT+x+k)*0.08f; Box(cx+sinf(TT*0.7f+y+k)*0.1f,h,cz,0.9f,0.4f,0.9f,{90,92,98,(unsigned char)std::min(150,40+c.smoke*12)},K_TRANS); } }
  if(c.elec&&fmodf(TT*20,2)<1) Box(cx,0.02f,cz,1,0.02f,1,{120,200,255,255},K_EMIT);
  if(c.fire){ for(int k=0;k<5;k++){ float ph=fmodf(TT*1.6f+k*0.21f+Hf(x,k),1.f); float s=0.22f*(1-ph);
      Box(x+0.2f+Hf(x*5+k,y)*0.6f,0.05f+ph*0.8f,y+0.2f+Hf(x,y*5+k)*0.6f,s,s*1.4f,s,k%2?Color{255,120,30,255}:Color{255,210,80,255},K_EMIT); }
    Box(cx,0.02f,cz,0.95f,0.03f,0.95f,{255,90,20,255},K_EMIT); }
}

// ---------------------------------------------------------------- characters
#include "chars3d.inc"

// ---------------------------------------------------------------- environment particles
static float Wrap(float v,float lo,float size){ return lo+fmodf(fmodf(v-lo,size)+size,size); }
static void EnvParticles(int px,int py,float R){
  int env=MS.env; int N= env==ENV_HULL?50: env==ENV_SCRAP?60: 140; const float S=26;
  for(int i=0;i<N;i++){ uint32_t h=Hash(i*31+env*977,i*7+11); float h1=(h%1000)/1000.f, h2=((h>>10)%1000)/1000.f, h3=((h>>20)%1000)/1000.f;
    float x,y,z; Color c; float sz=0.035f; int kind=K_EMIT;
    switch(env){
      case ENV_CRYO: x=Wrap(h1*S+sinf(TT*0.7f+i)*0.3f+TT*0.25f,camTgt.x-S/2,S); z=Wrap(h2*S+TT*0.1f,camTgt.z-S/2,S); y=2.6f-fmodf(h3*2.6f+TT*(0.35f+h3*0.2f),2.6f); c={230,240,255,220}; sz=0.04f; kind=K_TRANS; break;
      case ENV_BIO: x=Wrap(h1*S+sinf(TT*0.4f+i)*0.4f,camTgt.x-S/2,S); z=Wrap(h2*S+cosf(TT*0.3f+i)*0.4f,camTgt.z-S/2,S); y=0.3f+h3*1.6f+sinf(TT*0.8f+i)*0.15f; c={160,255,80,255}; sz=0.03f; break;
      case ENV_FOUNDRY: x=Wrap(h1*S+sinf(TT*2+i)*0.15f,camTgt.x-S/2,S); z=Wrap(h2*S,camTgt.z-S/2,S); y=fmodf(h3*2.4f+TT*(0.4f+h3*0.4f),2.4f); c={255,(unsigned char)(120+h%80),40,255}; sz=0.03f; break;
      case ENV_REACTOR: x=Wrap(h1*S,camTgt.x-S/2,S); z=Wrap(h2*S,camTgt.z-S/2,S); y=fmodf(h3*1.8f+TT*0.5f,1.8f); c={200,200,210,(unsigned char)(90*(1-y/1.8f))}; sz=0.12f+y*0.12f; kind=K_TRANS; break;
      default: x=Wrap(h1*S+sinf(TT*0.2f+i)*0.5f,camTgt.x-S/2,S); z=Wrap(h2*S+cosf(TT*0.17f+i)*0.5f,camTgt.z-S/2,S); y=0.3f+h3*1.4f; c={200,190,170,140}; sz=0.025f; kind=K_TRANS; break;
    }
    if(kind!=PASS) continue; int tx=(int)floorf(x), tz=(int)floorf(z); if(!InB(tx,tz)) continue; const Cell& cl=At(tx,tz); if(!cl.seen||Opaque(tx,tz)) continue;
    curVis= cl.vis?1.f:0.3f; Box(x,y,z,sz,sz,sz,c,kind);
  }
  curVis=1; (void)px; (void)py; (void)R;
}

// ---------------------------------------------------------------- frame
struct LightC{ Vector3 p; Vector3 c; float r; };
static vector<LightC> LIGHTS;
static void AddLight(Vector3 p,Vector3 c,float r){ LIGHTS.push_back({p,c,r}); }

static void UpdateCamera3D(float dt){
  if(U.empty()) return;
  Vector3 t{U[0].dx+0.5f,0.3f,U[0].dy+0.5f};
  camTgt.x+=(t.x-camTgt.x)*std::min(1.f,dt*6); camTgt.y=t.y; camTgt.z+=(t.z-camTgt.z)*std::min(1.f,dt*6);
  float d=camYawT-camYaw; camYaw+=d*std::min(1.f,dt*8);
  float sx=SHAKE>0?(GetRandomValue(-100,100)/100.f)*std::min(SHAKE,8.f)*0.012f:0, sz=SHAKE>0?(GetRandomValue(-100,100)/100.f)*std::min(SHAKE,8.f)*0.012f:0;
  CAM.target={camTgt.x+sx,camTgt.y,camTgt.z+sz};
  CAM.position={camTgt.x+sinf(camYaw)*cosf(camPitch)*camDist+sx, camTgt.y+sinf(camPitch)*camDist, camTgt.z+cosf(camYaw)*cosf(camPitch)*camDist+sz};
  CAM.up={0,1,0}; CAM.fovy=40; CAM.projection=CAMERA_PERSPECTIVE;
}
void R3D_Turn(int d){ camYawT+=d*PI/2; }
void R3D_Zoom(float d){ camDist=d; }
void R3D_Input(float wheel){
  if(IsKeyPressed(KEY_Z)||IsKeyPressed(KEY_LEFT_BRACKET)) camYawT+=PI/2;
  if(IsKeyPressed(KEY_C)||IsKeyPressed(KEY_RIGHT_BRACKET)) camYawT-=PI/2;
  if(IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)) { camYawT-=GetMouseDelta().x*0.01f; camYaw=camYawT; camPitch=std::max(0.55f,std::min(1.35f,camPitch+GetMouseDelta().y*0.006f)); }
  if(wheel!=0) camDist=std::max(5.f,std::min(20.f,camDist-wheel*1.2f));
}
// rotate a WASD grid move so "up" is always away from the camera
void R3D_RotateMove(int& dx,int& dy){
  int q=((int)lroundf(camYaw/(PI/2))%4+4)%4; // 0 => camera south of target looking north
  for(int i=0;i<q;i++){ int t=dx; dx=dy; dy=-t; }
}

void R3D_Render(int scale,int hx,int hy,const vector<std::pair<int,int>>& path,const vector<bool>& pathOk,bool tgtOn,int tgtRange,bool showHover){
  if(!ready) R3D_Init();
  float dt=GetFrameTime(); TT+=dt;
  (void)scale; scale=PS1_RES; // fixed low internal resolution, point-upscaled: part of the PS1 look
  if(rtScale!=scale){ if(rtScale) UnloadRenderTexture(RT); RT=LoadRenderTexture(VIEW_W*scale,VIEW_H*scale); SetTextureFilter(RT.texture,TEXTURE_FILTER_POINT); rtScale=scale; }
  if(UYAW.size()<U.size()){ UYAW.resize(U.size(),0); UWALK.resize(U.size(),0); }
  UpdateCamera3D(dt);
  // lights
  LIGHTS.clear();
  Unit& p=U[0]; float R=(float)pc.st[ST_SIGHT]+1; if(!MS.lights) R=std::max(3.f,R-3);
  { Color lc=EL().lamp; AddLight({p.dx+0.5f,1.4f,p.dy+0.5f},{0.55f+lc.r/255.f*0.45f,0.5f+lc.g/255.f*0.4f,0.45f+lc.b/255.f*0.35f},R*0.9f); }
  int cx0=(int)camTgt.x, cz0=(int)camTgt.z; const int RAD=17;
  int x0=std::max(0,cx0-RAD), x1=std::min(MW-1,cx0+RAD), y0=std::max(0,cz0-RAD), y1=std::min(MH-1,cz0+RAD);
  for(int y=y0;y<=y1;y++) for(int x=x0;x<=x1;x++){ const Cell& c=At(x,y); if(!c.seen||LIGHTS.size()>=15) continue;
    if(c.fire&&c.vis) AddLight({x+0.5f,0.6f,y+0.5f},{1.4f*(0.85f+0.15f*sinf(TT*13+x)),0.55f,0.15f},3.2f);
    else if(c.p==PR_CORE) AddLight({x+0.5f,0.8f,y+0.5f},{0.3f,0.7f,1.1f},3.f);
    else if(c.t==T_EXTRACT&&(x+y)%2==0) AddLight({x+0.5f,0.5f,y+0.5f},{0.2f,0.8f,0.4f},2.2f);
    else if(c.p==PR_TERMINAL&&c.ps<2&&c.vis) AddLight({x+0.5f,0.7f,y+0.5f},{0.15f,0.6f,0.3f},1.8f); }
  for(auto& b:BLASTS) if(LIGHTS.size()<16){ float k=1-b.t/b.max; AddLight({b.x,0.8f,b.y},{b.c.r/255.f*2.5f*k,b.c.g/255.f*2.5f*k,b.c.b/255.f*2.5f*k},b.r*2.2f+1); }
  if(MS.env==ENV_REACTOR&&LIGHTS.size()<16){ float k=0.5f+0.5f*sinf(TT*3.5f); AddLight({camTgt.x+3,1.6f,camTgt.z-2},{0.9f*k,0.1f*k,0.08f*k},7.f); }
  for(auto& t:TRACERS) if(t.life>0.05f&&LIGHTS.size()<16) AddLight({t.x1/16,0.7f,t.y1/16},{1.6f,1.2f,0.6f},3.f);
  // render
  BeginTextureMode(RT);
  ClearBackground({3,4,7,255});
  { const EnvLook& E0=EL(); DrawRectangleGradientV(0,0,VIEW_W*scale,VIEW_H*scale,{(unsigned char)(E0.fog.r/2),(unsigned char)(E0.fog.g/2),(unsigned char)(E0.fog.b/2),255},{2,3,6,255}); }
  { int W=VIEW_W*scale, H=VIEW_H*scale; for(int i=0;i<260;i++){ uint32_t h=Hash(i*7+1,i*13+5); float sx=fmodf((h%4000)/4000.f*W*2+camYaw*W*0.3f,(float)W*2)-W*0.5f, sy=fmodf(((h>>12)%3000)/3000.f*H*1.5f+camPitch*H*0.4f,(float)H*1.5f)-H*0.25f;
      unsigned char b=(unsigned char)(70+h%150*(0.7f+0.3f*sinf(TT*1.3f+i))); DrawRectangle((int)sx,(int)sy,scale>2?2:1,scale>2?2:1,{b,b,(unsigned char)std::min(255,b+30),255}); } }
  BeginMode3D(CAM);
  BeginShaderMode(SH); rlDisableBackfaceCulling();
  Vector3 sun{-0.35f,-1.f,-0.45f}; float sl=sqrtf(sun.x*sun.x+sun.y*sun.y+sun.z*sun.z); sun={sun.x/sl,sun.y/sl,sun.z/sl};
  const EnvLook& E=EL();
  Vector3 amb= MS.lights? E.amb : Vector3{E.amb.x*0.4f,E.amb.y*0.4f,E.amb.z*0.45f};
  { Vector2 sr{(float)VIEW_W*0.5f,(float)VIEW_H*0.5f}; SetShaderValue(SH,locSnap,&sr,SHADER_UNIFORM_VEC2);
    Vector3 fc{E.fog.r/255.f,E.fog.g/255.f,E.fog.b/255.f}; SetShaderValue(SH,locFog,&fc,SHADER_UNIFORM_VEC3);
    Vector2 fr{E.fogNear+camDist-9,E.fogFar+camDist-9}; SetShaderValue(SH,locFogR,&fr,SHADER_UNIFORM_VEC2); }
  SetShaderValue(SH,locSun,&sun,SHADER_UNIFORM_VEC3); SetShaderValue(SH,locAmb,&amb,SHADER_UNIFORM_VEC3);
  int n=(int)LIGHTS.size(); SetShaderValue(SH,locN,&n,SHADER_UNIFORM_INT);
  { float lp[48]={},lc[48]={},lr[16]={}; for(int i=0;i<n;i++){ lp[i*3]=LIGHTS[i].p.x; lp[i*3+1]=LIGHTS[i].p.y; lp[i*3+2]=LIGHTS[i].p.z; lc[i*3]=LIGHTS[i].c.x; lc[i*3+1]=LIGHTS[i].c.y; lc[i*3+2]=LIGHTS[i].c.z; lr[i]=LIGHTS[i].r; }
    SetShaderValueV(SH,locLP,lp,SHADER_UNIFORM_VEC3,16); SetShaderValueV(SH,locLC,lc,SHADER_UNIFORM_VEC3,16); SetShaderValueV(SH,locLR,lr,SHADER_UNIFORM_FLOAT,16); }
  SetShaderValue(SH,locCam,&CAM.position,SHADER_UNIFORM_VEC3);
  // unit animation state
  for(size_t i=0;i<U.size();i++){ Unit& u=U[i]; if(!u.alive) continue; float mx=u.x-u.dx, mz=u.y-u.dy;
    bool moving=fabsf(mx)+fabsf(mz)>0.02f; float want=UYAW[i];
    if(moving) want=atan2f(mx,mz);
    else if(i==0&&hx>=0&&(hx!=u.x||hy!=u.y)) want=atan2f(hx-u.x+0.f,hy-u.y+0.f);
    else if(i>0&&u.aware&&u.team==1) want=atan2f(U[0].dx-u.dx,U[0].dy-u.dy);
    float d=want-UYAW[i]; while(d>PI) d-=2*PI; while(d<-PI) d+=2*PI; UYAW[i]+=d*std::min(1.f,dt*10);
    if(moving) UWALK[i]+=dt*14; else UWALK[i]*=0.85f; }
  for(PASS=0;PASS<3;PASS++){
    float em= PASS==K_EMIT?1.0f:0.f; rlDrawRenderBatchActive(); SetShaderValue(SH,locEmit,&em,SHADER_UNIFORM_FLOAT);
    if(PASS==K_TRANS){ rlDrawRenderBatchActive(); rlDisableDepthMask(); }
    for(int y=y0;y<=y1;y++) for(int x=x0;x<=x1;x++){ const Cell& c=At(x,y); if(!c.seen||c.t==T_SPACE) continue;
      if(c.vis){ float d=sqrtf((float)((x-p.x)*(x-p.x)+(y-p.y)*(y-p.y)))/std::max(1.f,R); curVis=std::max(0.45f,1-0.45f*powf(d,1.6f)); } else curVis=0.28f;
      DrawTile(x,y); DrawProp(x,y); DrawHazards(x,y); }
    curVis=1;
    // breaches
    for(auto& br:BREACHES) if(At(br.x,br.y).seen&&fmodf(TT,0.6f)<0.3f) Box(br.x+0.5f,0.7f,br.y+0.5f,1.05f,1.4f,1.05f,{255,40,30,60},K_TRANS);
    // targeting area + hover + path
    if(tgtOn) for(int y=y0;y<=y1;y++) for(int x=x0;x<=x1;x++) if(At(x,y).vis&&Dist(x,y,p.x,p.y)<=tgtRange&&!Opaque(x,y)) Box(x+0.5f,0.012f,y+0.5f,0.94f,0.01f,0.94f,{255,140,60,50},K_TRANS);
    for(size_t i=0;i<path.size();i++) Box(path[i].first+0.5f,0.05f,path[i].second+0.5f,0.14f,0.04f,0.14f,pathOk[i]?Color{90,230,120,255}:Color{230,60,50,255},K_EMIT);
    if(showHover&&hx>=0){ Color hc= tgtOn?Color{255,150,60,255}:Color{220,224,235,255}; float b=0.48f;
      Box(hx+0.5f,0.02f,hy+0.5f-b,1,0.02f,0.04f,hc,K_EMIT); Box(hx+0.5f,0.02f,hy+0.5f+b,1,0.02f,0.04f,hc,K_EMIT); Box(hx+0.5f-b,0.02f,hy+0.5f,0.04f,0.02f,1,hc,K_EMIT); Box(hx+0.5f+b,0.02f,hy+0.5f,0.04f,0.02f,1,hc,K_EMIT); }
    // units
    for(size_t i=0;i<U.size();i++){ Unit& u=U[i]; if(!u.alive) continue; bool vis=At(u.x,u.y).vis||i==0;
      if(!vis){ int d=Dist(u.x,u.y,p.x,p.y); if(pc.scanT>0||(pc.perk[P_MURMUR_SIGHT]&&d<=8)){ if(PASS==K_EMIT&&fmodf(TT*2,1)<0.7f) DrawCubeWires({u.dx+0.5f,0.5f,u.dy+0.5f},0.6f,1,0.6f,{255,40,40,255}); } continue; }
      float sc= (u.boss?1.5f:1.f)*1.3f; bool fly= u.def>=0&&(ENEMIES[u.def].flags&EF_FLY);
      flashK= u.flash>0? std::min(1.f,u.flash*4):0;
      // shadow blob + team ring
      Box(u.dx+0.5f,0.006f,u.dy+0.5f,0.42f*sc,0.004f,0.42f*sc,{10,10,12,255});
      { Color rc= i==0? CLASSES[pc.cls].col : u.team==1? (u.aware?Color{230,60,50,255}:Color{130,60,50,255}) : u.team==2? Color{90,200,255,255}:Color{230,190,70,255};
        float r=0.43f, th=0.035f, cxu=u.dx+0.5f, czu=u.dy+0.5f;
        Box(cxu,0.012f,czu-r,r*2,0.008f,th,rc,K_EMIT); Box(cxu,0.012f,czu+r,r*2,0.008f,th,rc,K_EMIT); Box(cxu-r,0.012f,czu,th,0.008f,r*2,rc,K_EMIT); Box(cxu+r,0.012f,czu,th,0.008f,r*2,rc,K_EMIT); }
      Push(u.dx+0.5f,fly?0:0,u.dy+0.5f,UYAW[i]*RAD2DEG,sc,sc,sc);
      int look= i==0? RaceLook(pc.race) : (u.look>=0?u.look:EnemyLook(u.def));
      bool cloak= i==0&&pc.buff[B_CLOAK];
      int savedPass=PASS; if(cloak&&PASS!=K_TRANS){ Pop(); flashK=0; continue; }
      if(cloak) PASS=K_SOLID; // draw solids during the translucent pass, with alpha
      if(look>=0||u.def==E_HUNTER){
        Hum h= look>=0? HumFor(look,CLASSES[pc.cls].col) : HumFor(LK_CHASSIS,WHITE);
        if(u.def==E_HUNTER){ h.cloth={40,42,48,255}; h.skin={60,64,72,255}; h.pants={40,42,48,255}; h.eye={255,40,30,255}; h.blades=true; }
        WStat w=UnitWeapon(u); h.gun= !w.melee&&u.def!=E_HUNTER;
        if(i==0){ h.cyArm=pc.eq[EQ_CARM].id>=0; h.cyLeg=pc.eq[EQ_CLEG].id>=0; h.cyCore=pc.eq[EQ_CCORE].id>=0; h.cyEye=pc.eq[EQ_COPTIC].id>=0; }
        if(cloak){ h.cloth.a=h.skin.a=h.hair.a=h.pants.a=h.boots.a=h.armor.a=90; }
        DrawHum(h,UWALK[i],sinf(TT*2.2f+i),h.gun);
      } else DrawCreature(u.def,UWALK[i]);
      PASS=savedPass; Pop(); flashK=0;
      if(u.team==2&&i>0) Box(u.dx+0.5f,1.0f*sc,u.dy+0.5f,0.12f,0.04f,0.12f,{90,200,255,255},K_EMIT);
      if(i==0&&u.brace) Box(u.dx+0.5f,0.5f,u.dy+0.5f,1.0f,1.0f,1.0f,{150,160,180,120},K_TRANS);
    }
    // tracers and sparks
    for(auto& t:TRACERS){ if(PASS!=K_EMIT) break; float ax=t.x1/16, az=t.y1/16, bx=t.x2/16, bz=t.y2/16; float dx=bx-ax, dz=bz-az; float L=sqrtf(dx*dx+dz*dz); if(L<0.01f) continue;
      Push((ax+bx)/2,0.62f,(az+bz)/2,atan2f(dx,dz)*RAD2DEG); Box(0,0,0,0.03f,0.03f,L,Mx(t.c,WHITE,0.3f),K_EMIT); Pop(); }
    // explosions: fireball + shockwave ring
    for(auto& b:BLASTS){ float k=b.t/b.max, e=1-(1-k)*(1-k);
      if(PASS==K_EMIT&&k<0.45f){ Push(b.x,0.5f,b.y,k*200); Sph(0,0,0,b.r*0.55f*e+0.1f,3,7,Mx({255,240,200,255},b.c,k*2),K_EMIT); Pop(); }
      if(PASS==K_TRANS){ Color rc=b.c; rc.a=(unsigned char)(200*(1-k)); Frust(b.x,0.05f,b.y,b.r*e,b.r*e,b.r*e*0.92f,b.r*e*0.92f,0.06f,12,rc,K_TRANS);
        Color sc={60,58,56,(unsigned char)(150*(1-k))}; Sph(b.x,0.6f+k*1.0f,b.y,b.r*0.6f*e+0.2f,3,6,sc,K_TRANS); } }
    // muzzle flashes
    for(auto& t:TRACERS){ if(PASS!=K_EMIT||t.life<0.08f) break; float ax=t.x1/16, az=t.y1/16, dx=t.x2/16-ax, dz=t.y2/16-az; float L=sqrtf(dx*dx+dz*dz); if(L<0.01f) continue;
      Push(ax+dx/L*0.45f,0.65f,az+dz/L*0.45f,atan2f(dx,dz)*RAD2DEG); Frust(0,0,0,0.09f,0.09f,0,0,0.3f,4,{255,230,140,255},K_EMIT); Pop(); }
    // loot beams coloured by the best rarity inside (Rare and up)
    if(PASS==K_TRANS) for(auto& kv:LOOT){ int x=kv.first%MW, y=kv.first/MW; if(!InB(x,y)||!At(x,y).vis||kv.second.empty()) continue; int bt=0; for(auto& it:kv.second) if(it.id>=0) bt=std::max(bt,ITEMS[it.id].tier);
      if(bt<2) continue; Color tc=TierColor(bt); float pulse=0.6f+0.4f*sinf(TT*3+x); tc.a=(unsigned char)(60*pulse+(bt>=4?40:0)); Frust(x+0.5f,0,y+0.5f,0.18f,0.18f,0.05f,0.05f,2.2f+bt*0.3f,6,tc,K_TRANS); }
    // environment particles: snow, spores, embers, dust, steam
    if(PASS==K_EMIT||PASS==K_TRANS) EnvParticles(p.x,p.y,R);
    for(auto& q:PARTS){ float k=q.life/q.max; float s=std::max(0.03f,q.size/16.f*(1-k)*1.4f); Box(q.x/16,0.35f+sinf(k*PI)*0.5f,q.y/16,s,s,s,q.c,K_EMIT); }
    if(PASS==K_TRANS){ rlDrawRenderBatchActive(); rlEnableDepthMask(); }
  }
  rlDrawRenderBatchActive(); rlEnableBackfaceCulling();
  EndShaderMode();
  EndMode3D();
  EndTextureMode();
}

void R3D_DrawToScreen(Rectangle dst){ if(rtScale) DrawTexturePro(RT.texture,{0,0,(float)RT.texture.width,-(float)RT.texture.height},dst,{0,0},0,WHITE); }

Vector2 R3D_Project(Vector3 w,bool* onScreen){
  Vector2 s=GetWorldToScreenEx(w,CAM,VIEW_W*std::max(1,rtScale),VIEW_H*std::max(1,rtScale)); s.x/=std::max(1,rtScale); s.y/=std::max(1,rtScale);
  // reject points behind the camera
  Vector3 f{CAM.target.x-CAM.position.x,CAM.target.y-CAM.position.y,CAM.target.z-CAM.position.z}; Vector3 d{w.x-CAM.position.x,w.y-CAM.position.y,w.z-CAM.position.z};
  if(onScreen) *onScreen= (f.x*d.x+f.y*d.y+f.z*d.z)>0&&s.x>=0&&s.y>=0&&s.x<VIEW_W&&s.y<VIEW_H;
  return s;
}

// mouse -> tile: nearest of units, tall tiles (walls/doors/props) and the floor plane
bool R3D_Pick(Vector2 mv,int& tx,int& ty){
  if(!rtScale||mv.x<0||mv.y<0||mv.x>=VIEW_W||mv.y>=VIEW_H) return false;
  Ray r=GetScreenToWorldRayEx({mv.x*rtScale,mv.y*rtScale},CAM,VIEW_W*rtScale,VIEW_H*rtScale);
  float best=1e9f; int bx=-1,by=-1;
  if(r.direction.y<-0.0001f){ float t=-r.position.y/r.direction.y; float x=r.position.x+r.direction.x*t, z=r.position.z+r.direction.z*t; best=t; bx=(int)floorf(x); by=(int)floorf(z); }
  for(size_t i=1;i<U.size();i++){ Unit& u=U[i]; if(!u.alive||!At(u.x,u.y).vis) continue; float s=(u.boss?1.5f:1.f)*1.3f;
    RayCollision rc=GetRayCollisionBox(r,{{u.dx+0.2f,0,u.dy+0.2f},{u.dx+0.8f,1.0f*s,u.dy+0.8f}}); if(rc.hit&&rc.distance<best){ best=rc.distance; bx=u.x; by=u.y; } }
  int cx0=(int)camTgt.x, cz0=(int)camTgt.z;
  for(int y=std::max(0,cz0-14);y<=std::min(MH-1,cz0+14);y++) for(int x=std::max(0,cx0-14);x<=std::min(MW-1,cx0+14);x++){ const Cell& c=At(x,y); if(!c.seen) continue;
    float h=0; if(c.t==T_DOOR||c.t==T_DOOR_LOCKED||c.t==T_WINDOW||c.t==T_WINDOW_BROKEN||c.t==T_AIRLOCK||c.t==T_VENT||c.t==T_SHUTTER) h=Cut(x+0.5f,y+0.5f)?0.22f:1.2f; else if(c.p&&c.p!=PR_LOOT&&c.p!=PR_MINE&&c.p!=PR_CORPSE) h=0.6f;
    if(h<=0) continue; RayCollision rc=GetRayCollisionBox(r,{{(float)x,0,(float)y},{x+1.f,h,y+1.f}}); if(rc.hit&&rc.distance<best){ best=rc.distance; bx=x; by=y; } }
  if(bx<0||!InB(bx,by)) return false; tx=bx; ty=by; return true;
}

Image R3D_Snapshot(){ Image im=LoadImageFromTexture(RT.texture); ImageFlipVertical(&im); return im; }
float R3D_UnitTop(int i){ if(i<0||i>=(int)U.size()) return 1; Unit& u=U[i]; float s=(u.boss?1.5f:1.f)*1.3f; int look= i==0? RaceLook(pc.race) : (u.look>=0?u.look:EnemyLook(u.def));
  float h=1.05f; if(look>=0){ int map; Color a; bool m; LookInfo(look,&map,&a,&a,&a,&a,&a,&m); h= map==1?0.85f: map==2?0.8f: map==5||map==3?1.2f: map==8?1.35f:1.05f; } else if(u.def==E_WARDEN||u.def==E_PRIME) h=1.2f; else if(u.def==E_BROOD) h=1.2f; else if(u.def==E_TURRET||u.def==E_AUTOTURRET||u.def==E_DECOY) h=0.75f;
  return h*s; }
