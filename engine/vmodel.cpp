// VOIDHAUL engine - primitive models: geometry, .vmdl text format, OBJ/MTL export/import, rlgl drawing.
#include "vmodel.h"
#include "raymath.h"
#include "rlgl.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <sstream>
#include <fstream>
#include <algorithm>
using std::string; using std::vector;

const char* VP_NAME[VP_COUNT]={"box","bevel","cyl","sphere","lathe","mesh"};

static bool Eq3(Vector3 a,Vector3 b){ return a.x==b.x&&a.y==b.y&&a.z==b.z; }
bool VPart::operator==(const VPart& o) const {
  if(type!=o.type||name!=o.name||!Eq3(pos,o.pos)||!Eq3(rot,o.rot)||!Eq3(size,o.size)||glow!=o.glow||sides!=o.sides||taper!=o.taper||bevel!=o.bevel||mesh!=o.mesh) return false;
  if(col.r!=o.col.r||col.g!=o.col.g||col.b!=o.col.b||col.a!=o.col.a) return false;
  if(prof.size()!=o.prof.size()) return false;
  for(size_t i=0;i<prof.size();i++) if(prof[i].x!=o.prof[i].x||prof[i].y!=o.prof[i].y) return false;
  return true;
}

vector<Vector2> VM_DefaultProfile(){ return {{0.30f,0},{0.42f,0.18f},{0.36f,0.55f},{0.22f,0.80f},{0.26f,1.0f}}; }
VPart VM_DefaultPart(int type){
  VPart p; p.type=type;
  switch(type){
    case VP_BOX: p.col={120,128,140,255}; break;
    case VP_BEVEL: p.col={150,104,52,255}; break;
    case VP_CYL: p.col={90,96,108,255}; p.sides=12; break;
    case VP_SPHERE: p.col={200,200,190,255}; p.sides=14; break;
    case VP_LATHE: p.col={110,140,120,255}; p.sides=14; p.prof=VM_DefaultProfile(); p.size={0.6f,0.6f,0.6f}; p.pos.y=0.3f; break;
    case VP_MESH: p.size={1,1,1}; p.pos={0,0,0}; break;
  }
  return p;
}

Matrix VM_PartMatrix(const VPart& p){
  Matrix R=MatrixRotateXYZ({p.rot.x*DEG2RAD,p.rot.y*DEG2RAD,p.rot.z*DEG2RAD});
  return MatrixMultiply(R,MatrixTranslate(p.pos.x,p.pos.y,p.pos.z));
}

