#define NOMINMAX
#include <windows.h>
#include <xinput.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <dwmapi.h>
#include <cmath>
#include <shellapi.h>
#include <algorithm>
#include <map>
#include <string>
#include <thread>
#include <vector>
#include "buttons.h"
using std::wstring;

// name, exe or URL, arguments, work dir, cover, background, info
struct Game { wstring f[19], id; };
static std::vector<Game> games;
static int sel;
static HWND win;
static HANDLE running;
static ID2D1Factory* d2d;
static IDWriteFactory* dw;
static IWICImagingFactory* wic;
static ID2D1HwndRenderTarget* rt;
static ID2D1Bitmap* bg;
static int bgFor = -1;
enum State { BROWSE, DETAILS, MENU, LAUNCHING, PLAYING, SETTINGS, OPTIONS, EDIT };
static bool editing, skipChar;
static wstring draft;
struct Field { const wchar_t* label; const wchar_t* key; int col; };   // col -1: accent only
static const Field fields[] = {{L"Name",L"name",0},{L"Platform",L"platform",10},{L"Genres",L"genres",11},{L"Developer",L"developer",12},
    {L"Publisher",L"publisher",13},{L"Release date",L"date",14},{L"Age rating",L"age",15},{L"Status",L"status",16},{L"Install size",L"size",17},
    {L"Description",L"description",7},{L"Play: file or URL",L"path",1},{L"Play: arguments",L"args",2},{L"Play: folder",L"dir",3},
    {L"Play: emulator",L"emulator",18},{L"Accent",L"accent",-1},{L"Accent saturation",L"saturation",-1},{L"Accent lightness",L"lightness",-1}};
static const int FIELDS = 17;
static State state = BROWSE;
static float cam, selX, fade = 1, page = 1;
static ULONGLONG moved, launched, seen;
static int item;
static ID2D1Bitmap* prevBg;
static int oldSel, dir = 1, gen;
static float titleT = 1, pop = 1;
static bool busy, animating;
static ULONGLONG tick, fullAt;
static int columns = 8, shade = 90, hideMouse = 1, unused;
static bool hidden;
static ULONGLONG playStart;
static int playing = -1;
static UINT32 accent = 0xdbbda1;
static std::map<int, UINT32> found;          // accent taken from each cover
static const UINT32 presets[] = {0, 0xdbbda1, 0xe3da4f, 0x4fa3ff, 0x5fd38a, 0xff5c6c, 0xb48cff, 0xf5f5f5};
static const wchar_t* presetNames[] = {L"Auto", L"Sand", L"Gold", L"Blue", L"Green", L"Red", L"Purple", L"White"};          // saved in settings.ini
struct Job { int key, gen; UINT w, h; wstring path; std::vector<BYTE> px; };
static std::map<int, ID2D1Bitmap*> covers;   // only what is on screen

