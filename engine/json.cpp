// VOIDHAUL engine - minimal JSON (see json.h)
#include "json.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <cmath>
#include <climits>
#include <fstream>
#include <sstream>

// ---------------------------------------------------------------- DOM helpers
const JVal* JVal::get(const char* key) const {
  if(t!=OBJ||!key) return nullptr;
  for(auto& kv:o) if(kv.first==key) return &kv.second;
  return nullptr;
}
JVal* JVal::get(const char* key){ return const_cast<JVal*>(static_cast<const JVal*>(this)->get(key)); }
JVal& JVal::set(const char* key, const JVal& v){
  if(t!=OBJ){ *this=Obj(); }
  for(auto& kv:o) if(kv.first==key){ kv.second=v; return kv.second; }
  o.emplace_back(key?key:"",v); return o.back().second;
}
bool JVal::erase(const char* key){
  if(t!=OBJ) return false;
  for(size_t i=0;i<o.size();i++) if(o[i].first==key){ o.erase(o.begin()+i); return true; }
  return false;
}
double JVal::num(const char* key, double def) const {
  const JVal* v=get(key); if(!v) return def;
  if(v->t==NUM) return v->n; if(v->t==BOOL) return v->b?1:0; return def;
}
int JVal::inum(const char* key, int def) const {
  double d=num(key,def); if(std::isnan(d)) return def;
  if(d>(double)INT_MAX) return INT_MAX; if(d<(double)INT_MIN) return INT_MIN;
  return (int)std::lround(d);
}
std::string JVal::str(const char* key, const std::string& def) const {
  const JVal* v=get(key); return (v&&v->t==STR)? v->s : def;
}
bool JVal::boolean(const char* key, bool def) const {
  const JVal* v=get(key); if(!v) return def;
  if(v->t==BOOL) return v->b; if(v->t==NUM) return v->n!=0; return def;
}
JVal& JVal::push(const JVal& v){ if(t!=ARR) *this=Arr(); a.push_back(v); return a.back(); }

