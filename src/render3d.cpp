// VOIDHAUL - low-poly 3D renderer for missions.
// Same game state as the pixel view; only the presentation changes. Everything is built from raylib
// primitives (cubes, cylinders, low-ring spheres) drawn through one shader that gives:
//   * flat, faceted shading from screen-space derivatives (the classic low-poly look)
//   * a sun + up to 16 point lights (player lamp, fires, screens, the core, muzzle flashes)
//   * fog of war baked into vertex colours per tile (seen / visible / distance falloff)
// The scene is drawn in three passes: opaque, emissive (screens, eyes, fire) and translucent (gas, smoke, glass).
#include "core.h"
#include "rlgl.h"
#include "raymath.h"

static bool on3d=false, ready=false;
static Shader SH; static int locSun,locAmb,locN,locLP,locLC,locLR,locEmit,locCam,locSnap,locFog,locFogR;
static RenderTexture2D RT{}; static int rtScale=0; constexpr int PS1_RES=3;
static Camera3D CAM{}; static float camYaw=0.6f, camYawT=0.6f, camDist=9.f, camPitch=0.92f; static Vector3 camTgt{0,0,0};
static int PASS=0; enum{K_SOLID,K_EMIT,K_TRANS};
static vector<float> UYAW, UWALK; static float DOORA[MW*MH];
static float TT=0;

bool (*R3D_PropHook)(int x,int y,int pass)=nullptr; bool (*R3D_UnitHook)(int unit,int pass)=nullptr; void (*R3D_SceneHook)(int pass)=nullptr;
bool R3D_On(){ return on3d; }
void R3D_Set(bool v){ on3d=v; }

static const char* VS=R"(#version 330
in vec3 vertexPosition; in vec2 vertexTexCoord; in vec3 vertexNormal; in vec4 vertexColor;
uniform mat4 mvp; uniform vec2 snapRes;
out vec3 fragPos; out vec4 fragColor; out vec3 fragNrm;
void main(){ fragPos=vertexPosition; fragColor=vertexColor; fragNrm=vertexNormal; vec4 p=mvp*vec4(vertexPosition,1.0);
  // optional vertex snapping (snapRes.x<=0 disables it)
  if(p.w>0.0&&snapRes.x>0.0){ p.xy=floor(p.xy/p.w*snapRes+0.5)/snapRes*p.w; }
  gl_Position=p; })";
