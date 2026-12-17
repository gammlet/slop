// VOIDHAUL - 3D character models, included by render3d.cpp (uses its primitives: Box, Cyl, Sph, Frust, Limb, Push/Pop/Rot, PASS, K_*)
// Late-90s low-poly look: every body part is a faceted n-sided frustum (flat shaded by the shader), chunky hands and boots,
// V-shaped torsos and slightly oversized heads built from stacked frustums. Local space: feet at y=0, facing +z,
// character's right side is -x.
static const Color CH_LEATHER{128,88,58,255}, CH_BUCKLE{214,180,84,255}, CH_CYB{122,138,166,255}, CH_CYBD{78,86,104,255},
  CH_CYGLOW{90,220,255,255}, CH_GUN{66,68,78,255}, CH_GUN2{104,108,122,255}, CH_IVORY{236,226,196,255}, CH_PINK{232,146,156,255},
  CH_WHITE{232,228,218,255}, CH_BLADE{196,204,220,255}, CH_MOUTH{88,30,34,255};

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

// ---------------------------------------------------------------- small builders
static Color chLift(Color c,int lo=64){ int mx=std::max((int)c.r,std::max((int)c.g,(int)c.b)); if(mx>=lo) return c;
  if(mx==0) return {(unsigned char)lo,(unsigned char)lo,(unsigned char)lo,c.a}; float k=(float)lo/mx; return {(unsigned char)(c.r*k),(unsigned char)(c.g*k),(unsigned char)(c.b*k),c.a}; }
static bool chBright(Color c){ return std::max((int)c.r,std::max((int)c.g,(int)c.b))>=120; }
// frustum lying along +z (base at z, length len); ry is the vertical half-extent
static void chFZ(float x,float y,float z,float rx,float ry,float rxT,float ryT,float len,int n,Color c,int k=K_SOLID){
  Push(x,y,z); Rot(90,1,0,0); Frust(0,0,0,rx,ry,rxT,ryT,len,n,c,k); Pop(); }
// 4-sided cone from base (x,y,z) with its tip displaced by (dx,h,dz)
static void chSpike(float x,float y,float z,float r,float h,float dx,float dz,Color c,int k=K_SOLID){ Frust(x,y,z,r,r,0,0,h,4,c,k,dx,dz); }
// cone hanging down: tip at (x,y,z), base ring sits h above, shifted by (bx,bz)
static void chFang(float x,float y,float z,float r,float h,float bx,float bz,Color c,int k=K_SOLID){ Frust(x,y,z,0,0,r,r,h,4,c,k,bx,bz); }
// cone pointing radially out of a body around the y axis
static void chSpikeOut(float y,float yawDeg,float tilt,float R,float r,float h,Color c,int k=K_SOLID){
  Push(0,y,0,yawDeg); Rot(tilt,1,0,0); Frust(0,R,0,r,r,0,0,h,4,c,k); Pop(); }
// flat diamond facing +z
static void chDiamond(float x,float y,float z,float s,float d,Color c,int k){ Push(x,y,z); Rot(45,0,0,1); Box(0,0,0,s,s,d,c,k); Pop(); }

// head shell from stacked 8-sided frustums: chin -> jaw -> cheeks -> cranium -> crown. Face plane at z~0.078, top at ~0.21.
static void chHeadShell(Color sk,float jaw,float crown,bool skipJaw=false){
  Color skd=Dk(sk,0.9f);
  if(!skipJaw) Frust(0,0,0.022f, 0.046f*jaw,0.04f, 0.078f*jaw,0.074f, 0.06f,8,skd,K_SOLID,0,-0.01f);
  Frust(0,0.06f,0.012f, 0.078f*jaw,0.074f, 0.088f,0.085f, 0.065f,8,sk,K_SOLID,0,-0.012f);
  Frust(0,0.125f,0, 0.088f,0.085f, 0.07f*crown,0.07f*crown, 0.06f,8,sk);
  Frust(0,0.185f,0, 0.07f*crown,0.07f*crown, 0,0, 0.025f,8,sk);
}
static void chCyLens(float x,float y,float z){ chFZ(x,y,z,0.026f,0.026f,0.022f,0.022f,0.024f,6,{64,66,76,255});
  chFZ(x,y,z+0.022f,0.016f,0.016f,0.012f,0.012f,0.006f,6,{255,50,40,255},K_EMIT); }
static void chEyes(const Hum& d,bool emit,float y=0.098f,float spread=0.031f,float sz=1){
  for(int s=-1;s<=1;s+=2){
    if(s==1&&d.cyEye){ chCyLens(s*spread,y,0.064f); continue; }
    if(emit){ Box(s*spread,y,0.077f,0.026f*sz,0.014f*sz,0.012f,d.eye,K_EMIT); continue; }
    Box(s*spread,y,0.075f,0.027f*sz,0.018f*sz,0.012f,CH_WHITE);
    Box(s*spread-s*0.002f,y-0.001f,0.0815f,0.012f*sz,0.016f*sz,0.004f,d.eye);
  }
}
static void chBrows(Color c,float y=0.118f,float tilt=10,float w=0.034f,float th=0.01f){
  for(int s=-1;s<=1;s+=2){ Push(s*0.032f,y,0.079f); Rot(-s*tilt,0,0,1); Box(0,0,0,w,th,0.012f,c); Pop(); } }
static void chNose(Color sk,float sz=1){ Frust(0,0.07f,0.078f, 0.013f*sz,0.013f*sz, 0.007f*sz,0.004f, 0.04f,4,Dk(sk,0.9f),K_SOLID,0,-0.008f); }
static void chMouth(Color sk,float w=0.03f){ Box(0,0.047f,0.073f,w,0.007f,0.01f,Dk(sk,0.55f)); }

