// VOIDHAUL engine - small immediate-mode UI on top of the game's widgets (Tx/Btn/PanelR, virtual coords).
// The editor draws its UI into a half-resolution render target that is scaled 2x, exactly like the game.
#pragma once
#include "../src/core.h"

namespace ui{
extern int S;                  // virtual -> screen scale (2)
extern int W, H;               // virtual size of the window
extern bool mouseDown, mouseReleased, rightDown, midDown;
extern Vector2 screenMouse;    // real mouse position (pixels)
void Begin();                  // once per frame: mouse in virtual coords, clicks
bool Dragging();               // a number field is being scrubbed
bool Typing();                 // a text field has focus (editors should ignore shortcuts)
void Status(const string& s, Color c=P::good);   // message in the status bar
void DrawStatus(float x, float y);
bool Toggle(Rectangle r, const string& label, bool& on);
bool Tab(Rectangle r, const string& label, bool on);
// number field: label + value; drag horizontally to scrub, click to type, wheel to step
bool Num(Rectangle r, const string& label, float& v, float step, float mn, float mx, int dec=2);
bool Int(Rectangle r, const string& label, int& v, int mn, int mx);
bool Text(Rectangle r, string& s, const char* hint=nullptr);
// list box; returns clicked index or -1. scroll is kept by the caller
int List(Rectangle r, const vector<string>& items, int sel, int& scroll, int rowH=12);
bool Swatch(Rectangle r, Color c, bool sel);
// option cycler "< label >"
bool Cycle(Rectangle r, const string& label, int& v, int n, const char* const* names);
void Label(float x, float y, const string& s, Color c=P::dim);
void Sep(float x, float y, float w);
bool InRect(Rectangle r);      // mouse over (ignores UIBLOCK)
}
