// VOIDHAUL - 3D character models, included by render3d.cpp (uses its primitives: Box, Cyl, Sph, Frust, Limb, Push/Pop/Rot, PASS, K_*)
// Rounded "late-90s polygon" look: bodies are smooth lathed shells (radius profiles), ellipsoids and swept tubes with per-vertex
// normals, so torsos taper to the waist, limbs swell at the muscle and joints are round. Local space: feet at y=0, facing +z,
// character's right side is -x.
static const Color CH_LEATHER{128,88,58,255}, CH_BUCKLE{214,180,84,255}, CH_CYB{122,138,166,255}, CH_CYBD{78,86,104,255},
  CH_CYGLOW{90,220,255,255}, CH_GUN{66,68,78,255}, CH_GUN2{104,108,122,255}, CH_IVORY{236,226,196,255}, CH_PINK{232,146,156,255},
  CH_WHITE{232,228,218,255}, CH_BLADE{196,204,220,255}, CH_MOUTH{88,30,34,255}, CH_LENS{40,44,56,255};

struct Hum{ int shape; Color skin,hair,eye,glow,cloth,pants,boots,armor; float hs,ws; bool gun,blades,hunch; bool cyArm=false,cyLeg=false,cyCore=false,cyEye=false; int var=0; };

static Hum HumFor(int look,Color mask){
  Hum h{}; int map; Color sk,hr,ey,gl,cl; bool m; LookInfo(look,&map,&sk,&hr,&ey,&gl,&cl,&m);
  h.shape=map; h.var=look; h.skin=sk; h.hair=hr; h.eye=ey; h.glow=gl; h.cloth=m?mask:cl;
  h.pants={74,78,94,255}; h.boots={72,62,58,255}; h.armor={104,110,126,255}; h.hs=1; h.ws=1; h.gun=false; h.blades=false; h.hunch=false;
  switch(map){
    case 1: h.hs=0.78f; h.ws=1.2f; h.pants={96,80,64,255}; h.armor={156,128,76,255}; break;                     // Kharn
    case 2: h.hs=0.74f; h.ws=0.9f; h.skin=h.hair; h.pants={98,86,72,255}; h.boots={84,72,64,255}; break;      // Skrit
    case 3: h.hs=1.12f; h.ws=0.86f; h.pants={82,80,110,255}; h.boots={70,66,92,255}; break;                     // Vel'Sari
    case 4: h.skin={150,156,168,255}; h.pants={104,108,120,255}; h.boots={84,88,98,255}; h.armor={150,156,168,255}; break; // Chassis
    case 5: h.hs=1.12f; h.ws=1.3f; h.pants={92,80,68,255}; h.armor={98,98,108,255}; break;                      // Gorvak
    case 6: h.pants={88,76,68,255}; h.boots={80,64,56,255}; h.armor={132,96,74,255}; break;                     // Reaver
    case 7: h.hunch=true; h.cloth=Mx(h.cloth,{96,100,84,255},0.4f); h.pants={84,84,78,255}; break;           // Husk
    case 8: h.hs=1.3f; h.ws=0.72f; h.cloth=h.skin; h.pants=h.skin; h.boots=Dk(h.skin,0.7f); break;           // Stalker
  }
  if(h.eye.a==0) h.eye={20,20,24,255};
  if(h.glow.a==0) h.glow={120,220,255,255};
  return h;
}

