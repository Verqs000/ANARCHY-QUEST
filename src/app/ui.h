#pragma once
struct ImFont; struct HWND__;
namespace anarchy::ui {
void init(float scale, int page); void frame(); void shutdown(); bool wantsAnimation(); bool confirmClose();   // confirmClose: true = the window may close now
void loadFonts(float scale); void style(float scale);
}
