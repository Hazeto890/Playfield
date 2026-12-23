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
struct Game { wstring f[9]; };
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
enum State { BROWSE, DETAILS, MENU, LAUNCHING, PLAYING, SETTINGS };
static State state = BROWSE;
static float cam, selX, fade = 1, page = 1;
static ULONGLONG moved, launched, seen;
static int item;
static ID2D1Bitmap* prevBg;
static int oldSel, dir = 1, gen;
static float titleT = 1, pop = 1;
static bool busy, animating;
static ULONGLONG tick, fullAt;
static int columns = 8, shade = 90;          // saved in settings.ini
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
static void loadLibrary() {
    HANDLE h = CreateFileW((here() + L"library.tsv").c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (h == INVALID_HANDLE_VALUE) return;
    std::string t(GetFileSize(h, 0), 0); DWORD n = 0;
    ReadFile(h, &t[0], (DWORD)t.size(), &n, 0); CloseHandle(h);
    wstring w(MultiByteToWideChar(CP_UTF8, 0, t.data(), n, 0, 0), 0);
    MultiByteToWideChar(CP_UTF8, 0, t.data(), n, &w[0], (int)w.size());
    Game g; int col = 0;
    for (wchar_t c : w) {
        if (c == 0xFEFF || c == L'\r') continue;
        if (c == L'\t') col++;
        else if (c == L'\n') { if (!g.f[0].empty()) games.push_back(g); g = Game(); col = 0; }
        else if (col < 9) g.f[col] += c;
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
static void request(int key, const wstring& path, UINT w, UINT h) {
    busy = true;
    std::thread(decode, new Job{key, gen, w, h, path, {}}, win).detach();
}
static void arrived(Job* j) {
    busy = false;
    if (j->gen == gen && rt) {
        ID2D1Bitmap* b = 0;
        if (!j->px.empty()) rt->CreateBitmap(D2D1::SizeU(j->w, j->h), j->px.data(), j->w * 4,
            D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &b);
        if (j->key >= 0) covers[j->key] = b;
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
    first = std::max(0, std::min(first, (int)games.size() - n + 1));
    return (float)first;
}
static void redraw() { InvalidateRect(win, 0, FALSE); }
// Icon plus label; returns where the next hint starts.
static float hint(float x, Btn id, const wchar_t* s) {
    drawButton(rt, dw, id, x, 1045);
    text(s, 20, false, 0xf5f5f5, {x + 50, 1031, x + 250, 1062});
    return x + 80 + lstrlenW(s) * 11;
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
        float e = fade * fade * (3 - 2 * fade);
        D2D1_RECT_F all = D2D1::RectF(0, 0, W, 1080);
        if (fade >= 1) { if (bg) rt->DrawBitmap(bg, all); }
        else {
            if (prevBg) rt->DrawBitmap(prevBg, all);
            float G = W * .35f, front = dir > 0 ? W - e * (W + G) : e * (W + G);
            float inner = dir > 0 ? front + G : front - G;       // where it becomes solid
            auto part = [&](float l, float r) {
                if (!bg || r <= l) return;
                rt->PushAxisAlignedClip({l, 0, r, 1080}, D2D1_ANTIALIAS_MODE_ALIASED);
                rt->DrawBitmap(bg, all);
                rt->PopAxisAlignedClip();
            };
            if (dir > 0) part(std::max(0.f, inner), W); else part(0, std::min(W, inner));
            ID2D1GradientStopCollection* st = 0; ID2D1LinearGradientBrush* gr = 0; ID2D1Layer* layer = 0;
            D2D1_GRADIENT_STOP stops[2] = {{0, D2D1::ColorF(0, 0)}, {1, D2D1::ColorF(0, 1)}};
            D2D1_RECT_F edge = {std::max(0.f, std::min(front, inner)), 0, std::min(W, std::max(front, inner)), 1080};
            if (bg && edge.right > edge.left && SUCCEEDED(rt->CreateGradientStopCollection(stops, 2, &st)) &&
                SUCCEEDED(rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({front, 0}, {inner, 0}), st, &gr)) &&
                SUCCEEDED(rt->CreateLayer(&layer))) {
                rt->PushLayer(D2D1::LayerParameters(edge, 0, D2D1_ANTIALIAS_MODE_ALIASED,
                              D2D1::IdentityMatrix(), 1, gr), layer);
                rt->DrawBitmap(bg, all);
                rt->PopLayer();
            }
            drop(layer); drop(gr); drop(st);
        }
        float slide = (1 - page) * 40;
        if (state == LAUNCHING || state == PLAYING) {
            box({0, 0, W, 1080}, 0, .7f);
            text(g.f[0], 56, true, 0xf5f5f5, {80, 880, W - 80, 960});
            int dots = (int)(GetTickCount64() / 400 % 4);
            text(L"Launching" + wstring(dots, L'.'), 24, false, 0xdbbda1, {80, 960, W, 1000});
            hint(80, Btn::B, L"Back");
        } else if (state == DETAILS) {
            box({0, 0, W, 1080}, 0, .65f * page);
            text(g.f[0], 56, true, 0xf5f5f5, {80, 140 + slide, W - 80, 220 + slide});
            text(g.f[6], 22, false, 0xdbbda1, {80, 230 + slide, W - 80, 265 + slide});
            text(g.f[8], 22, false, 0xdbbda1, {80, 268 + slide, W - 80, 300 + slide});
            text(g.f[7], 24, false, 0xf5f5f5, {80, 330 + slide, std::min(W - 80, 1080.f), 850});
            box({80, 900, 320, 970}, 0xdbbda1, page);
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
            b->SetColor(D2D1::ColorF(0xdbbda1));
            rt->DrawRectangle({r.left - 3, r.top - 3, r.right + 3, r.bottom + 3}, b, 4);
            float x = r.left + 12;
            text(g.f[0], 20, true, 0xf5f5f5, {x - 12, y + ch + 28, x + 420, y + ch + 60}, titleT);
            float h = hint(80, Btn::A, L"Play");
            h = hint(h, Btn::Y, L"Details");
            drawButton(rt, dw, Btn::LB, h, 1045);
            h = hint(h + 46, Btn::RB, L"Jump");
            hint(h, Btn::Menu, L"Menu");
        }
    }
    if (state == MENU) {
        box({0, 0, W, 1080}, 0, .7f * page);
        const wchar_t* names[] = {L"Resume", L"Settings", L"Minimize", L"Exit launcher"};
        for (int i = 0; i < 4; i++) {
            float y = 380 + i * 80.f + (1 - page) * 40;
            if (i == item) box({W / 2 - 220, y, W / 2 + 220, y + 66}, 0xdbbda1, page);
            text(names[i], 30, true, i == item ? 0x141414 : 0xf5f5f5, {W / 2 - 190, y + 12, W / 2 + 220, y + 66});
        }
    }
    if (state == SETTINGS) {
        box({0, 0, W, 1080}, 0, .8f * page);
        text(L"Settings", 48, true, 0xf5f5f5, {W / 2 - 360, 260, W / 2 + 360, 330});
        wstring rows[] = {L"Covers per row:   < " + std::to_wstring(columns) + L" >",
                          L"Bottom gradient opacity:   < " + std::to_wstring(shade) + L"% >"};
        for (int i = 0; i < 2; i++) {
            float y = 380 + i * 80.f;
            if (i == item) box({W / 2 - 360, y, W / 2 + 360, y + 66}, 0xdbbda1, page);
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
    if (state == MENU) { item = (item + (d > 0 ? 1 : 3)) % 4; redraw(); return; }
    if (state != BROWSE) return;
    int next = std::max(0, std::min((int)games.size() - 1, sel + d));
    if (next == sel) return;
    oldSel = sel; sel = next; dir = d > 0 ? 1 : -1; titleT = 0; pop = 0;
    moved = GetTickCount64();
    redraw();
}
static wstring ini() { return here() + L"settings.ini"; }
static void loadSettings() {
    columns = std::max(5, std::min(10, (int)GetPrivateProfileIntW(L"ui", L"columns", 8, ini().c_str())));
    shade = std::max(0, std::min(100, (int)GetPrivateProfileIntW(L"ui", L"gradient", 90, ini().c_str())));
}
static void adjust(int d) {
    if (item == 0) {
        columns = std::max(5, std::min(10, columns + d));
        freeArt();                               // covers are decoded at their drawn size
    } else shade = std::max(0, std::min(100, shade + d * 10));
    WritePrivateProfileStringW(L"ui", L"columns", std::to_wstring(columns).c_str(), ini().c_str());
    WritePrivateProfileStringW(L"ui", L"gradient", std::to_wstring(shade).c_str(), ini().c_str());
    redraw();
}
static void nav(int dx, int dy) {
    if (state != SETTINGS) move(dx ? dx : dy);
    else if (dy) { item = 1 - item; redraw(); }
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
    if (running) { CloseHandle(running); running = 0; }
    go(LAUNCHING);
    launched = GetTickCount64(); seen = 0;
    UpdateWindow(win);
    if (!ShellExecuteExW(&s)) { MessageBeep(MB_ICONWARNING); go(BROWSE); return; }
    running = s.hProcess;
}
static void confirm() {
    if (games.empty()) return;
    if (state == BROWSE || state == DETAILS) play();
    else if (state == MENU) {
        if (item == 3) DestroyWindow(win);
        else if (item == 1) go(SETTINGS);
        else { bool mini = item == 2; go(BROWSE); if (mini) ShowWindow(win, SW_MINIMIZE); }
    }
}
static void back() { if (state == SETTINGS) go(MENU); else if (state != BROWSE) go(BROWSE); }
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
        state = PLAYING; onTop(false); ShowWindow(win, SW_MINIMIZE); freeArt();
        SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
    } else if (now - launched > 90000) go(BROWSE);
}
static void poll() {
    if (running && WaitForSingleObject(running, 0) == WAIT_OBJECT_0) {
        CloseHandle(running); running = 0;
        // A starter that exits at once is not the game closing.
        if (state == PLAYING) show();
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
    XINPUT_STATE s{};
    if (XInputGetState(0, &s)) return;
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
    if (down & XINPUT_GAMEPAD_START) go(state == MENU ? BROWSE : MENU);
}
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_PAINT: { RECT u{}; if (GetUpdateRect(w, &u, FALSE)) paint(u); ValidateRect(w, 0); return 0; }
    case WM_APP: show(); return 0;
    case WM_APP + 1: arrived((Job*)lp); return 0;
    case WM_SIZE: freeArt(); return 0;
    case WM_KEYDOWN:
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
    loadSettings();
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
