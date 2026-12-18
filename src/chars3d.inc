// VOIDHAUL - 3D character models, included by render3d.cpp (uses its primitives: Box, Cyl, Sph, Frust, Limb, Push/Pop/Rot, PASS, K_*)
// Rounded "late-90s polygon" look: bodies are smooth lathed shells (radius profiles), ellipsoids and swept tubes with per-vertex
// normals, so torsos taper to the waist, limbs swell at the muscle and joints are round. Local space: feet at y=0, facing +z,
// character's right side is -x.
static const Color CH_LEATHER{128,88,58,255}, CH_BUCKLE{214,180,84,255}, CH_CYB{122,138,166,255}, CH_CYBD{78,86,104,255},
  CH_CYGLOW{90,220,255,255}, CH_GUN{66,68,78,255}, CH_GUN2{104,108,122,255}, CH_IVORY{236,226,196,255}, CH_PINK{232,146,156,255},
  CH_WHITE{232,228,218,255}, CH_BLADE{196,204,220,255}, CH_MOUTH{88,30,34,255}, CH_LENS{40,44,56,255};

struct Hum{ int shape; Color skin,hair,eye,glow,cloth,pants,boots,armor; float hs,ws; bool gun,blades,hunch; bool cyArm=false,cyLeg=false,cyCore=false,cyEye=false; int var=0; };

// Shapes (= LookInfo map): 0 Spireborn human, 1 Gwantso, 2 Paleborn, 3 Akma, 4 Castrani, 5 Legionary, 6 Triad, 7 Bloomed,
// 8 Glasshound (quadruped), 9 Unmade Adept, 10 Sapspitter, 11 Triad Dragonhead
static const Color CH_JADE{72,168,128,255}, CH_JADED{38,104,82,255}, CH_JGLOW{130,255,200,255}, CH_GOLD{226,186,88,255}, CH_AKW{236,236,230,255},
  CH_MOSS{84,130,52,255}, CH_MOSSD{56,94,38,255}, CH_LEAF{110,160,62,255}, CH_BUD{226,150,255,255}, CH_CRYS{150,236,255,255}, CH_CRYSD{96,190,220,255},
  CH_SAP{255,176,50,255}, CH_RED{168,30,32,255}, CH_INK{12,10,20,255}, CH_MARBLE{228,226,216,255};