// ---------------------------------------------------------------- local geometry builders
namespace {
struct LTri{ Vector3 p[3], n[3]; Color c; bool glow; };
struct Gen{
  vector<LTri> t; Color c{255,255,255,255}; bool glow=false;
  void tri(Vector3 a,Vector3 b,Vector3 cc,Vector3 na,Vector3 nb,Vector3 nc){ LTri q; q.p[0]=a; q.p[1]=b; q.p[2]=cc; q.n[0]=na; q.n[1]=nb; q.n[2]=nc; q.c=c; q.glow=glow; t.push_back(q); }
  void triF(Vector3 a,Vector3 b,Vector3 cc,Vector3 n){ tri(a,b,cc,n,n,n); }
  void quadF(Vector3 a,Vector3 b,Vector3 cc,Vector3 d,Vector3 n){ triF(a,b,cc,n); triF(a,cc,d,n); }
};
void GenBox(Gen& g,float w,float h,float l,float bevelFrac){
  float hx=w/2, hy=h/2, hz=l/2, m=std::min(w,std::min(h,l));
  float bv= bevelFrac<=0.001f? 0.f : std::min(m*0.49f, m*bevelFrac);
  if(bv<=0.0005f){
    float x0=-hx,x1=hx,y0=-hy,y1=hy,z0=-hz,z1=hz;
    g.quadF({x0,y1,z0},{x0,y1,z1},{x1,y1,z1},{x1,y1,z0},{0,1,0}); g.quadF({x0,y0,z0},{x1,y0,z0},{x1,y0,z1},{x0,y0,z1},{0,-1,0});
    g.quadF({x1,y0,z0},{x1,y1,z0},{x1,y1,z1},{x1,y0,z1},{1,0,0}); g.quadF({x0,y0,z0},{x0,y0,z1},{x0,y1,z1},{x0,y1,z0},{-1,0,0});
    g.quadF({x0,y0,z1},{x1,y0,z1},{x1,y1,z1},{x0,y1,z1},{0,0,1}); g.quadF({x0,y0,z0},{x0,y1,z0},{x1,y1,z0},{x1,y0,z0},{0,0,-1});
    return; }
  // same construction as the game's bevelled Box(): inset faces, chamfer strips, corner triangles
  auto P=[&](int sx,int sy,int sz,int ix,int iy,int iz)->Vector3{ return { sx*(hx-(ix?bv:0)), sy*(hy-(iy?bv:0)), sz*(hz-(iz?bv:0)) }; };
  for(int ax=0;ax<3;ax++) for(int sg=-1;sg<=1;sg+=2){
    Vector3 v[4]; int i=0;
    for(int u=-1;u<=1;u+=2) for(int w2=-1;w2<=1;w2+=2){ int sx,sy,sz; if(ax==0){ sx=sg; sy=u; sz=w2; } else if(ax==1){ sx=u; sy=sg; sz=w2; } else { sx=u; sy=w2; sz=sg; }
      v[i++]=P(sx,sy,sz, ax!=0, ax!=1, ax!=2); }
    Vector3 n{ax==0?(float)sg:0.f, ax==1?(float)sg:0.f, ax==2?(float)sg:0.f};
    g.quadF(v[0],v[1],v[3],v[2],n); }
  for(int ax=0;ax<3;ax++) for(int s1=-1;s1<=1;s1+=2) for(int s2=-1;s2<=1;s2+=2){
    int A=(ax+1)%3, B=(ax+2)%3; Vector3 v[4]; int i=0;
    for(int e=-1;e<=1;e+=2){ int sg[3]; sg[ax]=e; sg[A]=s1; sg[B]=s2;
      int inA[3]={1,1,1}; inA[A]=0; int inB[3]={1,1,1}; inB[B]=0;
      v[i++]=P(sg[0],sg[1],sg[2],inA[0],inA[1],inA[2]); v[i++]=P(sg[0],sg[1],sg[2],inB[0],inB[1],inB[2]); }
    float n[3]={0,0,0}; n[A]=(float)s1; n[B]=(float)s2; Vector3 nn=Vector3Normalize({n[0],n[1],n[2]});
    g.quadF(v[0],v[1],v[3],v[2],nn); }
  for(int sx=-1;sx<=1;sx+=2) for(int sy=-1;sy<=1;sy+=2) for(int sz=-1;sz<=1;sz+=2)
    g.triF(P(sx,sy,sz,0,1,1),P(sx,sy,sz,1,0,1),P(sx,sy,sz,1,1,0),Vector3Normalize({(float)sx,(float)sy,(float)sz}));
}
// revolve a (radius,height) profile around y; heights are mapped from 0..1 to -0.5..0.5
void GenLathe(Gen& g,const vector<Vector2>& pr,int S,bool smooth){
  int m=(int)pr.size(); if(m<2) return; S=std::max(3,std::min(64,S));
  vector<Vector2> nn(m);
  for(int i=0;i<m;i++){ Vector2 a=pr[std::max(0,i-1)], b=pr[std::min(m-1,i+1)]; float dr=b.x-a.x, dh=b.y-a.y; float L=sqrtf(dr*dr+dh*dh); nn[i]= L>1e-6f? Vector2{dh/L,-dr/L} : Vector2{1,0}; }
  for(int i=0;i+1<m;i++) for(int j=0;j<S;j++){
    float a0=2*PI*j/S, a1=2*PI*(j+1)/S; float c0=cosf(a0),s0=sinf(a0),c1=cosf(a1),s1=sinf(a1);
    Vector2 p0=pr[i], p1=pr[i+1];
    Vector3 A{c0*p0.x,p0.y-0.5f,s0*p0.x}, B{c1*p0.x,p0.y-0.5f,s1*p0.x}, C{c1*p1.x,p1.y-0.5f,s1*p1.x}, D{c0*p1.x,p1.y-0.5f,s0*p1.x};
    if(smooth){
      Vector3 nA{c0*nn[i].x,nn[i].y,s0*nn[i].x}, nB{c1*nn[i].x,nn[i].y,s1*nn[i].x}, nC{c1*nn[i+1].x,nn[i+1].y,s1*nn[i+1].x}, nD{c0*nn[i+1].x,nn[i+1].y,s0*nn[i+1].x};
      if(p0.x>1e-5f) g.tri(A,C,B,nA,nC,nB);
      if(p1.x>1e-5f) g.tri(A,D,C,nA,nD,nC);
    } else {
      float am=(a0+a1)/2; float dr=p1.x-p0.x, dh=p1.y-p0.y; float L=sqrtf(dr*dr+dh*dh); Vector2 q= L>1e-6f? Vector2{dh/L,-dr/L}:Vector2{1,0};
      Vector3 n{cosf(am)*q.x,q.y,sinf(am)*q.x};
      if(p0.x>1e-5f) g.triF(A,C,B,n);
      if(p1.x>1e-5f) g.triF(A,D,C,n);
    }
  }
  // caps
  if(pr[0].x>1e-4f) for(int j=0;j<S;j++){ float a0=2*PI*j/S, a1=2*PI*(j+1)/S; float y=pr[0].y-0.5f, r=pr[0].x;
    g.triF({0,y,0},{cosf(a0)*r,y,sinf(a0)*r},{cosf(a1)*r,y,sinf(a1)*r},{0,-1,0}); }
  if(pr[m-1].x>1e-4f) for(int j=0;j<S;j++){ float a0=2*PI*j/S, a1=2*PI*(j+1)/S; float y=pr[m-1].y-0.5f, r=pr[m-1].x;
    g.triF({0,y,0},{cosf(a1)*r,y,sinf(a1)*r},{cosf(a0)*r,y,sinf(a0)*r},{0,1,0}); }
}
void GenSphere(Gen& g,int S){
  S=std::max(6,std::min(48,S)); int R=std::max(4,S/2);
  for(int i=0;i<R;i++){ float p0=PI*i/R-PI/2, p1=PI*(i+1)/R-PI/2;
    for(int j=0;j<S;j++){ float t0=2*PI*j/S, t1=2*PI*(j+1)/S;
      Vector3 a{cosf(p0)*cosf(t0),sinf(p0),cosf(p0)*sinf(t0)}, b{cosf(p1)*cosf(t0),sinf(p1),cosf(p1)*sinf(t0)}, c{cosf(p1)*cosf(t1),sinf(p1),cosf(p1)*sinf(t1)}, d{cosf(p0)*cosf(t1),sinf(p0),cosf(p0)*sinf(t1)};
      auto H=[](Vector3 v){ return Vector3Scale(v,0.5f); };
      g.tri(H(a),H(c),H(b),a,c,b); g.tri(H(a),H(d),H(c),a,d,c); } }
}
std::map<string,vector<VTri>> objCache;
}

