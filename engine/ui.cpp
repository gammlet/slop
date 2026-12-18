#include "ui.h"

namespace ui{
int S=2, W=720, H=440;
bool mouseDown=false, mouseReleased=false, rightDown=false, midDown=false;
Vector2 screenMouse{0,0};
static const void* active=nullptr; static float dragX=0, dragV=0; static bool moved=false;
static const void* focus=nullptr; static string editBuf; static bool editNum=false;
static string status; static Color statusC=P::good; static double statusT=0;

void Begin(){
  W=GetScreenWidth()/S; H=GetScreenHeight()/S;
  screenMouse=GetMousePosition(); MV={screenMouse.x/S, screenMouse.y/S};
  LCLK=IsMouseButtonPressed(MOUSE_BUTTON_LEFT); RCLK=IsMouseButtonPressed(MOUSE_BUTTON_RIGHT); WHEEL=GetMouseWheelMove();
  mouseDown=IsMouseButtonDown(MOUSE_BUTTON_LEFT); mouseReleased=IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
  rightDown=IsMouseButtonDown(MOUSE_BUTTON_RIGHT); midDown=IsMouseButtonDown(MOUSE_BUTTON_MIDDLE);
  if(!mouseDown&&active&&!editNum) active=nullptr;
}
bool Dragging(){ return active!=nullptr&&moved; }
bool Typing(){ return focus!=nullptr; }
bool InRect(Rectangle r){ return CheckCollisionPointRec(MV,r); }
void Status(const string& s, Color c){ status=s; statusC=c; statusT=GetTime(); }
void DrawStatus(float x, float y){ if(!status.empty()&&GetTime()-statusT<6) Tx(status,x,y,statusC); }
void Label(float x, float y, const string& s, Color c){ Tx(s,x,y,c); }
void Sep(float x, float y, float w){ DrawRectangle((int)x,(int)y,(int)w,1,P::line); }

bool Toggle(Rectangle r, const string& label, bool& on){
  bool h=Hover(r); DrawRectangleRec(r,h?P::panel2:P::panel); DrawRectangleLinesEx(r,1,on?P::acc:(h?P::dim:P::line));
  Rectangle b{r.x+3,r.y+(r.height-7)/2,7,7}; DrawRectangleLinesEx(b,1,P::dim); if(on) DrawRectangle((int)b.x+2,(int)b.y+2,3,3,P::acc);
  Tx(label,r.x+14,r.y+(r.height-10)/2+1,on?WHITE:P::ink);
  if(h&&LCLK){ EatClick(); on=!on; return true; } return false;
}
bool Tab(Rectangle r, const string& label, bool on){
  bool h=Hover(r); DrawRectangleRec(r,on?P::panel2:P::panel); DrawRectangleLinesEx(r,1,on?P::acc:P::line);
  if(on) DrawRectangle((int)r.x,(int)(r.y+r.height-2),(int)r.width,2,P::acc);
  TxC(label,r.x+r.width/2,r.y+(r.height-10)/2+1,on?WHITE:(h?P::ink:P::dim));
  if(h&&LCLK){ EatClick(); return true; } return false;
}
static string Fmt(float v,int dec){ char b[32]; snprintf(b,sizeof b,"%.*f",dec,v); return b; }
static bool EditKeys(string& s, bool numeric){ // returns true when Enter pressed
  int ch; while((ch=GetCharPressed())>0){ if(ch<32||ch>126) continue; if(numeric&&!(isdigit(ch)||ch=='.'||ch=='-')) continue; if(s.size()<120) s+=(char)ch; }
  if((IsKeyPressed(KEY_BACKSPACE)||IsKeyPressedRepeat(KEY_BACKSPACE))&&!s.empty()) s.pop_back();
  return IsKeyPressed(KEY_ENTER)||IsKeyPressed(KEY_KP_ENTER);
}
static bool NumImpl(const void* id, Rectangle r, const string& label, float& v, float step, float mn, float mx, int dec){
 bool changed=false; int lw=label.empty()?0:std::max(TW(label)+4,(int)(r.width*0.38f));
  Rectangle box{r.x+lw,r.y,r.width-lw,r.height};
  if(lw) Tx(label,r.x,r.y+(r.height-10)/2+1,P::dim);
  bool h=Hover(box);
  if(focus==id){
    DrawRectangleRec(box,{10,10,12,255}); DrawRectangleLinesEx(box,1,P::acc);
    Tx(editBuf+((int)(GetTime()*2)%2?"_":""),box.x+3,box.y+(box.height-10)/2+1,WHITE);
    if(EditKeys(editBuf,true)){ float nv=(float)atof(editBuf.c_str()); nv=std::max(mn,std::min(mx,nv)); if(nv!=v){ v=nv; changed=true; } focus=nullptr; editNum=false; active=nullptr; }
    else if(IsKeyPressed(KEY_ESCAPE)||(LCLK&&!h)){ focus=nullptr; editNum=false; active=nullptr; }
    return changed;
  }
  if(h&&LCLK){ EatClick(); active=id; dragX=MV.x; dragV=v; moved=false; }
  if(active==id&&mouseDown){
    float dx=MV.x-dragX; if(fabsf(dx)>2) moved=true;
    if(moved){ float nv=dragV+roundf(dx/3.f)*step; nv=std::max(mn,std::min(mx,nv)); nv=roundf(nv/step)*step; if(nv!=v){ v=nv; changed=true; } }
  }
  if(active==id&&mouseReleased&&!moved){ focus=id; editNum=true; editBuf=Fmt(v,dec); }
  if(h&&WHEEL!=0&&!focus){ float nv=std::max(mn,std::min(mx,v+(WHEEL>0?step:-step))); if(nv!=v){ v=nv; changed=true; } WHEEL=0; }
  DrawRectangleRec(box,(h||active==id)?P::panel2:Color{14,15,18,255}); DrawRectangleLinesEx(box,1,active==id?P::acc:P::line);
  if(h) SetMouseCursor(MOUSE_CURSOR_RESIZE_EW);
  TxC(Fmt(v,dec),box.x+box.width/2,box.y+(box.height-10)/2+1,P::ink);
  return changed;
}
bool Num(Rectangle r, const string& label, float& v, float step, float mn, float mx, int dec){ return NumImpl(&v,r,label,v,step,mn,mx,dec); }
bool Int(Rectangle r, const string& label, int& v, int mn, int mx){ float f=(float)v; bool c=NumImpl(&v,r,label,f,1,(float)mn,(float)mx,0); if(c) v=(int)lroundf(f); return c; }
bool Text(Rectangle r, string& s, const char* hint){
  const void* id=&s; bool h=Hover(r); bool changed=false;
  if(h&&LCLK){ EatClick(); focus=id; editNum=false; editBuf=s; }
  if(focus==id){
    DrawRectangleRec(r,{10,10,12,255}); DrawRectangleLinesEx(r,1,P::acc);
    bool enter=EditKeys(editBuf,false); if(editBuf!=s){ s=editBuf; changed=true; }
    Tx(s+((int)(GetTime()*2)%2?"_":""),r.x+3,r.y+(r.height-10)/2+1,WHITE);
    if(enter||IsKeyPressed(KEY_ESCAPE)||IsKeyPressed(KEY_TAB)||(LCLK&&!h)) focus=nullptr;
  } else {
    DrawRectangleRec(r,h?P::panel2:Color{14,15,18,255}); DrawRectangleLinesEx(r,1,P::line);
    if(s.empty()&&hint) Tx(hint,r.x+3,r.y+(r.height-10)/2+1,P::faint); else Tx(s,r.x+3,r.y+(r.height-10)/2+1,P::ink);
  }
  return changed;
}
int List(Rectangle r, const vector<string>& items, int sel, int& scroll, int rowH){
  DrawRectangleRec(r,{14,15,18,255}); DrawRectangleLinesEx(r,1,P::line);
  int rows=std::max(1,(int)((r.height-2)/rowH)); int maxS=std::max(0,(int)items.size()-rows);
  if(Hover(r)&&WHEEL!=0){ scroll-=(int)(WHEEL*2); WHEEL=0; }
  scroll=std::max(0,std::min(maxS,scroll)); int clicked=-1;
  BeginScissorMode((int)r.x*S,(int)r.y*S,(int)r.width*S,(int)r.height*S);
  for(int i=0;i<rows&&scroll+i<(int)items.size();i++){ int k=scroll+i; Rectangle rr{r.x+1,r.y+1+i*rowH,r.width-2,(float)rowH};
    bool h=Hover(rr); if(k==sel) DrawRectangleRec(rr,{60,36,24,255}); else if(h) DrawRectangleRec(rr,P::panel2);
    Tx(items[k],rr.x+3,rr.y+(rowH-10)/2+1,k==sel?WHITE:P::ink);
    if(h&&LCLK){ EatClick(); clicked=k; } }
  EndScissorMode();
  if((int)items.size()>rows){ float f=(float)rows/items.size(); float th=std::max(8.f,(r.height-2)*f); float ty=r.y+1+(r.height-2-th)*(maxS?scroll/(float)maxS:0);
    DrawRectangle((int)(r.x+r.width-3),(int)ty,2,(int)th,P::faint); }
  return clicked;
}
bool Swatch(Rectangle r, Color c, bool sel){ bool h=Hover(r); DrawRectangleRec(r,c); DrawRectangleLinesEx(r,1,sel?WHITE:(h?P::ink:P::line)); if(h&&LCLK){ EatClick(); return true; } return false; }
bool Cycle(Rectangle r, const string& label, int& v, int n, const char* const* names){
  bool ch=false; float bw=12;
  if(Btn({r.x,r.y,bw,r.height},"<")){ v=(v+n-1)%n; ch=true; }
  if(Btn({r.x+r.width-bw,r.y,bw,r.height},">")){ v=(v+1)%n; ch=true; }
  Rectangle m{r.x+bw+1,r.y,r.width-2*bw-2,r.height}; DrawRectangleRec(m,{14,15,18,255}); DrawRectangleLinesEx(m,1,P::line);
  string s=label.empty()?string(names[v]):label+": "+names[v]; TxC(s,m.x+m.width/2,m.y+(m.height-10)/2+1,P::ink);
  if(Hover(m)&&LCLK){ EatClick(); v=(v+1)%n; ch=true; }
  return ch;
}
}