// ---------------------------------------------------------------- parser
namespace{
struct Parser{
  const char* p; const char* end; int line=1; std::string err; int depth=0;
  bool fail(const std::string& m){ if(err.empty()) err="line "+std::to_string(line)+": "+m; return false; }
  void ws(){
    while(p<end){
      char c=*p;
      if(c=='\n'){ line++; p++; }
      else if(c==' '||c=='\t'||c=='\r') p++;
      else if(c=='/'&&p+1<end&&p[1]=='/'){ while(p<end&&*p!='\n') p++; }                 // tolerate // comments
      else if(c=='/'&&p+1<end&&p[1]=='*'){ p+=2; while(p+1<end&&!(p[0]=='*'&&p[1]=='/')){ if(*p=='\n') line++; p++; } p=(p+1<end)?p+2:end; }
      else break;
    }
  }
  static void utf8(std::string& s, unsigned cp){
    if(cp<0x80) s+=(char)cp;
    else if(cp<0x800){ s+=(char)(0xC0|(cp>>6)); s+=(char)(0x80|(cp&0x3F)); }
    else if(cp<0x10000){ s+=(char)(0xE0|(cp>>12)); s+=(char)(0x80|((cp>>6)&0x3F)); s+=(char)(0x80|(cp&0x3F)); }
    else { s+=(char)(0xF0|(cp>>18)); s+=(char)(0x80|((cp>>12)&0x3F)); s+=(char)(0x80|((cp>>6)&0x3F)); s+=(char)(0x80|(cp&0x3F)); }
  }
  bool hex4(unsigned& v){
    if(end-p<4) return fail("truncated \\u escape");
    v=0; for(int i=0;i<4;i++){ char c=p[i]; v<<=4;
      if(c>='0'&&c<='9') v|=c-'0'; else if(c>='a'&&c<='f') v|=c-'a'+10; else if(c>='A'&&c<='F') v|=c-'A'+10;
      else return fail("bad \\u escape"); }
    p+=4; return true;
  }
  bool str(std::string& out){
    p++; // opening quote
    while(true){
      if(p>=end) return fail("unterminated string");
      char c=*p++;
      if(c=='"') return true;
      if(c=='\n') return fail("newline inside string (use \\n)");
      if(c!='\\'){ out+=c; continue; }
      if(p>=end) return fail("unterminated string");
      char e=*p++;
      switch(e){
        case '"': out+='"'; break; case '\\': out+='\\'; break; case '/': out+='/'; break;
        case 'b': out+='\b'; break; case 'f': out+='\f'; break; case 'n': out+='\n'; break;
        case 'r': out+='\r'; break; case 't': out+='\t'; break;
        case 'u': {
          unsigned cp; if(!hex4(cp)) return false;
          if(cp>=0xD800&&cp<=0xDBFF){
            unsigned lo=0;
            if(end-p>=2&&p[0]=='\\'&&p[1]=='u'){ p+=2; if(!hex4(lo)) return false; }
            if(lo>=0xDC00&&lo<=0xDFFF) cp=0x10000+((cp-0xD800)<<10)+(lo-0xDC00); else cp=0xFFFD;
          } else if(cp>=0xDC00&&cp<=0xDFFF) cp=0xFFFD;
          utf8(out,cp); break; }
        default: return fail(std::string("bad escape \\")+e);
      }
    }
  }
  bool number(JVal& v){
    const char* s=p;
    if(p<end&&*p=='-') p++;
    if(p>=end||!(isdigit((unsigned char)*p))) return fail("bad number");
    while(p<end&&isdigit((unsigned char)*p)) p++;
    if(p<end&&*p=='.'){ p++; if(p>=end||!isdigit((unsigned char)*p)) return fail("bad number"); while(p<end&&isdigit((unsigned char)*p)) p++; }
    if(p<end&&(*p=='e'||*p=='E')){ p++; if(p<end&&(*p=='+'||*p=='-')) p++; if(p>=end||!isdigit((unsigned char)*p)) return fail("bad number"); while(p<end&&isdigit((unsigned char)*p)) p++; }
    std::string tok(s,p-s); v=JVal(); v.t=JVal::NUM; v.n=strtod(tok.c_str(),nullptr);
    if(!std::isfinite(v.n)) v.n=0;
    return true;
  }
  bool word(const char* w){ size_t n=strlen(w); if((size_t)(end-p)>=n&&!strncmp(p,w,n)){ p+=n; return true; } return false; }
  bool value(JVal& v){
    ws();
    if(p>=end) return fail("unexpected end of input");
    if(++depth>256) return fail("nesting too deep");
    bool ok=true; char c=*p;
    if(c=='{'){
      v=JVal::Obj(); p++; ws();
      if(p<end&&*p=='}'){ p++; }
      else while(true){
        ws(); if(p>=end||*p!='"'){ ok=fail("expected \"key\" in object"); break; }
        std::string k; if(!str(k)){ ok=false; break; }
        ws(); if(p>=end||*p!=':'){ ok=fail("expected ':' after key \""+k+"\""); break; }
        p++; JVal item; if(!value(item)){ ok=false; break; }
        bool dup=false; for(auto& kv:v.o) if(kv.first==k){ kv.second=std::move(item); dup=true; break; }
        if(!dup) v.o.emplace_back(std::move(k),std::move(item));
        ws(); if(p<end&&*p==','){ p++; ws(); if(p<end&&*p=='}'){ ok=fail("trailing comma in object"); break; } continue; }
        if(p<end&&*p=='}'){ p++; break; }
        ok=fail("expected ',' or '}' in object"); break;
      }
    } else if(c=='['){
      v=JVal::Arr(); p++; ws();
      if(p<end&&*p==']'){ p++; }
      else while(true){
        JVal item; if(!value(item)){ ok=false; break; }
        v.a.push_back(std::move(item));
        ws(); if(p<end&&*p==','){ p++; ws(); if(p<end&&*p==']'){ ok=fail("trailing comma in array"); break; } continue; }
        if(p<end&&*p==']'){ p++; break; }
        ok=fail("expected ',' or ']' in array"); break;
      }
    } else if(c=='"'){ v=JVal(); v.t=JVal::STR; ok=str(v.s); }
    else if(c=='-'||isdigit((unsigned char)c)) ok=number(v);
    else if(word("true")) v=JVal(true);
    else if(word("false")) v=JVal(false);
    else if(word("null")) v=JVal();
    else ok=fail(std::string("unexpected character '")+(c>=32&&c<127?std::string(1,c):std::string("?"))+"'");
    depth--; return ok;
  }
};
}

bool JParse(const std::string& text, JVal& out, std::string* err){
  Parser ps; ps.p=text.data(); ps.end=text.data()+text.size();
  if(text.size()>=3&&(unsigned char)text[0]==0xEF&&(unsigned char)text[1]==0xBB&&(unsigned char)text[2]==0xBF) ps.p+=3; // BOM
  JVal v; bool ok=ps.value(v);
  if(ok){ ps.ws(); if(ps.p<ps.end) ok=ps.fail("unexpected text after the end of the document"); }
  if(!ok){ if(err) *err=ps.err; return false; }
  out=std::move(v); return true;
}