static string JoinPath(const string& dir,const string& f){ if(f.empty()||f[0]=='/'||dir.empty()) return f; return dir+"/"+f; }

void VM_BuildPart(const VPart& p,int index,vector<VTri>& out,const string& dir){
  Gen g; g.c=p.col; g.glow=p.glow; bool prescaled=false;
  Vector3 S=p.size;
  switch(p.type){
    case VP_BOX: GenBox(g,S.x,S.y,S.z,0); prescaled=true; break;
    case VP_BEVEL: GenBox(g,S.x,S.y,S.z,std::max(0.f,std::min(0.45f,p.bevel))); prescaled=true; break;
    case VP_CYL: { float t=std::max(0.f,p.taper); vector<Vector2> pr{{0.5f,0},{0.5f*t,1}}; bool smooth=p.sides>=8;
      // side wall + caps via the lathe builder (two-point profile)
      GenLathe(g,pr,p.sides,smooth); break; }
    case VP_SPHERE: GenSphere(g,p.sides); break;
    case VP_LATHE: { vector<Vector2> pr=p.prof.size()>=2? p.prof : VM_DefaultProfile(); GenLathe(g,pr,p.sides,true); break; }
    case VP_MESH: {
      string path=JoinPath(dir,p.mesh); auto it=objCache.find(path);
      if(it==objCache.end()){ vector<VTri> v; VM_LoadOBJ(path,v,p.col); it=objCache.emplace(path,v).first; }
      for(auto& q:it->second){ LTri l; for(int k=0;k<3;k++){ l.p[k]=q.p[k]; l.n[k]=q.n[k]; } l.c= (q.c.r==255&&q.c.g==255&&q.c.b==255)? p.col : Color{q.c.r,q.c.g,q.c.b,p.col.a}; l.glow=q.glow||p.glow; g.t.push_back(l); }
      if(it->second.empty()){ GenBox(g,0.3f,0.3f,0.3f,0); prescaled=true; } // missing file: small placeholder cube
      break; }
  }
  Matrix R=MatrixRotateXYZ({p.rot.x*DEG2RAD,p.rot.y*DEG2RAD,p.rot.z*DEG2RAD});
  Vector3 sc= prescaled? Vector3{1,1,1} : S; Vector3 isc{sc.x!=0?1/sc.x:0, sc.y!=0?1/sc.y:0, sc.z!=0?1/sc.z:0};
  for(auto& l:g.t){
    VTri t; t.c=l.c; t.glow=l.glow; t.part=index;
    for(int k=0;k<3;k++){
      Vector3 v=Vector3Multiply(l.p[k],sc); v=Vector3Transform(v,R); t.p[k]=Vector3Add(v,p.pos);
      Vector3 n=Vector3Multiply(l.n[k],isc); n=Vector3Transform(n,R); t.n[k]=Vector3Normalize(n); }
    // keep counter-clockwise winding seen from outside (matters for OBJ export / other tools)
    Vector3 fn=Vector3CrossProduct(Vector3Subtract(t.p[1],t.p[0]),Vector3Subtract(t.p[2],t.p[0]));
    Vector3 ns=Vector3Add(Vector3Add(t.n[0],t.n[1]),t.n[2]);
    if(Vector3DotProduct(fn,ns)<0){ std::swap(t.p[1],t.p[2]); std::swap(t.n[1],t.n[2]); }
    if(Vector3LengthSqr(fn)<1e-14f) continue; // degenerate
    out.push_back(t);
  }
}