template <class T> static void drop(T*& p) { if (p) p->Release(); p = nullptr; }
static void freeArt() {
    for (auto& c : covers) drop(c.second);
    covers.clear(); drop(bg); drop(prevBg); gen++; bgFor = -1; drop(rt);
}
static wstring here() {
    wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH);
    wstring s = p; return s.substr(0, s.find_last_of(L'\\') + 1);
}
static wstring data() { wstring d = here() + L"data\\"; CreateDirectoryW(d.c_str(), 0); return d; }
static void loadLibrary() {
    HANDLE h = CreateFileW((data() + L"library.tsv").c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (h == INVALID_HANDLE_VALUE) return;
    std::string t(GetFileSize(h, 0), 0); DWORD n = 0;
    ReadFile(h, &t[0], (DWORD)t.size(), &n, 0); CloseHandle(h);
    wstring w(MultiByteToWideChar(CP_UTF8, 0, t.data(), n, 0, 0), 0);
    MultiByteToWideChar(CP_UTF8, 0, t.data(), n, &w[0], (int)w.size());
    Game g; int col = 0;
    for (wchar_t c : w) {
        if (c == 0xFEFF || c == L'\r') continue;
        if (c == L'\t') col++;
        else if (c == L'\n') { g.id = g.f[0]; if (!g.f[0].empty()) games.push_back(g); g = Game(); col = 0; }
        else if (col < 19) g.f[col] += c;
    }
    if (!g.f[0].empty()) games.push_back(g);
}
// Decode on a worker thread, straight to the drawn size: input never waits.
static void decode(Job* j, HWND to) {
    CoInitializeEx(0, COINIT_MULTITHREADED);
    IWICImagingFactory* fac = 0; IWICBitmapDecoder* d = 0; IWICBitmapFrameDecode* f = 0;
    IWICBitmapScaler* s = 0; IWICFormatConverter* c = 0;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, 0, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (void**)&fac))
        && SUCCEEDED(fac->CreateDecoderFromFilename(j->path.c_str(), 0, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &d))
        && SUCCEEDED(d->GetFrame(0, &f))) {
        fac->CreateBitmapScaler(&s); fac->CreateFormatConverter(&c);
        j->px.resize(j->w * j->h * 4);
        if (FAILED(s->Initialize(f, j->w, j->h, WICBitmapInterpolationModeFant)) ||
            FAILED(c->Initialize(s, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, 0, 0, WICBitmapPaletteTypeCustom)) ||
            FAILED(c->CopyPixels(0, j->w * 4, (UINT)j->px.size(), j->px.data()))) j->px.clear();
    }
    drop(c); drop(s); drop(f); drop(d); drop(fac);
    CoUninitialize();
    if (!PostMessageW(to, WM_APP + 1, 0, (LPARAM)j)) delete j;
}
static wstring get(int i, const wchar_t* key, const wstring& def) {
    static wchar_t v[8192];
    GetPrivateProfileStringW(games[i].id.c_str(), key, def.c_str(), v, 8192, (data() + L"edits.ini").c_str());
    return v;
}
static void put(int i, const wchar_t* key, const wstring& v) {
    wstring file = data() + L"edits.ini";
    HANDLE h = CreateFileW(file.c_str(), GENERIC_WRITE, 0, 0, CREATE_NEW, 0, 0);
    if (h != INVALID_HANDLE_VALUE) { DWORD n; WriteFile(h, "\xff\xfe", 2, &n, 0); CloseHandle(h); }
    WritePrivateProfileStringW(games[i].id.c_str(), key, v.c_str(), file.c_str());
}
static void applyEdits() {
    for (int i = 0; i < (int)games.size(); i++) {
        if (games[i].id.empty()) games[i].id = games[i].f[0];
        for (const Field& f : fields) if (f.col >= 0) games[i].f[f.col] = get(i, f.key, games[i].f[f.col]);
    }
}
static UINT32 dominant(const std::vector<BYTE>& px) {
    std::vector<float> score(4096); int best = -1; float top = 0;
    for (size_t i = 0; i + 3 < px.size(); i += 16) {
        int b = px[i], g = px[i + 1], r = px[i + 2], hi = std::max({r, g, b}), c = hi - std::min({r, g, b});
        if (hi < 70 || c < 40) continue;
        int k = (r >> 4) << 8 | (g >> 4) << 4 | b >> 4;
        if ((score[k] += (float)c * c) > top) { top = score[k]; best = k; }
    }
    return best < 0 ? 0xdbbda1 : ((best >> 8) * 17) << 16 | ((best >> 4 & 15) * 17) << 8 | (best & 15) * 17;
}
// Preset or cover colour, or a per-game override in data\accents.ini, then adjusted.
static UINT32 accentFor(int i) {
    wstring a = get(i, L"accent", L"0");
    int p = _wtoi(a.c_str()) & 7;
    int sat = _wtoi(get(i, L"saturation", L"0").c_str()), light = _wtoi(get(i, L"lightness", L"0").c_str());
    UINT32 c = a[0] == L'#' ? wcstoul(a.c_str() + 1, 0, 16) : p ? presets[p] : found.count(i) ? found[i] : 0xdbbda1;
    float v[3] = {float(c >> 16 & 255), float(c >> 8 & 255), float(c & 255)};
    float luma = .299f * v[0] + .587f * v[1] + .114f * v[2], l = light / 100.f;
    UINT32 out = 0;
    for (float x : v) {
        x = luma + (x - luma) * (1 + sat / 100.f);
        x = l < 0 ? x * (1 + l) : x + (255 - x) * l;
        out = out << 8 | (UINT32)std::max(0.f, std::min(255.f, x));
    }
    return out;
}
static void request(int key, const wstring& path, UINT w, UINT h) {
    busy = true;
    wstring full = path.size() > 1 && path[1] == L':' ? path : data() + path;
    std::thread(decode, new Job{key, gen, w, h, full, {}}, win).detach();
}
static void arrived(Job* j) {
    busy = false;
    if (j->gen == gen && rt) {
        ID2D1Bitmap* b = 0;
        if (!j->px.empty()) rt->CreateBitmap(D2D1::SizeU(j->w, j->h), j->px.data(), j->w * 4,
            D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &b);
        if (j->key >= 0) { covers[j->key] = b; if (!j->px.empty()) found[j->key] = dominant(j->px); if (j->key == sel) accent = accentFor(sel); }
        else { drop(prevBg); prevBg = bg; bg = b; fade = 0; }
        InvalidateRect(win, 0, FALSE);
    }
    delete j;
}
static void text(const wstring& s, float size, bool bold, UINT32 rgb, D2D1_RECT_F r, float a = 1) {
    IDWriteTextFormat* f = 0; ID2D1SolidColorBrush* b = 0;
    dw->CreateTextFormat(L"Segoe UI", 0, bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
        DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", &f);
    rt->CreateSolidColorBrush(D2D1::ColorF(rgb, a), &b);
    if (f && b) rt->DrawTextW(s.c_str(), (UINT32)s.size(), f, r, b, D2D1_DRAW_TEXT_OPTIONS_CLIP);
    drop(f); drop(b);
}
static int shownCount(float) { return columns; }
static float camTarget(float W) {
    static int first;
    int n = columns, mid = n / 2;
    if (sel - first > mid) first = sel - mid;
    if (sel < first) first = sel;
    first = std::max(0, std::min(first, (int)games.size() - n));
    return (float)first;
}
static void redraw() { InvalidateRect(win, 0, FALSE); }
// Icon plus label; returns where the next hint starts.
static float hint(float x, Btn id, const wchar_t* s) {
    drawButton(rt, dw, id, x, 1045);
    text(s, 20, false, 0xf5f5f5, {x + 50, 1031, x + 250, 1062});
    return x + 80 + lstrlenW(s) * 11;
}
static ULONGLONG unixNow() {
    FILETIME f; GetSystemTimeAsFileTime(&f);
    return (((ULONGLONG)f.dwHighDateTime << 32 | f.dwLowDateTime) / 10000000) - 11644473600ULL;
}
static ULONGLONG stat(int i, const wchar_t* key, int column) {
    wchar_t v[32];
    GetPrivateProfileStringW(games[i].id.c_str(), key, games[i].f[column].c_str(), v, 32, (data() + L"stats.ini").c_str());
    return wcstoull(v, 0, 10);
}
static void record(int i, ULONGLONG add) {
    wstring file = data() + L"stats.ini";
    HANDLE h = CreateFileW(file.c_str(), GENERIC_WRITE, 0, 0, CREATE_NEW, 0, 0);   // UTF-16 keeps any title
    if (h != INVALID_HANDLE_VALUE) { DWORD n; WriteFile(h, "\xff\xfe", 2, &n, 0); CloseHandle(h); }
    ULONGLONG total = stat(i, L"seconds", 8) + add;
    WritePrivateProfileStringW(games[i].id.c_str(), L"seconds", std::to_wstring(total).c_str(), file.c_str());
    WritePrivateProfileStringW(games[i].id.c_str(), L"last", std::to_wstring(unixNow()).c_str(), file.c_str());
}
static wstring played(int i) {
    ULONGLONG t = stat(i, L"seconds", 8), last = stat(i, L"last", 9);
    wstring r = L"Played " + std::to_wstring(t / 3600) + L"h " + std::to_wstring(t / 60 % 60) + L"m";
    if (!last) return r + L"  •  Never launched";
    ULONGLONG d = unixNow() > last ? unixNow() - last : 0;
    const ULONGLONG size[] = {31536000, 2592000, 86400, 3600, 60};
    const wchar_t* unit[] = {L" year", L" month", L" day", L" hour", L" minute"};
    for (int u = 0; u < 5; u++)
        if (d >= size[u]) return r + L"  •  " + std::to_wstring(d / size[u]) + unit[u] + (d / size[u] > 1 ? L"s ago" : L" ago");
    return r + L"  •  Just now";
}
static void paint(RECT dirty) {
    RECT rc; GetClientRect(win, &rc);
    // Software target: artwork stays in system memory, not in VRAM.
    if (!rt) d2d->CreateHwndRenderTarget(D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        D2D1::PixelFormat(), 96, 96), D2D1::HwndRenderTargetProperties(win, D2D1::SizeU(rc.right, rc.bottom), D2D1_PRESENT_OPTIONS_RETAIN_CONTENTS), &rt);
    if (!rt) return;
    float k = rc.bottom / 1080.f, W = rc.right / k;
    ID2D1SolidColorBrush* b = 0;
    rt->BeginDraw();
    rt->SetTransform(D2D1::Matrix3x2F::Identity());
    rt->PushAxisAlignedClip(D2D1::RectF((float)dirty.left, (float)dirty.top, (float)dirty.right, (float)dirty.bottom), D2D1_ANTIALIAS_MODE_ALIASED);
    rt->SetTransform(D2D1::Matrix3x2F::Scale(k, k));
    rt->Clear(D2D1::ColorF(0x141414));
    rt->CreateSolidColorBrush(D2D1::ColorF(0, .5f), &b);
    auto box = [&](D2D1_RECT_F r, UINT32 rgb, float a) { b->SetColor(D2D1::ColorF(rgb, a)); rt->FillRectangle(r, b); };
    SYSTEMTIME t; GetLocalTime(&t); wchar_t clock[8]; wsprintfW(clock, L"%02d:%02d", t.wHour, t.wMinute);
    if (games.empty()) text(L"No library.tsv found. Run export.ps1 in Playnite.", 32, false, 0xf5f5f5, {80, 80, W, 200});
    else {
        const Game& g = games[sel];
        D2D1_RECT_F all = D2D1::RectF(0, 0, W, 1080);
        if (prevBg && fade < 1) rt->DrawBitmap(prevBg, all);
        if (bg) rt->DrawBitmap(bg, all, fade);
        float slide = (1 - page) * 40;
        if (state == LAUNCHING || state == PLAYING) {
            box({0, 0, W, 1080}, 0, .7f);
            text(g.f[0], 56, true, 0xf5f5f5, {80, 880, W - 80, 960});
            int dots = (int)(GetTickCount64() / 400 % 4);
            text(L"Launching" + wstring(dots, L'.'), 24, false, accent, {80, 960, W, 1000});
            hint(80, Btn::B, L"Back");
        } else if (state == DETAILS) {
            box({0, 0, W, 1080}, 0, .65f * page);
            text(g.f[0], 56, true, 0xf5f5f5, {80, 140 + slide, W - 80, 220 + slide});
            text(g.f[10] + L"  •  " + g.f[12] + L"  •  " + g.f[14] + L"  •  " + g.f[11], 22, false, accent, {80, 230 + slide, W - 80, 265 + slide});
            text(played(sel) + L"  •  " + g.f[15] + L"  •  " + g.f[17] + L"  •  " + g.f[16], 22, false, accent, {80, 268 + slide, W - 80, 300 + slide});
            text(g.f[7], 24, false, 0xf5f5f5, {80, 330 + slide, std::min(W - 80, 1080.f), 850});
            box({80, 900, 320, 970}, accent, page);
            drawButton(rt, dw, Btn::A, 110, 935);
            text(L"Play", 30, true, 0x141414, {170, 915, 320, 960});
            hint(80, Btn::B, L"Back");
        } else {
            const float step = (W - 144) / columns, cw = step - 16, ch = cw * 1.4f, y = 920 - ch;
            ID2D1GradientStopCollection* st = 0; ID2D1LinearGradientBrush* gr = 0;
            D2D1_GRADIENT_STOP stops[2] = {{0, D2D1::ColorF(0, 0)}, {1, D2D1::ColorF(0, shade / 100.f)}};
            if (SUCCEEDED(rt->CreateGradientStopCollection(stops, 2, &st)) &&
                SUCCEEDED(rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({0, y - 200}, {0, 1080}), st, &gr)))
                rt->FillRectangle({0, y - 200, W, 1080}, gr);
            drop(gr); drop(st);
            
            int n = (int)games.size(), first = std::max(0, (int)cam - 1), last = std::min(n, first + shownCount(W) + 2);
            auto cover = [&](int i, D2D1_RECT_F r) {
                if (covers.count(i) && covers[i]) rt->DrawBitmap(covers[i], r);
                else { box(r, 0x262626, 1); text(games[i].f[0], 20, true, 0xf5f5f5, r); }
            };
            auto place = [&](int i) {
                float d = i - selX, grow = std::max(0.f, 1 - std::abs(d)) * 18;
                float x = 80 + (i - cam) * step + std::max(-1.f, std::min(1.f, d)) * 18;
                x = std::floor(x * k + .5f) / k;                 // whole pixels stay sharp
                return D2D1::RectF(x - grow, y - grow * 1.4f, x + cw + grow, y + ch + grow * 1.4f);
            };
            for (int i = first; i < last; i++) cover(i, place(i));
            D2D1_RECT_F r = place(sel);
            b->SetColor(D2D1::ColorF(accent));
            rt->DrawRectangle({r.left - 3, r.top - 3, r.right + 3, r.bottom + 3}, b, 4);
            float x = r.left + 12;
            text(g.f[0], 20, true, 0xf5f5f5, {x - 12, y + ch + 28, x + 420, y + ch + 60}, titleT);
            text(played(sel), 16, false, 0xbbbbbb, {x - 12, y + ch + 56, x + 420, y + ch + 80}, titleT);
            hint(80, Btn::Guide, L"Menu");
            float h = hint(W - 660, Btn::A, L"Play");
            h = hint(h, Btn::Y, L"Details");
            drawButton(rt, dw, Btn::LB, h, 1045);
            h = hint(h + 46, Btn::RB, L"Jump");
            hint(h, Btn::Menu, L"Options");
        }
    }
    if (state == MENU) {
        box({0, 0, W, 1080}, 0, .7f * page);
        const wchar_t* names[] = {L"Resume", L"Settings", L"Minimize", L"Exit launcher"};
        for (int i = 0; i < 4; i++) {
            float y = 380 + i * 80.f + (1 - page) * 40;
            if (i == item) box({W / 2 - 220, y, W / 2 + 220, y + 66}, accent, page);
            text(names[i], 30, true, i == item ? 0x141414 : 0xf5f5f5, {W / 2 - 190, y + 12, W / 2 + 220, y + 66});
        }
    }
    if (state == OPTIONS && !games.empty()) {
        box({0, 0, W, 1080}, 0, .7f * page);
        const wchar_t* names[] = {L"Play", L"Details", L"Edit game", L"Cancel"};
        text(games[sel].f[0], 36, true, 0xf5f5f5, {W / 2 - 220, 300, W / 2 + 400, 360});
        for (int i = 0; i < 4; i++) {
            float y = 380 + i * 80.f;
            if (i == item) box({W / 2 - 220, y, W / 2 + 220, y + 66}, accent, page);
            text(names[i], 30, true, i == item ? 0x141414 : 0xf5f5f5, {W / 2 - 190, y + 12, W / 2 + 220, y + 66});
        }
    }
    if (state == EDIT) {
        box({0, 0, W, 1080}, 0x1c1c1c, .97f);
        text(L"Edit game details", 36, true, 0xf5f5f5, {80, 40, W - 200, 100});
        for (int i = 0; i < FIELDS; i++) {
            float y = 120 + i * 52.f;
            const Field& f = fields[i];
            wstring v = f.col >= 0 ? games[sel].f[f.col] : get(sel, f.key, L"0");
            if (i == 14 && v[0] != L'#') v = presetNames[_wtoi(v.c_str()) & 7];
            if (editing && i == item) v = (draft.size() > 90 ? draft.substr(draft.size() - 90) : draft) + L"_";
            text(f.label, 22, false, 0xbbbbbb, {80, y + 8, 380, y + 48});
            box({400, y, W - 80, y + 46}, i == item ? accent : 0x2b2b2b, 1);
            text(v, 22, i == item, i == item ? 0x141414 : 0xf5f5f5, {416, y + 8, W - 96, y + 40});
        }
        hint(80, Btn::B, editing ? L"Cancel" : L"Back");
        hint(W - 660, Btn::A, editing ? L"Save" : L"Type");
        text(L"Type with a keyboard, Ctrl+V pastes", 20, false, 0xbbbbbb, {W - 480, 1031, W, 1062});
    }
    if (state == SETTINGS) {
        box({0, 0, W, 1080}, 0, .8f * page);
        text(L"Settings", 48, true, 0xf5f5f5, {W / 2 - 360, 260, W / 2 + 360, 330});
        auto n = [](int v) { return std::to_wstring(v); };
        wstring rows[] = {L"Covers per row:   < " + n(columns) + L" >", L"Bottom gradient:   < " + n(shade) + L"% >",
                          L"Hide mouse on controller:   < " + wstring(hideMouse ? L"On" : L"Off") + L" >"};
        for (int i = 0; i < 3; i++) {
            float y = 340 + i * 74.f;
            if (i == item) box({W / 2 - 360, y, W / 2 + 360, y + 66}, accent, page);
            text(rows[i], 28, true, i == item ? 0x141414 : 0xf5f5f5, {W / 2 - 330, y + 14, W / 2 + 360, y + 66});
        }
        hint(80, Btn::B, L"Back");
    }
    if (state != LAUNCHING) text(clock, 30, true, 0xf5f5f5, {W - 150, 36, W, 90});
    drop(b);
    rt->PopAxisAlignedClip();
    if (rt->EndDraw() == (HRESULT)D2DERR_RECREATE_TARGET) freeArt();
}
static void onTop(bool top) { SetWindowPos(win, top ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }
static void go(State s) { state = s; page = 0; item = 0; onTop(s == LAUNCHING); redraw(); }
static void move(int d) {
    if (games.empty()) return;
    if (state == MENU || state == OPTIONS) { item = (item + (d > 0 ? 1 : 3)) % 4; redraw(); return; }
    if (state != BROWSE) return;
    int next = std::max(0, std::min((int)games.size() - 1, sel + d));
    if (next == sel) return;
    oldSel = sel; sel = next; accent = accentFor(sel); dir = d > 0 ? 1 : -1; titleT = 0; pop = 0;
    moved = GetTickCount64();
    redraw();
}
static wstring ini() { return data() + L"settings.ini"; }
static int* values[] = {&columns, &shade, &hideMouse};
static const wchar_t* keys[] = {L"columns", L"gradient", L"hidemouse", L"accent", L"saturation", L"lightness"};
static const int low[] = {5, 0, 0, 0, -100, -100}, high[] = {10, 100, 1, 7, 100, 100}, stepBy[] = {1, 10, 1, 1, 10, 10};
static void loadSettings() {
    for (int i = 0; i < 3; i++)
        *values[i] = std::max(low[i], std::min(high[i], (int)GetPrivateProfileIntW(L"ui", keys[i], *values[i], ini().c_str())));
}
static void adjust(int d) {
    *values[item] = std::max(low[item], std::min(high[item], *values[item] + d * stepBy[item]));
    WritePrivateProfileStringW(L"ui", keys[item], std::to_wstring(*values[item]).c_str(), ini().c_str());
    if (item == 0) freeArt();                    // covers are decoded at their drawn size
    if (!games.empty()) accent = accentFor(sel);
    redraw();
}
static void commit() {
    const Field& f = fields[item];
    put(sel, f.key, draft);
    if (f.col >= 0) games[sel].f[f.col] = draft;
    editing = false; accent = accentFor(sel);
    if (item == 0) freeArt();
    redraw();
}
static void nav(int dx, int dy) {
    if (state == EDIT) {
        if (editing) return;
        if (dy) item = (item + dy + FIELDS) % FIELDS;
        else if (item >= 14) {                       // accent rows step with left / right
            int v = _wtoi(get(sel, fields[item].key, L"0").c_str());
            v = item == 14 ? (v + dx + 8) % 8 : std::max(-100, std::min(100, v + dx * 10));
            put(sel, fields[item].key, std::to_wstring(v));
            accent = accentFor(sel);
        }
        redraw();
    }
    else if (state != SETTINGS) move(dx ? dx : dy);
    else if (dy) { item = (item + dy + 3) % 3; redraw(); }
    else adjust(dx);
}
static void show() { go(BROWSE); moved = 0; ShowWindow(win, SW_RESTORE); SetForegroundWindow(win); }
static void play() {
    const Game& g = games[sel];
    SHELLEXECUTEINFOW s{sizeof s};
    s.fMask = SEE_MASK_NOCLOSEPROCESS;
    s.lpFile = g.f[1].c_str(); s.lpParameters = g.f[2].c_str();
    s.lpDirectory = g.f[3].empty() ? nullptr : g.f[3].c_str();
    s.nShow = SW_SHOWNORMAL;
    wstring params = g.f[2];
    if (!g.f[18].empty()) {                  // emulator: {file} in arguments is the game
        wstring file = L"\"" + g.f[1] + L"\"";
        size_t at = params.find(L"{file}");
        if (at != wstring::npos) params.replace(at, 6, file); else params += L" " + file;
        s.lpFile = g.f[18].c_str(); s.lpParameters = params.c_str(); s.lpDirectory = nullptr;
    }
    if (running) { CloseHandle(running); running = 0; }
    go(LAUNCHING);
    launched = GetTickCount64(); seen = 0;
    UpdateWindow(win);
    if (!ShellExecuteExW(&s)) { MessageBeep(MB_ICONWARNING); go(BROWSE); return; }
    running = s.hProcess;
    record(sel, 0); playing = sel; playStart = unixNow();
}
static void confirm() {
    if (games.empty()) return;
    if (state == BROWSE || state == DETAILS) play();
    else if (state == OPTIONS) {
        if (item == 0) play(); else if (item == 1) go(DETAILS); else if (item == 2) go(EDIT); else go(BROWSE);
    }
    else if (state == EDIT) {
        if (editing) commit();
        else if (item < 15) { draft = fields[item].col >= 0 ? games[sel].f[fields[item].col] : L"#"; editing = true; redraw(); }
    }
    else if (state == MENU) {
        if (item == 3) DestroyWindow(win);
        else if (item == 1) go(SETTINGS);
        else { bool mini = item == 2; go(BROWSE); if (mini) ShowWindow(win, SW_MINIMIZE); }
    }
}
static void back() { if (editing) { editing = false; redraw(); } else if (state == EDIT) go(OPTIONS); else if (state == SETTINGS) go(MENU); else if (state != BROWSE) go(BROWSE); }
// The launching screen stays until another window fills the screen.
static void watchLaunch() {
    ULONGLONG now = GetTickCount64();
    HWND f = GetForegroundWindow();
    RECT r{};
    wchar_t cls[32] = L"";
    if (f) GetClassNameW(f, cls, 32);      // the desktop fills the screen but is not the game
    bool shell = !wcscmp(cls, L"Progman") || !wcscmp(cls, L"WorkerW") || !wcscmp(cls, L"Shell_TrayWnd");
    bool other = f && f != win && !shell && GetWindowRect(f, &r);
    if (other && !seen) seen = now;
    if (!other) seen = 0;
    bool big = other && r.right - r.left >= GetSystemMetrics(SM_CXSCREEN) * 8 / 10
                     && r.bottom - r.top >= GetSystemMetrics(SM_CYSCREEN) * 8 / 10;
    if ((big && now - seen > 1500) || (other && now - seen > 8000)) {
        DWORD pid = 0; GetWindowThreadProcessId(f, &pid);
        HANDLE game = big ? OpenProcess(SYNCHRONIZE, FALSE, pid) : 0;     // covers Steam and starters
        if (game) { if (running) CloseHandle(running); running = game; }
        state = PLAYING; onTop(false); ShowWindow(win, SW_MINIMIZE); freeArt();
        SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
    } else if (now - launched > 90000) go(BROWSE);
}
typedef DWORD(WINAPI* PadFn)(DWORD, XINPUT_STATE*);
static PadFn getPad = XInputGetState;
static void poll() {
    if (running && WaitForSingleObject(running, 0) == WAIT_OBJECT_0) {
        CloseHandle(running); running = 0;
        // A starter that exits at once is not the game closing.
        if (state == PLAYING) { if (playing >= 0) record(playing, unixNow() - playStart); playing = -1; show(); }
    }
    if (state == LAUNCHING) { watchLaunch(); redraw(); }
    if (state == PLAYING || IsIconic(win)) return;
    if (!games.empty()) {
        RECT rc; GetClientRect(win, &rc);
        float k = rc.bottom / 1080.f, W = rc.right / k, c = camTarget(W), x = (float)sel;
        if (rt && !busy) {                        // one decode at a time
            if (bgFor != sel && GetTickCount64() - moved > 220) { bgFor = sel; request(-1 - sel, games[sel].f[5], rc.right, rc.bottom); }
            else for (int o = 0; o <= 2 * columns + 8; o++) {  // visible first, then neighbours
                int m = columns + 2, i = (int)c + (o < m ? o : o % 2 ? (o - m + 1) / 2 + m - 1 : -(o - m + 2) / 2);
                if (i >= 0 && i < (int)games.size() && !covers.count(i)) {
                    float cw = (W - 144) / columns - 16;
                    request(i, games[i].f[4], (UINT)(cw * k), (UINT)(cw * 1.4f * k)); break;
                }
            }
        }
        for (auto i = covers.begin(); i != covers.end();)
            if (std::abs(i->first - sel) > 2 * columns + 8) { drop(i->second); i = covers.erase(i); }
            else ++i;
        ULONGLONG now = GetTickCount64();
        float dt = std::min(50.f, (float)(now - tick)); tick = now;
        bool row = std::abs(c - cam) > .003f || std::abs(x - selX) > .003f || titleT < 1;
        bool whole = fade < 1 || page < 1;
        animating = row || whole;
        float a = 1 - std::exp(-dt / 55.f);
        selX = std::abs(x - selX) > .003f ? selX + (x - selX) * a : x;
        cam = std::abs(c - cam) > .003f ? cam + (c - cam) * a : c;
        titleT = std::min(1.f, titleT + dt / 180);
        if (whole && now - fullAt >= 30) {
            float step = (float)std::min<ULONGLONG>(50, now - fullAt); fullAt = now;
            fade = std::min(1.f, fade + step / 450); page = std::min(1.f, page + step / 120);
            redraw();
        } else if (row && state == BROWSE) {
            float top = 920 - ((W - 144) / columns - 16) * 1.4f - 45;
            RECT band{0, (LONG)(top * k), rc.right, (LONG)(1005 * k) + 1};
            InvalidateRect(win, &band, FALSE);
        }
    }
    static WORD minute; SYSTEMTIME t; GetLocalTime(&t);
    if (t.wMinute != minute) { minute = t.wMinute; redraw(); }
    static WORD last; static ULONGLONG since, next;
    if (GetForegroundWindow() != win) return;
    struct { XINPUT_STATE x; DWORD spare; } st{};
    if (getPad(0, &st.x)) return;
    XINPUT_STATE& s = st.x;
    WORD b = s.Gamepad.wButtons;
    if (s.Gamepad.sThumbLX < -20000) b |= XINPUT_GAMEPAD_DPAD_LEFT;
    if (s.Gamepad.sThumbLY > 20000) b |= XINPUT_GAMEPAD_DPAD_UP;
    if (s.Gamepad.sThumbLX > 20000) b |= XINPUT_GAMEPAD_DPAD_RIGHT;
    if (s.Gamepad.sThumbLY < -20000) b |= XINPUT_GAMEPAD_DPAD_DOWN;
    WORD down = b & ~last;
    ULONGLONG t0 = GetTickCount64();
    if (b != last) { since = t0; next = t0 + 380; }
    else if (t0 >= next) {                                   // faster the longer it is held
        down = b & 0x000F;
        next = t0 + (t0 - since > 1600 ? 60 : 130);
    }
    last = b;
    if (down && hideMouse) { hidden = true; SetCursor(0); }
    if (state == LAUNCHING) { if (down & XINPUT_GAMEPAD_B) go(BROWSE); return; }
    if (down & XINPUT_GAMEPAD_DPAD_LEFT) nav(-1, 0);
    if (down & XINPUT_GAMEPAD_DPAD_RIGHT) nav(1, 0);
    if (down & XINPUT_GAMEPAD_DPAD_UP) nav(0, -1);
    if (down & XINPUT_GAMEPAD_DPAD_DOWN) nav(0, 1);
    if (down & XINPUT_GAMEPAD_LEFT_SHOULDER) move(-7);
    if (down & XINPUT_GAMEPAD_RIGHT_SHOULDER) move(7);
    if (down & XINPUT_GAMEPAD_A) confirm();
    if (down & XINPUT_GAMEPAD_B) back();
    if ((down & XINPUT_GAMEPAD_Y) && state == BROWSE && !games.empty()) go(DETAILS);
    if ((down & XINPUT_GAMEPAD_START) && !games.empty() && (state == BROWSE || state == DETAILS || state == OPTIONS))
        go(state == OPTIONS ? BROWSE : OPTIONS);
    if ((down & 0x0400) && !editing) go(state == MENU ? BROWSE : MENU);
}
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_PAINT: { RECT u{}; if (GetUpdateRect(w, &u, FALSE)) paint(u); ValidateRect(w, 0); return 0; }
    case WM_APP: show(); return 0;
    case WM_APP + 1: arrived((Job*)lp); return 0;
    case WM_SIZE: freeArt(); return 0;
    case WM_SETCURSOR: if (hidden) { SetCursor(0); return TRUE; } break;
    case WM_MOUSEMOVE: {
        static LPARAM at;
        if (lp != at && at && hidden) { hidden = false; SetCursor(LoadCursor(0, IDC_ARROW)); }
        at = lp; return 0;
    }
    case WM_CHAR:
        if (!editing || (skipChar && wp == L'\r')) return 0;
        if (wp == L'\r') commit();
        else if (wp == 27) back();
        else if (wp == 8) { if (!draft.empty()) draft.pop_back(); }
        else if (wp == 22 && OpenClipboard(w)) {
            if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) if (auto p = (const wchar_t*)GlobalLock(h)) {
                for (; *p; p++) if (*p >= 32 && *p != L'"') draft += *p;
                GlobalUnlock(h);
            }
            CloseClipboard();
        } else if (wp >= 32) draft += (wchar_t)wp;
        redraw(); return 0;
    case WM_KEYDOWN:
        skipChar = false;
        if (editing) return 0;
        if (wp == VK_RETURN) skipChar = true;
        if (wp == 'O' && state == BROWSE && !games.empty()) { go(OPTIONS); return 0; }
        if (wp == VK_LEFT) nav(-1, 0); else if (wp == VK_RIGHT) nav(1, 0);
        else if (wp == VK_UP) nav(0, -1); else if (wp == VK_DOWN) nav(0, 1);
        else if (wp == VK_RETURN) confirm();
        else if (wp == VK_BACK) back();
        else if (wp == 'D' && state == BROWSE && !games.empty()) go(DETAILS);
        else if (wp == VK_ESCAPE) go(state == BROWSE ? MENU : BROWSE);
        return 0;
    case WM_DESTROY: freeArt(); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}
