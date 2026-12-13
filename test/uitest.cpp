// Draws the name card and the controls panel (src/fx.inc) outside the game, for every form, keyboard and both controller families. uitest <H of the game picture, e.g. 1080> <out folder>
// Writes <out>\panel_<type>_<fam>.raw and card_<n>.raw: int32 w, int32 h, then w*h BGRA pixels (premultiplied). uitest_view.py puts them on a background.
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <vector>
#include <algorithm>
#include "../src/fx.inc"
#include "uitest_data.h"
static bool FxDib(FxCtx& c, int w, int h) {
    if (c.px && c.w == w && c.h == h) return true;
    if (c.dc) { SelectObject(c.dc, c.old); DeleteObject(c.bmp); DeleteDC(c.dc); c.dc = nullptr; c.px = nullptr; }
    BITMAPINFO bi; memset(&bi, 0, sizeof(bi)); bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr; c.bmp = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0); if (!c.bmp || !bits) return false;
    c.dc = CreateCompatibleDC(nullptr); c.old = (HBITMAP)SelectObject(c.dc, c.bmp); c.px = (uint32_t*)bits; c.w = w; c.h = h; return true;
}
static void Save(const FxCtx& c, const char* path) { FILE* f = nullptr; if (fopen_s(&f, path, "wb") != 0 || !f) return; int hd[2] = { c.w, c.h }; fwrite(hd, 4, 2, f); fwrite(c.px, 4, (size_t)c.w * c.h, f); fclose(f); }
static uint32_t VkOf(const char* s) { if (!strcmp(s, "VK_LBUTTON")) return 1; if (!strcmp(s, "VK_RBUTTON")) return 2; return (uint32_t)s[1]; }
static const char* PadOfVk(uint32_t vk, int fam) {                   // same table as PadOf / PadName in pad.inc
    const bool ps = fam == 2; static char t[24][16]; static int k = 0; k = (k + 1) % 24;
    const char* x = ps ? "\1" : "X"; const char* y = ps ? "\2" : "Y"; const char* b = ps ? "\3" : "B"; const char* lb = ps ? "L1" : "LB"; const char* rb = ps ? "R1" : "RB"; const char* lt = ps ? "L2" : "LT"; const char* rt = ps ? "R2" : "RT";
    switch (vk) { case 1: return x; case 2: return y; case 'Q': return lb; case 'E': return rb; case 'R': return b; case 'F': return rt; case 'C': return "D-DOWN"; case 'X': return "D-UP"; case '1': return "D-LEFT"; case '2': return "D-RIGHT";
        case '3': _snprintf_s(t[k], sizeof(t[k]), _TRUNCATE, "%s+%s", lt, x); return t[k]; case '4': _snprintf_s(t[k], sizeof(t[k]), _TRUNCATE, "%s+%s", lt, y); return t[k]; case '5': _snprintf_s(t[k], sizeof(t[k]), _TRUNCATE, "%s+%s", lt, b); return t[k];
        case '6': _snprintf_s(t[k], sizeof(t[k]), _TRUNCATE, "%s+%s", lt, lb); return t[k]; case '7': _snprintf_s(t[k], sizeof(t[k]), _TRUNCATE, "%s+%s", lt, rb); return t[k]; case '8': _snprintf_s(t[k], sizeof(t[k]), _TRUNCATE, "%s+%s", lt, rt); return t[k]; case '9': _snprintf_s(t[k], sizeof(t[k]), _TRUNCATE, "%s+D-UP", lt); return t[k]; } return "?";
}
int main(int n, char** a) {
    const int H = n > 1 ? atoi(a[1]) : 1080; const char* out = n > 2 ? a[2] : "."; char p[400];
    FxCtx c;
    for (const TForm& f : kForms) for (int fam = 0; fam < 3; fam++) {
        if (fam && f.type != 741 && f.type != 720 && f.type != 700) continue;                // controller versions of three forms are enough
        PanelRow r[28]; int na = 0, nt = 0;
        for (int i = 0; i < f.n && na < 20; i++) r[na++] = { fam ? PadOfVk(VkOf(f.vk[i]), fam) : f.key[i], f.name[i] };
        nt = na; const bool jump = f.type != 790 || true; if (jump) r[nt++] = { fam ? (fam == 2 ? "\4" : "A") : "SPACE", "Jump" };
        if (f.type != 700) r[nt++] = { fam ? "STICK" : "SHIFT", fam ? "Run (full push)" : "Run" };
        r[nt++] = { fam == 2 ? "L3+R3" : fam ? "LS+RS" : "F10", "Change back" };
        PanelLay L; PanelLayout(H, f.title, r, na, nt - na, L); if (!FxDib(c, L.w, L.h)) return 1; PanelDraw(c, L, f.title, r, na, nt - na, na > 2 ? 2 : -1);
        sprintf_s(p, "%s\\panel_%d_%d.raw", out, f.type, fam); Save(c, p); printf("%s: %dx%d, %d moves\n", f.title, L.w, L.h, na);
    }
    const char* cards[][2] = { { "ATTACK TITAN (EREN)", "Press F10 to transform" }, { "WAR HAMMER TITAN (PREDECESSOR)", "Press both sticks in to transform" }, { "CHANGE BACK FIRST", "Press F10, then F11 picks another Titan" }, { "NOT RIGHT NOW", "Titans can only appear while you are out on a mission" }, { "COLOSSAL TITAN (BERTHOLDT)", "Getting ready..." } };
    FxCtx k; const int cw = (int)(H * 0.64f), ch = (int)(H * 0.092f);
    for (int i = 0; i < 5; i++) { if (!FxDib(k, cw, ch)) return 1; CardDraw(k, cards[i][0], cards[i][1], i < 2 || i == 4 ? (i == 4 ? 2 : i == 0 ? 0 : 7) : 0, i < 2 || i == 4 ? 14 : 0); sprintf_s(p, "%s\\card_%d.raw", out, i); Save(k, p); printf("card %d: %dx%d\n", i, cw, ch); }
    return 0;
}