// ---------------------------------------------------------------- writer
static void WStr(std::string& o, const std::string& s){
  o+='"';
  for(unsigned char c:s){
    switch(c){
      case '"': o+="\\\""; break; case '\\': o+="\\\\"; break; case '\n': o+="\\n"; break;
      case '\r': o+="\\r"; break; case '\t': o+="\\t"; break; case '\b': o+="\\b"; break; case '\f': o+="\\f"; break;
      default: if(c<0x20){ char b[8]; snprintf(b,sizeof b,"\\u%04x",c); o+=b; } else o+=(char)c;
    }
  }
  o+='"';
}
static void WNum(std::string& o, double n){
  char b[40];
  if(!std::isfinite(n)) n=0;
  if(n==std::floor(n)&&std::fabs(n)<1e15) snprintf(b,sizeof b,"%lld",(long long)n);
  else { snprintf(b,sizeof b,"%.15g",n); if(strtod(b,nullptr)!=n) snprintf(b,sizeof b,"%.17g",n); }
  o+=b;
}
static bool Scalar(const JVal& v){ return v.t!=JVal::ARR&&v.t!=JVal::OBJ; }
static void WVal(std::string& o, const JVal& v, int indent, int level);
static bool Inline(const JVal& v, std::string& out){   // all-scalar container (or arrays of short scalar arrays) that fits on one line
  if(v.t==JVal::ARR){ if(v.a.empty()){ out="[]"; return true; }
    std::string s="[";
    for(size_t i=0;i<v.a.size();i++){ if(i) s+=", ";
      if(Scalar(v.a[i])) WVal(s,v.a[i],0,0); else return false; }
    s+="]"; if(s.size()>90) return false; out=s; return true; }
  if(v.t==JVal::OBJ){ if(v.o.empty()){ out="{}"; return true; }
    std::string s="{";
    for(size_t i=0;i<v.o.size();i++){ if(i) s+=", "; if(!Scalar(v.o[i].second)) return false;
      WStr(s,v.o[i].first); s+=": "; WVal(s,v.o[i].second,0,0); }
    s+="}"; if(s.size()>90) return false; out=s; return true; }
  return false;
}
static void WVal(std::string& o, const JVal& v, int indent, int level){
  switch(v.t){
    case JVal::NUL: o+="null"; return;
    case JVal::BOOL: o+=v.b?"true":"false"; return;
    case JVal::NUM: WNum(o,v.n); return;
    case JVal::STR: WStr(o,v.s); return;
    default: break;
  }
  std::string in; if(Inline(v,in)){ o+=in; return; }
  std::string pad((size_t)(indent*(level+1)),' '), padc((size_t)(indent*level),' ');
  const char* nl=indent>0?"\n":"";
  if(v.t==JVal::ARR){
    o+="["; o+=nl;
    for(size_t i=0;i<v.a.size();i++){ o+=pad; WVal(o,v.a[i],indent,level+1); if(i+1<v.a.size()) o+=","; o+=nl; }
    o+=padc; o+="]";
  } else {
    o+="{"; o+=nl;
    for(size_t i=0;i<v.o.size();i++){ o+=pad; WStr(o,v.o[i].first); o+=indent>0?": ":":"; WVal(o,v.o[i].second,indent,level+1); if(i+1<v.o.size()) o+=","; o+=nl; }
    o+=padc; o+="}";
  }
}
std::string JWrite(const JVal& v, int indent){
  std::string o; WVal(o,v,indent<0?0:indent,0); o+="\n"; return o;
}

bool JLoadFile(const std::string& path, JVal& out, std::string* err){
  std::ifstream f(path,std::ios::binary);
  if(!f){ if(err) *err="cannot open "+path; return false; }
  std::stringstream ss; ss<<f.rdbuf();
  std::string e; if(!JParse(ss.str(),out,&e)){ if(err) *err=e; return false; }
  return true;
}
bool JSaveFile(const std::string& path, const JVal& v, std::string* err){
  std::ofstream f(path,std::ios::binary|std::ios::trunc);
  if(!f){ if(err) *err="cannot write "+path; return false; }
  std::string s=JWrite(v); f.write(s.data(),(std::streamsize)s.size());
  if(!f){ if(err) *err="write failed: "+path; return false; }
  return true;
}