void VModel::Build(){
  tris.clear();
  for(size_t i=0;i<parts.size();i++) VM_BuildPart(parts[i],(int)i,tris,dir);
  if(tris.empty()){ bounds={{0,0,0},{0,0,0}}; return; }
  Vector3 mn=tris[0].p[0], mx=mn;
  for(auto& t:tris) for(int k=0;k<3;k++){ mn=Vector3Min(mn,t.p[k]); mx=Vector3Max(mx,t.p[k]); }
  bounds={mn,mx};
}

// ---------------------------------------------------------------- text format
static string F3(Vector3 v){ char b[96]; snprintf(b,sizeof b,"%g,%g,%g",v.x,v.y,v.z); return b; }
string VM_ToText(const VModel& m){
  std::ostringstream o;
  o<<"# VOIDHAUL model - one part per line. Units: 1 = one tile; models stand on y=0 and face +z.\n";
  o<<"vmodel 1\nname "<<(m.name.empty()?"untitled":m.name)<<"\n";
  for(auto& p:m.parts){
    o<<"part type="<<VP_NAME[p.type];
    if(!p.name.empty()){ string n=p.name; for(auto& ch:n) if(ch==' '||ch=='='||ch=='\t') ch='_'; o<<" name="<<n; }
    o<<" pos="<<F3(p.pos)<<" rot="<<F3(p.rot)<<" size="<<F3(p.size)
     <<" col="<<(int)p.col.r<<","<<(int)p.col.g<<","<<(int)p.col.b<<","<<(int)p.col.a<<" glow="<<(p.glow?1:0);
    if(p.type==VP_CYL||p.type==VP_SPHERE||p.type==VP_LATHE) o<<" sides="<<p.sides;
    if(p.type==VP_CYL) o<<" taper="<<p.taper;
    if(p.type==VP_BEVEL) o<<" bevel="<<p.bevel;
    if(p.type==VP_LATHE){ o<<" prof="; for(size_t i=0;i<p.prof.size();i++){ char b[64]; snprintf(b,sizeof b,"%s%g:%g",i?",":"",p.prof[i].x,p.prof[i].y); o<<b; } }
    if(p.type==VP_MESH) o<<" mesh="<<p.mesh;
    o<<"\n";
  }
  return o.str();
}
static Vector3 P3(const string& s){ Vector3 v{0,0,0}; sscanf(s.c_str(),"%f,%f,%f",&v.x,&v.y,&v.z); return v; }
bool VM_FromText(VModel& m,const string& text){
  std::istringstream in(text); string line; bool header=false; m.parts.clear();
  while(std::getline(in,line)){
    if(!line.empty()&&line.back()=='\r') line.pop_back();
    if(line.empty()||line[0]=='#') continue;
    std::istringstream ls(line); string kw; ls>>kw;
    if(kw=="vmodel"){ header=true; continue; }
    if(kw=="name"){ string n; std::getline(ls,n); size_t a=n.find_first_not_of(' '); m.name= a==string::npos? "untitled" : n.substr(a); continue; }
    if(kw!="part") continue;
    VPart p; p.prof.clear(); string tok; bool typed=false;
    while(ls>>tok){ size_t e=tok.find('='); if(e==string::npos) continue; string k=tok.substr(0,e), v=tok.substr(e+1);
      if(k=="type"){ for(int i=0;i<VP_COUNT;i++) if(v==VP_NAME[i]){ p=VM_DefaultPart(i); p.prof.clear(); typed=true; } }
      else if(k=="name") p.name=v;
      else if(k=="pos") p.pos=P3(v); else if(k=="rot") p.rot=P3(v); else if(k=="size") p.size=P3(v);
      else if(k=="col"){ int r=255,g=255,b=255,a=255; sscanf(v.c_str(),"%d,%d,%d,%d",&r,&g,&b,&a); auto C=[](int x){ return (unsigned char)std::max(0,std::min(255,x)); }; p.col={C(r),C(g),C(b),C(a)}; }
      else if(k=="glow") p.glow=atoi(v.c_str())!=0;
      else if(k=="sides") p.sides=std::max(3,std::min(64,atoi(v.c_str())));
      else if(k=="taper") p.taper=(float)atof(v.c_str());
      else if(k=="bevel") p.bevel=(float)atof(v.c_str());
      else if(k=="mesh") p.mesh=v;
      else if(k=="prof"){ std::istringstream ps(v); string pt; while(std::getline(ps,pt,',')){ Vector2 q{0,0}; if(sscanf(pt.c_str(),"%f:%f",&q.x,&q.y)==2) p.prof.push_back(q); } }
    }
    if(!typed) continue;
    if(p.type==VP_LATHE&&p.prof.size()<2) p.prof=VM_DefaultProfile();
    m.parts.push_back(p);
  }
  return header;
}
bool VM_Save(const VModel& m,const string& path){ FILE* f=fopen(path.c_str(),"wb"); if(!f) return false; string s=VM_ToText(m); bool ok=fwrite(s.data(),1,s.size(),f)==s.size(); fclose(f); return ok; }
static string DirOf(const string& p){ size_t s=p.find_last_of('/'); return s==string::npos? string(".") : p.substr(0,s); }
bool VM_Load(VModel& m,const string& path){
  std::ifstream f(path,std::ios::binary); if(!f) return false; std::stringstream ss; ss<<f.rdbuf();
  VModel t; t.dir=DirOf(path); if(!VM_FromText(t,ss.str())) return false; t.Build(); m=t; return true;
}