// chunky rifle, origin at the grip, pointing +z
static void chRifle(Color light){
  Box(0,-0.035f,-0.005f,0.026f,0.065f,0.032f,CH_GUN);                                  // grip
  chFZ(0,0.012f,-0.1f, 0.028f,0.036f, 0.028f,0.036f, 0.26f,4,CH_GUN2);                  // receiver
  chFZ(0,0.012f,0.16f, 0.022f,0.026f, 0.018f,0.02f, 0.1f,6,CH_GUN);                     // handguard
  chFZ(0,0.022f,0.26f, 0.012f,0.012f, 0.01f,0.01f, 0.1f,6,CH_GUN);                      // barrel
  Box(0,-0.04f,0.08f,0.024f,0.075f,0.034f,CH_GUN);                                     // magazine
  Box(0,0.045f,0.02f,0.016f,0.024f,0.09f,CH_GUN);                                      // sight
  chFZ(0,-0.002f,-0.22f, 0.022f,0.044f, 0.02f,0.028f, 0.12f,4,CH_GUN2);                 // stock
  Box(0.024f,0.016f,0.04f,0.006f,0.012f,0.05f,light,K_EMIT);                           // charge light
}

// ---------------------------------------------------------------- heads
static void chHumanHair(const Hum& d){
  Color h=d.hair; int style=((d.var*7)+(d.var/3))%3;
  Frust(0,0.12f,-0.012f, 0.094f,0.094f, 0.074f,0.074f, 0.075f,8,h);           // cap
  Frust(0,0.03f,-0.035f, 0.072f,0.05f, 0.092f,0.065f, 0.1f,8,h);              // back of the head
  if(style==0){ // spiky
    chSpike(0,0.17f,0.02f,0.036f,0.1f,0,0.02f,h); chSpike(0.045f,0.16f,0.0f,0.034f,0.09f,0.05f,-0.02f,h); chSpike(-0.045f,0.16f,0.0f,0.034f,0.09f,-0.05f,-0.02f,h);
    chSpike(0.03f,0.16f,-0.05f,0.036f,0.09f,0.03f,-0.08f,h); chSpike(-0.03f,0.16f,-0.05f,0.036f,0.09f,-0.03f,-0.08f,h); chSpike(0,0.1f,-0.07f,0.04f,0.06f,0,-0.11f,h);
    chFang(0.03f,0.11f,0.095f,0.026f,0.07f,-0.01f,-0.04f,h); chFang(-0.035f,0.115f,0.092f,0.024f,0.065f,0.01f,-0.04f,h); chFang(0.065f,0.1f,0.07f,0.022f,0.07f,-0.02f,-0.03f,h);
  } else if(style==1){ // swept back
    for(int i=-1;i<=1;i++) chSpike(i*0.045f,0.15f,0.03f,0.04f,0.05f,i*0.02f,-0.15f,h);
    chSpike(0,0.12f,-0.04f,0.045f,0.05f,0,-0.13f,h); chFang(-0.05f,0.1f,0.088f,0.024f,0.06f,0.01f,-0.04f,h);
  } else { // short crop with sideburns
    for(int i=0;i<4;i++) chSpike(-0.045f+i*0.03f,0.175f,0.02f-(i%2)*0.03f,0.028f,0.045f,0,-0.02f,h);
    for(int s=-1;s<=1;s+=2) Box(s*0.084f,0.085f,0.01f,0.012f,0.06f,0.03f,h);
  }
}

