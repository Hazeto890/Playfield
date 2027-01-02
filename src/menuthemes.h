// Other looks for the menu / overlay. Classic (theme 0) is drawn in main.cpp; these share its items and actions.
// Every theme places the same things: the menu entries, the media player (index nm) and the volume (nm + 1).
// The D-pad moves between them by where they are on screen, so a new layout needs no navigation code.
static std::vector<D2D1_RECT_F> menuBox;      // set while drawing; an empty box cannot be selected
static bool volUpright;                        // the volume slider stands vertically
struct Fam { int was; Fam(int f) : was(fam) { fam = f; } ~Fam() { fam = was; } };   // a text style for one block
static bool shown_(const D2D1_RECT_F& r) { return r.right > r.left; }
static float say(const wstring& s, float size, UINT32 c, float x, float cy, const wchar_t* family = nullptr) {
    centred(s, family, size, c, x, cy, 1); return centred(s, family, size, c, 0, 0, 1, true);
}
static void sayMid(const wstring& s, float size, UINT32 c, float mx, float cy, const wchar_t* family = nullptr) {
    say(s, size, c, mx - centred(s, family, size, c, 0, 0, 1, true) / 2, cy, family);
}
static void icon(int act, float size, UINT32 c, float mx, float cy) {
    const wchar_t* g = act == 0 ? L"\xE768" : act == 1 ? L"\xE713" : act == 2 ? L"\xE72C" : act == 3 ? L"\xE710" : act == 4 ? L"\xE8B7"
        : act == 5 ? L"\xE921" : act == 6 ? L"\xE7E8" : act == 7 ? L"\xE80F" : act == 8 ? L"\xE9D2" : act == 9 ? L"\xE711" : act == 10 ? L"\xE7FC"
        : act == 11 ? L"\xE7C4" : act == 12 ? L"\xE9D9" : act == 13 ? L"\xE8F1" : L"\xE72B";
    sayMid(g, size, c, mx, cy, L"Segoe MDL2 Assets");
}
static void within(const wstring& s, float size, UINT32 c, D2D1_RECT_F r) {      // one line, cut at the box
    rt->PushAxisAlignedClip(r, D2D1_ANTIALIAS_MODE_ALIASED);
    say(s, size, c, r.left, (r.top + r.bottom) / 2);
    rt->PopAxisAlignedClip();
}
static void outline(ID2D1SolidColorBrush* b, D2D1_RECT_F r, float rad, UINT32 c, float width, float a = 1) {
    b->SetColor(D2D1::ColorF(c, a)); rt->DrawRoundedRectangle({r, rad, rad}, b, width);
}
// The media card, fitted to whatever box a theme gives it (at least about 200 tall).
static void mediaCard(ID2D1SolidColorBrush* b, D2D1_RECT_F r, float rad, UINT32 back, float alpha, bool on) {
    fill(b, r, rad, back, alpha);
    if (on) outline(b, r, rad, pickColour(menuSel), 4);
    const float w = r.right - r.left, side = std::min(96.f, (r.bottom - r.top) * .4f);
    float tx = r.left + 20;
    auto art = covers.find(950000);
    if (!mediaTitle.empty() && art != covers.end() && art->second) { rt->DrawBitmap(art->second, D2D1::RectF(tx, r.top + 16, tx + side, r.top + 16 + side)); tx += side + 16; }
    within(mediaTitle.empty() ? wstring(L"Nothing playing") : mediaTitle, 21, 0xf5f5f5, {tx, r.top + 18, r.right - 18, r.top + 48});
    within(mediaArtist, 15, 0xb8bcc4, {tx, r.top + 50, r.right - 18, r.top + 74});
    const float py = r.top + 16 + side + 12, frac = mediaEnd ? std::min(1.f, mediaPos / (float)mediaEnd) : 0;
    fill(b, {r.left + 20, py, r.right - 20, py + 5}, 2, 0xffffff, .2f);
    if (frac > 0) fill(b, {r.left + 20, py, r.left + 20 + (w - 40) * frac, py + 5}, 2, accent, 1);
    const wchar_t* glyph[] = {L"-10", L"\xE892", mediaPlaying ? L"\xE769" : L"\xE768", L"\xE893", L"+10"};
    const float step = std::min(88.f, (w - 30) / 5), cy = r.bottom - 40;
    for (int i = 0; i < 5; i++) {
        const float cx = (r.left + r.right) / 2 + (i - 2) * step, rr = i == 2 ? 29.f : 25.f;
        b->SetColor(i == 2 ? D2D1::ColorF(accent) : D2D1::ColorF(0xffffff, .09f)); rt->FillEllipse({{cx, cy}, rr, rr}, b);
        if (on && mbtn == i) { b->SetColor(D2D1::ColorF(pickColour(menuSel))); rt->DrawEllipse({{cx, cy}, rr + 5, rr + 5}, b, 4); }
        sayMid(glyph[i], 18, i == 2 ? inkOn(accent) : 0xf5f5f5, cx, cy, glyph[i][0] > 0xE000 ? L"Segoe MDL2 Assets" : nullptr);
    }
}
// A slider that fills its box: left to right, or bottom to top when upright.
static void volumeBar(ID2D1SolidColorBrush* b, D2D1_RECT_F r, float rad, UINT32 back, float alpha, UINT32 level, bool on) {
    const float v = volume(0);
    fill(b, r, rad, back, alpha);
    D2D1_RECT_F f = r;
    if (volUpright) f.top = r.bottom - (r.bottom - r.top) * v; else f.right = r.left + (r.right - r.left) * v;
    rt->PushAxisAlignedClip(f, D2D1_ANTIALIAS_MODE_ALIASED);             // keeps the rounded corners at low levels
    fill(b, r, rad, level, 1);
    rt->PopAxisAlignedClip();
    if (on) outline(b, {r.left - 4, r.top - 4, r.right + 4, r.bottom + 4}, rad + 4, pickColour(menuSel), 4);
    const float ix = volUpright ? (r.left + r.right) / 2 : r.left + 32, iy = volUpright ? r.bottom - 34 : (r.top + r.bottom) / 2;
    const bool under = volUpright ? v > .14f : v * (r.right - r.left) > 48;
    sayMid(v <= 0 ? L"\xE74F" : L"\xE767", 24, under ? inkOn(level) : 0xf5f5f5, ix, iy, L"Segoe MDL2 Assets");
    const wstring pct = std::to_wstring((int)(v * 100 + .5f));
    if (volUpright) sayMid(pct, 18, v > .9f ? inkOn(level) : 0xf5f5f5, ix, r.top + 24);
    else sayMid(pct, 18, v > .92f ? inkOn(level) : 0xf5f5f5, r.right - 34, iy);
}
#include "customtheme.h"
static void drawThemedMenu(float W, ID2D1SolidColorBrush* b) {
    const auto items = menuItems(); const int n = (int)items.size();
    const bool player = !(state == INGAME && overlayPlayer == 2), lib = state == MENU && libMenu;
    const wstring title = lib ? L"Library" : L"Menu";
    const UINT32 sel_ = pickColour(menuSel);
    const float in = 1 - (1 - page) * (1 - page), off = 1 - in;          // slide-in
    menuBox.assign(n + 4, D2D1::RectF(0, 0, 0, 0));
    volUpright = menuTheme == 5;
    auto dim = [&](float a) { fill(b, {0, 0, W, 1080}, 0, 0, a * in); };
    auto media = [&](D2D1_RECT_F r, float rad, UINT32 back, float alpha) {
        if (!player) return;
        menuBox[n] = r; mediaCard(b, r, rad, back, alpha, item == n);
    };
    auto vol = [&](D2D1_RECT_F r, float rad, UINT32 back, float alpha, UINT32 level) {
        menuBox[n + 1] = r; volumeBar(b, r, rad, back, alpha, level, item == n + 1);
    };
    if (menuTheme == 7) drawCustomMenu(W, b, items, player, in);
    else if (menuTheme == 1) {                             // PS5: a row of round icons along the bottom
        fade2({0, 300, W, 1080}, {0, 300}, {0, 1080}, 0, 0, 0, .93f * in);
        const float step = std::min(128.f, (W - 80) / n), y = 955 + off * 160;
        for (int i = 0; i < n; i++) {
            const float x = W / 2 + (i - (n - 1) / 2.f) * step;
            const bool on = i == item; const float rr = on ? 46.f : 36.f;
            menuBox[i] = {x - 46, y - 46, x + 46, y + 46};
            b->SetColor(D2D1::ColorF(0xffffff, on ? 1.f : .13f)); rt->FillEllipse({{x, y}, rr, rr}, b);
            icon(items[i].act, on ? 32.f : 26.f, on ? 0x101014 : 0xf5f5f5, x, y);
            if (on) Fam(11), sayMid(items[i].label, 22, 0xffffff, x, y - 72);
        }
        if (lib) sayMid(title, 30, 0xffffff, W / 2, 500);
        const float lift = off * 200;
        media({W / 2 - 500, 560 + lift, W / 2 + 80, 820 + lift}, 14, 0x1b1d24, .94f);
        const float vx = player ? W / 2 + 100 : W / 2 - 200;
        vol({vx, 756 + lift, vx + 400, 820 + lift}, 14, 0x1b1d24, .94f, 0xe8e8ee);
    } else if (menuTheme == 2) {                           // Xbox guide: a dark blade on the left
        dim(.45f);
        const float x = -off * 640;
        fill(b, {x, 0, x + 620, 1080}, 0, 0x101010, .96f);
        fill(b, {x, 0, x + 620, 8}, 0, sel_, 1);
        say(title, 36, 0xffffff, x + 44, 82);
        for (int i = 0; i < n; i++) {
            const float y = 132 + i * 72.f;
            const D2D1_RECT_F r = menuBox[i] = {x + 30, y, x + 590, y + 66};
            const bool on = i == item;
            fill(b, r, 4, on ? 0x333333 : 0x1c1c1c, 1);
            if (on) { fill(b, {r.left, r.top, r.left + 8, r.bottom}, 0, sel_, 1); outline(b, r, 4, 0xffffff, 3); }
            icon(items[i].act, 24, on ? 0xffffff : 0xc0c0c0, r.left + 48, y + 33);
            Fam(11), say(items[i].label, 23, on ? 0xffffff : 0xd0d0d0, r.left + 90, y + 33);
        }
        media({x + 30, 668, x + 590, 904}, 4, 0x1c1c1c, 1);
        vol({x + 30, 924, x + 590, 988}, 4, 0x1c1c1c, 1, sel_);
    } else if (menuTheme == 3) {                           // Steam: slate side menu in capitals
        dim(.55f);
        const float x = -off * 470;
        fill(b, {x, 0, x + 450, 1080}, 0, 0x171d25, .98f);
        say(title, 20, 0x67c1f5, x + 44, 84);
        for (int i = 0; i < n; i++) {
            const float y = 130 + i * 68.f;
            const D2D1_RECT_F r = menuBox[i] = {x, y, x + 450, y + 60};
            const bool on = i == item;
            if (on) fade2(r, {r.left, y}, {r.right, y}, 0x4a5566, 1, 0x4a5566, .15f);
            if (on) fill(b, {x, y, x + 5, y + 60}, 0, sel_, 1);
            wstring up = items[i].label; CharUpperW(&up[0]);
            Fam(11), say(up, 24, on ? 0xffffff : 0x8f98a0, x + 44, y + 30);
        }
        const float rx = W - 620 + off * 700;
        media({rx, 690, rx + 580, 920}, 4, 0x23262e, .97f);
        vol({rx, 940, rx + 580, 1002}, 4, 0x23262e, .97f, 0x1a9fff);
    } else if (menuTheme == 4) {                           // Windows 8 Start: flat colour tiles
        fill(b, {0, 0, W, 1080}, 0, 0x1d0a4e, .97f * in);
        say(lib ? L"Library" : L"Start", 58, 0xffffff, 120 + off * 200, 130);
        const UINT32 hues[] = {0x2d89ef, 0x00a300, 0xda532c, 0x7e3878, 0x00aba9, 0x2b5797, 0xb91d47, 0xe3a21a};
        const float x0 = 120 + off * 320;
        for (int i = 0; i < n; i++) {
            const float x = x0 + (i / 3) * 260.f, y = 220 + (i % 3) * 190.f;
            const D2D1_RECT_F r = menuBox[i] = {x, y, x + 250, y + 180};
            const bool on = i == item;
            const D2D1_RECT_F big = on ? D2D1::RectF(x - 5, y - 5, x + 255, y + 185) : r;
            fill(b, big, 0, hues[(items[i].act + 7) % 8], 1);
            if (on) outline(b, big, 0, 0xffffff, 5);
            icon(items[i].act, 52, 0xffffff, x + 125, y + 78);
            Fam(11), say(items[i].label, 19, 0xffffff, x + 14, y + 154);
        }
        const float sx = x0 + ((n + 2) / 3) * 260.f + 30, sw = std::min(520.f, W - 40 - sx + off * 320);
        media({sx, 220, sx + sw, 590}, 0, 0x2b5797, 1);
        vol({sx, 600, sx + sw, 780}, 0, 0x004a4a, 1, 0x00aba9);
    } else if (menuTheme == 5) {                           // iOS Control Center: rounded modules, top right
        dim(.4f);
        const float x0 = W - 720, y0 = 110 - off * 120;
        for (int i = 0; i < n; i++) {
            const float x = x0 + (i % 4) * 170.f, y = y0 + (i / 4) * 170.f;
            const D2D1_RECT_F r = menuBox[i] = {x, y, x + 150, y + 150};
            const bool on = i == item;
            fill(b, r, 38, on ? 0xffffff : 0x22242c, on ? .96f : .82f);
            if (on) outline(b, {x - 4, y - 4, x + 154, y + 154}, 42, sel_, 4);
            icon(items[i].act, 40, on ? 0x14161c : 0xffffff, x + 75, y + 60);
            Fam buttonFont(11);
            wstring label = items[i].label;                 // two short lines when the name is long
            const size_t gap = label.find(L' ');
            if (gap != wstring::npos && centred(label, 0, 16, 0, 0, 0, 1, true) > 136) {
                sayMid(label.substr(0, gap), 16, on ? 0x14161c : 0xe8e8ee, x + 75, y + 108);
                sayMid(label.substr(gap + 1), 16, on ? 0x14161c : 0xe8e8ee, x + 75, y + 128);
            } else sayMid(label, 16, on ? 0x14161c : 0xe8e8ee, x + 75, y + 118);
        }
        const float my = y0 + ((n + 3) / 4) * 170.f + 4;
        media({x0, my, x0 + 490, my + 340}, 38, 0x22242c, .82f);
        vol({x0 + 510, my, x0 + 660, my + 340}, 38, 0x22242c, .82f, 0xf2f2f7);
    } else {                                               // Android quick settings: a shade pulled from the top
        dim(.5f);
        const float x0 = W / 2 - 450, up = -off * 500, rows = (float)((n + 1) / 2);
        const float end = 238 + rows * 108 + (player ? 240 : 10);
        fill(b, {x0, -60 + up, x0 + 900, end + up}, 40, 0x1a1c21, .98f);
        say(title, 30, 0xe3e2e6, x0 + 40, 70 + up);
        vol({x0 + 30, 130 + up, x0 + 870, 198 + up}, 34, 0x33353d, 1, accent);
        for (int i = 0; i < n; i++) {
            const float x = x0 + 30 + (i % 2) * 428.f, y = 224 + (i / 2) * 108.f + up;
            const D2D1_RECT_F r = menuBox[i] = {x, y, x + 412, y + 94};
            const bool on = i == item;
            fill(b, r, on ? 28.f : 47.f, on ? sel_ : 0x33353d, 1);
            icon(items[i].act, 28, on ? inkOn(sel_) : 0xe3e2e6, x + 52, y + 47);
            Fam(11), say(items[i].label, 22, on ? inkOn(sel_) : 0xe3e2e6, x + 96, y + 47);
        }
        const float my = 232 + rows * 108 + up;
        media({x0 + 30, my, x0 + 870, my + 220}, 28, 0x2a2c33, 1);
    }
    if (item >= n && !shown_(menuBox[item])) item = 0;
}
// True when a themed menu handled the D-pad.
static bool themeNav(int dx, int dy) {
    if (!menuTheme || (state != MENU && state != INGAME)) return false;
    const int n = (int)menuItems().size();
    if ((int)menuBox.size() != n + 4 || item >= (int)menuBox.size()) return true;      // not drawn yet
    if (item == n && dx && mbtn + dx >= 0 && mbtn + dx <= 4) { mbtn += dx; redraw(); return true; }
    if (item == n + 1 && (volUpright ? dy : dx)) { volume((volUpright ? -dy : dx) * .05f); redraw(); return true; }
    const D2D1_RECT_F a = menuBox[item];
    // The nearest box that way; past the edge, the farthest one on the other side.
    int next = -1, round = -1; float best = 1e9f, wrapBest = 1e9f;
    for (int i = 0; i < (int)menuBox.size(); i++) {
        const D2D1_RECT_F& c = menuBox[i];
        if (i == item || !shown_(c)) continue;
        const float ox = (c.left + c.right - a.left - a.right) / 2, oy = (c.top + c.bottom - a.top - a.bottom) / 2;
        const float along = dx ? ox * dx : oy * dy;
        const float apart = std::max(0.f, dx ? std::max(c.top - a.bottom, a.top - c.bottom) : std::max(c.left - a.right, a.left - c.right));
        const float score = along + apart * 3 + std::abs(dx ? oy : ox) * .3f;
        if (along > 5) { if (score < best) { best = score; next = i; } }
        else if (along < -5 && apart <= 0 && score < wrapBest) { wrapBest = score; round = i; }
    }
    if (next < 0) next = round;
    if (next >= 0) { if (next == n) mbtn = 2; item = next; redraw(); }
    return true;
}