// ---------------------------------------------------------------- OBJ / MTL
static string BaseNoExt(const string& p){ size_t s=p.find_last_of('/'); string b= s==string::npos? p : p.substr(s+1); size_t d=b.find_last_of('.'); return d==string::npos? b : b.substr(0,d); }
bool VM_ExportOBJ(const VModel& m,const string& objPath){
  string mtlPath=objPath.substr(0,objPath.find_last_of('.'))+".mtl"; string mtlName=BaseNoExt(objPath)+".mtl";
  FILE* f=fopen(objPath.c_str(),"wb"); if(!f) return false;
  FILE* fm=fopen(mtlPath.c_str(),"wb"); if(!fm){ fclose(f); return false; }
  fprintf(f,"# VOIDHAUL engine export: %s (%zu parts, %zu triangles). 1 unit = 1 game tile, +Y up, faces +Z.\nmtllib %s\n",m.name.c_str(),m.parts.size(),m.tris.size(),mtlName.c_str());
  fprintf(fm,"# VOIDHAUL engine materials for %s\n",m.name.c_str());
  std::map<uint64_t,string> mats; int vi=1; int curPart=-1; string curMat;
  for(auto& t:m.tris){
    uint64_t key=((uint64_t)t.c.r<<32)|((uint64_t)t.c.g<<24)|((uint64_t)t.c.b<<16)|((uint64_t)t.c.a<<8)|(t.glow?1:0);
    auto it=mats.find(key);
    if(it==mats.end()){ char nm[64]; snprintf(nm,sizeof nm,"mat_%02x%02x%02x%s%s",t.c.r,t.c.g,t.c.b,t.c.a<255?"_t":"",t.glow?"_glow":"");
      it=mats.emplace(key,string(nm)).first;
      fprintf(fm,"\nnewmtl %s\nKa %.4f %.4f %.4f\nKd %.4f %.4f %.4f\nKs 0.05 0.05 0.05\nd %.4f\nillum %d\n",nm,t.c.r/255.f*0.2f,t.c.g/255.f*0.2f,t.c.b/255.f*0.2f,t.c.r/255.f,t.c.g/255.f,t.c.b/255.f,t.c.a/255.f,t.glow?0:2);
      if(t.glow) fprintf(fm,"Ke %.4f %.4f %.4f\n",t.c.r/255.f,t.c.g/255.f,t.c.b/255.f); }
    if(t.part!=curPart){ curPart=t.part; const VPart& p=m.parts[t.part]; fprintf(f,"o %s_%d\n",p.name.empty()?VP_NAME[p.type]:p.name.c_str(),t.part); curMat.clear(); }
    if(it->second!=curMat){ curMat=it->second; fprintf(f,"usemtl %s\n",curMat.c_str()); }
    for(int k=0;k<3;k++) fprintf(f,"v %.5f %.5f %.5f\n",t.p[k].x,t.p[k].y,t.p[k].z);
    for(int k=0;k<3;k++) fprintf(f,"vn %.4f %.4f %.4f\n",t.n[k].x,t.n[k].y,t.n[k].z);
    fprintf(f,"f %d//%d %d//%d %d//%d\n",vi,vi,vi+1,vi+1,vi+2,vi+2); vi+=3;
  }
  bool ok=!ferror(f)&&!ferror(fm); fclose(f); fclose(fm); return ok;
}