static Hum HumFor(int look,Color mask){
  Hum h{}; int map; Color sk,hr,ey,gl,cl; bool m; LookInfo(look,&map,&sk,&hr,&ey,&gl,&cl,&m);
  h.shape=map; h.var=look; h.skin=sk; h.hair=hr; h.eye=ey; h.glow=gl; h.cloth=m?mask:cl;
  h.pants={74,78,94,255}; h.boots={72,62,58,255}; h.armor={104,110,126,255}; h.hs=1; h.ws=1; h.gun=false; h.blades=false; h.hunch=false;
  switch(map){
    case 0: h.pants={52,54,66,255}; h.boots={48,44,50,255}; break;                                                   // Spireborn
    case 1: h.hs=0.78f; h.ws=1.2f; h.pants={84,76,70,255}; h.boots={70,60,56,255}; h.armor={182,142,70,255}; break;  // Gwantso
    case 2: h.hs=0.74f; h.ws=0.9f; h.skin=h.hair; h.pants={98,86,72,255}; h.boots={84,72,64,255}; break;            // Paleborn
    case 3: h.hs=1.12f; h.ws=0.86f; h.pants={210,212,204,255}; h.boots={226,224,214,255}; h.armor=CH_AKW; break;     // Akma
    case 4: h.armor=h.skin; h.pants={92,88,78,255}; h.boots=Dk(h.skin,0.8f); break;                                  // Castrani
    case 5: h.hs=1.1f; h.ws=1.28f; h.pants={128,94,64,255}; h.boots={112,78,52,255}; h.armor={182,186,194,255}; break; // Legionary
    case 6: h.pants={34,34,40,255}; h.boots={28,28,32,255}; h.armor={160,30,36,255}; break;                          // Triad
    case 7: h.hunch=true; h.cloth=Mx(h.cloth,{96,100,104,255},0.4f); h.pants={84,84,84,255}; break;                  // Bloomed
    case 8: h.cloth=h.skin; h.pants=h.skin; break;                                                                   // Glasshound
    case 9: h.hs=1.06f; h.ws=0.9f; h.pants=h.cloth; h.boots=Dk(h.cloth,0.7f); break;                                 // Unmade Adept
    case 10: h.hunch=true; h.hs=1.05f; h.cloth=h.skin; h.pants=Dk(h.skin,0.9f); h.boots=Dk(h.skin,0.7f); break;      // Sapspitter
    case 11: h.hs=1.06f; h.ws=1.14f; h.pants={30,30,36,255}; h.boots={34,32,36,255}; h.armor={232,230,222,255}; break; // Dragonhead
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


// ---------------------------------------------------------------- v2 detail helpers
// faceted crystal shard (4-sided horn): Bloom growths, crowns, glass spines
static void chShard(float x,float y,float z,float s,float dx,float dz,Color c,int k=K_EMIT){ chHorn(x,y,z,s*0.32f,s,dx,dz,c,k,4); }
// a small cluster of three shards fanning out from one point
static void chCluster(float x,float y,float z,float s,float yaw,Color c=CH_CRYS,int k=K_EMIT){
  for(int i=0;i<3;i++){ float a=yaw+i*2.1f; float l=s*(1.f-0.22f*i); chShard(x+cosf(a)*s*0.12f,y,z+sinf(a)*s*0.12f,l,cosf(a)*l*0.55f,sinf(a)*l*0.55f,i==1?CH_CRYSD:c,k); } }
// closed ring (swept tube) lying in the local xz-plane
static void chRing(float R,float r,int n,Color c,int k=K_SOLID,int S=6){
  if(k!=PASS) return; n=std::max(6,std::min(n,20)); Vector3 P[21]; float rr[21];
  for(int i=0;i<=n;i++){ float a=2*PI*i/n; P[i]=cv(cosf(a)*R,0,sinf(a)*R); rr[i]=r; }
  chTube(P,rr,n+1,S,c,k); }
// glowing script glyphs spaced around a ring in the local xz-plane (emissive pass only)
static void chGlyphs(float R,int n,float rot,float sz,Color c){
  if(PASS!=K_EMIT) return;
  for(int i=0;i<n;i++){ float a=rot+2*PI*i/n; int g=(i*37+11)%5;
    Push(cosf(a)*R,0,sinf(a)*R,-(a*RAD2DEG+90));
    if(g==0) Box(0,0,0,sz*0.28f,sz*1.3f,sz*0.28f,c,K_EMIT);
    else if(g==1){ Box(-sz*0.3f,0,0,sz*0.25f,sz,sz*0.25f,c,K_EMIT); Box(sz*0.3f,sz*0.2f,0,sz*0.25f,sz*0.6f,sz*0.25f,c,K_EMIT); }
    else if(g==2){ Box(0,sz*0.35f,0,sz*0.9f,sz*0.22f,sz*0.25f,c,K_EMIT); Box(0,-sz*0.2f,0,sz*0.25f,sz*0.8f,sz*0.25f,c,K_EMIT); }
    else Box(0,0,0,sz*(0.5f+0.25f*g),sz*0.26f,sz*0.26f,c,K_EMIT);
    Pop(); } }
// leaf: flat ellipsoid tilted outward
static void chLeaf(float x,float y,float z,float s,float yaw,Color c=CH_LEAF){ Push(x,y,z,yaw); Rot(35,1,0,0); chEll(0,0,s*0.6f,s*0.35f,s*0.06f,s*0.7f,2,5,c); Pop(); }
// moss pad: lumpy flattened ellipsoids
static void chMoss(float x,float y,float z,float s,int seed){
  chEll(x,y,z,s,s*0.32f,s*0.9f,3,7,CH_MOSS);
  chEll(x+s*0.5f*((seed&1)?1:-1),y+s*0.1f,z+s*0.3f,s*0.55f,s*0.3f,s*0.5f,2,6,CH_MOSSD); }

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
  if(hp.nose>0){ Push(0,0.098f,0.075f); Rot(-18,1,0,0); chEll(0,-0.02f,0.0f,0.012f*hp.nose,0.026f*hp.nose,0.014f*hp.nose,3,6,skd); Pop(); // nose
    chEll(0,0.071f,0.084f*std::min(1.15f,hp.nose),0.017f*hp.nose,0.009f*hp.nose,0.01f,2,6,skd); }        // nostrils
  if(hp.ears) for(int s=-1;s<=1;s+=2) chEllR(s*0.081f,0.088f,-0.005f,0.011f*hp.ear,0.026f*hp.ear,0.017f*hp.ear,0,s*12,2,6,skd);
}
static void chCyLens(float x,float y,float z){ chRodZ(x,y,z-0.01f,0.024f,0.022f,0.026f,10,{64,66,76,255});
  chEll(x,y,z+0.022f,0.015f,0.015f,0.006f,3,10,{255,50,40,255},K_EMIT); }
static void chEyes(const Hum& d,bool emit,float y=0.098f,float spread=0.031f,float sz=1){
  for(int s=-1;s<=1;s+=2){
    if(s==1&&d.cyEye){ chCyLens(s*spread,y,0.066f); continue; }
    if(emit){ chEllR(s*spread,y,0.07f,0.017f*sz,0.0085f*sz,0.01f,0,-s*10,2,7,d.eye,K_EMIT); continue; }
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
// long pointed half-Elf ear, swept out and back from the side of the head
static void chElfEar(float s,Color sk,float len=0.13f){
  Push(s*0.074f,0.098f,-0.006f); Rot(-s*62,0,0,1); Rot(-8,1,0,0);
  chHorn(0,0,0,0.021f,len,0,-0.045f,sk,K_SOLID,6,0.008f);
  chHorn(0,0.006f,0.004f,0.012f,len*0.7f,0,-0.03f,Dk(sk,0.82f),K_SOLID,5,0.004f);   // inner ear shadow
  Pop(); }
// Gwantso tentacle beard: eight swaying, curling tentacles hanging from the lower face
static void chTentacles(Color c,float ph){
  const Color tip=Mx(c,CH_PINK,0.25f);
  for(int i=0;i<8;i++){ float a=-1.f+2.f*i/7.f, fa=fabsf(a);
    float x0=a*0.052f, y0=0.06f-(1-fa)*0.01f, z0=0.084f-fa*0.03f, L=0.13f+(1-fa)*0.07f;
    Vector3 P[6]; float R[6];
    for(int j=0;j<6;j++){ float u=j/5.f;
      float sw=sinf(TT*1.7f+ph+i*0.9f+u*2.4f)*0.03f*u, sz=cosf(TT*1.3f+ph+i*1.3f+u*2.f)*0.015f*u;
      P[j]=cv(x0+a*0.035f*u+sw, y0-L*u+0.05f*u*u*u, z0+0.02f*u+0.06f*u*u*u+sz);
      R[j]=0.018f*(1-u*0.72f); }
    chTube(P,R,6,6,i%2?c:Dk(c,0.9f));
    chEll(P[5].x,P[5].y,P[5].z,R[5]*1.3f,R[5]*1.3f,R[5]*1.3f,2,5,tip); }
}

static void chHead(const Hum& d,bool moving){
  const Color sk=d.skin, hr=d.hair;
  switch(d.shape){
    default: case 0: { // Spireborn: Undertier human
      HeadP hp; chSkull(sk,hp); chEyes(d,false); chBrows(Dk(hr,0.85f)); chMouth(sk); chHumanHair(d);
      } break;
    case 1: { // Gwantso: rounded squid mantle, huge ink-black eyes, tentacle beard, brass anti-magic circlet
      chEll(0,0.15f,-0.03f,0.086f,0.112f,0.1f,6,12,sk);                                                // mantle
      chEll(0,0.09f,0.018f,0.08f,0.064f,0.072f,4,12,sk);                                               // face / jowls
      for(int i=0;i<4;i++){ float a=0.6f+i*1.5f; chEll(cosf(a)*0.07f,0.19f+(i%2)*0.03f,-0.03f+sinf(a)*0.07f,0.016f,0.012f,0.016f,2,6,Dk(sk,0.74f)); } // chromatophore spots
      for(int s=-1;s<=1;s+=2){
        chEll(s*0.04f,0.112f,0.064f,0.03f,0.024f,0.02f,3,8,Dk(sk,0.86f));                               // eye socket
        if(s==1&&d.cyEye){ chCyLens(0.04f,0.112f,0.07f); continue; }
        chEll(s*0.041f,0.112f,0.072f,0.026f,0.021f,0.016f,3,8,CH_INK);                                  // ink-black eye
        chEll(s*0.034f,0.12f,0.085f,0.006f,0.005f,0.003f,2,5,CH_WHITE,K_EMIT); }                          // wet highlight
      chEll(0,0.134f,0.07f,0.07f,0.012f,0.026f,2,10,Dk(sk,0.9f));                                       // brow fold
      chTentacles(hr,(float)d.var);
      PR br[4]={{0.16f,0.096f,0.092f,-0.03f,0},{0.165f,0.102f,0.098f,-0.03f,0},{0.18f,0.1f,0.096f,-0.03f,0},{0.185f,0.094f,0.09f,-0.03f,0}};
      chLathe(0,0,0,br,4,12,d.armor);                                                                  // brass circlet
      chRodZ(0,0.172f,0.058f,0.02f,0.022f,0.02f,8,Dk(d.armor,0.7f));                                    // ward-lens housing
      chEll(0,0.172f,0.082f,0.016f,0.016f,0.005f,3,8,{110,190,255,255},K_EMIT);
      } break;
    case 2: { // Paleborn: long snout, round ears, beady eyes, whiskers, crystal Bloom growths
      Push(0,0,0,0,0.9f,0.9f,0.9f);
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
      chCluster(-0.03f,0.19f,-0.03f,0.06f,0.4f);                                                        // Bloom crystals on the crown
      chShard(0.05f,0.17f,-0.06f,0.035f,0.03f,-0.02f,CH_CRYSD);
      Pop(); } break;
    case 3: { // Akma: fine features, long pointed ears, luminous eyes, gold circlet with a jade stone
      const bool blade= d.var<0;
      HeadP hp; hp.jaw=0.86f; hp.nose=0.85f; hp.brow=0.78f; hp.chin=0.006f; hp.ears=false; chSkull(sk,hp);
      chEyes(d,true); chBrows(Dk(hr,0.8f),0.123f,18,0.02f,0.004f); chMouth(sk,0.017f);
      chHairCap(hr,100,30);
      if(blade){ // warrior's high tail
        chEll(0,0.2f,-0.07f,0.03f,0.03f,0.03f,3,8,hr);
        Vector3 tl[5]={cv(0,0.2f,-0.08f),cv(0,0.22f,-0.14f),cv(sinf(TT*1.4f)*0.02f,0.16f,-0.2f),cv(sinf(TT*1.4f+0.6f)*0.035f,0.04f,-0.21f),cv(sinf(TT*1.4f+1.2f)*0.05f,-0.1f,-0.19f)};
        float tr[5]={0.026f,0.03f,0.026f,0.018f,0.006f}; chTube(tl,tr,5,7,hr);
      } else {
        PR lh[7]={{0.16f,0.05f,0.04f,-0.08f,0},{0.1f,0.088f,0.05f,-0.08f,0},{0.0f,0.096f,0.05f,-0.095f,0},{-0.15f,0.1f,0.044f,-0.11f,0},{-0.3f,0.088f,0.036f,-0.11f,0},{-0.39f,0.06f,0.024f,-0.1f,0},{-0.42f,0,0,-0.095f,0}};
        chLathe(0,0,0,lh,7,10,hr); }                                                                     // long hair down the back
      for(int s=-1;s<=1;s+=2){
        Vector3 lk[4]={cv(s*0.07f,0.13f,0.035f),cv(s*0.08f,0.06f,0.035f),cv(s*0.09f,-0.02f,0.02f),cv(s*0.1f,-0.08f,0.0f)}; float lr[4]={0.012f,0.011f,0.008f,0.004f};
        if(!blade) chTube(lk,lr,4,6,hr);                                                                // side locks
        chElfEar((float)s,sk);
        chEllR(s*0.056f,0.074f,0.072f,0.0035f,0.02f,0.004f,0,s*10,2,6,d.glow,K_EMIT); }                  // cheek marks
      PR ci[3]={{0.138f,0.096f,0.1f,-0.012f,0},{0.143f,0.099f,0.103f,-0.012f,0},{0.148f,0.096f,0.1f,-0.012f,0}};
      chLathe(0,0,0,ci,3,14,CH_GOLD);                            // circlet
      Push(0,0.143f,0.093f); Rot(45,0,0,1); chEll(0,0,0,0.013f,0.013f,0.006f,2,4,d.glow,K_EMIT); Pop();  // jade stone
      } break;
    case 4: { // Castrani: sealed Imperial face-helm, eye slits, cheek guards, overgrown with moss and vines
      Color dk=Dk(sk,0.62f), br={168,128,70,255}; Color vis= chBright(d.eye)? d.eye : chBright(d.glow)? d.glow : Color{255,190,90,255};
      PR hd[8]={{0.0f,0,0,0.01f,0},{0.004f,0.05f,0.05f,0.012f,0},{0.03f,0.07f,0.068f,0.01f,0},{0.08f,0.084f,0.082f,0.004f,0},{0.15f,0.088f,0.086f,0,0},{0.195f,0.074f,0.072f,0,0},{0.222f,0.042f,0.042f,0,0},{0.228f,0,0,0,0}};
      chLathe(0,0,0,hd,8,12,sk);
      chEll(0,0.095f,0.052f,0.068f,0.082f,0.046f,4,12,Dk(sk,1.08f));                                    // face mask
      chEll(0,0.1f,0.096f,0.008f,0.034f,0.01f,2,6,Dk(sk,0.95f));                                        // nose ridge
      for(int s=-1;s<=1;s+=2){
        chEllR(s*0.03f,0.118f,0.091f,0.022f,0.0055f,0.006f,0,-s*8,2,6,{30,26,24,255});
        chEllR(s*0.03f,0.118f,0.094f,0.017f,0.0035f,0.004f,0,-s*8,2,6,vis,K_EMIT);                        // eye slits
        chEllR(s*0.072f,0.07f,0.03f,0.018f,0.052f,0.045f,-8,s*10,3,8,Dk(sk,0.9f));                         // cheek guards
        chEll(s*0.084f,0.08f,0.04f,0.006f,0.006f,0.006f,2,4,br); }
      if(d.cyEye) chEll(0.03f,0.118f,0.097f,0.008f,0.008f,0.003f,2,6,{255,50,40,255},K_EMIT);
      Box(0,0.05f,0.094f,0.03f,0.005f,0.008f,dk);                                                        // mouth grille
      PR bb[3]={{0.135f,0.088f,0.086f,0.004f,0},{0.143f,0.093f,0.091f,0.004f,0},{0.151f,0.088f,0.086f,0.004f,0}}; chLathe(0,0,0,bb,3,12,br); // brow band
      chEll(0,0.2f,-0.01f,0.012f,0.04f,0.1f,3,8,br);                                                     // low crest ridge
      chMoss(0.02f,0.21f,-0.02f,0.075f,1); chMoss(-0.065f,0.16f,-0.05f,0.055f,2); chMoss(0.07f,0.15f,-0.04f,0.04f,3);                          // moss
      Vector3 vn[6]={cv(-0.085f,0.04f,0.0f),cv(-0.09f,0.11f,-0.02f),cv(-0.07f,0.18f,-0.01f),cv(-0.02f,0.225f,0.02f),cv(0.04f,0.2f,0.06f),cv(0.07f,0.16f,0.065f)};
      float vr[6]={0.011f,0.011f,0.01f,0.009f,0.008f,0.005f}; chTube(vn,vr,6,5,CH_MOSSD);              // creeping vine
      chLeaf(-0.088f,0.1f,0.0f,0.026f,-100); chLeaf(-0.05f,0.21f,0.0f,0.024f,-30); chLeaf(0.05f,0.19f,0.07f,0.022f,40);
      chEll(0.072f,0.162f,0.07f,0.008f,0.008f,0.008f,2,5,CH_BUD,K_EMIT);                                // glowing Overgrowth bud
      } break;
    case 5: { // Legionary: weathered human face under a crested galea with cheek guards
      HeadP hp; hp.jaw=1.12f; hp.brow=1.12f; hp.nose=1.18f; hp.chin=0.01f; hp.ears=false; chSkull(sk,hp);
      chEyes(d,false,0.099f,0.032f,0.85f); chBrows(Dk(hr,0.8f),0.121f,6,0.024f,0.007f); chMouth(sk,0.026f,0.048f);
      chEll(0,0.03f,0.07f,0.04f,0.02f,0.025f,2,8,Dk(hr,1.0f));                                          // stubble chin
      const Color st=d.armor, std2=Dk(d.armor,0.82f);
      PR dm[6]={{0.118f,0.1f,0.098f,-0.006f,0},{0.16f,0.1f,0.098f,-0.006f,0},{0.2f,0.084f,0.083f,-0.006f,0},{0.226f,0.056f,0.056f,-0.006f,0},{0.238f,0.022f,0.022f,-0.006f,0},{0.24f,0,0,-0.006f,0}};
      chLathe(0,0,0,dm,6,12,st);                                                                        // dome
      PR bb[4]={{0.112f,0.098f,0.096f,-0.004f,0},{0.116f,0.106f,0.104f,-0.004f,0},{0.13f,0.106f,0.104f,-0.004f,0},{0.134f,0.1f,0.098f,-0.004f,0}};
      chLathe(0,0,0,bb,4,12,CH_BUCKLE);                                                                  // brow band
      chEllR(0,0.118f,0.088f,0.07f,0.007f,0.03f,10,0,2,8,std2);                                          // brow peak
      chEllR(0,0.115f,-0.096f,0.094f,0.012f,0.06f,-24,0,3,10,std2);                                      // neck guard
      for(int s=-1;s<=1;s+=2){ Push(s*0.088f,0.11f,0.026f); Rot(s*-6,0,0,1);
        chEll(0,-0.04f,0,0.012f,0.05f,0.042f,3,8,st); chEll(s*0.008f,-0.04f,0.012f,0.007f,0.007f,0.007f,2,4,CH_BUCKLE); Pop(); } // cheek guards
      Box(0,0.245f,-0.006f,0.016f,0.02f,0.05f,CH_BUCKLE);                                                // crest holder
      for(int i=0;i<8;i++){ float th=(56-i*18.f)*DEG2RAD; float R=0.165f;
        chEllR(0,0.115f+R*cosf(th),-0.006f+R*sinf(th),0.013f,0.05f,0.032f,th*RAD2DEG,0,3,8,i%2?CH_RED:Dk(CH_RED,0.84f)); } // red crest
      } break;
    case 6: { // Triad: street hair, black cloth mask with a red neon line, eyes framed by tattoo ink
      HeadP hp; hp.crown=0.96f; chSkull(sk,hp); chEyes(d,false); chBrows(Dk(hr,0.9f),0.124f,14);
      const int v=d.var; const Color neon= chBright(d.glow)? d.glow : Color{255,50,70,255}, blk={30,28,32,255};
      if(v==LK_PYRO){ // burner: hood, goggles and a filter mask that smells of lantern oil
        chHairCap({70,40,34,255},118,20,1.12f);
        PR ms[5]={{0.0f,0.03f,0.03f,0.045f,0},{0.015f,0.06f,0.058f,0.03f,0},{0.05f,0.077f,0.075f,0.02f,0},{0.085f,0.082f,0.08f,0.012f,0},{0.092f,0.078f,0.076f,0.012f,0}};
        chLathe(0,0,0,ms,5,12,blk);
        chRodZ(0,0.035f,0.078f,0.024f,0.022f,0.026f,8,{120,80,40,255}); chEll(0,0.035f,0.106f,0.016f,0.016f,0.005f,2,8,neon,K_EMIT);
        for(int s=-1;s<=1;s+=2){ chRodZ(s*0.032f,0.1f,0.07f,0.022f,0.02f,0.016f,10,{50,48,52,255}); chEll(s*0.032f,0.1f,0.09f,0.016f,0.014f,0.005f,2,10,neon,K_EMIT); }
        break; }
      PR ms[4]={{0.0f,0.034f,0.03f,0.042f,0},{0.02f,0.066f,0.062f,0.028f,0},{0.055f,0.079f,0.077f,0.019f,0},{0.075f,0.08f,0.078f,0.016f,0}};
      chLathe(0,0,0,ms,4,12,blk);                                                                       // cloth face mask
      Box(0,0.05f,0.1f,0.07f,0.005f,0.006f,neon,K_EMIT);                                                // neon stripe
      for(int s=-1;s<=1;s+=2) chEllR(s*0.05f,0.098f,0.068f,0.012f,0.003f,0.004f,0,s*20,2,5,Dk(neon,0.7f)); // eye ink
      if(v==LK_SCATTER){ // wide rain hat with a glowing rim
        PR ht[5]={{0.16f,0.2f,0.2f,0,0},{0.17f,0.19f,0.19f,0,0},{0.21f,0.1f,0.1f,0,0},{0.25f,0.03f,0.03f,0,0},{0.255f,0,0,0,0}}; chLathe(0,0,0,ht,5,14,{56,40,34,255});
        PR hb[3]={{0.155f,0.2f,0.2f,0,0},{0.158f,0.205f,0.205f,0,0},{0.162f,0.2f,0.2f,0,0}}; chLathe(0,0,0,hb,3,14,neon,K_EMIT);
      } else if(v==LK_GUNNER){ // slick undercut and a visor strip
        chHairCap(hr,80,40); chEll(0,0.2f,-0.02f,0.06f,0.026f,0.08f,3,10,hr); chHorn(0,0.21f,0.04f,0.03f,0.02f,0,-0.12f,hr);
        chEll(0,0.1f,0.072f,0.076f,0.012f,0.03f,2,12,{20,20,24,255}); chEll(0,0.1f,0.09f,0.06f,0.006f,0.012f,2,10,neon,K_EMIT);
      } else { // enforcer: shaved sides, top-knot
        chHairCap(hr,62,30); chEll(0,0.225f,-0.03f,0.03f,0.028f,0.03f,3,8,hr); Box(0,0.205f,-0.03f,0.04f,0.01f,0.04f,neon);
        chHorn(0,0.23f,-0.04f,0.018f,-0.09f,0,-0.06f,hr); }
      } break;
    case 7: { // Bloomed: slack open jaw, one crystallised eye, Bloom crystals bursting out of the skull
      HeadP hp; hp.crown=0.98f; hp.jawOpen=22+sinf(TT*5)*5; hp.nose=0.8f; chSkull(sk,hp);
      chEll(-0.032f,0.1f,0.07f,0.016f,0.011f,0.01f,2,7,d.eye,K_EMIT);
      chShard(0.03f,0.1f,0.07f,0.03f,0.02f,0.02f,CH_CRYS);
      chEll(0,0.062f,0.03f,0.05f,0.025f,0.05f,3,10,CH_MOUTH);                                            // throat
      for(int i=-1;i<=1;i+=2) chHorn(i*0.022f,0.064f,0.075f,0.006f,-0.018f,0,0,CH_IVORY,K_SOLID,5);
      chEll(-0.03f,0.17f,-0.035f,0.06f,0.05f,0.06f,4,10,hr);                                            // patchy hair
      chCluster(0.05f,0.17f,0.0f,0.09f,0.3f); chCluster(-0.02f,0.2f,-0.06f,0.07f,2.f); chShard(-0.07f,0.12f,0.02f,0.05f,-0.05f,0.01f,CH_CRYSD);
      } break;
    case 9: { // Unmade Adept: gaunt, glowing eyes, a crown of Bloom crystal grown through the skull
      HeadP hp; hp.jaw=0.84f; hp.nose=0.9f; hp.crown=1.02f; hp.ears=true; hp.ear=0.9f; chSkull(sk,hp);
      chEyes(d,true,0.1f,0.031f,1.05f); chMouth(sk,0.02f,0.044f);
      for(int s=-1;s<=1;s+=2) chEllR(s*0.05f,0.07f,0.06f,0.012f,0.03f,0.012f,0,s*8,2,6,Dk(sk,0.78f));    // hollow cheeks
      chHairCap(Dk(d.cloth,0.8f),118,22,1.14f);                                                          // hood
      PR cr[3]={{0.165f,0.092f,0.092f,-0.01f,0},{0.172f,0.096f,0.096f,-0.01f,0},{0.18f,0.092f,0.092f,-0.01f,0}}; chLathe(0,0,0,cr,3,12,CH_GOLD);
      for(int i=0;i<7;i++){ float a=(i/7.f)*2*PI+PI*0.5f; float l= i==0?0.12f:0.06f+0.03f*((i*5)%3);
        chShard(cosf(a)*0.085f,0.175f,-0.01f+sinf(a)*0.085f,l,cosf(a)*l*0.35f,sinf(a)*l*0.35f,i%2?CH_CRYS:d.glow); }
      chShard(-0.06f,0.06f,0.06f,0.03f,-0.02f,0.02f,CH_CRYSD);
      } break;
    case 10: { // Sapspitter: bark-faced head, amber eyes, sap drooling from the maw, twig crown
      HeadP hp; hp.jaw=1.05f; hp.nose=0.55f; hp.brow=1.25f; hp.jawOpen=18+sinf(TT*3.f)*4; chSkull(sk,hp);
      for(int i=0;i<5;i++){ float a=-1.2f+i*0.6f; chEll(sinf(a)*0.07f,0.14f,cosf(a)*0.07f-0.01f,0.008f,0.06f,0.01f,2,5,Dk(sk,0.72f)); } // bark ridges
      for(int s=-1;s<=1;s+=2){ chEll(s*0.032f,0.1f,0.074f,0.014f,0.012f,0.008f,2,7,d.eye,K_EMIT); }
      chEll(0,0.06f,0.04f,0.044f,0.022f,0.046f,3,8,{60,30,14,255});                                      // maw
      float dr=0.03f+0.02f*(0.5f+0.5f*sinf(TT*2.3f));
      chEll(0.01f,0.03f-dr*0.5f,0.08f,0.009f,dr,0.009f,2,6,CH_SAP,K_EMIT);                               // sap drip
      for(int s=-1;s<=1;s+=2){ float p=1+0.12f*sinf(TT*3+s); chEll(s*0.07f,0.05f,0.02f,0.022f*p,0.026f*p,0.022f*p,3,8,Mx(CH_SAP,{120,60,10,255},0.3f),K_EMIT); } // cheek sap sacs
      chHorn(0.03f,0.19f,-0.02f,0.012f,0.11f,0.05f,-0.04f,Dk(sk,0.9f)); chHorn(-0.04f,0.18f,0.0f,0.011f,0.09f,-0.06f,0.01f,Dk(sk,0.9f));
      chHorn(0.0f,0.2f,-0.06f,0.01f,0.08f,0.0f,-0.07f,Dk(sk,0.9f));
      chLeaf(0.075f,0.29f,-0.06f,0.03f,60,CH_MOSS); chLeaf(-0.095f,0.26f,0.01f,0.028f,-80,CH_MOSS);
      chMoss(0.0f,0.205f,-0.02f,0.045f,3);
      } break;
    case 11: { // Triad Dragonhead: hard face, slick queue, stolen Akma war-crown
      HeadP hp; hp.jaw=1.06f; hp.brow=1.08f; chSkull(sk,hp); chEyes(d,false,0.098f,0.031f,0.9f); chBrows(Dk(hr,0.8f),0.122f,16,0.024f,0.007f); chMouth(sk,0.024f);
      chEllR(0.045f,0.09f,0.073f,0.003f,0.03f,0.004f,0,-15,2,4,Dk(sk,0.7f));                              // scar
      chHairCap(hr,96,32); Vector3 q[4]={cv(0,0.14f,-0.1f),cv(0,0.06f,-0.13f),cv(sinf(TT)*0.02f,-0.06f,-0.13f),cv(sinf(TT+0.5f)*0.03f,-0.16f,-0.11f)}; float qr[4]={0.022f,0.018f,0.014f,0.006f}; chTube(q,qr,4,6,hr);
      PR ci[4]={{0.14f,0.096f,0.096f,0,0},{0.146f,0.102f,0.102f,0,0},{0.165f,0.1f,0.1f,0,0},{0.17f,0.095f,0.095f,0,0}};
      Push(0,0,-0.012f); Rot(-12,1,0,0); chLathe(0,0,0,ci,4,14,CH_GOLD); Pop();
      for(int s=-1;s<=1;s+=2){ Push(s*0.09f,0.15f,-0.03f); Rot(-s*78,0,0,1); Rot(-20,1,0,0); chHorn(0,0,0,0.03f,0.1f,0,-0.09f,CH_AKW,K_SOLID,5,0.006f); chHorn(0,0.004f,0.004f,0.016f,0.08f,0,-0.08f,CH_GOLD,K_SOLID,4,0.004f); Pop(); } // swept wing-fins
      Push(0,0.17f,0.092f); Rot(45,0,0,1); chEll(0,0,0,0.016f,0.016f,0.007f,2,4,CH_JGLOW,K_EMIT); Pop();
      } break;
  }
}

// ---------------------------------------------------------------- humanoid
static PR chTP[9]; static const int chTPn=9;   // current torso profile (upper-body frame) for conforming straps
static PR chTorsoAt(float y){ if(y<=chTP[0].y) return chTP[0];
  for(int i=0;i<chTPn-1;i++) if(y<=chTP[i+1].y){ float t=(y-chTP[i].y)/std::max(1e-5f,chTP[i+1].y-chTP[i].y);
    return {y,chTP[i].rx+(chTP[i+1].rx-chTP[i].rx)*t,chTP[i].rz+(chTP[i+1].rz-chTP[i].rz)*t,chTP[i].dz+(chTP[i+1].dz-chTP[i].dz)*t,0}; }
  return chTP[chTPn-1]; }
// diagonal strap hugging the torso: plane through (0,y0) tilted by 'tilt' degrees (rises toward +x)
static void chSash(float y0,float tilt,float th,Color c,float puff=1.05f){
  if(PASS!=K_SOLID) return; const int N=14; Vector3 P[N+1]; float R[N+1]; float tn=tanf(tilt*DEG2RAD);
  for(int i=0;i<=N;i++){ float a=2*PI*i/N, ca=cosf(a), sa=sinf(a), y=y0, x=0, z=0;
    for(int it=0;it<3;it++){ PR q=chTorsoAt(y); x=q.rx*ca*puff+ca*th; z=q.dz+q.rz*sa*puff+sa*th; y=y0+x*tn; }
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
// thin band hugging the torso at height y (trim lines, lorica plates)
static void chBand(float y,float sc,float h,Color c,int k=K_SOLID){
  PR q=chTorsoAt(y); PR p[3]={{y-h,q.rx*sc*0.985f,q.rz*sc*0.985f,q.dz,0},{y,q.rx*sc,q.rz*sc,q.dz,0},{y+h,q.rx*sc*0.985f,q.rz*sc*0.985f,q.dz,0}};
  chLathe(0,0,0,p,3,14,c,k); }
// cape hanging from the shoulders down the back; sways with time and streams back when walking
static void chCape(float top,float bottom,float w,Color c,bool moving,float ph){
  PR p[7]; const int m=7; float st= moving? 0.05f:0.f;
  for(int i=0;i<m;i++){ float u=i/(m-1.f); float y=top+(bottom-top)*u;
    float sw=sinf(TT*1.3f+ph+u*2.f)*0.012f*u;
    p[i]={y, (i==0?0.6f:1.f)*w*(0.82f+0.3f*u), (i==0?0.014f:0.018f), -0.1f-0.05f*u-st*u*u+sw, sinf(TT*0.9f+ph+u)*0.01f*u}; }
  p[m-1].rx*=0.98f;
  { PR q[m+2]; for(int i=0;i<m;i++) q[i+1]=p[m-1-i]; q[0]={bottom-0.004f,0,0,p[m-1].dz,p[m-1].dx}; q[m+1]={top+0.006f,0,0,p[0].dz,p[0].dx}; chLathe(0,0,0,q,m+2,10,c); } }
static void chHand(float s,float ws,Color hc,bool fist,bool cy){
  chEll(0,-0.035f,0.004f,0.03f*ws,0.036f,0.016f,3,6,hc);                                     // palm
  Push(0,-0.064f,0.006f); Rot(fist?-60.f:-18.f,1,0,0);
  chEll(0,-0.018f,0.006f,0.029f*ws,0.026f,0.015f,2,6,cy?Dk(hc,1.2f):Dk(hc,0.95f)); Pop();      // fingers
  chEllR(-s*0.026f*ws,-0.03f,0.016f,0.01f,0.024f,0.011f,-20,s*25,2,5,hc);                      // thumb
}
static void chHound(const Hum& d,float walk,float breathe);
static void DrawHum(const Hum& din,float walk,float breathe,bool aim){
  Hum d=din;
  if(d.blades){ // Akma Blade: half-Elf duelist (the renderer hands it in with blades=true)
    d.shape=3; d.var=-1; d.skin={232,226,226,255}; d.hair={236,238,246,255}; d.cloth={30,58,54,255}; d.pants={26,30,36,255}; d.boots={30,32,38,255};
    d.armor={34,40,44,255}; d.glow=CH_JGLOW; d.eye=CH_JGLOW; d.hs=1.12f; d.ws=0.86f; }
  d.skin=chLift(d.skin); d.hair=chLift(d.hair); d.cloth=chLift(d.cloth); d.pants=chLift(d.pants); d.boots=chLift(d.boots,58); d.armor=chLift(d.armor);
  const int sh=d.shape; const float hs=d.hs, ws=d.ws;
  if(sh==7||sh==9||sh==10){ d.gun=false; aim=false; }   // Bloom creatures and the Adept fight bare-handed
  if(sh==8){ chHound(d,walk,breathe); return; }
  const bool blade= sh==3&&d.var<0;
  const bool armoured= sh==1||sh==4||sh==5||sh==11||blade;
  const bool robot= sh==4;
  const bool robe= sh==9;
  const bool moving= fabsf(walk)>0.001f;
  const float sw= moving? sinf(walk):0, cw= moving? cosf(walk):0;
  const float bob= moving? fabsf(cw)*0.018f*hs : 0;
  const float by= breathe*0.008f*hs;
  const float hunch= d.hunch? (sh==10?18.f:26.f) : 0.f;
  const Color trim= Dk(d.cloth,0.72f);
  const Color joint= robot? Color{70,74,84,255} : Dk(d.pants,0.8f);
  const Color neon= chBright(d.glow)? d.glow : Color{255,70,170,255};
  const Color akBody= blade? d.cloth : CH_AKW, akPanel= blade? Color{210,212,206,255} : d.cloth;

  // ---- floating motes (Unmade Adept)
  if(robe) for(int i=0;i<6;i++){ float a=TT*(0.8f+0.1f*i)+i*1.05f, r=0.26f+0.05f*sinf(TT*1.3f+i);
    float y=(0.45f+0.35f*fmodf(i*0.37f,1.f))*hs+0.05f*sinf(TT*2.1f+i*2);
    chEll(cosf(a)*r,y,sinf(a)*r,0.016f,0.016f,0.016f,2,5,i%3==0?CH_CRYS:d.glow,K_EMIT); }

  // ---- legs
  const float hipY=0.47f*hs+bob, thL=0.22f*hs, shL=0.2f*hs, ank=hipY-thL-shL;
  if(!robe) for(int s=-1;s<=1;s+=2){
    float th= -sw*s*28.f - (d.hunch?12.f:0.f);
    float kn= 6.f + 42.f*std::max(0.f,s*cw) + (d.hunch?18.f:0.f);
    rlPushMatrix(); rlTranslatef(s*0.075f*ws,hipY,0); Rot(th,1,0,0);
    if(robot){ chEll(0,0,0,0.05f,0.05f,0.05f,3,8,joint); chLimbS(thL,0.056f*ws,0.046f*ws,8,d.pants,0.05f,0.004f); }
    else chLimbS(thL,0.066f*ws,0.047f*ws,8,d.pants,0.1f,0.008f);
    if(sh==1||sh==6) Box(s*0.06f*ws,-thL*0.5f,0.012f,0.024f,0.06f,0.05f,CH_LEATHER);           // thigh pouch
    if(robot&&s==-1){ Vector3 P[6]; float R[6]; for(int i=0;i<6;i++){ float u=i/5.f, a=i*1.5f; P[i]=cv(cosf(a)*0.058f*ws,-thL*u,sinf(a)*0.056f); R[i]=0.007f; } chTube(P,R,6,5,CH_MOSSD); chLeaf(P[3].x,P[3].y,P[3].z,0.022f,60); }
    rlTranslatef(0,-thL,0);
    if(robot){ Push(0,0,0); Rot(90,0,0,1); Cyl(0,-0.05f*ws,0,0.03f,0.03f,0.1f*ws,6,joint); Pop(); }
    if(!robot) chEll(0,0,0,0.051f*ws,0.05f,0.05f,3,7,d.pants);                                      // knee
    chEll(0,-0.004f,0.034f, 0.036f*ws,0.042f,0.024f, 3,8, armoured? d.armor : Dk(d.pants,0.85f));   // kneecap / pad
    if(robot&&s==1) chMoss(0,0.02f,0.04f,0.03f,s+2);
    Rot(kn,1,0,0);
    if(d.cyLeg){ chLimbS(shL*0.5f,0.048f*ws,0.042f*ws,8,CH_CYB,0.02f); rlPushMatrix(); rlTranslatef(0,-shL*0.5f,0);
      Cyl(0,-0.012f,0,0.038f*ws,0.038f*ws,0.016f,6,CH_CYBD); chLimbS(shL*0.5f,0.043f*ws,0.036f*ws,8,CH_CYB,0.02f); rlPopMatrix();
      chEll(0,-0.03f,0.045f,0.014f,0.022f,0.008f,2,6,CH_CYGLOW,K_EMIT); }
    else chLimbS(shL,0.05f*ws,0.035f*ws,7,(sh==5)?d.skin:d.pants,0.14f,-0.012f);
    if(sh==5){ PR g[4]={{-shL*0.92f,0.044f*ws,0.046f,0.006f,0},{-shL*0.85f,0.05f*ws,0.052f,0.008f,0},{-shL*0.2f,0.056f*ws,0.058f,0.008f,0},{-shL*0.12f,0.048f*ws,0.05f,0.006f,0}};
      chLathe(0,0,0,g,4,8,d.armor); }                                                                   // greaves
    rlTranslatef(0,-shL,0); Rot(-(th+kn),1,0,0);   // foot stays level with the floor
    { const float bt=ank+0.03f*hs; // boot shaft from the floor up to the cuff
      PR p[5]={{-ank+0.02f,0.05f*ws,0.056f,0.004f,0},{-ank+bt*0.5f,0.046f*ws,0.05f,0,0},{-ank+bt,0.053f*ws,0.056f,0,0},{-ank+bt+0.008f,0.05f*ws,0.052f,0,0},{-ank+bt+0.01f,0,0,0,0}};
      if(sh!=5) chLathe(0,0,0,p,5,8,d.boots); }
    chEll(0,-ank+0.034f,0.05f,0.047f*ws,0.034f,0.075f,4,10,Dk(d.boots,1.08f));                    // toe cap
    { PR so[4]={{-ank,0,0,0.03f,0},{-ank+0.001f,0.05f*ws,0.1f,0.03f,0},{-ank+0.016f,0.054f*ws,0.104f,0.03f,0},{-ank+0.02f,0,0,0.03f,0}};
      chLathe(0,0,0,so,4,8,Dk(d.boots,0.62f)); }                                                   // sole
    if(sh==3){ chEll(0,-ank+0.05f,0.075f,0.03f,0.01f,0.03f,2,6,CH_GOLD); }                        // gilded toe
    rlPopMatrix();
  }

  // ---- hips
  rlPushMatrix(); rlTranslatef(0,hipY,0);
  if(robe){ // floor-length alchemist's robe with a gilded hem and Bloom crystals pushing through
    float swy=sinf(TT*1.2f)*0.01f+(moving?sw*0.02f:0);
    PR r[7]={{-hipY,0.2f*ws,0.17f,0.01f,swy},{-hipY+0.03f,0.196f*ws,0.166f,0.008f,swy},{-hipY*0.7f,0.17f*ws,0.14f,0.004f,swy*0.7f},{-hipY*0.4f,0.145f*ws,0.115f,0,swy*0.3f},{-0.06f*hs,0.125f*ws,0.09f,0,0},{0.03f*hs,0.118f*ws,0.082f,0,0},{0.05f*hs,0.1f*ws,0.07f,0,0}};
    chLathe(0,0,0,r,7,14,d.cloth);
    PR hm[3]={{-hipY+0.002f,0.203f*ws,0.173f,0.01f,swy},{-hipY+0.02f,0.202f*ws,0.172f,0.01f,swy},{-hipY+0.038f,0.199f*ws,0.169f,0.009f,swy}}; chLathe(0,0,0,hm,3,14,Dk(CH_GOLD,0.8f));
    Box(0,-hipY*0.5f,0.13f,0.05f,hipY*0.9f,0.012f,Dk(d.cloth,0.7f));                                // front panel
    chCluster(0.12f*ws,-hipY+0.06f,0.06f,0.08f,0.5f); chCluster(-0.1f*ws,-hipY+0.05f,-0.1f,0.07f,2.5f);
  } else { Color pc= robot? joint : d.pants;
    PR p[6]={{-0.095f*hs,0,0,0,0},{-0.085f*hs,0.06f*ws,0.05f,0,0},{-0.06f*hs,0.112f*ws,0.074f,0,0},{-0.02f*hs,0.12f*ws,0.08f,0,0},{0.03f*hs,0.112f*ws,0.077f,0,0},{0.05f*hs,0.1f*ws,0.07f,0,0}};
    chLathe(0,0,0,p,6,12,pc); }
  { PR b[4]={{0.016f*hs,0.118f*ws,0.08f,0,0},{0.02f*hs,0.124f*ws,0.086f,0,0},{0.05f*hs,0.124f*ws,0.086f,0,0},{0.054f*hs,0.118f*ws,0.08f,0,0}};
    chLathe(0,0,0,b,4,12,robot? Dk(d.skin,0.7f) : sh==3? CH_GOLD : sh==6? Color{40,38,42,255} : CH_LEATHER); }   // belt
  if(!robot) Box(0,0.035f*hs,0.086f,0.044f,0.032f*hs,0.012f,sh==6?neon:CH_BUCKLE,sh==6?K_EMIT:K_SOLID);
  if(sh==1) for(int s=-1;s<=1;s+=2) Box(s*0.1f*ws,0.02f*hs,0.045f,0.04f,0.05f*hs,0.04f,CH_LEATHER); // pouches
  if(sh==0||sh==2) Box(0.1f*ws,0.015f*hs,-0.04f,0.036f,0.05f*hs,0.05f,CH_LEATHER);                       // hip bag
  if(robe){ static const Color VC[5]={{255,90,50,255},{80,160,255,255},{200,204,214,255},{110,220,90,255},{190,140,80,255}};  // five-element vials
    for(int i=0;i<5;i++){ float a=(-60+i*30)*DEG2RAD; chEll(sinf(a)*0.13f*ws,0.0f,cosf(a)*0.092f,0.011f,0.022f,0.011f,2,6,VC[i],K_EMIT); } }
  if(sh==0||sh==6){ // Undertier street jacket: short skirt with a neon hem
    PR j[4]={{-0.15f*hs,0.138f*ws,0.1f,-0.004f,0},{-0.08f*hs,0.13f*ws,0.093f,0,0},{0.0f,0.124f*ws,0.087f,0,0},{0.03f*hs,0.112f*ws,0.077f,0,0}};
    chLathe(0,0,0,j,4,12,sh==6? Color{40,36,40,255} : d.cloth);
    PR n[3]={{-0.152f*hs,0.139f*ws,0.101f,-0.004f,0},{-0.146f*hs,0.14f*ws,0.102f,-0.004f,0},{-0.14f*hs,0.138f*ws,0.1f,-0.004f,0}}; chLathe(0,0,0,n,3,12,neon,K_EMIT); }
  if(sh==5||sh==11){ // tunic skirt + leather / plate strips
    PR j[4]={{-0.17f*hs,0.145f*ws,0.106f,0,0},{-0.09f*hs,0.134f*ws,0.096f,0,0},{0.0f,0.124f*ws,0.087f,0,0},{0.03f*hs,0.112f*ws,0.077f,0,0}};
    chLathe(0,0,0,j,4,12,sh==5? d.cloth : CH_RED);
    for(int i=0;i<9;i++){ float a=(-120+i*30)*DEG2RAD; Push(sinf(a)*0.142f*ws,-0.1f*hs,cosf(a)*0.103f,a*RAD2DEG); Rot(-6,1,0,0);
      Box(0,0,0,0.034f,0.1f*hs,0.01f,sh==5? CH_LEATHER : d.armor); Box(0,-0.05f*hs,0.003f,0.034f,0.012f,0.012f,CH_GOLD); Pop(); } }
  if(sh==3){ // long robe tails, white with gold hem, front panel in the wearer's colour
    PR r[5]={{-0.33f*hs,0.16f*ws,0.12f,-0.01f,0},{-0.2f*hs,0.145f*ws,0.105f,-0.006f,0},{-0.06f*hs,0.13f*ws,0.09f,0,0},{0.02f*hs,0.125f*ws,0.086f,0,0},{0.03f*hs,0.1f*ws,0.07f,0,0}};
    chLathe(0,0,0,r,5,12,akBody);
    PR hm[3]={{-0.33f*hs,0.162f*ws,0.122f,-0.01f,0},{-0.31f*hs,0.162f*ws,0.122f,-0.009f,0},{-0.29f*hs,0.157f*ws,0.117f,-0.009f,0}}; chLathe(0,0,0,hm,3,12,CH_GOLD);
    Push(0,-0.16f*hs,0.118f); Rot(-6,1,0,0); Box(0,0,0,0.07f,0.3f*hs,0.01f,akPanel); Box(0,-0.15f*hs,0.003f,0.072f,0.014f,0.012f,CH_GOLD); Pop(); }
  if(sh==2){ // segmented swaying tail
    Vector3 P[8]; float R[8]; float r=0.026f; Vector3 q=cv(0,-0.03f*hs,-0.07f*ws); float pitch=62*DEG2RAD, yaw=0;
    for(int i=0;i<8;i++){ P[i]=q; R[i]=r; float swy=(sinf(TT*2.2f-i*0.6f)*(6+i*2)+(moving? sinf(walk*2-i*0.5f)*10:0))*DEG2RAD;
      yaw+=swy*0.6f; pitch-=10*DEG2RAD; float L=0.06f;
      q=cAdd(q,cv(sinf(yaw)*cosf(pitch)*L,-sinf(pitch)*L*0.6f-0.004f,-cosf(yaw)*cosf(pitch)*L)); r*=0.86f; }
    chTube(P,R,8,6,CH_PINK);
    for(int i=1;i<7;i+=2) chEll(P[i].x,P[i].y,P[i].z,R[i]*1.12f,R[i]*1.12f,R[i]*1.12f,3,6,Dk(CH_PINK,0.85f)); }
  if(sh==6&&d.var==LK_PYRO){ // paper lantern swinging at the hip
    float sa=sinf(TT*2.4f)*12+(moving?sw*20:0);
    Push(-0.15f*ws,0.0f,0.02f); Rot(sa,1,0,0); Cyl(0,-0.06f,0,0.004f,0.004f,0.06f,4,{40,36,32,255});
    PR lp[6]={{-0.16f,0,0,0,0},{-0.155f,0.03f,0.03f,0,0},{-0.13f,0.045f,0.045f,0,0},{-0.09f,0.045f,0.045f,0,0},{-0.065f,0.03f,0.03f,0,0},{-0.06f,0,0,0,0}};
    chLathe(0,0,0,lp,6,8,Mx({255,150,50,255},{255,220,140,255},0.3f+0.3f*sinf(TT*9)),K_EMIT);
    Cyl(0,-0.068f,0,0.032f,0.032f,0.01f,6,{30,28,26,255}); Cyl(0,-0.162f,0,0.032f,0.032f,0.01f,6,{30,28,26,255}); Pop(); }

  // ---- upper body (pivots at the waist for hunching)
  rlTranslatef(0,0.056f*hs,0); Rot(hunch+(moving?3.f:0.f),1,0,0);
  const float chestTop=0.21f*hs+by, rzC=0.098f+breathe*0.004f, CT=chestTop;
  const float chW= sh==3||sh==9? 0.9f : sh==1||sh==5||sh==11? 1.06f : 1.f;   // chest flare
  { Color tc= robot? Dk(d.skin,0.8f) : sh==3? akBody : d.cloth;
    PR p[9]={{-0.005f,0.104f*ws,0.075f,0,0},{CT*0.22f,0.108f*ws,0.078f,0.002f,0},{CT*0.48f,0.132f*ws*chW,0.088f,0.006f,0},{CT*0.7f,0.158f*ws*chW,rzC,0.01f,0},
             {CT*0.88f,0.168f*ws*chW,rzC*0.93f,0.008f,0},{CT+0.006f,0.152f*ws,0.078f,0.002f,0},{CT+0.024f,0.11f*ws,0.062f,0,0},{CT+0.036f,0.055f*ws,0.048f,0,0},{CT+0.04f,0,0,0,0}};
    for(int i=0;i<9;i++) chTP[i]=p[i];
    chLathe(0,0,0,p,9,14,tc); }
  const float neckL= sh==3? 0.075f*hs : sh==1||sh==5? 0.035f*hs : 0.06f*hs, neckY=chestTop+0.03f*hs;
  Cyl(0,neckY-0.02f,0.005f,0.036f*std::min(ws,1.15f),0.042f*std::min(ws,1.15f),neckL+0.03f,6,robot?joint:d.skin);   // neck
  // collar / clothing detail
  const float fz=0.092f+(rzC-0.098f);
  if(sh==0||sh==6){ // high standing street collar with a neon edge
    Color cc= sh==6? Color{40,36,40,255} : trim;
    PR c[5]={{CT+0.006f,0.132f*ws,0.088f,0.004f,0},{CT+0.026f,0.104f*ws,0.076f,0.002f,0},{CT+0.05f,0.072f*ws,0.062f,0,0},{CT+0.072f,0.07f*ws,0.06f,-0.004f,0},{CT+0.078f,0.066f*ws,0.056f,-0.004f,0}};
    chLathe(0,0,0,c,5,12,cc);
    PR n[3]={{CT+0.072f,0.071f*ws,0.061f,-0.004f,0},{CT+0.077f,0.072f*ws,0.062f,-0.004f,0},{CT+0.082f,0.068f*ws,0.058f,-0.004f,0}}; chLathe(0,0,0,n,3,12,neon,K_EMIT);
    { PR q=chTorsoAt(CT*0.5f); Box(0.028f,CT*0.5f,q.dz+q.rz*1.0f+0.002f,0.006f,CT*0.95f,0.006f,neon,K_EMIT); }         // zip seam light
    if(sh==6){ chBand(CT*0.75f,1.03f,0.006f,CH_RED); chBand(CT*0.2f,1.04f,0.006f,CH_RED); } }
  else if(!robot&&sh!=7&&sh!=10&&sh!=5&&sh!=11){ PR c[4]={{CT+0.008f,0.13f*ws,0.088f,0.004f,0},{CT+0.02f,0.122f*ws,0.084f,0.004f,0},{CT+0.04f,0.074f*ws,0.062f,0.004f,0},{CT+0.048f,0.054f*ws,0.052f,0.004f,0}};
    chLathe(0,0,0,c,4,12,sh==3? CH_GOLD : trim); }
  if(sh==1){ for(int s=-1;s<=1;s+=2) chBrace(s*0.07f*ws,0.008f,CH_LEATHER); }                       // braces
  else if(sh==0||sh==2){ chSash(0.1f*hs,30,0.009f,CH_LEATHER);                                     // bandolier hugging the torso
    { PR q=chTorsoAt(0.1f*hs+0.04f*0.577f); Push(0.04f,0.1f*hs+0.023f,q.dz+q.rz*1.08f); Rot(30,0,0,1); Box(0,0,0,0.026f,0.022f,0.01f,CH_BUCKLE); Pop(); } }
  if(sh==3){ // Akma: sash in the wearer's colour, gilded edges, chest plate for the Blade
    chSash(0.12f*hs,-34,0.012f,akPanel); chBand(CT*0.08f,1.04f,0.005f,CH_GOLD);
    if(blade){ chCuirass(CT*0.42f,CT*0.97f,1.06f,14,d.armor,0.006f); chBand(CT*0.45f,1.07f,0.005f,CH_GOLD); chBand(CT*0.92f,1.07f,0.005f,CH_GOLD);
      chEll(0,CT*0.7f,fz+0.016f,0.014f,0.014f,0.006f,2,6,CH_JGLOW,K_EMIT); }
    else Box(0,0.12f*hs+by,fz+0.002f,0.008f,0.13f*hs,0.006f,d.glow,K_EMIT); }
  if(robe){ chSash(0.06f*hs,-26,0.01f,CH_GOLD); chCluster(0.1f*ws,CT*0.9f,-0.05f,0.09f,1.f); chEll(0,CT+0.02f,-0.02f,0.12f*ws,0.05f,0.08f,3,12,Dk(d.cloth,0.8f)); }
  if(robot){ chCuirass(CT*0.42f,CT*0.97f,1.06f,14,d.skin,0.006f);                                         // chest plate
    { PR q=chTorsoAt(CT*0.72f); chEll(0,CT*0.72f,q.dz+q.rz*1.1f,0.034f,0.034f,0.01f,3,10,{168,128,70,255}); chEll(0,CT*0.72f,q.dz+q.rz*1.1f+0.008f,0.012f,0.012f,0.004f,2,6,chBright(d.eye)?d.eye:d.glow,K_EMIT); } // Imperial sun disc
    for(int i=0;i<2;i++){ PR r[3]={{0.03f*hs+i*0.035f*hs,0.112f*ws,0.08f,0,0},{0.042f*hs+i*0.035f*hs,0.118f*ws,0.085f,0,0},{0.054f*hs+i*0.035f*hs,0.112f*ws,0.08f,0,0}}; chLathe(0,0,0,r,3,12,d.skin); } // ab rings
    { Vector3 P[10]; float R[10]; for(int i=0;i<10;i++){ float u=i/9.f; float y=0.02f+u*(CT-0.03f); float a=1.4f+u*5.6f; PR q=chTorsoAt(y);
        P[i]=cv(cosf(a)*q.rx*1.13f,y,q.dz+sinf(a)*q.rz*1.15f); R[i]=0.012f; }
      chTube(P,R,10,5,CH_MOSSD); for(int i=1;i<9;i+=2) chLeaf(P[i].x,P[i].y,P[i].z,0.024f,atan2f(P[i].x,P[i].z)*RAD2DEG); }  // vine
    chMoss(-0.08f*ws,CT*0.85f,0.07f,0.06f,1); chMoss(0.09f*ws,CT*0.35f,0.08f,0.045f,2); chEll(-0.05f*ws,CT*0.95f,0.08f,0.008f,0.008f,0.008f,2,5,CH_BUD,K_EMIT); }
  if(sh==5){ chCuirass(CT*0.3f,CT*0.98f,1.07f,14,d.armor,0.008f);                                          // lorica segmentata
    for(int i=0;i<4;i++) chBand(CT*(0.34f+i*0.13f),1.09f,0.008f,Dk(d.armor,0.78f));
    chBand(CT*0.92f,1.09f,0.006f,CH_BUCKLE);
    for(int s=-1;s<=1;s+=2){ PR q=chTorsoAt(CT*0.62f); chEll(s*0.07f*ws,CT*0.62f,q.dz+q.rz*1.09f+0.008f,0.01f,0.01f,0.007f,2,6,CH_BUCKLE); }
    chSash(0.03f*hs,0,0.016f,CH_RED,1.12f); }                                                               // red sash
  if(sh==11){ chCuirass(CT*0.3f,CT*0.98f,1.08f,14,d.armor,0.01f);                                           // stolen Akma plate
    chBand(CT*0.32f,1.1f,0.006f,CH_GOLD); chBand(CT*0.95f,1.1f,0.006f,CH_GOLD); chBand(CT*0.62f,1.11f,0.004f,CH_GOLD);
    { PR q=chTorsoAt(CT*0.72f); chEll(0,CT*0.72f,q.dz+q.rz*1.12f,0.022f,0.022f,0.008f,3,8,CH_JGLOW,K_EMIT); }
    chSash(0.1f*hs,32,0.014f,CH_RED,1.12f); }
  if(sh==7){ chCluster(0.09f*ws,0.17f*hs,-0.07f,0.11f,0.2f); chCluster(-0.06f*ws,0.12f*hs,-0.085f,0.08f,1.4f); chCluster(0.13f*ws,chestTop+0.02f,0.0f,0.09f,2.6f);
    Box(-0.05f*ws,0.08f*hs,0.08f,0.05f,0.06f,0.012f,Dk(d.cloth,0.8f)); }                                  // torn patch
  if(sh==10){ for(int i=0;i<7;i++){ float a=-1.6f+i*0.55f; PR q=chTorsoAt(CT*0.55f); chEllR(sinf(a)*q.rx*1.02f,CT*0.55f,q.dz+cosf(a)*q.rz*1.02f,0.009f,CT*0.5f,0.012f,0,0,2,5,Dk(d.skin,0.7f)); } // bark ridges
    for(int i=0;i<3;i++){ float p=1+0.1f*sinf(TT*2.6f+i*2); chEll(-0.06f+i*0.06f,CT*(0.55f+0.15f*(i%2)),-0.1f,0.04f*p,0.05f*p,0.035f*p,3,8,Mx(CH_SAP,{140,70,10,255},0.25f),K_EMIT); } // sap sacs
    chHorn(0.06f,CT*0.8f,-0.06f,0.012f,0.1f,0.02f,-0.06f,Dk(d.skin,0.8f)); chHorn(-0.07f,CT*0.7f,-0.07f,0.011f,0.08f,-0.03f,-0.05f,Dk(d.skin,0.8f));
    chMoss(0.1f*ws,CT+0.01f,0.0f,0.05f,1); }
  if(d.cyCore){ Color pc=Mx({150,20,30,255},{255,110,110,255},0.5f+0.5f*sinf(TT*4.f));
    chRodZ(0,0.15f*hs+by,fz-0.02f,0.04f,0.036f,0.02f,10,{70,74,86,255}); chEll(0,0.15f*hs+by,fz+0.012f,0.026f,0.026f,0.01f,3,10,pc,K_EMIT); }
  if(sh==5||sh==11) chCape(CT+0.03f,-0.32f*hs,0.15f*ws,CH_RED,moving,(float)d.var);
  if(armoured) for(int s=-1;s<=1;s+=2){ // shoulder pads: domed shells (stacked plates for the Legion and the Dragonhead)
    Push(s*0.18f*ws,chestTop+0.012f*hs,0); Rot(-s*26,0,0,1);
    int layers= sh==5||sh==11? 3 : 1;
    for(int l=layers-1;l>=0;l--){ float o=-l*0.03f, sc=1.f-l*0.06f;
      PR p[5]={{-0.032f+o,0.082f*ws*sc,0.09f*sc,0,0},{-0.022f+o,0.09f*ws*sc,0.098f*sc,0,0},{0.008f+o,0.084f*ws*sc,0.092f*sc,0,0},{0.034f+o,0.054f*ws*sc,0.06f*sc,0,0},{0.045f+o,0,0,0,0}};
      chLathe(0,0,0,p,5,10,l%2?Dk(d.armor,0.86f):d.armor);
      if(sh==11||blade){ PR r[3]={{-0.034f+o,0.084f*ws*sc,0.092f*sc,0,0},{-0.028f+o,0.092f*ws*sc,0.1f*sc,0,0},{-0.022f+o,0.091f*ws*sc,0.099f*sc,0,0}}; chLathe(0,0,0,r,3,10,CH_GOLD); } }
    if(sh==1) for(int i=-1;i<=1;i+=2) chEll(i*0.035f,0.01f,0.07f,0.008f,0.008f,0.008f,2,6,CH_BUCKLE);
    if(sh==11) chEll(0,0.04f,0.0f,0.014f,0.014f,0.014f,2,6,CH_JGLOW,K_EMIT);
    if(robot){ chMoss(0.0f,0.045f,0.0f,0.085f,s+1); if(s==1) chLeaf(0.02f,0.05f,0.05f,0.03f,20); }
    Pop(); }
  if(sh==3&&!blade) for(int s=-1;s<=1;s+=2){ // light mantle on the shoulders, gold edged
    Push(s*0.17f*ws,chestTop+0.006f*hs,0); Rot(-s*30,0,0,1);
    PR p[5]={{-0.03f,0.07f*ws,0.08f,0,0},{-0.022f,0.077f*ws,0.086f,0,0},{0.006f,0.07f*ws,0.08f,0,0},{0.03f,0.044f*ws,0.05f,0,0},{0.04f,0,0,0,0}};
    chLathe(0,0,0,p,5,10,CH_AKW);
    PR r[3]={{-0.032f,0.072f*ws,0.082f,0,0},{-0.027f,0.079f*ws,0.088f,0,0},{-0.022f,0.078f*ws,0.087f,0,0}}; chLathe(0,0,0,r,3,10,CH_GOLD); Pop(); }
  if(sh==2){ Box(-0.0f,0.15f*hs,-0.1f,0.12f*ws,0.12f*hs,0.05f,CH_LEATHER);                                 // little pack
    chCluster(0.14f*ws,chestTop+0.03f,-0.02f,0.07f,0.8f); chCluster(-0.12f*ws,chestTop+0.01f,-0.04f,0.05f,2.2f); }
  if(sh==6&&d.var==LK_PYRO){ Cyl(0,0.08f*hs,-0.12f,0.05f,0.05f,0.16f*hs,8,{120,40,30,255}); chEll(0,0.24f*hs,-0.12f,0.05f,0.02f,0.05f,3,8,{150,150,150,255}); } // oil tank

  // ---- arms
  const float uaL=0.17f*hs, faL=0.15f*hs;
  const Color upperC= (sh==2||sh==7||sh==10)? d.skin : robot? d.pants : sh==3? akBody : (sh==6&&d.var==LK_THUG)? d.skin : d.cloth;
  const Color foreC= (sh==1)? trim : sh==9? d.cloth : sh==3? akBody : d.skin;
  const Color handC= robot? Dk(d.skin,0.8f) : sh==6? Color{40,40,44,255} : sh==11? CH_GOLD : d.skin;
  for(int s=-1;s<=1;s+=2){
    bool gunArm= aim&&d.gun&&s==-1, offArm= aim&&d.gun&&s==1, cy= d.cyArm&&s==-1;
    float a= sw*s*30.f + breathe*2.f, el= -14.f-(moving?8.f:0.f), roll= s*(6.f+(ws-1)*18.f+breathe*1.5f);
    if(d.hunch){ a-= hunch*0.9f+18.f; el=-20; }
    if(robe&&!gunArm&&!offArm&&s==1){ a=-40+sinf(TT*1.5f)*6; el=-60; }     // casting hand raised
    if(d.blades){ a= -24+sw*s*20.f; el=-40; roll= s*14.f; }
    if(gunArm){ a=-78; el=-8; roll=-s*6.f; }
    if(offArm){ a=-58; el=-38; roll=-s*26.f; }
    rlPushMatrix(); rlTranslatef(s*0.185f*ws,chestTop-0.012f*hs,0); Rot(a,1,0,0); Rot(roll,0,0,1);
    chEll(0,-0.01f,0,0.058f*ws,0.06f,0.056f,4,10, cy? CH_CYBD : robot? joint : armoured? d.armor : upperC);              // deltoid / shoulder joint
    if(cy){ chLimbS(uaL*0.55f,0.044f*ws,0.04f*ws,8,CH_CYB,0.02f); Cyl(0,-uaL*0.66f,0,0.034f,0.034f,0.03f,6,CH_CYBD);
      Push(0,-uaL*0.6f,0); chLimbS(uaL*0.4f,0.04f*ws,0.042f*ws,8,CH_CYB,0.02f); Pop(); }
    else chLimbS(uaL,0.047f*ws,0.038f*ws,7,upperC,0.12f,-0.004f);
    if(robot&&s==1){ Vector3 P[6]; float R[6]; for(int i=0;i<6;i++){ float u=i/5.f, an=i*1.4f; P[i]=cv(cosf(an)*0.05f*ws,-uaL*u,sinf(an)*0.048f); R[i]=0.007f; } chTube(P,R,6,5,CH_MOSSD); chLeaf(P[2].x,P[2].y,P[2].z,0.022f,-40); }
    if(sh==7&&s==1) chCluster(0.03f,-uaL*0.5f,-0.02f,0.07f,0.9f);
    rlTranslatef(0,-uaL,0);
    if(cy) chEll(0,0,0,0.04f,0.03f,0.04f,3,10,CH_CYGLOW,K_EMIT);
    else if(robot){ Push(0,0,0); Rot(90,0,0,1); Cyl(0,-0.045f,0,0.03f,0.03f,0.09f,6,joint); Pop(); }
    else chEll(0,0,0,0.043f*ws,0.043f,0.043f,3,8,upperC);                                          // elbow
    Rot(el,1,0,0);
    if(cy){ chLimbS(faL,0.04f*ws,0.033f*ws,8,CH_CYB,0.06f); Cyl(0,-faL*0.55f,0,0.039f,0.039f,0.016f,6,CH_CYBD);
      chEll(0,-faL*0.3f,0.03f,0.008f,0.03f,0.008f,2,6,CH_CYGLOW,K_EMIT); }
    else { chLimbS(faL,0.04f*ws,0.03f*ws,7,foreC,0.16f,0.004f);
      if(sh==9||sh==3){ PR sl[4]={{-faL*0.3f,0.042f*ws,0.042f,0,0},{-faL*0.7f,0.05f*ws,0.05f,0,0},{-faL*1.02f,0.06f*ws,0.058f,0,0},{-faL*1.06f,0.058f*ws,0.056f,0,0}};
        chLathe(0,0,0,sl,4,8,sh==9? d.cloth : akBody); PR cf[3]={{-faL*1.0f,0.061f*ws,0.059f,0,0},{-faL*0.97f,0.061f*ws,0.059f,0,0},{-faL*0.94f,0.058f*ws,0.056f,0,0}}; chLathe(0,0,0,cf,3,8,CH_GOLD); } // flared sleeve
      if(armoured||sh==6){ PR g[4]={{-faL*0.95f,0.036f*ws,0.034f,0,0},{-faL*0.9f,0.042f*ws,0.04f,0,0},{-faL*0.45f,0.047f*ws,0.045f,0,0},{-faL*0.4f,0.04f*ws,0.038f,0,0}};
        chLathe(0,0,0,g,4,8,sh==6? Color{40,38,42,255} : blade? CH_JADED : d.armor);
        if(sh==6) Cyl(0,-faL*0.47f,0,0.044f*ws,0.044f*ws,0.006f,6,neon,K_EMIT);
        if(sh==11||blade) Cyl(0,-faL*0.47f,0,0.046f*ws,0.046f*ws,0.008f,6,CH_GOLD); }                // gauntlet / bracer
      if(sh==3&&!blade){ PR g[4]={{-faL*0.9f,0.034f*ws,0.033f,0,0},{-faL*0.86f,0.04f*ws,0.039f,0,0},{-faL*0.5f,0.043f*ws,0.042f,0,0},{-faL*0.46f,0.037f*ws,0.036f,0,0}};
        chLathe(0,0,0,g,4,8,CH_JADE); Cyl(0,-faL*0.68f,0,0.044f*ws,0.044f*ws,0.006f,6,CH_GOLD); } }
    rlTranslatef(0,-faL,0);
    Color hc= cy? CH_CYBD : handC;
    chHand((float)s,ws,hc,gunArm||offArm||d.blades,cy);
    if(d.blades){ // curved duelling sword held in each hand, jade edge light
      Push(0,-0.05f,0.02f); Rot(-80,1,0,0);
      Cyl(0,-0.02f,0,0.012f,0.012f,0.06f,5,{30,30,34,255}); chEll(0,0.045f,0,0.04f,0.008f,0.016f,2,6,CH_GOLD);
      Frust(0,0.05f,0,0.016f,0.005f,0.002f,0.002f,0.4f,4,CH_BLADE,K_SOLID,0,0.05f);
      Frust(0,0.06f,0.004f,0.004f,0.002f,0.001f,0.001f,0.37f,4,CH_JGLOW,K_EMIT,0,0.05f);
      Pop(); }
    if(robe&&s==1&&!offArm){ float p=0.03f+0.006f*sinf(TT*5); chEll(0,-0.1f,0.03f,p,p,p,3,8,d.glow,K_EMIT); chEll(0,-0.1f,0.03f,p*1.8f,p*1.8f,p*1.8f,3,8,ColorAlpha(d.glow,0.25f),K_TRANS); }
    if(cy) for(int i=-1;i<=1;i++) chHorn(i*0.018f,-0.085f,0.012f,0.007f,-0.045f,0,0.008f,{60,64,76,255},K_SOLID,5);  // claws
    else if(sh==7) for(int i=-1;i<=1;i++) chHorn(i*0.018f,-0.08f,0.012f,0.007f,-0.04f,0,0.01f,Dk(CH_IVORY,0.85f),K_SOLID,5);
    else if(sh==10) for(int i=-1;i<=1;i++) chHorn(i*0.02f,-0.08f,0.012f,0.008f,-0.07f,i*0.01f,0.02f,Dk(d.skin,0.8f),K_SOLID,4);  // twig fingers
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

// ---------------------------------------------------------------- Glasshound: sleek, eyeless, glassy Elf-bred hunting beast
static void chHound(const Hum& d,float walk,float breathe){
  const bool mv= fabsf(walk)>0.001f; const float sw= mv? sinf(walk):0, cw= mv? cosf(walk):0;
  const Color gl=d.skin, core=Dk(d.skin,0.5f), glow= chBright(d.glow)? d.glow : CH_CRYS;
  const float bob=(mv? fabsf(cw)*0.025f:0)+breathe*0.006f, bY=0.4f+bob;
  // legs: front pair and digitigrade hind pair, diagonal gait
  for(int i=0;i<4;i++){ int s= (i%2)?1:-1; bool front= i<2; float ph= (front? 1.f:-1.f)*s;
    float swing= mv? sw*ph*30.f : 0, lift= mv? std::max(0.f,cw*ph)*0.05f : 0;
    float lz= front? 0.15f : -0.17f;
    Push(s*0.075f,bY-0.02f,lz); Rot(swing,1,0,0);
    Vector3 P[4]; float R[4]={0.038f,0.03f,0.022f,0.018f};
    if(front){ P[0]=cv(0,0,0); P[1]=cv(0,-0.15f,-0.03f); P[2]=cv(0,-0.29f+lift,0.0f); P[3]=cv(0,-bY+0.04f+lift,0.035f); }
    else { P[0]=cv(0,0,0); P[1]=cv(0,-0.12f,0.07f); P[2]=cv(0,-0.25f+lift,-0.05f); P[3]=cv(0,-bY+0.04f+lift,0.0f); }
    chTube(P,R,4,7,gl);
    chEll(0,-bY+0.025f+lift,P[3].z+0.025f,0.026f,0.02f,0.045f,3,7,Dk(gl,0.8f));                          // paw
    for(int t=-1;t<=1;t++) chHorn(t*0.012f,-bY+0.02f+lift,P[3].z+0.06f,0.005f,-0.012f,0,0.025f,CH_CRYS,K_SOLID,4); // glass claws
    Pop(); }
  // body: dark glass core inside a translucent shell
  PR b[8]={{-0.3f,0,0,0,0},{-0.27f,0.05f,0.05f,0,0},{-0.16f,0.085f,0.09f,0.0f,0},{0.0f,0.085f,0.1f,0.01f,0},{0.12f,0.094f,0.125f,0.02f,0},{0.2f,0.084f,0.11f,0.01f,0},{0.26f,0.05f,0.065f,0,0},{0.28f,0,0,0,0}};
  chLZ(0,bY,0,b,8,12,core);
  { PR s2[8]; for(int i=0;i<8;i++){ s2[i]=b[i]; s2[i].rx*=1.14f; s2[i].rz*=1.12f; s2[i].y*=1.03f; } chLZ(0,bY,0,s2,8,12,ColorAlpha(gl,0.42f),K_TRANS); }
  for(int i=0;i<5;i++){ float z=-0.14f+i*0.075f; PR r[3]={{z-0.008f,0.08f,0.096f,0,0},{z,0.09f,0.108f,0,0},{z+0.008f,0.08f,0.096f,0,0}}; chLZ(0,bY,0,r,3,10,glow,K_EMIT); } // glowing ribs
  for(int i=0;i<6;i++){ float z=0.16f-i*0.07f; chShard(0,bY+0.09f+(i<2?0.02f:0),z,0.09f-i*0.01f,0,-0.05f,i%2?CH_CRYS:gl,K_SOLID); } // spine shards
  // neck + eyeless wedge head
  float hp= mv? sinf(walk*2)*2.f : sinf(TT*1.5f)*3.f;
  Push(0,bY+0.06f,0.22f); Rot(hp,1,0,0);
  Vector3 nk[3]={cv(0,0,-0.02f),cv(0,0.06f,0.06f),cv(0,0.09f,0.12f)}; float nr[3]={0.06f,0.05f,0.045f}; chTube(nk,nr,3,8,gl);
  PR hd[7]={{-0.02f,0,0,0,0},{0.0f,0.05f,0.055f,0,0},{0.06f,0.055f,0.05f,0.005f,0},{0.14f,0.04f,0.032f,0.012f,0},{0.2f,0.024f,0.02f,0.016f,0},{0.23f,0.01f,0.01f,0.016f,0},{0.235f,0,0,0.016f,0}};
  chLZ(0,0.11f,0.1f,hd,7,10,gl);
  { PR hs2[7]; for(int i=0;i<7;i++){ hs2[i]=hd[i]; hs2[i].rx*=1.12f; hs2[i].rz*=1.12f; } chLZ(0,0.11f,0.1f,hs2,7,10,ColorAlpha(gl,0.35f),K_TRANS); }
  chEll(0,0.06f,0.2f,0.03f,0.012f,0.08f,3,8,Dk(gl,0.6f));                                                 // lower jaw
  for(int s=-1;s<=1;s+=2){ chEllR(s*0.042f,0.12f,0.19f,0.004f,0.006f,0.08f,0,0,2,5,glow,K_EMIT);           // sensory seams instead of eyes
    for(int t=0;t<3;t++) chHorn(s*0.02f,0.078f,0.24f-t*0.03f,0.005f,-0.022f,0,0.005f,CH_CRYS,K_SOLID,4); } // glass teeth
  chShard(0,0.15f,0.08f,0.07f,0,-0.07f,CH_CRYS,K_SOLID);
  Pop();
  // tail: thin glass whip ending in a shard
  { Vector3 P[6]; float R[6]; for(int i=0;i<6;i++){ float u=i/5.f; P[i]=cv(sinf(TT*2.f-u*2.f)*0.05f*u,bY+0.02f+0.08f*u-0.1f*u*u,-0.27f-0.24f*u); R[i]=0.022f*(1-u*0.75f); }
    chTube(P,R,6,6,gl); chShard(P[5].x,P[5].y,P[5].z,0.07f,0,-0.06f,CH_CRYS); }
}

// ---------------------------------------------------------------- Keonagma: the true Elf (final boss)
// Impossibly tall and slender, levitating, robed in white and gold; three halo rings of Ninefold Script turn around it and the air
// itself ripples (translucent shells, orbiting shards of broken reality, a script circle burning on the floor).
static void chKeonagma(float walk){
  const float t=TT, lev=0.1f+0.03f*sinf(t*1.3f);
  const Color sk={238,234,244,255}, robeC={242,240,234,255}, inner={70,44,120,255}, halo={255,232,170,255}, eye={255,255,255,255}, vio={190,150,255,255};
  // floor circle of script
  Push(0,0.012f,0); chRing(0.46f,0.008f,20,Dk(halo,0.7f),K_EMIT,4); chRing(0.34f,0.006f,18,Dk(vio,0.8f),K_EMIT,4); Pop();
  Push(0,0.014f,0,t*12); chGlyphs(0.4f,18,0,0.03f,Dk(halo,0.75f)); Pop();
  Push(0,lev,0);
  // robe: long, flowing, hem hovering above the floor
  { PR r[9]; for(int i=0;i<9;i++){ float u=i/8.f; float y=0.02f+u*0.62f; float rr=0.24f-0.14f*u+0.02f*u*u;
      float wv=sinf(t*1.1f-u*4.f)*0.025f*(1-u);
      r[i]={y,rr,rr*0.82f,wv,cosf(t*0.9f-u*3.f)*0.015f*(1-u)}; }
    r[0].rx*=0.97f; chLathe(0,0,0,r,9,16,robeC);
    PR in[3]={{0.0f,0.0f,0.0f,r[0].dz,r[0].dx},{0.006f,r[0].rx*0.93f,r[0].rz*0.93f,r[0].dz,r[0].dx},{0.02f,r[0].rx*0.96f,r[0].rz*0.96f,r[0].dz,r[0].dx}}; chLathe(0,0,0,in,3,16,inner);
    PR hm[3]={{0.022f,r[0].rx*1.0f,r[0].rz*1.0f,r[0].dz,r[0].dx},{0.04f,r[0].rx*1.01f,r[0].rz*1.01f,r[0].dz,r[0].dx},{0.058f,r[0].rx*0.99f,r[0].rz*0.99f,r[0].dz,r[0].dx}}; chLathe(0,0,0,hm,3,16,CH_GOLD);
    for(int i=0;i<2;i++){ float y=0.18f+i*0.22f; float rr=0.24f-0.14f*((y-0.02f)/0.62f); chEll(0,y,rr*0.82f+0.005f,0.014f,0.012f,0.005f,2,5,halo,K_EMIT); }
    Box(0,0.33f,0.165f,0.05f,0.6f,0.01f,inner); Box(0,0.33f,0.171f,0.012f,0.6f,0.006f,CH_GOLD); }
  // slender torso + high fan collar
  PR tb[7]={{0.6f,0.105f,0.075f,0,0},{0.68f,0.1f,0.07f,0,0},{0.76f,0.115f,0.075f,0.004f,0},{0.84f,0.135f,0.08f,0.004f,0},{0.9f,0.128f,0.07f,0,0},{0.93f,0.08f,0.05f,0,0},{0.945f,0,0,0,0}};
  chLathe(0,0,0,tb,7,14,robeC);
  PR gb[3]={{0.62f,0.108f,0.078f,0,0},{0.635f,0.112f,0.082f,0,0},{0.65f,0.108f,0.078f,0,0}}; chLathe(0,0,0,gb,3,14,CH_GOLD);
  chEll(0,0.8f,0.08f,0.02f,0.03f,0.008f,2,6,vio,K_EMIT);
  Push(0,0.94f,-0.05f); Rot(-24,1,0,0);
  chEll(0,0.09f,0,0.17f,0.15f,0.012f,3,14,CH_GOLD); chEll(0,0.09f,0.008f,0.15f,0.13f,0.008f,3,14,inner);
  Push(0,0.09f,0.016f); Rot(90,1,0,0); chGlyphs(0.11f,12,t*0.4f,0.012f,halo); Pop(); Pop();
  // neck, elongated head, long swept ears, eyes of pure light, long white hair
  Cyl(0,0.92f,0.0f,0.026f,0.03f,0.1f,6,sk);
  Push(0,1.0f,0.01f); Rot(sinf(t*0.5f)*4,0,1,0); Rot(-4,1,0,0);
  chEll(0,0.075f,0,0.058f,0.085f,0.066f,6,12,sk);
  chEll(0,0.035f,0.022f,0.04f,0.045f,0.046f,4,10,Dk(sk,0.95f));
  for(int s=-1;s<=1;s+=2){ chEllR(s*0.025f,0.074f,0.058f,0.022f,0.007f,0.009f,0,-s*16,2,7,eye,K_EMIT);
    Push(s*0.054f,0.07f,-0.01f); Rot(-s*58,0,0,1); Rot(-14,1,0,0); chHorn(0,0,0,0.02f,0.2f,0,-0.08f,sk,K_SOLID,6,0.007f); Pop();
    chEllR(s*0.05f,0.098f,0.05f,0.016f,0.0025f,0.004f,0,-s*20,2,4,halo,K_EMIT); }                  // brow script marks
  PR lh[7]={{0.15f,0.03f,0.03f,-0.05f,0},{0.12f,0.064f,0.05f,-0.05f,0},{0.04f,0.07f,0.05f,-0.06f,0},{-0.12f,0.08f,0.04f,-0.08f,0},{-0.3f,0.08f,0.034f,-0.09f,0},{-0.45f,0.05f,0.022f,-0.085f+sinf(t)*0.01f,0},{-0.5f,0,0,-0.08f,0}};
  chLathe(0,0,0,lh,7,10,{244,244,252,255});
  PR cr[3]={{0.11f,0.062f,0.068f,-0.004f,0},{0.118f,0.066f,0.072f,-0.004f,0},{0.126f,0.062f,0.068f,-0.004f,0}}; chLathe(0,0,0,cr,3,12,CH_GOLD);
  for(int i=-1;i<=1;i++) chHorn(i*0.03f,0.125f,-0.04f,0.008f,0.11f-abs(i)*0.03f,i*0.02f,-0.03f,CH_GOLD,K_SOLID,4);
  chEll(0,0.11f,0.064f,0.01f,0.014f,0.005f,2,6,vio,K_EMIT);
  // halo of script directly behind the head
  Push(0,0.08f,-0.1f); Rot(90,1,0,0); chRing(0.15f,0.006f,20,halo,K_EMIT,4); chGlyphs(0.12f,14,-t*0.6f,0.014f,halo); Pop();
  Pop();
  // arms: long and slender, flowing sleeves; one hand raised palm-out, the other low and open
  for(int s=-1;s<=1;s+=2){ bool up= s==-1;
    Push(s*0.14f,0.88f,0); Rot(up? -60+sinf(t*0.8f)*6 : 8+sinf(t*0.7f)*4,1,0,0); Rot(s*(up?28.f:14.f),0,0,1);
    chLimbS(0.2f,0.03f,0.026f,7,robeC,0.06f);
    Push(0,-0.2f,0); Rot(up? -50.f:-16.f,1,0,0);
    chLimbS(0.19f,0.026f,0.02f,7,sk,0.08f);
    PR sl[5]={{-0.02f,0.04f,0.04f,0,0},{-0.08f,0.05f,0.05f,0.005f,0},{-0.15f,0.075f,0.07f,0.015f,0},{-0.2f,0.085f,0.08f,0.025f,0},{-0.205f,0.083f,0.078f,0.025f,0}};
    chLathe(0,0,0,sl,5,10,robeC);
    PR cf[3]={{-0.2f,0.086f,0.081f,0.025f,0},{-0.19f,0.087f,0.082f,0.024f,0},{-0.18f,0.085f,0.08f,0.022f,0}}; chLathe(0,0,0,cf,3,10,CH_GOLD);
    Push(0,-0.2f,0); chEll(0,-0.03f,0,0.024f,0.036f,0.012f,3,6,sk);
    for(int f=0;f<4;f++){ float fx=(f-1.5f)*0.012f; chHorn(fx,-0.06f,0,0.006f,-0.07f,fx*0.6f,up?0.02f:0.01f,sk,K_SOLID,4); }
    if(up){ float p=0.03f+0.005f*sinf(t*6); chEll(0,-0.08f,0.04f,p,p,p,3,8,halo,K_EMIT); chEll(0,-0.08f,0.04f,p*2.4f,p*2.4f,p*2.4f,3,8,ColorAlpha(halo,0.18f),K_TRANS); }
    Pop(); Pop(); Pop(); }
  // three rotating halo rings of Ninefold Script
  Push(0,0.62f,0,t*20); chRing(0.44f,0.008f,20,halo,K_EMIT,4); chGlyphs(0.44f,20,0,0.028f,halo); Pop();
  Push(0,0.72f,0,-t*14); Rot(62,1,0,0); Rot(t*25,0,1,0); chRing(0.36f,0.007f,20,Dk(halo,0.9f),K_EMIT,4); chGlyphs(0.36f,16,0,0.024f,{255,250,230,255}); Pop();
  Push(0,0.66f,0,t*9+60); Rot(-70,1,0,0); Rot(-t*31,0,1,0); chRing(0.52f,0.006f,20,vio,K_EMIT,4); chGlyphs(0.52f,22,0,0.024f,vio); Pop();
  // shards of broken reality orbiting
  for(int i=0;i<8;i++){ float a=t*(0.4f+0.07f*i)+i*0.785f, r=0.55f+0.08f*sinf(t*0.7f+i*2), y=0.25f+0.12f*i+0.05f*sinf(t*1.7f+i);
    Push(cosf(a)*r,y,sinf(a)*r,t*90+i*40); Rot(t*70+i*30,1,0,0);
    Frust(0,-0.03f,0,0.025f,0.004f,0.001f,0.001f,0.06f,3,i%2?Color{30,24,48,255}:Color{220,214,240,255});
    Frust(0,-0.031f,0,0.028f,0.006f,0.001f,0.001f,0.064f,3,i%2==0?(i%4?vio:halo):ColorAlpha(vio,0.35f),i%2==0?K_EMIT:K_TRANS);
    Pop(); }
  // reality ripple: wobbling translucent shells
  // (no ripple shells: translucent shells read as solid blobs in close-ups)
  Pop();
}

// ---------------------------------------------------------------- non-humanoids
static void DrawCreature(int def,float walk){
  const bool mv= fabsf(walk)>0.001f; const float sw= mv? sinf(walk):0;
  switch(def){
    case E_BLOATER: { // Gasbloom: a swollen spore-sac on stubby root legs, fungal caps venting spores
      float p=1+0.05f*sinf(TT*3); Color c={182,172,98,255}, cd={128,116,72,255}, vein={132,78,128,255}, cap={156,86,140,255}, spore={210,255,130,255};
      for(int i=0;i<4;i++){ float a=(i*90.f+45)*DEG2RAD+sw*0.2f*((i%2)?1:-1); float ca=cosf(a), sa=sinf(a);
        Vector3 P[4]={cv(ca*0.12f,0.22f,sa*0.12f),cv(ca*0.24f,0.14f,sa*0.24f),cv(ca*0.3f,0.04f,sa*0.3f),cv(ca*0.34f,0.0f,sa*0.34f)}; float R[4]={0.07f,0.055f,0.04f,0.02f};
        chTube(P,R,4,7,cd); }
      PR b[9]={{0.08f,0,0,0,0},{0.1f,0.2f,0.18f,0,0},{0.2f,0.35f*p,0.32f*p,0,0},{0.36f,0.42f*p,0.39f*p,0.01f,0},{0.5f,0.425f*p,0.395f*p,0.01f,0},
               {0.62f,0.37f*p,0.34f*p,0,0},{0.72f,0.26f,0.24f,-0.01f,0},{0.79f,0.13f,0.12f,-0.01f,0},{0.81f,0,0,-0.01f,0}};
      chLathe(0,0,0,b,9,18,c);
      chEll(0.15f,0.64f,0.12f,0.13f,0.1f,0.12f,5,10,cd); chEll(-0.22f,0.45f,-0.16f,0.16f,0.15f,0.15f,5,10,Mx(cd,vein,0.4f)); chEll(0.25f,0.3f,-0.1f,0.12f,0.1f,0.12f,4,10,Dk(c,1.06f)); // lumps
      for(int i=0;i<7;i++){ float a=i*0.9f+0.3f; float yy=0.46f+0.05f*sinf(i*2.f); chEllR(cosf(a)*0.405f*p,yy,sinf(a)*0.38f*p,0.022f,0.16f,0.022f,0,0,2,6,vein); } // veins
      chEll(0,0.42f,0.39f*p,0.07f,0.05f,0.03f,3,10,{70,40,60,255});                                         // puckered pore
      chEll(0,0.42f,0.405f*p,0.04f,0.025f,0.012f,3,8,spore,K_EMIT);
      for(int i=0;i<3;i++){ float a=i*2.1f+0.4f, rr=i==0?0:0.13f; float x=cosf(a)*rr*1.3f, z=sinf(a)*rr*1.3f-0.02f, y=0.79f-(i?0.06f:0); float sc=i==0?1.4f:1.f;  // fungal caps
        Cyl(x,y-0.04f,z,0.03f*sc,0.04f*sc,0.08f*sc,6,Mx(c,cap,0.3f));
        PR cp[5]={{0,0.13f*sc,0.13f*sc,0,0},{0.015f*sc,0.135f*sc,0.135f*sc,0,0},{0.05f*sc,0.11f*sc,0.11f*sc,0,0},{0.08f*sc,0.05f*sc,0.05f*sc,0,0},{0.09f*sc,0,0,0,0}};
        chLathe(x,y+0.03f*sc,z,cp,5,12,cap); chEll(x,y+0.028f*sc,z,0.12f*sc,0.012f,0.12f*sc,2,10,Dk(cap,0.6f));
        for(int k=0;k<3;k++){ float ka=k*2.1f+i; chEll(x+cosf(ka)*0.07f*sc,y+0.08f*sc,z+sinf(ka)*0.07f*sc,0.016f*sc,0.01f,0.016f*sc,2,5,CH_IVORY); } }
      for(int i=0;i<7;i++){ float a=i*1.3f, yy=0.3f+fmodf(i*0.37f,1.f)*0.4f, rr=0.39f*p*(yy<0.55f?1:0.82f);
        float pu=0.04f+0.01f*sinf(TT*4+i); chEll(cosf(a)*rr,yy,sinf(a)*rr,pu,pu,pu,4,8,spore,K_EMIT); }              // glowing spore vents
      for(int i=0;i<6;i++){ float ph=fmodf(TT*0.45f+i*0.17f,1.f); float a=i*1.9f; float r=0.08f+ph*0.2f, y=0.85f+ph*0.5f; float s=0.05f+ph*0.09f;
        chEll(cosf(a)*r,y,sinf(a)*r,s,s,s,3,8,{190,240,120,(unsigned char)(70*(1-ph))},K_TRANS); }                     // drifting spore puffs
      } break;
    case E_BROOD: { // Mother of Thorns: Overgrowth heart-tree beast on root legs, thorn crown, glowing heart in a split trunk
      float p=1+0.03f*sinf(TT*2); Color bark={104,76,54,255}, barkD={70,52,38,255}, thorn={214,198,160,255}, heart={200,120,255,255}, pod={150,230,120,140};
      for(int i=0;i<6;i++){ float a=((i+0.5f)*60.f)*DEG2RAD; float wig=sinf(TT*3+i)*0.04f; float ca=cosf(a), sa=sinf(a);
        Vector3 P[5]={cv(ca*0.3f,0.36f,sa*0.3f),cv(ca*0.62f,0.62f+wig,sa*0.62f),cv(ca*0.85f,0.66f+wig,sa*0.85f),cv(ca*1.0f,0.35f,sa*1.0f),cv(ca*1.05f,0.0f,sa*1.05f)};
        float R[5]={0.075f,0.055f,0.045f,0.03f,0.01f}; chTube(P,R,5,7,i%2?barkD:Dk(barkD,1.12f));
        chEll(P[2].x,P[2].y,P[2].z,0.055f,0.05f,0.055f,3,8,bark);                                        // root knuckles
        chHorn(P[1].x,P[1].y+0.03f,P[1].z,0.018f,0.08f,ca*0.03f,sa*0.03f,thorn,K_SOLID,4); chHorn(P[3].x,P[3].y,P[3].z,0.014f,0.06f,ca*0.05f,sa*0.05f,thorn,K_SOLID,4); }
      PR b[9]={{0.1f,0,0,0,0},{0.12f,0.22f,0.22f,0,0},{0.3f,0.42f*p,0.4f*p,0,0},{0.5f,0.5f*p,0.47f*p,-0.02f,0},{0.68f,0.5f*p,0.47f*p,-0.02f,0},
               {0.86f,0.42f*p,0.38f*p,0,0},{1.0f,0.3f,0.27f,0.02f,0},{1.12f,0.17f,0.15f,0.03f,0},{1.2f,0,0,0.03f,0}};
      chLathe(0,0,0,b,9,18,bark);
      for(int i=0;i<10;i++){ float a=i*0.628f+0.3f; chEllR(cosf(a)*0.47f*p,0.6f,sinf(a)*0.44f*p,0.03f,0.36f,0.03f,0,0,2,5,barkD); } // bark ridges
      chEll(0,0.62f,0.4f*p,0.16f,0.24f,0.1f,4,12,{36,22,30,255});                                         // split in the trunk
      float hb=0.07f+0.012f*sinf(TT*4.f); chEll(0,0.62f,0.42f*p,hb,hb*1.3f,hb,4,10,heart,K_EMIT);             // glowing heart
      chEll(0,0.62f,0.42f*p,hb*2.f,hb*2.5f,hb*1.6f,4,10,ColorAlpha(heart,0.22f),K_TRANS);
      for(int s=-1;s<=1;s+=2) for(int k=0;k<4;k++) chHorn(s*0.12f,0.46f+k*0.1f,0.44f*p,0.016f,0.07f,-s*0.06f,0.02f,thorn,K_SOLID,4);  // thorn teeth along the split
      for(int i=0;i<14;i++){ float a=(i*51.f+15)*DEG2RAD, yy=0.4f+(i%4)*0.16f, rr=(yy>0.8f?0.38f:0.5f)*p; chHorn(cosf(a)*rr,yy,sinf(a)*rr,0.035f,0.15f,cosf(a)*0.13f,sinf(a)*0.13f,thorn,K_SOLID,4); }
      for(int i=0;i<5;i++){ float a=(i*72.f+20)*DEG2RAD; float ca=cosf(a), sa=sinf(a), sway=sinf(TT*0.8f+i)*0.03f;           // crown of branches
        Vector3 P[4]={cv(ca*0.12f,1.1f,sa*0.12f),cv(ca*0.28f,1.36f,sa*0.28f),cv(ca*0.45f+sway,1.55f,sa*0.45f),cv(ca*0.6f+sway,1.62f,sa*0.6f)}; float R[4]={0.06f,0.04f,0.025f,0.01f};
        chTube(P,R,4,6,barkD);
        chHorn(P[1].x,P[1].y,P[1].z,0.014f,0.08f,ca*0.05f,sa*0.05f,thorn,K_SOLID,4); chHorn(P[2].x,P[2].y,P[2].z,0.012f,0.07f,-sa*0.05f,ca*0.05f,thorn,K_SOLID,4);
        chEll(P[3].x,P[3].y,P[3].z,0.04f,0.03f,0.04f,3,8,{255,130,210,255},K_EMIT);                     // blossom
        for(int k=0;k<3;k++){ float ka=k*2.1f+i; chLeaf(P[2].x+cosf(ka)*0.04f,P[2].y,P[2].z+sinf(ka)*0.04f,0.06f,ka*RAD2DEG,CH_MOSS); }
        Vector3 V[4]={P[2],cv(P[2].x+sway,P[2].y-0.25f,P[2].z),cv(P[2].x+sway*2,P[2].y-0.5f,P[2].z),cv(P[2].x+sway*3,P[2].y-0.7f,P[2].z)}; float VR[4]={0.01f,0.009f,0.008f,0.005f};
        if(i%2==0) chTube(V,VR,4,4,CH_MOSSD); }                                                         // hanging vines
      for(int i=0;i<5;i++) chEll(-0.16f+i*0.08f,0.95f+(i%2)*0.05f,0.31f,0.024f,0.024f,0.016f,3,8,{255,200,80,255},K_EMIT);   // knot-eyes
      for(int i=0;i<3;i++) chEll(-0.25f+i*0.25f,0.3f+(i%2)*0.1f,-0.42f,0.1f,0.11f,0.09f,5,10,pod,K_TRANS);        // seed pods
      chMoss(0.2f,1.0f,0.15f,0.12f,1); chMoss(-0.3f,0.8f,0.2f,0.1f,2);
      } break;
    case E_DRONE: { // Ward Wisp: floating jade-and-white ring construct with glowing script and a bright core
      float b=sinf(TT*2.6f)*0.05f; Color jade=CH_JADE, mar=CH_MARBLE;
      rlPushMatrix(); rlTranslatef(0,0.72f+b,0); Rot(sinf(TT*1.1f)*8,0,0,1);
      Push(0,0,0); Rot(90,1,0,0); chRing(0.22f,0.035f,20,jade,K_SOLID,7);
      Push(0,0,0,TT*40); chGlyphs(0.22f,14,0,0.022f,CH_JGLOW); Pop(); Pop();                              // main ring + script
      Push(0,0,0,TT*70); Rot(90,0,0,1); chRing(0.28f,0.012f,20,CH_GOLD,K_SOLID,5); Pop();                // gimbal ring
      for(int i=0;i<4;i++){ float a=i*PI*0.5f+TT*0.5f; chEll(cosf(a)*0.22f,sinf(a)*0.22f,0,0.04f,0.04f,0.05f,3,8,mar); }  // marble nodes
      float pc=0.06f+0.01f*sinf(TT*5); chEll(0,0,0,pc,pc,pc,4,10,{230,255,240,255},K_EMIT); chEll(0,0,0,pc*2.2f,pc*2.2f,pc*2.2f,4,10,ColorAlpha(CH_JGLOW,0.2f),K_TRANS);
      for(int i=0;i<4;i++){ float ph=fmodf(TT*0.8f+i*0.25f,1.f); chEll(sinf(i*2.f)*0.05f,-0.12f-ph*0.4f,cosf(i*2.f)*0.05f,0.02f*(1-ph),0.02f*(1-ph),0.02f*(1-ph),2,5,CH_JGLOW,K_EMIT); } // trailing motes
      rlPopMatrix(); } break;
    case E_TURRET: { // Sentinel Totem: jade pillar on a marble plinth, gold bands, carved script and one great watching eye
      Color jade=CH_JADE, jd=CH_JADED, mar=CH_MARBLE, gold=CH_GOLD;
      Push(0,0,0,45); PR bs[5]={{0,0.3f,0.3f,0,0},{0.06f,0.3f,0.3f,0,0},{0.07f,0.24f,0.24f,0,0},{0.13f,0.24f,0.24f,0,0},{0.14f,0,0,0,0}}; chLathe(0,0,0,bs,5,4,mar); Pop();
      PR pl[6]={{0.13f,0.13f,0.13f,0,0},{0.2f,0.12f,0.12f,0,0},{0.45f,0.11f,0.11f,0,0},{0.62f,0.115f,0.115f,0,0},{0.64f,0.13f,0.13f,0,0},{0.66f,0,0,0,0}};
      Push(0,0,0,30); chLathe(0,0,0,pl,6,6,jade);
      for(int i=0;i<3;i++){ float y=0.22f+i*0.17f; PR g[3]={{y-0.01f,0.122f,0.122f,0,0},{y,0.13f,0.13f,0,0},{y+0.01f,0.122f,0.122f,0,0}}; chLathe(0,0,0,g,3,6,gold); }
      for(int f=0;f<6;f++){ float a=f*PI/3; for(int k=0;k<3;k++) Box(cosf(a)*0.108f,0.28f+k*0.05f+((f+k)%2)*0.02f,sinf(a)*0.108f,0.012f,0.022f,0.012f,CH_JGLOW,K_EMIT); }  // carved script
      Pop();
      rlPushMatrix(); rlTranslatef(0,0.66f,0); Rot(sinf(TT*0.7f)*25,0,1,0);
      PR hd[6]={{0,0.15f,0.15f,0,0},{0.02f,0.17f,0.17f,0,0},{0.16f,0.16f,0.16f,0,0},{0.2f,0.12f,0.12f,0,0},{0.22f,0.04f,0.04f,0,0},{0.23f,0,0,0,0}};
      Push(0,0,0,30); chLathe(0,0,0,hd,6,6,jd); Pop();
      chEll(0,0.1f,0.12f,0.09f,0.07f,0.05f,4,12,gold);                                                  // eyelid frame
      chEll(0,0.1f,0.135f,0.075f,0.055f,0.04f,4,12,mar);                                                // eyeball
      float ex=sinf(TT*1.3f)*0.02f, ey=sinf(TT*0.9f)*0.008f;
      chEll(ex,0.1f+ey,0.168f,0.032f,0.032f,0.01f,3,10,{255,190,70,255},K_EMIT);                        // iris
      chEll(ex,0.1f+ey,0.176f,0.007f,0.024f,0.004f,2,6,{20,10,10,255});                                  // slit pupil
      chEll(0,0.155f,0.12f,0.09f,0.014f,0.04f,2,10,gold);                                                // brow
      for(int i=-1;i<=1;i++) chHorn(i*0.06f,0.22f,0,0.022f,0.1f-abs(i)*0.03f,i*0.03f,0,jade,K_SOLID,4);  // finials
      chEll(0,0.4f+sinf(TT*2)*0.02f,0,0.03f,0.03f,0.03f,3,8,CH_JGLOW,K_EMIT);                          // floating orb
      rlPopMatrix(); } break;
    case E_AUTOTURRET: { // the player's deployable auto-turret (unchanged machine look)
      Color c={88,118,168,255}, cd={62,80,116,255}, lt={80,200,255,255};
      for(int i=0;i<3;i++){ float a=(i*120.f+30)*DEG2RAD; Vector3 P[3]={cv(0,0.12f,0),cv(sinf(a)*0.2f,0.1f,cosf(a)*0.2f),cv(sinf(a)*0.29f,0.02f,cosf(a)*0.29f)}; float R[3]={0.05f,0.04f,0.035f};
        chTube(P,R,3,8,cd); chEll(P[2].x,0.02f,P[2].z,0.06f,0.025f,0.06f,3,10,Dk(cd,0.85f)); }
      PR bs[6]={{0.02f,0,0,0,0},{0.04f,0.16f,0.16f,0,0},{0.1f,0.2f,0.2f,0,0},{0.17f,0.17f,0.17f,0,0},{0.22f,0.1f,0.1f,0,0},{0.24f,0,0,0,0}};
      chLathe(0,0,0,bs,6,16,c);
      Cyl(0,0.2f,0,0.085f,0.095f,0.17f,6,cd);
      rlPushMatrix(); rlTranslatef(0,0.36f,0); Rot(sinf(TT*1.3f)*25,0,1,0);
      PR hd[7]={{-0.01f,0,0,0,0},{0.0f,0.16f,0.17f,0,0},{0.05f,0.2f,0.21f,0,0},{0.12f,0.2f,0.2f,0,0},{0.19f,0.15f,0.15f,-0.01f,0},{0.23f,0.08f,0.08f,-0.01f,0},{0.24f,0,0,-0.01f,0}};
      chLathe(0,0,0,hd,7,16,c);
      Box(0,0.12f,-0.19f,0.2f,0.14f,0.1f,cd);
      for(int s=-1;s<=1;s+=2){ chRodZ(s*0.075f,0.1f,0.14f,0.045f,0.04f,0.1f,10,cd);
        chRodZ(s*0.075f,0.1f,0.24f,0.022f,0.02f,0.16f,8,{56,58,66,255});
        for(int i=0;i<2;i++) Cyl(s*0.075f,0.1f,0.29f+i*0.05f,0.026f,0.026f,0.012f,5,Dk(cd,0.8f));
        chEll(s*0.075f,0.1f,0.405f,0.012f,0.012f,0.004f,2,6,{30,30,34,255}); }
      chEll(0,0.165f,0.17f,0.05f,0.022f,0.025f,3,10,{40,42,50,255}); chEll(0,0.165f,0.185f,0.036f,0.012f,0.015f,3,10,lt,K_EMIT);
      chEll(0,0.25f,0.02f,0.03f,0.03f,0.03f,3,8,fmodf(TT,1.f)<0.5f?lt:Dk(lt,0.4f),K_EMIT);
      rlPopMatrix(); } break;
    case E_WARDEN: { // Jade Golem: riot construct of jade and marble with gold seams and glowing script
      Color jade=CH_JADE, jd=CH_JADED, mar=CH_MARBLE, gold=CH_GOLD, gw=CH_JGLOW;
      float cw= mv? cosf(walk):0, bob= mv? fabsf(cw)*0.03f:0, hip=0.5f+bob;
      for(int s=-1;s<=1;s+=2){ float t=sw*s*18.f, ke=14.f*std::max(0.f,s*cw);
        rlPushMatrix(); rlTranslatef(s*0.17f,hip,0);
        chEll(0,0,0,0.1f,0.09f,0.1f,5,10,mar);                                                          // hip ball
        Rot(t-ke*0.5f,1,0,0); chLimbS(0.22f,0.11f,0.09f,8,jade,0.1f);
        for(int k=0;k<2;k++) chEll(s*0.02f,-0.06f-k*0.08f,0.09f,0.006f,0.03f,0.004f,2,4,gw,K_EMIT);    // script on the thigh
        rlTranslatef(0,-0.22f,0); chEll(0,0,0.02f,0.09f,0.08f,0.09f,4,10,mar);                        // knee
        Rot(ke,1,0,0); chLimbS(0.2f,0.095f,0.1f,8,jd,0.05f);
        rlTranslatef(0,-0.2f,0); Rot(-t-ke*0.5f,1,0,0);
        chEll(0,-hip+0.42f+0.05f,0.03f,0.12f,0.06f,0.15f,4,10,mar);                                     // block foot
        chEll(0,-hip+0.42f+0.08f,0.03f,0.11f,0.012f,0.14f,2,10,gold);
        rlPopMatrix(); }
      rlPushMatrix(); rlTranslatef(0,bob,0); Rot(sw*2.f,0,0,1);
      PR pv[4]={{0.42f,0.18f,0.15f,0,0},{0.5f,0.22f,0.18f,0,0},{0.58f,0.2f,0.17f,0,0},{0.62f,0.16f,0.14f,0,0}}; chLathe(0,0,0,pv,4,12,mar);   // pelvis
      PR bd[8]={{0.56f,0.16f,0.14f,0,0},{0.62f,0.24f,0.2f,0,0},{0.75f,0.33f,0.27f,0.01f,0},{0.88f,0.37f,0.29f,0.02f,0},{0.98f,0.34f,0.27f,0.01f,0},{1.04f,0.24f,0.2f,0,0},{1.07f,0.12f,0.1f,0,0},{1.08f,0,0,0,0}};
      chLathe(0,0,0,bd,8,16,jade);                                                                      // barrel chest
      chEll(0,0.84f,0.2f,0.22f,0.16f,0.1f,4,12,mar);                                                    // marble breastplate
      for(int i=0;i<3;i++){ float y=0.72f+i*0.11f; PR g[3]={{y-0.006f,0.33f+i*0.02f,0.27f,0.012f,0},{y,0.345f+i*0.02f,0.285f,0.012f,0},{y+0.006f,0.33f+i*0.02f,0.27f,0.012f,0}}; if(i!=1) chLathe(0,0,0,g,3,16,gold); }
      for(int r=0;r<3;r++) for(int c2=0;c2<4;c2++) Box(-0.09f+c2*0.06f,0.8f+r*0.05f,0.3f,0.03f,0.012f,0.01f,(r+c2)%3?gw:Dk(gw,0.6f),K_EMIT);   // script tablet
      chEll(0,1.06f,0.07f,0.11f,0.09f,0.1f,5,12,jd);                                                    // sunken head
      chEll(0,1.07f,0.14f,0.08f,0.06f,0.05f,4,12,mar);
      chEll(0,1.075f,0.185f,0.06f,0.009f,0.012f,2,10,gw,K_EMIT);                                         // eye slit
      chHorn(0,1.14f,0.06f,0.03f,0.08f,0,-0.06f,gold,K_SOLID,4);
      for(int s=-1;s<=1;s+=2){ float a= -10+sw*s*20.f;
        Push(s*0.42f,0.95f,0.0f);
        PR pd[5]={{-0.06f,0.17f,0.17f,0,0},{-0.04f,0.19f,0.19f,0,0},{0.03f,0.17f,0.17f,0,0},{0.1f,0.1f,0.1f,0,0},{0.13f,0,0,0,0}}; chLathe(0,0,0,pd,5,12,mar);   // pauldron
        PR pr[3]={{-0.065f,0.172f,0.172f,0,0},{-0.055f,0.192f,0.192f,0,0},{-0.045f,0.19f,0.19f,0,0}}; chLathe(0,0,0,pr,3,12,gold);
        Rot(a,1,0,0); Rot(s*8.f,0,0,1);
        chLimbS(0.24f,0.09f,0.08f,8,jade,0.1f); rlTranslatef(0,-0.24f,0); chEll(0,0,0,0.08f,0.08f,0.08f,4,8,mar);
        Rot(-24,1,0,0); chLimbS(0.22f,0.09f,0.1f,8,jd,0.1f);
        PR gr[3]={{-0.12f,0.105f,0.105f,0,0},{-0.11f,0.112f,0.112f,0,0},{-0.1f,0.105f,0.105f,0,0}}; chLathe(0,0,0,gr,3,10,gold);
        rlTranslatef(0,-0.27f,0); chEll(0,0,0.01f,0.12f,0.11f,0.12f,5,10,mar);                        // huge fist
        if(s==-1){ float o=0.04f+0.008f*sinf(TT*6); chEll(0,-0.02f,0.12f,o,o,o,3,8,gw,K_EMIT); }      // ward-cannon orb
        else for(int k=-1;k<=1;k++) chEll(k*0.05f,0.02f,0.11f,0.03f,0.025f,0.02f,2,6,Dk(mar,0.9f));
        Pop(); }
      rlPopMatrix(); } break;
    case E_PRIME: chKeonagma(walk); break;
    case E_DECOY: { // Decoy Lantern: a red paper lantern on a tripod pole, flickering
      Color cd={64,56,52,255}; float fl=0.75f+0.25f*sinf(TT*11)*sinf(TT*7);
      for(int i=0;i<3;i++){ float a=(i*120.f)*DEG2RAD; Vector3 P[2]={cv(0,0.12f,0),cv(sinf(a)*0.12f,0.0f,cosf(a)*0.12f)}; float R[2]={0.016f,0.01f}; chTube(P,R,2,6,cd); }
      Push(0,0.42f,0); Limb(0.36f,0.012f,0.014f,5,cd); Pop();                                           // pole
      Push(0.0f,0.42f,0); Rot(sinf(TT*2)*6,0,0,1);
      Cyl(0,-0.04f,0,0.004f,0.004f,0.04f,4,cd);
      PR lp[7]={{-0.26f,0,0,0,0},{-0.255f,0.05f,0.05f,0,0},{-0.22f,0.09f,0.09f,0,0},{-0.15f,0.1f,0.1f,0,0},{-0.08f,0.09f,0.09f,0,0},{-0.045f,0.05f,0.05f,0,0},{-0.04f,0,0,0,0}};
      chLathe(0,0,0,lp,7,10,Mx({230,40,36,255},{255,170,90,255},fl*0.4f),K_EMIT);
      for(int k=0;k<3;k++){ float y=-0.2f+k*0.05f; PR r[3]={{y-0.004f,0.096f,0.096f,0,0},{y,0.102f,0.102f,0,0},{y+0.004f,0.096f,0.096f,0,0}}; chLathe(0,0,0,r,3,10,{90,20,20,255}); }
      Cyl(0,-0.05f,0,0.05f,0.05f,0.014f,8,{24,22,22,255}); Cyl(0,-0.27f,0,0.05f,0.05f,0.014f,8,{24,22,22,255});
      Cyl(0,-0.36f,0,0.006f,0.006f,0.09f,4,{220,180,60,255});                                         // tassel
      Pop();
      } break;
  }
}