// ---------------------------------------------------------------- smooth mesh builders
// A grid of rings (rows) x segments (wrapping) is filled into chP, normals are derived numerically from the grid and pointed away
// from each ring's centre, then emitted as smooth-shaded triangles.
struct PR{ float y,rx,rz,dz,dx; };   // one lathe ring: height, radii, centre offset
static const int CH_MAXR=24, CH_MAXS=24;
static Vector3 chP[CH_MAXR*CH_MAXS], chN[CH_MAXR*CH_MAXS], chC[CH_MAXR];
static inline Vector3 cv(float x,float y,float z){ return {x,y,z}; }
static inline Vector3 cSub(Vector3 a,Vector3 b){ return {a.x-b.x,a.y-b.y,a.z-b.z}; }
static inline Vector3 cAdd(Vector3 a,Vector3 b){ return {a.x+b.x,a.y+b.y,a.z+b.z}; }
static inline Vector3 cMul(Vector3 a,float s){ return {a.x*s,a.y*s,a.z*s}; }
static inline float cDot(Vector3 a,Vector3 b){ return a.x*b.x+a.y*b.y+a.z*b.z; }
static inline Vector3 cCross(Vector3 a,Vector3 b){ return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
static inline Vector3 cNorm(Vector3 a){ float l=sqrtf(cDot(a,a)); return l>1e-8f? cMul(a,1.f/l) : cv(0,1,0); }
static void chTrig(int S,const float*& C,const float*& Sn){
  static float TC[CH_MAXS+1][CH_MAXS], TS[CH_MAXS+1][CH_MAXS]; static bool ok[CH_MAXS+1]={};
  if(!ok[S]){ for(int j=0;j<S;j++){ float a=2*PI*j/S; TC[S][j]=cosf(a); TS[S][j]=sinf(a); } ok[S]=true; }
  C=TC[S]; Sn=TS[S]; }
static void chEmitGrid(int m,int S,Color c){
  for(int i=0;i<m;i++) for(int j=0;j<S;j++){
    Vector3 du=cSub(chP[i*S+(j+1)%S],chP[i*S+(j+S-1)%S]);
    Vector3 dv=cSub(chP[std::min(i+1,m-1)*S+j],chP[std::max(i-1,0)*S+j]);
    Vector3 n=cCross(du,dv), ref=cSub(chP[i*S+j],chC[i]);
    if(cDot(ref,ref)<1e-10f) ref= i==0? cSub(chC[0],chC[std::min(1,m-1)]) : cSub(chC[i],chC[i-1]);
    if(cDot(n,n)<1e-14f) n=ref;
    if(cDot(n,ref)<0) n=cMul(n,-1);
    chN[i*S+j]=n; }
  Color cc=F(c);
  rlCheckRenderBatchLimit((m-1)*S*6); rlBegin(RL_TRIANGLES); rlColor4ub(cc.r,cc.g,cc.b,cc.a);
  auto v=[&](int q){ N3(chN[q].x,chN[q].y,chN[q].z); V3(chP[q].x,chP[q].y,chP[q].z); };
  for(int i=0;i<m-1;i++) for(int j=0;j<S;j++){ int a=i*S+j, b=i*S+(j+1)%S, c2=(i+1)*S+(j+1)%S, d=(i+1)*S+j; v(a); v(b); v(c2); v(a); v(c2); v(d); }
  rlEnd(); rlNormal3f(0,0,0);
}
// lathe around the local y axis through (x,y,z); rings may be offset (dz,dx) and elliptical
static void chLathe(float x,float y,float z,const PR* p,int m,int S,Color c,int k=K_SOLID){
  if(k!=PASS) return; m=std::min(m,CH_MAXR); S=std::max(3,std::min(S,CH_MAXS)); const float *C,*Sn; chTrig(S,C,Sn);
  for(int i=0;i<m;i++){ float cx=x+p[i].dx, cy=y+p[i].y, cz=z+p[i].dz; chC[i]=cv(cx,cy,cz);
    for(int j=0;j<S;j++) chP[i*S+j]=cv(cx+C[j]*p[i].rx, cy, cz+Sn[j]*p[i].rz); }
  chEmitGrid(m,S,c);
}
// ellipsoid
static void chEll(float x,float y,float z,float rx,float ry,float rz,int R,int S,Color c,int k=K_SOLID){
  if(k!=PASS) return; R=std::max(2,std::min(R,CH_MAXR-1)); PR p[CH_MAXR];
  for(int i=0;i<=R;i++){ float t=PI*i/R, s=sinf(t); p[i]={-cosf(t)*ry, rx*s, rz*s, 0,0}; }
  chLathe(x,y,z,p,R+1,S,c,k);
}
// ellipsoid with its own orientation (pitch about x, then roll about z)
static void chEllR(float x,float y,float z,float rx,float ry,float rz,float pitch,float roll,int R,int S,Color c,int k=K_SOLID){
  if(k!=PASS) return; Push(x,y,z); if(roll!=0) Rot(roll,0,0,1); if(pitch!=0) Rot(pitch,1,0,0); chEll(0,0,0,rx,ry,rz,R,S,c,k); Pop(); }
// lathe lying along +z (local y -> +z, local z -> -y)
static void chLZ(float x,float y,float z,const PR* p,int m,int S,Color c,int k=K_SOLID){
  if(k!=PASS) return; Push(x,y,z); Rot(90,1,0,0); chLathe(0,0,0,p,m,S,c,k); Pop(); }
// rounded rod along +z: radius r0 -> r1 over len, domed ends
static void chRodZ(float x,float y,float z,float r0,float r1,float len,int S,Color c,int k=K_SOLID){
  if(k!=PASS) return; PR p[6]={{-r0*0.35f,0,0,0,0},{-r0*0.12f,r0*0.8f,r0*0.8f,0,0},{0,r0,r0,0,0},{len,r1,r1,0,0},{len+r1*0.12f,r1*0.8f,r1*0.8f,0,0},{len+r1*0.35f,0,0,0,0}};
  chLZ(x,y,z,p,6,S,c,k); }
// smooth limb hanging down from the current pivot (top at y=0, far end at y=-len), round ends, muscle swell and an optional
// forward/back swell (bz) such as a calf
static void chLimbS(float len,float r0,float r1,int S,Color c,float bulge=0.08f,float bz=0,int k=K_SOLID,float rzk=0.95f){
  if(k!=PASS) return; PR p[8]; int m=0;
  p[m++]={r0*0.6f,0,0,0,0};
  for(int i=0;i<3;i++){ float t=i/2.f, r=(r0+(r1-r0)*t)*(1+bulge*sinf(PI*t)); p[m++]={-len*t,r,r*rzk,bz*sinf(PI*t),0}; }
  p[m++]={-len-r1*0.6f,0,0,0,0};
  chLathe(0,0,0,p,m,S,c,k);
}
// swept tube through points with per-point radius (parallel-transported frame), domed ends
static void chTube(const Vector3* P,const float* r,int n,int S,Color c,int k=K_SOLID){
  if(k!=PASS||n<2) return; n=std::min(n,CH_MAXR-2); S=std::max(3,std::min(S,CH_MAXS)); const float *C,*Sn; chTrig(S,C,Sn);
  Vector3 T=cNorm(cSub(P[1],P[0])); Vector3 up= fabsf(T.y)<0.9f? cv(0,1,0):cv(1,0,0); Vector3 N=cNorm(cCross(T,up));
  for(int i=0;i<n;i++){
    T=cNorm(cSub(P[std::min(i+1,n-1)],P[std::max(i-1,0)]));
    N=cNorm(cSub(N,cMul(T,cDot(N,T)))); Vector3 B=cCross(T,N);
    chC[i+1]=P[i];
    for(int j=0;j<S;j++) chP[(i+1)*S+j]=cAdd(P[i],cAdd(cMul(N,C[j]*r[i]),cMul(B,Sn[j]*r[i])));
  }
  Vector3 T0=cNorm(cSub(P[1],P[0])), T1=cNorm(cSub(P[n-1],P[n-2]));
  chC[0]=cSub(P[0],cMul(T0,r[0]*0.7f)); chC[n+1]=cAdd(P[n-1],cMul(T1,r[n-1]*0.7f));
  for(int j=0;j<S;j++){ chP[j]=chC[0]; chP[(n+1)*S+j]=chC[n+1]; }
  chEmitGrid(n+2,S,c);
}
// curved horn / spike / tusk / hair lock: base at (x,y,z), tip at (x+dx,y+h,z+dz); the bend follows t^2
static void chHorn(float x,float y,float z,float r,float h,float dx,float dz,Color c,int k=K_SOLID,int S=5,float rz=-1){
  if(k!=PASS) return; if(rz<0) rz=r; PR p[6]; int m=0; p[m++]={-0.25f*r*(h>0?1:-1),0,0,0,0};
  static const float TT3[4]={0,0.45f,0.8f,1}; for(int i=0;i<4;i++){ float t=TT3[i], w=powf(1-t,0.8f); p[m++]={h*t,r*w,rz*w,dz*t*t,dx*t*t}; }
  chLathe(x,y,z,p,m,S,c,k);
}
static Color chLift(Color c,int lo=64){ int mx=std::max((int)c.r,std::max((int)c.g,(int)c.b)); if(mx>=lo) return c;
  if(mx==0) return {(unsigned char)lo,(unsigned char)lo,(unsigned char)lo,c.a}; float k=(float)lo/mx; return {(unsigned char)(c.r*k),(unsigned char)(c.g*k),(unsigned char)(c.b*k),c.a}; }
static bool chBright(Color c){ return std::max((int)c.r,std::max((int)c.g,(int)c.b))>=120; }

// ---------------------------------------------------------------- weapon
// rifle, origin at the grip, pointing +z
static void chRifle(Color light){
  chEllR(0,-0.035f,-0.008f,0.014f,0.04f,0.02f,-14,0,3,6,CH_GUN);                       // pistol grip
  Box(0,0.012f,0.02f,0.04f,0.05f,0.24f,CH_GUN2);                                        // receiver
  Box(0,0.0f,0.02f,0.034f,0.03f,0.26f,Dk(CH_GUN2,0.8f));                                // lower receiver
  { PR p[5]={{0,0.024f,0.026f,0,0},{0.05f,0.025f,0.027f,0,0},{0.1f,0.022f,0.024f,0,0},{0.12f,0.016f,0.018f,0,0},{0.125f,0,0,0,0}};
    chLZ(0,0.014f,0.14f,p,5,7,CH_GUN); }                                                // handguard
  for(int i=0;i<2;i++){ PR g[3]={{0,0.026f,0.028f,0,0},{0.006f,0.028f,0.03f,0,0},{0.012f,0.026f,0.028f,0,0}}; chLZ(0,0.014f,0.16f+i*0.045f,g,3,7,Dk(CH_GUN,0.7f)); } // grip rings
  chRodZ(0,0.022f,0.26f,0.011f,0.01f,0.13f,6,CH_GUN);                                   // barrel
  chRodZ(0,0.022f,0.385f,0.016f,0.016f,0.03f,6,Dk(CH_GUN,0.8f));                        // muzzle brake
  Push(0,-0.045f,0.07f); Rot(14,1,0,0); Box(0,0,0,0.026f,0.085f,0.038f,CH_GUN); Pop();   // magazine
  { PR sc[6]={{-0.005f,0,0,0,0},{0,0.019f,0.019f,0,0},{0.02f,0.016f,0.016f,0,0},{0.1f,0.016f,0.016f,0,0},{0.125f,0.021f,0.021f,0,0},{0.13f,0.02f,0.02f,0,0}};
    chLZ(0,0.058f,-0.02f,sc,6,7,CH_GUN); }                                               // scope
  for(int i=0;i<2;i++) Box(0,0.043f,-0.0f+i*0.08f,0.012f,0.02f,0.014f,CH_GUN);          // scope mounts
  chEll(0,0.058f,0.11f,0.016f,0.016f,0.004f,2,7,light,K_EMIT);                         // scope lens
  { PR p[5]={{0,0.018f,0.03f,0,0},{0.06f,0.02f,0.04f,-0.008f,0},{0.12f,0.021f,0.048f,-0.016f,0},{0.135f,0.016f,0.04f,-0.017f,0},{0.14f,0,0,-0.017f,0}};
    Push(0,0.0f,-0.1f); Rot(180,0,1,0); chLZ(0,0,0,p,5,6,CH_GUN2); Pop(); }               // stock
  Box(0.022f,0.016f,0.04f,0.005f,0.01f,0.07f,light,K_EMIT);                             // charge light
}

// ---------------------------------------------------------------- heads
// shared organic head: cranium + face/jaw lathe + brow ridge + nose + ears. Head origin sits on the neck; face front at z~0.08.
struct HeadP{ float jaw=1, crown=1, chin=0, brow=1, nose=1, ear=1; float jawOpen=0; bool ears=true; };
static void chSkull(Color sk,const HeadP& hp){
  const Color skd=Dk(sk,0.9f);
  chEll(0,0.125f,-0.01f, 0.08f*hp.crown,0.088f*hp.crown,0.09f, 5,12, sk);                              // cranium
  const float j=hp.jaw;
  PR up[5]={{0.07f,0.07f*j,0.064f,0.016f,0},{0.09f,0.074f*std::max(1.f,j*0.95f),0.07f,0.008f,0},{0.11f,0.075f,0.072f,0.004f,0},{0.13f,0.07f,0.07f,0,0},{0.15f,0.05f,0.05f,0,0}};
  chLathe(0,0,0,up,5,12,sk);                                                                              // cheeks / mid face
  auto jaw=[&](){ PR p[5]={{0.012f,0,0,0.04f+hp.chin,0},{0.02f,0.03f*j,0.024f,0.034f+hp.chin,0},{0.04f,0.052f*j,0.046f,0.024f+hp.chin*0.6f,0},{0.065f,0.066f*j,0.06f,0.016f,0},{0.085f,0.068f*j,0.062f,0.012f,0}};
    chLathe(0,0,0,p,5,12,skd); };
  if(hp.jawOpen!=0){ Push(0,0.075f,-0.02f); Rot(hp.jawOpen,1,0,0); Push(0,-0.075f,0.02f); jaw(); Pop(); Pop(); } else jaw();
  chEll(0,0.117f,0.06f, 0.07f*hp.brow,0.014f*hp.brow,0.026f, 2,10, Dk(sk,0.94f));                     // brow ridge
  Push(0,0.098f,0.075f); Rot(-18,1,0,0); chEll(0,-0.02f,0.0f,0.012f*hp.nose,0.026f*hp.nose,0.014f*hp.nose,3,6,skd); Pop(); // nose
  chEll(0,0.071f,0.084f*std::min(1.15f,hp.nose),0.017f*hp.nose,0.009f*hp.nose,0.01f,2,6,skd);           // nostrils
  if(hp.ears) for(int s=-1;s<=1;s+=2) chEllR(s*0.081f,0.088f,-0.005f,0.011f*hp.ear,0.026f*hp.ear,0.017f*hp.ear,0,s*12,2,6,skd);
}
static void chCyLens(float x,float y,float z){ chRodZ(x,y,z-0.01f,0.024f,0.022f,0.026f,10,{64,66,76,255});
  chEll(x,y,z+0.022f,0.015f,0.015f,0.006f,3,10,{255,50,40,255},K_EMIT); }
static void chEyes(const Hum& d,bool emit,float y=0.098f,float spread=0.031f,float sz=1){
  for(int s=-1;s<=1;s+=2){
    if(s==1&&d.cyEye){ chCyLens(s*spread,y,0.066f); continue; }
    if(emit){ chEll(s*spread,y,0.07f,0.016f*sz,0.009f*sz,0.01f,2,7,d.eye,K_EMIT); continue; }
    chEll(s*spread,y,0.068f,0.016f*sz,0.011f*sz,0.011f,2,7,CH_WHITE);
    chEll(s*spread,y-0.001f,0.0775f,0.0075f*sz,0.0085f*sz,0.004f,2,6,d.eye); }
}
static void chBrows(Color c,float y=0.12f,float tilt=10,float w=0.022f,float th=0.006f){
  for(int s=-1;s<=1;s+=2) chEllR(s*0.032f,y,0.08f,w,th,0.008f,0,-s*tilt,2,6,c); }
static void chMouth(Color sk,float w=0.022f,float y=0.046f){ chEll(0,y,0.078f,w,0.0045f,0.007f,2,6,Dk(sk,0.5f)); }

// hair cap: a shell over the cranium whose open rim is tilted, so the hairline runs high over the forehead and low at the nape
static void chHairCap(Color h,float cover=96,float tilt=33,float sc=1){
  if(PASS!=K_SOLID) return; PR p[7]; const int m=7;
  for(int i=0;i<m;i++){ float ph=cover*DEG2RAD*i/(m-1); float r=sinf(ph); p[i]={cosf(ph)*0.094f*sc, 0.088f*sc*r, 0.094f*sc*r, 0,0}; }
  Push(0,0.125f,-0.014f); Rot(-tilt,1,0,0); chLathe(0,0,0,p,m,12,h); Pop(); }
static void chHumanHair(const Hum& d){
  Color h=d.hair; int style=((d.var*7)+(d.var/3))%4;
  chHairCap(h,style==2?92:98,style==1?30:34);
  if(style==0){ // spiky
    chHorn(0,0.2f,0.03f,0.028f,0.07f,0,0.03f,h); chHorn(0.04f,0.19f,0.01f,0.026f,0.065f,0.04f,-0.01f,h); chHorn(-0.04f,0.19f,0.01f,0.026f,0.065f,-0.04f,-0.01f,h);
    chHorn(0.025f,0.19f,-0.05f,0.028f,0.06f,0.03f,-0.07f,h); chHorn(-0.025f,0.19f,-0.05f,0.028f,0.06f,-0.03f,-0.07f,h); chHorn(0,0.14f,-0.08f,0.03f,0.04f,0,-0.08f,h);
    chHorn(0.03f,0.15f,0.07f,0.02f,-0.06f,-0.01f,0.025f,h); chHorn(-0.032f,0.155f,0.068f,0.018f,-0.055f,0.012f,0.025f,h);
  } else if(style==1){ // swept back with a fringe
    for(int i=-1;i<=1;i++) chHorn(i*0.042f,0.185f,0.04f,0.032f,0.03f,i*0.015f,-0.15f,h);
    chEll(0,0.13f,-0.07f,0.07f,0.07f,0.06f,4,10,h); chHorn(-0.045f,0.16f,0.07f,0.02f,-0.06f,0.012f,0.02f,h);
  } else if(style==2){ // short crop with sideburns
    for(int s=-1;s<=1;s+=2) chEll(s*0.079f,0.075f,0.012f,0.01f,0.038f,0.018f,3,8,h);
    chEll(0,0.198f,0.0f,0.07f,0.03f,0.07f,3,12,h);
  } else { // tied back: bun and loose strands
    chEll(0,0.14f,-0.1f,0.045f,0.042f,0.04f,4,10,h);
    chHorn(0,0.16f,-0.13f,0.022f,-0.09f,0,-0.02f,h);
    for(int s=-1;s<=1;s+=2) chHorn(s*0.072f,0.13f,0.04f,0.014f,-0.08f,s*0.004f,0.01f,h);
  }
}

static void chHead(const Hum& d,bool moving){
  const Color sk=d.skin, hr=d.hair;
  switch(d.shape){
    default: case 0: { // Driftborn
      HeadP hp; chSkull(sk,hp); chEyes(d,false); chBrows(Dk(hr,0.85f)); chMouth(sk); chHumanHair(d);
      } break;
    case 1: { // Kharn: broad face, mining helmet + lamp, forked beard
      HeadP hp; hp.jaw=1.12f; hp.nose=1.35f; hp.brow=1.15f; chSkull(sk,hp); chEyes(d,false,0.098f,0.031f,0.9f);
      for(int s=-1;s<=1;s+=2) chEllR(s*0.033f,0.12f,0.082f,0.026f,0.011f,0.012f,0,-s*8,3,8,hr);          // bushy brows
      PR b[7]={{0.1f,0,0,0.0f,0},{0.085f,0.077f,0.05f,0.02f,0},{0.05f,0.085f,0.062f,0.032f,0},{0.0f,0.076f,0.058f,0.045f,0},{-0.05f,0.055f,0.042f,0.058f,0},{-0.1f,0.026f,0.022f,0.068f,0},{-0.125f,0,0,0.072f,0}};
      chLathe(0,0,0,b,7,10,hr);                                                                          // beard
      for(int s=-1;s<=1;s+=2){ chHorn(s*0.012f,0.066f,0.09f,0.014f,-0.012f,s*0.05f,0.0f,hr,K_SOLID,5,0.01f); // moustache
        chEll(s*0.022f,-0.075f,0.095f,0.012f,0.016f,0.012f,2,6,CH_BUCKLE); }                              // beard rings
      Color hel={200,164,66,255};
      PR br[4]={{0.11f,0.085f,0.085f,0,0},{0.112f,0.118f,0.116f,0.004f,0},{0.124f,0.118f,0.116f,0.004f,0},{0.13f,0.09f,0.09f,0,0}};
      chLathe(0,0,0,br,4,12,Dk(hel,0.75f));                                                             // brim
      PR dm[6]={{0.12f,0.097f,0.095f,0,0},{0.16f,0.095f,0.094f,0,0},{0.2f,0.078f,0.077f,0,0},{0.225f,0.05f,0.05f,0,0},{0.235f,0.02f,0.02f,0,0},{0.237f,0,0,0,0}};
      chLathe(0,0,0,dm,6,12,hel);                                                                       // dome
      chEll(0,0.2f,-0.01f,0.016f,0.035f,0.1f,3,8,Dk(hel,0.82f));                                       // ridge
      chRodZ(0,0.16f,0.078f,0.03f,0.032f,0.03f,8,{72,74,84,255});                                    // lamp housing
      chEll(0,0.16f,0.112f,0.025f,0.025f,0.006f,3,10,{255,232,150,255},K_EMIT);
      } break;
    case 2: { // Skrit: long snout, round ears, beady eyes, whiskers
      Push(0,0,0,0,0.9f,0.9f,0.9f);
      HeadP hp; hp.jaw=0.85f; hp.nose=0; hp.ears=false; hp.crown=0.95f;
      chEll(0,0.12f,-0.01f,0.078f,0.082f,0.088f,5,12,sk);
      chEll(0,0.075f,0.02f,0.062f,0.06f,0.07f,4,10,Dk(sk,0.95f));                                       // cheeks
      PR sn[6]={{0,0.056f,0.05f,0,0},{0.04f,0.05f,0.043f,0.005f,0},{0.08f,0.036f,0.03f,0.012f,0},{0.11f,0.024f,0.02f,0.016f,0},{0.128f,0.014f,0.012f,0.018f,0},{0.134f,0,0,0.018f,0}};
      chLZ(0,0.09f,0.03f,sn,6,10,sk);                                                                    // snout
      chEll(0,0.071f,0.165f,0.016f,0.013f,0.012f,3,8,CH_PINK);                                          // nose
      chEll(0,0.05f,0.1f,0.03f,0.012f,0.045f,3,8,Dk(sk,0.8f));                                          // lower jaw
      for(int s=-1;s<=1;s+=2){ Box(s*0.007f,0.043f,0.138f,0.011f,0.022f,0.006f,CH_IVORY);                // incisors
        if(!(s==1&&d.cyEye)){ chEll(s*0.038f,0.115f,0.065f,0.017f,0.017f,0.012f,3,8,chLift(d.eye,30)); chEll(s*0.042f,0.12f,0.075f,0.005f,0.005f,0.003f,2,6,CH_WHITE,K_EMIT); }
        for(int w=0;w<3;w++){ Push(s*0.03f,0.078f-w*0.008f,0.14f,s*(18+w*10)); Rot(w*6.f-6.f,0,0,1); Box(s*0.05f,0,0,0.1f,0.0025f,0.0025f,{220,214,200,255}); Pop(); }
        Push(s*0.07f,0.19f,-0.015f); Rot(s*-22,0,0,1); chEll(0,0.03f,0,0.05f,0.05f,0.014f,4,10,hr); chEll(0,0.03f,0.009f,0.034f,0.034f,0.008f,4,10,CH_PINK); Pop(); }
      if(d.cyEye) chCyLens(0.038f,0.115f,0.062f);
      chHorn(0,0.19f,0.02f,0.02f,0.045f,0,-0.03f,Dk(hr,0.85f));
      Pop(); } break;
    case 3: { // Vel'Sari: fine features, long flowing hair, swept ears, glow marks
      HeadP hp; hp.jaw=0.88f; hp.nose=0.85f; hp.brow=0.8f; hp.chin=0.004f; hp.ears=false; chSkull(sk,hp);
      chEyes(d,true); chBrows(Dk(hr,0.8f),0.122f,16,0.02f,0.004f); chMouth(sk,0.018f);
      chHairCap(hr,100,30);
      PR lh[7]={{0.16f,0.05f,0.04f,-0.08f,0},{0.1f,0.088f,0.05f,-0.08f,0},{0.0f,0.096f,0.05f,-0.095f,0},{-0.15f,0.1f,0.044f,-0.11f,0},{-0.3f,0.088f,0.036f,-0.11f,0},{-0.39f,0.06f,0.024f,-0.1f,0},{-0.42f,0,0,-0.095f,0}};
      chLathe(0,0,0,lh,7,10,hr);                                                                         // long hair down the back
      for(int s=-1;s<=1;s+=2){
        Vector3 lk[4]={cv(s*0.075f,0.13f,0.04f),cv(s*0.088f,0.05f,0.045f),cv(s*0.085f,-0.06f,0.05f),cv(s*0.075f,-0.16f,0.04f)}; float lr[4]={0.018f,0.017f,0.014f,0.008f};
        chTube(lk,lr,4,6,hr);                                                                            // side locks
        chHorn(s*0.078f,0.1f,-0.01f,0.014f,0.06f,s*0.05f,-0.05f,sk,K_SOLID,5,0.007f);                    // swept ears
        chEllR(s*0.056f,0.074f,0.072f,0.0035f,0.022f,0.004f,0,s*10,2,6,d.glow,K_EMIT); }                 // cheek marks
      Push(0,0.15f,0.084f); Rot(45,0,0,1); chEll(0,0,0,0.012f,0.012f,0.005f,2,4,d.glow,K_EMIT); Pop();  // forehead mark
      chHorn(0.03f,0.21f,0.02f,0.026f,0.035f,0.02f,-0.05f,hr);
      } break;
    case 4: { // Chassis: rounded helmet shell, visor band, ear discs, antenna
      Color dk=Dk(sk,0.62f); Color vis= chBright(d.eye)? d.eye : chBright(d.glow)? d.glow : Color{90,220,255,255};
      PR hd[8]={{0.0f,0,0,0.01f,0},{0.004f,0.05f,0.05f,0.012f,0},{0.03f,0.07f,0.068f,0.01f,0},{0.08f,0.082f,0.082f,0.004f,0},{0.15f,0.084f,0.084f,0,0},{0.195f,0.07f,0.07f,0,0},{0.218f,0.04f,0.04f,0,0},{0.224f,0,0,0,0}};
      chLathe(0,0,0,hd,8,12,sk);
      chEll(0,0.11f,0.045f,0.082f,0.03f,0.045f,4,14,{40,42,50,255});                                    // visor recess
      chEll(0,0.11f,0.056f,0.072f,0.016f,0.036f,3,14,vis,K_EMIT);                                       // visor
      if(d.cyEye) chEll(0.032f,0.11f,0.092f,0.012f,0.012f,0.004f,2,8,{255,50,40,255},K_EMIT);
      PR jw[4]={{0.0f,0.05f,0.04f,0.035f,0},{0.03f,0.062f,0.05f,0.035f,0},{0.06f,0.06f,0.045f,0.03f,0},{0.07f,0.04f,0.03f,0.028f,0}};
      chLathe(0,0,0,jw,4,12,Dk(sk,0.85f));                                                              // jaw plate
      for(int i=-1;i<=1;i++) Box(i*0.016f,0.038f,0.08f,0.008f,0.03f,0.008f,dk);                         // grille
      for(int s=-1;s<=1;s+=2){ Push(s*0.08f,0.1f,0); Rot(90,0,0,1); Cyl(0,-0.012f,0,0.032f,0.034f,0.024f,8,dk); Cyl(0,-0.016f,0,0.016f,0.016f,0.032f,6,{70,74,84,255}); Pop(); } // ear discs
      Cyl(0.04f,0.17f,-0.02f,0.005f,0.008f,0.13f,5,{130,134,146,255});
      chEll(0.04f,0.305f,-0.02f,0.014f,0.014f,0.014f,3,8,fmodf(TT,1.1f)<0.3f?Color{255,80,60,255}:Color{110,40,36,255},K_EMIT);
      } break;
    case 5: { // Gorvak: heavy underbite jaw, tusks, low brow, crest
      Push(0,0,0,0,1.08f,1.08f,1.08f);
      HeadP hp; hp.jaw=1.3f; hp.crown=0.95f; hp.brow=1.35f; hp.nose=1.45f; hp.chin=0.012f; hp.ear=0.9f; chSkull(sk,hp);
      chEyes(d,false,0.1f,0.032f,0.75f); chMouth(sk,0.042f,0.05f);
      chEll(0,0.115f,0.07f,0.088f,0.02f,0.03f,3,12,Dk(sk,0.82f));                                      // heavy brow
      for(int s=-1;s<=1;s+=2) chHorn(s*0.045f,0.035f,0.086f,0.013f,0.07f,s*0.016f,0.012f,CH_IVORY,K_SOLID,5); // tusks
      for(int i=0;i<4;i++) chHorn(0,0.2f-i*0.03f,0.02f-i*0.04f,0.016f,0.06f-i*0.006f,0,-0.05f,hr,K_SOLID,5,0.03f); // crest
      Pop(); } break;
    case 6: { // Reaver: mohawk, respirator mask with filters, glowing goggles
      HeadP hp; hp.crown=0.96f; chSkull(sk,hp); chBrows(Dk(sk,0.7f),0.124f);
      Color mk={74,70,76,255};
      PR ms[5]={{0.0f,0.03f,0.03f,0.045f,0},{0.015f,0.06f,0.058f,0.03f,0},{0.05f,0.077f,0.075f,0.02f,0},{0.085f,0.082f,0.08f,0.012f,0},{0.092f,0.078f,0.076f,0.012f,0}};
      chLathe(0,0,0,ms,5,12,mk);                                                                         // mask
      for(int s=-1;s<=1;s+=2){ Push(s*0.04f,0.035f,0.07f,s*30); chRodZ(0,0,0,0.021f,0.02f,0.025f,8,{100,96,94,255}); Pop(); } // filters
      PR gb[4]={{0.086f,0.088f,0.084f,0.004f,0},{0.088f,0.092f,0.09f,0.004f,0},{0.112f,0.092f,0.09f,0.004f,0},{0.114f,0.088f,0.084f,0.004f,0}};
      chLathe(0,0,0,gb,4,12,{62,58,60,255});                                                            // goggle band
      for(int s=-1;s<=1;s+=2){
        if(s==1&&d.cyEye){ chCyLens(s*0.032f,0.1f,0.07f); continue; }
        chRodZ(s*0.032f,0.1f,0.07f,0.022f,0.02f,0.016f,10,{50,48,52,255});
        chEll(s*0.032f,0.1f,0.09f,0.016f,0.014f,0.005f,2,10,d.glow,K_EMIT); }
      for(int i=0;i<6;i++){ float z=0.06f-i*0.03f; float hh=0.05f+0.035f*sinf(0.4f+i*0.55f); chHorn(0,0.2f-fabsf(z+0.02f)*0.5f,z,0.02f,hh,0,-0.03f,hr,K_SOLID,5,0.009f); }
      } break;
    case 7: { // Husk: slack open jaw, milky glowing eyes, pustules
      HeadP hp; hp.crown=0.98f; hp.jawOpen=22+sinf(TT*5)*5; hp.nose=0.8f; chSkull(sk,hp);
      chEyes(d,true,0.1f,0.032f,0.9f);
      chEll(0,0.062f,0.03f,0.05f,0.025f,0.05f,3,10,CH_MOUTH);                                            // throat
      for(int i=-1;i<=1;i+=2) chHorn(i*0.022f,0.064f,0.075f,0.006f,-0.018f,0,0,CH_IVORY,K_SOLID,5);
      chEll(-0.03f,0.17f,-0.035f,0.06f,0.05f,0.06f,4,10,hr);                                            // patchy hair
      chEll(0.07f,0.12f,0.04f,0.02f,0.02f,0.02f,3,8,d.glow,K_EMIT); chEll(-0.05f,0.19f,-0.03f,0.017f,0.017f,0.017f,3,8,d.glow,K_EMIT);
      } break;
    case 8: { // Stalker: long skull, slit eyes, bone spines
      Push(0,0,0,0,0.9f,1.35f,1.08f);
      HeadP hp; hp.jaw=0.8f; hp.crown=0.78f; hp.nose=0.6f; hp.ears=false; chSkull(sk,hp); chMouth(sk,0.04f);
      for(int s=-1;s<=1;s+=2){ if(s==1&&d.cyEye){ chCyLens(0.034f,0.1f,0.064f); continue; }
        chEllR(s*0.034f,0.1f,0.074f,0.02f,0.0055f,0.008f,0,-s*14,2,8,chBright(d.eye)?d.eye:d.glow,K_EMIT); }
      for(int i=0;i<3;i++) chHorn(0,0.17f-i*0.04f,-0.05f-i*0.015f,0.018f,0.07f,0,-0.07f,Dk(sk,0.8f));
      Pop(); } break;
  }
}

// ---------------------------------------------------------------- humanoid
static PR chTP[9]; static const int chTPn=9;   // current torso profile (upper-body frame) for conforming straps
static PR chTorsoAt(float y){ if(y<=chTP[0].y) return chTP[0];
  for(int i=0;i<chTPn-1;i++) if(y<=chTP[i+1].y){ float t=(y-chTP[i].y)/std::max(1e-5f,chTP[i+1].y-chTP[i].y);
    return {y,chTP[i].rx+(chTP[i+1].rx-chTP[i].rx)*t,chTP[i].rz+(chTP[i+1].rz-chTP[i].rz)*t,chTP[i].dz+(chTP[i+1].dz-chTP[i].dz)*t,0}; }
  return chTP[chTPn-1]; }
// diagonal strap hugging the torso: plane through (0,y0) tilted by 'tilt' degrees (rises toward +x)
static void chSash(float y0,float tilt,float th,Color c){
  if(PASS!=K_SOLID) return; const int N=14; Vector3 P[N+1]; float R[N+1]; float tn=tanf(tilt*DEG2RAD);
  for(int i=0;i<=N;i++){ float a=2*PI*i/N, ca=cosf(a), sa=sinf(a), y=y0, x=0, z=0;
    for(int it=0;it<3;it++){ PR q=chTorsoAt(y); x=q.rx*ca*1.05f+ca*th; z=q.dz+q.rz*sa*1.05f+sa*th; y=y0+x*tn; }
    P[i]=cv(x,y,z); R[i]=th*1.1f; }
  chTube(P,R,N+1,4,c); }
// vertical strap from the belt over the shoulder down the back at |x|=x
static void chBrace(float x,float th,Color c){
  if(PASS!=K_SOLID) return; const int N=12; Vector3 P[N]; float R[N]; float top=chTP[4].y; int m=0;
  for(int i=0;i<4;i++){ float y=0.01f+(top-0.01f)*i/3.f; PR q=chTorsoAt(y); float u=std::min(0.95f,fabsf(x)/q.rx); P[m]=cv(x,y,q.dz+q.rz*sqrtf(1-u*u)*1.04f+th); R[m++]=th*1.2f; }
  { PR q=chTorsoAt(top+0.025f); P[m]=cv(x*0.95f,top+0.035f,q.dz+q.rz*0.2f); R[m++]=th*1.2f; P[m]=cv(x*0.95f,top+0.035f,q.dz-q.rz*0.3f); R[m++]=th*1.2f; }
  for(int i=0;i<3;i++){ float y=top-(top-0.02f)*(i+1)/3.f; PR q=chTorsoAt(y); float u=std::min(0.95f,fabsf(x)/q.rx); P[m]=cv(x,y,q.dz-q.rz*sqrtf(1-u*u)*1.04f-th); R[m++]=th*1.2f; }
  chTube(P,R,m,4,c); }
// armour shell following the torso between heights y0..y1, puffed out by 'sc'
static void chCuirass(float y0,float y1,float sc,int S,Color c,float front=0){
  PR p[8]; int m=0; PR q=chTorsoAt(y0);
  p[m++]={y0-0.004f,q.rx*sc*0.94f,q.rz*sc*0.94f,q.dz+front,0};
  for(int i=0;i<5;i++){ float y=y0+(y1-y0)*i/4.f; q=chTorsoAt(y); p[m++]={y,q.rx*sc,q.rz*sc,q.dz+front*(1+sinf(PI*i/4.f)),0}; }
  q=chTorsoAt(y1); p[m++]={y1+0.004f,q.rx*sc*0.94f,q.rz*sc*0.94f,q.dz+front,0};
  chLathe(0,0,0,p,m,S,c); }
static void chHand(float s,float ws,Color hc,bool fist,bool cy){
  chEll(0,-0.035f,0.004f,0.03f*ws,0.036f,0.016f,3,6,hc);                                     // palm
  Push(0,-0.064f,0.006f); Rot(fist?-60.f:-18.f,1,0,0);
  chEll(0,-0.018f,0.006f,0.029f*ws,0.026f,0.015f,2,6,cy?Dk(hc,1.2f):Dk(hc,0.95f)); Pop();      // fingers
  chEllR(-s*0.026f*ws,-0.03f,0.016f,0.01f,0.024f,0.011f,-20,s*25,2,5,hc);                      // thumb
}
static void DrawHum(const Hum& din,float walk,float breathe,bool aim){
  Hum d=din; d.skin=chLift(d.skin); d.hair=chLift(d.hair); d.cloth=chLift(d.cloth); d.pants=chLift(d.pants); d.boots=chLift(d.boots,58); d.armor=chLift(d.armor);
  const int sh=d.shape; const float hs=d.hs, ws=d.ws;
  const bool armoured= sh==1||sh==4||sh==5||sh==6;
  const bool robot= sh==4;
  const bool moving= fabsf(walk)>0.001f;
  const float sw= moving? sinf(walk):0, cw= moving? cosf(walk):0;
  const float bob= moving? fabsf(cw)*0.018f*hs : 0;
  const float by= breathe*0.008f*hs;
  const float hunch= d.hunch? 26.f : sh==8? 10.f : sh==5? 6.f : 0.f;
  const Color trim= Dk(d.cloth,0.72f);
  const Color joint= robot? Color{70,74,84,255} : Dk(d.pants,0.8f);

  // ---- legs
  const float hipY=0.47f*hs+bob, thL=0.22f*hs, shL=0.2f*hs, ank=hipY-thL-shL;
  for(int s=-1;s<=1;s+=2){
    float th= -sw*s*28.f - (d.hunch?12.f:0.f);
    float kn= 6.f + 42.f*std::max(0.f,s*cw) + (d.hunch?18.f:0.f);
    rlPushMatrix(); rlTranslatef(s*0.075f*ws,hipY,0); Rot(th,1,0,0);
    if(robot){ chEll(0,0,0,0.05f,0.05f,0.05f,3,8,joint); chLimbS(thL,0.056f*ws,0.046f*ws,8,d.pants,0.05f,0.004f); }
    else chLimbS(thL,0.066f*ws,0.047f*ws,8,d.pants,0.1f,0.008f);
    if(sh==1||sh==6) Box(s*0.06f*ws,-thL*0.5f,0.012f,0.024f,0.06f,0.05f,CH_LEATHER);           // thigh pouch
    rlTranslatef(0,-thL,0);
    if(robot){ Push(0,0,0); Rot(90,0,0,1); Cyl(0,-0.05f*ws,0,0.03f,0.03f,0.1f*ws,6,joint); Pop(); }
    if(!robot) chEll(0,0,0,0.051f*ws,0.05f,0.05f,3,7,d.pants);                                      // knee
    chEll(0,-0.004f,0.034f, 0.036f*ws,0.042f,0.024f, 3,8, armoured? d.armor : Dk(d.pants,0.85f));   // kneecap / pad
    Rot(kn,1,0,0);
    if(d.cyLeg){ chLimbS(shL*0.5f,0.048f*ws,0.042f*ws,8,CH_CYB,0.02f); rlPushMatrix(); rlTranslatef(0,-shL*0.5f,0);
      Cyl(0,-0.012f,0,0.038f*ws,0.038f*ws,0.016f,6,CH_CYBD); chLimbS(shL*0.5f,0.043f*ws,0.036f*ws,8,CH_CYB,0.02f); rlPopMatrix();
      chEll(0,-0.03f,0.045f,0.014f,0.022f,0.008f,2,6,CH_CYGLOW,K_EMIT); }
    else chLimbS(shL,0.05f*ws,0.035f*ws,7,d.pants,0.14f,-0.012f);
    rlTranslatef(0,-shL,0); Rot(-(th+kn),1,0,0);   // foot stays level with the floor
    { const float bt=ank+0.03f*hs; // boot shaft from the floor up to the cuff
      PR p[5]={{-ank+0.02f,0.05f*ws,0.056f,0.004f,0},{-ank+bt*0.5f,0.046f*ws,0.05f,0,0},{-ank+bt,0.053f*ws,0.056f,0,0},{-ank+bt+0.008f,0.05f*ws,0.052f,0,0},{-ank+bt+0.01f,0,0,0,0}};
      chLathe(0,0,0,p,5,8,d.boots); }
    chEll(0,-ank+0.034f,0.05f,0.047f*ws,0.034f,0.075f,4,10,Dk(d.boots,1.08f));                    // toe cap
    { PR so[4]={{-ank,0,0,0.03f,0},{-ank+0.001f,0.05f*ws,0.1f,0.03f,0},{-ank+0.016f,0.054f*ws,0.104f,0.03f,0},{-ank+0.02f,0,0,0.03f,0}};
      chLathe(0,0,0,so,4,8,Dk(d.boots,0.62f)); }                                                   // sole
    rlPopMatrix();
  }

  // ---- hips
  rlPushMatrix(); rlTranslatef(0,hipY,0);
  { Color pc= robot? joint : d.pants;
    PR p[6]={{-0.095f*hs,0,0,0,0},{-0.085f*hs,0.06f*ws,0.05f,0,0},{-0.06f*hs,0.112f*ws,0.074f,0,0},{-0.02f*hs,0.12f*ws,0.08f,0,0},{0.03f*hs,0.112f*ws,0.077f,0,0},{0.05f*hs,0.1f*ws,0.07f,0,0}};
    chLathe(0,0,0,p,6,12,pc); }
  { PR b[4]={{0.016f*hs,0.118f*ws,0.08f,0,0},{0.02f*hs,0.124f*ws,0.086f,0,0},{0.05f*hs,0.124f*ws,0.086f,0,0},{0.054f*hs,0.118f*ws,0.08f,0,0}};
    chLathe(0,0,0,b,4,12,robot? Dk(d.skin,0.7f) : CH_LEATHER); }                                     // belt
  if(!robot) Box(0,0.035f*hs,0.086f,0.044f,0.032f*hs,0.012f,CH_BUCKLE);
  if(sh==1||sh==6) for(int s=-1;s<=1;s+=2) Box(s*0.1f*ws,0.02f*hs,0.045f,0.04f,0.05f*hs,0.04f,CH_LEATHER); // pouches
  if(sh==0||sh==2) Box(0.1f*ws,0.015f*hs,-0.04f,0.036f,0.05f*hs,0.05f,CH_LEATHER);                       // hip bag
  if(sh==3){ PR r[5]={{-0.33f*hs,0.16f*ws,0.12f,-0.01f,0},{-0.2f*hs,0.145f*ws,0.105f,-0.006f,0},{-0.06f*hs,0.13f*ws,0.09f,0,0},{0.02f*hs,0.125f*ws,0.086f,0,0},{0.03f*hs,0.1f*ws,0.07f,0,0}};
    chLathe(0,0,0,r,5,12,trim); PR hm[3]={{-0.33f*hs,0.162f*ws,0.122f,-0.01f,0},{-0.31f*hs,0.16f*ws,0.12f,-0.009f,0},{-0.29f*hs,0.157f*ws,0.117f,-0.009f,0}}; chLathe(0,0,0,hm,3,12,d.glow,K_EMIT); }                          // robe tails (+hem)
  if(sh==2){ // segmented swaying tail
    Vector3 P[8]; float R[8]; float r=0.026f; Vector3 q=cv(0,-0.03f*hs,-0.07f*ws); float pitch=62*DEG2RAD, yaw=0;
    for(int i=0;i<8;i++){ P[i]=q; R[i]=r; float swy=(sinf(TT*2.2f-i*0.6f)*(6+i*2)+(moving? sinf(walk*2-i*0.5f)*10:0))*DEG2RAD;
      yaw+=swy*0.6f; pitch-=10*DEG2RAD; float L=0.06f;
      q=cAdd(q,cv(sinf(yaw)*cosf(pitch)*L,-sinf(pitch)*L*0.6f-0.004f,-cosf(yaw)*cosf(pitch)*L)); r*=0.86f; }
    chTube(P,R,8,6,CH_PINK);
    for(int i=1;i<7;i+=2) chEll(P[i].x,P[i].y,P[i].z,R[i]*1.12f,R[i]*1.12f,R[i]*1.12f,3,6,Dk(CH_PINK,0.85f)); }

  // ---- upper body (pivots at the waist for hunching)
  rlTranslatef(0,0.056f*hs,0); Rot(hunch+(moving?3.f:0.f),1,0,0);
  const float chestTop=0.21f*hs+by, rzC=0.098f+breathe*0.004f, CT=chestTop;
  const float chW= sh==3||sh==8? 0.9f : sh==1||sh==5? 1.06f : 1.f;   // chest flare
  { Color tc= robot? Dk(d.skin,0.8f) : d.cloth;
    PR p[9]={{-0.005f,0.104f*ws,0.075f,0,0},{CT*0.22f,0.108f*ws,0.078f,0.002f,0},{CT*0.48f,0.132f*ws*chW,0.088f,0.006f,0},{CT*0.7f,0.158f*ws*chW,rzC,0.01f,0},
             {CT*0.88f,0.168f*ws*chW,rzC*0.93f,0.008f,0},{CT+0.006f,0.152f*ws,0.078f,0.002f,0},{CT+0.024f,0.11f*ws,0.062f,0,0},{CT+0.036f,0.055f*ws,0.048f,0,0},{CT+0.04f,0,0,0,0}};
    for(int i=0;i<9;i++) chTP[i]=p[i];
    chLathe(0,0,0,p,9,14,tc); }
  const float neckL= sh==3? 0.075f*hs : sh==1||sh==5? 0.035f*hs : 0.06f*hs, neckY=chestTop+0.03f*hs;
  Cyl(0,neckY-0.02f,0.005f,0.036f*std::min(ws,1.15f),0.042f*std::min(ws,1.15f),neckL+0.03f,6,robot?joint:d.skin);   // neck
  // collar / clothing detail
  const float fz=0.092f+(rzC-0.098f);
  if(!robot&&sh!=8&&sh!=7){ PR c[4]={{CT+0.008f,0.13f*ws,0.088f,0.004f,0},{CT+0.02f,0.122f*ws,0.084f,0.004f,0},{CT+0.04f,0.074f*ws,0.062f,0.004f,0},{CT+0.048f,0.054f*ws,0.052f,0.004f,0}};
    chLathe(0,0,0,c,4,12,trim); }
  if(sh==1||sh==6){ for(int s=-1;s<=1;s+=2) chBrace(s*0.07f*ws,0.008f,CH_LEATHER); }                       // braces
  else if(sh==0||sh==2||sh==3){ chSash(0.1f*hs,30,0.009f,CH_LEATHER);                               // bandolier hugging the torso
    { PR q=chTorsoAt(0.1f*hs+0.04f*0.577f); Push(0.04f,0.1f*hs+0.023f,q.dz+q.rz*1.08f); Rot(30,0,0,1); Box(0,0,0,0.026f,0.022f,0.01f,CH_BUCKLE); Pop(); } }
  if(sh==3){ chEll(0,CT-0.01f,0.04f,0.07f*ws,0.04f,0.06f,3,12,trim); Box(0,0.12f*hs+by,fz+0.002f,0.008f,0.13f*hs,0.006f,d.glow,K_EMIT); }
  if(robot){ chCuirass(CT*0.42f,CT*0.97f,1.06f,14,d.skin,0.006f);                                         // chest plate
    for(int i=0;i<3;i++) chEll(0,0.12f*hs+by+i*0.026f,fz+0.012f,0.045f,0.004f,0.004f,2,6,d.glow,K_EMIT);
    for(int i=0;i<2;i++){ PR r[3]={{0.03f*hs+i*0.035f*hs,0.112f*ws,0.08f,0,0},{0.042f*hs+i*0.035f*hs,0.118f*ws,0.085f,0,0},{0.054f*hs+i*0.035f*hs,0.112f*ws,0.08f,0,0}}; chLathe(0,0,0,r,3,12,d.skin); } } // ab rings
  if(sh==5){ chCuirass(CT*0.3f,CT*0.98f,1.07f,14,d.armor,0.008f);                                          // chest plate
    for(int s=-1;s<=1;s+=2){ PR q=chTorsoAt(CT*0.62f); chEll(s*0.07f*ws,CT*0.62f,q.dz+q.rz*1.07f+0.008f,0.012f,0.012f,0.008f,2,6,CH_BUCKLE); } }
  if(sh==8) for(int i=0;i<3;i++){ PR r[3]={{0.09f*hs+i*0.032f*hs,0.13f*ws,0.088f,0.006f,0},{0.096f*hs+i*0.032f*hs,0.136f*ws,0.094f,0.006f,0},{0.102f*hs+i*0.032f*hs,0.13f*ws,0.088f,0.006f,0}};
    chLathe(0,0,0,r,3,12,Dk(d.skin,0.75f)); }                                                            // ribs
  if(sh==7){ chEll(0.09f*ws,0.17f*hs,-0.07f,0.03f,0.03f,0.03f,3,8,d.glow,K_EMIT); chEll(-0.06f*ws,0.12f*hs,-0.085f,0.026f,0.026f,0.026f,3,8,d.glow,K_EMIT); chEll(0.13f*ws,chestTop+0.02f,0.0f,0.024f,0.024f,0.024f,3,8,d.glow,K_EMIT);
    Box(-0.05f*ws,0.08f*hs,0.08f,0.05f,0.06f,0.012f,Dk(d.cloth,0.8f)); }                                  // torn patch
  if(d.cyCore){ Color pc=Mx({150,20,30,255},{255,110,110,255},0.5f+0.5f*sinf(TT*4.f));
    chRodZ(0,0.15f*hs+by,fz-0.02f,0.04f,0.036f,0.02f,10,{70,74,86,255}); chEll(0,0.15f*hs+by,fz+0.012f,0.026f,0.026f,0.01f,3,10,pc,K_EMIT); }
  if(armoured) for(int s=-1;s<=1;s+=2){ // shoulder pads: domed shells
    Push(s*0.18f*ws,chestTop+0.012f*hs,0); Rot(-s*26,0,0,1);
    PR p[5]={{-0.032f,0.082f*ws,0.09f,0,0},{-0.022f,0.09f*ws,0.098f,0,0},{0.008f,0.084f*ws,0.092f,0,0},{0.034f,0.054f*ws,0.06f,0,0},{0.045f,0,0,0,0}};
    chLathe(0,0,0,p,5,10,d.armor);
    if(sh==6) chHorn(0,0.04f,0,0.016f,0.06f,s*0.02f,0,CH_IVORY);
    if(sh==1||sh==5) for(int i=-1;i<=1;i+=2) chEll(i*0.035f,0.01f,0.07f,0.008f,0.008f,0.008f,2,6,CH_BUCKLE);
    Pop(); }
  if(sh==2) Box(-0.0f,0.15f*hs,-0.1f,0.12f*ws,0.12f*hs,0.05f,CH_LEATHER);                                  // little pack

  // ---- arms
  const float armK= sh==8? 1.45f:1.f, uaL=0.17f*hs*armK, faL=0.15f*hs*armK;
  const Color upperC= (sh==2||sh==5||sh==7||sh==8)? d.skin : robot? d.pants : d.cloth;
  const Color foreC= (sh==1)? trim : robot? d.skin : d.skin;
  const Color handC= robot? Dk(d.skin,0.8f) : (sh==1||sh==5||sh==6)? Mx(d.boots,CH_LEATHER,0.5f) : d.skin;
  for(int s=-1;s<=1;s+=2){
    bool gunArm= aim&&d.gun&&s==-1, offArm= aim&&d.gun&&s==1, cy= d.cyArm&&s==-1;
    float a= sw*s*30.f + breathe*2.f, el= -14.f-(moving?8.f:0.f), roll= s*(6.f+(ws-1)*18.f+breathe*1.5f);
    if(d.hunch){ a-= hunch*0.9f+18.f; el=-20; }
    if(sh==8) a-= hunch;
    if(d.blades) el=-32;
    if(gunArm){ a=-78; el=-8; roll=-s*6.f; }
    if(offArm){ a=-58; el=-38; roll=-s*26.f; }
    rlPushMatrix(); rlTranslatef(s*0.185f*ws,chestTop-0.012f*hs,0); Rot(a,1,0,0); Rot(roll,0,0,1);
    chEll(0,-0.01f,0,0.058f*ws,0.06f,0.056f,4,10, cy? CH_CYBD : robot? joint : armoured? d.armor : upperC);              // deltoid / shoulder joint
    if(cy){ chLimbS(uaL*0.55f,0.044f*ws,0.04f*ws,8,CH_CYB,0.02f); Cyl(0,-uaL*0.66f,0,0.034f,0.034f,0.03f,6,CH_CYBD);
      Push(0,-uaL*0.6f,0); chLimbS(uaL*0.4f,0.04f*ws,0.042f*ws,8,CH_CYB,0.02f); Pop(); }
    else chLimbS(uaL,0.047f*ws,0.038f*ws,7,upperC,0.12f,-0.004f);
    rlTranslatef(0,-uaL,0);
    if(cy) chEll(0,0,0,0.04f,0.03f,0.04f,3,10,CH_CYGLOW,K_EMIT);
    else if(robot){ Push(0,0,0); Rot(90,0,0,1); Cyl(0,-0.045f,0,0.03f,0.03f,0.09f,6,joint); Pop(); }
    else chEll(0,0,0,0.043f*ws,0.043f,0.043f,3,8,upperC);                                          // elbow
    Rot(el,1,0,0);
    if(cy){ chLimbS(faL,0.04f*ws,0.033f*ws,8,CH_CYB,0.06f); Cyl(0,-faL*0.55f,0,0.039f,0.039f,0.016f,6,CH_CYBD);
      chEll(0,-faL*0.3f,0.03f,0.008f,0.03f,0.008f,2,6,CH_CYGLOW,K_EMIT); }
    else { chLimbS(faL,0.04f*ws,0.03f*ws,7,foreC,0.16f,0.004f);
      if(armoured||sh==6){ PR g[4]={{-faL*0.95f,0.036f*ws,0.034f,0,0},{-faL*0.9f,0.042f*ws,0.04f,0,0},{-faL*0.45f,0.047f*ws,0.045f,0,0},{-faL*0.4f,0.04f*ws,0.038f,0,0}};
        chLathe(0,0,0,g,4,8,d.armor); }                                                           // gauntlet
      if(sh==3) Cyl(0,-faL*0.6f,0,0.034f*ws,0.036f*ws,0.012f,6,d.glow,K_EMIT); }
    if(d.blades){ Frust(s*0.042f*ws,-faL*0.4f-0.42f,0.0f, 0,0, 0.008f,0.034f, 0.42f,4,CH_BLADE);
      Frust(s*0.042f*ws,-faL*0.4f-0.4f,0.03f, 0,0, 0.004f,0.006f, 0.38f,4,chBright(d.eye)?d.eye:d.glow,K_EMIT);
      chEll(s*0.038f*ws,-faL*0.45f,0,0.014f,0.03f,0.03f,3,8,CH_GUN); }
    rlTranslatef(0,-faL,0);
    Color hc= cy? CH_CYBD : handC;
    chHand((float)s,ws,hc,gunArm||offArm||d.blades,cy);
    if(cy) for(int i=-1;i<=1;i++) chHorn(i*0.018f,-0.085f,0.012f,0.007f,-0.045f,0,0.008f,{60,64,76,255},K_SOLID,5);  // claws
    else if(sh==8||sh==7) for(int i=-1;i<=1;i++) chHorn(i*0.018f,-0.08f,0.012f,0.007f,-0.04f,0,0.01f,Dk(CH_IVORY,0.85f),K_SOLID,5);
    if(gunArm){ rlTranslatef(0,-0.04f,0); Rot(-el,1,0,0); Rot(-roll,0,0,1); Rot(-a,1,0,0); Rot(-(hunch+(moving?3.f:0.f)),1,0,0); chRifle(CH_CYGLOW); }
    rlPopMatrix();
  }

  // ---- head
  rlPushMatrix(); rlTranslatef(0,neckY+neckL-0.005f,0.01f+(d.hunch?0.03f:0.f));
  Rot(-hunch*0.85f+sinf(TT*1.1f)*2.5f*(moving?0.4f:1.f),1,0,0);
  if(!aim) Rot(sinf(TT*0.45f+d.var)*6.f,0,1,0);
  chHead(d,moving);
  rlPopMatrix();
  rlPopMatrix();
}

// ---------------------------------------------------------------- non-humanoids
static void DrawCreature(int def,float walk){
  const bool mv= fabsf(walk)>0.001f; const float sw= mv? sinf(walk):0;
  switch(def){
    case E_BLOATER: { float p=1+0.04f*sinf(TT*3); Color c={150,164,72,255}, cd={112,124,56,255};
      for(int s=-1;s<=1;s+=2){ rlPushMatrix(); rlTranslatef(s*0.16f,0.22f,0); Rot(sw*s*25,1,0,0); chLimbS(0.13f,0.09f,0.075f,10,cd,0.1f);
        chEll(0,-0.19f,0.03f,0.09f,0.045f,0.11f,4,10,Dk(cd,0.9f)); rlPopMatrix(); }
      PR b[9]={{0.08f,0,0,0,0},{0.1f,0.2f,0.18f,0,0},{0.2f,0.35f*p,0.32f*p,0,0},{0.36f,0.42f*p,0.39f*p,0.01f,0},{0.5f,0.425f*p,0.395f*p,0.01f,0},
               {0.62f,0.37f*p,0.34f*p,0,0},{0.72f,0.26f,0.24f,-0.01f,0},{0.79f,0.13f,0.12f,-0.01f,0},{0.81f,0,0,-0.01f,0}};
      chLathe(0,0,0,b,9,18,c);
      chEll(0.15f,0.64f,0.12f,0.13f,0.1f,0.12f,5,10,cd); chEll(-0.22f,0.45f,-0.16f,0.16f,0.15f,0.15f,5,10,cd); chEll(0.25f,0.3f,-0.1f,0.12f,0.1f,0.12f,4,10,Dk(c,1.06f)); // lumps
      chEll(0,0.49f,0.36f*p,0.17f,0.05f,0.05f,4,12,CH_MOUTH);                                     // gash mouth
      for(int i=0;i<4;i++) chHorn(-0.09f+i*0.06f,0.535f,0.385f*p,0.012f,-0.045f,0,0.01f,CH_IVORY,K_SOLID,5);
      for(int i=0;i<3;i++) chHorn(-0.06f+i*0.06f,0.45f,0.385f*p,0.01f,0.035f,0,0.01f,CH_IVORY,K_SOLID,5);
      for(int s=-1;s<=1;s+=2){ chEll(s*0.08f,0.64f,0.31f*p,0.04f,0.032f,0.03f,3,8,{60,50,30,255}); chEll(s*0.08f,0.64f,0.335f*p,0.025f,0.02f,0.012f,3,8,{255,220,90,255},K_EMIT); }
      for(int i=0;i<6;i++){ float a=i*1.3f, yy=0.3f+fmodf(i*0.37f,1.f)*0.4f, rr=0.39f*p*(yy<0.55f?1:0.82f);
        float pu=0.055f+0.012f*sinf(TT*4+i); chEll(cosf(a)*rr,yy,sinf(a)*rr,pu,pu,pu,4,8,{220,244,90,255},K_EMIT); }
      for(int s=-1;s<=1;s+=2){ Push(s*0.38f*p,0.5f,0.05f); Rot(sinf(TT*2+s)*15-20,1,0,0); chLimbS(0.16f,0.05f,0.035f,8,cd,0.15f); chEll(0,-0.19f,0.01f,0.04f,0.035f,0.03f,3,8,cd); Pop(); }
      } break;
    case E_BROOD: { float p=1+0.03f*sinf(TT*2); Color c={130,66,98,255}, cd={92,46,72,255};
      for(int i=0;i<6;i++){ float a=((i+0.5f)*60.f)*DEG2RAD; float wig=sinf(TT*3+i)*0.04f; float ca=cosf(a), sa=sinf(a);
        Vector3 P[5]={cv(ca*0.3f,0.36f,sa*0.3f),cv(ca*0.62f,0.62f+wig,sa*0.62f),cv(ca*0.85f,0.66f+wig,sa*0.85f),cv(ca*1.0f,0.35f,sa*1.0f),cv(ca*1.05f,0.0f,sa*1.05f)};
        float R[5]={0.06f,0.045f,0.038f,0.022f,0.006f}; chTube(P,R,5,7,i%2?cd:Dk(cd,1.1f));
        chEll(P[2].x,P[2].y,P[2].z,0.045f,0.045f,0.045f,3,8,{200,180,160,255}); }                       // knee knobs
      PR b[9]={{0.1f,0,0,0,0},{0.12f,0.2f,0.2f,0,0},{0.3f,0.42f*p,0.4f*p,0,0},{0.5f,0.54f*p,0.5f*p,-0.02f,0},{0.68f,0.56f*p,0.52f*p,-0.02f,0},
               {0.86f,0.46f*p,0.42f*p,0,0},{1.0f,0.3f,0.27f,0.02f,0},{1.12f,0.13f,0.11f,0.03f,0},{1.17f,0,0,0.03f,0}};
      chLathe(0,0,0,b,9,18,c);
      for(int i=0;i<4;i++){ PR r[3]={{0.4f+i*0.15f,0.5f*p,0.46f*p,-0.02f,0},{0.42f+i*0.15f,0.56f*p,0.52f*p,-0.02f,0},{0.44f+i*0.15f,0.5f*p,0.46f*p,-0.02f,0}};
        if(i>0&&i<3) chLathe(0,0,0,r,3,18,cd); }                                                         // segment ridges
      for(int i=0;i<9;i++){ float a=(i*40.f+15)*DEG2RAD, yy=0.55f+(i%3)*0.2f, rr=(i%3==2?0.42f:0.52f)*p; chHorn(cosf(a)*rr,yy,sinf(a)*rr,0.045f,0.16f,cosf(a)*0.14f,sinf(a)*0.14f,{210,190,166,255},K_SOLID,5); }
      for(int i=0;i<5;i++) chEll(-0.16f+i*0.08f,0.8f+(i%2)*0.06f,0.47f*p,0.03f,0.03f,0.02f,3,8,{255,60,90,255},K_EMIT);
      for(int i=0;i<3;i++) chEll(-0.25f+i*0.25f,0.3f+(i%2)*0.1f,-0.42f,0.1f,0.11f,0.09f,5,10,{220,140,180,150},K_TRANS);   // egg sacs
      chEll(0,0.62f,0.48f*p,0.17f,0.045f,0.05f,4,12,CH_MOUTH);
      for(int s=-1;s<=1;s+=2) chHorn(s*0.1f,0.6f,0.5f*p,0.02f,-0.08f,s*0.02f,0.04f,{210,190,166,255},K_SOLID,5);  // mandibles
      } break;
    case E_DRONE: { float b=sinf(TT*4)*0.06f; Color c={140,146,162,255}, cd={84,88,100,255};
      rlPushMatrix(); rlTranslatef(0,0.72f+b,0); Rot(sinf(TT*1.7f)*6,0,0,1);
      PR h[8]={{-0.15f,0,0,0,0},{-0.14f,0.07f,0.07f,0,0},{-0.1f,0.17f,0.16f,0,0},{-0.04f,0.225f,0.21f,0,0},{0.0f,0.23f,0.215f,0,0},{0.05f,0.19f,0.18f,0,0},{0.09f,0.1f,0.1f,0,0},{0.105f,0,0,0,0}};
      chLathe(0,0,0,h,8,18,c);
      PR rim[3]={{-0.025f,0.235f,0.22f,0,0},{-0.01f,0.25f,0.235f,0,0},{0.005f,0.235f,0.22f,0,0}}; chLathe(0,0,0,rim,3,18,cd);
      chEll(0,-0.16f,0,0.045f,0.04f,0.045f,4,10,cd);                                                     // sensor
      chRodZ(0,-0.02f,0.15f,0.05f,0.045f,0.05f,10,{50,52,60,255});
      chEll(0,-0.02f,0.205f,0.033f,0.033f,0.01f,3,10,{255,60,40,255},K_EMIT);                           // eye
      for(int s=-1;s<=1;s+=2){ chEll(s*0.25f,-0.02f,0,0.07f,0.035f,0.05f,4,8,cd); chRodZ(s*0.25f,-0.03f,0.02f,0.012f,0.012f,0.06f,6,{56,58,66,255}); }
      Cyl(0,0.09f,0,0.02f,0.026f,0.09f,6,cd);                                                            // rotor mast
      chEll(0,0.18f,0,0.035f,0.015f,0.035f,3,8,cd);
      Push(0,0.18f,0,TT*900); for(int i=0;i<2;i++){ Push(0,0,0,i*90.f); chEll(0,0,0,0.31f,0.008f,0.03f,2,6,{70,74,84,255}); Pop(); } Pop();
      Cyl(0,0.175f,0,0.32f,0.32f,0.01f,10,{170,180,200,60},K_TRANS);
      Cyl(0.08f,0.06f,-0.1f,0.004f,0.006f,0.14f,5,cd);
      chEll(0.08f,0.205f,-0.1f,0.012f,0.012f,0.012f,3,8,fmodf(TT,0.8f)<0.25f?Color{255,80,60,255}:Color{100,40,36,255},K_EMIT);
      rlPopMatrix(); } break;
    case E_TURRET: case E_AUTOTURRET: { bool mine=def==E_AUTOTURRET;
      Color c= mine? Color{88,118,168,255}:Color{126,122,118,255}, cd= mine? Color{62,80,116,255}:Color{82,82,88,255}, lt= mine? Color{80,200,255,255}:Color{255,60,40,255};
      for(int i=0;i<3;i++){ float a=(i*120.f+30)*DEG2RAD; Vector3 P[3]={cv(0,0.12f,0),cv(sinf(a)*0.2f,0.1f,cosf(a)*0.2f),cv(sinf(a)*0.29f,0.02f,cosf(a)*0.29f)}; float R[3]={0.05f,0.04f,0.035f};
        chTube(P,R,3,8,cd); chEll(P[2].x,0.02f,P[2].z,0.06f,0.025f,0.06f,3,10,Dk(cd,0.85f)); }       // legs + feet
      PR bs[6]={{0.02f,0,0,0,0},{0.04f,0.16f,0.16f,0,0},{0.1f,0.2f,0.2f,0,0},{0.17f,0.17f,0.17f,0,0},{0.22f,0.1f,0.1f,0,0},{0.24f,0,0,0,0}};
      chLathe(0,0,0,bs,6,16,c);
      Cyl(0,0.2f,0,0.085f,0.095f,0.17f,6,cd);
      rlPushMatrix(); rlTranslatef(0,0.36f,0); Rot(sinf(TT*(mine?1.3f:0.7f))*25,0,1,0);
      PR hd[7]={{-0.01f,0,0,0,0},{0.0f,0.16f,0.17f,0,0},{0.05f,0.2f,0.21f,0,0},{0.12f,0.2f,0.2f,0,0},{0.19f,0.15f,0.15f,-0.01f,0},{0.23f,0.08f,0.08f,-0.01f,0},{0.24f,0,0,-0.01f,0}};
      chLathe(0,0,0,hd,7,16,c);
      Box(0,0.12f,-0.19f,0.2f,0.14f,0.1f,cd);                                                            // ammo box
      for(int s=-1;s<=1;s+=2){ chRodZ(s*0.075f,0.1f,0.14f,0.045f,0.04f,0.1f,10,cd);
        chRodZ(s*0.075f,0.1f,0.24f,0.022f,0.02f,0.16f,8,{56,58,66,255});
        for(int i=0;i<2;i++) Cyl(s*0.075f,0.1f,0.29f+i*0.05f,0.026f,0.026f,0.012f,5,Dk(cd,0.8f));
        chEll(s*0.075f,0.1f,0.405f,0.012f,0.012f,0.004f,2,6,{30,30,34,255}); }
      chEll(0,0.165f,0.17f,0.05f,0.022f,0.025f,3,10,{40,42,50,255}); chEll(0,0.165f,0.185f,0.036f,0.012f,0.015f,3,10,lt,K_EMIT); // sensor visor
      chEll(0,0.25f,0.02f,0.03f,0.03f,0.03f,3,8,fmodf(TT,1.f)<0.5f?lt:Dk(lt,0.4f),K_EMIT);
      if(!mine) for(int s=-1;s<=1;s+=2) Box(s*0.2f,0.08f,0.02f,0.012f,0.04f,0.14f,{220,180,40,255});
      rlPopMatrix(); } break;
    case E_WARDEN: case E_PRIME: { bool pr=def==E_PRIME; Color b= pr? Color{180,56,50,255}:Color{206,166,64,255}, dk={90,94,106,255}, dk2={66,68,78,255};
      float cw= mv? cosf(walk):0, bob= mv? fabsf(cw)*0.03f:0, hip=0.6f+bob;
      for(int s=-1;s<=1;s+=2){ float t=sw*s*20.f, ke= 18.f*std::max(0.f,s*cw);
        rlPushMatrix(); rlTranslatef(s*0.24f,hip,0);
        chEll(0,0,0,0.09f,0.09f,0.09f,5,10,dk2);                                                         // hip joint
        Rot(-28+t-ke,1,0,0); chLimbS(0.3f,0.085f,0.065f,10,dk,0.08f);
        Push(s*0.02f,-0.15f,0.04f); Rot(-4,1,0,0); PR ar[5]={{-0.13f,0,0,0,0},{-0.12f,0.075f,0.05f,0,0},{0.0f,0.09f,0.065f,0.01f,0},{0.11f,0.075f,0.05f,0,0},{0.12f,0,0,0,0}};
        chLathe(0,0,0,ar,5,10,b); Pop();                                                                 // thigh armour
        rlTranslatef(0,-0.3f,0); Push(0,0,0); Rot(90,0,0,1); Cyl(0,-0.075f,0,0.06f,0.06f,0.15f,8,dk2); Pop(); // knee axle
        Rot(58+ke*2,1,0,0); chLimbS(0.32f,0.065f,0.05f,10,dk,0.06f);
        Cyl(0,-0.3f,-0.07f,0.014f,0.014f,0.26f,5,{150,154,166,255}); Cyl(0,-0.16f,-0.07f,0.022f,0.022f,0.12f,5,dk2); // hydraulic
        rlTranslatef(0,-0.32f,0); Rot(-(-28+t-ke+58+ke*2),1,0,0);
        float a=hip-0.542f;
        chEll(0,-a+0.05f,0.02f,0.07f,0.05f,0.07f,4,10,dk2);                                             // ankle
        chEll(0,-a+0.03f,0.04f,0.1f,0.035f,0.14f,4,12,dk2);                                             // foot
        for(int i=-1;i<=1;i++) chHorn(i*0.05f,-a+0.025f,0.15f,0.022f,-0.02f,0,0.06f,dk,K_SOLID,5);       // toes
        chHorn(0,-a+0.03f,-0.08f,0.02f,-0.025f,0,-0.06f,dk);                                            // heel spur
        rlPopMatrix(); }
      rlPushMatrix(); rlTranslatef(0,bob,0); Rot(sw*2.f,0,0,1);
      PR bd[9]={{0.5f,0,0,0,0},{0.52f,0.2f,0.17f,0,0},{0.6f,0.3f,0.26f,0,0},{0.72f,0.34f,0.29f,0.01f,0},{0.86f,0.34f,0.3f,0.02f,0},{0.96f,0.3f,0.27f,0.01f,0},{1.03f,0.2f,0.18f,0,0},{1.06f,0.1f,0.09f,0,0},{1.07f,0,0,0,0}};
      chLathe(0,0,0,bd,9,18,b);
      PR wb[3]={{0.6f,0.31f,0.27f,0,0},{0.63f,0.33f,0.29f,0,0},{0.66f,0.33f,0.29f,0.004f,0}}; chLathe(0,0,0,wb,3,18,Dk(b,0.75f)); // waist ring
      PR sm[3]={{0.955f,0.31f,0.28f,0.012f,0},{0.97f,0.315f,0.285f,0.012f,0},{0.985f,0.29f,0.265f,0.01f,0}}; chLathe(0,0,0,sm,3,18,dk2);   // collar seam
      chEll(0,1.055f,-0.02f,0.15f,0.03f,0.13f,4,14,dk);                                                  // top hatch
      chEll(0,1.075f,-0.02f,0.09f,0.02f,0.08f,3,12,dk2);
      for(int i=0;i<3;i++) Box(-0.1f+i*0.1f,0.8f,-0.3f,0.06f,0.16f,0.03f,dk2);                          // back vents
      for(int s=-1;s<=1;s+=2) chEllR(s*0.24f,0.92f,0.05f,0.12f,0.03f,0.2f,0,s*-35,3,10,Dk(b,0.85f));   // shoulder flanges
      chEll(0,0.85f,0.25f,0.26f,0.085f,0.06f,4,14,{40,42,50,255});                                       // visor recess
      chEll(0,0.852f,0.275f,0.21f,0.04f,0.045f,3,14,{120,220,255,255},K_EMIT);
      for(int i=0;i<4;i++) Box(-0.18f+i*0.12f,0.7f,0.29f,0.05f,0.05f,0.02f,i%2?Color{30,30,34,255}:Color{220,180,40,255});
      for(int s=-1;s<=1;s+=2){ Push(s*0.38f,0.82f,0.0f);
        chEll(0,0,0,0.09f,0.09f,0.09f,5,10,dk2);                                                       // shoulder joint
        PR pod[6]={{-0.16f,0,0,0,0},{-0.15f,0.08f,0.09f,0,0},{-0.05f,0.1f,0.11f,0,0},{0.1f,0.09f,0.1f,0,0},{0.17f,0.06f,0.065f,0,0},{0.19f,0,0,0,0}};
        chLZ(s*0.03f,0,0,pod,6,12,dk);                                                                 // weapon pod
        PR cv2[5]={{-0.12f,0,0,0,0},{-0.11f,0.11f,0.04f,0,0},{0.06f,0.12f,0.05f,0,0},{0.13f,0.08f,0.03f,0,0},{0.14f,0,0,0,0}};
        Push(s*0.03f,0.09f,0); Rot(90,1,0,0); chLathe(0,0,0,cv2,5,10,b); Pop();                            // pod cowl
        chRodZ(s*0.03f,-0.01f,0.18f,0.034f,0.03f,pr?0.26f:0.2f,10,dk2);
        chEll(s*0.03f,-0.01f,pr?0.465f:0.405f,0.02f,0.02f,0.006f,2,8,{255,150,60,255},K_EMIT);
        if(pr) chHorn(s*0.03f,0.13f,-0.04f,0.03f,0.1f,s*0.03f,-0.04f,dk2);
        Pop(); }
      for(int s=-1;s<=1;s+=2){ Push(s*0.12f,0.88f,-0.26f); Rot(-30,1,0,0); Cyl(0,0,0,0.045f,0.05f,0.13f,6,dk2); chEll(0,0.13f,0,0.03f,0.004f,0.03f,2,8,{255,140,60,255},K_EMIT); Pop(); } // exhausts
      if(pr){ Box(0,1.08f,-0.06f,0.3f,0.12f,0.22f,dk); for(int i=0;i<6;i++) chEll(-0.1f+(i%3)*0.1f,1.09f+(i/3)*0.05f-0.025f,0.055f,0.016f,0.014f,0.006f,2,6,{255,60,40,255},K_EMIT); }
      else { Cyl(0.14f,1.0f,-0.05f,0.006f,0.01f,0.2f,5,dk2); chEll(0,1.07f,0,0.045f,0.03f,0.045f,3,8,fmodf(TT,0.9f)<0.45f?Color{255,190,60,255}:Color{110,80,30,255},K_EMIT); }
      rlPopMatrix(); } break;
    case E_DECOY: { Color c={96,100,112,255}, cd={64,66,76,255}; Color lt= fmodf(TT,0.4f)<0.2f?Color{255,200,60,255}:Color{100,76,30,255};
      for(int i=0;i<3;i++){ float a=(i*120.f)*DEG2RAD; Vector3 P[2]={cv(0,0.12f,0),cv(sinf(a)*0.1f,0.0f,cosf(a)*0.1f)}; float R[2]={0.016f,0.01f}; chTube(P,R,2,6,cd); }
      PR bd[7]={{0.06f,0,0,0,0},{0.07f,0.08f,0.08f,0,0},{0.12f,0.13f,0.13f,0,0},{0.18f,0.135f,0.135f,0,0},{0.24f,0.1f,0.1f,0,0},{0.28f,0.04f,0.04f,0,0},{0.29f,0,0,0,0}};
      chLathe(0,0,0,bd,7,14,c);
      chEll(0,0.18f,0.12f,0.05f,0.018f,0.02f,3,8,lt,K_EMIT);
      Push(0,0.58f,0); Limb(0.3f,0.01f,0.015f,5,{140,146,160,255}); Pop();                                // antenna
      chEll(0,0.58f,0,0.04f,0.05f,0.04f,4,10,lt,K_EMIT);
      Push(0,0.45f,0,TT*120); Box(0,0,0,0.3f,0.01f,0.01f,{255,200,60,120},K_TRANS); Pop();
      } break;
  }
}