static const char* FS=R"(#version 330
in vec3 fragPos; in vec4 fragColor; in vec3 fragNrm;
uniform vec3 sunDir; uniform vec3 ambient; uniform int nLights;
uniform vec3 lightPos[16]; uniform vec3 lightCol[16]; uniform float lightRad[16];
uniform float emissive; uniform vec3 camPos; uniform vec3 fogCol; uniform vec2 fogRange;
out vec4 finalColor;
const float BAYER[16]=float[16](0.,8.,2.,10.,12.,4.,14.,6.,3.,11.,1.,9.,15.,7.,13.,5.);
void main(){
  // smooth shading where the geometry supplies normals; faceted fallback where it doesn't
  vec3 n; float ln=length(fragNrm);
  if(ln>0.5) n=fragNrm/ln; else n=normalize(cross(dFdx(fragPos),dFdy(fragPos)));
  vec3 V=normalize(camPos-fragPos);
  if(dot(n,V)<0.0) n=-n;
  vec3 L=ambient+max(dot(n,-sunDir),0.0)*vec3(0.30,0.31,0.38)+max(n.y,0.0)*0.06;
  for(int i=0;i<16;i++){ if(i>=nLights) break; vec3 d=lightPos[i]-fragPos; float dist=length(d);
    float a=clamp(1.0-dist/lightRad[i],0.0,1.0); a*=a; L+=lightCol[i]*a*(0.25+0.75*max(dot(n,d/max(dist,0.001)),0.0)); }
  vec3 c=fragColor.rgb*(L+vec3(emissive));
  vec3 H=normalize(V-sunDir); c+=vec3(0.10,0.11,0.13)*pow(max(dot(n,H),0.0),24.0)*(1.0-emissive);
  c+=fragColor.rgb*0.10*pow(1.0-max(dot(n,V),0.0),3.0)*(1.0-emissive);
  float f=clamp((length(camPos-fragPos)-fogRange.x)/(fogRange.y-fogRange.x),0.0,0.8);
  c=mix(c,fogCol,f*(1.0-emissive*0.6));
  ivec2 q=ivec2(mod(gl_FragCoord.xy,4.0)); float b=BAYER[q.y*4+q.x]/16.0-0.47;
  c=floor(clamp(c,0.0,1.0)*63.0+b+0.5)/63.0;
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
// ---- smooth / bevelled primitives. Every vertex carries a normal; rlNormal3f(0,0,0) means "faceted" to the shader.
static inline void V3(float x,float y,float z){ rlVertex3f(x,y,z); }
static inline void N3(float x,float y,float z){ rlNormal3f(x,y,z); }
// bevelled box: 6 inset faces + 12 chamfer strips (averaged normals) + 8 corner triangles
static int flatK=0; // per-tile counter of thin floor-level layers (reset in DrawTile)
static inline float FlatLift(float y,float h){ if(h<=0.04f&&y>-0.03f&&y<0.06f){ float d=0.0016f*(float)std::min(flatK,24); flatK++; return d; } return 0.f; }
static void Box(float x,float y,float z,float w,float h,float l,Color c,int k=K_SOLID){
  if(k!=PASS) return; if(h<=0.04f){ Vector3 o=Vector3Transform({x,y,z},rlGetMatrixTransform()); y+=FlatLift(o.y,h); } Color cc=F(c);
  float hx=w/2, hy=h/2, hz=l/2, m=std::min(w,std::min(h,l));
  float bv= m<0.035f? 0.f : std::min(0.045f,m*0.16f);
  if(bv<=0){ rlCheckRenderBatchLimit(36); rlBegin(RL_TRIANGLES); rlColor4ub(cc.r,cc.g,cc.b,cc.a);
    auto q=[&](float nx,float ny,float nz,Vector3 a,Vector3 b2,Vector3 c2,Vector3 d){ N3(nx,ny,nz); V3(a.x,a.y,a.z); V3(b2.x,b2.y,b2.z); V3(c2.x,c2.y,c2.z); V3(a.x,a.y,a.z); V3(c2.x,c2.y,c2.z); V3(d.x,d.y,d.z); };
    float x0=x-hx,x1=x+hx,y0=y-hy,y1=y+hy,z0=z-hz,z1=z+hz;
    q(0,1,0,{x0,y1,z0},{x0,y1,z1},{x1,y1,z1},{x1,y1,z0}); q(0,-1,0,{x0,y0,z0},{x1,y0,z0},{x1,y0,z1},{x0,y0,z1});
    q(1,0,0,{x1,y0,z0},{x1,y1,z0},{x1,y1,z1},{x1,y0,z1}); q(-1,0,0,{x0,y0,z0},{x0,y0,z1},{x0,y1,z1},{x0,y1,z0});
    q(0,0,1,{x0,y0,z1},{x1,y0,z1},{x1,y1,z1},{x0,y1,z1}); q(0,0,-1,{x0,y0,z0},{x0,y1,z0},{x1,y1,z0},{x1,y0,z0});
    rlEnd(); rlNormal3f(0,0,0); return; }
  rlCheckRenderBatchLimit(26*6); rlBegin(RL_TRIANGLES); rlColor4ub(cc.r,cc.g,cc.b,cc.a);
  // corner point for sign vector (sx,sy,sz) offset along axes where the flag says "inset"
  auto P=[&](int sx,int sy,int sz,int ix,int iy,int iz)->Vector3{ return { x+sx*(hx-(ix?bv:0)), y+sy*(hy-(iy?bv:0)), z+sz*(hz-(iz?bv:0)) }; };
  auto tri=[&](Vector3 a,Vector3 b2,Vector3 c2,float nx,float ny,float nz){ N3(nx,ny,nz); V3(a.x,a.y,a.z); V3(b2.x,b2.y,b2.z); V3(c2.x,c2.y,c2.z); };
  auto quad=[&](Vector3 a,Vector3 b2,Vector3 c2,Vector3 d,float nx,float ny,float nz){ tri(a,b2,c2,nx,ny,nz); tri(a,c2,d,nx,ny,nz); };
  // faces (axis a = 0 x,1 y,2 z ; sign sg)
  for(int ax=0;ax<3;ax++) for(int sg=-1;sg<=1;sg+=2){
    Vector3 v[4]; int i=0;
    for(int u=-1;u<=1;u+=2) for(int w2=-1;w2<=1;w2+=2){ int sx,sy,sz; if(ax==0){ sx=sg; sy=u; sz=w2; } else if(ax==1){ sx=u; sy=sg; sz=w2; } else { sx=u; sy=w2; sz=sg; }
      v[i++]=P(sx,sy,sz, ax!=0, ax!=1, ax!=2); }
    float nx=ax==0?(float)sg:0, ny=ax==1?(float)sg:0, nz=ax==2?(float)sg:0;
    quad(v[0],v[1],v[3],v[2],nx,ny,nz); }
  // chamfer strips along the 12 edges
  for(int ax=0;ax<3;ax++) for(int s1=-1;s1<=1;s1+=2) for(int s2=-1;s2<=1;s2+=2){
    // edge runs along axis ax; the two other axes have signs s1,s2
    int A=(ax+1)%3, B=(ax+2)%3; Vector3 v[4]; int i=0;
    for(int e=-1;e<=1;e+=2){ int sg[3]; sg[ax]=e; sg[A]=s1; sg[B]=s2;
      int inA[3]={1,1,1}; inA[A]=0; inA[ax]=1; inA[B]=1; // on face A: inset along ax and B
      int inB[3]={1,1,1}; inB[B]=0; inB[ax]=1; inB[A]=1;
      v[i++]=P(sg[0],sg[1],sg[2],inA[0],inA[1],inA[2]); v[i++]=P(sg[0],sg[1],sg[2],inB[0],inB[1],inB[2]); }
    float n[3]={0,0,0}; n[A]=(float)s1; n[B]=(float)s2;
    quad(v[0],v[1],v[3],v[2],n[0],n[1],n[2]); }
  // corners
  for(int sx=-1;sx<=1;sx+=2) for(int sy=-1;sy<=1;sy+=2) for(int sz=-1;sz<=1;sz+=2)
    tri(P(sx,sy,sz,0,1,1),P(sx,sy,sz,1,0,1),P(sx,sy,sz,1,1,0),(float)sx,(float)sy,(float)sz);
  rlEnd(); rlNormal3f(0,0,0);
}
// smooth frustum/cylinder ring mesh: n sides, elliptical sections bottom->top, optional shear; smooth side normals
static void Frust(float x,float y,float z,float rxB,float rzB,float rxT,float rzT,float h,int n,Color c,int k=K_SOLID,float topDX=0,float topDZ=0){
  if(k!=PASS) return; { float wy=y; if(h<=0.03f){ Vector3 o=Vector3Transform({x,y,z},rlGetMatrixTransform()); wy=o.y; } if(h<=0.03f&&wy>-0.03f&&wy<0.06f) y+=FlatLift(wy,h); } Color cc=F(c);
  bool boxy=n<=4; if(!boxy) n=std::min(28,n*2+2); n=std::max(3,n); rlCheckRenderBatchLimit(n*12);
  rlBegin(RL_TRIANGLES); rlColor4ub(cc.r,cc.g,cc.b,cc.a);
  float a0=PI/n; float slope=( (rxB+rzB)-(rxT+rzT) )*0.5f/std::max(0.0001f,h);
  for(int i=0;i<n;i++){ float a=a0+i*2*PI/n, b=a0+(i+1)*2*PI/n;
    float ca=cosf(a),sa=sinf(a),cb=cosf(b),sb=sinf(b);
    float b0x=x+ca*rxB, b0z=z+sa*rzB, b1x=x+cb*rxB, b1z=z+sb*rzB;
    float t0x=x+topDX+ca*rxT, t0z=z+topDZ+sa*rzT, t1x=x+topDX+cb*rxT, t1z=z+topDZ+sb*rzT;
    if(boxy){ float am=(a+b)/2; N3(cosf(am),slope,sinf(am)); V3(b0x,y,b0z); V3(t0x,y+h,t0z); V3(t1x,y+h,t1z); V3(b0x,y,b0z); V3(t1x,y+h,t1z); V3(b1x,y,b1z); }
    else { N3(ca,slope,sa); V3(b0x,y,b0z); N3(ca,slope,sa); V3(t0x,y+h,t0z); N3(cb,slope,sb); V3(t1x,y+h,t1z);
           N3(ca,slope,sa); V3(b0x,y,b0z); N3(cb,slope,sb); V3(t1x,y+h,t1z); N3(cb,slope,sb); V3(b1x,y,b1z); }
    N3(0,-1,0); V3(x,y,z); V3(b1x,y,b1z); V3(b0x,y,b0z);
    if(rxT>0.0001f||rzT>0.0001f){ N3(0,1,0); V3(x+topDX,y+h,z+topDZ); V3(t0x,y+h,t0z); V3(t1x,y+h,t1z); } }
  rlEnd(); rlNormal3f(0,0,0);
}
static void Cyl(float x,float y,float z,float rt,float rb,float h,int sl,Color c,int k=K_SOLID){ if(k!=PASS) return; Frust(x,y,z,rb,rb,rt,rt,h,std::max(sl,5),c,k); }
// UV sphere with smooth normals; ring/slice counts are raised so silhouettes read round
static void Sph(float x,float y,float z,float r,int rings,int sl,Color c,int k=K_SOLID){
  if(k!=PASS) return; Color cc=F(c); int R=std::min(16,std::max(6,rings*2)), S=std::min(24,std::max(10,sl*2));
  rlCheckRenderBatchLimit(R*S*6); rlBegin(RL_TRIANGLES); rlColor4ub(cc.r,cc.g,cc.b,cc.a);
  for(int i=0;i<R;i++){ float p0=PI*i/R-PI/2, p1=PI*(i+1)/R-PI/2;
    for(int j=0;j<S;j++){ float t0=2*PI*j/S, t1=2*PI*(j+1)/S;
      Vector3 a{cosf(p0)*cosf(t0),sinf(p0),cosf(p0)*sinf(t0)}, b2{cosf(p1)*cosf(t0),sinf(p1),cosf(p1)*sinf(t0)}, c2{cosf(p1)*cosf(t1),sinf(p1),cosf(p1)*sinf(t1)}, d{cosf(p0)*cosf(t1),sinf(p0),cosf(p0)*sinf(t1)};
      auto v=[&](Vector3 q){ N3(q.x,q.y,q.z); V3(x+q.x*r,y+q.y*r,z+q.z*r); };
      v(a); v(c2); v(b2); v(a); v(d); v(c2); } }
  rlEnd(); rlNormal3f(0,0,0);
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
  // Undertier: wet black asphalt, grimy violet-grey concrete, neon pink stripe, magenta night haze
  /*hull*/    {{36,38,48,255},{46,40,52,255},{66,60,72,255},{56,60,70,255},{92,84,104,255},{255,60,170,255},{210,170,255,255},{0.22f,0.21f,0.32f},{0.26f,0.24f,0.36f},{20,8,28,255},8,20},
  // Spire Tier: white marble, pale jade, gold trim, cold clean light
  /*cryo*/    {{206,208,204,255},{158,204,184,255},{222,224,218,255},{196,216,206,255},{204,168,84,255},{80,196,156,255},{226,242,255,255},{0.50f,0.53f,0.58f},{0.40f,0.42f,0.48f},{58,72,82,255},9,22},
  // Overgrowth: moss-stained Imperial concrete, violet-green bioluminescence
  /*bio*/     {{62,66,58,255},{50,78,54,255},{100,100,90,255},{84,92,80,255},{124,120,104,255},{180,100,255,255},{190,160,255,255},{0.18f,0.22f,0.24f},{0.22f,0.26f,0.26f},{14,10,26,255},7,19},
  // Exile Ark: rust plating, brass, firelight
  /*foundry*/ {{78,60,48,255},{96,64,42,255},{96,72,58,255},{78,76,74,255},{150,118,74,255},{226,176,60,255},{255,168,90,255},{0.32f,0.22f,0.18f},{0.40f,0.26f,0.18f},{30,12,8,255},8,20},
  // The Pale: ash-white dust, bleached walls, sickly yellow light
  /*scrap*/   {{164,158,140,255},{140,134,112,255},{170,164,146,255},{144,142,126,255},{112,104,84,255},{230,216,70,255},{255,238,140,255},{0.44f,0.42f,0.28f},{0.40f,0.38f,0.24f},{92,88,56,255},7,19},
  // Essence Well: dark slate, violet and blue glow
  /*reactor*/ {{40,38,56,255},{46,50,80,255},{58,54,82,255},{50,52,76,255},{140,120,196,255},{170,90,255,255},{150,140,255,255},{0.18f,0.16f,0.30f},{0.22f,0.18f,0.34f},{18,8,34,255},8,20}};
static const EnvLook& EL(){ return ENVL[std::max(0,std::min(ENV_COUNT-1,MS.env))]; }
// ---------------------------------------------------------------- room themes
// Cell.rt picks a floor material + wall dressing per room; colours are tinted toward the environment palette.
static const int FDX[4]={1,-1,0,0}, FDZ[4]={0,0,1,-1};
static float NearD=0;                        // distance of the tile being drawn from the camera target (detail LOD)
static bool Near(float r=10.5f){ return NearD<r; }
static bool WallAt(int x,int y){ return InB(x,y)&&WallLike(At(x,y).t); }
static bool IsDoorT(int t){ return t==T_DOOR||t==T_DOOR_OPEN||t==T_DOOR_LOCKED; }
static int ThemeOf(int x,int y){
  if(!InB(x,y)) return RT_HALL; const Cell& c=At(x,y); if(c.rt<RT_COUNT&&(c.rt||!WallLike(c.t))) return c.rt<RT_COUNT?c.rt:RT_HALL;
  for(int k=0;k<4;k++){ int nx=x+FDX[k], ny=y+FDZ[k]; if(InB(nx,ny)&&!WallLike(At(nx,ny).t)&&At(nx,ny).rt&&At(nx,ny).rt<RT_COUNT) return At(nx,ny).rt; }
  return RT_HALL; }
// how strongly the environment palette overrides the room-theme colours (keeps every env recognisable)
static const float ENVPULL[ENV_COUNT]={0.6f,0.6f,0.62f,0.45f,0.6f,0.55f};
static float EnvPull(){ return ENVPULL[std::max(0,std::min(ENV_COUNT-1,MS.env))]; }
static Color ThemeWall0(int th,const EnvLook& E);
static Color ThemeWall(int th,const EnvLook& E){ Color c=ThemeWall0(th,E); return th==RT_HALL? c : Mx(c,E.wall,EnvPull()); }
static Color ThemeWall0(int th,const EnvLook& E){
  switch(th){
    case RT_QUARTERS: return Mx(E.wall,{112,92,74,255},0.35f);  case RT_MESS:   return Mx(E.wall,{140,132,116,255},0.3f);
    case RT_CARGO:    return Mx(E.wall,{96,92,72,255},0.3f);    case RT_MEDBAY: return Mx(E.wall,{196,204,214,255},0.6f);
    case RT_LAB:      return Mx(E.wall,{176,186,194,255},0.5f); case RT_ENGINE: return Dk(E.wall,0.72f);
    case RT_BRIDGE:   return Mx(E.wall,{34,38,52,255},0.6f);    case RT_ARMORY: return Mx(E.wall,{92,72,72,255},0.3f);
    case RT_HYDRO:    return Mx(E.wall,{70,96,80,255},0.45f);   default: return E.wall; } }
static Color Accent(int th){
  static const Color A[RT_COUNT]={{0,0,0,255},{214,150,84,255},{224,96,64,255},{226,184,44,255},{70,150,240,255},{90,220,230,255},{255,128,40,255},{90,170,255,255},{210,44,38,255},{130,230,90,255}};
  return th==RT_HALL? EL().stripe : A[th]; }
// pipe running along local +z from the given point (after yaw); n-sided prism keeps the faceted look
static void PipeA(float x,float y,float z,float yaw,float len,float r,Color c,int k=K_SOLID,int n=6){ if(k!=PASS) return; Push(x,y,z,yaw); Rot(90,1,0,0); Frust(0,0,0,r,r,r,r,len,n,c,k); Pop(); }
// disc facing local +z (gauges, valve wheels, fans)
static void DiscZ(float x,float y,float z,float r,float th,int sl,Color c,int k=K_SOLID){ if(k!=PASS) return; Push(x,y,z); Rot(90,1,0,0); Cyl(0,0,0,r,r,th,sl,c,k); Pop(); }
// yaw that turns a prop's local +z away from an adjacent wall
static float FaceYaw(int x,int y,bool* wall=nullptr){
  static const int DX[4]={0,0,1,-1}, DZ[4]={-1,1,0,0}; static const float YW[4]={0,180,-90,90};
  int s=Hash(x,y)%4;
  for(int i=0;i<4;i++){ int k=(i+s)%4; if(WallAt(x+DX[k],y+DZ[k])){ if(wall) *wall=true; return YW[k]; } }
  if(wall) *wall=false;
  // free-standing: line up with identical neighbours (shelf rows, planter troughs, bench lines)
  int p=At(x,y).p; auto same=[&](int nx,int ny){ return InB(nx,ny)&&At(nx,ny).p==p; };
  if(same(x-1,y)||same(x+1,y)) return (Hash(x/4,y+1)%2)?0.f:180.f;
  if(same(x,y-1)||same(x,y+1)) return (Hash(x+1,y/4)%2)?90.f:-90.f; return (float)((Hash(x+3,y)%4)*90); }
static float Blink(float rate,float ph,float duty=0.5f){ return fmodf(TT*rate+ph,1.f)<duty?1.f:0.f; }

static Color FloorCol(const Cell& c,int x,int y){
  float n=Hf(x,y)*0.08f-0.04f; const EnvLook& E=EL(); Color b=E.floor;
  if(c.t==T_GRATE) b={40,42,48,255}; if(c.var>=94&&c.t==T_FLOOR) b=E.floor2;
  if(c.t==T_FLOOR) switch(c.rt){
    case RT_QUARTERS: b=Mx(b,{104,82,62,255},0.4f); break;   case RT_CARGO:  b=Mx(b,{86,86,80,255},0.3f); break;
    case RT_MEDBAY:   b=Mx({188,196,204,255},b,0.25f); break; case RT_LAB:    b=Mx({160,170,178,255},b,0.3f); break;
    case RT_ENGINE:   b={34,32,34,255}; break;                case RT_BRIDGE: b=Mx({28,32,42,255},b,0.2f); break;
    case RT_ARMORY:   b=Mx(b,{82,72,72,255},0.35f); break;    case RT_HYDRO:  b=Mx(b,{56,78,64,255},0.5f); break;
    case RT_MESS:     b=Mx(b,{120,118,110,255},0.3f); break; default: break; }
  if(c.t==T_FLOOR&&c.rt!=RT_HALL) b=Mx(b,E.floor,EnvPull());
  switch(MS.env){
    case ENV_HULL:    if(Hash(x*3,y*7)%4==0) b=Dk(b,0.78f); break;                               // wet patches
    case ENV_CRYO:    if(Hash(x*3,y*7)%6==0) b=Mx(b,E.floor2,0.7f); break;                         // jade slabs
    case ENV_BIO:     if(Hash(x*3,y*7)%4==0) b=Mx(b,{46,84,46,255},0.6f); break;                  // moss
    case ENV_FOUNDRY: if(Hash(x*5,y)%4==0) b=Mx(b,{116,66,36,255},0.4f); else if(Hash(x*5,y)%4==1) b=Mx(b,{84,84,82,255},0.4f); break; // patched plates
    case ENV_SCRAP:   if(Hash(x*5,y)%3==0) b=Mx(b,{196,190,170,255},0.5f); break;                 // ash drifts
    case ENV_REACTOR: if(Hash(x*5,y)%5==0) b=Mx(b,{60,50,96,255},0.5f); break;
  }
  if(c.t==T_RUBBLE) b={64,60,56,255};
  if((x+y)%2) n+=0.025f;
  return Dk(b,1+n);
}
// per-environment set dressing on top of full-height walls (EnvWall is defined after the dressing helpers)
static void EnvWall(int x,int y,float cx,float cz,float H);

// ---- wall faces: dressing on the side of a wall that looks into a room. Local frame: x along the face
// (-0.5..0.5), y up, z out of the wall (face plane at z=0).
static void HazardBand(float y,float z,float h,float w=1.0f,int n=6){ float s=w/n; for(int i=0;i<n;i++) Box(-w/2+s*(i+0.5f),y,z,s,h,0.02f,i%2?Color{30,30,30,255}:Color{220,180,40,255}); }
static void Screen(float x,float y,float z,float w,float h,Color sc,uint32_t hs,bool live=true){
  Box(x,y,z,w+0.05f,h+0.05f,0.04f,{34,36,42,255});
  if(!live){ Box(x,y,z+0.022f,w,h,0.01f,{14,16,20,255}); return; }
  Box(x,y,z+0.022f,w,h,0.01f,Dk(sc,0.45f),K_EMIT);
  int rows=std::max(2,(int)(h/0.05f)); for(int r=0;r<rows;r++){ float lw=w*(0.3f+((hs>>(r*3))%6)*0.1f); if(lw>w*0.9f) lw=w*0.9f;
    Box(x-w/2+0.03f+lw/2,y+h/2-0.03f-r*(h-0.04f)/rows,z+0.03f,lw,0.018f,0.01f,(r==(int)(TT*2+hs)%rows)?Mx(sc,WHITE,0.5f):sc,K_EMIT); }
}
// ---------------------------------------------------------------- environment dressing (lore v2)
// Shared pieces: abstract script strokes, neon boards, paper lanterns, banners, cages, wards, script rings.
static const Color GOLDT={214,176,84,255}, JADE={150,204,178,255}, MARBLE={232,233,228,255};
static int EnvIx(){ return std::max(0,std::min(ENV_COUNT-1,MS.env)); }
// a column of abstract brush-stroke glyphs filling a w x h box on a face (local x/y at depth z, facing +z)
static void Glyphs(float x,float y,float z,float w,float h,uint32_t s,Color c,int k){
  int rows=std::max(1,(int)(h/std::max(0.05f,w*0.95f)+0.5f)); float rh=h/rows, sw=std::max(0.016f,w*0.11f);
  for(int r=0;r<rows;r++){ uint32_t q=Hash(s*7+r*13+1,r*7+3); float cy=y+h/2-rh*(r+0.5f); int n=2+q%3;
    for(int i=0;i<n;i++){ uint32_t g=(q>>(i*5+2))&31; float o=(float)((g>>3)%3)-1.f;
      switch(g%5){
        case 0: Box(x,cy+o*rh*0.28f,z,w*0.8f,sw,0.008f,c,k); break;
        case 1: Box(x+o*w*0.28f,cy,z,sw,rh*0.72f,0.008f,c,k); break;
        case 2: Push(x+o*w*0.12f,cy,z,0); Rot(((g>>3)&1)?35.f:-35.f,0,0,1); Box(0,0,0,sw,rh*0.75f,0.008f,c,k); Pop(); break;
        case 3: Box(x+(((g>>3)&1)?0.26f:-0.26f)*w,cy+rh*0.22f,z,sw*1.5f,sw*1.5f,0.008f,c,k); break;
        default: Box(x,cy-rh*0.3f,z,w*0.6f,sw,0.008f,c,k); Box(x-w*0.28f,cy,z,sw,rh*0.62f,0.008f,c,k); break; } } }
}
static Color NeonCol(uint32_t s){ return (s%2)? Color{255,64,176,255} : Color{50,226,255,255}; }
static float NeonOn(uint32_t s){ if(s%5) return 1.f; float f=fmodf(TT*1.7f+(s%97)*0.13f,3.1f); return (f<0.08f||(f>0.3f&&f<0.36f))?0.2f:1.f; }
// neon sign board (face frame); twoSided draws tubes and glyphs on both faces (for signs that stick out of a wall)
static void NeonBoard(float x,float y,float z,float w,float h,uint32_t s,bool twoSided=false){
  Color nc=NeonCol(s>>3); float on=NeonOn(s); Color tube= on>0.5f? nc : Dk(nc,0.3f), gl= on>0.5f? Mx(nc,WHITE,0.5f) : Dk(nc,0.25f);
  Box(x,y,z,w+0.05f,h+0.05f,0.04f,{16,14,22,255});
  for(int side=0;side<(twoSided?2:1);side++){ float zf= side? -1.f:1.f, zz=z+zf*0.024f;
    Box(x,y+h/2,zz,w,0.022f,0.012f,tube,K_EMIT); Box(x,y-h/2,zz,w,0.022f,0.012f,tube,K_EMIT);
    Box(x-w/2,y,zz,0.022f,h,0.012f,tube,K_EMIT); Box(x+w/2,y,zz,0.022f,h,0.012f,tube,K_EMIT);
    Glyphs(x,y,zz+zf*0.003f,w*0.6f,h*0.82f,s,gl,K_EMIT); }
}
static void Lantern(float x,float y,float z,float s,uint32_t hs){
  float sway=sinf(TT*1.3f+(hs%50))*5.f;
  Push(x,y,z); Rot(sway,0,0,1);
  Box(0,-0.05f*s,0,0.008f,0.1f*s,0.008f,{20,18,18,255});
  Cyl(0,-0.13f*s,0,0.035f*s,0.045f*s,0.03f*s,6,{34,24,20,255});
  Push(0,-0.235f*s,0,0,1,1.25f,1); Sph(0,0,0,0.095f*s,3,6,(hs%7==0)?Color{255,160,50,255}:Color{240,48,34,255},K_EMIT); Pop();
  Cyl(0,-0.37f*s,0,0.045f*s,0.035f*s,0.03f*s,6,{34,24,20,255});
  Box(0,-0.42f*s,0,0.014f,0.08f*s,0.014f,{240,190,60,255});
  Pop();
}
// sagging cable along the face's x axis
static void Droop(float x0,float x1,float y,float z,float sag,float r,Color c){
  const int n=6;
  for(int i=0;i<n;i++){ float u0=(float)i/n,u1=(float)(i+1)/n; float ya=y-sag*4*u0*(1-u0), yb=y-sag*4*u1*(1-u1);
    float dx=(x1-x0)/n, dy=yb-ya; Push(x0+(u0+u1)/2*(x1-x0),(ya+yb)/2,z,0); Rot(atan2f(dy,dx)*RAD2DEG,0,0,1); Box(0,0,0,sqrtf(dx*dx+dy*dy)+0.012f,r,r,c); Pop(); }
}
// Senate-in-Exile banner: purple cloth, gold border, abstract eagle (face frame, hanging from y=top)
static void Banner(float x,float top,float z,float w,float h,uint32_t s){
  Color pu={92,34,124,255}, pd={66,24,90,255}, gd={226,180,64,255};
  Box(x,top+0.02f,z,w+0.12f,0.035f,0.035f,{120,92,50,255}); Sph(x-w/2-0.07f,top+0.02f,z,0.03f,2,5,gd); Sph(x+w/2+0.07f,top+0.02f,z,0.03f,2,5,gd);
  Push(x,top,z,0); Rot(sinf(TT*1.1f+(s%40))*2.f,1,0,0);
  Box(0,-h/2,0,w,h,0.02f,pu);
  for(int sd=-1;sd<=1;sd+=2){ Box(sd*(w/2-0.025f),-h/2,0.013f,0.022f,h,0.006f,gd); Box(sd*w/4,-h-0.07f,0,w/2-0.03f,0.14f,0.02f,pd); }
  Box(0,-0.05f,0.013f,w,0.022f,0.006f,gd); Box(0,-h+0.02f,0.013f,w-0.04f,0.018f,0.006f,gd);
  float ey=-h*0.45f; float zf=0.0145f;
  Box(0,ey,zf,0.055f,0.15f,0.006f,gd); Box(0,ey+0.1f,zf,0.04f,0.045f,0.006f,gd); Box(0.03f,ey+0.095f,zf,0.025f,0.015f,0.006f,gd);
  for(int sd=-1;sd<=1;sd+=2){ Push(sd*0.075f,ey+0.035f,zf,0); Rot(sd*28.f,0,0,1); Box(0,0,0,0.14f,0.035f,0.006f,gd); Pop();
    Push(sd*0.08f,ey-0.005f,zf,0); Rot(sd*48.f,0,0,1); Box(0,0,0,0.12f,0.024f,0.006f,gd); Pop();
    Push(sd*0.025f,ey-0.1f,zf,0); Rot(sd*-20.f,0,0,1); Box(0,0,0,0.022f,0.07f,0.006f,gd); Pop(); }
  Pop();
}
// specimen pen against a wall (face frame)
static void Cage(float x,float w,uint32_t s,bool near){
  Color mt={74,72,62,255}, bar={124,120,104,255}; float d=0.36f;
  Box(x,0.04f,d/2,w,0.08f,d,mt); Box(x,1.0f,d/2,w,0.06f,d,mt); Box(x,0.52f,0.012f,w,0.9f,0.02f,{34,34,28,255});
  for(int i=0;i<=7;i++) Box(x-w/2+0.02f+i*(w-0.04f)/7,0.52f,d-0.015f,0.022f,0.9f,0.022f,bar);
  for(int sd=-1;sd<=1;sd+=2) for(int i=0;i<3;i++) Box(x+sd*(w/2-0.012f),0.52f,0.05f+i*0.14f,0.022f,0.9f,0.022f,bar);
  Box(x,0.5f,d-0.015f,w,0.03f,0.03f,mt);
  if(!near) return;
  if(s%2){ Push(x+0.05f,0.08f,0.17f,0,1.f,0.8f,1.f); Sph(0,0.16f,0,0.13f,3,6,{54,50,46,255}); Sph(0.08f,0.3f,0.04f,0.08f,2,5,{60,56,50,255}); Pop();
    bool bl=fmodf(TT*0.4f+(s%9),2.f)<0.1f; if(!bl){ Box(x+0.11f,0.33f,0.25f,0.02f,0.012f,0.01f,{230,230,120,255},K_EMIT); Box(x+0.16f,0.33f,0.24f,0.02f,0.012f,0.01f,{230,230,120,255},K_EMIT); } }
  else { Cyl(x,0.08f,0.18f,0.1f,0.1f,0.34f,8,{200,210,120,90},K_TRANS); Cyl(x,0.08f,0.18f,0.07f,0.07f,0.2f,8,{170,200,70,255},K_EMIT); Cyl(x,0.42f,0.18f,0.11f,0.11f,0.04f,8,mt); }
  Box(x+w/2-0.06f,1.07f,d-0.02f,0.05f,0.04f,0.02f,Blink(0.9f,(s%10)*0.1f,0.7f)?Color{255,230,80,255}:Color{80,70,20,255},K_EMIT);
}
// hexagonal ward-glyph warning plaque (face frame)
static void WardPlaque(float x,float y,float z,float r,uint32_t s){
  Color yl={255,226,70,255}; float p=0.65f+0.35f*sinf(TT*2.2f+(s%30)); Color c=Dk(yl,p);
  DiscZ(x,y,z,r,0.03f,6,{44,40,30,255}); DiscZ(x,y,z+0.01f,r*0.86f,0.026f,6,{24,22,18,255});
  for(int i=0;i<6;i++){ float a=i*PI/3+PI/6; Push(x+cosf(a)*r*0.72f,y+sinf(a)*r*0.72f,z+0.04f,0); Rot(a*RAD2DEG+90,0,0,1); Box(0,0,0,r*0.62f,0.016f,0.008f,c,K_EMIT); Pop(); }
  Glyphs(x,y,z+0.042f,r*0.7f,r*0.7f,s,c,K_EMIT);
}
// ring of script segments lying in the local xz plane (tilt 90 about x stands it up facing +z)
static void ScriptRing(float cx,float cy,float cz,float r,float spin,float tilt,uint32_t s,Color c,int n=14){
  Push(cx,cy,cz,0); if(tilt!=0) Rot(tilt,1,0,0); Rot(spin,0,1,0);
  for(int i=0;i<n;i++){ uint32_t g=Hash(s+i,i*3+1); if(g%6==0) continue; float a=i*2*PI/n; float len=2*PI*r/n*(0.5f+(g%4)*0.12f);
    Push(cosf(a)*r,0,sinf(a)*r,-a*RAD2DEG); Box(0,0,0,0.018f,0.02f+(g%3)*0.012f,len,c,K_EMIT); if(g%3==0) Box(0.03f,0,0,0.035f,0.012f,0.012f,c,K_EMIT); Pop(); }
  Pop();
}
static void FireBarrel(float x,float z,uint32_t s){
  Color rust={112,62,36,255};
  Cyl(x,0,z,0.17f,0.18f,0.5f,8,rust); Cyl(x,0.14f,z,0.186f,0.186f,0.04f,8,Dk(rust,0.65f)); Cyl(x,0.36f,z,0.186f,0.186f,0.04f,8,Dk(rust,0.65f));
  Cyl(x,0.5f,z,0.18f,0.18f,0.025f,8,Dk(rust,0.5f)); Cyl(x,0.47f,z,0.15f,0.15f,0.04f,8,{30,14,8,255});
  Cyl(x,0.5f,z,0.13f,0.13f,0.03f,8,{255,(unsigned char)(100+40*sinf(TT*9+s)),30,255},K_EMIT);
  for(int i=0;i<3;i++){ float a=i*2.1f+(s%7); Box(x+cosf(a)*0.178f,0.25f,z+sinf(a)*0.178f,0.04f,0.03f,0.04f,{255,150,40,255},K_EMIT); }
  for(int k=0;k<5;k++){ float ph=fmodf(TT*2.3f+k*0.2f+(s%13)*0.07f,1.f); float sz=0.13f*(1-ph)+0.02f;
    Box(x+sinf(TT*7+k*1.7f)*0.05f*(1-ph),0.55f+ph*0.5f,z+cosf(TT*6+k)*0.05f*(1-ph),sz,sz*1.5f,sz,Mx({255,230,120,255},{255,70,20,255},ph),K_EMIT); }
  for(int k=0;k<2;k++){ float ph=fmodf(TT*0.5f+k*0.5f+(s%11)*0.09f,1.f); Box(x+sinf(TT+k)*0.1f,1.0f+ph*0.9f,z,0.2f+ph*0.25f,0.16f,0.2f+ph*0.25f,{50,44,40,(unsigned char)(90*(1-ph))},K_TRANS); }
}
static void Fungus(float x,float y0,float z,uint32_t s){
  Color gc= (s%3)? Color{150,76,240,255} : Color{70,220,140,255};
  int n=3+s%3; for(int i=0;i<n;i++){ uint32_t q=Hash(s+i*5,i+9); float px=x+((int)(q%40)-20)/100.f, pz=z+((int)((q>>6)%40)-20)/100.f; float hh=0.05f+((q>>12)%10)*0.014f, r=0.03f+((q>>16)%5)*0.012f;
    Cyl(px,y0,pz,0.012f,0.018f,hh,5,{200,194,214,255}); Push(px,y0+hh,pz,0,1,0.45f,1); Sph(0,0,0,r,2,6,gc,K_EMIT); Pop(); }
}
// tile tests shared by the dressing and the light list
static int WallSide(int x,int y){ for(int k=0;k<4;k++) if(WallAt(x+FDX[k],y+FDZ[k])) return k; return -1; }
static bool PlainFloor(const Cell& c){ return c.t==T_FLOOR&&!c.p&&!c.deco&&!c.tz; }
static bool FireBarrelAt(int x,int y){ if(MS.env!=ENV_FOUNDRY||!InB(x,y)) return false; const Cell& c=At(x,y); return PlainFloor(c)&&WallSide(x,y)>=0&&Hash(x*7+1,y*3+5)%9==0; }
static bool FungusAt(int x,int y){ if(MS.env!=ENV_BIO||!InB(x,y)) return false; const Cell& c=At(x,y); return PlainFloor(c)&&Hash(x*7+1,y*3+5)%6==0; }
static bool WardFloorAt(int x,int y){ if(MS.env!=ENV_SCRAP||!InB(x,y)) return false; const Cell& c=At(x,y); return PlainFloor(c)&&Hash(x*7+1,y*3+5)%13==0; }
static bool StallAt(int x,int y){ if(MS.env!=ENV_HULL||!InB(x,y)) return false; const Cell& c=At(x,y); return PlainFloor(c)&&WallSide(x,y)>=0&&Hash(x*7+1,y*3+5)%8==0; }
static bool RingFloorAt(int x,int y){ if(MS.env!=ENV_REACTOR||!InB(x,y)) return false; const Cell& c=At(x,y); return PlainFloor(c)&&Hash(x*7+1,y*3+5)%14==0; }
static uint32_t FaceHash(int x,int y,int k){ return Hash(x*41+k*7,y*23+k); }
// does wall face (x,y,k) carry a neon board? 0 none, else colour seed
static bool NeonFace(uint32_t h){ return MS.env==ENV_HULL&&(h%6)<=1; }
static bool RingFace(uint32_t h){ return MS.env==ENV_REACTOR&&(h%3)==0; }

// noodle-stall clutter on an Undertier floor tile, pushed against the wall on side k
static void StallClutter(float cx,float cz,int k,uint32_t s){
  Push(cx+FDX[k]*0.22f,0,cz+FDZ[k]*0.22f,atan2f((float)-FDX[k],(float)-FDZ[k])*RAD2DEG);
  Color st= (s%2)? Color{210,50,50,255} : Color{40,130,210,255};
  Cyl(-0.24f,0,0.12f,0.09f,0.11f,0.24f,6,st); Cyl(-0.24f,0.24f,0.12f,0.115f,0.115f,0.025f,8,Dk(st,1.2f));
  Box(0.12f,0.11f,-0.06f,0.34f,0.22f,0.24f,{60,92,70,255}); Box(0.12f,0.225f,-0.06f,0.36f,0.012f,0.26f,{40,62,48,255});
  for(int i=0;i<3;i++){ Cyl(0.0f+i*0.11f,0.23f,-0.06f,0.05f,0.035f,0.045f,8,{232,228,216,255}); Cyl(0.0f+i*0.11f,0.272f,-0.06f,0.052f,0.052f,0.008f,8,{200,40,36,255}); }
  Box(0.22f,0.3f,0.1f,0.09f,0.08f,0.08f,{236,232,220,255}); Box(0.22f,0.346f,0.1f,0.07f,0.012f,0.06f,{200,40,36,255});
  Box(-0.05f,0.04f,0.22f,0.16f,0.08f,0.12f,{220,210,170,255});
  for(int i=0;i<2;i++){ float ph=fmodf(TT*0.45f+i*0.5f+(s%9)*0.1f,1.f); Box(0.05f+i*0.11f+sinf(TT*2+i)*0.03f,0.32f+ph*0.5f,-0.06f,0.06f+ph*0.08f,0.06f,0.06f+ph*0.08f,{220,220,230,(unsigned char)(80*(1-ph))},K_TRANS); }
  Pop();
}
// env-specific dressing on a wall face (face frame). Returns true when it took the centre of the face.
static bool EnvFace(int x,int y,int k,uint32_t h,int th,float H,bool pil,int along,int perp){
  switch(MS.env){
  case ENV_HULL: {
    if(Hash(perp*3+k,along/2+7)%3!=0){ Droop(-0.5f,0.5f,H-0.14f,0.1f,0.06f+(h%4)*0.03f,0.022f,{22,22,26,255}); if(h%2) Droop(-0.5f,0.5f,H-0.2f,0.16f,0.12f+((h>>3)%3)*0.04f,0.018f,(h>>5)%2?Color{120,34,30,255}:Color{30,40,70,255}); }
    int sel=(h>>4)%6; float sx= ((h>>8)%2)? 0.27f : -0.27f;
    if(NeonFace(h)){ NeonBoard(sx,0.78f,0.04f,0.2f,0.74f,h); if((h>>11)%2) Lantern(-sx,H-0.1f,0.3f,1.f,h); return !pil; }
    if(sel==2&&!pil){ // noodle stall front: counter, striped awning, lanterns
      Box(0,0.4f,0.18f,0.9f,0.8f,0.32f,{80,48,40,255}); Box(0,0.82f,0.2f,0.96f,0.04f,0.38f,{150,130,100,255});
      for(int i=0;i<3;i++){ Cyl(-0.28f+i*0.28f,0.84f,0.22f,0.06f,0.04f,0.05f,8,{232,228,216,255}); Cyl(-0.28f+i*0.28f,0.89f,0.22f,0.062f,0.062f,0.008f,8,{200,40,36,255}); }
      Box(0,0.5f,0.345f,0.8f,0.5f,0.01f,{150,36,30,255}); Glyphs(0,0.5f,0.352f,0.28f,0.36f,h,{240,210,150,255},K_SOLID);
      Push(0,H-0.22f,0.3f,0); Rot(-24,1,0,0); for(int i=0;i<6;i++) Box(-0.42f+i*0.168f,0,0,0.168f,0.02f,0.5f,i%2?Color{230,226,214,255}:Color{200,40,36,255}); Pop();
      Lantern(-0.38f,H-0.3f,0.52f,0.9f,h); Lantern(0.38f,H-0.3f,0.52f,0.9f,h+3);
      for(int i=0;i<2;i++){ float ph=fmodf(TT*0.4f+i*0.5f+(h%9)*0.1f,1.f); Box(-0.1f+i*0.2f,0.95f+ph*0.5f,0.22f,0.08f+ph*0.1f,0.07f,0.08f+ph*0.1f,{220,220,230,(unsigned char)(70*(1-ph))},K_TRANS); }
      return true; }
    if(sel==3&&!pil){ // posters
      int n=2+h%2; for(int i=0;i<n;i++){ uint32_t q=Hash(h,i); float px=-0.3f+i*0.3f+((int)(q%10)-5)*0.01f, py=0.75f+((q>>4)%5)*0.04f; static const Color PC[4]={{196,60,64,255},{226,214,180,255},{60,150,160,255},{230,160,60,255}};
        Color pc=PC[(q>>8)%4]; Push(px,py,0.034f,0); Rot(((int)((q>>12)%9)-4)*1.5f,0,0,1); Box(0,0,0,0.22f,0.32f,0.006f,pc); Glyphs(0,0.02f,0.005f,0.11f,0.24f,q,Dk(pc,0.35f),K_SOLID);
        Box(0,-0.13f,0.005f,0.16f,0.02f,0.006f,Dk(pc,0.5f)); Pop(); }
      return true; }
    if(sel==4){ NeonBoard(0.42f,1.0f,0.26f,0.03f,0.3f,h^0x55,false); Push(0.42f,1.0f,0.22f,90); NeonBoard(0,0,0,0.3f,0.36f,h^0x99,true); Pop(); Box(0.42f,1.2f,0.12f,0.02f,0.02f,0.24f,{30,30,34,255}); }
    if(sel==5) Lantern(sx,H-0.1f,0.3f,1.f,h);
    return false; }
  case ENV_CRYO: {
    Box(0,0.33f,0.033f,1.0f,0.016f,0.012f,GOLDT);
    int sel=(h>>4)%3;
    if(sel==0&&!pil){ Color pc= (h>>7)%3==0? JADE : Color{238,236,226,255}; // calligraphy scroll
      Box(0,0.76f,0.03f,0.38f,0.84f,0.02f,pc); Box(0,1.2f,0.045f,0.46f,0.035f,0.035f,GOLDT); Box(0,0.33f,0.045f,0.46f,0.035f,0.035f,GOLDT);
      Glyphs(0,0.77f,0.042f,0.16f,0.66f,h,(h>>7)%3==0? Color{40,70,60,255} : Color{30,32,40,255},K_SOLID);
      Box(0.12f,0.48f,0.043f,0.05f,0.05f,0.006f,{190,40,36,255}); return true; }
    if(sel==1&&!pil){ for(int sd=-1;sd<=1;sd+=2){ Box(sd*0.32f,0.72f,0.03f,0.07f,0.9f,0.03f,{200,204,200,255}); Box(sd*0.32f,0.72f,0.048f,0.03f,0.82f,0.008f,{210,238,255,255},K_EMIT); }
      DiscZ(0,0.8f,0.02f,0.16f,0.03f,10,GOLDT); DiscZ(0,0.8f,0.03f,0.13f,0.03f,10,JADE); Glyphs(0,0.8f,0.064f,0.1f,0.1f,h,{40,70,60,255},K_SOLID); return true; }
    return false; }
  case ENV_BIO: {
    int nv=2+h%3; for(int i=0;i<nv;i++){ uint32_t q=Hash(h+i,i*5+2); float vx=-0.4f+i*0.8f/std::max(1,nv-1)+((int)(q%10)-5)*0.01f, len=0.3f+(q>>4)%7*0.11f;
      Frust(vx,H-0.1f-len,0.05f+(q%3)*0.02f,0.012f,0.012f,0.02f,0.02f,len,4,{56,104,48,255});
      for(int l=0;l<(int)(len/0.14f);l++){ Push(vx,H-0.16f-l*0.14f,0.07f,0); Rot(l%2?40.f:-40.f,0,0,1); Box(0.03f*(l%2?1:-1),0,0,0.07f,0.025f,0.04f,l%3?Color{70,140,56,255}:Color{90,170,70,255}); Pop(); } }
    if(h%3==0){ // thick root clawing down the face
      float rx=((h>>6)%2)? 0.3f : -0.3f; float px=rx, py=H; for(int s=0;s<5;s++){ float nx=px+((int)(Hash(h,s)%30)-15)/100.f, ny=py-0.26f; float dx=nx-px, dy=ny-py;
        Push(px,py,0.06f,0); Rot(atan2f(dx,-dy)*RAD2DEG,0,0,1); Frust(0,-sqrtf(dx*dx+dy*dy),0,0.035f+0.01f*s,0.03f+0.01f*s,0.05f-0.004f*s+0.01f*s*0.5f,0.04f,sqrtf(dx*dx+dy*dy),5,{74,54,38,255}); Pop(); px=nx; py=ny; } }
    if((h>>4)%4==0){ for(int i=0;i<3;i++){ uint32_t q=Hash(h,i+20); float fx=-0.3f+i*0.25f, fy=0.3f+(q%6)*0.1f; Push(fx,fy,0.0f,0,1,0.4f,1); Sph(0,0,0.0f,0.07f+(q>>4)%3*0.02f,2,6,(q>>7)%3?Color{180,100,255,255}:Color{110,255,170,255},K_EMIT); Pop(); } }
    if((h>>4)%5==1){ Color kc={26,26,24,255}; float px=-0.2f, py=1.1f; for(int s=0;s<4;s++){ float nx=px+((int)(Hash(h,s+40)%24)-8)/100.f, ny=py-0.18f; Push((px+nx)/2,(py+ny)/2,0.032f,0); Rot(atan2f(nx-px,py-ny)*RAD2DEG,0,0,1); Box(0,0,0,0.02f,0.2f,0.008f,kc); Pop(); px=nx; py=ny; } }
    return false; }
  case ENV_FOUNDRY: {
    int np=1+h%2; for(int i=0;i<np;i++){ uint32_t q=Hash(h,i+30); float pw=0.22f+(q%5)*0.05f, ph=0.2f+((q>>4)%5)*0.06f, px=-0.32f+((q>>8)%7)*0.1f, py=0.3f+((q>>12)%8)*0.1f;
      Color pc= (q>>16)%3==0? Color{86,88,90,255} : (q>>16)%3==1? Color{128,70,40,255} : Color{104,84,60,255};
      Box(px,py,0.036f,pw,ph,0.012f,pc); for(int b=0;b<4;b++) Box(px+(b%2?pw/2-0.025f:-pw/2+0.025f),py+(b<2?ph/2-0.025f:-ph/2+0.025f),0.044f,0.018f,0.018f,0.008f,Dk(pc,0.6f)); }
    for(int i=0;i<2;i++){ uint32_t q=Hash(h,i+50); Box(-0.4f+(q%9)*0.1f,0.95f-(q>>4)%3*0.05f,0.032f,0.03f,0.3f+(q>>6)%3*0.1f,0.006f,{120,56,26,255}); }
    if((h>>4)%3==0&&!pil){ Banner(0,H-0.12f,0.07f,0.42f,0.66f,h); return true; }
    return false; }
  case ENV_SCRAP: {
    Box(0,0.2f,0.034f,1.0f,0.08f,0.01f,{206,200,182,255});
    int sel=(h>>4)%4;
    if(sel==0&&!pil){ Cage(0,0.84f,h,true); return true; }
    if(sel==1){ WardPlaque(pil?0.3f:0,0.9f,0.03f,0.14f,h); HazardBand(0.48f,0.035f,0.06f,0.9f,8); return !pil; }
    return false; }
  case ENV_REACTOR: {
    float p=0.55f+0.45f*sinf(TT*2.4f-along*0.7f); Box(0,0.28f,0.034f,1.0f,0.02f,0.01f,Dk(EL().stripe,p),K_EMIT);
    if(RingFace(h)&&!pil){ DiscZ(0,0.8f,0.02f,0.22f,0.03f,10,{40,36,60,255}); Glyphs(0,0.8f,0.056f,0.12f,0.12f,h,{200,170,255,255},K_EMIT);
      ScriptRing(0,0.8f,0.28f,0.3f,TT*40+(h%90),90,h,{130,70,235,255}); ScriptRing(0,0.8f,0.28f,0.22f,-TT*60,90,h+7,{70,110,235,255},10); return true; }
    if((h>>4)%3==1&&!pil){ for(int sd=-1;sd<=1;sd+=2) Glyphs(sd*0.28f,0.75f,0.036f,0.09f,0.8f,h+sd,Dk({170,120,255,255},0.6f+0.4f*sinf(TT*1.5f+sd)),K_EMIT);
      Frust(0,0.02f,0.12f,0.06f,0.06f,0.0f,0.0f,0.5f,4,{110,150,255,255},K_EMIT); return false; }
    return false; }
  }
  (void)x; (void)y; (void)k; (void)th; return false;
}

// per-environment set dressing on top of full-height walls
static void EnvWall(int x,int y,float cx,float cz,float H){
  uint32_t h=Hash(x*13+1,y*7+3); float top=H+0.06f;
  int open=-1; for(int k=0;k<4;k++){ int nx=x+FDX[k], ny=y+FDZ[k]; if(InB(nx,ny)&&!WallLike(At(nx,ny).t)&&At(nx,ny).t!=T_SPACE){ open=k; break; } }
  switch(MS.env){
    case ENV_HULL:
      if(h%5==0){ Box(cx-0.1f,top+0.12f,cz,0.42f,0.24f,0.34f,{86,90,96,255}); Push(cx-0.1f,top+0.245f,cz,0); Cyl(0,0,0,0.12f,0.12f,0.01f,8,{30,30,34,255}); Rot(TT*300+h,0,1,0); Box(0,0.012f,0,0.22f,0.01f,0.04f,{110,114,120,255}); Pop(); }
      else if(h%7==1){ Frust(cx+0.2f,top,cz-0.1f,0.012f,0.012f,0.01f,0.01f,0.7f,4,{40,40,44,255}); Box(cx+0.2f,top+0.7f,cz-0.1f,0.03f,0.03f,0.03f,Blink(0.7f,Hf(x,y),0.3f)?Color{255,40,60,255}:Color{60,10,20,255},K_EMIT); }
      else if(h%7==3&&open>=0){ Push(cx,top+0.3f,cz,atan2f((float)FDX[open],(float)FDZ[open])*RAD2DEG); NeonBoard(0,0,0.3f,0.5f,0.26f,h,true); Box(-0.18f,-0.2f,0.3f,0.02f,0.3f,0.02f,{30,30,34,255}); Box(0.18f,-0.2f,0.3f,0.02f,0.3f,0.02f,{30,30,34,255}); Pop(); }
      if(h%3==2) for(int i=0;i<3;i++) Box(cx,top+0.02f+i*0.035f,cz-0.12f+i*0.1f,1.0f,0.03f,0.03f,i==1?Color{110,30,30,255}:Color{24,24,28,255});
      break;
    case ENV_CRYO:
      if(h%6==0){ Box(cx,top+0.04f,cz,0.34f,0.08f,0.34f,MARBLE); Frust(cx,top+0.08f,cz,0.12f,0.12f,0,0,0.34f,4,JADE); Box(cx,top+0.1f,cz,0.3f,0.02f,0.3f,GOLDT); }
      break;
    case ENV_BIO: {
      Box(cx+(Hf(x,y)-0.5f)*0.1f,top+0.02f,cz+(Hf(y,x)-0.5f)*0.1f,0.8f+Hf(x+1,y)*0.2f,0.04f,0.7f+Hf(x,y+1)*0.3f,{50,92,44,255});
      if(h%4==0) for(int i=0;i<4;i++){ Push(cx+((int)(Hash(h,i)%40)-20)/100.f,top+0.04f,cz+((int)(Hash(i,h)%40)-20)/100.f,i*70.f+h%60); Rot(50,1,0,0); Frust(0,0,0,0.008f,0.008f,0.06f,0.012f,0.26f,4,i%2?Color{70,150,60,255}:Color{50,120,48,255}); Pop(); }
      if(h%5==1) Fungus(cx,top+0.04f,cz,h);
      if(open>=0&&h%3==0){ float ox=cx+FDX[open]*0.5f, oz=cz+FDZ[open]*0.5f; for(int i=0;i<2;i++){ float o=(i?0.22f:-0.18f)+((int)(h%10)-5)*0.01f; float px=ox+(FDX[open]?0:o), pz=oz+(FDZ[open]?0:o);
          float len=0.5f+((h>>(i*3))%5)*0.14f; Frust(px+FDX[open]*0.04f,top-len,pz+FDZ[open]*0.04f,0.03f,0.03f,0.05f,0.05f,len+0.02f,5,{78,58,40,255}); } }
      break; }
    case ENV_FOUNDRY:
      if(h%5==0) for(int i=0;i<3;i++) Frust(cx-0.25f+i*0.25f,top,cz+((int)(Hash(h,i)%30)-15)/100.f,0.05f,0.05f,0,0,0.25f+(Hash(i,h)%3)*0.08f,4,{100,92,84,255});
      else if(h%5==2){ Push(cx,top+0.02f,cz,(float)(h%40)-20); Box(0,0,0,0.6f,0.03f,0.45f,{120,68,38,255}); Box(0.1f,0.03f,0.05f,0.4f,0.03f,0.3f,{84,86,88,255}); Pop(); }
      break;
    case ENV_SCRAP:
      Box(cx,top+0.015f,cz,0.92f,0.03f,0.92f,{198,192,174,255});
      if(h%6==0){ Cyl(cx,top,cz,0.03f,0.04f,0.6f,6,{70,68,60,255}); float p=0.6f+0.4f*sinf(TT*2.5f+h); Box(cx,top+0.66f,cz,0.06f,0.1f,0.06f,Dk({255,228,80,255},p),K_EMIT); ScriptRing(cx,top+0.45f,cz,0.12f,TT*30,0,h,Dk({255,228,80,255},p),8); }
      break;
    case ENV_REACTOR:
      if(h%5==0) ScriptRing(cx,top+0.45f+sinf(TT+h)*0.05f,cz,0.3f,TT*35+h%90,0,h,{130,70,235,255});
      else if(h%4==1){ Frust(cx-0.1f,top,cz,0.05f,0.05f,0,0,0.32f,4,{120,150,255,255},K_EMIT); Frust(cx+0.08f,top,cz+0.06f,0.035f,0.035f,0,0,0.22f,4,{170,120,255,255},K_EMIT); }
      break;
  }
}

static void FaceFeature(int th,uint32_t h,float H,int x,int y){
  Color ac=Accent(th); int f=(h>>9)%5; const EnvLook& E=EL();
  switch(th){
    case RT_HALL:
      if(f==0){ Box(0.18f,0.7f,0.06f,0.26f,0.34f,0.12f,{66,70,80,255}); Box(0.18f,0.7f,0.125f,0.2f,0.02f,0.01f,{40,42,48,255}); Box(0.1f,0.82f,0.125f,0.04f,0.03f,0.01f,Blink(1.3f,Hf(x,y))?Color{90,255,140,255}:Color{40,70,50,255},K_EMIT);
        for(int i=0;i<3;i++) Box(0.1f+i*0.08f,0.3f,0.04f,0.03f,0.46f,0.03f,i==1?Color{170,60,40,255}:Color{50,52,58,255}); }
      else if(f==1){ Box(0,1.0f,0.05f,0.16f,0.1f,0.1f,{50,52,58,255}); Box(0,1.0f,0.1f,0.1f,0.06f,0.04f,Blink(1.0f,Hf(y,x),0.6f)?Color{255,170,50,255}:Color{90,60,30,255},K_EMIT); Box(0,0.62f,0.02f,0.5f,0.14f,0.02f,ac); for(int i=0;i<3;i++) Box(-0.15f+i*0.15f,0.62f,0.035f,0.1f,0.05f,0.01f,{30,30,30,255}); }
      else if(f==2){ Box(0,0.45f,0.03f,0.46f,0.3f,0.04f,{22,24,28,255}); for(int i=0;i<4;i++) Box(0,0.34f+i*0.075f,0.055f,0.44f,0.025f,0.03f,{92,96,106,255}); }
      break;
    case RT_QUARTERS:
      if(f==0){ Color pc= (h%3==0)?Color{180,80,70,255}:(h%3==1)?Color{70,110,160,255}:Color{200,170,90,255}; Box(0.05f,0.78f,0.025f,0.34f,0.44f,0.02f,{230,224,210,255}); Box(0.05f,0.82f,0.038f,0.28f,0.26f,0.01f,pc); Box(0.05f,0.62f,0.038f,0.22f,0.04f,0.01f,{40,40,40,255}); }
      else if(f==1){ Box(0,0.82f,0.1f,0.7f,0.04f,0.2f,{110,80,56,255}); for(int i=0;i<5;i++){ float bh=0.12f+((h>>(i*2))%3)*0.03f; Box(-0.28f+i*0.08f,0.84f+bh/2,0.1f,0.06f,bh,0.14f,i%2?Color{140,50,40,255}:Color{50,90,120,255}); } Box(0.22f,0.88f,0.1f,0.1f,0.08f,0.1f,{200,190,170,255}); }
      else if(f==2){ Box(0,1.0f,0.06f,0.12f,0.1f,0.1f,{80,70,60,255}); Box(0,0.96f,0.1f,0.14f,0.05f,0.08f,{255,210,140,255},K_EMIT); }
      break;
    case RT_MESS:
      for(int i=0;i<4;i++) for(int j=0;j<2;j++) if((i+j)%2) Box(-0.375f+i*0.25f,0.25f+j*0.2f,0.03f,0.24f,0.19f,0.015f,{214,210,200,255});
      if(f==0){ Box(0,0.62f,0.18f,0.62f,1.0f,0.34f,{150,50,44,255}); Box(0,0.82f,0.352f,0.44f,0.42f,0.01f,{255,200,120,255},K_EMIT); for(int i=0;i<3;i++) for(int j=0;j<2;j++) Box(-0.13f+i*0.13f,0.74f+j*0.14f,0.36f,0.1f,0.1f,0.01f,(i+j)%2?Color{230,80,60,255}:Color{80,160,230,255},K_EMIT); Box(0,0.3f,0.352f,0.3f,0.12f,0.01f,{20,20,20,255}); }
      else if(f==1) Screen(0,0.9f,0.03f,0.5f,0.26f,{255,170,80,255},h);
      break;
    case RT_CARGO:
      HazardBand(0.32f,0.035f,0.14f);
      if(f==0){ Box(0,0.82f,0.02f,0.42f,0.34f,0.02f,{220,180,40,255}); Box(-0.08f,0.82f,0.035f,0.08f,0.24f,0.01f,{30,30,30,255}); Box(0.08f,0.82f,0.035f,0.08f,0.24f,0.01f,{30,30,30,255}); }
      else if(f==1){ for(int i=0;i<4;i++) Box(-0.36f+i*0.24f,0.75f,0.06f,0.03f,0.7f,0.03f,{60,62,56,255}); for(int j=0;j<3;j++) Box(0,0.5f+j*0.25f,0.06f,0.9f,0.03f,0.03f,{60,62,56,255}); }
      else if(f==2){ Box(-0.2f,0.62f,0.1f,0.4f,0.24f,0.2f,{150,104,52,255}); Box(-0.2f,0.62f,0.2f,0.06f,0.25f,0.01f,{90,62,34,255}); }
      break;
    case RT_MEDBAY:
      if(f==0){ Box(0,0.9f,0.03f,0.3f,0.3f,0.04f,{230,234,240,255}); Box(0,0.9f,0.055f,0.2f,0.06f,0.01f,ac,K_EMIT); Box(0,0.9f,0.055f,0.06f,0.2f,0.01f,ac,K_EMIT); }
      else if(f==1){ Box(0,0.78f,0.1f,0.7f,0.6f,0.2f,{220,224,230,255}); Box(0,0.78f,0.205f,0.64f,0.52f,0.01f,{150,200,230,90},K_TRANS); for(int i=0;i<3;i++) Cyl(-0.2f+i*0.2f,0.62f,0.1f,0.04f,0.04f,0.12f,5,i==1?Color{200,60,60,255}:Color{240,240,240,255}); }
      else if(f==2){ Box(0,0.95f,0.03f,0.5f,0.24f,0.04f,{30,34,40,255}); float ph=fmodf(TT*0.8f+Hf(x,y),1.f);
        for(int i=0;i<8;i++){ float px=-0.21f+i*0.06f; float yy= (i==3)?0.06f:(i==4)?-0.05f:0; Box(px,0.95f+yy,0.055f,0.05f,0.02f,0.01f,fabsf((i/8.f)-ph)<0.15f?Color{180,255,180,255}:Color{60,200,110,255},K_EMIT); } }
      break;
    case RT_LAB:
      if(f==0) Screen(0,0.85f,0.03f,0.56f,0.34f,{90,220,230,255},h);
      else if(f==1){ Box(0,0.7f,0.1f,0.8f,0.03f,0.2f,{200,210,216,255}); for(int i=0;i<4;i++){ Color lc= i%2?Color{120,255,160,255}:Color{255,120,220,255}; Cyl(-0.3f+i*0.2f,0.72f,0.1f,0.03f,0.05f,0.12f,5,{200,230,240,120},K_TRANS); Cyl(-0.3f+i*0.2f,0.72f,0.1f,0.035f,0.045f,0.06f,5,lc,K_EMIT); } }
      else if(f==2){ Box(0,0.82f,0.02f,0.7f,0.42f,0.02f,{236,238,240,255}); for(int i=0;i<4;i++) Box(-0.2f+((h>>(i*2))%4)*0.1f,0.72f+i*0.07f,0.033f,0.2f,0.015f,0.005f,i%2?Color{40,80,200,255}:Color{200,40,40,255}); }
      break;
    case RT_ENGINE:
      if(f<=1){ for(int i=0;i<2;i++) Cyl(-0.2f+i*0.12f,0.14f,0.08f,0.045f,0.045f,H-0.2f,6,i?Color{130,96,60,255}:Color{90,96,106,255});
        DiscZ(-0.2f,0.7f,0.13f,0.11f,0.02f,6,{190,40,30,255}); Box(-0.2f,0.7f,0.15f,0.2f,0.02f,0.02f,{190,40,30,255});
        DiscZ(0.25f,0.85f,0.03f,0.08f,0.03f,8,{220,220,210,255}); Push(0.25f,0.85f,0.065f,0); Rot(sinf(TT*2+h)*40-30,0,0,1); Box(0,0.03f,0,0.012f,0.06f,0.01f,{200,40,30,255}); Pop(); }
      else if(f==2){ Box(0,H/2,0.04f,0.14f,H-0.2f,0.06f,{40,40,44,255}); Box(0,H/2,0.075f,0.06f,H-0.3f,0.01f,{255,(unsigned char)(110+40*sinf(TT*3+x+y)),30,255},K_EMIT); }
      else if(f==3){ for(int i=0;i<4;i++) Box(-0.3f+i*0.05f,0.6f,0.04f+i%2*0.01f,0.04f,1.0f,0.04f,i==2?Color{200,160,40,255}:Color{30,30,34,255}); Box(0.2f,0.55f,0.08f,0.3f,0.4f,0.16f,{70,66,60,255}); HazardBand(0.55f,0.165f,0.05f,0.28f,4); }
      break;
    case RT_BRIDGE:
      Box(0,0.3f,0.03f,1.0f,0.025f,0.02f,ac,K_EMIT);
      if(f<=2) Screen(0,0.85f,0.03f,0.86f,0.4f,ac,h);
      if(f<=2) for(int i=0;i<4;i++){ uint32_t s=Hash(h+i,9); Box(-0.35f+(s%70)/100.f,0.7f+((s>>8)%30)/100.f,0.064f,0.02f,0.02f,0.01f,{255,255,255,255},K_EMIT); }
      break;
    case RT_ARMORY:
      Box(0,0.56f,0.025f,1.0f,0.06f,0.02f,ac);
      if(f==0){ Box(0,0.95f,0.06f,0.86f,0.04f,0.08f,{40,40,44,255}); for(int i=0;i<3;i++){ Push(-0.28f+i*0.28f,0.78f,0.09f,0); Box(0,0,0,0.06f,0.42f,0.05f,{30,32,36,255}); Box(0,0.12f,0.02f,0.04f,0.1f,0.06f,{70,60,50,255}); Pop(); } }
      else if(f==1){ for(int i=0;i<2;i++){ Box(-0.24f+i*0.48f,0.75f,0.05f,0.44f,1.0f,0.08f,{90,96,104,255}); Box(-0.08f+i*0.16f,0.8f,0.095f,0.02f,0.14f,0.02f,{40,40,40,255}); for(int j=0;j<3;j++) Box(-0.24f+i*0.48f,1.12f-j*0.04f,0.095f,0.3f,0.015f,0.01f,{40,40,40,255}); } }
      else if(f==2){ Box(0.1f,0.25f,0.14f,0.5f,0.24f,0.26f,{80,90,60,255}); Box(0.1f,0.37f,0.14f,0.52f,0.02f,0.28f,{50,56,40,255}); Box(0.1f,0.26f,0.275f,0.3f,0.08f,0.01f,{220,180,40,255}); }
      break;
    case RT_HYDRO:
      Box(0,H-0.18f,0.08f,0.9f,0.06f,0.12f,{50,52,56,255}); Box(0,H-0.215f,0.08f,0.84f,0.015f,0.08f,{255,110,220,255},K_EMIT);
      if(f<=1){ for(int i=0;i<3;i++){ float len=0.3f+((h>>(i*3))%5)*0.1f; Frust(-0.3f+i*0.27f,H-0.2f-len,0.05f,0.02f,0.02f,0.05f,0.03f,len,4,{60,120,60,255}); Sph(-0.3f+i*0.27f,H-0.2f-len,0.06f,0.05f,1,4,{80,150,70,255}); } }
      else if(f==2){ Cyl(0.25f,0.14f,0.07f,0.05f,0.05f,0.9f,6,{80,110,100,255}); float d=fmodf(TT*0.9f+Hf(x,y),1.f); Box(0.25f,0.6f-d*0.5f,0.14f,0.025f,0.04f,0.025f,{150,210,240,180},K_TRANS); }
      break;
  }
  (void)E;
}
static void FaceDress(int x,int y,int k,int th,float H,bool near){
  const EnvLook& E=EL(); uint32_t h=Hash(x*41+k*7,y*23+k); int along= FDX[k]? y:x, perp= FDX[k]? x:y;
  Push(x+0.5f+FDX[k]*0.5f,0,y+0.5f+FDZ[k]*0.5f,atan2f((float)FDX[k],(float)FDZ[k])*RAD2DEG);
  Color pc=ThemeWall(th,E); Color dk=Dk(pc,0.55f);
  int v= th==RT_BRIDGE?3: th==RT_MEDBAY||th==RT_LAB? (h%2) : (int)(h%4);
  switch(v){
    case 0: Box(-0.245f,0.68f,0.015f,0.47f,0.96f,0.03f,pc); Box(0.245f,0.68f,0.015f,0.47f,0.96f,0.03f,Dk(pc,0.93f)); break;
    case 1: Box(0,0.43f,0.015f,0.96f,0.46f,0.03f,Dk(pc,0.92f)); Box(0,0.93f,0.015f,0.96f,0.46f,0.03f,pc); break;
    case 2: Box(0,0.68f,0.015f,0.96f,0.96f,0.03f,pc); if(near) for(int i=0;i<3;i++) Box(-0.3f+i*0.3f,0.68f,0.04f,0.05f,0.9f,0.03f,Dk(pc,0.82f)); break;
    default: Box(0,0.68f,0.012f,0.98f,0.98f,0.024f,Dk(pc,0.85f)); Box(0,0.68f,0.03f,0.78f,0.78f,0.02f,pc); break; }
  Box(0,0.08f,0.035f,1.0f,0.16f,0.07f,MS.env==ENV_CRYO? JADE : MS.env==ENV_SCRAP? Dk(pc,0.7f) : Dk(pc,0.42f));            // skirting
  Box(0,H-0.07f,0.04f,1.0f,0.08f,0.08f,Mx(E.trim,pc,0.5f));      // cornice
  if(near&&(v==0||v==3)){ for(int i=0;i<4;i++) Box((i%2?0.42f:-0.42f),(i<2?0.25f:1.11f),0.035f,0.03f,0.03f,0.02f,dk); }
  bool pil= along%3==0;
  int env=EnvIx();
  if(pil&&(env==ENV_CRYO||env==ENV_BIO)){ // round Imperial / Spire columns
    bool spire=env==ENV_CRYO; Color cm= spire? MARBLE : Color{132,130,118,255}; bool broken=!spire&&Hash(along,perp+k)%3==0;
    Box(0,0.08f,0.13f,0.3f,0.16f,0.26f,Dk(cm,0.9f)); Cyl(0,0.16f,0.13f,0.1f,0.11f,broken?0.55f:H-0.4f,10,cm);
    if(!broken){ Box(0,H-0.18f,0.13f,0.3f,0.1f,0.26f,spire?GOLDT:Dk(cm,0.92f)); Box(0,H-0.1f,0.13f,0.34f,0.06f,0.28f,cm); if(spire) Cyl(0,H-0.3f,0.13f,0.112f,0.112f,0.03f,10,GOLDT); }
    else { Frust(0,0.71f,0.13f,0.1f,0.1f,0.05f,0.08f,0.1f,6,Dk(cm,0.8f)); Box(0.18f,0.04f,0.36f,0.14f,0.08f,0.12f,Dk(cm,0.85f)); }
    if(!spire&&near) for(int i=0;i<3;i++) Frust(-0.06f+i*0.06f,0.3f+i*0.2f,0.24f,0.012f,0.012f,0.014f,0.014f,H-0.5f-i*0.2f,4,{60,112,50,255}); }
  else if(pil){ Box(0,H/2,0.06f,0.16f,H,0.12f,Mx(E.trim,pc,0.3f)); Box(0,H-0.1f,0.16f,0.2f,0.12f,0.22f,Dk(E.trim,0.8f)); Box(0,0.1f,0.1f,0.22f,0.2f,0.2f,Dk(pc,0.5f));
    if(near) Box(0,H-0.17f,0.24f,0.1f,0.025f,0.06f,EL().lamp,K_EMIT); }
  // pipe runs: decided per wall line so they continue from tile to tile
  bool pipes= env==ENV_CRYO||env==ENV_REACTOR? false : env==ENV_BIO? th==RT_ENGINE : true;
  if(pipes&&near&&(th==RT_HALL||th==RT_ENGINE||th==RT_HYDRO||th==RT_CARGO)&&Hash(perp*5+k,th*7+19)%3!=0){
    Color p1= th==RT_ENGINE?Color{130,96,60,255}:Color{92,98,108,255}; PipeA(-0.5f,1.08f,0.1f,90,1.0f,0.045f,p1);
    if(Hash(perp+k,77)%2) PipeA(-0.5f,0.98f,0.07f,90,1.0f,0.03f,th==RT_HYDRO?Color{70,120,90,255}:Color{170,60,40,255});
    if(!pil) Box(0.3f,1.04f,0.07f,0.04f,0.16f,0.12f,{50,52,58,255}); }
  bool own= near? EnvFace(x,y,k,h,th,H,pil,along,perp) : false;
  if(near&&!pil&&!own) FaceFeature(th,h,H,x,y);
  Pop();
}
// pipes / cable trays along wall tops, continuous along straight runs
static void WallTop(int x,int y,float H,int th){
  if(MS.env==ENV_CRYO||MS.env==ENV_BIO||MS.env==ENV_REACTOR) return;
  bool rx= WallAt(x-1,y)||WallAt(x+1,y), rz= WallAt(x,y-1)||WallAt(x,y+1);
  float cx=x+0.5f, cz=y+0.5f;
  if(rx&&Hash(y*3+1,55)%3==0){ float o=(Hash(y,56)%3-1)*0.22f; PipeA(x,H+0.11f,cz+o,90,1.0f,0.06f,{100,104,114,255}); if(x%3==0) Box(cx,H+0.06f,cz+o,0.1f,0.08f,0.18f,{50,52,58,255}); }
  if(rz&&Hash(x*3+1,57)%3==0){ float o=(Hash(x,58)%3-1)*0.22f; PipeA(cx+o,H+0.11f,y,0,1.0f,0.06f,th==RT_ENGINE?Color{140,100,60,255}:Color{100,104,114,255}); if(y%3==0) Box(cx+o,H+0.06f,cz,0.18f,0.08f,0.1f,{50,52,58,255}); }
  if(rx&&!rz&&Hash(y*7,59)%4==0){ Box(cx,H+0.08f,cz,1.0f,0.04f,0.3f,{40,42,48,255}); for(int i=0;i<3;i++) Box(cx,H+0.12f,cz-0.08f+i*0.08f,1.0f,0.04f,0.04f,i==1?Color{60,90,160,255}:Color{30,30,30,255}); }
  uint32_t th2=Hash(x,y*11);
  if(th2%13==0) Box(cx,H+0.09f,cz,0.3f,0.12f,0.3f,{70,74,84,255});
  else if(th2%13==1){ Box(cx,H+0.075f,cz,0.4f,0.03f,0.4f,{24,26,30,255}); for(int i=0;i<4;i++) Box(cx-0.135f+i*0.09f,H+0.09f,cz,0.03f,0.02f,0.38f,{90,94,104,255}); }
  else if(th2%13==2&&rx&&rz){ Cyl(cx,H+0.06f,cz,0.06f,0.07f,0.08f,6,{40,40,44,255}); Box(cx,H+0.17f,cz,0.08f,0.08f,0.08f,Blink(0.8f,Hf(x,y),0.5f)?Color{255,80,40,255}:Color{80,30,20,255},K_EMIT); }
}

// ---- floors
static void Grating(int x,int y,bool alongZ,Color slat,Color pit){
  float cx=x+0.5f, cz=y+0.5f;
  Box(cx,-0.2f,cz,1.0f,0.04f,1.0f,pit);
  for(int i=0;i<2;i++){ if(alongZ) Box(x+0.06f+i*0.88f,-0.05f,cz,0.12f,0.1f,1.0f,Dk(slat,0.85f)); else Box(cx,-0.05f,y+0.06f+i*0.88f,1.0f,0.1f,0.12f,Dk(slat,0.85f)); }
  for(int i=0;i<6;i++){ float o=0.17f+i*0.133f; if(alongZ) Box(cx,-0.015f,y+o,0.78f,0.03f,0.05f,slat); else Box(x+o,-0.015f,cz,0.05f,0.03f,0.78f,slat); }
  if(alongZ) Box(cx,-0.04f,cz,0.04f,0.05f,1.0f,Dk(slat,0.7f)); else Box(cx,-0.04f,cz,1.0f,0.05f,0.04f,Dk(slat,0.7f));
}
static void DrawFloor(const Cell& c,int x,int y){
  float cx=x+0.5f, cz=y+0.5f; int t=c.t; uint32_t fh=Hash(x*9+2,y*5+1); bool near=Near();
  Color fc=FloorCol(c,x,y);
  bool alongZ= WallAt(x-1,y)||WallAt(x+1,y)||((!WallAt(x,y-1)&&!WallAt(x,y+1))&&fh%2);
  if(t==T_GRATE){
    Grating(x,y,alongZ,Mx({70,74,84,255},EL().trim,0.3f),{16,18,22,255});
    for(int i=0;i<2;i++){ float o=(i?0.22f:-0.2f); Color pcl= i?Color{130,96,60,255}:Color{80,86,96,255};
      if(alongZ) PipeA(cx+o,-0.13f,(float)y,0,1.0f,0.045f,pcl); else PipeA((float)x,-0.13f,cz+o,90,1.0f,0.045f,pcl); }
    if(MS.env==ENV_REACTOR) Box(cx,-0.17f,cz,0.3f,0.01f,0.3f,{120,70,220,255},K_EMIT);
    for(int k=0;k<4;k++) if(WallAt(x+FDX[k],y+FDZ[k])){ float rx=cx+FDX[k]*0.44f, rz=cz+FDZ[k]*0.44f;
      Box(rx,0.04f,rz,FDX[k]?0.1f:1.0f,0.08f,FDZ[k]?0.1f:1.0f,{60,62,70,255}); if(near&&(x+y)%6==0) Box(rx-FDX[k]*0.04f,0.06f,rz-FDZ[k]*0.04f,0.06f,0.04f,0.06f,EL().lamp,K_EMIT); }
    return; }
  if(t==T_FLOOR&&c.rt==RT_ENGINE&&Hash(x/2+3,y/2+5)%3==0){
    Grating(x,y,alongZ,{58,56,58,255},{14,12,12,255});
    float k=0.55f+0.25f*sinf(TT*2.5f+x*0.7f+y*0.4f); Color g0= MS.env==ENV_FOUNDRY||MS.env==ENV_HULL? Color{230,100,26,255} : EL().stripe; Color gc=Dk(g0,k);
    if(alongZ) Box(cx,-0.16f,cz,0.08f,0.05f,1.0f,gc,K_EMIT); else Box(cx,-0.16f,cz,1.0f,0.05f,0.08f,gc,K_EMIT);
    return; }
  if(t==T_FLOOR&&(c.rt==RT_MESS||c.rt==RT_MEDBAY)){
    Color a= c.rt==RT_MESS? Dk(Mx(fc,{200,196,186,255},0.5f),1) : fc, b2= c.rt==RT_MESS? Dk(fc,0.6f) : Dk(fc,0.94f);
    for(int i=0;i<4;i++){ bool odd= c.rt==RT_MESS? ((i%2)^(i/2))!=0 : (Hash(x*2+i%2,y*2+i/2)%5==0);
      Box(x+0.25f+(i%2)*0.5f,-0.05f,y+0.25f+(i/2)*0.5f,0.48f,0.1f,0.48f,odd?b2:a); }
    if(c.rt==RT_MEDBAY&&Hash(x,y*3)%7==0){ Color bl={60,130,230,255}; Box(cx,0.006f,cz,0.6f,0.012f,0.18f,bl); Box(cx,0.006f,cz,0.18f,0.012f,0.6f,bl); }
    return; }
  Box(cx,-0.05f,cz,0.97f,0.1f,0.97f,fc);
  if(t!=T_FLOOR) return;
  switch(c.rt){
    case RT_HALL: case RT_QUARTERS: {
      bool sx=fh%2; Box(cx,0.004f,cz,sx?0.97f:0.025f,0.008f,sx?0.025f:0.97f,Dk(fc,0.6f));
      if(c.rt==RT_QUARTERS){ for(int i=0;i<2;i++) Box(sx?cx:x+0.25f+i*0.5f,0.004f,sx?y+0.25f+i*0.5f:cz,sx?0.97f:0.015f,0.008f,sx?0.015f:0.97f,Dk(fc,0.75f)); if(fh%5==0) Box(x+0.3f+(fh>>4)%4*0.1f,0.004f,y+0.4f,0.35f,0.008f,0.28f,Mx(fc,{150,120,90,255},0.3f)); }
      else if(near){ for(int i=0;i<4;i++) Box(x+(i%2?0.9f:0.1f),0.008f,y+(i<2?0.1f:0.9f),0.04f,0.016f,0.04f,Dk(fc,1.3f)); if(fh%7==0){ Push(cx,0.004f,cz,(float)(fh%90)); Box(0,0,0,0.4f,0.008f,0.12f,Dk(fc,0.82f)); Pop(); } }
    } break;
    case RT_CARGO: {
      if(near) for(int i=0;i<9;i++){ Push(x+0.2f+(i%3)*0.3f+((i/3)%2)*0.08f,0.006f,y+0.2f+(i/3)*0.3f,45); Box(0,0,0,0.1f,0.012f,0.03f,Dk(fc,1.18f)); Pop(); }
      for(int k=0;k<4;k++) if(WallAt(x+FDX[k],y+FDZ[k])){ for(int s=0;s<5;s++){ float o=-0.4f+s*0.2f; float px=cx+FDX[k]*0.32f+(FDX[k]?0:o), pz=cz+FDZ[k]*0.32f+(FDZ[k]?0:o);
        Box(px,0.007f,pz,FDX[k]?0.07f:0.19f,0.014f,FDZ[k]?0.07f:0.19f,s%2?Color{30,30,30,255}:Color{176,142,40,255}); } }
    } break;
    case RT_ENGINE: Box(cx,0.004f,cz,0.9f,0.008f,0.9f,Dk(fc,1.3f)); if(near) for(int i=0;i<4;i++) Box(x+(i%2?0.86f:0.14f),0.01f,y+(i<2?0.14f:0.86f),0.06f,0.02f,0.06f,{70,66,62,255}); break;
    case RT_LAB: Box(cx,0.004f,cz,0.025f,0.008f,0.97f,Dk(fc,0.8f)); Box(cx,0.004f,cz,0.97f,0.008f,0.025f,Dk(fc,0.8f)); if(fh%9==0){ Box(cx,0.006f,cz,0.5f,0.012f,0.5f,Mx(fc,{90,200,210,255},0.35f)); Box(cx,0.01f,cz,0.3f,0.012f,0.3f,fc); } break;
    case RT_BRIDGE: Box(cx,0.004f,cz,0.8f,0.008f,0.8f,Dk(fc,1.25f)); if(y%2==0) Box(cx,0.006f,y+0.03f,1.0f,0.012f,0.03f,Accent(RT_BRIDGE),K_EMIT); break;
    case RT_ARMORY: Box(cx,0.004f,cz,0.86f,0.008f,0.86f,Dk(fc,0.9f)); if(near) for(int i=0;i<6;i++){ Push(x+0.22f+(i%3)*0.28f,0.01f,y+0.3f+(i/3)*0.4f,(i%2)?35.f:-35.f); Box(0,0,0,0.12f,0.012f,0.035f,Dk(fc,1.2f)); Pop(); }
      if(Hash(c.room+11,3)%2? x%4==0 : y%4==0){ Color rc=Dk(Accent(RT_ARMORY),0.8f); bool vx=Hash(c.room+11,3)%2; Box(cx,0.008f,cz,vx?0.06f:1.0f,0.016f,vx?1.0f:0.06f,rc); } break;
    case RT_HYDRO: Box(cx,0.004f,cz,0.97f,0.008f,0.03f,Dk(fc,0.6f)); if(fh%4==0) Box(x+0.3f+(fh>>5)%4*0.1f,0.008f,y+0.3f+(fh>>7)%4*0.1f,0.4f,0.01f,0.3f,{120,170,190,90},K_TRANS);
      if(fh%6==1){ Box(cx,0.006f,cz,0.3f,0.012f,0.3f,{24,28,26,255}); for(int i=0;i<3;i++) Box(cx-0.09f+i*0.09f,0.012f,cz,0.03f,0.012f,0.26f,{90,100,96,255}); } break;
    default: break; }
}

// ---- per-environment floor dressing (after the room-theme floor)
static void Crack(float cx,float cz,uint32_t h,Color k,float y=0.02f){
  Push(cx,y,cz,(float)(h%180)); float px=-0.35f, pz=0;
  for(int i=0;i<6;i++){ float a=((int)(Hash(h,i)%60)-30.f); float L=0.14f; Push(px,0,pz,a); Box(0,0,L/2,0.022f,0.008f,L,k); Pop(); px+=sinf(a*DEG2RAD)*L+0.02f; pz+=cosf(a*DEG2RAD)*L-0.07f;
    if(i==2){ Push(px,0,pz,a+70); Box(0,0,0.08f,0.018f,0.008f,0.16f,k); Pop(); } }
  Pop();
}
static void EnvFloor(const Cell& c,int x,int y){
  float cx=x+0.5f, cz=y+0.5f; uint32_t fh=Hash(x*9+2,y*5+1); bool near=Near(); bool plain=!c.deco&&!c.p;
  switch(MS.env){
  case ENV_HULL:
    if(fh%4==0&&!c.deco){ Push(cx+((int)(fh%20)-10)/100.f,0.004f,cz+((int)((fh>>5)%20)-10)/100.f,(float)(fh%180)); Frust(0,0,0,0.36f,0.25f,0.35f,0.24f,0.008f,8,{24,26,42,255});
      Color nc=NeonCol(fh>>9); Box(-0.1f,0.006f,0,0.05f,0.006f,0.36f,Dk(nc,0.5f),K_EMIT); Box(0.08f,0.006f,0.04f,0.03f,0.006f,0.24f,Dk(NeonCol((fh>>9)+1),0.4f),K_EMIT);
      if(near){ float ph=fmodf(TT*0.7f+(fh%10)*0.1f,1.f); Frust(0.1f,0.008f,-0.06f,0.02f+ph*0.12f,0.02f+ph*0.12f,0.02f+ph*0.12f,0.02f+ph*0.12f,0.004f,8,{170,190,230,(unsigned char)(120*(1-ph))},K_TRANS); } Pop(); }
    else if(fh%5==1&&near&&!c.deco){ for(int i=0;i<3;i++){ uint32_t q=Hash(fh,i); Push(x+0.2f+(q%60)/100.f,0.006f,y+0.2f+((q>>8)%60)/100.f,(float)(q%180)); Box(0,0,0,0.1f,0.006f,0.13f,i%2?Color{200,190,170,255}:Color{200,80,120,255}); Pop(); } }
    if(StallAt(x,y)&&near) StallClutter(cx,cz,WallSide(x,y),fh);
    break;
  case ENV_CRYO:
    if(c.rt==RT_HALL||c.rt==RT_BRIDGE||c.rt==RT_QUARTERS||c.rt==RT_MESS){ Box(cx,0.004f,(float)y+0.015f,1.0f,0.008f,0.022f,GOLDT); Box((float)x+0.015f,0.004f,cz,0.022f,0.008f,1.0f,GOLDT); }
    if(fh%5==0&&plain){ Push(cx,0.006f,cz,45); Box(0,0,0,0.42f,0.01f,0.42f,GOLDT); Box(0,0.004f,0,0.36f,0.01f,0.36f,JADE); Box(0,0.008f,0,0.12f,0.01f,0.12f,GOLDT); Pop(); }
    else if(fh%3==1&&near){ for(int i=0;i<2;i++){ Push(x+0.3f+i*0.35f,0.005f,cz,(float)(fh%60)+30+i*25); Box(0,0,0,0.012f,0.006f,0.6f,{170,172,170,255}); Pop(); } }
    break;
  case ENV_BIO:
    if(fh%4==0){ float yaw=(float)(fh%180); for(int r=0;r<1+(int)(fh>>8)%2;r++){ Push(cx,0.025f,cz,yaw+r*70); float px=-0.15f+r*0.2f, pz=-0.52f, a=0;
        for(int s=0;s<5;s++){ a+=((int)(Hash(fh+r,s)%40)-20.f); float L=0.24f; float rr=0.05f-s*0.005f; PipeA(px,0,pz,a,L+0.02f,rr,{82,60,40,255},K_SOLID,5); Sph(px,0,pz,rr*1.05f,2,5,{82,60,40,255}); px+=sinf(a*DEG2RAD)*L; pz+=cosf(a*DEG2RAD)*L; } Pop(); } }
    if(fh%3==1&&near){ for(int i=0;i<3;i++){ uint32_t q=Hash(fh,i+3); Push(x+0.2f+(q%60)/100.f,0.006f,y+0.2f+((q>>8)%60)/100.f,(float)(q%90)); Frust(0,0,0,0.14f,0.1f,0.13f,0.09f,0.01f,6,i%2?Color{52,98,44,255}:Color{64,116,52,255}); Pop(); } }
    if(fh%5==2&&near) Crack(cx,cz,fh,{22,24,20,255});
    if(FungusAt(x,y)) Fungus(cx,0,cz,fh);
    if(fh%3==2&&!c.p){ for(int i=0;i<4;i++){ Push(x+0.3f+(i%2)*0.4f,0,y+0.3f+(i/2)*0.4f,i*80.f+fh%50); Rot(45,1,0,0); Frust(0,0,0,0.008f,0.008f,0.05f,0.012f,0.24f,4,i%2?Color{70,150,60,255}:Color{50,120,48,255}); Pop(); } }
    break;
  case ENV_FOUNDRY:
    if(fh%4==0&&!c.deco){ Push(cx+((int)(fh%16)-8)/100.f,0.008f,cz,(float)(fh%20)-10); Color pc= (fh>>4)%2? Color{120,70,40,255}:Color{88,88,86,255}; Box(0,0,0,0.48f,0.016f,0.4f,pc);
      if(near) for(int b=0;b<4;b++) Box(b%2?0.2f:-0.2f,0.01f,b<2?0.16f:-0.16f,0.03f,0.012f,0.03f,Dk(pc,0.6f)); Pop(); }
    else if(fh%7==1&&!c.deco){ Push(cx,0.006f,cz,(float)(fh%90)); Frust(0,0,0,0.3f,0.22f,0.29f,0.21f,0.008f,7,{24,18,14,255}); Pop(); }
    if(FireBarrelAt(x,y)){ int k=WallSide(x,y); FireBarrel(cx+FDX[k]*0.18f,cz+FDZ[k]*0.18f,fh); }
    break;
  case ENV_SCRAP:
    if(fh%2==0&&near) Crack(cx,cz,fh,{70,66,54,255});
    if(fh%3==1&&!c.deco){ for(int i=0;i<3;i++){ uint32_t q=Hash(fh,i+11); Push(x+0.25f+(q%50)/100.f,0.006f,y+0.25f+((q>>7)%50)/100.f,(float)(q%180)); float r=0.1f+((q>>12)%10)/100.f; Frust(0,0,0,r*1.4f,r,r*1.35f,r*0.95f,0.01f,7,i%2?Color{212,208,192,255}:Color{196,192,174,255}); Pop(); } }
    if(WardFloorAt(x,y)){ float p=0.6f+0.4f*sinf(TT*2.2f+fh%20); Color yl=Dk({255,226,70,255},p);
      ScriptRing(cx,0.012f,cz,0.36f,TT*12,0,fh,yl,16); ScriptRing(cx,0.012f,cz,0.22f,-TT*20,0,fh+5,yl,10); Push(cx,0.014f,cz,(float)(fh%90)); Glyphs(0,0,0,0.14f,0.14f,fh,yl,K_EMIT); Pop();
      Frust(cx,0,cz,0.36f,0.36f,0.36f,0.36f,0.6f,10,{255,230,90,(unsigned char)(18+14*p)},K_TRANS); }
    break;
  case ENV_REACTOR: {
    float p=0.5f+0.5f*sinf(TT*2.0f-(x+y)*0.45f); Color vc=Dk(EL().stripe,0.35f+0.6f*p);
    if(x%4==0) Box((float)x+0.02f,0.005f,cz,0.04f,0.01f,1.0f,vc,K_EMIT);
    if(y%4==0) Box(cx,0.005f,(float)y+0.02f,1.0f,0.01f,0.04f,vc,K_EMIT);
    if(RingFloorAt(x,y)){ ScriptRing(cx,0.012f,cz,0.34f,TT*15,0,fh,{110,60,220,255},16); Cyl(cx,0,cz,0.12f,0.12f,0.02f,8,Dk({100,120,240,255},0.6f+0.4f*p),K_EMIT);
      if(fh%2==0){ float fy=1.3f+sinf(TT*1.2f+fh)*0.08f; ScriptRing(cx,fy,cz,0.32f,-TT*45,0,fh+3,{130,70,235,255},14); ScriptRing(cx,fy,cz,0.22f,TT*70,0,fh+9,{70,110,235,255},10);
        Frust(cx,0,cz,0.12f,0.12f,0.02f,0.02f,1.3f,8,{150,120,255,40},K_TRANS); } }
    break; }
  }
}
// ---- Overgrowth time pockets: a shimmering dome over the tile, cold blue (slow) or flickering gold (fast)
static void RingXZ(float cx,float y,float cz,float r,int n,float th,Color c,int k){
  for(int i=0;i<n;i++){ float a=i*2*PI/n; Push(cx+cosf(a)*r,y,cz+sinf(a)*r,-a*RAD2DEG); Box(0,0,0,0.02f,th,2*PI*r/n*1.02f,c,k); Pop(); }
}
static void TimePocket(int x,int y,int tz){
  float cx=x+0.5f, cz=y+0.5f; bool slow= tz==1; float ph=Hf(x,y)*6.28f;
  Color base= slow? Color{120,180,255,255} : Color{255,196,70,255};
  float fl= slow? 0.5f+0.5f*sinf(TT*0.7f+ph) : 0.5f+0.5f*sinf(TT*19+ph)*sinf(TT*7.3f+ph*2);
  if(PASS==K_TRANS){
    Color d=base; d.a=(unsigned char)(40+30*fl); Push(cx,0,cz,0,1,1.45f,1); Sph(0,0,0,0.47f,4,9,d,K_TRANS); Pop();
    Color col=Mx(base,WHITE,0.3f); col.a=(unsigned char)(22+20*fl); Cyl(cx,0,cz,0.16f,0.26f,1.1f,8,col,K_TRANS);
    for(int i=0;i<3;i++){ float u=fmodf(TT*(slow?0.16f:1.6f)+i/3.f+ph,1.f); Color rc=Mx(base,WHITE,0.45f); rc.a=(unsigned char)(150*(1-u));
      float yy= slow? 0.03f+u*0.55f : 0.03f+u*0.6f; float rr=0.46f*sqrtf(std::max(0.f,1.f-(yy/0.68f)*(yy/0.68f)))*(slow?1.f:0.95f);
      RingXZ(cx,yy,cz,std::max(0.05f,rr),12,0.018f,rc,K_TRANS); } }
  if(PASS==K_EMIT){
    Color rc=Dk(base,0.45f+0.3f*fl); RingXZ(cx,0.01f,cz,0.45f,16,0.008f,rc,K_EMIT);
    for(int i=0;i<5;i++){ uint32_t q=Hash(x*7+i,y*3+i); float a= slow? (q%628)/100.f+TT*0.15f : (q%628)/100.f+TT*(4+i); float r=0.12f+(q>>10)%25/100.f;
      float yy= slow? 0.2f+((q>>4)%40)/100.f+sinf(TT*0.4f+i)*0.03f : 0.1f+fmodf(((q>>4)%60)/100.f+TT*1.5f,0.6f);
      float s= slow? 0.03f : 0.022f; Box(cx+cosf(a)*r,yy,cz+sinf(a)*r,s,s,s,Mx(base,WHITE,0.5f),K_EMIT); } }
}

// ---- floor decoration (non-blocking)
static void DrawDeco(const Cell& c,int x,int y){
  float cx=x+0.5f, cz=y+0.5f; uint32_t h=Hash(x*17+5,y*29+3); bool near=Near();
  auto same=[&](int k){ int nx=x+FDX[k], ny=y+FDZ[k]; return InB(nx,ny)&&At(nx,ny).deco==c.deco; };
  switch(c.deco){
    case DC_RUG: { uint32_t rh=Hash(c.room+101,7); static const Color RC[5]={{120,40,40,255},{40,70,110,255},{110,90,40,255},{60,90,60,255},{90,50,100,255}};
      Color rc=RC[rh%5], bc=Mx(rc,{220,200,150,255},0.45f);
      float l= same(1)?0:0.08f, r= same(0)?0:0.08f, n= same(3)?0:0.08f, s= same(2)?0:0.08f;
      float x0=x+l, x1=x+1-r, z0=y+n, z1=y+1-s; Box((x0+x1)/2,0.022f,(z0+z1)/2,x1-x0,0.016f,z1-z0,rc);
      if(!same(1)) Box(x0+0.05f,0.032f,(z0+z1)/2,0.05f,0.01f,z1-z0,bc); if(!same(0)) Box(x1-0.05f,0.032f,(z0+z1)/2,0.05f,0.01f,z1-z0,bc);
      if(!same(3)) Box((x0+x1)/2,0.032f,z0+0.05f,x1-x0,0.01f,0.05f,bc); if(!same(2)) Box((x0+x1)/2,0.032f,z1-0.05f,x1-x0,0.01f,0.05f,bc);
      if((x+y)%2==0){ Push(cx,0.032f,cz,45); Box(0,0,0,0.2f,0.01f,0.2f,bc); Pop(); } } break;
    case DC_HAZARD: { Push(cx,0.024f,cz,45); for(int i=-3;i<=3;i++){ float d=i*0.13f; float L=std::min(1.2f,2*(0.44f*1.4142f-fabsf(d))-0.1f); if(L<=0.02f) continue; Box(d,0,0,0.13f,0.012f,L,(i&1)?Color{30,30,30,255}:Color{220,180,40,255}); } Pop(); } break;
    case DC_CABLE: { bool ax=h%2; Color cc[2]={{30,30,34,255},{(unsigned char)(h%2?170:50),(unsigned char)(h%2?60:90),(unsigned char)(h%2?40:170),255}};
      for(int w=0;w<2;w++) for(int i=0;i<5;i++){ float a=i*0.2f; auto off=[&](float u){ return sinf(u*6.28f+w*1.7f+(h%7))*0.16f+(w?0.09f:-0.09f); };
        float o=off(a), o2=off(a+0.2f); float L=sqrtf(0.04f+(o2-o)*(o2-o))+0.03f;
        if(ax) Push(x+a+0.1f,0.03f,cz+(o+o2)/2,atan2f(0.2f,o2-o)*RAD2DEG); else Push(cx+(o+o2)/2,0.03f,y+a+0.1f,atan2f(o2-o,0.2f)*RAD2DEG);
        Box(0,0,0,0.05f,0.04f,L,cc[w]); Pop(); } } break;
    case DC_DRAIN: Cyl(cx,0.0f,cz,0.24f,0.24f,0.022f,8,{60,64,70,255}); Cyl(cx,0.0f,cz,0.19f,0.19f,0.024f,8,{14,16,18,255}); for(int i=0;i<4;i++) Box(cx-0.12f+i*0.08f,0.022f,cz,0.025f,0.012f,0.34f,{80,86,92,255}); break;
    case DC_PAPERS: for(int i=0;i<5;i++){ uint32_t s=Hash(h+i,3); Push(x+0.2f+(s%60)/100.f,0.022f+i*0.003f,y+0.2f+((s>>8)%60)/100.f,(float)(s%180)); Box(0,0,0,0.16f,0.006f,0.21f,i%3?Color{220,216,200,255}:Color{200,200,170,255}); if(near&&i%2==0) Box(0,0.004f,0,0.11f,0.004f,0.012f,{80,80,90,255}); Pop(); } break;
    case DC_BONES: { Push(cx,0,cz,(float)(h%360)); Color bn={214,204,180,255}; Sph(0.18f,0.08f,0.1f,0.08f,2,5,bn); Box(0.18f,0.07f,0.17f,0.07f,0.04f,0.03f,{40,30,26,255});
      for(int i=0;i<2;i++){ Push(-0.15f+i*0.12f,0.035f,-0.1f+i*0.1f,(float)((h>>(i*4))%120)); Box(0,0,0,0.045f,0.04f,0.36f,bn); Box(0,0,0.18f,0.08f,0.06f,0.06f,bn); Box(0,0,-0.18f,0.08f,0.06f,0.06f,bn); Pop(); }
      for(int i=0;i<4;i++) Box(-0.1f+i*0.06f,0.03f,0.22f,0.03f,0.03f,0.2f,bn); Pop(); } break;
    case DC_OIL: { Push(cx,0.022f,cz,(float)(h%90)); Frust(0,0,0,0.27f,0.2f,0.26f,0.19f,0.008f,7,{26,22,24,255}); Frust(0.24f,0,0.16f,0.1f,0.08f,0.1f,0.08f,0.008f,5,{26,22,24,255}); Pop();
      Push(cx,0.032f,cz,(float)(h%90)+30); Box(0.05f,0,-0.04f,0.2f,0.004f,0.06f,{120,90,160,110},K_TRANS); Box(-0.08f,0,0.06f,0.14f,0.004f,0.05f,{80,160,150,90},K_TRANS); Pop(); } break;
    case DC_ARROW: { Push(cx,0.024f,cz,(float)((h%4)*90)); Color ac= h%3? Color{220,200,70,255}:Color{220,224,230,255}; Box(0,0,-0.08f,0.1f,0.012f,0.42f,ac);
      for(int s=-1;s<=1;s+=2){ Push(s*0.085f,0,0.2f,-s*45.f); Box(0,0,0,0.08f,0.012f,0.26f,ac); Pop(); } Pop(); } break;
    case DC_GRILLE: { bool ax=h%2; Box(cx,0.012f,cz,0.7f,0.024f,0.7f,{70,74,82,255}); Box(cx,0.014f,cz,0.6f,0.026f,0.6f,{12,12,14,255});
      for(int i=0;i<5;i++){ float o=-0.24f+i*0.12f; Box(ax?cx+o:cx,0.03f,ax?cz:cz+o,ax?0.04f:0.6f,0.012f,ax?0.6f:0.04f,{96,100,110,255}); } } break;
    case DC_LIGHTSTRIP: { bool ax= same(0)||same(1) ? true : (same(2)||same(3)) ? false : (h%2); Color lc=EL().lamp;
      Box(cx,0.015f,cz,ax?1.0f:0.14f,0.03f,ax?0.14f:1.0f,{40,42,48,255}); Box(cx,0.032f,cz,ax?1.0f:0.07f,0.012f,ax?0.07f:1.0f,Mx(lc,WHITE,0.2f*(0.5f+0.5f*sinf(TT*2+x+y))),K_EMIT); } break;
    case DC_CRACKS: { Push(cx,0.02f,cz,(float)(h%180)); Color k={20,20,22,255}; float a=0; float px=-0.35f, pz=0;
      for(int i=0;i<6;i++){ float ang=((Hash(h,i)%60)-30.f); a=ang; float L=0.14f; Push(px,0,pz,a); Box(0,0,L/2,0.025f,0.008f,L,k); Pop(); px+=sinf(a*DEG2RAD)*L+0.02f; pz+=cosf(a*DEG2RAD)*L-0.07f;
        if(i==2){ Push(px,0,pz,a+70); Box(0,0,0.08f,0.02f,0.008f,0.16f,k); Pop(); } } Pop(); } break;
    case DC_SEAT: { float yw=(float)((h%4)*90); for(int k=0;k<4;k++){ int nx=x+FDX[k], ny=y+FDZ[k]; if(!InB(nx,ny)) continue; int p=At(nx,ny).p; if(p==PR_TABLE||p==PR_BENCH||p==PR_CONSOLE||p==PR_TERMINAL){ yw=atan2f((float)FDX[k],(float)FDZ[k])*RAD2DEG; break; } }
      Push(cx,0,cz,yw); Color sc= Hash(c.room+5,3)%2? Color{150,60,50,255}:Color{60,80,110,255}, mt={70,74,84,255};
      if(h%3==0){ Cyl(0,0,0,0.04f,0.12f,0.02f,6,mt); Cyl(0,0,0,0.025f,0.025f,0.3f,5,mt); Cyl(0,0.3f,0,0.15f,0.14f,0.05f,8,sc); }
      else { for(int i=0;i<4;i++) Box((i%2?0.14f:-0.14f),0.15f,(i<2?0.14f:-0.14f),0.03f,0.3f,0.03f,mt); Box(0,0.31f,0,0.34f,0.04f,0.34f,sc); Box(0,0.52f,-0.15f,0.32f,0.36f,0.04f,mt); Box(0,0.56f,-0.13f,0.28f,0.2f,0.02f,sc); }
      Pop(); } break;
  }
}

static Color TankCol(int x,int y){ static const Color TC[4]={{80,230,190,255},{130,240,90,255},{240,170,60,255},{120,170,255,255}}; return TC[Hash(x*7,y*3+1)%4]; }
static void DrawPropBody(const Cell& c,int x,int y,float cx,float cz,bool near,uint32_t h);
static void DrawProp(int x,int y){
  const Cell& c=At(x,y); if(!c.p) return; float cx=x+0.5f, cz=y+0.5f; bool near=Near(); uint32_t h=Hash(x*5+3,y*11+7);
  // tall furniture between the camera and the player is squashed, like the cut walls
  bool tall= c.p==PR_TANK||c.p==PR_SHELF||c.p==PR_BUNK||c.p==PR_MACHINE||c.p==PR_LOCKER||c.p==PR_CONSOLE||c.p==PR_PLANTER;
  bool squash= tall&&Cut(cx,cz); if(squash) Push(0,0,0,0,1,0.4f,1);
  if(!(R3D_PropHook&&R3D_PropHook(x,y,PASS))) DrawPropBody(c,x,y,cx,cz,near,h);
  if(squash) Pop();
}
static void DrawPropBody(const Cell& c,int x,int y,float cx,float cz,bool near,uint32_t h){
  switch(c.p){
    case PR_CRATE: { Push(cx,0,cz,Hf(x,y)*30-15); Color wc= h%4==0?Color{90,110,90,255}:Color{150,104,52,255}, bd=Dk(wc,0.6f);
      Box(0,0.25f,0,0.62f,0.5f,0.62f,wc); for(int i=0;i<2;i++){ Box(0,0.06f+i*0.38f,0,0.64f,0.06f,0.64f,bd); } Box(0,0.25f,0,0.08f,0.52f,0.64f,bd);
      if(near){ for(int i=0;i<4;i++) Box((i%2?0.3f:-0.3f),0.25f,(i<2?0.3f:-0.3f),0.05f,0.52f,0.05f,bd); Box(-0.17f,0.3f,0.315f,0.16f,0.12f,0.01f,{220,214,190,255}); Box(-0.17f,0.3f,0.321f,0.1f,0.02f,0.005f,{40,40,40,255}); Box(0,0.505f,0,0.5f,0.01f,0.05f,Dk(wc,0.8f)); Box(0,0.505f,0.15f,0.5f,0.01f,0.05f,Dk(wc,0.8f)); }
      if(h%5==0){ Push(0.08f,0.5f,0.05f,(float)(h%40)); Box(0,0.11f,0,0.3f,0.22f,0.3f,Dk(wc,1.08f)); Box(0,0.11f,0,0.06f,0.23f,0.31f,bd); Pop(); }
      Pop(); } break;
    case PR_COVER: Push(cx,0,cz,Hf(x,y)<0.5f?0:90); Box(0,0.22f,0,0.85f,0.44f,0.3f,{96,100,108,255}); Box(0,0.46f,0,0.87f,0.05f,0.32f,{200,170,50,255});
      if(near){ for(int s=-1;s<=1;s+=2){ for(int i=0;i<3;i++) Box(-0.3f+i*0.3f,0.22f,s*0.155f,0.12f,0.3f,0.01f,i%2?Color{30,30,30,255}:Color{200,170,50,255}); for(int i=0;i<4;i++) Box(-0.39f+i*0.26f,0.06f,s*0.16f,0.03f,0.03f,0.01f,{60,62,68,255}); } Box(0.44f,0.22f,0,0.04f,0.36f,0.34f,{70,74,80,255}); Box(-0.44f,0.22f,0,0.04f,0.36f,0.34f,{70,74,80,255}); }
      Pop(); break;
    case PR_BARREL: Cyl(cx,0,cz,0.22f,0.22f,0.62f,8,{170,40,30,255}); Cyl(cx,0.2f,cz,0.23f,0.23f,0.06f,8,{220,180,60,255}); Cyl(cx,0.44f,cz,0.23f,0.23f,0.03f,8,{120,30,24,255}); Cyl(cx,0.04f,cz,0.23f,0.23f,0.03f,8,{120,30,24,255}); Cyl(cx,0.62f,cz,0.18f,0.22f,0.04f,8,{120,30,24,255});
      if(near){ Cyl(cx+0.08f,0.66f,cz+0.05f,0.04f,0.04f,0.03f,6,{200,200,200,255}); Push(cx,0.32f,cz,Hf(x,y)*360); Box(0,0,0.215f,0.16f,0.14f,0.02f,{230,200,60,255}); Frust(0,-0.04f,0.227f,0.05f,0.01f,0,0,0.08f,3,{30,30,30,255}); Pop(); } break;
    case PR_GAS: Cyl(cx,0,cz,0.17f,0.17f,0.7f,6,{80,150,60,255}); Cyl(cx,0.7f,cz,0.04f,0.17f,0.12f,6,{60,110,46,255}); Box(cx,0.86f,cz,0.08f,0.05f,0.08f,{180,180,190,255});
      if(near){ Cyl(cx,0.45f,cz,0.18f,0.18f,0.08f,6,{220,220,200,255}); Box(cx,0.89f,cz,0.18f,0.02f,0.03f,{200,40,30,255}); Cyl(cx,0.15f,cz,0.18f,0.18f,0.03f,6,{50,50,50,255}); } break;
    case PR_TERMINAL: { bool live=c.ps<2; bool w; float yw=FaceYaw(x,y,&w); Push(cx,0,cz,yw); float bz=w?-0.1f:0; Color sc= live?(c.ps==1?Color{80,200,255,255}:Color{80,240,120,255}):Color{20,24,28,255};
      Box(0,0.4f,bz,0.5f,0.8f,0.3f,{70,74,84,255}); Box(0,0.62f,bz+0.16f,0.4f,0.26f,0.02f,Dk(sc,0.5f),live?K_EMIT:K_SOLID);
      if(live&&near) for(int r=0;r<4;r++) Box(-0.05f+((h>>r)%3)*0.03f,0.71f-r*0.055f,bz+0.172f,0.2f+((h>>(r+3))%3)*0.04f,0.02f,0.005f,sc,K_EMIT);
      Box(0,0.38f,bz+0.2f,0.46f,0.05f,0.16f,{50,54,62,255});
      if(near){ for(int i=0;i<5;i++) Box(-0.16f+i*0.08f,0.41f,bz+0.21f,0.06f,0.015f,0.1f,{90,94,104,255}); for(int i=0;i<3;i++) Box(0.253f,0.25f+i*0.08f,bz,0.01f,0.03f,0.2f,{30,32,36,255}); Box(0,0.82f,bz,0.52f,0.04f,0.32f,{56,60,70,255}); Box(0.17f,0.84f,bz-0.08f,0.04f,0.05f,0.04f,live?Color{255,170,50,255}:Color{50,40,30,255},live?K_EMIT:K_SOLID); }
      Pop(); } break;
    case PR_GENERATOR: { bool live=c.ps!=9; Box(cx,0.3f,cz,0.72f,0.6f,0.72f,{78,82,94,255}); Cyl(cx,0.6f,cz,0.18f,0.18f,0.3f,6,{110,114,126,255});
      Sph(cx,0.95f,cz,0.12f+(live?0.02f*sinf(TT*6):0),2,6,live?Color{110,240,255,255}:Color{40,50,60,255},live?K_EMIT:K_SOLID);
      for(int i=0;i<4;i++) Box(cx+(i%2?0.37f:-0.37f),0.3f,cz+(i<2?0.2f:-0.2f),0.03f,0.4f,0.05f,{200,170,50,255});
      if(near){ Box(cx,0.05f,cz,0.8f,0.1f,0.8f,{50,52,60,255}); for(int s=-1;s<=1;s+=2){ for(int i=0;i<4;i++) Box(cx-0.15f+i*0.1f,0.32f,cz+s*0.365f,0.05f,0.3f,0.01f,{40,42,50,255}); }
        Cyl(cx,0.78f,cz,0.22f,0.22f,0.04f,6,{200,170,50,255}); for(int i=0;i<3;i++) Box(cx+0.365f,0.5f-i*0.07f,cz,0.01f,0.04f,0.04f,live&&Blink(1.5f,i*0.3f)?Color{90,255,140,255}:Color{40,60,40,255},K_EMIT);
        PipeA(cx-0.36f,0.15f,cz-0.3f,-90,0.5f,0.04f,{30,30,34,255}); } } break;
    case PR_LOCKER: { bool open=c.ps!=1; bool w; float yw=FaceYaw(x,y,&w); Push(cx,0,cz,yw); float bz=w?-0.1f:0; Color lc={80,96,112,255};
      Box(0,0.52f,bz,0.5f,1.04f,0.36f,lc); if(open){ Box(0,0.52f,bz+0.17f,0.44f,0.96f,0.01f,{24,26,30,255}); Push(0.22f,0,bz+0.18f,-70); Box(0,0.52f,0.2f,0.03f,0.96f,0.4f,{90,106,122,255}); Pop(); Box(0,0.62f,bz+0.05f,0.4f,0.02f,0.26f,{60,64,70,255}); }
      else { Box(0,0.52f,bz+0.185f,0.02f,0.9f,0.01f,{40,44,52,255}); if(near){ for(int i=0;i<3;i++){ Box(-0.12f,0.88f-i*0.04f,bz+0.185f,0.14f,0.015f,0.01f,{40,44,52,255}); Box(0.12f,0.88f-i*0.04f,bz+0.185f,0.14f,0.015f,0.01f,{40,44,52,255}); } Box(-0.05f,0.55f,bz+0.19f,0.02f,0.1f,0.02f,{180,184,190,255}); Box(0.05f,0.55f,bz+0.19f,0.02f,0.1f,0.02f,{180,184,190,255}); Box(-0.12f,0.7f,bz+0.188f,0.1f,0.05f,0.005f,{220,214,190,255}); } }
      if(near) for(int i=0;i<4;i++) Box((i%2?0.2f:-0.2f),0.02f,bz+(i<2?0.14f:-0.14f),0.05f,0.04f,0.05f,{40,42,48,255});
      Pop(); } break;
    case PR_MEDST: { bool live=!c.ps; bool w; float yw=FaceYaw(x,y,&w); Push(cx,0,cz,yw); float bz=w?-0.1f:0;
      Box(0,0.45f,bz,0.5f,0.9f,0.34f,{210,214,220,255}); Box(0,0.62f,bz+0.175f,0.08f,0.24f,0.01f,{200,40,40,255}); Box(0,0.62f,bz+0.175f,0.24f,0.08f,0.01f,{200,40,40,255});
      Box(0,0.92f,bz,0.3f,0.04f,0.2f,live?Color{120,255,170,255}:Color{40,40,40,255},live?K_EMIT:K_SOLID);
      if(near){ Box(0,0.3f,bz+0.22f,0.4f,0.03f,0.12f,{170,176,184,255}); Cyl(0.3f,0,bz,0.015f,0.015f,1.1f,4,{150,154,160,255}); Box(0.3f,1.08f,bz+0.04f,0.1f,0.14f,0.04f,{180,220,240,150},K_TRANS); Box(-0.12f,0.82f,bz+0.175f,0.12f,0.06f,0.01f,live?Color{120,255,170,255}:Color{30,30,30,255},live?K_EMIT:K_SOLID); }
      Pop(); } break;
    case PR_PIPE: { bool broken=c.ps!=0; if(!broken) PipeA((float)x,0.3f,cz,90,1.0f,0.08f,{130,96,60,255},K_SOLID,6); else { PipeA((float)x,0.3f,cz,90,0.4f,0.08f,{130,96,60,255}); PipeA(x+0.6f,0.3f,cz,90,0.4f,0.08f,{130,96,60,255});
        for(int i=0;i<3;i++) Box(cx+sinf(TT*9+i)*0.08f,0.3f+fmodf(TT*1.5f+i*0.33f,1.f)*0.4f,cz,0.06f,0.06f,0.06f,{200,220,210,140},K_TRANS); }
      Box(x+0.06f,0.3f,cz,0.06f,0.2f,0.2f,{90,70,46,255}); Box(x+0.94f,0.3f,cz,0.06f,0.2f,0.2f,{90,70,46,255}); for(int i=0;i<2;i++) Box(x+0.06f+i*0.88f,0.12f,cz,0.08f,0.24f,0.08f,{50,52,58,255});
      if(near&&!broken){ Push(cx,0.3f,cz,0); Box(0,0.12f,0,0.03f,0.12f,0.03f,{60,60,60,255}); Cyl(0,0.19f,0,0.09f,0.09f,0.025f,6,{190,40,30,255}); Pop(); Cyl(cx-0.25f,0.3f-0.1f,cz,0.1f,0.1f,0.2f,6,{110,80,50,255}); } } break;
    case PR_TABLE: if(!c.ps){ Box(cx,0.42f,cz,0.8f,0.06f,0.6f,{120,86,56,255}); for(int i=0;i<4;i++) Box(cx+(i%2?0.34f:-0.34f),0.2f,cz+(i<2?0.24f:-0.24f),0.06f,0.4f,0.06f,{70,52,36,255});
        if(near){ Box(cx,0.385f,cz,0.8f,0.02f,0.62f,{90,64,42,255}); for(int i=0;i<3;i++){ uint32_t s=Hash(h,i); float ix=cx-0.25f+(s%50)/100.f, iz=cz-0.18f+((s>>8)%36)/100.f;
            if(s%3==0) Cyl(ix,0.45f,iz,0.08f,0.08f,0.015f,8,{210,210,200,255}); else if(s%3==1) Cyl(ix,0.45f,iz,0.035f,0.03f,0.09f,6,{(unsigned char)(150+s%80),80,60,255}); else { Push(ix,0.455f,iz,(float)(s%90)); Box(0,0,0,0.16f,0.01f,0.21f,{220,216,200,255}); Pop(); } } } }
      else { Box(cx,0.32f,cz+0.25f,0.8f,0.6f,0.06f,{120,86,56,255}); for(int i=0;i<2;i++) Box(cx+(i?0.34f:-0.34f),0.4f,cz,0.06f,0.06f,0.4f,{70,52,36,255}); } break;
    case PR_CORE: { Box(cx,0.15f,cz,0.5f,0.3f,0.5f,{60,64,74,255}); Push(cx,0.75f+sinf(TT*2)*0.06f,cz,TT*70); Sph(0,0,0,0.22f,2,4,{110,220,255,255},K_EMIT); Pop();
      Push(cx,0.75f,cz,-TT*40); Box(0,0,0,0.7f,0.02f,0.04f,{140,230,255,180},K_TRANS); Box(0,0,0,0.04f,0.02f,0.7f,{140,230,255,180},K_TRANS); Pop();
      Cyl(cx,0,cz,0.4f,0.42f,0.06f,8,{40,42,50,255}); for(int i=0;i<4;i++){ Push(cx,0,cz,i*90.f+45); Box(0,0.2f,0.27f,0.06f,0.4f,0.06f,{80,84,96,255}); Box(0,0.42f,0.24f,0.05f,0.06f,0.1f,{110,220,255,255},K_EMIT); Pop(); }
      Box(cx,0.301f,cz,0.3f,0.01f,0.3f,{110,220,255,255},K_EMIT); } break;
    case PR_CORPSE: Push(cx,0,cz,Hf(x,y)*360); Box(0,0.012f,0,0.7f,0.012f,0.9f,{90,14,12,255}); Box(0,0.07f,0,0.32f,0.12f,0.46f,{80,70,64,255}); Box(0,0.08f,0.32f,0.18f,0.14f,0.18f,{150,120,100,255});
      Box(0.22f,0.05f,0.12f,0.09f,0.08f,0.36f,{80,70,64,255}); Push(-0.2f,0.05f,0.15f,-40); Box(0,0,0.12f,0.09f,0.08f,0.32f,{80,70,64,255}); Pop();
      Box(0.08f,0.05f,-0.38f,0.11f,0.09f,0.4f,{56,52,50,255}); Push(-0.1f,0.05f,-0.3f,20); Box(0,0,-0.1f,0.11f,0.09f,0.4f,{56,52,50,255}); Pop(); Pop(); break;
    case PR_LOOT: { float b=0.5f+0.5f*sinf(TT*3+x); Push(cx,0,cz,Hf(x,y)*90); Box(0,0.12f,0,0.34f,0.24f,0.26f,{110,90,60,255}); Box(0,0.25f,0,0.36f,0.03f,0.28f,{200,170,60,255});
      Box(-0.09f,0.12f,0,0.04f,0.25f,0.27f,{60,48,34,255}); Box(0.09f,0.12f,0,0.04f,0.25f,0.27f,{60,48,34,255}); Box(0,0.14f,0.135f,0.06f,0.06f,0.01f,{200,200,200,255}); Pop();
      Box(cx,0.42f+b*0.05f,cz,0.08f,0.08f,0.08f,Mx({200,160,60,255},{255,230,120,255},b),K_EMIT); } break;
    case PR_MINE: Cyl(cx,0,cz,0.2f,0.22f,0.06f,8,{50,54,60,255}); Box(cx,0.08f,cz,0.06f,0.03f,0.06f,fmodf(TT,1.f)<0.5f?Color{255,40,30,255}:Color{80,20,20,255},K_EMIT);
      for(int i=0;i<4;i++){ Push(cx,0,cz,i*90.f); Box(0,0.07f,0.13f,0.04f,0.03f,0.04f,{140,140,140,255}); Pop(); } Cyl(cx,0.06f,cz,0.1f,0.12f,0.02f,8,{200,170,50,255}); break;
    // ---- room furniture
    case PR_BUNK: if(c.ps==1){ bool w; float yw=FaceYaw(x,y,&w); Push(cx,0,cz,yw); float bz=w?-0.18f:0; Color fr={190,196,204,255};
        Box(0,0.28f,bz,0.9f,0.08f,0.48f,fr); for(int i=0;i<4;i++) Box((i%2?0.38f:-0.38f),0.13f,bz+(i<2?0.18f:-0.18f),0.04f,0.26f,0.04f,{120,124,130,255});
        for(int i=0;i<4;i++) Cyl((i%2?0.38f:-0.38f),0,bz+(i<2?0.18f:-0.18f),0.04f,0.04f,0.03f,6,{40,40,44,255});
        Box(0,0.35f,bz,0.84f,0.06f,0.42f,{226,232,238,255}); Box(0.12f,0.385f,bz,0.56f,0.03f,0.44f,{120,170,210,255}); Push(-0.3f,0.4f,bz,0); Rot(-18,0,0,1); Box(0,0.04f,0,0.22f,0.06f,0.38f,{236,240,244,255}); Pop();
        Box(-0.46f,0.42f,bz,0.04f,0.3f,0.48f,fr); Box(0.46f,0.36f,bz,0.04f,0.18f,0.48f,fr);
        if(near){ Cyl(-0.4f,0,bz+0.3f,0.015f,0.015f,1.05f,4,{150,154,160,255}); Box(-0.4f,0.98f,bz+0.3f,0.1f,0.14f,0.03f,{180,220,240,150},K_TRANS);
          Box(-0.44f,0.8f,bz-0.2f,0.06f,0.2f,0.2f,{40,44,50,255}); float ph=fmodf(TT*1.1f+Hf(x,y),1.f); Box(-0.405f,0.8f,bz-0.2f,0.01f,0.14f,0.16f,Dk(Color{60,200,110,255},0.5f),K_EMIT); Box(-0.4f,0.8f+(ph<0.15f?0.04f:0),bz-0.28f+ph*0.16f,0.01f,0.02f,0.03f,{180,255,190,255},K_EMIT); }
        Pop(); break; }
      { bool w; float yw=FaceYaw(x,y,&w); Push(cx,0,cz,yw); float bz=w?-0.2f:0; bool dbl=Hash(x,y+7)%2==0; Color fr={70,74,84,255};
      static const Color BL[4]={{120,60,50,255},{60,80,120,255},{80,100,60,255},{130,110,70,255}};
      float ph= dbl?1.15f:0.5f; for(int i=0;i<4;i++) Box((i%2?0.45f:-0.45f),ph/2,bz+(i<2?0.24f:-0.24f),0.05f,ph,0.05f,fr);
      for(int l=0;l<(dbl?2:1);l++){ float yb=0.25f+l*0.6f; Box(0,yb,bz,0.94f,0.05f,0.52f,fr); Box(0,yb+0.06f,bz,0.88f,0.07f,0.46f,{176,172,158,255});
        Box(0.1f,yb+0.105f,bz+0.01f,0.62f,0.035f,0.47f,BL[Hash(x+l,y)%4]); if(near) Box(0.1f,yb+0.125f,bz+0.1f,0.62f,0.01f,0.05f,Dk(BL[Hash(x+l,y)%4],0.7f));
        Box(-0.33f,yb+0.12f,bz,0.18f,0.06f,0.3f,{214,210,198,255}); if(l==0&&near) Box(0,yb-0.11f,bz,0.8f,0.12f,0.4f,{60,62,70,255}); }
      if(dbl){ for(int i=0;i<2;i++) Box(0.32f+i*0.1f,0.62f,bz+0.27f,0.03f,1.1f,0.03f,fr); for(int i=0;i<4;i++) Box(0.37f,0.35f+i*0.2f,bz+0.27f,0.1f,0.025f,0.025f,fr); Box(-0.1f,1.02f,bz+0.25f,0.6f,0.04f,0.03f,fr); }
      Pop(); } break;
    case PR_CONSOLE: { bool broken=c.ps==3; bool w; float yw=FaceYaw(x,y,&w); Push(cx,0,cz,yw); float bz=w?-0.1f:0; Color body={64,68,78,255}, sc= Accent(ThemeOf(x,y)==RT_HALL?RT_LAB:ThemeOf(x,y));
      Box(0,0.3f,bz,0.92f,0.6f,0.46f,body); Box(0,0.04f,bz+0.02f,0.86f,0.08f,0.44f,{36,38,44,255}); Box(0,0.3f,bz+0.235f,0.8f,0.4f,0.01f,Dk(body,0.8f));
      Push(0,0.63f,bz+0.06f,0); Rot(25,1,0,0); Box(0,0,0,0.9f,0.05f,0.36f,{44,46,54,255});
      if(near) for(int i=0;i<12;i++){ bool on=!broken&&Blink(0.7f+(i%3)*0.4f,Hf(i,x)); Color bc= i%4==0?Color{255,80,60,255}:i%4==1?Color{80,255,140,255}:i%4==2?Color{255,200,60,255}:Color{80,170,255,255};
        Box(-0.36f+(i%6)*0.14f,0.03f,-0.08f+(i/6)*0.14f,0.07f,0.02f,0.07f,on?bc:Dk(bc,0.3f),on?K_EMIT:K_SOLID); }
      Pop();
      for(int i=-1;i<=1;i++){ Push(i*0.3f,0.98f,bz-0.12f,i*-12.f); if(broken&&i==0) Rot(14,0,0,1); Box(0,0,0,0.28f,0.26f,0.05f,{34,36,42,255}); Box(0,-0.2f,-0.01f,0.04f,0.16f,0.04f,{34,36,42,255});
        if(!broken||i!=0){ Color s2= broken? Dk(sc,0.35f):sc; Box(0,0,0.03f,0.23f,0.2f,0.01f,Dk(s2,0.45f),K_EMIT); if(near) for(int r=0;r<3;r++) Box(-0.03f+((h>>(r+i*3+3))%3)*0.02f,0.06f-r*0.06f,0.037f,0.12f+((h>>(r+i))%4)*0.02f,0.02f,0.005f,(r==(int)(TT*3+i+3)%3)?Mx(s2,WHITE,0.5f):s2,K_EMIT); }
        else { Box(0,0,0.03f,0.23f,0.2f,0.01f,{12,14,16,255}); Box(0.02f,0.01f,0.037f,0.2f,0.012f,0.005f,{120,130,140,255}); Push(0,0,0.037f,0); Rot(50,0,0,1); Box(0,0,0,0.18f,0.012f,0.005f,{120,130,140,255}); Pop(); }
        Pop(); }
      if(broken){ for(int i=0;i<3;i++){ float ph=fmodf(TT*3.1f+i*0.37f+Hf(x,y),1.f); if(ph>0.35f) continue; uint32_t s=Hash((int)(TT*3.1f+i*0.37f)*7+i,x+y);
          Box(-0.3f+(s%60)/100.f,0.9f+ph*0.6f,bz-0.05f+((s>>6)%20)/100.f,0.04f,0.04f,0.04f,{255,240,150,255},K_EMIT); }
        Box(0,1.25f,bz-0.1f,0.3f,0.2f,0.3f,{70,72,76,(unsigned char)(60+40*sinf(TT*2))},K_TRANS); }
      Pop(); } break;
    case PR_SHELF: { bool w; float yw=FaceYaw(x,y,&w); Push(cx,0,cz,yw); float bz=w?-0.22f:0; Color fr={84,88,96,255};
      for(int i=0;i<4;i++) Box((i%2?0.44f:-0.44f),0.6f,bz+(i<2?0.2f:-0.2f),0.05f,1.2f,0.05f,fr);
      for(int l=0;l<3;l++){ float yb=0.1f+l*0.42f; Box(0,yb,bz,0.92f,0.03f,0.44f,Dk(fr,0.85f)); if(near) Box(0,yb+0.05f,bz+0.21f,0.9f,0.06f,0.015f,l==1?Color{200,170,50,255}:Dk(fr,0.7f));
        float px=-0.38f; for(int n=0;n<4&&px<0.36f;n++){ uint32_t s=Hash(h+l*7,n); float wd=0.14f+(s%4)*0.04f; if(px+wd>0.42f) break; int kind=s%5;
          if(kind==0||kind==1){ float bh=0.14f+((s>>4)%3)*0.06f; Box(px+wd/2,yb+0.015f+bh/2,bz,wd,bh,0.3f,kind?Color{150,104,52,255}:Color{110,116,96,255}); if(near) Box(px+wd/2,yb+0.015f+bh/2,bz+0.151f,wd*0.6f,bh*0.4f,0.005f,{220,214,190,255}); }
          else if(kind==2){ for(int q=0;q<2;q++) Cyl(px+0.05f+q*0.08f,yb+0.015f,bz-0.05f+q*0.08f,0.04f,0.04f,0.2f,6,q?Color{80,150,60,255}:Color{170,60,40,255}); }
          else if(kind==3){ Box(px+wd/2,yb+0.07f,bz,wd,0.11f,0.26f,{60,66,80,255}); if(near) Box(px+wd/2,yb+0.1f,bz+0.131f,0.04f,0.02f,0.005f,Blink(1.f,Hf(x+n,y))?Color{90,255,140,255}:Color{30,60,40,255},K_EMIT); }
          px+=wd+0.04f; } }
      Box(0,1.21f,bz,0.94f,0.03f,0.46f,fr); Pop(); } break;
    case PR_TANK: { bool broken=c.ps==3; Color lq=TankCol(x,y); Color metal={80,86,98,255};
      Cyl(cx,0,cz,0.4f,0.42f,0.2f,8,metal); Cyl(cx,0.2f,cz,0.36f,0.38f,0.03f,8,{50,54,62,255}); Cyl(cx,1.12f,cz,0.38f,0.36f,0.16f,8,metal); Cyl(cx,1.28f,cz,0.18f,0.3f,0.08f,8,Dk(metal,0.8f));
      for(int i=0;i<3;i++){ Push(cx,0,cz,i*120.f+20); Box(0,0.66f,0.34f,0.04f,0.92f,0.04f,Dk(metal,0.9f)); if(near) Box(0,0.12f,0.41f,0.1f,0.05f,0.02f,Blink(0.8f,i*0.3f+Hf(x,y))?lq:Dk(lq,0.3f),K_EMIT); Pop(); }
      if(near){ PipeA(cx,1.36f,cz,(float)(h%360),0.5f,0.04f,{60,62,70,255}); Cyl(cx,1.36f,cz,0.06f,0.06f,0.08f,6,{60,62,70,255}); }
      float lvl= broken?0.12f:0.88f; float bob=sinf(TT*0.9f+x)*0.04f;
      Push(cx,(broken?0.24f:0.32f)+(broken?0:bob),cz,TT*(broken?0:6)+Hf(x,y)*360); Color sp=Mx({24,30,28,255},lq,0.2f);
      if(broken){ Rot(80,1,0,0); }
      Frust(0,0.12f,0,0.09f,0.07f,0.11f,0.08f,0.28f,5,sp); Sph(0,0.5f,0.02f,0.09f,2,5,sp); Frust(-0.11f,0.32f,0,0.025f,0.025f,0.03f,0.03f,0.06f,4,sp,K_SOLID,-0.08f,0); Frust(0.13f,0.12f,0,0.025f,0.025f,0.03f,0.03f,0.24f,4,sp,K_SOLID,-0.04f,0.05f);
      Frust(-0.04f,-0.12f,0,0.03f,0.03f,0.04f,0.04f,0.25f,4,sp,K_SOLID,0,0.04f); Frust(0.05f,-0.1f,0,0.03f,0.03f,0.04f,0.04f,0.23f,4,sp,K_SOLID,0.02f,-0.04f);
      if(!broken) Box(0,0.5f,0.1f,0.05f,0.02f,0.01f,Mx(lq,WHITE,0.6f),K_EMIT);
      Pop();
      Color lt=lq; lt.a=broken?150:110; Cyl(cx,0.23f,cz,0.3f,0.3f,lvl,10,lt,K_TRANS);
      Cyl(cx,0.22f,cz,0.31f,0.31f,0.02f,10,lq,K_EMIT);
      if(!broken){ Cyl(cx,0.23f,cz,0.33f,0.33f,0.89f,10,{190,230,240,50},K_TRANS); Box(cx-0.2f,0.68f,cz+0.22f,0.04f,0.7f,0.02f,{230,250,255,90},K_TRANS);
        for(int i=0;i<4;i++){ float ph=fmodf(TT*0.5f+i*0.25f+Hf(x,y),1.f); Box(cx-0.15f+((Hash(i,x)%30)/100.f),0.25f+ph*0.82f,cz-0.1f+((Hash(i,y)%20)/100.f),0.03f,0.03f,0.03f,Mx(lq,WHITE,0.5f),K_EMIT); } }
      else { for(int i=0;i<5;i++){ Push(cx,0.23f,cz,i*72.f+Hf(x,i)*40); Frust(0,0,0.31f,0.04f,0.01f,0,0,0.1f+Hf(i,y)*0.3f,3,{200,235,245,80},K_TRANS); Pop(); }
        Push(cx,0.012f,cz,Hf(x,y)*90); Frust(0.2f,0,0.25f,0.38f,0.3f,0.36f,0.28f,0.01f,7,lt,K_TRANS); Pop(); } } break;
    case PR_PLANTER: { bool w; float yw=FaceYaw(x,y,&w); Push(cx,0,cz,yw); float bz=w?-0.15f:0; Color mt={84,96,92,255};
      Box(0,0.2f,bz,0.92f,0.4f,0.52f,mt); Box(0,0.41f,bz,0.96f,0.04f,0.56f,Dk(mt,1.15f)); Box(0,0.4f,bz,0.84f,0.03f,0.44f,{58,42,30,255}); if(near) Box(0,0.2f,bz+0.265f,0.7f,0.06f,0.01f,{150,210,120,255});
      for(int p=0;p<4;p++){ float px=-0.33f+p*0.22f, pz=bz+((p%2)?0.08f:-0.08f); uint32_t s=Hash(h,p); float sh=0.18f+(s%4)*0.05f; Color lc= Mx({60,130,50,255},{130,190,70,255},(s%5)/5.f);
        Frust(px,0.42f,pz,0.015f,0.015f,0.012f,0.012f,sh,4,{70,110,50,255});
        int nl= near?5:3; for(int l=0;l<nl;l++){ Push(px,0.42f+sh*(0.4f+0.12f*l),pz,l*72.f+(s%60)+sinf(TT*1.3f+p+l)*6); Rot(55-l*4.f,1,0,0); Frust(0,0,0,0.006f,0.006f,0.07f,0.014f,0.2f,4,l%2?lc:Dk(lc,0.85f)); Pop(); }
        if(s%3==0) Sph(px+0.04f,0.42f+sh,pz,0.04f,1,4,s%2?Color{220,60,50,255}:Color{240,200,60,255}); }
      for(int i=0;i<2;i++) Box(i?0.44f:-0.44f,0.7f,bz-0.22f,0.04f,0.6f,0.04f,{60,62,70,255});
      Box(0,1.0f,bz-0.12f,0.94f,0.05f,0.16f,{50,52,58,255}); Box(0,0.97f,bz-0.12f,0.86f,0.015f,0.1f,{255,120,230,255},K_EMIT);
      Pop(); } break;
    case PR_MACHINE: { bool broken=c.ps==3; bool w; float yw=FaceYaw(x,y,&w); Push(cx,0,cz,yw); float bz=w?-0.06f:0; Color mc= Mx({90,92,100,255},EL().wall,0.3f), dk=Dk(mc,0.6f);
      Box(0,0.05f,bz,0.94f,0.1f,0.86f,{40,42,48,255}); Box(0,0.42f,bz,0.8f,0.64f,0.7f,mc); Box(0,0.76f,bz,0.84f,0.05f,0.74f,dk);
      for(int i=0;i<4;i++) Box(-0.3f+i*0.2f,0.42f,bz+0.355f,0.04f,0.6f,0.02f,dk);
      HazardBand(0.15f,bz+0.36f,0.06f,0.8f,8);
      for(int i=0;i<2;i++){ float pz=bz-0.12f+i*0.24f; float st= broken?0:sinf(TT*4+i*PI)*0.08f; Cyl(-0.2f,0.78f,pz,0.1f,0.1f,0.16f,6,dk); Cyl(-0.2f,0.94f,pz,0.05f,0.05f,0.14f+st,6,{180,184,190,255}); Cyl(-0.2f,1.08f+st,pz,0.09f,0.09f,0.06f,6,{200,170,50,255}); }
      Push(0.43f,0.45f,bz,0); Rot(90,0,0,1); Rot(broken?20:TT*140,0,1,0); Cyl(0,0,0,0.24f,0.24f,0.05f,6,{70,72,80,255}); Box(0,0.025f,0,0.44f,0.02f,0.06f,{200,170,50,255}); Box(0,0.025f,0,0.06f,0.02f,0.44f,{200,170,50,255}); Pop();
      Cyl(0.22f,0.78f,bz-0.22f,0.07f,0.07f,0.42f,6,{130,96,60,255}); PipeA(0.22f,1.2f,bz-0.22f,-90,0.42f,0.07f,{130,96,60,255}); Cyl(-0.2f,0.0f,bz-0.22f,0.075f,0.075f,1.21f,6,{130,96,60,255});
      if(near){ for(int i=0;i<5;i++){ bool on=!broken&&Blink(1.7f,i*0.2f,0.35f); Box(-0.3f+i*0.15f,0.62f,bz+0.356f,0.06f,0.04f,0.01f,on?(i%2?Color{255,80,50,255}:Color{80,255,120,255}):Color{40,40,40,255},on?K_EMIT:K_SOLID); }
        DiscZ(0.22f,0.44f,bz+0.35f,0.08f,0.02f,8,{220,220,210,255}); Push(0.22f,0.44f,bz+0.375f,0); Rot(broken?-80:sinf(TT*3)*50,0,0,1); Box(0,0.03f,0,0.012f,0.06f,0.005f,{200,40,30,255}); Pop();
        Box(0,0.4f,bz+0.38f,0.74f,0.04f,0.02f,{255,(unsigned char)(100+60*sinf(TT*5)),30,255},broken?K_SOLID:K_EMIT); }
      if(broken&&fmodf(TT*2.3f+Hf(x,y),1.f)<0.2f) Box(0.1f,0.85f,bz+0.2f,0.06f,0.06f,0.06f,{255,240,150,255},K_EMIT);
      Pop(); } break;
    case PR_BENCH: { bool w; float yw=FaceYaw(x,y,&w); Push(cx,0,cz,yw); float bz=w?-0.15f:0; Color tp={110,100,86,255}, lg={70,74,84,255};
      Box(0,0.46f,bz,0.94f,0.06f,0.52f,tp); Box(0,0.43f,bz+0.24f,0.94f,0.06f,0.04f,Dk(tp,0.7f)); for(int i=0;i<4;i++) Box((i%2?0.42f:-0.42f),0.22f,bz+(i<2?0.21f:-0.21f),0.05f,0.44f,0.05f,lg);
      Box(0,0.12f,bz,0.86f,0.03f,0.44f,Dk(lg,0.85f)); if(near){ Box(-0.2f,0.18f,bz,0.3f,0.1f,0.3f,{150,104,52,255}); Cyl(0.25f,0.135f,bz,0.06f,0.06f,0.12f,6,{170,40,30,255}); }
      Box(0.34f,0.54f,bz+0.1f,0.16f,0.1f,0.14f,{60,64,72,255}); Box(0.34f,0.6f,bz+0.1f,0.2f,0.03f,0.06f,{90,94,104,255});
      if(near){ Push(-0.15f,0.5f,bz+0.05f,(float)(h%60)); Box(0,0,0,0.24f,0.02f,0.04f,{170,174,180,255}); Box(0.12f,0,0,0.06f,0.02f,0.08f,{170,174,180,255}); Pop();
        for(int i=0;i<3;i++){ uint32_t s=Hash(h,i+4); Cyl(-0.38f+i*0.08f+(s%5)*0.01f,0.49f,bz-0.1f+(s>>4)%10*0.01f,0.03f,0.03f,0.04f+(s%3)*0.02f,6,i%2?Color{200,170,50,255}:Color{120,124,130,255}); }
        Box(0.05f,0.5f,bz-0.12f,0.16f,0.03f,0.1f,{40,90,60,255}); Box(0.05f,0.517f,bz-0.12f,0.1f,0.005f,0.06f,{200,170,50,255}); }
      Box(-0.4f,0.5f,bz-0.2f,0.04f,0.04f,0.04f,lg); Push(-0.4f,0.5f,bz-0.2f,0); Rot(-20,0,0,1); Frust(0,0,0,0.015f,0.015f,0.015f,0.015f,0.4f,4,lg); Pop(); Box(-0.28f,0.86f,bz-0.18f,0.1f,0.05f,0.08f,lg); Box(-0.28f,0.83f,bz-0.18f,0.07f,0.015f,0.05f,{255,230,170,255},K_EMIT);
      if(w){ Box(0,0.85f,bz-0.25f,0.9f,0.5f,0.02f,{100,96,84,255}); if(near){ for(int i=0;i<4;i++) Box(-0.3f+i*0.2f,0.88f,bz-0.235f,0.04f,0.22f-(i%2)*0.08f,0.02f,{50,52,58,255}); Box(0.3f,0.98f,bz-0.235f,0.16f,0.03f,0.02f,{170,40,30,255}); } }
      Pop(); } break;
  }
}

static Color WaterCol(){ static const Color W[ENV_COUNT]={{40,40,80,190},{120,200,180,170},{70,120,96,180},{70,48,34,200},{160,156,90,180},{110,80,230,160}}; return W[EnvIx()]; }
static void DrawTile(int x,int y){
  flatK=0;
  const Cell& c=At(x,y); float cx=x+0.5f, cz=y+0.5f; int t=c.t;
  bool cut=Cut(cx,cz); bool near=Near();
  if(t!=T_WALL&&t!=T_SPACE){
    if(t==T_WATER){ Box(cx,-0.16f,cz,0.98f,0.1f,0.98f,{34,40,48,255}); float w=sinf(TT*2+x*0.7f+y)*0.006f; Box(cx,-0.045f+w,cz,0.98f,0.004f,0.98f,WaterCol(),K_TRANS);
      if(MS.env==ENV_REACTOR) Box(cx,-0.105f,cz,0.6f,0.01f,0.6f,Dk({150,100,255,255},0.6f+0.3f*sinf(TT*2+x+y)),K_EMIT);
      if(MS.env==ENV_HULL&&Hash(x,y)%3==0) Box(cx,-0.105f,cz,0.06f,0.01f,0.6f,Dk(NeonCol(Hash(y,x)),0.5f),K_EMIT); }
    else { DrawFloor(c,x,y);
      uint32_t fh=Hash(x*9+2,y*5+1);
      if(t==T_FLOOR) EnvFloor(c,x,y); (void)fh; }
    if(c.t==T_FLOOR&&c.var>=94&&!c.deco){ for(int i=0;i<5;i++) Box(x+0.1f+i*0.2f,0.012f,z_hack(y),0.08f,0.012f,0.25f,i%2?Color{200,170,50,255}:Color{30,30,30,255}); }
    if(t==T_EXTRACT){ Box(cx,0.01f,cz,0.7f,0.02f,0.7f,{60,220,120,255},K_EMIT); Push(cx,0.25f+sinf(TT*2)*0.05f,cz,TT*60); Box(0,0,0,0.5f,0.02f,0.04f,{90,255,150,255},K_EMIT); Box(0,0,0,0.04f,0.02f,0.5f,{90,255,150,255},K_EMIT); Pop();
      for(int i=0;i<4;i++){ Push(cx,0,cz,i*90.f); Box(0,0.02f,0.42f,0.5f,0.04f,0.08f,{30,30,30,255}); for(int s=0;s<3;s++) Box(-0.16f+s*0.16f,0.042f,0.42f,0.08f,0.005f,0.08f,{220,180,40,255}); Pop(); } }
    if(t==T_RUBBLE){ for(int i=0;i<4;i++) Box(x+0.2f+Hf(x+i,y)*0.6f,0.06f,y+0.2f+Hf(x,y+i)*0.6f,0.12f+Hf(i,x)*0.1f,0.1f,0.14f,{80,76,70,255}); }
    if(t!=T_WATER&&c.deco&&(near||c.deco==DC_RUG||c.deco==DC_HAZARD||c.deco==DC_LIGHTSTRIP)) DrawDeco(c,x,y);
    if(c.tz&&t!=T_WATER) TimePocket(x,y,c.tz);
  }
  // decals sit clearly above the floor top (y=0): vertex snapping makes near-coplanar faces z-fight
  if(c.decal==1||c.decal==4){ Color dc= c.decal==1? Color{100,14,12,255}:Color{70,110,30,255}; for(int k=0;k<5;k++) Box(x+0.2f+Hf(x*3+k,y)*0.6f,0.018f,y+0.2f+Hf(x,y*3+k)*0.6f,0.08f+Hf(k,x)*0.12f,0.012f,0.08f+Hf(y,k)*0.12f,dc); }
  if(c.decal==2){ Push(cx,0.018f,cz,Hf(x,y)*90); Frust(0,0,0,0.38f,0.32f,0.36f,0.3f,0.012f,7,{34,30,28,255}); Pop(); }
  // walls and wall-like tiles
  float H= cut? 0.22f : 1.3f;
  switch(t){
    case T_WALL: { const EnvLook& E=EL(); Color wc= (Hf(x,y)<0.5f)? E.wall:E.wall2;
      if(cut){ Box(cx,H/2,cz,1.0f,H,1.0f,Dk(wc,0.5f)); Box(cx,H+0.01f,cz,0.98f,0.02f,0.98f,{26,28,34,255}); Box(cx,H+0.02f,cz-0.47f,1.0f,0.02f,0.06f,{150,120,50,255}); break; }
      Box(cx,H/2,cz,1.0f,H,1.0f,wc); Box(cx,H+0.03f,cz,1.0f,0.06f,1.0f,MS.env==ENV_CRYO?MARBLE:E.trim);
      if(MS.env==ENV_CRYO){ for(int i=0;i<2;i++){ Box(cx,H+0.066f,cz-0.34f+i*0.68f,0.7f,0.012f,0.025f,GOLDT); Box(cx-0.34f+i*0.68f,H+0.066f,cz,0.025f,0.012f,0.7f,GOLDT); } }
      else Box(cx,H+0.065f,cz,0.7f,0.012f,0.7f,Dk(E.trim,0.75f));
      EnvWall(x,y,cx,cz,H);
      for(int k=0;k<4;k++){ int nx=x+FDX[k], ny=y+FDZ[k]; if(!InB(nx,ny)) continue; const Cell& n=At(nx,ny);
        if(!n.seen||WallLike(n.t)||n.t==T_SPACE||IsDoorT(n.t)) continue;
        int th= n.rt<RT_COUNT? n.rt : RT_HALL; if(n.t==T_GRATE) th=RT_HALL; FaceDress(x,y,k,th,H,near); }
      if(near) WallTop(x,y,H,ThemeOf(x,y)); } break;
    case T_VENT: Box(cx,H/2,cz,1,H,1,{64,68,78,255}); if(!cut){ Box(cx,0.3f,cz,1.01f,0.3f,0.5f,{20,22,26,255}); for(int i=0;i<3;i++) Box(cx,0.2f+i*0.1f,cz,1.02f,0.025f,0.5f,{90,94,104,255}); Box(cx,H+0.03f,cz,1.0f,0.06f,1.0f,EL().trim);
      if(near){ Box(cx,0.3f,cz,1.04f,0.36f,0.06f,{50,52,58,255}); Box(cx,0.3f,cz,0.06f,0.36f,1.04f,{50,52,58,255}); Box(cx,0.62f,cz,1.03f,0.06f,0.3f,{220,180,40,255}); } } break;
    case T_SHUTTER: Box(cx,H/2,cz,1,H,1,{90,86,70,255}); for(int i=0;i<5;i++) Box(cx,0.15f+i*0.22f,cz,1.01f,0.08f,1.01f,i%2?Color{200,170,50,255}:Color{40,38,34,255}); break;
    case T_AIRLOCK: case T_AIRLOCK_OPEN: { Box(cx,H/2,cz,1,H,1,{80,82,92,255}); if(!cut){ bool op=t==T_AIRLOCK_OPEN; Box(cx,0.55f,cz,1.01f,0.9f,0.6f,op?Color{10,10,14,255}:Color{170,140,50,255}); if(!op) for(int i=0;i<4;i++) Box(cx,0.2f+i*0.22f,cz,1.02f,0.08f,0.6f,{40,38,34,255}); Box(cx,1.1f,cz,1.02f,0.06f,0.2f,op?P::blood:Color{255,160,60,255},K_EMIT);
      Box(cx,H+0.03f,cz,1.0f,0.06f,1.0f,EL().trim); if(near){ Box(cx,0.55f,cz,1.04f,1.0f,0.08f,{56,58,66,255}); Box(cx,0.55f,cz,0.08f,1.0f,1.04f,{56,58,66,255}); Box(cx,1.2f,cz,1.03f,0.06f,0.7f,Blink(1.2f,0,0.5f)?Color{255,120,40,255}:Color{80,40,20,255},K_EMIT); } } } break;
    case T_WINDOW: case T_WINDOW_BROKEN: { Color fr={66,70,80,255}; Box(cx,0.2f,cz,1,0.4f,1,fr); if(!cut){ Box(cx,1.25f,cz,1,0.1f,1,fr);
      bool alongX= WallAt(x-1,y)||WallAt(x+1,y);
      Box(cx,0.42f,cz,alongX?1.0f:1.08f,0.05f,alongX?1.08f:1.0f,Dk(fr,1.3f));
      for(int s=0;s<2;s++){ if(alongX) Box(x+0.04f+s*0.92f,0.8f,cz,0.08f,0.8f,0.5f,fr); else Box(cx,0.8f,y+0.04f+s*0.92f,0.5f,0.8f,0.08f,fr); }
      if(t==T_WINDOW){ Box(cx,0.8f,cz,0.92f,0.8f,0.92f,{120,190,230,70},K_TRANS); if(alongX) Box(cx,0.8f,cz,0.05f,0.8f,0.3f,Dk(fr,0.8f)); else Box(cx,0.8f,cz,0.3f,0.8f,0.05f,Dk(fr,0.8f));
        if(near) { Push(cx,0.8f,cz,alongX?0:90); Box(-0.2f,0.1f,0.12f,0.04f,0.3f,0.005f,{220,240,255,90},K_TRANS); Pop(); } }
      else for(int i=0;i<4;i++) Box(x+0.2f+Hf(x+i,y)*0.6f,0.45f+Hf(i,y)*0.15f,y+0.2f+Hf(x,y+i)*0.6f,0.1f,0.12f,0.04f,{120,190,230,120},K_TRANS); } } break;
    case T_DOOR: case T_DOOR_OPEN: case T_DOOR_LOCKED: {
      bool alongX = (InB(x-1,y)&&WallLike(At(x-1,y).t))||(InB(x+1,y)&&WallLike(At(x+1,y).t));
      float& a=DOORA[Idx(x,y)]; float tgt= t==T_DOOR_OPEN?1.f:0.f; a+=(tgt-a)*std::min(1.f,GetFrameTime()*8);
      float dh= cut?0.22f:1.2f; Color dc= Mx(t==T_DOOR_LOCKED? Color{120,70,60,255}:Color{96,100,112,255},EL().wall,0.4f);
      Push(cx,0,cz,alongX?0:90);   // local x runs along the wall, z through the doorway
      for(int s=-1;s<=1;s+=2){ float off=s*(0.25f+a*0.42f); float w=0.5f-a*0.3f; if(w<0.06f) continue;
        Box(off,dh/2,0,w,dh,0.16f,dc);
        if(!cut&&near){ Box(off,0.55f,0.085f,w,0.1f,0.01f,{220,180,40,255}); Box(off,0.55f,-0.085f,w,0.1f,0.01f,{220,180,40,255});
          Box(off-s*w*0.25f,0.85f,0,w*0.3f,0.18f,0.17f,Dk(dc,0.6f)); Box(off,0.25f,0,w*0.8f,0.08f,0.17f,Dk(dc,0.8f)); } }
      if(!cut){ Color lc= t==T_DOOR_LOCKED?Color{255,60,40,255}: t==T_DOOR?Color{80,255,120,255}:Color{60,120,80,255};
        Color fc= MS.env==ENV_CRYO? GOLDT : Mx({70,74,84,255},EL().trim,0.35f);
        Box(0,1.3f,0,1.0f,0.08f,0.3f,fc);
        for(int s=-1;s<=1;s+=2){ Box(s*0.47f,0.65f,0,0.08f,1.3f,0.38f,fc); Box(s*0.47f,0.65f,0,0.1f,1.0f,0.4f,Dk(fc,0.75f)); Box(0,1.26f,s*0.17f,0.3f,0.06f,0.04f,lc,K_EMIT);
          if(near){ Box(s*0.47f,0.85f,s*0.205f,0.06f,0.1f,0.01f,lc,K_EMIT); for(int i=0;i<3;i++) Box(s*0.47f,0.2f+i*0.08f,0.2f,0.1f,0.04f,0.01f,i%2?Color{30,30,30,255}:Color{220,180,40,255}); } }
        Box(0,1.2f,0,0.9f,0.08f,0.34f,Dk(fc,0.85f)); }
      Pop(); } break;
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
static float WrapF(float v,float lo,float size){ return lo+fmodf(fmodf(v-lo,size)+size,size); }
static void EnvParticles(int px,int py,float R){
  int env=MS.env; int N= env==ENV_HULL?150: env==ENV_CRYO?50: env==ENV_SCRAP?120: 140; const float S=26;
  for(int i=0;i<N;i++){ uint32_t h=Hash(i*31+env*977,i*7+11); float h1=(h%1000)/1000.f, h2=((h>>10)%1000)/1000.f, h3=((h>>20)%1000)/1000.f;
    float x,y,z; Color c; float sz=0.035f, sy=-1; int kind=K_EMIT;
    switch(env){
      case ENV_HULL: // rain dripping down from the tiers above
        x=WrapF(h1*S+TT*0.3f,camTgt.x-S/2,S); z=WrapF(h2*S,camTgt.z-S/2,S); y=2.8f-fmodf(h3*2.8f+TT*(4.5f+h3*1.5f),2.8f); c={160,180,235,(unsigned char)(70+h%60)}; sz=0.012f; sy=0.22f; kind=K_TRANS; break;
      case ENV_CRYO: // a few slow motes of cold light
        x=WrapF(h1*S+sinf(TT*0.2f+i)*0.3f,camTgt.x-S/2,S); z=WrapF(h2*S+cosf(TT*0.15f+i)*0.3f,camTgt.z-S/2,S); y=0.4f+fmodf(h3*2.f+TT*0.08f,2.f); c={220,240,255,255}; sz=0.022f; break;
      case ENV_BIO: // floating violet and green motes
        x=WrapF(h1*S+sinf(TT*0.4f+i)*0.4f,camTgt.x-S/2,S); z=WrapF(h2*S+cosf(TT*0.3f+i)*0.4f,camTgt.z-S/2,S); y=0.3f+h3*1.6f+sinf(TT*0.8f+i)*0.15f; c= i%3? Color{190,120,255,255} : Color{130,255,150,255}; sz=0.028f+((h>>5)%3)*0.008f; break;
      case ENV_FOUNDRY: x=WrapF(h1*S+sinf(TT*2+i)*0.15f,camTgt.x-S/2,S); z=WrapF(h2*S,camTgt.z-S/2,S); y=fmodf(h3*2.4f+TT*(0.4f+h3*0.4f),2.4f); c={255,(unsigned char)(120+h%80),40,255}; sz=0.03f; break;
      case ENV_REACTOR: { // essence sparks spiralling up out of the well
        float a=h1*6.28f+TT*(0.6f+h3*0.6f); float r=0.6f+h2*10.f; x=WrapF(camTgt.x+cosf(a)*r,camTgt.x-S/2,S); z=WrapF(camTgt.z+sinf(a)*r,camTgt.z-S/2,S); y=fmodf(h3*2.2f+TT*(0.35f+h2*0.3f),2.2f);
        c= i%2? Color{170,110,255,255} : Color{110,160,255,255}; sz=0.03f*(1-y/2.6f)+0.01f; break; }
      case ENV_SCRAP: // ash drifting down
        x=WrapF(h1*S+sinf(TT*0.3f+i)*0.6f+TT*0.2f,camTgt.x-S/2,S); z=WrapF(h2*S+cosf(TT*0.25f+i)*0.5f,camTgt.z-S/2,S); y=2.4f-fmodf(h3*2.4f+TT*(0.15f+h3*0.1f),2.4f); c={236,232,216,190}; sz=0.03f; kind=K_TRANS; break;
      default: x=WrapF(h1*S+sinf(TT*0.2f+i)*0.5f,camTgt.x-S/2,S); z=WrapF(h2*S+cosf(TT*0.17f+i)*0.5f,camTgt.z-S/2,S); y=0.3f+h3*1.4f; c={200,190,170,140}; sz=0.025f; kind=K_TRANS; break;
    }
    if(kind!=PASS) continue; int tx=(int)floorf(x), tz=(int)floorf(z); if(!InB(tx,tz)) continue; const Cell& cl=At(tx,tz); if(!cl.seen||Opaque(tx,tz)) continue;
    curVis= cl.vis?1.f:0.3f; Box(x,y,z,sz,sy>0?sy:sz,sz,c,kind);
  }
  curVis=1; (void)px; (void)py; (void)R;
}

// ---------------------------------------------------------------- frame
struct LightC{ Vector3 p; Vector3 c; float r; };
static vector<LightC> LIGHTS;
static void AddLight(Vector3 p,Vector3 c,float r){ LIGHTS.push_back({p,c,r}); }

// cinematic camera override (trailer): free camera, full 640x360 frame, fixed timestep
static bool cine=false; static Vector3 cinePos{0,5,5}, cineTgt{0,0,0}; static float cineFov=40, fixedDt=0;
void R3D_Cine(bool on,Vector3 pos,Vector3 tgt,float fov){ cine=on; cinePos=pos; cineTgt=tgt; cineFov=fov; }
void R3D_FixedDt(float dt){ fixedDt=dt; }
static void UpdateCamera3D(float dt){
  if(U.empty()) return;
  if(cine){ float sx=SHAKE>0?(GetRandomValue(-100,100)/100.f)*std::min(SHAKE,8.f)*0.012f:0, sy=SHAKE>0?(GetRandomValue(-100,100)/100.f)*std::min(SHAKE,8.f)*0.012f:0;
    camTgt=cineTgt; CAM.target={cineTgt.x+sx,cineTgt.y+sy,cineTgt.z}; CAM.position={cinePos.x+sx,cinePos.y+sy,cinePos.z};
    CAM.up={0,1,0}; CAM.fovy=cineFov; CAM.projection=CAMERA_PERSPECTIVE; return; }
  Vector3 t{U[0].dx+0.5f,0.3f,U[0].dy+0.5f};
  if(fabsf(t.x-camTgt.x)+fabsf(t.z-camTgt.z)>12){ camTgt.x=t.x; camTgt.z=t.z; }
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

// environment light sources near the camera: neon signs, barrel fires, fungus, wards, script rings, time pockets
static void EnvLights(int x0,int x1,int y0,int y1){
  struct Cand{ float d; LightC l; }; vector<Cand> cs;
  auto add=[&](float x,float y,float z,Vector3 c,float r){ float d=(x-camTgt.x)*(x-camTgt.x)+(z-camTgt.z)*(z-camTgt.z); cs.push_back({d,{{x,y,z},c,r}}); };
  for(int y=y0;y<=y1;y++) for(int x=x0;x<=x1;x++){ const Cell& c=At(x,y); if(!c.seen) continue;
    if(c.tz&&c.t!=T_WATER&&(x+y)%2==0){ float f= c.tz==1? 0.8f+0.2f*sinf(TT*0.7f+x) : 0.7f+0.3f*sinf(TT*19+y); if(c.tz==1) add(x+0.5f,0.5f,y+0.5f,{0.25f*f,0.45f*f,0.9f*f},2.2f); else add(x+0.5f,0.5f,y+0.5f,{0.9f*f,0.62f*f,0.18f*f},2.2f); }
    switch(MS.env){
      case ENV_HULL:
        if(c.t==T_WALL) for(int k=0;k<4;k++){ int nx=x+FDX[k], ny=y+FDZ[k]; if(!InB(nx,ny)||WallLike(At(nx,ny).t)||At(nx,ny).t==T_SPACE||IsDoorT(At(nx,ny).t)) continue;
          uint32_t h=FaceHash(x,y,k); if(!NeonFace(h)) continue; Color nc=NeonCol(h>>3); float on=NeonOn(h);
          add(x+0.5f+FDX[k]*0.9f,0.9f,y+0.5f+FDZ[k]*0.9f,{nc.r/255.f*0.8f*on,nc.g/255.f*0.8f*on,nc.b/255.f*0.8f*on},2.6f); }
        if(StallAt(x,y)) add(x+0.5f,0.8f,y+0.5f,{0.9f,0.3f,0.15f},1.8f);
        break;
      case ENV_FOUNDRY: if(FireBarrelAt(x,y)){ float f=0.8f+0.2f*sinf(TT*13+x*3); add(x+0.5f,0.9f,y+0.5f,{1.4f*f,0.6f*f,0.16f*f},3.4f); } break;
      case ENV_BIO: if(FungusAt(x,y)&&(x+y)%2==0){ uint32_t fh=Hash(x*9+2,y*5+1); if(fh%3) add(x+0.5f,0.3f,y+0.5f,{0.5f,0.25f,0.8f},2.2f); else add(x+0.5f,0.3f,y+0.5f,{0.25f,0.7f,0.4f},2.2f); } break;
      case ENV_SCRAP: if(WardFloorAt(x,y)) add(x+0.5f,0.5f,y+0.5f,{0.8f,0.7f,0.2f},2.6f); break;
      case ENV_REACTOR: if(RingFloorAt(x,y)) add(x+0.5f,1.2f,y+0.5f,{0.55f,0.35f,1.1f},3.f); break;
    } }
  std::sort(cs.begin(),cs.end(),[](const Cand& a,const Cand& b){ return a.d<b.d; });
  for(auto& c:cs){ if(LIGHTS.size()>=15) break; LIGHTS.push_back(c.l); }
}
void R3D_Render(int scale,int hx,int hy,const vector<std::pair<int,int>>& path,const vector<bool>& pathOk,bool tgtOn,int tgtRange,bool showHover){
  if(!ready) R3D_Init();
  float dt=fixedDt>0?fixedDt:GetFrameTime(); TT+=dt;
  scale= cine? std::max(1,std::min(4,scale)) : std::max(PS1_RES,std::min(4,scale)); // render near native resolution for clean edges
  static int rtW=0; int rw= cine?VW:VIEW_W, rh= cine?VH:VIEW_H;
  if(rtScale!=scale||rtW!=rw){ if(rtScale) UnloadRenderTexture(RT); RT=LoadRenderTexture(rw*scale,rh*scale); SetTextureFilter(RT.texture,TEXTURE_FILTER_POINT); rtScale=scale; rtW=rw; }
  if(UYAW.size()<U.size()){ UYAW.resize(U.size(),0); UWALK.resize(U.size(),0); }
  UpdateCamera3D(dt);
  // lights
  LIGHTS.clear();
  Unit& p=U[0]; float R=(float)pc.st[ST_SIGHT]+1; if(!MS.lights) R=std::max(3.f,R-3);
  if(cine){ Color lc=EL().lamp; AddLight({cineTgt.x,1.8f,cineTgt.z},{0.35f+lc.r/255.f*0.3f,0.33f+lc.g/255.f*0.3f,0.32f+lc.b/255.f*0.3f},9.f); }
  { Color lc=EL().lamp; AddLight({p.dx+0.5f,1.4f,p.dy+0.5f},{0.55f+lc.r/255.f*0.45f,0.5f+lc.g/255.f*0.4f,0.45f+lc.b/255.f*0.35f},R*0.9f); }
  int cx0=(int)camTgt.x, cz0=(int)camTgt.z; const int RAD=17;
  int x0=std::max(0,cx0-RAD), x1=std::min(MW-1,cx0+RAD), y0=std::max(0,cz0-RAD), y1=std::min(MH-1,cz0+RAD);
  for(int y=y0;y<=y1;y++) for(int x=x0;x<=x1;x++){ const Cell& c=At(x,y); if(!c.seen||LIGHTS.size()>=15) continue;
    if(c.fire&&c.vis) AddLight({x+0.5f,0.6f,y+0.5f},{1.4f*(0.85f+0.15f*sinf(TT*13+x)),0.55f,0.15f},3.2f);
    else if(c.p==PR_CORE) AddLight({x+0.5f,0.8f,y+0.5f},{0.3f,0.7f,1.1f},3.f);
    else if(c.t==T_EXTRACT&&(x+y)%2==0) AddLight({x+0.5f,0.5f,y+0.5f},{0.2f,0.8f,0.4f},2.2f);
    else if(c.p==PR_TERMINAL&&c.ps<2&&c.vis) AddLight({x+0.5f,0.7f,y+0.5f},{0.15f,0.6f,0.3f},1.8f);
    else if(c.p==PR_TANK&&c.ps!=3&&c.vis&&LIGHTS.size()<12){ Color tc=TankCol(x,y); AddLight({x+0.5f,0.7f,y+0.5f},{tc.r/255.f*0.7f,tc.g/255.f*0.7f,tc.b/255.f*0.7f},2.4f); }
    else if(c.p==PR_MACHINE&&c.ps!=3&&c.vis&&LIGHTS.size()<12) AddLight({x+0.5f,0.9f,y+0.5f},{0.6f,0.3f,0.08f},2.0f);
    else if(c.p==PR_CONSOLE&&c.ps!=3&&c.vis&&LIGHTS.size()<12){ Color ac=Accent(ThemeOf(x,y)==RT_HALL?RT_LAB:ThemeOf(x,y)); AddLight({x+0.5f,1.0f,y+0.5f},{ac.r/255.f*0.4f,ac.g/255.f*0.4f,ac.b/255.f*0.4f},1.8f); } }
  for(auto& b:BLASTS) if(LIGHTS.size()<16){ float k=1-b.t/b.max; AddLight({b.x,0.8f,b.y},{b.c.r/255.f*2.5f*k,b.c.g/255.f*2.5f*k,b.c.b/255.f*2.5f*k},b.r*2.2f+1); }
  if(MS.env==ENV_REACTOR&&LIGHTS.size()<16){ float k=0.5f+0.5f*sinf(TT*3.5f); AddLight({camTgt.x+3,1.6f,camTgt.z-2},{0.55f*k,0.22f*k,1.0f*k},7.f); }
  EnvLights(x0,x1,y0,y1);
  for(auto& t:TRACERS) if(t.life>0.05f&&LIGHTS.size()<16) AddLight({t.x1/16,0.7f,t.y1/16},{1.6f,1.2f,0.6f},3.f);
  // render
  BeginTextureMode(RT);
  ClearBackground({3,4,7,255});
  { const EnvLook& E0=EL(); DrawRectangleGradientV(0,0,rw*scale,rh*scale,{(unsigned char)(E0.fog.r/2),(unsigned char)(E0.fog.g/2),(unsigned char)(E0.fog.b/2),255},{2,3,6,255}); }
  { int W=rw*scale, H=rh*scale; for(int i=0;i<260;i++){ uint32_t h=Hash(i*7+1,i*13+5); float sx=fmodf((h%4000)/4000.f*W*2+camYaw*W*0.3f,(float)W*2)-W*0.5f, sy=fmodf(((h>>12)%3000)/3000.f*H*1.5f+camPitch*H*0.4f,(float)H*1.5f)-H*0.25f;
      unsigned char b=(unsigned char)(70+h%150*(0.7f+0.3f*sinf(TT*1.3f+i))); DrawRectangle((int)sx,(int)sy,scale>2?2:1,scale>2?2:1,{b,b,(unsigned char)std::min(255,b+30),255}); } }
  rlSetClipPlanes(0.5,90.0); // default near plane (0.01) wastes almost all depth precision
  BeginMode3D(CAM);
  BeginShaderMode(SH); rlDisableBackfaceCulling();
  Vector3 sun{-0.35f,-1.f,-0.45f}; float sl=sqrtf(sun.x*sun.x+sun.y*sun.y+sun.z*sun.z); sun={sun.x/sl,sun.y/sl,sun.z/sl};
  const EnvLook& E=EL();
  Vector3 amb= MS.lights? E.amb : Vector3{E.amb.x*0.4f,E.amb.y*0.4f,E.amb.z*0.45f};
  { Vector2 sr{0.f,0.f}; SetShaderValue(SH,locSnap,&sr,SHADER_UNIFORM_VEC2);
    Vector3 fc{E.fog.r/255.f,E.fog.g/255.f,E.fog.b/255.f}; SetShaderValue(SH,locFog,&fc,SHADER_UNIFORM_VEC3);
    float fd= cine? Vector3Distance(cinePos,cineTgt) : camDist; Vector2 fr{E.fogNear+fd-9,E.fogFar+fd-9}; SetShaderValue(SH,locFogR,&fr,SHADER_UNIFORM_VEC2); }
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
      if(cine){ float d=sqrtf((x+0.5f-camTgt.x)*(x+0.5f-camTgt.x)+(y+0.5f-camTgt.z)*(y+0.5f-camTgt.z))/11.f; curVis=std::max(0.35f,1-0.6f*powf(d,1.6f)); }
      else if(c.vis){ float d=sqrtf((float)((x-p.x)*(x-p.x)+(y-p.y)*(y-p.y)))/std::max(1.f,R); curVis=std::max(0.45f,1-0.45f*powf(d,1.6f)); } else curVis=0.28f;
      NearD=sqrtf((x+0.5f-camTgt.x)*(x+0.5f-camTgt.x)+(y+0.5f-camTgt.z)*(y+0.5f-camTgt.z));
      DrawTile(x,y); DrawProp(x,y); DrawHazards(x,y); }
    NearD=0;
    curVis=1;
    if(R3D_SceneHook) R3D_SceneHook(PASS);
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
      if(R3D_UnitHook&&R3D_UnitHook((int)i,PASS)){}
      else if(look>=0||u.def==E_HUNTER){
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
  EndMode3D(); rlSetClipPlanes(RL_CULL_DISTANCE_NEAR,RL_CULL_DISTANCE_FAR);
  EndTextureMode();
}

Shader R3D_GetShader(){ if(!ready) R3D_Init(); return SH; }
Color R3D_Shade(Color c){ return F(c); }
void R3D_SetCamera(Vector3 target,float yaw,float pitch,float dist){ camTgt=target; camYaw=camYawT=yaw; camPitch=pitch; camDist=dist; }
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