static void chHead(const Hum& d,bool moving){
  const Color sk=d.skin, hr=d.hair;
  switch(d.shape){
    default: case 0: // Driftborn
      chHeadShell(sk,1,1); chEyes(d,false); chBrows(Dk(hr,0.85f)); chNose(sk); chMouth(sk); chHumanHair(d);
      for(int s=-1;s<=1;s+=2) Frust(s*0.088f,0.07f,-0.005f,0.012f,0.018f,0.01f,0.014f,0.04f,4,Dk(sk,0.9f)); // ears
      break;
    case 1: { // Kharn: mining helmet + lamp, pointed beard
      chHeadShell(sk,1.08f,1); chEyes(d,false,0.098f,0.031f,0.9f); chBrows(hr,0.116f,6,0.04f,0.016f); chNose(sk,1.3f);
      Frust(0,-0.12f,0.05f, 0,0, 0.088f,0.062f, 0.17f,6,hr,K_SOLID,0,-0.025f);        // beard
      Box(0,0.062f,0.083f,0.075f,0.018f,0.02f,hr);                                     // moustache
      Color hel={200,164,66,255};
      Frust(0,0.115f,0, 0.104f,0.1f, 0.104f,0.1f, 0.018f,8,Dk(hel,0.75f));              // brim
      Frust(0,0.133f,0, 0.098f,0.095f, 0.074f,0.072f, 0.05f,8,hel);                    // dome
      Frust(0,0.183f,0, 0.074f,0.072f, 0,0, 0.035f,8,hel);
      Box(0,0.19f,0,0.016f,0.02f,0.17f,Dk(hel,0.8f));                                  // ridge
      chFZ(0,0.15f,0.08f, 0.028f,0.028f, 0.032f,0.032f, 0.028f,6,{72,74,84,255});         // lamp housing
      chFZ(0,0.15f,0.108f, 0.024f,0.024f, 0.024f,0.024f, 0.006f,6,{255,232,150,255},K_EMIT);
      } break;
    case 2: { // Skrit: snout, round ears, beady eyes
      Push(0,0,0,0,0.9f,0.9f,0.9f);
      chHeadShell(sk,0.9f,0.95f);
      for(int s=-1;s<=1;s+=2){ Box(s*0.036f,0.112f,0.07f,0.024f,0.022f,0.014f,chLift(d.eye,30)); Box(s*0.04f,0.118f,0.078f,0.007f,0.007f,0.004f,CH_WHITE); }
      if(d.cyEye) chCyLens(0.036f,0.112f,0.064f);
      chFZ(0,0.07f,0.05f, 0.05f,0.042f, 0.018f,0.016f, 0.1f,6,sk);                     // snout
      chFZ(0,0.072f,0.146f, 0.02f,0.018f, 0.012f,0.01f, 0.018f,5,CH_PINK);              // nose
      for(int s=-1;s<=1;s+=2){ Box(s*0.008f,0.045f,0.128f,0.012f,0.022f,0.006f,CH_IVORY);
        Push(s*0.03f,0.07f,0.12f,s*20); Box(s*0.05f,0,0,0.1f,0.003f,0.003f,{220,214,200,255}); Pop();
        Push(s*0.075f,0.2f,-0.01f); Rot(s*-18,0,0,1); Rot(90,1,0,0);
        Frust(0,-0.008f,0, 0.056f,0.052f, 0.056f,0.052f, 0.016f,8,hr); Frust(0,0.006f,0, 0.036f,0.033f, 0.036f,0.033f, 0.006f,8,CH_PINK); Pop(); }
      chSpike(0,0.19f,0.01f,0.026f,0.05f,0,-0.03f,Dk(hr,0.85f));
      Pop(); } break;
    case 3: { // Vel'Sari: long hair down the back, forehead mark, swept ears
      chHeadShell(sk,0.9f,1.02f); chEyes(d,true); chBrows(Dk(hr,0.8f),0.12f,14,0.03f,0.007f); chNose(sk,0.8f); chMouth(sk,0.024f);
      Frust(0,0.12f,-0.014f, 0.094f,0.094f, 0.07f,0.07f, 0.085f,8,hr);                  // cap
      Frust(0,-0.36f,-0.108f, 0.07f,0.025f, 0.094f,0.062f, 0.52f,6,hr,K_SOLID,0,0.03f);                  // long hair
      for(int s=-1;s<=1;s+=2){ Frust(s*0.08f,-0.1f,0.01f, 0.012f,0.012f, 0.03f,0.028f, 0.24f,5,hr);
        Frust(s*0.085f,0.095f,-0.01f, 0.018f,0.012f, 0,0, 0.08f,4,sk,K_SOLID,s*0.035f,-0.05f);
        Box(s*0.058f,0.075f,0.068f,0.006f,0.03f,0.006f,d.glow,K_EMIT); }
      chDiamond(0,0.148f,0.08f,0.022f,0.01f,d.glow,K_EMIT);
      chSpike(0.03f,0.2f,0.02f,0.03f,0.04f,0.02f,-0.05f,hr);
      } break;
    case 4: { // Chassis: angular head, visor bar, antenna
      Color dk=Dk(sk,0.62f); Color vis= chBright(d.eye)? d.eye : chBright(d.glow)? d.glow : Color{90,220,255,255};
      Frust(0,0,0.01f, 0.06f,0.055f, 0.08f,0.075f, 0.07f,4,Dk(sk,0.85f));
      Frust(0,0.07f,0.005f, 0.085f,0.08f, 0.085f,0.08f, 0.07f,4,sk);
      Frust(0,0.14f,0.0f, 0.085f,0.08f, 0.058f,0.052f, 0.05f,4,sk);
      Box(0,0.105f,0.064f,0.11f,0.034f,0.012f,{40,42,50,255});
      Box(0,0.105f,0.068f,0.096f,0.018f,0.008f,vis,K_EMIT);
      if(d.cyEye) chFZ(0.032f,0.105f,0.07f,0.016f,0.016f,0.012f,0.012f,0.01f,6,{255,50,40,255},K_EMIT);
      for(int i=-1;i<=1;i++) Box(i*0.018f,0.04f,0.064f,0.01f,0.026f,0.008f,dk);       // grille
      for(int s=-1;s<=1;s+=2) Box(s*0.064f,0.1f,0,0.02f,0.05f,0.05f,dk);              // ear bolts
      Frust(0.035f,0.18f,-0.01f, 0.008f,0.008f, 0.004f,0.004f, 0.11f,4,{130,134,146,255});
      Box(0.035f,0.295f,-0.01f,0.022f,0.022f,0.022f,fmodf(TT,1.1f)<0.3f?Color{255,80,60,255}:Color{110,40,36,255},K_EMIT);
      } break;
    case 5: { // Gorvak: heavy jaw, tusks, crest
      Push(0,0,0,0,1.08f,1.08f,1.08f);
      chHeadShell(sk,1.28f,0.95f); chEyes(d,false,0.1f,0.03f,0.8f); chNose(sk,1.4f); chMouth(sk,0.05f);
      Box(0,0.118f,0.076f,0.13f,0.024f,0.03f,Dk(sk,0.82f));                              // brow ridge
      for(int s=-1;s<=1;s+=2){ chSpike(s*0.045f,0.04f,0.078f,0.013f,0.06f,s*0.012f,0.008f,CH_IVORY);
        Frust(s*0.09f,0.08f,-0.01f,0.016f,0.014f,0,0,0.05f,4,sk,K_SOLID,s*0.04f,-0.01f); }
      Frust(0,0.16f,-0.01f, 0.014f,0.09f, 0,0.04f, 0.09f,4,hr,K_SOLID,0,-0.035f);       // crest fin
      chSpike(0,0.13f,-0.08f,0.02f,0.06f,0,-0.04f,hr);
      Pop(); } break;
    case 6: { // Reaver: mohawk, dark mask, glowing goggles
      chHeadShell(sk,1,0.96f); chBrows(Dk(sk,0.7f),0.122f);
      Color mk={74,70,76,255};
      Frust(0,-0.006f,0.024f, 0.052f,0.046f, 0.086f,0.082f, 0.088f,8,mk,K_SOLID,0,-0.014f);   // mask
      for(int s=-1;s<=1;s+=2) chFZ(s*0.04f,0.035f,0.066f,0.02f,0.02f,0.018f,0.018f,0.034f,6,{100,96,94,255}); // filters
      Frust(0,0.086f,0.004f, 0.092f,0.088f, 0.092f,0.088f, 0.028f,8,{62,58,60,255});    // goggle band
      for(int s=-1;s<=1;s+=2){
        if(s==1&&d.cyEye){ chCyLens(s*0.032f,0.1f,0.07f); continue; }
        chFZ(s*0.032f,0.1f,0.076f,0.022f,0.019f,0.02f,0.017f,0.012f,6,{50,48,52,255});
        chFZ(s*0.032f,0.1f,0.088f,0.016f,0.013f,0.016f,0.013f,0.004f,6,d.glow,K_EMIT); }
      for(int i=0;i<6;i++){ float z=0.05f-i*0.03f; float hh=0.06f+0.04f*sinf(0.4f+i*0.55f); chSpike(0,0.188f-fabsf(z+0.025f)*0.45f,z,0.024f,hh,0,-0.03f,hr); }
      } break;
    case 7: { // Husk: hunched, open jaw, pustules
      chHeadShell(sk,1,0.98f,true); chEyes(d,true,0.1f,0.032f,0.85f); chNose(sk,0.8f);
      Box(0,0.058f,0.03f,0.1f,0.03f,0.08f,CH_MOUTH);                                     // throat
      Push(0,0.065f,-0.02f); Rot(24+sinf(TT*5)*5,1,0,0);
      Frust(0,-0.065f,0.042f, 0.046f,0.04f, 0.078f,0.074f, 0.06f,8,Dk(sk,0.85f),K_SOLID,0,-0.01f);
      for(int i=-1;i<=1;i++) chSpike(i*0.025f,-0.006f,0.082f,0.007f,0.018f,0,0,CH_IVORY);
      Pop();
      for(int i=-1;i<=1;i+=2) chFang(i*0.022f,0.045f,0.075f,0.007f,0.018f,0,0,CH_IVORY);
      Frust(-0.03f,0.14f,-0.03f,0.06f,0.06f,0.03f,0.03f,0.07f,6,hr);                      // patchy hair
      Sph(0.07f,0.12f,0.04f,0.022f,2,5,d.glow,K_EMIT); Sph(-0.05f,0.18f,-0.03f,0.018f,2,5,d.glow,K_EMIT);
      } break;
    case 8: { // Stalker: long skull, slit eyes, bone spines
      Push(0,0,0,0,0.9f,1.35f,1.08f);
      chHeadShell(sk,0.82f,0.75f); chMouth(sk,0.05f);
      for(int s=-1;s<=1;s+=2){ if(s==1&&d.cyEye){ chCyLens(0.034f,0.1f,0.064f); continue; }
        Push(s*0.034f,0.1f,0.077f); Rot(s*-14,0,0,1); Box(0,0,0,0.036f,0.01f,0.01f,chBright(d.eye)?d.eye:d.glow,K_EMIT); Pop(); }
      for(int i=0;i<3;i++) chSpike(0,0.17f-i*0.04f,-0.05f-i*0.015f,0.02f,0.07f,0,-0.07f,Dk(sk,0.8f));
      Pop(); } break;
  }
}

