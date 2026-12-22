#define NOMINMAX
#include <windows.h>
#include <xinput.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <shellapi.h>
#include <algorithm>
#include <map>
#include <string>
#include <vector>
using std::wstring;

// name, exe or URL, arguments, work dir, cover, background, info
struct Game { wstring f[7]; };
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
static std::map<int, ID2D1Bitmap*> covers;   // only what is on screen

template <class T> static void drop(T*& p) { if (p) p->Release(); p = nullptr; }
static void freeArt() {
    for (auto& c : covers) drop(c.second);
    covers.clear(); drop(bg); bgFor = -1; drop(rt);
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
        else if (col < 7) g.f[col] += c;
    }
    if (!g.f[0].empty()) games.push_back(g);
}
// Decode straight to the drawn size, so large art never sits in memory.
static ID2D1Bitmap* load(const wstring& path, UINT w, UINT h) {
    IWICBitmapDecoder* d = 0; IWICBitmapFrameDecode* f = 0; IWICBitmapScaler* s = 0;
    IWICFormatConverter* c = 0; ID2D1Bitmap* out = 0;
    if (!path.empty() && SUCCEEDED(wic->CreateDecoderFromFilename(path.c_str(), 0, GENERIC_READ,
            WICDecodeMetadataCacheOnDemand, &d)) && SUCCEEDED(d->GetFrame(0, &f))) {
        wic->CreateBitmapScaler(&s); wic->CreateFormatConverter(&c);
        if (SUCCEEDED(s->Initialize(f, w, h, WICBitmapInterpolationModeFant)) &&
            SUCCEEDED(c->Initialize(s, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, 0, 0,
                                    WICBitmapPaletteTypeCustom)))
            rt->CreateBitmapFromWicBitmap(c, 0, &out);
    }
    drop(c); drop(s); drop(f); drop(d);
    return out;
}
static void text(const wstring& s, float size, bool bold, UINT32 rgb, D2D1_RECT_F r) {
    IDWriteTextFormat* f = 0; ID2D1SolidColorBrush* b = 0;
    dw->CreateTextFormat(L"Segoe UI", 0, bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
        DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", &f);
    rt->CreateSolidColorBrush(D2D1::ColorF(rgb), &b);
    if (f && b) rt->DrawTextW(s.c_str(), (UINT32)s.size(), f, r, b, D2D1_DRAW_TEXT_OPTIONS_CLIP);
    drop(f); drop(b);
}
static void paint() {
    RECT rc; GetClientRect(win, &rc);
    if (!rt) d2d->CreateHwndRenderTarget(D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
        D2D1::PixelFormat(), 96, 96), D2D1::HwndRenderTargetProperties(win, D2D1::SizeU(rc.right, rc.bottom)), &rt);
    if (!rt) return;
    float k = rc.bottom / 1080.f, W = rc.right / k;
    rt->BeginDraw();
    rt->SetTransform(D2D1::Matrix3x2F::Scale(k, k));
    rt->Clear(D2D1::ColorF(0x141414));
    if (games.empty()) text(L"No library.tsv found. Run export.ps1 in Playnite.", 32, false, 0xf5f5f5, {80, 80, W, 200});
    else {
        const Game& g = games[sel];
        if (bgFor != sel) { drop(bg); bg = load(g.f[5], rc.right, rc.bottom); bgFor = sel; }
        if (bg) rt->DrawBitmap(bg, D2D1::RectF(0, 0, W, 1080));
        ID2D1SolidColorBrush* b = 0;
        rt->CreateSolidColorBrush(D2D1::ColorF(0, .55f), &b);
        rt->FillRectangle({0, 560, W, 1080}, b);
        text(g.f[0], 56, true, 0xf5f5f5, {80, 600, W - 80, 680});
        text(g.f[6], 22, false, 0xdbbda1, {80, 682, W - 80, 720});
        const float cw = 200, ch = 280, step = 216;
        int shown = (int)((W - 80) / step) + 1;
        int first = std::max(0, std::min(sel - shown / 2, (int)games.size() - shown + 1));
        for (auto i = covers.begin(); i != covers.end();)
            if (i->first < first || i->first >= first + shown) { drop(i->second); i = covers.erase(i); }
            else ++i;
        for (int i = first; i < first + shown && i < (int)games.size(); i++) {
            float x = 80 + (i - first) * step;
            D2D1_RECT_F r = {x, 740, x + cw, 740 + ch};
            if (!covers.count(i)) covers[i] = load(games[i].f[4], (UINT)(cw * k), (UINT)(ch * k));
            if (covers[i]) rt->DrawBitmap(covers[i], r);
            else text(games[i].f[0], 22, true, 0xf5f5f5, r);
            if (i == sel) { b->SetColor(D2D1::ColorF(0xdbbda1)); rt->DrawRectangle({x - 5, 735, x + cw + 5, 745 + ch}, b, 4); }
        }
        drop(b);
        text(L"A  Play      B  Minimize      LB / RB  Page", 18, false, 0xf5f5f5, {80, 1040, W, 1075});
    }
    if (rt->EndDraw() == (HRESULT)D2DERR_RECREATE_TARGET) freeArt();
}
static void move(int d) {
    if (games.empty()) return;
    sel = std::max(0, std::min((int)games.size() - 1, sel + d));
    InvalidateRect(win, 0, FALSE);
}
static void show() { ShowWindow(win, SW_RESTORE); SetForegroundWindow(win); }
static void play() {
    if (games.empty() || running) return;
    const Game& g = games[sel];
    SHELLEXECUTEINFOW s{sizeof s};
    s.fMask = SEE_MASK_NOCLOSEPROCESS;
    s.lpFile = g.f[1].c_str(); s.lpParameters = g.f[2].c_str();
    s.lpDirectory = g.f[3].empty() ? nullptr : g.f[3].c_str();
    s.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&s)) return;
    running = s.hProcess;
    ShowWindow(win, SW_MINIMIZE);
    freeArt();                                   // nothing kept while you play
    SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
}
static void poll() {
    if (running) {
        if (WaitForSingleObject(running, 0) == WAIT_OBJECT_0) { CloseHandle(running); running = 0; show(); }
        return;
    }
    static WORD last; static int repeat;
    if (GetForegroundWindow() != win) return;
    XINPUT_STATE s{};
    if (XInputGetState(0, &s)) return;
    WORD b = s.Gamepad.wButtons;
    if (s.Gamepad.sThumbLX < -20000) b |= XINPUT_GAMEPAD_DPAD_LEFT;
    if (s.Gamepad.sThumbLX > 20000) b |= XINPUT_GAMEPAD_DPAD_RIGHT;
    WORD down = b & ~last;
    repeat = b == last ? repeat + 1 : 0;
    if (repeat > 12 && repeat % 3 == 0) down = b & (XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_DPAD_RIGHT);
    last = b;
    if (down & XINPUT_GAMEPAD_DPAD_LEFT) move(-1);
    if (down & XINPUT_GAMEPAD_DPAD_RIGHT) move(1);
    if (down & XINPUT_GAMEPAD_LEFT_SHOULDER) move(-7);
    if (down & XINPUT_GAMEPAD_RIGHT_SHOULDER) move(7);
    if (down & XINPUT_GAMEPAD_A) play();
    if (down & XINPUT_GAMEPAD_B) ShowWindow(win, SW_MINIMIZE);
}
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_PAINT: paint(); ValidateRect(w, 0); return 0;
    case WM_TIMER: poll(); return 0;
    case WM_APP: show(); return 0;
    case WM_SIZE: freeArt(); return 0;
    case WM_KEYDOWN:
        if (wp == VK_LEFT) move(-1); else if (wp == VK_RIGHT) move(1);
        else if (wp == VK_RETURN) play(); else if (wp == VK_ESCAPE) DestroyWindow(w);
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
    WNDCLASSW wc{}; wc.lpfnWndProc = proc; wc.hInstance = h; wc.lpszClassName = L"MdbLauncher";
    wc.hCursor = LoadCursor(0, IDC_ARROW);
    RegisterClassW(&wc);
    win = CreateWindowExW(0, L"MdbLauncher", L"Launcher", WS_POPUP | WS_VISIBLE, 0, 0,
        GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), 0, 0, h, 0);
    SetTimer(win, 1, 33, 0);
    MSG msg;
    while (GetMessageW(&msg, 0, 0, 0)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    return 0;
}