struct MtlInfo{ Color c{255,255,255,255}; bool glow=false; };
static void LoadMTL(const string& path,std::map<string,MtlInfo>& out){
  std::ifstream f(path); if(!f) return; string line, cur;
  auto C=[](float v){ return (unsigned char)std::max(0.f,std::min(255.f,v*255.f+0.5f)); };
  while(std::getline(f,line)){ std::istringstream ls(line); string k; ls>>k;
    if(k=="newmtl"){ ls>>cur; out[cur]=MtlInfo(); }
    else if(k=="Kd"&&!cur.empty()){ float r,g,b; if(ls>>r>>g>>b){ out[cur].c.r=C(r); out[cur].c.g=C(g); out[cur].c.b=C(b); } }
    else if(k=="d"&&!cur.empty()){ float d; if(ls>>d) out[cur].c.a=C(d); }
    else if(k=="Tr"&&!cur.empty()){ float d; if(ls>>d) out[cur].c.a=C(1-d); }
    else if(k=="Ke"&&!cur.empty()){ float r,g,b; if(ls>>r>>g>>b) out[cur].glow= r+g+b>0.05f; } }
}
bool VM_LoadOBJ(const string& path,vector<VTri>& out,Color fallback){
  std::ifstream f(path); if(!f) return false;
  vector<Vector3> V, N; std::map<string,MtlInfo> mtl; MtlInfo cur; cur.c={255,255,255,fallback.a}; string line; size_t start=out.size();
  while(std::getline(f,line)){
    if(!line.empty()&&line.back()=='\r') line.pop_back();
    std::istringstream ls(line); string k; ls>>k;
    if(k=="v"){ Vector3 v{0,0,0}; ls>>v.x>>v.y>>v.z; V.push_back(v); }
    else if(k=="vn"){ Vector3 n{0,1,0}; ls>>n.x>>n.y>>n.z; N.push_back(n); }
    else if(k=="mtllib"){ string m; std::getline(ls,m); size_t a=m.find_first_not_of(' '); if(a!=string::npos) LoadMTL(JoinPath(DirOf(path),m.substr(a)),mtl); }
    else if(k=="usemtl"){ string m; ls>>m; auto it=mtl.find(m); cur= it==mtl.end()? MtlInfo() : it->second; }
    else if(k=="f"){
      vector<int> vi, ni; string tok;
      while(ls>>tok){ int a=0,b=0,c=0; const char* s=tok.c_str();
        if(sscanf(s,"%d/%d/%d",&a,&b,&c)==3){} else if(sscanf(s,"%d//%d",&a,&c)==2){} else if(sscanf(s,"%d/%d",&a,&b)==2){ c=0; } else if(sscanf(s,"%d",&a)==1){ c=0; } else continue;
        if(a<0) a=(int)V.size()+a+1; if(c<0) c=(int)N.size()+c+1;
        vi.push_back(a-1); ni.push_back(c-1); }
      for(size_t i=1;i+1<vi.size();i++){
        int ids[3]={vi[0],vi[i],vi[i+1]}, nds[3]={ni[0],ni[i],ni[i+1]}; bool bad=false;
        for(int q=0;q<3;q++) if(ids[q]<0||ids[q]>=(int)V.size()) bad=true; if(bad) continue;
        VTri t; t.c=cur.c; t.glow=cur.glow; t.part=0;
        for(int q=0;q<3;q++) t.p[q]=V[ids[q]];
        Vector3 fn=Vector3Normalize(Vector3CrossProduct(Vector3Subtract(t.p[1],t.p[0]),Vector3Subtract(t.p[2],t.p[0])));
        for(int q=0;q<3;q++) t.n[q]= (nds[q]>=0&&nds[q]<(int)N.size())? Vector3Normalize(N[nds[q]]) : fn;
        out.push_back(t); }
    }
  }
  return out.size()>start;
}