// ---------------------------------------------------------------- humanoid
static void DrawHum(const Hum& din,float walk,float breathe,bool aim){
  Hum d=din; d.skin=chLift(d.skin); d.hair=chLift(d.hair); d.cloth=chLift(d.cloth); d.pants=chLift(d.pants); d.boots=chLift(d.boots,58); d.armor=chLift(d.armor);
  const int sh=d.shape; const float hs=d.hs, ws=d.ws;
  const bool armoured= sh==1||sh==4||sh==5||sh==6;
  const bool moving= fabsf(walk)>0.001f;
  const float sw= moving? sinf(walk):0, cw= moving? cosf(walk):0;
  const float bob= moving? fabsf(cw)*0.018f*hs : 0;
  const float by= breathe*0.008f*hs;
  const float hunch= d.hunch? 26.f : sh==8? 10.f : sh==5? 6.f : 0.f;
  const Color trim= Dk(d.cloth,0.72f);

  // ---- legs
  const float hipY=0.47f*hs+bob, thL=0.22f*hs, shL=0.2f*hs, ank=hipY-thL-shL;
  for(int s=-1;s<=1;s+=2){
    float th= -sw*s*28.f - (d.hunch?12.f:0.f);
    float kn= 6.f + 42.f*std::max(0.f,s*cw) + (d.hunch?18.f:0.f);
    rlPushMatrix(); rlTranslatef(s*0.075f*ws,hipY,0); Rot(th,1,0,0);
    Limb(thL,0.068f*ws,0.05f*ws,5,d.pants);
    if(sh==1||sh==6) Frust(s*0.05f*ws,-thL*0.55f,0.01f,0.022f,0.03f,0.022f,0.03f,0.05f,4,CH_LEATHER); // thigh pouch
    rlTranslatef(0,-thL,0);
    Frust(0,-0.03f,0.018f, 0.044f*ws,0.034f, 0.04f*ws,0.03f, 0.055f,4, armoured? d.armor : Dk(d.pants,0.82f));   // knee
    Rot(kn,1,0,0);
    if(d.cyLeg){ Limb(shL*0.5f,0.05f*ws,0.045f*ws,6,CH_CYB); rlPushMatrix(); rlTranslatef(0,-shL*0.5f,0);
      Frust(0,-0.012f,0,0.036f*ws,0.036f,0.036f*ws,0.036f,0.012f,6,CH_CYBD); Limb(shL*0.5f,0.045f*ws,0.04f*ws,6,CH_CYB); rlPopMatrix();
      Box(0,-0.03f,0.05f,0.03f,0.018f,0.012f,CH_CYGLOW,K_EMIT); }
    else Limb(shL,0.05f*ws,0.04f*ws,5,d.pants);
    rlTranslatef(0,-shL,0); Rot(-(th+kn),1,0,0);   // foot stays level with the floor
    Frust(0,-ank,0.0f, 0.052f*ws,0.058f, 0.046f*ws,0.05f, ank+0.03f*hs,5,d.boots);                  // boot shaft
    chFZ(0,-ank+0.027f,0.005f, 0.047f*ws,0.027f, 0.04f*ws,0.02f, 0.09f,4,Dk(d.boots,1.08f));           // toe
    Box(0,-ank+0.006f,0.03f,0.1f*ws,0.012f,0.17f,Dk(d.boots,0.62f));                                  // sole
    rlPopMatrix();
  }

  // ---- hips
  rlPushMatrix(); rlTranslatef(0,hipY,0);
  Frust(0,-0.06f*hs,0, 0.1f*ws,0.07f, 0.12f*ws,0.08f, 0.09f*hs,8,d.pants);
  Frust(0,0.022f*hs,0, 0.126f*ws,0.085f, 0.126f*ws,0.085f, 0.034f*hs,8,CH_LEATHER);                // belt
  Box(0,0.039f*hs,0.083f,0.042f,0.03f*hs,0.012f,CH_BUCKLE);
  if(sh==1||sh==6) for(int s=-1;s<=1;s+=2) Box(s*0.1f*ws,0.02f*hs,0.04f,0.04f,0.05f*hs,0.04f,CH_LEATHER); // pouches
  if(sh==3) Frust(0,-0.3f*hs,-0.012f, 0.15f*ws,0.11f, 0.124f*ws,0.086f, 0.33f*hs,8,trim);          // robe tails
  if(sh==2){ // segmented swaying tail
    rlPushMatrix(); rlTranslatef(0,-0.02f*hs,-0.07f*ws); Rot(62,1,0,0); float r=0.026f;
    for(int i=0;i<6;i++){ float swy=sinf(TT*2.2f-i*0.6f)*(6+i*2)+(moving? sinf(walk*2-i*0.5f)*10:0);
      Rot(swy,0,0,1); Limb(0.075f,r,r*0.82f,4,CH_PINK); rlTranslatef(0,-0.07f,0); Rot(10,1,0,0); r*=0.82f; }
    rlPopMatrix(); }

  // ---- upper body (pivots at the waist for hunching)
  rlTranslatef(0,0.056f*hs,0); Rot(hunch+(moving?3.f:0.f),1,0,0);
  const float chestTop=0.21f*hs+by, rzC=0.098f+breathe*0.004f;
  Frust(0,0,0, 0.105f*ws,0.075f, 0.13f*ws,0.085f, 0.08f*hs,8, sh==4? Dk(d.skin,0.7f) : d.cloth);  // waist
  Frust(0,0.08f*hs,0, 0.13f*ws,0.085f, 0.178f*ws,rzC, chestTop-0.08f*hs,8,d.cloth);              // chest (V)
  Frust(0,chestTop,0, 0.178f*ws,rzC, 0.09f*ws,0.072f, 0.04f*hs,8,trim);                          // shoulder yoke
  const float neckL= sh==3? 0.075f*hs : sh==1||sh==5? 0.035f*hs : 0.06f*hs, neckY=chestTop+0.03f*hs;
  Frust(0,neckY,0.005f, 0.042f*ws,0.04f, 0.036f,0.034f, neckL+0.01f,5,sh==4?Dk(d.skin,0.7f):d.skin); // neck
  // clothing detail
  const float fz=0.086f+(rzC-0.098f);
  if(sh==1||sh==6){ for(int s=-1;s<=1;s+=2){ Push(s*0.075f*ws,0.15f*hs+by,fz*0.95f); Rot(s*-8,0,0,1); Box(0,0,0,0.03f,0.15f*hs,0.014f,CH_LEATHER); Pop(); } }
  else if(sh!=8){ Push(0,0.15f*hs+by,fz*0.92f); Rot(34,0,0,1); Box(0,0,0,0.034f,0.27f*hs*ws,0.014f,CH_LEATHER); Pop();
    Box(-0.05f*ws,0.17f*hs+by,fz+0.004f,0.026f,0.03f,0.012f,CH_BUCKLE); }
  if(sh==3){ Frust(0,chestTop+0.01f,0, 0.09f*ws,0.074f, 0.07f,0.064f, 0.055f*hs,8,trim); Box(0,0.13f*hs+by,fz+0.002f,0.012f,0.13f*hs,0.006f,d.glow,K_EMIT); }
  if(sh==4){ Box(0,0.15f*hs+by,fz,0.12f*ws,0.1f*hs,0.016f,Dk(d.skin,0.9f)); for(int i=0;i<3;i++) Box(0,0.12f*hs+by+i*0.025f,fz+0.009f,0.08f,0.008f,0.004f,d.glow,K_EMIT); }
  if(sh==5) Frust(0,0.1f*hs,0.01f, 0.14f*ws,0.09f, 0.17f*ws,0.1f, 0.1f*hs,6,d.armor);             // chest plate
  if(sh==8) for(int i=0;i<3;i++) Box(0,0.1f*hs+i*0.035f*hs,fz-0.004f,0.16f*ws,0.012f,0.012f,Dk(d.skin,0.75f)); // ribs
  if(sh==7){ Sph(0.09f*ws,0.17f*hs,-0.07f,0.03f,2,5,d.glow,K_EMIT); Sph(-0.06f*ws,0.12f*hs,-0.085f,0.026f,2,5,d.glow,K_EMIT); Sph(0.13f*ws,chestTop+0.02f,0.0f,0.024f,2,5,d.glow,K_EMIT); }
  if(d.cyCore){ Color pc=Mx({150,20,30,255},{255,110,110,255},0.5f+0.5f*sinf(TT*4.f));
    chDiamond(0,0.15f*hs+by,fz+0.006f,0.06f,0.014f,{70,74,86,255},K_SOLID); chDiamond(0,0.15f*hs+by,fz+0.012f,0.04f,0.012f,pc,K_EMIT); }
  if(armoured) for(int s=-1;s<=1;s+=2){
    Frust(s*0.185f*ws,chestTop-0.035f*hs,0, 0.075f*ws,0.08f, 0.045f*ws,0.052f, 0.06f*hs,5,d.armor);
    if(sh==6) chSpike(s*0.2f*ws,chestTop+0.02f*hs,0,0.018f,0.07f,s*0.03f,0,CH_IVORY); }

  // ---- arms
  const float armK= sh==8? 1.45f:1.f, uaL=0.17f*hs*armK, faL=0.15f*hs*armK;
  const Color upperC= (sh==2||sh==4||sh==5||sh==7||sh==8)? d.skin : d.cloth;
  const Color foreC= (sh==1)? trim : d.skin;
  const Color handC= sh==4? Dk(d.skin,0.8f) : (sh==1||sh==5||sh==6)? Mx(d.boots,CH_LEATHER,0.5f) : d.skin;
  for(int s=-1;s<=1;s+=2){
    bool gunArm= aim&&d.gun&&s==-1, offArm= aim&&d.gun&&s==1, cy= d.cyArm&&s==-1;
    float a= sw*s*30.f + breathe*2.f, el= -14.f-(moving?8.f:0.f), roll= s*(6.f+(ws-1)*18.f+breathe*1.5f);
    if(d.hunch){ a-= hunch*0.9f+18.f; el=-20; }
    if(sh==8) a-= hunch;
    if(d.blades) el=-32;
    if(gunArm){ a=-78; el=-8; roll=-s*6.f; }
    if(offArm){ a=-58; el=-38; roll=-s*26.f; }
    rlPushMatrix(); rlTranslatef(s*0.185f*ws,chestTop-0.012f*hs,0); Rot(a,1,0,0); Rot(roll,0,0,1);
    Frust(0,-0.035f,0,0.05f*ws,0.05f,0.05f*ws,0.05f,0.05f,5, cy? CH_CYBD : upperC);              // shoulder ball
    if(cy){ Limb(uaL*0.55f,0.046f*ws,0.042f*ws,6,CH_CYB); Frust(0,-uaL*0.62f,0,0.036f,0.036f,0.036f,0.036f,0.03f,6,CH_CYBD);
      Frust(0,-uaL,0,0.04f*ws,0.04f,0.042f*ws,0.042f,uaL*0.38f,6,CH_CYB); }
    else Limb(uaL,0.048f*ws,0.04f*ws,5,upperC);
    rlTranslatef(0,-uaL,0);
    if(cy) Frust(0,-0.012f,0,0.046f,0.046f,0.046f,0.046f,0.024f,6,CH_CYGLOW,K_EMIT);
    Rot(el,1,0,0);
    if(cy){ Limb(faL,0.04f*ws,0.034f*ws,6,CH_CYB); Frust(0,-faL*0.55f,0,0.04f,0.04f,0.04f,0.04f,0.018f,6,CH_CYBD); }
    else { Limb(faL,0.04f*ws,0.032f*ws,5,foreC);
      if(armoured||sh==6) Frust(0,-faL*0.92f,0,0.041f*ws,0.038f,0.046f*ws,0.043f,faL*0.5f,5,d.armor);
      if(sh==3) Frust(0,-faL*0.6f,0,0.036f*ws,0.034f,0.036f*ws,0.034f,0.014f,5,d.glow,K_EMIT); }
    if(d.blades){ Frust(s*0.042f*ws,-faL*0.4f-0.42f,0.0f, 0,0, 0.008f,0.034f, 0.42f,4,CH_BLADE);
      Frust(s*0.042f*ws,-faL*0.4f-0.4f,0.03f, 0,0, 0.004f,0.006f, 0.38f,4,chBright(d.eye)?d.eye:d.glow,K_EMIT); }
    rlTranslatef(0,-faL,0);
    Color hc= cy? CH_CYBD : handC;
    Frust(0,-0.075f,0.004f, 0.033f*ws,0.03f, 0.036f*ws,0.032f, 0.075f,5,hc);                     // mitt
    Box(-s*0.03f*ws,-0.03f,0.02f,0.022f,0.04f,0.022f,hc);                                         // thumb
    if(cy) for(int i=-1;i<=1;i++) chFang(i*0.02f,-0.13f,0.01f,0.009f,0.055f,0,0,{60,64,76,255});  // claw
    else if(sh==8||sh==7) for(int i=-1;i<=1;i++) chFang(i*0.02f,-0.12f,0.01f,0.008f,0.045f,0,0,Dk(CH_IVORY,0.85f));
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
      for(int s=-1;s<=1;s+=2){ rlPushMatrix(); rlTranslatef(s*0.16f,0.2f,0); Rot(sw*s*25,1,0,0); Limb(0.14f,0.09f,0.07f,5,cd); Frust(0,-0.2f,0.03f,0.09f,0.11f,0.07f,0.08f,0.07f,5,cd); rlPopMatrix(); }
      Frust(0,0.12f,0, 0.22f,0.2f, 0.4f*p,0.37f*p, 0.25f,7,c);
      Frust(0,0.37f,0, 0.4f*p,0.37f*p, 0.42f*p,0.39f*p, 0.18f,7,Dk(c,1.06f));
      Frust(0,0.55f,0, 0.42f*p,0.39f*p, 0.24f,0.22f, 0.2f,7,c);
      Frust(0,0.75f,0, 0.24f,0.22f, 0,0, 0.08f,7,c);
      Frust(0.15f,0.62f,0.1f,0.14f,0.12f,0.06f,0.05f,0.12f,5,cd);                              // lumps
      Frust(-0.2f,0.45f,-0.15f,0.15f,0.14f,0.05f,0.05f,0.18f,5,cd);
      Box(0,0.5f,0.38f*p,0.2f,0.05f,0.06f,CH_MOUTH);                                          // gash mouth
      for(int i=0;i<3;i++) chFang(-0.06f+i*0.06f,0.46f,0.4f*p,0.012f,0.04f,0,0,CH_IVORY);
      for(int s=-1;s<=1;s+=2) Box(s*0.07f,0.64f,0.33f*p,0.04f,0.03f,0.03f,{255,220,90,255},K_EMIT);
      for(int i=0;i<6;i++){ float a=i*1.3f, yy=0.3f+fmodf(i*0.37f,1.f)*0.4f, rr=0.39f*p*(yy<0.55f?1:0.8f);
        float pu=0.055f+0.012f*sinf(TT*4+i); Sph(cosf(a)*rr,yy,sinf(a)*rr,pu,2,5,{220,244,90,255},K_EMIT); }
      for(int s=-1;s<=1;s+=2){ Push(s*0.38f*p,0.5f,0.05f); Rot(sinf(TT*2+s)*15-20,1,0,0); Limb(0.16f,0.05f,0.035f,5,cd); Pop(); }
      } break;
    case E_BROOD: { float p=1+0.03f*sinf(TT*2); Color c={130,66,98,255}, cd={92,46,72,255};
      for(int i=0;i<6;i++){ float a=(i+0.5f)*60.f; Push(0,0.35f,0,a); Rot(-115+sinf(TT*3+i)*6,1,0,0); Limb(0.55f,0.045f,0.032f,4,cd); rlTranslatef(0,-0.55f,0); Rot(95,1,0,0); Limb(0.6f,0.032f,0.006f,4,{200,180,160,255}); Pop(); }
      Frust(0,0.12f,0, 0.2f,0.2f, 0.5f*p,0.46f*p, 0.3f,8,cd);
      Frust(0,0.42f,0, 0.5f*p,0.46f*p, 0.56f*p,0.52f*p, 0.25f,8,c);
      Frust(0,0.67f,0, 0.56f*p,0.52f*p, 0.4f*p,0.36f*p, 0.3f,8,c);
      Frust(0,0.97f,0, 0.4f*p,0.36f*p, 0.12f,0.1f, 0.18f,8,Dk(c,1.1f));
      Frust(0,1.15f,0, 0.12f,0.1f, 0,0, 0.06f,8,cd);
      for(int i=0;i<9;i++){ float a=i*40.f+15; chSpikeOut(0.55f+(i%3)*0.2f,a,70-(i%3)*15,0.44f*p,0.05f,0.24f,{210,190,166,255}); }
      for(int i=0;i<4;i++) Sph(-0.15f+i*0.1f,0.78f+(i%2)*0.08f,0.5f*p,0.05f,2,4,{255,60,90,255},K_EMIT);
      for(int i=0;i<3;i++) Sph(-0.25f+i*0.25f,0.3f+(i%2)*0.1f,-0.42f,0.09f,2,6,{220,140,180,150},K_TRANS);   // egg sacs
      Box(0,0.6f,0.5f*p,0.18f,0.04f,0.05f,CH_MOUTH);
      } break;
    case E_DRONE: { float b=sinf(TT*4)*0.06f; Color c={140,146,162,255}, cd={84,88,100,255};
      rlPushMatrix(); rlTranslatef(0,0.72f+b,0); Rot(sinf(TT*1.7f)*6,0,0,1);
      Frust(0,-0.12f,0, 0.08f,0.08f, 0.22f,0.2f, 0.1f,6,cd);
      Frust(0,-0.02f,0, 0.22f,0.2f, 0.18f,0.17f, 0.08f,6,c);
      Frust(0,0.06f,0, 0.18f,0.17f, 0.06f,0.06f, 0.06f,6,c);
      Frust(0,-0.18f,0, 0.03f,0.03f, 0.05f,0.05f, 0.06f,5,cd);                                  // sensor
      chFZ(0,0.0f,0.17f, 0.05f,0.04f, 0.04f,0.03f, 0.04f,6,{50,52,60,255});
      chFZ(0,0.0f,0.205f, 0.03f,0.024f, 0.03f,0.024f, 0.008f,6,{255,60,40,255},K_EMIT);          // eye
      for(int s=-1;s<=1;s+=2) Box(s*0.18f,0.0f,0,0.08f,0.02f,0.04f,cd);
      Frust(0,0.12f,0, 0.025f,0.025f, 0.02f,0.02f, 0.06f,5,cd);                                 // rotor mast
      Push(0,0.18f,0,TT*900); Box(0,0,0,0.62f,0.012f,0.06f,{70,74,84,255}); Box(0,0,0,0.06f,0.012f,0.62f,{70,74,84,255}); Pop();
      Cyl(0,0.175f,0,0.32f,0.32f,0.01f,10,{170,180,200,60},K_TRANS);
      Frust(0.08f,0.08f,-0.1f,0.006f,0.006f,0.003f,0.003f,0.12f,4,cd);
      Box(0.08f,0.205f,-0.1f,0.018f,0.018f,0.018f,fmodf(TT,0.8f)<0.25f?Color{255,80,60,255}:Color{100,40,36,255},K_EMIT);
      rlPopMatrix(); } break;
    case E_TURRET: case E_AUTOTURRET: { bool mine=def==E_AUTOTURRET;
      Color c= mine? Color{88,118,168,255}:Color{126,122,118,255}, cd= mine? Color{62,80,116,255}:Color{82,82,88,255}, lt= mine? Color{80,200,255,255}:Color{255,60,40,255};
      Frust(0,0,0, 0.3f,0.3f, 0.24f,0.24f, 0.1f,6,cd);
      Frust(0,0.1f,0, 0.24f,0.24f, 0.13f,0.13f, 0.1f,6,c);
      Frust(0,0.2f,0, 0.1f,0.1f, 0.09f,0.09f, 0.16f,6,cd);
      for(int i=0;i<3;i++){ Push(0,0,0,i*120.f+30); Box(0,0.06f,0.26f,0.08f,0.12f,0.1f,cd); Pop(); }   // feet
      rlPushMatrix(); rlTranslatef(0,0.36f,0); Rot(sinf(TT*(mine?1.3f:0.7f))*25,0,1,0);
      Frust(0,0,0, 0.17f,0.18f, 0.2f,0.2f, 0.1f,6,c);
      Frust(0,0.1f,0, 0.2f,0.2f, 0.12f,0.13f, 0.12f,6,c);
      Box(0,0.12f,-0.16f,0.2f,0.14f,0.1f,cd);                                                  // ammo box
      for(int s=-1;s<=1;s+=2){ chFZ(s*0.07f,0.1f,0.12f, 0.04f,0.04f, 0.035f,0.035f, 0.12f,6,cd);
        chFZ(s*0.07f,0.1f,0.24f, 0.022f,0.022f, 0.018f,0.018f, 0.16f,6,{56,58,66,255}); }
      chFZ(0,0.16f,0.13f, 0.04f,0.02f, 0.04f,0.02f, 0.02f,4,lt,K_EMIT);
      Box(0,0.245f,0.02f,0.05f,0.03f,0.05f,fmodf(TT,1.f)<0.5f?lt:Dk(lt,0.4f),K_EMIT);
      if(!mine) for(int s=-1;s<=1;s+=2) Box(s*0.18f,0.08f,0.02f,0.012f,0.04f,0.14f,{220,180,40,255});
      rlPopMatrix(); } break;
    case E_WARDEN: case E_PRIME: { bool pr=def==E_PRIME; Color b= pr? Color{180,56,50,255}:Color{206,166,64,255}, dk={90,94,106,255}, dk2={66,68,78,255};
      float cw= mv? cosf(walk):0, bob= mv? fabsf(cw)*0.03f:0, hip=0.6f+bob;
      for(int s=-1;s<=1;s+=2){ float t=sw*s*20.f, ke= 18.f*std::max(0.f,s*cw);
        rlPushMatrix(); rlTranslatef(s*0.24f,hip,0);
        Frust(0,-0.06f,0, 0.08f,0.08f, 0.08f,0.08f, 0.12f,6,dk2);
        Rot(-28+t-ke,1,0,0); Limb(0.3f,0.08f,0.06f,5,dk); Frust(s*0.02f,-0.26f,0.03f,0.07f,0.05f,0.08f,0.06f,0.2f,4,b);
        rlTranslatef(0,-0.3f,0); Frust(0,-0.04f,0,0.065f,0.065f,0.065f,0.065f,0.08f,6,dk2);
        Rot(58+ke*2,1,0,0); Limb(0.32f,0.06f,0.045f,5,dk); Frust(0,-0.3f,-0.06f,0.015f,0.015f,0.015f,0.015f,0.28f,4,{150,154,166,255});
        rlTranslatef(0,-0.32f,0); Rot(-(-28+t-ke+58+ke*2),1,0,0);
        float a=hip-0.542f;
        Frust(0,-a,0.03f, 0.1f,0.13f, 0.08f,0.1f, 0.06f,4,dk2);
        for(int i=-1;i<=1;i+=2) chFZ(i*0.05f,-a+0.025f,0.13f,0.025f,0.025f,0,0,0.08f,4,dk);
        chFZ(0,-a+0.02f,-0.12f,0,0,0.03f,0.02f,0.08f,4,dk); rlPopMatrix();   // heel spur
      }
      rlPushMatrix(); rlTranslatef(0,bob,0); Rot(sw*2.f,0,0,1);
      Frust(0,0.55f,0, 0.24f,0.2f, 0.33f,0.28f, 0.2f,8,Dk(b,0.85f));
      Frust(0,0.75f,0, 0.33f,0.28f, 0.31f,0.27f, 0.18f,8,b);
      Frust(0,0.93f,0, 0.31f,0.27f, 0.18f,0.16f, 0.1f,8,Dk(b,0.8f));
      Box(0,0.84f,0.255f,0.3f,0.11f,0.04f,{40,42,50,255});
      Box(0,0.845f,0.272f,0.24f,0.06f,0.02f,{120,220,255,255},K_EMIT);
      for(int i=0;i<4;i++) Box(-0.18f+i*0.12f,0.66f,0.24f,0.05f,0.06f,0.02f,i%2?Color{30,30,34,255}:Color{220,180,40,255});
      for(int s=-1;s<=1;s+=2){ Push(s*0.38f,0.82f,0.0f);
        Frust(0,-0.07f,0,0.08f,0.08f,0.08f,0.08f,0.14f,6,dk2);
        chFZ(s*0.03f,0,-0.12f, 0.09f,0.1f, 0.08f,0.085f, 0.32f,6,dk);
        Box(s*0.03f,0.085f,0.04f,0.12f,0.02f,0.2f,b);
        chFZ(s*0.03f,0.0f,0.2f, 0.032f,0.032f, 0.026f,0.026f, pr?0.26f:0.2f,6,dk2);
        chFZ(s*0.03f,0.0f,pr?0.46f:0.4f, 0.02f,0.02f, 0.02f,0.02f, 0.006f,6,{255,150,60,255},K_EMIT);
        if(pr) chSpike(s*0.03f,0.09f,-0.04f,0.03f,0.1f,s*0.03f,-0.04f,dk2);
        Pop(); }
      for(int s=-1;s<=1;s+=2) Frust(s*0.12f,0.85f,-0.27f,0.05f,0.05f,0.04f,0.04f,0.12f,6,dk2); // exhausts
      if(pr){ Box(0,1.08f,-0.06f,0.3f,0.12f,0.22f,dk); for(int i=0;i<6;i++) Box(-0.1f+(i%3)*0.1f,1.09f+(i/3)*0.05f-0.025f,0.055f,0.04f,0.03f,0.01f,{255,60,40,255},K_EMIT); }
      else { Frust(0.14f,1.03f,-0.05f,0.01f,0.01f,0.006f,0.006f,0.2f,4,dk2); Box(0,1.06f,0,0.08f,0.05f,0.08f,fmodf(TT,0.9f)<0.45f?Color{255,190,60,255}:Color{110,80,30,255},K_EMIT); }
      rlPopMatrix(); } break;
    case E_DECOY: { Color c={96,100,112,255}, cd={64,66,76,255}; Color lt= fmodf(TT,0.4f)<0.2f?Color{255,200,60,255}:Color{100,76,30,255};
      for(int i=0;i<3;i++){ Push(0,0.12f,0,i*120.f); Rot(35,1,0,0); Limb(0.15f,0.015f,0.01f,4,cd); Pop(); }
      Frust(0,0.08f,0, 0.1f,0.1f, 0.13f,0.13f, 0.1f,6,c);
      Frust(0,0.18f,0, 0.13f,0.13f, 0.08f,0.08f, 0.1f,6,c);
      Box(0,0.2f,0.12f,0.08f,0.03f,0.02f,lt,K_EMIT);
      Frust(0,0.28f,0, 0.015f,0.015f, 0.01f,0.01f, 0.3f,4,{140,146,160,255});
      Frust(0,0.58f,0, 0.04f,0.04f, 0,0, 0.06f,6,lt,K_EMIT); Frust(0,0.52f,0, 0,0, 0.04f,0.04f, 0.06f,6,lt,K_EMIT);
      Push(0,0.45f,0,TT*120); Box(0,0,0,0.3f,0.01f,0.01f,{255,200,60,120},K_TRANS); Pop();
      } break;
  }
}
