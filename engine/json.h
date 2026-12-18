// VOIDHAUL engine - minimal JSON DOM, parser and pretty writer (no exceptions, object keys keep insertion order).
#pragma once
#include <string>
#include <vector>
#include <utility>

struct JVal{
  enum T{NUL,BOOL,NUM,STR,ARR,OBJ};
  T t=NUL; bool b=false; double n=0; std::string s;
  std::vector<JVal> a;                              // ARR elements
  std::vector<std::pair<std::string,JVal>> o;       // OBJ members (insertion order)

  JVal(){}
  JVal(bool v):t(BOOL),b(v){}
  JVal(int v):t(NUM),n(v){}
  JVal(double v):t(NUM),n(v){}
  JVal(float v):t(NUM),n(v){}
  JVal(const char* v):t(STR),s(v?v:""){}
  JVal(const std::string& v):t(STR),s(v){}
  static JVal Arr(){ JVal v; v.t=ARR; return v; }
  static JVal Obj(){ JVal v; v.t=OBJ; return v; }

  bool isNull() const { return t==NUL; } bool isBool() const { return t==BOOL; } bool isNum() const { return t==NUM; }
  bool isStr() const { return t==STR; }  bool isArr() const { return t==ARR; }   bool isObj() const { return t==OBJ; }

  // object access (get returns nullptr if not an object or key missing; set turns a non-object into an object)
  const JVal* get(const char* key) const;
  JVal* get(const char* key);
  JVal& set(const char* key, const JVal& v);        // replaces an existing key in place, else appends
  bool erase(const char* key);
  bool has(const char* key) const { return get(key)!=nullptr; }
  double num(const char* key, double def=0) const;  // number (or bool) member, else def
  int inum(const char* key, int def=0) const;       // num() rounded and clamped to int range
  std::string str(const char* key, const std::string& def="") const;
  bool boolean(const char* key, bool def=false) const;
  // array helpers
  JVal& push(const JVal& v);                        // turns a non-array into an array
  size_t size() const { return t==ARR? a.size() : t==OBJ? o.size() : 0; }
};

// parse text into out. On failure returns false and (if err) sets "line N: message". Never throws.
bool JParse(const std::string& text, JVal& out, std::string* err=nullptr);
// pretty-print. Containers holding only scalars that fit on one line are written inline: [1, 2, 3], {"hp": 5}
std::string JWrite(const JVal& v, int indent=2);
// file helpers (false + *err on failure)
bool JLoadFile(const std::string& path, JVal& out, std::string* err=nullptr);
bool JSaveFile(const std::string& path, const JVal& v, std::string* err=nullptr);