int WINAPI wWinMain(HINSTANCE h, HINSTANCE, PWSTR, int) {
    if (HWND old = FindWindowW(L"MdbLauncher", 0)) { PostMessageW(old, WM_APP, 0, 0); return 0; }
    SetProcessDPIAware();
    CoInitializeEx(0, COINIT_APARTMENTTHREADED);
    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2d);
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)&dw);
    CoCreateInstance(CLSID_WICImagingFactory, 0, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (void**)&wic);
    loadLibrary();
    applyEdits();
    if (HMODULE xi = LoadLibraryW(L"xinput1_4.dll"))
        if (auto f = GetProcAddress(xi, (LPCSTR)100)) getPad = (PadFn)(void*)f;
    loadSettings();
    loadButtons(data() + L"buttons.txt");
    if (!games.empty()) accent = accentFor(0);
    WNDCLASSW wc{}; wc.lpfnWndProc = proc; wc.hInstance = h; wc.lpszClassName = L"MdbLauncher";
    wc.hCursor = LoadCursor(0, IDC_ARROW);
    RegisterClassW(&wc);
    win = CreateWindowExW(0, L"MdbLauncher", L"Launcher", WS_POPUP | WS_VISIBLE, 0, 0,
        GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), 0, 0, h, 0);
    MSG msg;
    for (;;) {
        while (PeekMessageW(&msg, 0, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) return 0;
            TranslateMessage(&msg); DispatchMessageW(&msg);
        }
        poll();
        UpdateWindow(win);
        // Animating: one step per screen refresh. Idle: sleep until input or 33 ms.
        if (animating && !IsIconic(win) && state != PLAYING) { if (DwmFlush() != S_OK) Sleep(10); }
        else { animating = false; MsgWaitForMultipleObjects(0, 0, FALSE, 33, QS_ALLINPUT); }
    }
    return 0;
}