// ---------------------------------------------------------------- drawing
void VM_Draw(const VModel& m,int pass,Color (*shade)(Color),int highlightPart){
  const size_t CH=256; size_t n=m.tris.size(); size_t i=0;
  while(i<n){
    size_t end=std::min(n,i+CH); rlCheckRenderBatchLimit((int)(end-i)*3); rlBegin(RL_TRIANGLES);
    for(;i<end;i++){ const VTri& t=m.tris[i];
      int tp= t.glow? 1 : (t.c.a<255? 2 : 0); if(tp!=pass) continue;
      Color c=t.c; if(t.part==highlightPart){ c={(unsigned char)std::min(255,c.r+70),(unsigned char)std::min(255,c.g+45),(unsigned char)std::min(255,c.b+20),c.a}; }
      if(shade) c=shade(c);
      rlColor4ub(c.r,c.g,c.b,c.a);
      for(int k=0;k<3;k++){ rlNormal3f(t.n[k].x,t.n[k].y,t.n[k].z); rlVertex3f(t.p[k].x,t.p[k].y,t.p[k].z); } }
    rlEnd(); }
  rlNormal3f(0,0,0);
}

struct CacheE{ VModel m; long mtime=0; double checked=0; bool ok=false; };
static std::map<string,CacheE> CACHE;
const VModel* VM_Get(const string& path){
  auto it=CACHE.find(path); double now=GetTime();
  if(it!=CACHE.end()&&now-it->second.checked<1.0) return it->second.ok? &it->second.m : nullptr;
  long mt= FileExists(path.c_str())? GetFileModTime(path.c_str()) : -1;
  if(it!=CACHE.end()&&it->second.mtime==mt){ it->second.checked=now; return it->second.ok? &it->second.m : nullptr; }
  CacheE& e=CACHE[path]; e.mtime=mt; e.checked=now; objCache.clear(); e.ok= mt>=0 && VM_Load(e.m,path);
  return e.ok? &e.m : nullptr;
}
void VM_ClearCache(){ CACHE.clear(); objCache.clear(); }
