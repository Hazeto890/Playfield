#define NOMINMAX
#include <windows.h>
#include <xinput.h>
#include <d2d1.h>
#include <dwrite.h>
#include <dwrite_1.h>
#include <wincodec.h>
#include <dwmapi.h>
#include <commdlg.h>
#include <cmath>
#include <shellapi.h>
#include <algorithm>
#include <map>
#include <string>
#include <thread>
#include <functional>
#include <sstream>
#include <winhttp.h>
#include <shlobj.h>
#include <vector>
#include "buttons.h"
using std::wstring;

// name, exe or URL, arguments, work dir, cover, background, info
struct Game { wstring f[25], id; };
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
enum State { BROWSE, DETAILS, MENU, LAUNCHING, PLAYING, SETTINGS, UPDATE, OPTIONS, EDIT, SCRAPE, SEARCH, FILTER, INGAME, EMU, SWITCH, TASKS };
static int bgMode = 1, bgHeight = 75, glow = 5, thick = 4, showLogo = 1;
static ULONGLONG wideAt;
static int spacing = 16;
static int scCurve = 0, scMs = 250, bgStyle, bgCurve = 1, bgMs = 450, lgStyle, lgCurve = 2, lgMs = 250, mnCurve = 3, mnMs = 140, artMs = 180;
static int barAlpha = 100, detStyle, hltbCard, detSplit = 64, cardSide, cardBottom = 14;
static const wchar_t* hltbCardNames[] = {L"Same card", L"Own card"};
static const wchar_t* detStyleNames[] = {L"Bar", L"Cards"};
static int btnW = 330, btnRound = 36, zone = -1, mirSel, mirAll, barStyle = 3, barH = 53, iconPct = 100, hintSize = 20, hintBold;
static float selFrom, selTo, selP = 1, camFrom, camTo, camP = 1;
static const wchar_t* bgNames[] = {L"Fade", L"Zoom fade"};
static const wchar_t* logoNames[] = {L"Slide from left", L"Fade", L"Rise", L"Zoom"};
static const wchar_t* barNames[] = {L"Transparent", L"Aero", L"Black", L"Dark transparent"};
static const wchar_t* curveNames[] = {L"Scroll", L"Background", L"Logo", L"Menus", L"Cover widen", L"Cover shrink", L"Cover picture", L"Covers to details", L"Logo to details", L"Covers to home", L"Logo to home", L"Card to details", L"Card to home"};
static int curves[13][4] = {{22,61,36,100},{22,61,36,100},{22,61,36,100},{22,61,36,100},{16,100,30,100},{16,100,30,100},{22,61,36,100},{22,61,36,100},{22,61,36,100},{16,100,30,100},{16,100,30,100},{22,61,36,100},{16,100,30,100}};
static const int presetPts[5][4] = {{22,61,36,100},{33,33,66,66},{42,0,58,100},{55,6,68,19},{34,156,64,100}};
static int pref[6], resPref = 1, upMask = 127, upScope, pickGames;
static std::vector<char> marked;
static std::map<int, wstring> srcSize;
static const wchar_t* detailNames[] = {L"Auto", L"IGDB", L"Steam"};
static const wchar_t* srcNames[] = {L"SteamGridDB", L"Steam", L"IGDB"};
static const wchar_t* resNames[] = {L"Highest", L"Closest to max width", L"Smallest"};
static const wchar_t* motionNames[] = {L"Classic", L"Custom curve"};
static const wchar_t* partNames[] = {L"Details", L"Vertical cover", L"Horizontal cover", L"Background", L"Logo", L"Icon", L"Game size"};
static const wchar_t* scopeNames[] = {L"All games", L"Games missing art", L"Selected game", L"Choose games"};
static int editCurve = -1, point, growMs = 250, shrinkMs = 250, srcArt, hideLeft, hintCaps, hintShadow;
static int wCur = -1, wOld = -1;
static float gp = 1, sp = 1;
static float ease(int i, float t) {
    if (t <= 0 || t >= 1) return t <= 0 ? 0.f : 1.f;
    const int* c = curves[i];
    auto bez = [](float u, float a, float b) { float v = 1 - u; return 3 * v * v * u * a + 3 * v * u * u * b + u * u * u; };
    float lo = 0, hi = 1;
    for (int n = 0; n < 14; n++) { float m = (lo + hi) / 2; (bez(m, c[0] / 100.f, c[2] / 100.f) < t ? lo : hi) = m; }
    return bez(lo, c[1] / 100.f, c[3] / 100.f);
}
static void saveCurve(int i);
static bool full;
static float descScroll;
static int shadowDir = 2, shadowDist = 8, glowDir, glowDist = 6, selColor;
static const wchar_t* dirNames[] = {L"Right", L"Down right", L"Down", L"Down left", L"Left", L"Up left", L"Up", L"Up right"};
static const wchar_t* glowNames[] = {L"All around", L"Right", L"Down right", L"Down", L"Down left", L"Left", L"Up left", L"Up", L"Up right"};
static const wchar_t* selNames[] = {L"White", L"Accent", L"Black", L"Gold"};
static std::vector<wstring> exes;
static int exePick = -1;
static bool removeAsk;
static int tallAR = 1, wideAR, logoSize = 100, stab, popup = -1;
static int maxCover = 600, maxWide = 920, maxBg = 3840, maxLogo = 800, maxIcon = 256;
static const float tallRatio[] = {1.5f, 1.4f, 1.333f, 1.f}, wideRatio[] = {2.14f, 1.78f, 1.5f, 1.f};
static const wchar_t* tallNames[] = {L"2:3", L"5:7", L"3:4", L"1:1"};
static const wchar_t* wideNames[] = {L"92:43", L"16:9", L"3:2", L"1:1"};
static const wchar_t* modeNames[] = {L"Stretch", L"Fullscreen art", L"Custom height", L"Hero art", L"Auto"};
static const wchar_t* onNames[] = {L"Off", L"On"};
static wstring weather;
static bool editing, skipChar;
static wstring draft;
struct Field { const wchar_t* label; const wchar_t* key; int col, tab; };
static const Field fields[] = {{L"Name",L"name",0,0},{L"Platform",L"platform",10,0},{L"Genres",L"genres",11,0},{L"Developer",L"developer",12,0},
    {L"Publisher",L"publisher",13,0},{L"Release date",L"date",14,0},{L"Age rating",L"age",15,0},{L"Status",L"status",16,0},{L"Description",L"description",7,0},
    {L"File or URL",L"path",1,1},{L"Arguments",L"args",2,1},{L"Folder",L"dir",3,1},{L"Emulator",L"emulator",18,1},{L"Install size",L"size",17,1}, {L"Tags (comma separated)",L"tags",22,1}, {L"HowLongToBeat title",L"hltb",23,1}, {L"Application (not a game)",L"app",24,1},
    {L"Background / hero",L"background",5,2},{L"Cover vertical",L"cover",4,2},{L"Cover horizontal",L"coverwide",19,2},{L"Logo",L"logo",20,2},{L"Icon",L"icon",21,2}};
static const int FIELDS = 22;
static int tab, corner = 14, horizontal = 1, leftLock, looping, pos;
static HANDLE scraper;
static int scraping;
static int loopMin = 8;                 // shorter lists have no return-to-start card
static bool loops() { return looping && (int)games.size() >= loopMin; }
static bool noResult;                   // the search or filter matches nothing; the last list is kept underneath
static bool filtering();
static float searchT, barT;             // keyboard / search bar: 0 closed .. 1 fully out
static size_t caret;                    // typing position in the search text
static const float BAR_W = 520;
static int slots() { return (int)games.size() + (loops() ? 1 : 0); }
static int wrap(int i) { return (i % slots() + slots()) % slots(); }
static bool grab;                            // controller is adjusting the colour box or hue
static float hue, sv = 1, val = 1;
static const wchar_t* tabNames[] = {L"General", L"Actions", L"Media", L"Colour"};
static int tabStart() { int i = 0; while (i < FIELDS && fields[i].tab < tab) i++; return i; }
static int tabSize() { if (tab == 3) return 5; int n = 0; for (auto& f : fields) n += f.tab == tab; return n + (tab == 2); }
static UINT32 fromHsv(float h, float s_, float v) {
    auto c = [&](float n) { float k = std::fmod(n + h * 6, 6.f); return (UINT32)(255 * (v - v * s_ * std::max(0.f, std::min({k, 4 - k, 1.f}))) + .5f); };
    return c(5) << 16 | c(3) << 8 | c(1);
}
static State state = BROWSE;
static bool fromMenu, libMenu;          // switcher/task manager opened inside the launcher; Library submenu showing
static bool inOverlay() { return state == INGAME || (!fromMenu && (state == SWITCH || state == TASKS)); }
static float cam, selX, fade = 1, page = 1;
static ULONGLONG moved, launched, seen;
static int item;
static ID2D1Bitmap *prevBg, *blurBg, *prevBlur, *mask;
static int maskKey = -1, leftShade = 50, imgMs = 220, resP[6] = {0, 1, 1, 1, 1, 1};
static float ip = 1;
static int scMode, defCurves[13][4];
static int btnH = 72, bThick = 4, bGlow = 5, bSel, hintPad = 34, hintMask[5] = {1, 1, 1, 1, 1}, ringW = 5, ringLine = 1;
static float holdP;
static int menuX, menuY, tabStyle, tabColor, arrows = 1, counter = 1, cdMs = 300, chMs = 300, ldMs = 280, lhMs = 280, coverD, coverH;
static float transC, transD;                  // covers' clock / details card's clock
static int cardIn, cardOut, cardInMs = 300, cardOutMs = 300, detFocus;     // detFocus: 0 buttons, 1 description, 2 HowLongToBeat
static const wchar_t* cardMotionNames[] = {L"Rise", L"Fade", L"Rise and fade"};
static int detH = 345, detColour, detAlpha = 72;
static float barFade = 1;
static POINT curAt;
static float openP;
static bool needScroll;
static RECT scrollRect;
static int bgZoom, mediaPlaying;
static bool playerAnim, fromDesktop, picking;
static int fillMirror, shiftOn, statDX, statDY, subDX, subDY, logoDX, logoDY;
static const wchar_t* sepNames[] = {L"None", L"Line", L"Middle dot"};
static D2D1_MATRIX_3X2_F nudge_(ID2D1RenderTarget* t, int x, int y) {      // returns the old transform
    D2D1_MATRIX_3X2_F old; t->GetTransform(&old);
    if (shiftOn) t->SetTransform(D2D1::Matrix3x2F::Translation((float)x, (float)y) * old);
    return old;
}
static int heroFill = 1, pickAt;
static ID2D1Bitmap *heavyBg, *prevHeavy;
static std::vector<wstring> genres;
static const wchar_t* fillNames[] = {L"Accent tint", L"Heavy blur", L"Heavy blur, accent"};
static int hintEdge = 34, showAge = 1, ageMode;
static UINT32 accentTo = 0xdbbda1;
static const wchar_t* ageNames[] = {L"ESRB", L"PEGI"};
static int smSize = 75, smGap = 14, playGap = 18, iconSize = 100, smColor, smAlpha = 65, smLine = 1, stColor, stAlpha = 55;
static const wchar_t* boxNames[] = {L"Dark", L"Black", L"White", L"Accent", L"Grey", L"Dark grey", L"Darker grey", L"Darkest grey"};
static int contentX = 80, lineSpace = 4, lineCaps = 1;
static int ultraLight, pauseGame, overlayPlayer;
static int menuTheme, genreBelow;
static int custBg, custTop = 60, custBottom = 85, custCard = 60, lsAdd, lsDelay = 3, shotW, shotH;
static const wchar_t* custBgNames[] = {L"Blur", L"Gradient"};
static const wchar_t* lsNames[] = {L"Not added", L"Added"};
static const wchar_t* themeNames[] = {L"Classic", L"PS5", L"Xbox", L"Steam", L"Windows 8", L"iOS", L"Android", L"Custom"};
static const wchar_t* genreNames[] = {L"Above times", L"Below times"};
static bool mediaLight;
static const wchar_t* playerNames[] = {L"Full", L"Light", L"Off"};
static int clockYear = 1, clockRight, statAero = 1;
static int marL = 80, marR = 80, marB = 160, mirGap = 6, osdKey;
static const wchar_t* osdNames[] = {L"Ctrl+Shift+O", L"Ctrl+Shift+F12", L"F12", L"Scroll Lock"};

static int hiAlpha = 65, loAlpha = 35, hiSharp, showGenre, barTone, barGloss = 14, barLine = 1, clockX, clockY, clockPad = 22, clockSep, playerAero = 1, playerX, playerY, playerSize = 100;
static int showTitle = 1, showPlayed = 1, coverDrop, mainHints = 1, topLine = 1, playGlow, showTime, mbtn = 2;
static wstring query;
static int sortBy, showOnly, platAt, key_;
static const wchar_t* glowModes[] = {L"When selected", L"Always on"};
static const wchar_t* tabStyles[] = {L"Slanted", L"Square", L"Pill", L"Underline"};
static const wchar_t* slideNames[] = {L"Slide down", L"Slide left", L"Slide right", L"Fade"};
static UINT32 inkOn(UINT32 c) { return ((c >> 16 & 255) * 3 + (c >> 8 & 255) * 6 + (c & 255)) / 10 > 140 ? 0x141414 : 0xffffff; }
static int setBg, setText = 24, setRow = 58, setGap = 4, setSel, menuSel;
static const wchar_t* bgStyleNames[] = {L"Vice purple", L"Blurred game art", L"Menu navy", L"Black", L"Accent fade"};
static const wchar_t* pickNames[] = {L"White", L"Accent", L"Pink", L"Gold", L"Blue"};
static int selGap = 1, btnGap = 1, playAero, detGrad, detLeft, cardAero, cardTone, cardGrad;
static float trans;
static int aeroTone = 0, aeroLeft, triSize = 100, triGap = 16, titleMX, titleMY, titleGap, subMode;
static const wchar_t* subNames[] = {L"Genre", L"Developer and year"};
static int ringSize = 100, playOff, btnAero, ctlColor;
static bool uiAnim;
static std::map<int, float> knob;
static const wchar_t* ctlNames[] = {L"Pink", L"Accent", L"White", L"Blue", L"Green"};
static std::vector<int> defaults;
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
struct Job { int key, gen; UINT w, h; wstring path; std::vector<BYTE> px; UINT fw, fh; };
static std::map<int, ID2D1Bitmap*> covers;   // only what is on screen

template <class T> static void drop(T*& p) { if (p) p->Release(); p = nullptr; }
#include "gpurender.h"   // BETA-GPU
static void freeArt() {
    for (auto& c : covers) drop(c.second);
    covers.clear(); drop(bg); drop(prevBg); drop(blurBg); drop(prevBlur); drop(heavyBg); drop(prevHeavy); drop(mask); maskKey = -1; gen++; bgFor = -1; drop(rt);
    gpuRelease();   // BETA-GPU
}
static wstring here() {
    wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH);
    wstring s = p; return s.substr(0, s.find_last_of(L'\\') + 1);
}
static wstring data() { wstring d = here() + L"data\\"; CreateDirectoryW(d.c_str(), 0); return d; }
#include "gpu.h"
#include "hltb.h"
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
        else if (col < 23) g.f[col] += c;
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
        UINT fw = 0, fh = 0; f->GetSize(&fw, &fh); j->fw = fw; j->fh = fh;
        UINT sw = j->w, sh = j->h; WICRect crop{};
        if (j->key < 0 && fw && fh) {
            const float sc = std::min(1.f, std::max(j->w / (float)fw, j->h / (float)fh));
            sw = std::max(1u, (UINT)(fw * sc)); sh = std::max(1u, (UINT)(fh * sc));
            const bool hero_ = bgMode == 3 || (bgMode == 4 && fw / (float)fh > j->w / (float)j->h * 1.25f);
            if (hero_ && bgHeight >= 100) {                 // hero art is shown at screen width
                const float fit = std::min(1.f, j->w / (float)fw);
                sw = (UINT)(fw * fit); sh = (UINT)(fh * fit);
            }
            const bool trim = bgMode == 1 || (bgMode == 4 && !hero_);
            const UINT cw_ = trim ? std::min(sw, j->w) : sw, ch_ = trim ? std::min(sh, j->h) : sh;
            crop = {(INT)(sw - cw_) / 2, (INT)(sh - ch_) / 2, (INT)cw_, (INT)ch_};
            j->w = cw_; j->h = ch_;
        }
        if (!j->h) j->h = std::max(1u, fw ? j->w * fh / fw : 1u);
        if (!crop.Width) { sw = j->w; sh = j->h; }
        j->px.resize(j->w * j->h * 4);
        if (FAILED(s->Initialize(f, sw, sh, WICBitmapInterpolationModeFant)) ||
            FAILED(c->Initialize(s, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, 0, 0, WICBitmapPaletteTypeCustom)) ||
            FAILED(c->CopyPixels(crop.Width ? &crop : 0, j->w * 4, (UINT)j->px.size(), j->px.data()))) j->px.clear();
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
static void applyFields(int i) {               // this game's saved edits
    for (const Field& f : fields) if (f.col >= 0) {
        const wstring v = get(i, f.key, games[i].f[f.col]);
        if (f.col == 10 && v.find(L", ") != wstring::npos) continue;     // an old list of release platforms, not this copy's
        games[i].f[f.col] = v;
    }
    if (games[i].f[16].empty()) games[i].f[16] = L"Plan to Play";     // ROMs and added games start with none
}
static void applyEdits() {
    for (int i = 0; i < (int)games.size(); i++) {
        if (games[i].id.empty()) games[i].id = games[i].f[0];
        applyFields(i);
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
    if (a[0] == L'#') return wcstoul(a.c_str() + 1, 0, 16);
    int src = _wtoi(get(i, L"source", L"0").c_str());
    int key = src == 1 ? 200000 + i : src == 2 ? -1 - i : i;
    return found.count(key) ? found[key] : found.count(i) ? found[i] : 0xdbbda1;
}
static void readHsv() {
    UINT32 c = accentFor(sel);
    float r = (c >> 16 & 255) / 255.f, g = (c >> 8 & 255) / 255.f, b = (c & 255) / 255.f;
    float hi = std::max({r, g, b}), d = hi - std::min({r, g, b});
    val = hi; sv = hi ? d / hi : 0;
    float h = !d ? 0 : hi == r ? std::fmod((g - b) / d, 6.f) : hi == g ? (b - r) / d + 2 : (r - g) / d + 4;
    hue = (h < 0 ? h + 6 : h) / 6;
}
static void pick() {                         // any change to the box or bar is manual mode
    wchar_t t[8]; wsprintfW(t, L"#%06x", fromHsv(hue, sv, val));
    put(sel, L"accent", t); accent = fromHsv(hue, sv, val);
}
static void request(int key, const wstring& path, UINT w, UINT h) {
    busy = true;
    wstring full = path.size() > 1 && path[1] == L':' ? path : data() + path;
    std::thread(decode, new Job{key, gen, w, h, full, {}}, win).detach();
}
static void makeBlur(const Job* j) {
    drop(prevBlur); prevBlur = blurBg; blurBg = 0;
    if (j->px.empty()) return;
    int step = std::max(1u, j->w / 192), w = j->w / step, hh = j->h / step;
    if (w < 1 || hh < 1) return;
    std::vector<BYTE> img(w * hh * 4);
    for (int y = 0; y < hh; y++) for (int x = 0; x < w; x++) for (int c = 0; c < 4; c++) {
        int sum = 0;
        for (int v = 0; v < step; v++) for (int u = 0; u < step; u++) sum += j->px[((y * step + v) * j->w + x * step + u) * 4 + c];
        img[(y * w + x) * 4 + c] = (BYTE)(sum / (step * step));
    }
    for (int pass = 0; pass < 4; pass++) {
        std::vector<BYTE> src = img; bool across = pass % 2 == 0;
        for (int y = 0; y < hh; y++) for (int x = 0; x < w; x++) for (int c = 0; c < 3; c++) {
            int sum = 0;
            for (int q = -2; q <= 2; q++)
                sum += src[((across ? y : std::max(0, std::min(hh - 1, y + q))) * w + (across ? std::max(0, std::min(w - 1, x + q)) : x)) * 4 + c];
            img[(y * w + x) * 4 + c] = (BYTE)(sum / 5);
        }
    }
    drop(prevHeavy); prevHeavy = heavyBg; heavyBg = 0;
    const int q = std::max(1, w / 40), hw = w / q, hhh = std::max(1, hh / q);
    std::vector<BYTE> soft(hw * hhh * 4);
    for (int y = 0; y < hhh; y++) for (int x = 0; x < hw; x++) for (int c = 0; c < 4; c++) {
        int sum = 0, n = 0;
        for (int v = std::max(0, (y - 1) * q); v < std::min(hh, (y + 2) * q); v++) for (int u = std::max(0, (x - 1) * q); u < std::min(w, (x + 2) * q); u++) { sum += img[(v * w + u) * 4 + c]; n++; }
        soft[(y * hw + x) * 4 + c] = (BYTE)(sum / std::max(1, n));
    }
    rt->CreateBitmap(D2D1::SizeU(hw, hhh), soft.data(), hw * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &heavyBg);
    rt->CreateBitmap(D2D1::SizeU(w, hh), img.data(), w * 4,
        D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &blurBg);
}
static void arrived(Job* j) {
    busy = false;
    if (j->gen == gen && rt) {
        ID2D1Bitmap* b = 0;
        if (!j->px.empty()) rt->CreateBitmap(D2D1::SizeU(j->w, j->h), j->px.data(), j->w * 4,
            D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &b);
        if (j->key >= 900000 && j->fw) srcSize[j->key] = std::to_wstring(j->fw) + L" x " + std::to_wstring(j->fh);
        if (j->key == 200000 + sel) titleT = 0;
        if (j->key == 100000 + sel) wideAt = GetTickCount64();
        if (j->key >= 0) { covers[j->key] = b; if (!j->px.empty() && j->key < 300000 && !(j->key >= 100000 && j->key < 200000)) found[j->key] = dominant(j->px); }
        else { drop(prevBg); prevBg = bg; bg = b; fade = 0; makeBlur(j); if (!j->px.empty()) found[j->key] = dominant(j->px); }
        accentTo = accentFor(sel);
        InvalidateRect(win, 0, FALSE);
    }
    delete j;
}
static wstring fontName = L"Segoe UI";
static IDWriteFontCollection* fontSet;
struct FontFiles : IDWriteFontCollectionLoader, IDWriteFontFileEnumerator {
    std::vector<wstring> files; int at = -1;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void** p) override { *p = 0; return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE CreateEnumeratorFromKey(IDWriteFactory*, const void*, UINT32, IDWriteFontFileEnumerator** e) override { at = -1; *e = this; return S_OK; }
    HRESULT STDMETHODCALLTYPE MoveNext(BOOL* has) override { *has = ++at < (int)files.size(); return S_OK; }
    HRESULT STDMETHODCALLTYPE GetCurrentFontFile(IDWriteFontFile** f) override { return dw->CreateFontFileReference(files[at].c_str(), 0, f); }
};
static std::vector<wstring> fontList;
static int fontAt;
static std::vector<wstring> fontFiles(const wstring& dir) {
    std::vector<wstring> out; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        const wchar_t* e = wcsrchr(f.cFileName, L'.');
        if (e && (!_wcsicmp(e, L".ttf") || !_wcsicmp(e, L".otf") || !_wcsicmp(e, L".ttc"))) out.push_back(dir + L"\\" + f.cFileName);
    } while (FindNextFileW(h, &f));
    FindClose(h); return out;
}
static void listFonts() {
    fontList = {L"Segoe UI"};
    wstring dir = here() + L"fonts"; CreateDirectoryW(dir.c_str(), 0);
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        const wchar_t* e = wcsrchr(f.cFileName, L'.');
        bool folder = (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && f.cFileName[0] != L'.';
        if (folder || (e && (!_wcsicmp(e, L".ttf") || !_wcsicmp(e, L".otf") || !_wcsicmp(e, L".ttc")))) fontList.push_back(f.cFileName);
    } while (FindNextFileW(h, &f));
    FindClose(h);
}
static void useFont(const wstring& path) {
    static std::vector<FontFiles*> loaders;      // each stays registered for the app's life
    fontName = L"Segoe UI"; fontSet = 0;
    if (path.empty()) return;
    FontFiles* l = new FontFiles; l->files = GetFileAttributesW(path.c_str()) & FILE_ATTRIBUTE_DIRECTORY ? fontFiles(path) : std::vector<wstring>{path}; loaders.push_back(l);
    IDWriteFontCollection* c = 0; IDWriteFontFamily* f = 0; IDWriteLocalizedStrings* n = 0;
    wchar_t name[128] = L"";
    if (SUCCEEDED(dw->RegisterFontCollectionLoader(l)) && SUCCEEDED(dw->CreateCustomFontCollection(l, "k", 1, &c)) &&
        c->GetFontFamilyCount() && SUCCEEDED(c->GetFontFamily(0, &f)) && SUCCEEDED(f->GetFamilyNames(&n)) && SUCCEEDED(n->GetString(0, name, 128))) {
        fontName = name; fontSet = c;
    }
}
struct Style { wstring font; int size = 100, shadow = 0, alpha = 70, weight = 0, stretch = 5, slant = 0; };
static Style styles[11];
static int fam, tElem, tFontAt, tSize = 100, tShadow, tAlpha = 70;
static std::map<wstring, std::pair<wstring, IDWriteFontCollection*>> fontCache;
static void famFont(int f, const wchar_t*& name, IDWriteFontCollection*& set) {
    name = fontName.c_str(); set = fontSet;
    auto i = fontCache.find(styles[f].font);
    if (!styles[f].font.empty() && i != fontCache.end()) { name = i->second.first.c_str(); set = i->second.second; }
}
static void text(const wstring& s, float size, bool bold, UINT32 rgb, D2D1_RECT_F r, float a = 1) {
    const wchar_t* fn; IDWriteFontCollection* fs; famFont(fam, fn, fs); size *= styles[fam].size / 100.f;
    IDWriteTextFormat* f = 0; ID2D1SolidColorBrush* b = 0;
    dw->CreateTextFormat(fn, fs, styles[fam].weight ? (DWRITE_FONT_WEIGHT)styles[fam].weight : bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
        (DWRITE_FONT_STYLE)styles[fam].slant, (DWRITE_FONT_STRETCH)styles[fam].stretch, size, L"en-us", &f);
    rt->CreateSolidColorBrush(D2D1::ColorF(rgb, a), &b);
    if (f && b && styles[fam].shadow) {
        float o = (float)styles[fam].shadow; ID2D1SolidColorBrush* sh = 0;
        rt->CreateSolidColorBrush(D2D1::ColorF(0, a * styles[fam].alpha / 100.f), &sh);
        if (sh) rt->DrawTextW(s.c_str(), (UINT32)s.size(), f, D2D1::RectF(r.left + o, r.top + o, r.right + o, r.bottom + o), sh, D2D1_DRAW_TEXT_OPTIONS_CLIP);
        drop(sh);
    }
    if (f && b) rt->DrawTextW(s.c_str(), (UINT32)s.size(), f, r, b, D2D1_DRAW_TEXT_OPTIONS_CLIP);
    drop(f); drop(b);
}
static int shownCount(float) { return columns; }
static float camTarget(float W) {
    static int first;
    if (leftLock) return (float)(first = pos);
    int n = columns - (horizontal ? 2 : 0), mid = n / 2;
    if (pos - first > mid) first = pos - mid;
    if (pos < first) first = pos;
    if (!loops()) first = std::max(0, std::min(first, (int)games.size() - n));
    return (float)first;
}
static void redraw() { InvalidateRect(win, 0, FALSE); }
// Icon plus label; returns where the next hint starts.
static void icon(Btn id, float x) {
    float sc = iconPct / 100.f, cy = 1080 - barH / 2.f;
    D2D1_MATRIX_3X2_F old; rt->GetTransform(&old);
    rt->SetTransform(D2D1::Matrix3x2F::Scale(sc, sc, {x, cy}) * old);
    drawButton(rt, dw, id, x, cy);
    rt->SetTransform(old);
}
static float hint(float x, Btn id, const wchar_t* label) {
    const int was = fam; fam = 5;
    wstring str = label; if (hintCaps) CharUpperW(&str[0]);
    const wchar_t* s = str.c_str();
    icon(id, x);
    float tx = x + 40 * iconPct / 100.f + 10, cy = 1080 - barH / 2.f, w = lstrlenW(s) * hintSize * .6f;
    if (hintShadow) text(s, (float)hintSize, hintBold != 0, 0x000000, {tx + 2, cy - hintSize * .7f + 2, tx + w + 62, cy + hintSize + 2}, .8f);
    text(s, (float)hintSize, hintBold != 0, 0xf5f5f5, {tx, cy - hintSize * styles[5].size * .0068f, tx + w + 60, cy + hintSize * styles[5].size / 100.f});
    fam = was; return tx + w + 28;
}
static void bgRects(ID2D1Bitmap* m, float W, D2D1_RECT_F& src, D2D1_RECT_F& dst) {
    D2D1_SIZE_F z = m->GetSize();
    const bool hero = bgMode == 3 || (bgMode == 4 && z.width / z.height > W / 1080 * 1.25f);
    float hh = bgMode == 2 ? 1080 * bgHeight / 100.f : hero ? (bgHeight < 100 ? 1080 * bgHeight / 100.f : std::min(1080.f, W * z.height / z.width)) : 1080;
    src = {0, 0, z.width, z.height}; dst = {0, 0, W, hh};
    if (!bgMode) return;
    float sc = std::max(W / z.width, hh / z.height), cw = W / sc, ch = hh / sc, x = (z.width - cw) / 2, y = bgMode == 2 || hero ? 0 : (z.height - ch) / 2;
    src = {x, y, x + cw, y + ch};
}
static void coverRects(ID2D1Bitmap* m, float W, D2D1_RECT_F& src, D2D1_RECT_F& dst) {
    D2D1_SIZE_F z = m->GetSize();
    const float sc = std::max(W / z.width, 1080 / z.height), cw = W / sc, ch = 1080 / sc, x = (z.width - cw) / 2, y = (z.height - ch) / 2;
    src = {x, y, x + cw, y + ch}; dst = {0, 0, W, 1080};
}
static void drawBlur(float W, D2D1_RECT_F clip, float alpha = 1) {
    rt->PushAxisAlignedClip(clip, D2D1_ANTIALIAS_MODE_ALIASED);
    D2D1_RECT_F src, dst;
    if (prevBlur && fade < 1) { coverRects(prevBlur, W, src, dst); rt->DrawBitmap(prevBlur, dst, alpha, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, src); }
    if (blurBg) { coverRects(blurBg, W, src, dst); rt->DrawBitmap(blurBg, dst, alpha * std::min(1.f, ease(1, fade)), D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, src); }
    rt->PopAxisAlignedClip();
}
static void aeroTop(float W);
static void aeroTop(float W) {
    if (barStyle != 1) return;
    float top = 1080.f - barH;
    ID2D1GradientStopCollection* st = 0; ID2D1LinearGradientBrush* gr = 0; ID2D1SolidColorBrush* b = 0;
    D2D1_GRADIENT_STOP stops[2] = {{0, D2D1::ColorF(1, 1, 1, barGloss / 100.f * barAlpha / 100.f * barFade)}, {1, D2D1::ColorF(1, 1, 1, 0)}};
    if (SUCCEEDED(rt->CreateGradientStopCollection(stops, 2, &st)) &&
        SUCCEEDED(rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({0, top}, {0, top + barH / 2.f}), st, &gr)))
        rt->FillRectangle({0, top, W, top + barH / 2.f}, gr);
    if (barLine && SUCCEEDED(rt->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, .28f * barAlpha / 100.f * barFade), &b))) rt->FillRectangle({0, top, W, top + 1}, b);
    drop(gr); drop(st); drop(b);
}
static void hintBar(float W) {
    if (!barStyle) return;
    ID2D1SolidColorBrush* b = 0; rt->CreateSolidColorBrush(D2D1::ColorF(0, barStyle == 2 ? 1.f : barStyle == 3 ? .55f : 0.f), &b);
    D2D1_RECT_F r = {0, 1080.f - barH, W, 1080};
    if (barStyle == 1) drawBlur(W, r, barFade * barAlpha / 100.f);
    if (barStyle == 1 && barTone && b) { b->SetColor(D2D1::ColorF(barTone > 0 ? 0xffffff : 0, std::abs(barTone) / 100.f * barAlpha / 100.f)); rt->FillRectangle(r, b); b->SetColor(D2D1::ColorF(0, 0.f)); }
    if (b) { b->SetOpacity(barFade * barAlpha / 100.f); rt->FillRectangle(r, b); b->SetOpacity(1); }
    drop(b);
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
static const wchar_t* statusNames[] = {L"Plan to Play", L"Playing", L"Paused", L"Dropped", L"Backlog", L"Completed", L"Abandoned"};
static int statNum(int i, const wchar_t* key) { return GetPrivateProfileIntW(games[i].id.c_str(), key, 0, (data() + L"stats.ini").c_str()); }
static void setNum(int i, const wchar_t* key, int v) { WritePrivateProfileStringW(games[i].id.c_str(), key, std::to_wstring(v).c_str(), (data() + L"stats.ini").c_str()); }
static void setStatus(int i, const wchar_t* to) {
    games[i].f[16] = to; put(i, L"status", to); setNum(i, L"recent", 0); setNum(i, L"recentsec", 0);
}
// Dropped, Completed and Abandoned are only ever set by hand.
static void autoStatus(int i, int session, ULONGLONG total, ULONGLONG last, ULONGLONG now_s) {
    const wstring st = games[i].f[16];
    if (st == L"Dropped" || st == L"Completed" || st == L"Abandoned") return;
    if (session) {
        setNum(i, L"count", statNum(i, L"count") + 1); setNum(i, L"recent", statNum(i, L"recent") + 1); setNum(i, L"recentsec", statNum(i, L"recentsec") + session);
    }
    if (st != L"Playing" && statNum(i, L"recent") >= 3 && statNum(i, L"recentsec") >= 3600) setStatus(i, L"Playing");
    else if (st == L"Playing" && last && now_s > last + 14 * 86400) setStatus(i, L"Paused");
    else if ((st.empty() || st == L"Plan to Play") && statNum(i, L"count") >= 3 && total < 900) setStatus(i, L"Backlog");
}
static void record(int i, ULONGLONG add) {
    wstring file = data() + L"stats.ini";
    HANDLE h = CreateFileW(file.c_str(), GENERIC_WRITE, 0, 0, CREATE_NEW, 0, 0);   // UTF-16 keeps any title
    if (h != INVALID_HANDLE_VALUE) { DWORD n; WriteFile(h, "\xff\xfe", 2, &n, 0); CloseHandle(h); }
    ULONGLONG total = stat(i, L"seconds", 8) + add;
    WritePrivateProfileStringW(games[i].id.c_str(), L"seconds", std::to_wstring(total).c_str(), file.c_str());
    autoStatus(i, (int)add, total, 0, unixNow());
    WritePrivateProfileStringW(games[i].id.c_str(), L"last", std::to_wstring(unixNow()).c_str(), file.c_str());
}
static wstring played(int i) {
    ULONGLONG t = stat(i, L"seconds", 8), last = stat(i, L"last", 9);
    wstring r = L"Played " + (t < 3600 ? std::to_wstring(t / 60) + L" min" : std::to_wstring(t / 3600) + L"h " + std::to_wstring(t / 60 % 60) + L"m");
    if (!last) return r + L"  •  Never launched";
    ULONGLONG d = unixNow() > last ? unixNow() - last : 0;
    const ULONGLONG size[] = {31536000, 2592000, 86400, 3600, 60};
    const wchar_t* unit[] = {L" year", L" month", L" day", L" hour", L" minute"};
    for (int u = 0; u < 5; u++)
        if (d >= size[u]) return r + L"  •  " + std::to_wstring(d / size[u]) + unit[u] + (d / size[u] > 1 ? L"s ago" : L" ago");
    return r + L"  •  Just now";
}
static wstring folderSetting(), keySaved(const wchar_t*);
struct Opt { const wchar_t* label; const wchar_t* key; int* v; int lo, hi, step, tab; const wchar_t** names; };
static int aSel, inRight;
static bool slideSel;
static wstring typed;
static const wchar_t* elemNames[] = {L"Menus and other", L"Game title and info", L"Line under logo", L"Play button", L"Clock and weather", L"Button hints", L"Details under title", L"Settings tabs", L"Headers", L"Stat label", L"Stat value"};
static const wchar_t* presetLabel[] = {L"Smooth", L"Linear", L"Ease in-out", L"Ease in", L"Overshoot"};
static Opt opts[] = {
    {L"Games folder (A to choose)",0,0,0,0,0,0,0}, {L"Set every game to Plan to Play (A)",L"yplan",0,0,0,0,0,0}, {L"Font (fonts folder)",L"font",0,0,0,0,0,0},
    {L"Settings and menu background",L"setbg",&setBg,0,4,1,0,bgStyleNames}, {L"Settings tab style",L"tabstyle",&tabStyle,0,3,1,0,tabStyles}, {L"Settings tab colour",L"tabcolor",&tabColor,0,4,1,0,pickNames}, {L"Show arrows on choices",L"arrows",&arrows,0,1,1,0,onNames}, {L"Show item counters",L"counter",&counter,0,1,1,0,onNames},
    {L"Menu title side position",L"menux",&menuX,-40,200,4,0,0}, {L"Menu title height",L"menuy",&menuY,-40,100,4,0,0},
    {L"Settings text size",L"settext",&setText,16,34,1,0,0}, {L"Settings row height",L"setrow",&setRow,36,80,2,0,0},
    {L"Settings row gap",L"setgap",&setGap,0,20,1,0,0}, {L"Settings selector colour",L"setsel",&setSel,0,4,1,0,pickNames}, {L"Main menu selector colour",L"menusel",&menuSel,0,4,1,0,pickNames},
    {L"Menu theme",L"menutheme",&menuTheme,0,7,1,0,themeNames}, {L"Custom: background",L"custombg",&custBg,0,1,1,0,custBgNames}, {L"Gradient top opacity %",L"customtop",&custTop,0,100,5,0,0}, {L"Gradient bottom opacity %",L"custombot",&custBottom,0,100,5,0,0}, {L"Custom card opacity %",L"customcard",&custCard,0,100,5,0,0}, {L"Lossless Scaling card",L"lsadd",&lsAdd,0,1,1,0,lsNames}, {L"Scale countdown (s)",L"lsdelay",&lsDelay,0,10,1,0,0}, {L"Ultra light overlay",L"ultralight",&ultraLight,0,1,1,0,onNames}, {L"Pause game while overlay is open",L"pausegame",&pauseGame,0,1,1,0,onNames}, {L"Overlay player",L"overlayplayer",&overlayPlayer,0,2,1,0,playerNames}, {L"GPU to monitor",L"gpu",&gpuChoice,0,0,1,0,gpuNames},
    {L"GPU rendering (beta)",L"gpurender",&gpuRender,0,1,1,0,onNames},   // BETA-GPU
    {L"Show year",L"clockyear",&clockYear,0,1,1,0,onNames}, {L"Time right of the date",L"clockright",&clockRight,0,1,1,0,onNames}, {L"Clock side position",L"clockx",&clockX,-300,40,4,0,0}, {L"Clock height",L"clocky",&clockY,-30,120,4,0,0}, {L"Clock spacing",L"clockpad",&clockPad,4,80,2,0,0}, {L"Clock separators",L"clocksep",&clockSep,0,2,1,0,sepNames},
    {L"Player aero",L"playeraero",&playerAero,0,1,1,0,onNames}, {L"Player side position",L"cardx",&playerX,-500,300,10,0,0}, {L"Player height",L"cardy",&playerY,-100,100,5,0,0}, {L"Player size %",L"playersize",&playerSize,60,115,5,0,0},
    {L"Toggle and slider colour",L"ctlcolor",&ctlColor,0,4,1,0,ctlNames}, {L"Hide mouse on controller",L"hidemouse",&hideMouse,0,1,1,0,onNames},
    {L"SteamGridDB key (A to type)",L"sgdb:key",0,0,0,0,0,0},
    {L"IGDB client ID (A to type)",L"igdb:id",0,0,0,0,0,0},
    {L"IGDB client secret (A to type)",L"igdb:secret",0,0,0,0,0,0},
    {L"Covers per row",L"columns",&columns,5,10,1,1,0},
    {L"Spacing",L"spacing",&spacing,0,60,4,1,0},
    {L"Corner radius",L"corner",&corner,0,40,2,1,0},
    {L"Vertical ratio",L"tallratio",&tallAR,0,3,1,1,tallNames},
    {L"Horizontal cover",L"horizontal",&horizontal,0,1,1,1,onNames},
    {L"Horizontal ratio",L"wideratio",&wideAR,0,3,1,1,wideNames},
    {L"Selector on the left",L"leftlock",&leftLock,0,1,1,1,onNames},
    {L"Hide games left of wide cover",L"hideleft",&hideLeft,0,1,1,1,onNames},
    {L"Loop game list",L"loop",&looping,0,1,1,1,onNames}, {L"Return-to-start card from (games)",L"loopmin",&loopMin,2,40,1,1,0},
    {L"Cover selector gap",L"selgap",&selGap,0,30,1,2,0}, {L"Button selector gap",L"btngap",&btnGap,0,30,1,2,0}, {L"Selector colour",L"selcolor",&selColor,0,3,1,2,selNames},
    {L"Selector thickness",L"thickness",&thick,1,10,1,2,0},
    {L"Glow strength",L"glow",&glow,0,10,1,2,0},
    {L"Glow direction",L"glowdir",&glowDir,0,8,1,2,glowNames},
    {L"Glow distance",L"glowdist",&glowDist,0,30,2,2,0},
    {L"Shadow direction",L"shadowdir",&shadowDir,0,7,1,2,dirNames},
    {L"Shadow distance",L"shadowdist",&shadowDist,0,30,2,2,0},
    {L"Mirror: selected cover",L"mirrorsel",&mirSel,0,1,1,2,onNames},
    {L"Mirror: other covers",L"mirrorall",&mirAll,0,1,1,2,onNames},
    {L"Fit",L"bgmode",&bgMode,0,4,1,3,modeNames},
    {L"Mirror art into the space",L"fillmirror",&fillMirror,0,1,1,3,onNames}, {L"Space under hero art",L"herofill",&heroFill,0,2,1,3,fillNames}, {L"Slow zoom",L"bgzoom",&bgZoom,0,1,1,3,onNames}, {L"Custom height %",L"bgheight",&bgHeight,40,100,5,3,0},
    {L"Bottom gradient %",L"gradient",&shade,0,100,10,3,0},
    {L"Left gradient %",L"leftgradient",&leftShade,0,100,10,3,0},
    {L"Logo on main screen",L"logo",&showLogo,0,1,1,4,onNames},
    {L"Logo size %",L"logosize",&logoSize,50,200,10,4,0},
    {L"Play button width",L"btnw",&btnW,150,600,10,4,0},
    {L"Button corner",L"btnround",&btnRound,0,60,2,4,0},
    {L"Play text offset",L"playoff",&playOff,-100,100,2,4,0}, {L"Aero side buttons",L"btnaero",&btnAero,0,1,1,4,onNames}, {L"Title below cover",L"showtitle",&showTitle,0,1,1,4,onNames}, {L"Play details below cover",L"showplayed",&showPlayed,0,1,1,4,onNames}, {L"Cover list bottom margin",L"marginb",&marB,40,260,4,4,0}, {L"Cover list left margin",L"marginl",&marL,0,240,4,4,0}, {L"Cover list right margin",L"marginr",&marR,0,240,4,4,0}, {L"Mirror distance",L"mirrorgap",&mirGap,0,60,2,4,0}, {L"Performance overlay hotkey (RTSS)",L"osdkey",&osdKey,0,3,1,4,osdNames}, {L"Hint bar on main screen",L"mainhints",&mainHints,0,1,1,4,onNames},
    {L"Button top highlight",L"topline",&topLine,0,1,1,4,onNames}, {L"Play button glow",L"playglow",&playGlow,0,1,1,4,glowModes}, {L"Aero stat boxes",L"stataero",&statAero,0,1,1,4,onNames}, {L"HLTB time to show",L"hltbshow",&hltbShow,0,2,1,2,hltbShowNames}, {L"Stat boxes above Play",L"showtime",&showTime,0,1,1,4,onNames}, {L"Button highlight %",L"hialpha",&hiAlpha,0,100,5,4,0}, {L"Button shadow %",L"loalpha",&loAlpha,0,100,5,4,0}, {L"Sharp highlight edge",L"hisharp",&hiSharp,0,1,1,4,onNames}, {L"Genre below cover",L"showgenre",&showGenre,0,1,1,4,onNames}, {L"Left edge of logo and buttons",L"contentx",&contentX,16,200,4,4,0}, {L"Letter spacing under logo",L"linespace",&lineSpace,0,14,1,4,0}, {L"Capitals under logo",L"linecaps",&lineCaps,0,1,1,4,onNames}, {L"Age rating box",L"showage",&showAge,0,1,1,4,onNames}, {L"Age rating system",L"agemode",&ageMode,0,1,1,4,ageNames}, {L"Use custom offsets",L"shifton",&shiftOn,0,1,1,4,onNames}, {L"Logo X",L"logox",&logoDX,-60,800,4,4,0}, {L"Logo Y",L"logoy",&logoDY,-300,200,4,4,0},
    {L"Developer line X",L"subx",&subDX,-60,800,4,4,0}, {L"Developer line Y",L"suby",&subDY,-300,200,4,4,0}, {L"Stat boxes X",L"statx",&statDX,-60,800,4,4,0}, {L"Stat boxes Y",L"staty",&statDY,-300,200,4,4,0},
    {L"HowLongToBeat times",L"hltb",&hltbOn,0,1,1,4,onNames}, {L"HowLongToBeat section",L"hltbcard",&hltbCard,0,1,1,4,hltbCardNames}, {L"Left section width %",L"detsplit",&detSplit,40,80,2,4,0}, {L"Card side margin (extra)",L"cardside",&cardSide,-40,300,4,4,0}, {L"Card bottom margin",L"cardbot",&cardBottom,0,100,2,4,0}, {L"Genre position",L"genrepos",&genreBelow,0,1,1,4,genreNames}, {L"Details layout",L"detstyle",&detStyle,0,1,1,4,detStyleNames}, {L"Details bar height",L"deth",&detH,160,520,15,4,0}, {L"Details bar colour",L"detcolor",&detColour,0,7,1,4,boxNames}, {L"Details bar opacity %",L"detalpha",&detAlpha,0,100,5,4,0}, {L"Line under logo",L"submode",&subMode,0,1,1,4,subNames}, {L"Title side margin",L"titlemx",&titleMX,-60,200,4,4,0}, {L"Title top margin",L"titlemy",&titleMY,-30,80,2,4,0}, {L"Title to details gap",L"titlegap",&titleGap,-10,60,2,4,0},
    {L"Play triangle size %",L"trisize",&triSize,50,200,5,4,0}, {L"Triangle to text",L"trigap",&triGap,0,60,2,4,0}, {L"Aero button brightness",L"aerotone",&aeroTone,-80,80,5,4,0}, {L"Aero follows left gradient",L"aeroleft",&aeroLeft,0,1,1,4,onNames},
    {L"Small button size",L"smsize",&smSize,36,120,3,4,0}, {L"Gap between small buttons",L"smgap",&smGap,0,60,2,4,0}, {L"Gap after Play button",L"playgap",&playGap,0,80,2,4,0}, {L"Small button icon size %",L"iconsm",&iconSize,50,170,5,4,0},
    {L"Small button colour",L"smcolor",&smColor,0,7,1,4,boxNames}, {L"Small button opacity %",L"smalpha",&smAlpha,0,100,5,4,0}, {L"Small button outline",L"smline",&smLine,0,1,1,4,onNames},
    {L"Stat box colour",L"stcolor",&stColor,0,7,1,4,boxNames}, {L"Stat box opacity %",L"stalpha",&stAlpha,0,100,5,4,0}, {L"Play button height",L"btnh",&btnH,40,120,4,4,0}, {L"Button selector colour",L"bselcolor",&bSel,0,3,1,4,selNames}, {L"Button selector thickness",L"bthick",&bThick,1,10,1,4,0}, {L"Button glow",L"bglow",&bGlow,0,10,1,4,0},
    {L"Aero brightness",L"bartone",&barTone,-80,80,5,5,0}, {L"Aero white fade %",L"bargloss",&barGloss,0,60,2,5,0}, {L"Aero top line",L"barline",&barLine,0,1,1,5,onNames}, {L"Show Menu",L"h0",&hintMask[0],0,1,1,5,onNames}, {L"Show Play",L"h1",&hintMask[1],0,1,1,5,onNames}, {L"Show Details",L"h2",&hintMask[2],0,1,1,5,onNames}, {L"Show Jump",L"h3",&hintMask[3],0,1,1,5,onNames}, {L"Show Options",L"h4",&hintMask[4],0,1,1,5,onNames},
    {L"Hint screen margin",L"hintedge",&hintEdge,0,160,4,5,0}, {L"Hint padding",L"hintpad",&hintPad,8,80,2,5,0}, {L"Hold ring size %",L"ringsize",&ringSize,60,180,5,5,0}, {L"Hold ring thickness",L"ringw",&ringW,2,12,1,5,0}, {L"Hold ring outline",L"ringline",&ringLine,0,4,1,5,0},
    {L"Background",L"barstyle",&barStyle,0,3,1,5,barNames},
    {L"Background opacity %",L"baralpha",&barAlpha,0,100,5,5,0},
    {L"Height",L"barheight",&barH,40,100,3,5,0},
    {L"Icon size %",L"iconsize",&iconPct,60,180,10,5,0},
    {L"Text size",L"hintsize",&hintSize,12,34,1,5,0},
    {L"Bold",L"hintbold",&hintBold,0,1,1,5,onNames},
    {L"All caps",L"hintcaps",&hintCaps,0,1,1,5,onNames},
    {L"Text shadow",L"hintshadow",&hintShadow,0,1,1,5,onNames},
    {L"Curve preset",L"q0",0,0,0,0,6,0}, {L"Curve preset",L"q1",0,0,0,0,6,0}, {L"Curve preset",L"q2",0,0,0,0,6,0}, {L"Curve preset",L"q3",0,0,0,0,6,0}, {L"Curve preset",L"q6",0,0,0,0,6,0},
    {L"Scroll: motion",L"scmode",&scMode,0,1,1,6,motionNames}, {L"Scroll: curve (A, custom motion)",L"c0",0,0,0,0,6,0},
    {L"Scroll: time ms",L"scms",&scMs,0,800,10,6,0},
    
    
    
    
    {L"Cover picture: curve",L"c6",0,0,0,0,6,0}, {L"Covers: motion",L"covd",&coverD,0,3,1,6,slideNames}, {L"Covers: time ms",L"cdms",&cdMs,0,900,20,6,0}, {L"Covers: curve",L"c7",0,0,0,0,6,0}, {L"Logo and buttons: time ms",L"ldms",&ldMs,0,900,20,6,0}, {L"Logo and buttons: curve",L"c8",0,0,0,0,6,0},
    {L"Covers: motion",L"covh",&coverH,0,3,1,6,slideNames}, {L"Covers: time ms",L"chms",&chMs,0,900,20,6,0}, {L"Covers: curve",L"c9",0,0,0,0,6,0}, {L"Logo and buttons: time ms",L"lhms",&lhMs,0,900,20,6,0}, {L"Logo and buttons: curve",L"c10",0,0,0,0,6,0},
    {L"Details card: motion",L"cardm",&cardIn,0,2,1,6,cardMotionNames}, {L"Details card: time ms",L"cardms",&cardInMs,0,900,20,6,0}, {L"Details card: curve",L"c11",0,0,0,0,6,0},
    {L"Details card: motion",L"cardmh",&cardOut,0,2,1,6,cardMotionNames}, {L"Details card: time ms",L"cardmsh",&cardOutMs,0,900,20,6,0}, {L"Details card: curve",L"c12",0,0,0,0,6,0},
    {L"Cover picture: time ms",L"imgms",&imgMs,0,800,10,6,0},
    {L"Background: curve",L"c1",0,0,0,0,6,0},
    {L"Background: time ms",L"bgms",&bgMs,0,1500,50,6,0},
    {L"Background: style",L"bgstyle",&bgStyle,0,1,1,6,bgNames},
    {L"Logo: curve",L"c2",0,0,0,0,6,0},
    {L"Logo: time ms",L"lgms",&lgMs,0,1000,25,6,0},
    {L"Logo: style",L"lgstyle",&lgStyle,0,3,1,6,logoNames},
    {L"Menus: curve",L"c3",0,0,0,0,6,0},
    {L"Menus: time ms",L"mnms",&mnMs,0,600,20,6,0},
    {L"Vertical cover max width",L"maxcover",&maxCover,200,1200,100,7,0},
    {L"Horizontal cover max width",L"maxwide",&maxWide,460,1840,115,7,0},
    {L"Background max width",L"maxbg2",&maxBg,1280,3840,320,7,0},
    {L"Logo max width",L"maxlogo",&maxLogo,200,1600,100,7,0},
    {L"Icon max width",L"maxicon",&maxIcon,64,512,64,7,0},
    {L"Details from",L"p0",&pref[0],0,2,1,8,detailNames},
    {L"Vertical cover from",L"p1",&pref[1],0,2,1,8,srcNames},
    {L"Horizontal cover from",L"p2",&pref[2],0,2,1,8,srcNames},
    {L"Background from",L"p3",&pref[3],0,2,1,8,srcNames},
    {L"Logo from",L"p4",&pref[4],0,1,1,8,srcNames},
    {L"Icon from",L"p5",&pref[5],0,0,1,8,srcNames},
    {L"Vertical cover resolution",L"res1",&resP[1],0,2,1,8,resNames},
    {L"Horizontal cover resolution",L"res2",&resP[2],0,2,1,8,resNames},
    {L"Background resolution",L"res3",&resP[3],0,2,1,8,resNames},
    {L"Logo resolution",L"res4",&resP[4],0,2,1,8,resNames},
    {L"Icon resolution",L"res5",&resP[5],0,2,1,8,resNames},
    {L"Text element",L"telem",&tElem,0,10,1,9,elemNames}, {L"Font variant",L"tvar",0,0,0,0,9,0}, {L"Font",L"tfont",0,0,0,0,9,0}, {L"Size %",L"tsize",&tSize,60,160,5,9,0}, {L"Shadow distance",L"tshadow",&tShadow,0,8,1,9,0}, {L"Shadow strength %",L"talpha",&tAlpha,0,100,5,9,0},
    {L"Play button aero outline",L"playaero",&playAero,0,1,1,10,onNames}, {L"Bottom gradient on details",L"detgrad",&detGrad,0,1,1,10,onNames}, {L"Left gradient on details",L"detleft",&detLeft,0,1,1,10,onNames}, {L"Aero detail cards",L"cardaero",&cardAero,0,1,1,10,onNames},
    {L"Card blur brightness",L"cardtone",&cardTone,-80,80,5,10,0}, {L"Cards follow gradients",L"cardgrad",&cardGrad,0,1,1,10,onNames}};
static int optStart() { int i = 0; while (opts[i].tab < stab) i++; return i; }
static int optCount() { int n = 0; for (auto& o : opts) n += o.tab == stab; return n; }
struct Group { int tab; const wchar_t *name, *keys; };   // "#Text" is a section heading
static const Group groups[] = {
    {0, L"Library", L"#Games @folder yplan hidemouse #Online keys sgdb:key igdb:id igdb:secret"},
    {0, L"Menu and overlay", L"menutheme"},
    {0, L"Custom menu theme", L"custombg customtop custombot customcard lsadd lsdelay"},
    {0, L"Beta", L"gpurender"},   // BETA-GPU
    {0, L"Clock", L"clockyear clockright clockx clocky clockpad clocksep"},
    {0, L"In-game overlay", L"ultralight pausegame overlayplayer gpu osdkey"},
    {1, L"Layout", L"#Covers columns spacing corner tallratio #Wide cover horizontal wideratio hideleft #List leftlock loop loopmin marginl marginr marginb"},
    {1, L"Fonts", L"#Main font #Per text style telem tfont tvar tsize tshadow talpha"},
    {1, L"Selection", L"#Ring selcolor thickness selgap #Glow glow glowdir glowdist"},
    {1, L"Effects", L"#Shadow shadowdir shadowdist #Mirror mirrorsel mirrorall mirrorgap"},
    {1, L"Background", L"#Art bgmode bgheight herofill fillmirror bgzoom #Gradients gradient leftgradient detgrad detleft"},
    {1, L"Menus", L"#Look setbg menusel setsel ctlcolor #Settings tabs tabstyle tabcolor #Settings rows settext setrow setgap arrows counter #Main menu menux menuy #Hold ring ringsize ringw ringline"},
    {2, L"Game info", L"#Logo logo logosize submode #Placement contentx shifton logox logoy subx suby statx staty #Line under logo linespace linecaps showage agemode #Under cover showtitle showplayed showgenre titlemx titlemy titlegap #Above buttons showtime hltbshow stataero stcolor stalpha"},
    {2, L"Buttons", L"#Play btnw btnh btnround playoff trisize trigap playgap #Small buttons smsize smgap iconsm smcolor smalpha smline #Selector bselcolor bthick btngap bglow playglow #Highlight topline hialpha loalpha hisharp #Aero playaero btnaero aerotone aeroleft"},
    {2, L"Hint bar", L"#Bar mainhints barstyle baralpha barheight bartone bargloss barline #Text hintedge hintpad iconsize hintsize hintbold hintcaps hintshadow #Show h0 h1 h2 h3 h4"},
    {2, L"Details page", L"#Layout detstyle hltb hltbcard detsplit cardside cardbot genrepos #Bar deth detcolor detalpha cardaero cardtone cardgrad"},
    {2, L"Media player", L"playeraero cardx cardy playersize"},
    {3, L"Scrolling", L"scmode scms q0 c0"}, {3, L"Background", L"bgstyle bgms q1 c1"}, {3, L"Logo", L"lgstyle lgms q2 c2"}, {3, L"Menus", L"mnms q3 c3"},
    {3, L"Cover picture", L"imgms q6 c6"}, {3, L"To details", L"covd cdms c7 ldms c8 cardm cardms c11"}, {3, L"To home", L"covh chms c9 lhms c10 cardmh cardmsh c12"},
    {4, L"Download size", L"maxcover maxwide maxbg maxlogo maxicon"},
    {4, L"Auto download", L"#Source p0 p1 p2 p3 p4 p5 #Resolution res1 res2 res3 res4 res5"}};
static const wchar_t* setTabs[] = {L"General", L"Interface", L"Home screen", L"Animation", L"Metadata"};
struct Row { int opt; wstring head; };
static std::vector<const Group*> tabGroups() { std::vector<const Group*> v; for (auto& g : groups) if (g.tab == stab) v.push_back(&g); return v; }
static std::vector<Row> groupRows(const Group& g) {
    std::vector<Row> out; std::wistringstream in(g.keys); wstring word, head; bool naming = false;
    while (in >> word) {
        if (word[0] == L'#') { head = word.substr(1); naming = true; continue; }
        int at = -1;
        for (int n = 0; n < (int)(sizeof opts / sizeof *opts); n++)
            if (word == L"@folder" ? !opts[n].key : opts[n].key && word == opts[n].key) at = n;
        if (at < 0) { if (naming) head += L" " + word; continue; }     // further words of a heading
        out.push_back({at, head}); head.clear(); naming = false;
    }
    return out;
}
static std::vector<Row> curRows() { return groupRows(*tabGroups()[aSel]); }
static int rowCount() { return (int)curRows().size(); }
static int rowOpt(int i) { return curRows()[std::max(0, std::min(i, rowCount() - 1))].opt; }
static int curOpt() { return rowOpt(item); }
static void scanFolder(), chooseFolder(), addDialog(), openExeList(), removeGame(), openNew(const wstring&);
static bool isRemoved(const wstring& id);
static std::vector<int> queue;
static bool autoBusy;
static void resetAnimations(), resetTab(), loadStyles();
static void loadFont(), cycleFont(int);
static void cycleFace(int, int);
static wstring faceName(int);
static wstring keySaved(const wchar_t*);
static void measureSize(int);
static void setStatus(int, const wchar_t*);
static void loadEmus();
static void drawScrape(float W, ID2D1SolidColorBrush* b);
static void scrapeCommit(), scrapeConfirm(), scrapeNav(int, int), scrape(), fetchWeather(), autoDownload(int, wstring, int), scrollArt(int);
static float textWidth(const wstring& s, float size, bool bold) {
    if (!size) { size = (float)hintSize; bold = hintBold != 0; }
    IDWriteTextFormat* f = 0; IDWriteTextLayout* l = 0; DWRITE_TEXT_METRICS m{};
    const wchar_t* fn; IDWriteFontCollection* fs; famFont(fam, fn, fs); size *= styles[fam].size / 100.f;
    dw->CreateTextFormat(fn, fs, bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
        DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", &f);
    if (f && SUCCEEDED(dw->CreateTextLayout(s.c_str(), (UINT32)s.size(), f, 2000, 100, &l))) l->GetMetrics(&m);
    drop(l); drop(f); return m.width;
}
struct Hint { Btn id; const wchar_t* label; float hold; };
static void hintsRight(float W, std::vector<Hint> list) {
    float x = W - hintEdge, cy = 1080 - barH / 2.f, sc = iconPct / 100.f;
    for (int i = (int)list.size() - 1; i >= 0; i--) {
        wstring t = list[i].label; if (hintCaps) CharUpperW(&t[0]);
        fam = 5; x -= 40 * sc + 10 + textWidth(t, 0, false); fam = 0;
        if (list[i].hold >= 0) {
            D2D1_POINT_2F c = {x + (40 * sc) / 2 + (sc - 1) * 0, cy};
            float rad = (20 * sc + 3 + ringW / 2.f) * ringSize / 100.f;
            ID2D1SolidColorBrush* b = 0; rt->CreateSolidColorBrush(D2D1::ColorF(0x999999, .45f), &b);
            if (b) {
                rt->DrawEllipse({c, rad, rad}, b, (float)ringW);
                if (ringLine) { rt->DrawEllipse({c, rad + ringW / 2.f, rad + ringW / 2.f}, b, (float)ringLine); }
                b->SetColor(D2D1::ColorF(0xffffff));
                float t = std::min(.999f, list[i].hold), an = t * 6.2832f - 1.5708f;
                ID2D1Factory* fac = 0; ID2D1PathGeometry* g = 0; ID2D1GeometrySink* k_ = 0;
                rt->GetFactory(&fac);
                if (t > 0 && SUCCEEDED(fac->CreatePathGeometry(&g)) && SUCCEEDED(g->Open(&k_))) {
                    k_->BeginFigure({c.x, c.y - rad}, D2D1_FIGURE_BEGIN_HOLLOW);
                    k_->AddArc({{c.x + rad * std::cos(an), c.y + rad * std::sin(an)}, {rad, rad}, 0, D2D1_SWEEP_DIRECTION_CLOCKWISE,
                                t > .5f ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL});
                    k_->EndFigure(D2D1_FIGURE_END_OPEN); k_->Close();
                    rt->DrawGeometry(g, b, (float)ringW);
                }
                drop(k_); drop(g); drop(fac);
                drop(b);
            }
        }
        hint(x, list[i].id, list[i].label);
        x -= (float)hintPad;
    }
}
static float coverBase() { return 1080.f - marB + (!showTitle) * 28 + (!showPlayed) * 28 - showGenre * 24; }
// Blurred background in a rounded shape, lined up with the screen behind it.
static void aeroFill(float W, D2D1_ROUNDED_RECT r, int tone, bool follow, bool line = true) {
    ID2D1SolidColorBrush* b = 0; ID2D1BitmapBrush* bb = 0; ID2D1GradientStopCollection* st = 0; ID2D1LinearGradientBrush* gr = 0;
    rt->CreateSolidColorBrush(D2D1::ColorF(0x808080, .35f), &b);
    if (blurBg && SUCCEEDED(rt->CreateBitmapBrush(blurBg, &bb))) {
        D2D1_RECT_F src, dst; coverRects(blurBg, W, src, dst);
        float sx = (dst.right - dst.left) / (src.right - src.left), sy = (dst.bottom - dst.top) / (src.bottom - src.top);
        bb->SetTransform(D2D1::Matrix3x2F::Translation(-src.left, -src.top) * D2D1::Matrix3x2F::Scale(sx, sy) * D2D1::Matrix3x2F::Translation(dst.left, dst.top));
        rt->FillRoundedRectangle(r, bb);
    } else if (b) rt->FillRoundedRectangle(r, b);
    D2D1_GRADIENT_STOP stops[2] = {{0, D2D1::ColorF(1, 1, 1, .18f)}, {1, D2D1::ColorF(1, 1, 1, 0)}};
    if (SUCCEEDED(rt->CreateGradientStopCollection(stops, 2, &st)) &&
        SUCCEEDED(rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({0, r.rect.top}, {0, (r.rect.top + r.rect.bottom) / 2}), st, &gr)))
        rt->FillRoundedRectangle(r, gr);
    if (b && tone) { b->SetColor(D2D1::ColorF(tone > 0 ? 0xffffff : 0, std::abs(tone) / 100.f)); rt->FillRoundedRectangle(r, b); }
    if (b && follow) {
        float side = std::max(0.f, 1 - (r.rect.left + r.rect.right) / 2 / (W * .5f));
        float top = coverBase() - 200 - ((W - marL - marR + spacing) / columns - spacing) * tallRatio[tallAR];
        float below = std::max(0.f, std::min(1.f, ((r.rect.top + r.rect.bottom) / 2 - top) / (1070 - top))) * shade / 100.f;
        b->SetColor(D2D1::ColorF(0, std::max(below, side * side * (3 - 2 * side) * leftShade / 100.f))); rt->FillRoundedRectangle(r, b);
    }
    if (b && line) { b->SetColor(D2D1::ColorF(1, 1, 1, .28f)); rt->DrawRoundedRectangle(r, b, 1); }
    drop(gr); drop(st); drop(bb); drop(b);
}
static D2D1_RECT_F btnRect(int n, float top) {
    if (!n) return D2D1::RectF((float)contentX, top, (float)(contentX + btnW), top + btnH);
    float x = (float)(contentX + btnW + playGap) + (n - 1) * (float)(smSize + smGap), y = top + (btnH - smSize) / 2.f;
    return D2D1::RectF(x, y, x + smSize, y + smSize);
}
static UINT32 boxColour(int i) { const UINT32 c[] = {0x14161c, 0x000000, 0xffffff, accent, 0x6b6f78, 0x3a3d44, 0x2a2c31, 0x1c1d21}; return c[i]; }
static wstring subLine(int i) {
    if (!subMode) return games[i].f[11];
    const wstring& d = games[i].f[14]; wstring year;
    for (size_t p = 0; p + 4 <= d.size() && year.empty(); p++)
        if (iswdigit(d[p]) && iswdigit(d[p + 1]) && iswdigit(d[p + 2]) && iswdigit(d[p + 3])) year = d.substr(p, 4);
    return games[i].f[12] + (games[i].f[12].empty() || year.empty() ? L"" : L"  \u00B7  ") + year;
}
static float textWidth(const wstring& s, float size, bool bold);
static float centred(const wstring& t, const wchar_t* family, float size, UINT32 colour, float x, float cy, float alpha = 1, bool measure = false);
static void ringAround(ID2D1SolidColorBrush* b, D2D1_RECT_F r, float rad, int gap, int th, int gl, int colour, float fade_ = 1, bool ring = true);
static std::vector<wstring> platforms();
static void ringAround(ID2D1SolidColorBrush* b, D2D1_RECT_F r, float rad, int gap, int th, int gl, int colour, float fade_, bool ring);
// The Play button's surface, also used by the Custom menu.
static void playSurface(ID2D1SolidColorBrush* b, D2D1_RECT_F play_, float pr) {
            b->SetColor(D2D1::ColorF(accent)); if (playGlow) ringAround(b, play_, pr, btnGap, 0, std::max(1, bGlow), bSel, 1, false);
            b->SetColor(D2D1::ColorF(accent)); rt->FillRoundedRectangle({play_, pr, pr}, b);
            if (topLine) {
                const D2D1_ROUNDED_RECT line = {{play_.left + 1, play_.top + 1, play_.right - 1, play_.bottom - 1}, pr, pr};
                const float cut = hiSharp ? .499f : .25f;
                D2D1_GRADIENT_STOP st_[4] = {{0, D2D1::ColorF(1, 1, 1, hiAlpha / 100.f)}, {cut, D2D1::ColorF(1, 1, 1, hiSharp ? hiAlpha / 100.f : 0)},
                                             {1 - cut, D2D1::ColorF(0, 0, 0, hiSharp ? loAlpha / 100.f : 0)}, {1, D2D1::ColorF(0, 0, 0, loAlpha / 100.f)}};
                ID2D1GradientStopCollection* c_ = 0; ID2D1LinearGradientBrush* g_ = 0;
                if (SUCCEEDED(rt->CreateGradientStopCollection(st_, 4, &c_)) && SUCCEEDED(rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({0, play_.top}, {0, play_.bottom}), c_, &g_)))
                    rt->DrawRoundedRectangle(line, g_, .45f);
                drop(g_); drop(c_);
            }
            b->SetColor(D2D1::ColorF(accent));
            if (playAero) {
                ID2D1GradientStopCollection* st = 0; ID2D1LinearGradientBrush* gr = 0;
                D2D1_GRADIENT_STOP stops[2] = {{0, D2D1::ColorF(1, 1, 1, .28f)}, {1, D2D1::ColorF(1, 1, 1, 0)}};
                if (SUCCEEDED(rt->CreateGradientStopCollection(stops, 2, &st)) &&
                    SUCCEEDED(rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({0, play_.top}, {0, (play_.top + play_.bottom) / 2}), st, &gr)))
                    rt->FillRoundedRectangle({play_, pr, pr}, gr);
                drop(gr); drop(st);
                b->SetColor(D2D1::ColorF(1, 1, 1, .5f)); rt->DrawRoundedRectangle({play_, pr, pr}, b, 1.5f);
            }
}
// The small buttons beside Play.
static void smallSurface(float W, ID2D1SolidColorBrush* b, D2D1_RECT_F q, float sr) {
                if (btnAero) aeroFill(W, {q, sr, sr}, aeroTone, aeroLeft != 0, false);
                b->SetColor(D2D1::ColorF(boxColour(smColor), smAlpha / 100.f)); rt->FillRoundedRectangle({q, sr, sr}, b);
                if (smLine) { b->SetColor(D2D1::ColorF(0xffffff, .28f)); rt->DrawRoundedRectangle({q, sr, sr}, b, 1); }
}
// Where a small button really is once the search bar has pushed it (n: 1 search, 2 filter).
static D2D1_RECT_F barShift(D2D1_RECT_F q, int n) {
    if (n == 1) q.right += barT * BAR_W; else if (n == 2) { q.left += barT * BAR_W; q.right += barT * BAR_W; }
    return q;
}
static void homeButtons(float W, float top, ID2D1SolidColorBrush* b) {
    fam = 3; const float bh = (float)btnH, by0 = top;
            const float pr = std::min((float)btnRound, bh / 2);
            D2D1_RECT_F play_ = btnRect(0, by0);
    auto square = [&](int n) { return btnRect(n + 1, by0); };
    int lum = ((accent >> 16 & 255) * 3 + (accent >> 8 & 255) * 6 + (accent & 255)) / 10;
            UINT32 ink = lum > 150 ? 0x141414 : 0xffffff;
            playSurface(b, play_, pr);
            {
                float cx = play_.left + btnW / 2.f + playOff, cy = by0 + bh / 2;
                b->SetColor(D2D1::ColorF(ink));
                const float sz = styles[3].size / 100.f, th = 24 * triSize / 100.f * sz;
                const float total = th * .92f + triGap + textWidth(L"Play", 30, true), left = cx - total / 2;
                ID2D1Factory* fac = 0; ID2D1PathGeometry* g = 0; ID2D1GeometrySink* k_ = 0;
                rt->GetFactory(&fac);
                if (SUCCEEDED(fac->CreatePathGeometry(&g)) && SUCCEEDED(g->Open(&k_))) {
                    k_->BeginFigure({left, cy - th / 2}, D2D1_FIGURE_BEGIN_FILLED); k_->AddLine({left + th * .92f, cy}); k_->AddLine({left, cy + th / 2});
                    k_->EndFigure(D2D1_FIGURE_END_CLOSED); k_->Close(); rt->FillGeometry(g, b);
                }
                drop(k_); drop(g); drop(fac);
                text(L"Play", 30, true, ink, {left + th * .92f + triGap, cy - 21 * sz, left + total + 40, cy + 30 * sz});
            }
            for (int n = 0; n < 3; n++) {
                D2D1_RECT_F q = square(n);
                q = barShift(q, n);                          // the search button opens out; the filter button steps aside
                const float sr = std::min((float)btnRound, smSize / 2.f);
                smallSurface(W, b, q, sr);
                float cx = q.left + smSize / 2.f, cy = q.top + smSize / 2.f, u = smSize / 72.f * iconSize / 100.f;
                b->SetColor(D2D1::ColorF(0xffffff));
                if (n == 0) {                       // the Windows settings gear
                    const float gw = centred(L"\xE713", L"Segoe MDL2 Assets", 36 * u, 0, 0, 0, 1, true);
                    centred(L"\xE713", L"Segoe MDL2 Assets", 36 * u, 0xffffff, cx - gw / 2, cy, 1);
                    b->SetColor(D2D1::ColorF(0xffffff));
                } else if (n == 1) { rt->DrawEllipse({{cx - 4 * u, cy - 4 * u}, 11 * u, 11 * u}, b, 4 * u); rt->DrawLine({cx + 4 * u, cy + 4 * u}, {cx + 16 * u, cy + 16 * u}, b, 5 * u); }
                if (n == 1 && barT > 0) {
                    const float from = q.left + smSize, to = q.right - 16;
                    const wstring found_ = noResult ? L"No result" : std::to_wstring(games.size()) + (games.size() == 1 ? L" game" : L" games");
                    wstring shown = query, extra;                  // what is typed, then the filters that are on
                    if (state == SEARCH) shown.insert(std::min(caret, shown.size()), L"|");
                    if (showOnly) extra = showOnly == 1 ? L"Played" : L"Never played";
                    if (platAt) { const auto p = platforms(); if (platAt < (int)p.size()) extra += (extra.empty() ? L"" : L"  \u00B7  ") + p[platAt]; }
                    if (!extra.empty()) shown += (shown.empty() ? L"" : L"  \u00B7  ") + extra;
                    const bool hint_ = query.empty() && extra.empty();
                    if (hint_) shown = L"Search games";
                    const float cw_ = centred(found_, 0, 16, 0, 0, 0, 1, true), room = to - cw_ - 14 - from;
                    const float upto = centred(state == SEARCH && !hint_ ? query.substr(0, std::min(caret, query.size())) + L"|" : shown, 0, 22, 0, 0, 0, 1, true);
                    rt->PushAxisAlignedClip({from, q.top, from + std::max(0.f, room), q.bottom}, D2D1_ANTIALIAS_MODE_ALIASED);
                    centred(shown, 0, 22, hint_ ? 0x9aa0a6 : 0xffffff, from - std::max(0.f, upto - room), cy, barT);    // the caret stays in view
                    rt->PopAxisAlignedClip();
                    if (to - cw_ > from) centred(found_, 0, 16, 0x9aa0a6, to - cw_, cy, barT);
                }
                if (n == 2) for (int d = 0; d < 3; d++) rt->FillRectangle({cx - (17 - d * 5) * u, cy + (d * 10 - 13) * u, cx + (17 - d * 5) * u, cy + (d * 10 - 8) * u}, b);
            }
            
    fam = 0;
}
static void drawShade(float W, float botK, float leftK) {
    const int sb = (int)(shade * botK), sl = (int)(leftShade * leftK);
    const float y = coverBase() - ((W - marL - marR + spacing) / columns - spacing) * tallRatio[tallAR];
    int mk = sb + sl * 101 + (int)y * 10201;
            if (mk != maskKey || !mask) {
                drop(mask); maskKey = mk;
                std::vector<BYTE> m(192 * 108 * 4, 0);
                float top = y - 200;
                for (int v = 0; v < 108; v++) for (int u = 0; u < 192; u++) {
                    float below = std::max(0.f, std::min(1.f, (v * 10.f - top) / (1070 - top))) * sb / 100.f;
                    float side = std::max(0.f, 1 - u / (192 * .5f));
                    m[(v * 192 + u) * 4 + 3] = (BYTE)(255 * std::max(below, side * side * (3 - 2 * side) * sl / 100.f));
                }
                rt->CreateBitmap(D2D1::SizeU(192, 108), m.data(), 192 * 4,
                    D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &mask);
            }
            if (mask) rt->DrawBitmap(mask, D2D1::RectF(0, 0, W, 1080));
}
// Top of the button row, gliding between the home and details positions.
static float glide(float p, int toCurve, int homeCurve) {
    return state == DETAILS ? ease(toCurve, p) : 1 - ease(homeCurve, 1 - p);
}
static float rowTop(float W) {
    float home = coverBase() - 50 - ((W - marL - marR + spacing) / columns - spacing) * tallRatio[tallAR] - btnH;
    return home + (1080 - barH - detH - 34 - btnH - home) * glide(trans, 8, 10);
}
static float genreHeight() { return 29.f * styles[2].size / 100.f; }
static void ringAround(ID2D1SolidColorBrush* b, D2D1_RECT_F r, float rad, int gap, int th, int gl, int colour, float fade_, bool ring) {
    const float gx = glowDir ? std::cos((glowDir - 1) * .7854f) * glowDist : 0, gy = glowDir ? std::sin((glowDir - 1) * .7854f) * glowDist : 0;
    auto at = [&](float out, float dx, float dy) {
        float rr = rad ? rad + out : 0;
        return D2D1::RoundedRect(D2D1::RectF(r.left - out + dx, r.top - out + dy, r.right + out + dx, r.bottom + out + dy), rr, rr);
    };
    const float base = gap + th / 2.f;
    for (int i = 0; i < 8 && gl; i++) {
        b->SetColor(D2D1::ColorF(accent, gl * .032f * (8 - i) / 8 * fade_));
        rt->DrawRoundedRectangle(at(base + i * (1.f + glowDist / 12.f), gx, gy), b, 4);
    }
    const UINT32 sc[] = {0xffffff, accent, 0x000000, 0xe3c04f};
    b->SetColor(D2D1::ColorF(sc[colour], fade_)); if (ring) rt->DrawRoundedRectangle(at(base, 0, 0), b, (float)th);
}
static void spacedText(wstring t, float size, UINT32 colour, float x, float y, float spacing, bool caps, float alpha = 1);
static UINT32 lighten(UINT32 c);
// Play time and scores. Takes 66 units of height.
static void drawStats(float x0, float top, float right, float show) {
    const wstring info = played(sel); const size_t cut = info.find(L"  \u2022  ");
    const wstring heads[] = {L"PLAY TIME", L"LAST PLAYED", L"CRITIC", L"USERS"};
    const wstring vals[] = {info.substr(7, cut - 7), info.substr(cut + 5), get(sel, L"critic", L""), get(sel, L"score", L"")};
    const wchar_t* icons[] = {L"\xE823", L"\xE787", L"\xE734", L"\xE716"};      // clock, calendar, star, people
    float x = x0;
    rt->PushAxisAlignedClip({x0, top, right, top + 70}, D2D1_ANTIALIAS_MODE_ALIASED);
    for (int i = 0; i < 4; i++) {
        if (vals[i].empty()) continue;
        ID2D1SolidColorBrush* disc = 0;
        if (SUCCEEDED(rt->CreateSolidColorBrush(D2D1::ColorF(accent, .2f * show), &disc))) rt->FillEllipse({{x + 20, top + 33}, 20, 20}, disc);
        drop(disc);
        const float iw = centred(icons[i], L"Segoe MDL2 Assets", 20, 0, 0, 0, 1, true);
        centred(icons[i], L"Segoe MDL2 Assets", 20, lighten(accent), x + 20 - iw / 2, top + 33, show);
        fam = 10; const float vw = textWidth(vals[i], 28, true);
        fam = 9; const float hw = textWidth(heads[i], 13, true) + heads[i].size() * 2;
        spacedText(heads[i], 13, 0x9aa0a6, x + 52, top + 6, 2, true, show);
        fam = 10; text(vals[i], 28, true, 0xffffff, {x + 52, top + 26, x + 372, top + 68}, show);
        x += 52 + std::max(vw, hw) + 38;
    }
    rt->PopAxisAlignedClip();
    fam = 0;
}
// HowLongToBeat beside the description: a title line, then the three times side by side.
static float textHeight(const wstring& s, float size, float width);
static void drawHltb(D2D1_RECT_F r, float show) {
    const auto found_ = hltbCache.find(games[sel].id);
    const Hltb* h = found_ == hltbCache.end() ? nullptr : &found_->second;
    const bool has = h && !h->list.empty();
    wstring head = L"HOW LONG TO BEAT";
    if (has) {
        head += L"  \u00B7  " + h->list[h->pick].name;
        if (h->list.size() > 1) head += L"   (" + std::to_wstring(h->pick + 1) + L"/" + std::to_wstring(h->list.size()) + L")";
    }
    rt->PushAxisAlignedClip(r, D2D1_ANTIALIAS_MODE_ALIASED);
    const wstring& genres_ = games[sel].f[11];
    auto genreBlock = [&](float at) {                      // returns the height used
        if (genres_.empty()) return 0.f;
        const float gh = std::max(24.f, std::min(48.f, textHeight(genres_, 18, r.right - r.left)));
        text(L"GENRES", 14, true, lighten(accent), {r.left, at, r.right, at + 22}, show);
        rt->PushAxisAlignedClip({r.left, at + 22, r.right, at + 22 + gh}, D2D1_ANTIALIAS_MODE_ALIASED);
        text(genres_, 18, false, 0xdde1e6, {r.left, at + 22, r.right, at + 222}, show);
        rt->PopAxisAlignedClip();
        return 22 + gh + 14;
    };
    if (!genreBelow) r.top += genreBlock(r.top);
    text(head, 14, true, lighten(accent), {r.left, r.top, r.left + 2000, r.top + 22}, show);
    if (!has) text(!h || h->busy || h->note.empty() ? L"Looking it up\u2026" : h->note, 18, false, 0xbbbbbb, {r.left, r.top + 34, r.right, r.bottom}, show);
    else {
        const HltbEntry& t = h->list[h->pick];
        const wchar_t* names[] = {L"MAIN STORY", L"MAIN + EXTRAS", L"COMPLETIONIST"};
        const int secs[] = {t.main, t.plus, t.full};
        const float col = std::min(190.f, (r.right - r.left) / 3);
        for (int i = 0; i < 3; i++) {
            const float cx = r.left + i * col;
            fam = 9; spacedText(names[i], col < 165 ? 11.f : 13.f, 0x9aa0a6, cx, r.top + 32, col < 165 ? 0.f : 2.f, true, show);
            fam = 10; text(hltbHours(secs[i]), 28, true, 0xffffff, {cx, r.top + 52, cx + col, r.top + 92}, show);
        }
        fam = 0;
        const int goal = hltbValue(t);
        if (goal > 0) {                                       // how far this copy's play time has got
            const double done = (double)stat(sel, L"seconds", 8) / goal;
            const float end = r.left + col * 3 - 16;
            ID2D1SolidColorBrush* p = 0;
            if (SUCCEEDED(rt->CreateSolidColorBrush(D2D1::ColorF(0xffffff, .18f * show), &p))) {
                rt->FillRoundedRectangle({{r.left, r.top + 102, end, r.top + 110}, 4, 4}, p);
                p->SetColor(D2D1::ColorF(accent, show));
                if (done > 0) rt->FillRoundedRectangle({{r.left, r.top + 102, r.left + std::max(8.f, (end - r.left) * (float)std::min(1.0, done)), r.top + 110}, 4, 4}, p);
            }
            drop(p);
            text(std::to_wstring((int)(done * 100 + .5)) + L"% of " + hltbShowNames[hltbShow], 15, false, 0xbbbbbb, {r.left, r.top + 116, r.right, r.top + 140}, show);
        }
    }
    if (genreBelow) genreBlock(r.top + (has && hltbValue(h->list[h->pick]) > 0 ? 154.f : has ? 112.f : 72.f));
    rt->PopAxisAlignedClip();
}
static float textHeight(const wstring& s, float size, float width) {
    const wchar_t* fn; IDWriteFontCollection* fs; famFont(fam, fn, fs); size *= styles[fam].size / 100.f;
    IDWriteTextFormat* f = 0; IDWriteTextLayout* l = 0; DWRITE_TEXT_METRICS m{};
    dw->CreateTextFormat(fn, fs, styles[fam].weight ? (DWRITE_FONT_WEIGHT)styles[fam].weight : DWRITE_FONT_WEIGHT_NORMAL,
        (DWRITE_FONT_STYLE)styles[fam].slant, (DWRITE_FONT_STRETCH)styles[fam].stretch, size, L"en-us", &f);
    if (f && SUCCEEDED(dw->CreateTextLayout(s.c_str(), (UINT32)s.size(), f, width, 10000, &l))) l->GetMetrics(&m);
    drop(l); drop(f); return m.height;
}
// A description longer than its box fades out at the bottom until it is scrolled to the end.
static void drawBlurb(D2D1_RECT_F area, float show) {
    if (area.bottom <= area.top || area.right <= area.left) return;
    const float over = std::max(0.f, textHeight(games[sel].f[7], 19, area.right - area.left) - (area.bottom - area.top));
    descScroll = std::min(descScroll, over);
    ID2D1Layer* layer = 0; ID2D1GradientStopCollection* st = 0; ID2D1LinearGradientBrush* gr = 0;
    if (over - descScroll > 1) {
        const float cut = std::max(0.f, 1 - 56 / (area.bottom - area.top));
        const D2D1_GRADIENT_STOP stops[3] = {{0, D2D1::ColorF(0, 1)}, {cut, D2D1::ColorF(0, 1)}, {1, D2D1::ColorF(0, 0)}};
        if (SUCCEEDED(rt->CreateGradientStopCollection(stops, 3, &st)) &&
            SUCCEEDED(rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({0, area.top}, {0, area.bottom}), st, &gr)) &&
            SUCCEEDED(rt->CreateLayer(&layer)))
            rt->PushLayer(D2D1::LayerParameters(area, 0, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, D2D1::IdentityMatrix(), 1, gr), layer);
    }
    rt->PushAxisAlignedClip(area, D2D1_ANTIALIAS_MODE_ALIASED);
    text(games[sel].f[7], 19, false, 0xdde1e6, {area.left, area.top - descScroll, area.right, area.top - descScroll + 10000}, show);
    rt->PopAxisAlignedClip();
    if (layer) rt->PopLayer();
    drop(layer); drop(gr); drop(st);
}
// The outline on whichever card the D-pad has moved to.
static void focusRing(ID2D1SolidColorBrush* b, D2D1_RECT_F desc, D2D1_RECT_F beat, float rad, float show) {
    if (state == DETAILS && detFocus) ringAround(b, detFocus == 2 ? beat : desc, rad, btnGap, bThick, bGlow, bSel, show);
}
// Floating card(s) that rise from below; the hint bar stays as it is.
static void drawOneCard(float W, float e, ID2D1SolidColorBrush* b) {
    const float rise = (1 - e) * (detH + barH), show = std::max(0.f, std::min(1.f, e * 2 - .6f));
    const float T = 1080.f - barH - detH + rise, B = 1080.f - barH - cardBottom + rise, rad = (float)std::max(8, corner);
    auto card = [&](D2D1_RECT_F r) {
        const D2D1_ROUNDED_RECT q = {r, rad, rad};
        if (cardAero) aeroFill(W, q, cardTone, cardGrad != 0, false);
        b->SetColor(D2D1::ColorF(boxColour(detColour), detAlpha / 100.f)); rt->FillRoundedRectangle(q, b);
        b->SetColor(D2D1::ColorF(1, 1, 1, .22f)); rt->DrawRoundedRectangle(q, b, 1);
    };
    const float L = std::max(0.f, contentX - 28.f + cardSide), x0 = L + 28;
    // With HowLongToBeat the row spans the screen and the setting places the divider.
    const float R = hltbOn ? std::max(L + 900, W - std::max(24.f, L)) : std::min(W - 40, x0 + W * .66f);
    const float split = L + (R - L) * detSplit / 100.f;
    const bool apart = hltbOn && hltbCard == 1;
    const float leftEnd = !hltbOn ? R : apart ? split - 7 : split;
    card({L, T, apart ? leftEnd : R, B});
    if (apart) card({split + 7, T, R, B});
    drawStats(x0, T + 22, leftEnd - 24, show);
    b->SetColor(D2D1::ColorF(1, 1, 1, .16f * show)); rt->FillRectangle({x0, T + 100, leftEnd - 28, T + 101}, b);
    drawBlurb({x0, T + 114, leftEnd - 28, B - 16}, show);
    const D2D1_RECT_F desc = apart || !hltbOn ? D2D1::RectF(L, T, leftEnd, B) : D2D1::RectF(L + 6, T + 106, split - 8, B - 6);
    if (!hltbOn) { focusRing(b, desc, desc, rad, show); return; }
    if (!apart) { b->SetColor(D2D1::ColorF(1, 1, 1, .16f * show)); rt->FillRectangle({split, T + 20, split + 1, B - 20}, b); }
    drawHltb({split + (apart ? 35.f : 28.f), T + 22, R - 28, B - 14}, show);
    focusRing(b, desc, apart ? D2D1::RectF(split + 7, T, R, B) : D2D1::RectF(split + 8, T + 6, R - 6, B - 6), rad, show);
}
static void drawCards(float W, float e, ID2D1SolidColorBrush* b) {
    if (detStyle == 1) { drawOneCard(W, e, b); return; }
    const float low = 1080.f - barH, T = low - detH;
    // Grows upward from the top edge of the hint bar and never paints over it, so nothing flashes.
    const D2D1_RECT_F r = {0, low + (T - low) * e, W, low};
    if (r.bottom - r.top < 1) return;
    if (cardAero) aeroFill(W, {r, 0, 0}, cardTone, cardGrad != 0, false);
    b->SetColor(D2D1::ColorF(boxColour(detColour), detAlpha / 100.f * e)); rt->FillRectangle(r, b);
    b->SetColor(D2D1::ColorF(1, 1, 1, .22f * e)); rt->FillRectangle({0, r.top, W, r.top + 1}, b);
    const float show = std::max(0.f, e * 2 - 1);             // contents appear in the second half
    if (show <= 0) return;
    rt->PushAxisAlignedClip(r, D2D1_ANTIALIAS_MODE_ALIASED);
    const float split = hltbOn ? W * detSplit / 100.f : contentX + W * .58f + 28;
    drawStats((float)contentX, r.top + 22, split - 24, show);
    drawBlurb({(float)contentX, r.top + 104, split - 28, r.bottom - 14}, show);
    if (hltbOn) {
        b->SetColor(D2D1::ColorF(1, 1, 1, .16f * show)); rt->FillRectangle({split, r.top + 20, split + 1, r.bottom - 14}, b);
        drawHltb({split + 28, r.top + 22, std::min(W - contentX, split + 600), r.bottom - 10}, show);
    }
    rt->PopAxisAlignedClip();
    focusRing(b, {contentX - 16.f, r.top + 96, split - 12, r.bottom - 8}, {split + 12, r.top + 10, std::min(W - contentX + 16, split + 616), r.bottom - 8}, (float)std::max(8, corner), show);
}
static UINT32 pickColour(int i) { const UINT32 c[] = {0xffffff, accent, 0xff92bd, 0xe3c04f, 0x4fa3ff}; return c[i]; }
static void fade2(D2D1_RECT_F r, D2D1_POINT_2F a, D2D1_POINT_2F z, UINT32 c0, float a0, UINT32 c1, float a1) {
    ID2D1GradientStopCollection* st = 0; ID2D1LinearGradientBrush* gr = 0;
    D2D1_GRADIENT_STOP stops[2] = {{0, D2D1::ColorF(c0, a0)}, {1, D2D1::ColorF(c1, a1)}};
    if (SUCCEEDED(rt->CreateGradientStopCollection(stops, 2, &st)) && SUCCEEDED(rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(a, z), st, &gr)))
        rt->FillRectangle(r, gr);
    drop(gr); drop(st);
}
// Shared by Settings and the main menu so they look like one family.
static void panelBg(float W, D2D1_RECT_F r) {
    UINT32 top = 0x96508a, bottom = 0x432a50;
    if (setBg == 1) { drawBlur(W, r); top = bottom = 0x101014; }
    if (setBg == 2) top = bottom = 0x17131f;
    if (setBg == 3) top = bottom = 0x000000;
    if (setBg == 4) { top = accent; bottom = 0x14121a; }
    fade2(r, {r.right, r.top}, {r.left, r.bottom}, top, setBg == 1 ? .7f : 1, bottom, setBg == 1 ? .7f : 1);
}
static const wchar_t* describe(const wchar_t* key) {
    static const std::map<wstring, const wchar_t*> d = {
        {L"setbg", L"Background of Settings and the Classic menu."}, {L"menutheme", L"Look of the main menu and the in-game overlay."}, {L"lsadd", L"Choose LosslessScaling.exe to show its card in the Custom menu."}, {L"lsdelay", L"Wait before returning to the game and pressing Scale. Lossless Scaling adds its own delay."}, {L"settext", L"Size of the text on this screen."}, {L"setrow", L"Height of each setting row."},
        {L"setgap", L"Space between setting rows."}, {L"setsel", L"Colour of the highlighted setting."}, {L"menusel", L"Colour of the highlighted main menu item."},
        {L"ctlcolor", L"Fill colour of toggles and sliders."}, {L"font", L"Main font, from the fonts folder."}, {L"hidemouse", L"Hides the pointer while you use a controller."},
        {L"columns", L"How many covers fit across the screen."}, {L"spacing", L"Space between covers."}, {L"corner", L"Rounding of cover corners."},
        {L"tallratio", L"Shape of vertical covers."}, {L"horizontal", L"Widens the selected cover to horizontal art."}, {L"wideratio", L"Shape of the wide cover."},
        {L"leftlock", L"Keeps the selection on the left while the list scrolls."}, {L"hideleft", L"Hides covers left of the wide cover."}, {L"loop", L"The list starts again after the last game."},
        {L"selgap", L"Distance between a cover and its selector."}, {L"btngap", L"Distance between a button and its selector."}, {L"glow", L"Strength of the glow around the selection."},
        {L"bgmode", L"How art of another shape fills the screen."}, {L"bgheight", L"Art height in Custom height mode."}, {L"gradient", L"Darkness rising from the bottom."},
        {L"leftgradient", L"Darkness coming from the left."}, {L"barstyle", L"Look of the button hint bar."}, {L"barheight", L"Height of the button hint bar."},
        {L"hintpad", L"Space between button hints."}, {L"submode", L"What shows under the game logo."}, {L"aerotone", L"Lightens or darkens aero buttons."},
        {L"maxcover", L"Larger downloads are scaled down to this width."}, {L"maxbg", L"Larger backgrounds are scaled down to this width."},
        {L"detgrad", L"Keeps the bottom gradient on the details page."}, {L"detleft", L"Keeps the left gradient on the details page."}, {L"cardaero", L"Frosted look for the details cards."},
        {L"baralpha", L"How solid the hint bar background is. 100 is the normal look."}, {L"detstyle", L"One bar across the bottom, or one floating card."}, {L"gpu", L"Used by the task manager."},
        {L"gpurender", L"Draws with the GPU only while no game is open. Off uses the processor."},   // BETA-GPU
       
        {L"hltbcard", L"In Cards layout: inside the main card, or a second card beside it."}, {L"detsplit", L"Where the divider sits between details and HowLongToBeat."},
        {L"hltb", L"Looks up story times on howlongtobeat.com. Edit a game to correct its title."},
        {L"telem", L"Which text the rows below change."}, {L"tvar", L"Weight or width offered by the font."}, {L"scmode", L"Classic easing, or your own curve."}};
    auto i = d.find(key ? key : L"");
    return i != d.end() ? i->second : L"";
}
static void settingsPage(float W, ID2D1SolidColorBrush* b) {
    auto box = [&](D2D1_RECT_F r, UINT32 rgb, float a) { b->SetColor(D2D1::ColorF(rgb, a)); rt->FillRectangle(r, b); };
    panelBg(W, {0, 0, W, 1080});
    fam = 8; text(L"SETTINGS", 42, true, 0xffffff, {60, 36, 600, 96}); fam = 7;
    drawButton(rt, dw, Btn::LB, 60, 130);
    float tx = 118;
    D2D1_MATRIX_3X2_F old; rt->GetTransform(&old);
    for (int i = 0; i < 5; i++) {
        wstring name = setTabs[i]; CharUpperW(&name[0]);
        float w = textWidth(name, 20, true) + 28;
        const bool cur = i == stab; const UINT32 tc = pickColour(tabColor);
        b->SetColor(D2D1::ColorF(cur ? tc : 0x000000, cur ? 1.f : .22f));
        if (tabStyle == 3) { if (cur) rt->FillRectangle({tx, 148, tx + w, 153}, b); }
        else if (tabStyle == 2) rt->FillRoundedRectangle({{tx, 112, tx + w, 148}, 18, 18}, b);
        else {
            if (!tabStyle) rt->SetTransform(D2D1::Matrix3x2F::Skew(-9, 0, {tx, 130}) * old);
            rt->FillRectangle({tx, 112, tx + w, 148}, b); rt->SetTransform(old);
        }
        text(name, 20, true, cur && tabStyle != 3 ? inkOn(tc) : cur ? tc : 0xf0f0f0, {tx + 13, 116, tx + w + 20, 148});
        tx += w + 8;
    }
    drawButton(rt, dw, Btn::RB, tx + 6, 130); fam = 0;
    const float X0 = 420, X1 = W - 60, step = (float)(setRow + setGap), sz = (float)setText;
    const UINT32 hi = pickColour(setSel);
    const auto side = tabGroups(); const auto list = curRows();
    for (int i = 0; i < (int)side.size(); i++) {
        const float y = 180 + i * step; const bool on = i == aSel;
        if (on) box({60, y, 390, y + setRow}, hi, inRight ? .4f : 1.f);
        box({60, y + setRow + setGap / 2.f, 390, y + setRow + setGap / 2.f + 1}, 0xffffff, .14f);
        text(side[i]->name, sz, false, on && !inRight ? inkOn(hi) : 0xf5f5f5, {80, y + (setRow - sz * 1.35f) / 2, 390, y + setRow});
    }
    const int rows = (int)list.size(), first = std::max(0, std::min(item - 5, rows - 8));
    if (stab == 3) {
        int c = 0;
        for (auto& r : list) if (opts[r.opt].key[0] == L'c') { c = _wtoi(opts[r.opt].key + 1); break; }
        if (inRight && item < rows && opts[list[item].opt].key[0] == L'c') c = _wtoi(opts[list[item].opt].key + 1);
        auto P = [&](float px, float py) { return D2D1::Point2F(550 + px * 640, 940 - py * 300); };
        box({450, 580, 1290, 1010}, 0x000000, .35f); box({550, 640, 1190, 940}, 0xffffff, .05f);
        b->SetColor(D2D1::ColorF(accent));
        D2D1_POINT_2F prev = P(0, 0);
        for (int n = 1; n <= 48; n++) { D2D1_POINT_2F p = P(n / 48.f, ease(c, n / 48.f)); rt->DrawLine(prev, p, b, 5); prev = p; }
        for (int i = 0; i < 2; i++) {
            D2D1_POINT_2F p = P(curves[c][i * 2] / 100.f, curves[c][i * 2 + 1] / 100.f);
            const bool on = editCurve == c && point == i;
            b->SetColor(D2D1::ColorF(on ? 0xffffff : accent)); rt->FillEllipse({p, on ? 16.f : 12.f, on ? 16.f : 12.f}, b);
        }
    }
    float y = 180;
    for (int i = first; i < rows && y + setRow < (stab == 3 ? 580 : 990); i++, y += step) {
        if (!list[i].head.empty()) {
            text(list[i].head, sz * .9f, true, accent, {X0 + 4, y + 6, X1, y + 40});
            box({X0, y + 36, X1, y + 38}, accent, .5f); y += 44;
        }
        const Opt& o = opts[rowOpt(i)];
        const float mid = y + setRow / 2.f, ty = mid - sz * .68f;
        const bool on = i == item && inRight;
        const UINT32 ink = on ? inkOn(hi) : 0xf5f5f5;
        if (on) { if (setSel) box({X0, y, X1, y + setRow}, hi, 1); else fade2({X0, y, X1, y + setRow}, {X0, y}, {X1, y}, 0xffffff, 1, 0xffffff, .55f); }
        if (on && slideSel) { b->SetColor(D2D1::ColorF(0x141414)); rt->DrawRectangle({X0 + 2, y + 2, X1 - 2, y + setRow - 2}, b, 3); }
        box({X0, y + setRow + setGap / 2.f, X1, y + setRow + setGap / 2.f + 1}, 0xffffff, .14f);
        text(o.label, sz, false, ink, {X0 + 18, ty, X0 + 760, y + setRow});
        wstring v;
        const bool k = !o.v && o.key;
        if (k && o.key[0] == L'y') v = typed == L"done" ? L"Done" : L"Press A";
        else if (k && o.key[0] == L'q') { v = L"Custom"; for (int n = 0; n < 5; n++) if (std::equal(presetPts[n], presetPts[n] + 4, curves[_wtoi(o.key + 1)])) v = presetLabel[n]; }
        else if (k && !wcscmp(o.key, L"tvar")) v = faceName(tElem);
        else if (k && !wcscmp(o.key, L"tfont")) v = styles[tElem].font.empty() ? L"Same as main" : styles[tElem].font;
        else if (k && o.key[0] == L'f') v = fontAt < (int)fontList.size() ? fontList[fontAt] : fontName;
        else if (k && o.key[0] == L'c') v = L"Press A to edit";
        else if (k) v = editing && i == item ? wstring(draft.size(), L'*') + L"_" : keySaved(o.key);
        else if (!o.v) v = folderSetting();
        else if (o.names) v = o.names[*o.v];
        const bool choice = (o.v && o.names && o.names != onNames) || (k && wcschr(L"qtf", o.key[0]));
        auto right = [&](const wstring& t, float edge) { text(t, sz, false, ink, {edge - textWidth(t, sz, false) - 1, ty, edge + 8, y + setRow}); };
        const UINT32 cols[] = {0xff92bd, accent, 0xf5f5f5, 0x4fa3ff, 0x5fd38a}, tint = cols[ctlColor];
        const float R = X1 - 20;
        if (o.v && o.names == onNames) {
            const int id = rowOpt(i); const float want = (float)*o.v;
            if (!knob.count(id)) knob[id] = want;
            float& p = knob[id];
            if (std::abs(want - p) > .01f) { p += (want - p) * .35f; uiAnim = true; } else p = want;
            D2D1_ROUNDED_RECT track = {{R - 62, mid - 14, R, mid + 14}, 14, 14};
            b->SetColor(D2D1::ColorF(0xffffff, .35f)); rt->FillRoundedRectangle(track, b);
            b->SetColor(D2D1::ColorF(tint, p)); rt->FillRoundedRectangle(track, b);
            b->SetColor(D2D1::ColorF(0, .65f)); rt->DrawRoundedRectangle(track, b, 2);
            D2D1_ELLIPSE dot = {{R - 48 + 34 * p, mid}, 10, 10};
            b->SetColor(D2D1::ColorF(0xf4f4f4)); rt->FillEllipse(dot, b);
            b->SetColor(D2D1::ColorF(0x000000)); rt->DrawEllipse(dot, b, 2);
            right(onNames[*o.v], R - 82);
        } else if (o.v && !o.names) {
            const float L = R - 270, T = R - 90, x = L + (T - L) * (*o.v - o.lo) / std::max(1, o.hi - o.lo);
            box({L, mid - 6, T, mid + 6}, 0xffffff, .35f); box({L, mid - 6, x, mid + 6}, tint, 1);
            b->SetColor(D2D1::ColorF(0x000000)); rt->DrawRectangle({L, mid - 6, T, mid + 6}, b, 2);
            box({x - 3, mid - 11, x + 3, mid + 11}, tint, 1);
            b->SetColor(D2D1::ColorF(0x000000)); rt->DrawRectangle({x - 3, mid - 11, x + 3, mid + 11}, b, 2);
            right(std::to_wstring(*o.v), R - 10);
        } else if (choice) {
            std::wstring count;
            if (o.v && counter) count = std::to_wstring(*o.v - o.lo + 1) + L" / " + std::to_wstring(o.hi - o.lo + 1) + L"     ";
            const wstring tail = count + (arrows ? L"\u2039     \u203A" : L"");
            right(tail, R); right(v, R - textWidth(tail, sz, false) - (tail.empty() ? 0 : 28));
        } else right(v, R);
    }
    if (counter && inRight) text(std::to_wstring(item + 1) + L"  /  " + std::to_wstring(rows), 20, false, 0xcccccc, {60, 990, 390, 1020});
    if (editCurve >= 0) text(L"D-pad or mouse moves the point.  LB / RB other point.  X preset.  B done.", 22, false, 0xf0f0f0, {60, 1032, W * .52f, 1072});
    else if (inRight) {
        const Opt& o = opts[curOpt()];
        const wchar_t* d = describe(o.key);
        text(*d ? d : o.label, 22, false, 0xf0f0f0, {60, 1032, W * .52f, 1072});
    } else text(L"Pick a group, then press A or right.", 22, false, 0xf0f0f0, {60, 1032, W * .52f, 1072});
    hintsRight(W, {{Btn::Menu, L"Hold to reset tab", holdP}, {Btn::A, L"Select", -1}, {Btn::B, L"Back", -1}});
}
#include "media.h"
static const wchar_t* keys_ = L"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 <";
static std::vector<Game> everything;
static std::vector<wstring> platforms() {
    std::vector<wstring> p = {L"All"};
    for (auto& g : everything.empty() ? games : everything) if (!g.f[10].empty() && std::find(p.begin(), p.end(), g.f[10]) == p.end()) p.push_back(g.f[10]);
    return p;
}
static wstring sortKey(int i) {
    wstring name = games[i].f[0]; CharUpperW(&name[0]);
    wchar_t n[24] = L"";
    if (sortBy == 1 || sortBy == 2) swprintf(n, 24, L"%020llu", ~stat(i, sortBy == 1 ? L"last" : L"seconds", sortBy == 1 ? 9 : 8));
    return (sortBy == 3 ? games[i].f[14] : wstring(n)) + name;
}
// Reorders the list after games are added; everything that holds an index follows along.
static void sortLibrary() {
    const int n = (int)games.size(); if (n < 2) return;
    std::vector<std::pair<wstring, int>> order;
    for (int i = 0; i < n; i++) order.push_back({sortKey(i), i});
    std::stable_sort(order.begin(), order.end(), [](const std::pair<wstring, int>& a, const std::pair<wstring, int>& z) { return a.first < z.first; });
    std::vector<Game> sorted; std::vector<int> to(n);
    for (int i = 0; i < n; i++) { sorted.push_back(games[order[i].second]); to[order[i].second] = i; }
    games.swap(sorted);
    for (int& q : queue) if (q >= 0 && q < n) q = to[q];
    if (playing >= 0 && playing < n) playing = to[playing];
    freeArt(); found.clear(); sel = sel >= 0 && sel < n ? to[sel] : 0; pos = sel; selX = cam = (float)sel; wOld = -1; accentTo = accentFor(sel);
}
static void rebuild() {
    if (autoBusy) { MessageBeep(MB_ICONWARNING); return; }
    for (auto& g : games) {                          // keep edits and newly added games
        auto i = std::find_if(everything.begin(), everything.end(), [&](const Game& a) { return a.id == g.id; });
        if (i == everything.end()) everything.push_back(g); else *i = g;
    }
    const auto plats = platforms(); if (platAt >= (int)plats.size()) platAt = 0;
    const std::vector<Game> before = games;
    const wstring shownId = sel < (int)before.size() ? before[sel].id : L"";
    games = everything;
    std::vector<std::pair<wstring, Game>> out;
    wstring want = query; CharUpperW(&want[0]);
    for (int i = 0; i < (int)games.size(); i++) {
        const Game& g = games[i]; wstring name = g.f[0]; CharUpperW(&name[0]);
        const ULONGLONG last = stat(i, L"last", 9);
        if (isRemoved(g.id) || name.find(want) == wstring::npos || (showOnly == 1 && !last) || (showOnly == 2 && last) || (platAt && g.f[10] != plats[platAt])) continue;
        out.push_back({sortKey(i), g});
    }
    noResult = out.empty() && (!query.empty() || showOnly || platAt);
    if (noResult) { games = before; return; }                 // nothing matches: leave the screen as it was
    std::stable_sort(out.begin(), out.end(), [](const std::pair<wstring, Game>& a, const std::pair<wstring, Game>& b_) { return a.first < b_.first; });
    games.clear(); for (auto& p : out) games.push_back(p.second);
    // Artwork follows its game to the new position, so typing never blanks the screen.
    std::map<wstring, int> at;
    for (int i = 0; i < (int)games.size(); i++) at[games[i].id] = i;
    std::map<int, ID2D1Bitmap*> kept;
    for (auto& c : covers) {
        if (c.first >= 800000) { kept[c.first] = c.second; continue; }
        const int old = c.first % 100000;
        const auto to = old < (int)before.size() ? at.find(before[old].id) : at.end();
        if (c.second && to != at.end()) kept[c.first - old + to->second] = c.second; else drop(c.second);
    }
    covers.swap(kept); gen++;                                  // loads still running belong to the old order
    std::map<int, UINT32> colours;                              // picked from the art, which is not reloaded
    for (auto& c : found) {
        const bool back_ = c.first < 0;                          // background colours are stored as -1 - index
        const int key = back_ ? -1 - c.first : c.first, old = key % 100000;
        const auto to = old < (int)before.size() ? at.find(before[old].id) : at.end();
        if (to != at.end()) { const int moved_ = key - old + to->second; colours[back_ ? -1 - moved_ : moved_] = c.second; }
    }
    found.swap(colours);
    queue.clear(); playing = -1; sel = pos = wCur = 0; selX = cam = 0; wOld = -1;
    if (games.empty() || games[0].id != shownId) { bgFor = -1; moved = GetTickCount64(); }
    if (!games.empty()) accentTo = accentFor(0);
}
static bool filtering() { return !query.empty() || showOnly || platAt; }
static void typeKey(wchar_t c) {
    caret = std::min(caret, query.size());
    if (c == 8) { if (!caret) return; query.erase(--caret, 1); } else if (c >= 32 && query.size() < 80) query.insert(caret++, 1, c); else return;
    rebuild(); InvalidateRect(win, 0, FALSE);
}
// The Steam keyboard's layout in this launcher's colours. Widths are in key units; every row adds up to 14.2.
enum { KEY, K_BACK, K_CLEAR, K_CAPS, K_ENTER, K_SHIFT, K_FILTER, K_SPACE, K_LEFT, K_RIGHT, K_PASTE, K_HIDE };
struct Key { int code; wchar_t lo, hi; int row; float x, w; };
static const float KB_H = 346;
static float keyWant = 2.2f;                // remembers the column while moving up and down
static bool kbCaps, kbShift;
static const std::vector<Key>& keys() {
    static std::vector<Key> k;
    if (!k.empty()) return k;
    float x = 0; int row = 0;
    auto add = [&](int code, float w, wchar_t lo = 0, wchar_t hi = 0) { k.push_back({code, lo, hi, row, x, w}); x += w; };
    auto run = [&](const wchar_t* lo, const wchar_t* hi) { for (int i = 0; lo[i]; i++) add(KEY, 1, lo[i], hi ? hi[i] : 0); };
    auto next = [&] { row++; x = 0; };
    add(KEY, .5f, L'`', L'~'); run(L"1234567890-=", L"!@#$%^&*()_+"); add(K_BACK, 1.7f); next();
    add(K_CLEAR, 1.2f); run(L"qwertyuiop", nullptr); run(L"[]\\", L"{}|"); next();
    add(K_CAPS, 1.35f); run(L"asdfghjkl", nullptr); run(L";'", L":\""); add(K_ENTER, 1.85f); next();
    add(K_SHIFT, 2); run(L"zxcvbnm", nullptr); run(L",./", L"<>?"); add(K_SHIFT, 2.2f); next();
    add(K_FILTER, 1.2f); add(K_SPACE, 8.2f); add(K_LEFT, 1.2f); add(K_RIGHT, 1.2f); add(K_PASTE, 1.2f); add(K_HIDE, 1.2f);
    return k;
}
static D2D1_RECT_F keyRect(float W, const Key& k, float top) {
    const float unit = (W - 36) / 14.2f, x = 20 + k.x * unit, y = top + 10 + k.row * 66;
    return D2D1::RectF(x, y, x + k.w * unit - 4, y + 62);
}
static void moveCaret(int d) {
    caret = std::min(caret, query.size());
    if (d < 0 ? caret > 0 : caret < query.size()) caret += d;
    redraw();
}
static void back();
static void go(State s);
static void pressKey(int i) {
    const Key& k = keys()[i];
    switch (k.code) {
    case KEY: {
        const bool letter = iswalpha(k.lo) != 0;
        typeKey(letter ? (kbCaps != kbShift ? (wchar_t)towupper(k.lo) : k.lo) : kbShift && k.hi ? k.hi : k.lo);
        kbShift = false; break;
    }
    case K_BACK: typeKey(8); break;
    case K_CLEAR: query.clear(); caret = 0; rebuild(); break;
    case K_CAPS: kbCaps = !kbCaps; break;
    case K_SHIFT: kbShift = !kbShift; break;
    case K_SPACE: typeKey(L' '); break;
    case K_LEFT: moveCaret(-1); break;
    case K_RIGHT: moveCaret(1); break;
    case K_PASTE:
        if (OpenClipboard(win)) {
            wstring clip;
            if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) if (const wchar_t* p = (const wchar_t*)GlobalLock(h)) {
                for (; *p && *p != L'\r' && *p != L'\n' && clip.size() < 80; p++) clip += *p;
                GlobalUnlock(h);
            }
            CloseClipboard();
            for (wchar_t c : clip) typeKey(c);
        }
        break;
    case K_FILTER: go(FILTER); return;
    default: back(); return;                          // Enter and Hide keep the search and close the keyboard
    }
    InvalidateRect(win, 0, FALSE);
}
// Slides up from behind the hint bar.
static void drawKeyboard(float W, ID2D1SolidColorBrush* b) {
    const float floor_ = 1080.f - barH, top = floor_ - KB_H * searchT, rad = (float)std::max(8, corner);
    rt->PushAxisAlignedClip({0, 0, W, floor_}, D2D1_ANTIALIAS_MODE_ALIASED);
    const D2D1_ROUNDED_RECT panel = {{12, top, W - 12, floor_ + KB_H}, rad, rad};
    if (cardAero) aeroFill(W, panel, cardTone, cardGrad != 0, false);
    b->SetColor(D2D1::ColorF(boxColour(detColour), detAlpha / 100.f)); rt->FillRoundedRectangle(panel, b);
    b->SetColor(D2D1::ColorF(1, 1, 1, .22f)); rt->DrawRoundedRectangle(panel, b, 1);
    const float kr = std::min((float)btnRound, 6.f);
    for (int i = 0; i < (int)keys().size(); i++) {
        const Key& k = keys()[i];
        const D2D1_RECT_F r = keyRect(W, k, top);
        const bool on = state == SEARCH && i == item, held = (k.code == K_SHIFT && kbShift) || (k.code == K_CAPS && kbCaps);
        const bool mod = k.code != KEY && k.code != K_SPACE;
        if (on) { ringAround(b, r, kr, btnGap, bThick, bGlow, bSel, 1); b->SetColor(D2D1::ColorF(accent)); }
        else if (held) b->SetColor(D2D1::ColorF(accent, .55f));
        else if (k.code == K_SPACE) b->SetColor(D2D1::ColorF(0xffffff, .88f));
        else if (mod) b->SetColor(D2D1::ColorF(0, .7f));                  // function keys are the dark ones
        else b->SetColor(D2D1::ColorF(boxColour(smColor), smAlpha / 100.f));
        rt->FillRoundedRectangle({r, kr, kr}, b);
        const UINT32 ink = on ? inkOn(accent) : k.code == K_SPACE ? 0x14161c : 0xffffff;
        const float mx = (r.left + r.right) / 2, my = (r.top + r.bottom) / 2;
        auto mid = [&](const wstring& t, float size, UINT32 c, float cy, const wchar_t* family = nullptr) {
            const float w = centred(t, family, size, 0, 0, 0, 1, true);
            centred(t, family, size, c, mx - w / 2, cy, 1);
        };
        if (k.code == KEY) {
            if (k.hi) {                                              // both symbols, the active one bright
                mid(wstring(1, k.hi), kbShift ? 26.f : 19.f, kbShift ? ink : on ? ink : 0x8b9098, r.top + 18);
                mid(wstring(1, k.lo), kbShift ? 19.f : 26.f, !kbShift ? ink : on ? ink : 0x8b9098, r.top + 43);
            } else mid(wstring(1, kbCaps != kbShift ? (wchar_t)towupper(k.lo) : k.lo), 28, ink, my);
            continue;
        }
        if (k.code == K_LEFT || k.code == K_RIGHT) {
            drawButton(rt, dw, k.code == K_LEFT ? Btn::LB : Btn::RB, r.left + 8, my);
            mid(k.code == K_LEFT ? L"\u25C0" : L"\u25B6", 20, ink, my, L"Segoe UI Symbol");
            continue;
        }
        const wchar_t* label = k.code == K_BACK ? L"Backspace" : k.code == K_CLEAR ? L"Clear" : k.code == K_CAPS ? L"Caps" : k.code == K_ENTER ? L"Enter"
                             : k.code == K_SHIFT ? L"Shift" : k.code == K_FILTER ? L"Filter" : k.code == K_PASTE ? L"Paste" : k.code == K_HIDE ? L"Hide" : L"";
        const float w = *label ? centred(label, 0, 20, 0, 0, 0, 1, true) : 0;
        const bool rightShift = k.code == K_SHIFT && k.x > 5;
        const Btn pad_ = k.code == K_BACK ? Btn::X : k.code == K_CAPS ? Btn::L3 : k.code == K_ENTER ? Btn::RT : k.code == K_SHIFT ? Btn::LT : Btn::Y;
        const bool glyph = k.code == K_BACK || k.code == K_CAPS || k.code == K_ENTER || k.code == K_SHIFT || k.code == K_SPACE;
        if (!glyph) { mid(label, 20, ink, my); continue; }
        // Steam's placement: the button icon on one side of the key, the name on the other.
        const bool iconRight = k.code == K_CAPS || (k.code == K_SHIFT && !rightShift);
        drawButton(rt, dw, pad_, iconRight ? r.right - 50 : r.left + 10, my);
        if (*label) centred(label, 0, 20, ink, iconRight ? r.left + 12 : r.right - w - 14, my + 10, 1);
    }
    rt->PopAxisAlignedClip();
}
static void drawFinder(float W, ID2D1SolidColorBrush* b) {
    if (state == SEARCH) {
        hintsRight(W, {{Btn::A, L"Type", -1}, {Btn::B, L"Done", -1}});
        return;
    }
    auto box = [&](D2D1_RECT_F r, UINT32 c, float a) { b->SetColor(D2D1::ColorF(c, a)); rt->FillRectangle(r, b); };
    const UINT32 sc = pickColour(menuSel);
    panelBg(W, {W / 2 - 420, 180, W / 2 + 420, 760});
    text(L"Filter and sort", 36, true, 0xffffff, {W / 2 - 380, 210, W / 2 + 400, 270});
    text(noResult ? wstring(L"No result") : std::to_wstring(games.size()) + L" games", 22, false, 0xdddddd, {W / 2 - 380, 710, W / 2 + 400, 745});
    const wchar_t* sorts[] = {L"Name", L"Last played", L"Play time", L"Release date"};
    const wchar_t* shows[] = {L"All games", L"Played", L"Never played"};
    const auto plats = platforms();
    const wstring rows[] = {L"Sort by:  " + wstring(sorts[sortBy]), L"Show:  " + wstring(shows[showOnly]), L"Platform:  " + plats[std::min(platAt, (int)plats.size() - 1)], L"Clear filters and search"};
    for (int i = 0; i < 4; i++) {
        const float y = 320 + i * 82.f;
        box({W / 2 - 380, y, W / 2 + 380, y + 68}, i == item ? sc : 0x000000, i == item ? 1.f : .35f);
        text(rows[i], 28, false, i == item ? inkOn(sc) : 0xffffff, {W / 2 - 350, y + 16, W / 2 + 380, y + 64});
    }
    hintsRight(W, {{Btn::X, L"Clear", -1}, {Btn::A, L"Select", -1}, {Btn::B, L"Done", -1}});
}
static void finderNav(int dx, int dy) {
    if (state == SEARCH) {
        const auto& k = keys(); const Key now = k[item];
        if (dx) {                                                   // wraps within its own row
            int first = item, last = item;
            while (first > 0 && k[first - 1].row == now.row) first--;
            while (last + 1 < (int)k.size() && k[last + 1].row == now.row) last++;
            // Backspace is stored after the letters it follows, so index order is left to right.
            item = item + dx > last ? first : item + dx < first ? last : item + dx;
            keyWant = k[item].x + k[item].w / 2;
        } else {                                                    // nearest key in the next row
            const int row = (now.row + dy + 5) % 5; float best = 99;
            for (int i = 0; i < (int)k.size(); i++) if (k[i].row == row) {
                const float d = keyWant < k[i].x ? k[i].x - keyWant : keyWant > k[i].x + k[i].w ? keyWant - k[i].x - k[i].w : 0;
                if (d < best) { best = d; item = i; }
            }
        }
    }
    else if (dy) item = (item + dy + 4) % 4;
    else if (item < 3) {
        const int n = item == 0 ? 4 : item == 1 ? 3 : (int)platforms().size();
        int& v = item == 0 ? sortBy : item == 1 ? showOnly : platAt;
        v = (v + dx + n) % n; rebuild();
    }
    InvalidateRect(win, 0, FALSE);
}
static void finderClear() { query.clear(); caret = 0; sortBy = showOnly = platAt = 0; rebuild(); InvalidateRect(win, 0, FALSE); }
static void go(State s);
static void onTop(bool top);
static HWND gameWnd;
static HANDLE frozen;
static void thaw() {
    typedef LONG(NTAPI* Fn)(HANDLE);
    if (!frozen) return;
    ((Fn)(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtResumeProcess"))(frozen);
    CloseHandle(frozen); frozen = 0;
}
static void freeze(HWND w) {                  // a paused game cannot read the controller
    typedef LONG(NTAPI* Fn)(HANDLE);
    DWORD pid = 0; GetWindowThreadProcessId(w, &pid);
    if (frozen || pauseGame != 1 || !w || !pid || pid == GetCurrentProcessId()) return;
    frozen = OpenProcess(0x0800, FALSE, pid);
    if (frozen) ((Fn)(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtSuspendProcess"))(frozen);
}
static std::vector<BYTE> shot;
static ID2D1Bitmap* shotBmp;
struct MenuItem { const wchar_t *label, *mark; int act; };
static HWND awayWnd, cameFrom, frontWnd;  // picked in the switcher / to go back to / in front when the overlay opened
static void openSwitcher(), openTasks(), leaveTo(HWND), snapGame(), snapOthers();
// One menu. Opened inside the launcher it manages the library; over a game it manages the game.
static std::vector<MenuItem> menuItems() {
    if (state != INGAME && libMenu) return {{L"Add game", L"\u002B", 3}, {L"Update metadata", L"\u21BB", 2}, {L"Scan games folder", L"\u2315", 4}, {L"Emulators", L"\u25A3", 10}, {L"Back", L"\u25C0", 14}};
    std::vector<MenuItem> v = {{L"Switch window", L"\u25A4", 11}, {L"Task manager", L"\u2263", 12}};
    if (state == INGAME) {
        v.insert(v.begin(), {L"Resume", L"\u25B6", 0});
        for (const MenuItem& m : {MenuItem{L"Minimize", L"\u2014", 5}, MenuItem{L"Return to launcher", L"\u2302", 7},
                                  MenuItem{L"Performance overlay", L"\u2261", 8}, MenuItem{L"Exit game", L"\u2715", 9}}) v.push_back(m);
    } else {
        if (IsWindow(gameWnd)) v.insert(v.begin(), {L"Resume game", L"\u25B6", 0});
        for (const MenuItem& m : {MenuItem{L"Library", L"\u25A6", 13}, MenuItem{L"Settings", L"\u2699", 1},
                                  MenuItem{L"Minimize", L"\u2014", 5}, MenuItem{L"Exit launcher", L"\u21E5", 6}}) v.push_back(m);
    }
    return v;
}
static void selectAct(int act) {
    const auto items = menuItems();
    for (int i = 0; i < (int)items.size(); i++) if (items[i].act == act) item = i;
}
static void takeFocus(HWND w) {
    if (!SetForegroundWindow(w)) {
        INPUT t[2] = {}; t[0].type = t[1].type = INPUT_KEYBOARD; t[0].ki.wVk = t[1].ki.wVk = 0xE8; t[1].ki.dwFlags = KEYEVENTF_KEYUP;
        SendInput(2, t, sizeof(INPUT)); SetForegroundWindow(w);
    }
}
static void backToGame() {
    mediaTitle.clear(); state = PLAYING; onTop(false); drop(shotBmp); shot = {};
    ShowWindow(win, SW_MINIMIZE); freeArt(); takeFocus(gameWnd);
}
static void openOverlay() {                  // one small screenshot is all it keeps
    HWND front = GetForegroundWindow(); wchar_t cls[32] = L"";
    if (front) GetClassNameW(front, cls, 32);
    const bool shell = !wcscmp(cls, L"Progman") || !wcscmp(cls, L"WorkerW") || !wcscmp(cls, L"Shell_TrayWnd");
    cameFrom = 0; fromMenu = libMenu = false;
    frontWnd = front && front != win && !shell ? front : 0;
    if (front && front == awayWnd && front != gameWnd && IsWindow(gameWnd)) cameFrom = front;   // keep the game
    else if (front && front != win && !shell) gameWnd = front;        // games may recreate their window
    else if (!IsWindow(gameWnd)) gameWnd = 0;
    fromDesktop = !gameWnd || IsIconic(gameWnd) || shell;
    snapGame(); snapOthers();                    // before anything gets paused or minimized
    const bool sharp = menuTheme == 7 && custBg == 1;      // full size only for the gradient look
    const int sw = sharp ? GetSystemMetrics(SM_CXSCREEN) : ultraLight ? 96 : 192, sh = sharp ? GetSystemMetrics(SM_CYSCREEN) : sw * 9 / 16;
    shotW = sw; shotH = sh;
    shot.assign(sw * sh * 4, 0);
    BITMAPINFO bi{}; bi.bmiHeader = {sizeof(BITMAPINFOHEADER), sw, -sh, 1, 32, BI_RGB};
    void* bits = 0; HDC sc = GetDC(0), mem = CreateCompatibleDC(sc);
    HBITMAP bm = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &bits, 0, 0);
    HGDIOBJ old = SelectObject(mem, bm); SetStretchBltMode(mem, HALFTONE);
    StretchBlt(mem, 0, 0, sw, sh, sc, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), SRCCOPY);
    GdiFlush(); if (bits) memcpy(shot.data(), bits, shot.size());
    for (int pass = 0; pass < (sharp ? 0 : 6); pass++) {
        const std::vector<BYTE> src = shot; const bool across = pass % 2 == 0;
        for (int y = 0; y < sh; y++) for (int x = 0; x < sw; x++) for (int c = 0; c < 3; c++) {
            int sum = 0;
            for (int q = -3; q <= 3; q++)
                sum += src[((across ? y : std::max(0, std::min(sh - 1, y + q))) * sw + (across ? std::max(0, std::min(sw - 1, x + q)) : x)) * 4 + c];
            shot[(y * sw + x) * 4 + c] = (BYTE)(sum / 7);
        }
    }
    SelectObject(mem, old); DeleteObject(bm); DeleteDC(mem); ReleaseDC(0, sc);
    go(INGAME); drop(shotBmp);
    hidden = hideMouse != 0; GetCursorPos(&curAt); SetCursor(0);
    BOOL cloak = TRUE; DwmSetWindowAttribute(win, 13, &cloak, sizeof cloak);
    ShowWindow(win, SW_RESTORE); onTop(true); InvalidateRect(win, 0, FALSE); UpdateWindow(win); DwmFlush();
    cloak = FALSE; DwmSetWindowAttribute(win, 13, &cloak, sizeof cloak);
    fullAt = GetTickCount64();                  // the slide starts counting from here
    takeFocus(win); freeze(gameWnd);
    
}
static void menuAct(int act) {
    if (act == 11) { fromMenu = state == MENU; openSwitcher(); return; }      // the game stays paused behind these two
    if (act == 12) { fromMenu = state == MENU; openTasks(); return; }
    if (act == 13) { libMenu = true; item = 0; redraw(); return; }
    if (act == 14) { libMenu = false; selectAct(13); redraw(); return; }
    thaw();
    if (act == 0) { if (state == INGAME || IsWindow(gameWnd)) { ShowWindow(gameWnd, IsIconic(gameWnd) ? SW_RESTORE : SW_SHOW); backToGame(); } }
    else if (act == 1) go(SETTINGS);
    else if (act == 2) { pickGames = 0; go(UPDATE); }
    else if (act == 3) { go(BROWSE); if (filtering()) finderClear(); addDialog(); }
    else if (act == 4) { go(BROWSE); if (filtering()) finderClear(); scanFolder(); loadEmus(); sortLibrary(); }
    else if (act == 5) { if (state == INGAME) { ShowWindow(gameWnd, SW_MINIMIZE); state = PLAYING; onTop(false); } else go(BROWSE); ShowWindow(win, SW_MINIMIZE); }
    else if (act == 6) DestroyWindow(win);
    else if (act == 10) go(EMU);
    else if (act == 7) {
        if (frontWnd && frontWnd != win && IsWindow(frontWnd)) ShowWindowAsync(frontWnd, SW_SHOWMINNOACTIVE);
        drop(shotBmp); shot = {}; go(BROWSE);
    }
    else if (act == 8) {
        const std::vector<WORD> k[] = {{VK_CONTROL, VK_SHIFT, 'O'}, {VK_CONTROL, VK_SHIFT, VK_F12}, {VK_F12}, {VK_SCROLL}};
        std::vector<INPUT> in(k[osdKey].size() * 2);
        for (size_t i = 0; i < in.size(); i++) { const bool up = i >= k[osdKey].size(); in[i].type = INPUT_KEYBOARD; in[i].ki.wVk = k[osdKey][up ? in.size() - 1 - i : i]; in[i].ki.wScan = (WORD)MapVirtualKeyW(in[i].ki.wVk, MAPVK_VK_TO_VSC); if (up) in[i].ki.dwFlags = KEYEVENTF_KEYUP; }
        const UINT half = (UINT)in.size() / 2;
        SendInput(half, in.data(), sizeof(INPUT)); Sleep(90); SendInput(half, in.data() + half, sizeof(INPUT));
    } else if (act == 9) { PostMessageW(gameWnd, WM_CLOSE, 0, 0); backToGame(); }
}
static void spacedText(wstring t, float size, UINT32 colour, float x, float y, float spacing, bool caps, float alpha) {
    if (t.empty()) return;
    if (caps) CharUpperW(&t[0]);
    const wchar_t* fn; IDWriteFontCollection* fs; famFont(fam, fn, fs); size *= styles[fam].size / 100.f;
    IDWriteTextFormat* f = 0; IDWriteTextLayout* l = 0; IDWriteTextLayout1* l1 = 0; ID2D1SolidColorBrush* b = 0;
    dw->CreateTextFormat(fn, fs, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", &f);
    if (f && SUCCEEDED(dw->CreateTextLayout(t.c_str(), (UINT32)t.size(), f, 1600, size * 2, &l))) {
        if (SUCCEEDED(l->QueryInterface(__uuidof(IDWriteTextLayout1), (void**)&l1))) l1->SetCharacterSpacing(0, spacing, 0, {0, (UINT32)t.size()});
        if (SUCCEEDED(rt->CreateSolidColorBrush(D2D1::ColorF(colour, alpha), &b))) rt->DrawTextLayout({x, y}, l, b);
    }
    drop(b); drop(l1); drop(l); drop(f);
}
static UINT32 lighten(UINT32 c) {             // keeps dark accents readable
    auto up = [](UINT32 v) { return v + (255 - v) * 35 / 100; };
    return up(c >> 16 & 255) << 16 | up(c >> 8 & 255) << 8 | up(c & 255);
}
// Any rating, shown in the chosen system.
static wstring ageLabel(wstring r) {
    if (r.empty()) return L"";
    CharUpperW(&r[0]);
    int n = 0; size_t d = r.find_first_of(L"0123456789");
    if (r.find(L"E10") != wstring::npos || r.find(L"EVERYONE 10") != wstring::npos) n = 10;
    else if (r.find(L"TEEN") != wstring::npos || r == L"ESRB T") n = 12;
    else if (r.find(L"MATURE") != wstring::npos || r.find(L"ADULT") != wstring::npos || r == L"ESRB M") n = 18;
    else if (r.find(L"EVERYONE") != wstring::npos || r == L"ESRB E") n = 3;
    else if (d != wstring::npos) n = _wtoi(r.c_str() + d);
    if (!n) return L"";
    if (ageMode) return std::to_wstring(n == 10 ? 7 : n) + L"+";
    return n < 10 ? L"EVERYONE" : n == 10 ? L"EVERYONE 10+" : n < 18 ? L"TEEN" : L"MATURE";
}
static float centred(const wstring& t, const wchar_t* family, float size, UINT32 colour, float x, float cy, float alpha, bool measure) {
    const wchar_t* fn = family; IDWriteFontCollection* fs = 0;
    if (!family) { famFont(fam, fn, fs); size *= styles[fam].size / 100.f; }
    IDWriteTextFormat* f = 0; IDWriteTextLayout* l = 0; ID2D1SolidColorBrush* br = 0; DWRITE_TEXT_METRICS tm{};
    const Style st_ = family ? Style() : styles[fam];
    dw->CreateTextFormat(fn, fs, st_.weight ? (DWRITE_FONT_WEIGHT)st_.weight : DWRITE_FONT_WEIGHT_NORMAL, (DWRITE_FONT_STYLE)st_.slant, (DWRITE_FONT_STRETCH)st_.stretch, size, L"en-us", &f);
    if (f) f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);     // a long title must never jump to a second line
    if (f && SUCCEEDED(dw->CreateTextLayout(t.c_str(), (UINT32)t.size(), f, 1200, 200, &l))) {
        l->GetMetrics(&tm);
        if (!measure && st_.shadow && SUCCEEDED(rt->CreateSolidColorBrush(D2D1::ColorF(0, alpha * st_.alpha / 100.f), &br))) {
            rt->DrawTextLayout({x + st_.shadow, cy - tm.height / 2 + st_.shadow}, l, br); drop(br);
        }
        if (!measure && SUCCEEDED(rt->CreateSolidColorBrush(D2D1::ColorF(colour, alpha), &br))) rt->DrawTextLayout({x, cy - tm.height / 2}, l, br);
    }
    drop(br); drop(l); drop(f); return tm.width;
}
static void leaveTo(HWND to) {
    thaw(); state = PLAYING; onTop(false); drop(shotBmp); shot = {}; mediaTitle.clear();
    ShowWindow(to, IsIconic(to) ? SW_RESTORE : SW_SHOW);
    ShowWindow(win, SW_MINIMIZE); freeArt(); takeFocus(to);
}
static void dismissOverlay() {
    if (cameFrom && IsWindow(cameFrom)) { leaveTo(cameFrom); return; }
    if (!fromDesktop) { menuAct(0); return; }
    thaw(); state = PLAYING; onTop(false); drop(shotBmp); shot = {}; ShowWindow(win, SW_MINIMIZE); freeArt();
}
// Emulators: data\emulators.ini, one section per entry. Every ROM becomes a game.
struct Emu { wstring type, exe, roms, core; };
static std::vector<Emu> emus;
static void saveEmus() {
    const wstring file = data() + L"emulators.ini"; DeleteFileW(file.c_str());
    for (int i = 0; i < (int)emus.size(); i++) {
        const wstring n = std::to_wstring(i);
        const std::pair<const wchar_t*, wstring> kv[] = {{L"type", emus[i].type}, {L"exe", emus[i].exe}, {L"roms", emus[i].roms}, {L"core", emus[i].core}};
        for (auto& p : kv) WritePrivateProfileStringW(n.c_str(), p.first, p.second.c_str(), file.c_str());
    }
}
static wstring platformOf(const Emu& e) {
    if (e.type == L"eden") return L"Nintendo Switch";
    if (e.type == L"pcsx2") return L"PlayStation 2";
    if (e.type == L"cemu") return L"Wii U";
    wstring c = e.core.substr(e.core.find_last_of(L'\\') + 1); CharLowerW(&c[0]);
    const wchar_t* map[][2] = {{L"snes", L"SNES"}, {L"mesen", L"NES"}, {L"nestopia", L"NES"}, {L"fceumm", L"NES"}, {L"mgba", L"Game Boy Advance"}, {L"gambatte", L"Game Boy"},
        {L"mupen", L"Nintendo 64"}, {L"genesis", L"Sega Genesis"}, {L"swanstation", L"PlayStation"}, {L"beetle_psx", L"PlayStation"}, {L"pcsx", L"PlayStation"}, {L"ppsspp", L"PSP"}, {L"melon", L"Nintendo DS"}, {L"flycast", L"Dreamcast"}};
    for (auto& m_ : map) if (c.find(m_[0]) != wstring::npos) return m_[1];
    return L"RetroArch";
}
static void scanRoms(const Emu& e, const wstring& dir, int depth) {
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return;
    const wstring types = e.type == L"eden" ? L" .nsp .xci .nca .nro " : e.type == L"pcsx2" ? L" .iso .chd .cso .zso .bin .mdf .nrg .img "
        : e.type == L"cemu" ? L" .wua .wud .wux .rpx " : L" .sfc .smc .nes .gba .gb .gbc .n64 .z64 .v64 .md .gen .cue .chd .iso .pbp .nds .gdi .cdi .zip .7z ";
    do {
        const wstring n = f.cFileName, full = dir + L"\\" + n;
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (depth && n[0] != L'.') scanRoms(e, full, depth - 1); continue; }
        const size_t dot = n.find_last_of(L'.'); if (dot == wstring::npos) continue;
        wstring ext = n.substr(dot); CharLowerW(&ext[0]);
        if (types.find(L" " + ext + L" ") == wstring::npos || n.find(L"[UPD]") != wstring::npos || n.find(L"[DLC]") != wstring::npos) continue;
        if (std::any_of(games.begin(), games.end(), [&](const Game& g) { return !_wcsicmp(g.f[1].c_str(), full.c_str()); })) continue;
        wstring name; int skip_ = 0;                       // drop (USA) and [id] tags
        for (wchar_t c : n.substr(0, dot)) { if (c == L'(' || c == L'[') skip_++; else if (c == L')' || c == L']') skip_ = std::max(0, skip_ - 1); else if (!skip_) name += c; }
        while (!name.empty() && name.back() == L' ') name.pop_back();
        if (name.empty()) name = n.substr(0, dot);
        if (ext == L".rpx") {                              // "<Game folder>\code\x.rpx": the folder is the title
            const size_t c = dir.find_last_of(L'\\');
            if (c != wstring::npos && !_wcsicmp(dir.c_str() + c + 1, L"code")) {
                const wstring up = dir.substr(0, c);
                wstring folder = up.substr(up.find_last_of(L'\\') + 1);
                if (folder.find(L"[UPD]") != wstring::npos || folder.find(L"[DLC]") != wstring::npos || folder.find(L"(Update") != wstring::npos || folder.find(L"(DLC") != wstring::npos) continue;
                folder = folder.substr(0, folder.find_first_of(L"[("));
                while (!folder.empty() && folder.back() == L' ') folder.pop_back();
                if (!folder.empty()) name = folder;
            }
        }
        Game g; g.f[0] = name; g.id = name;
        if (std::any_of(games.begin(), games.end(), [&](const Game& o) { return o.id == g.id; })) g.id = name + L" (" + platformOf(e) + L")";
        if (isRemoved(g.id)) continue;
        g.f[1] = full; g.f[3] = e.exe.substr(0, e.exe.find_last_of(L'\\')); g.f[10] = platformOf(e); g.f[18] = e.exe;
        g.f[2] = e.type == L"eden" ? L"-f -g {file}" : e.type == L"pcsx2" ? L"-batch -fullscreen -- {file}"
               : e.type == L"cemu" ? L"-f -g {file}"
               : L"-L \"" + e.core + L"\" -f {file}";
        g.f[17] = L"-";                                    // no folder size for ROMs
        games.push_back(g);
        const int i = (int)games.size() - 1;
        applyFields(i);
    } while (FindNextFileW(h, &f));
    FindClose(h);
}
static void loadEmus() {
    const wstring file = data() + L"emulators.ini";
    emus.clear();
    for (int i = 0; i < 12; i++) {
        auto read = [&](const wchar_t* key) { wchar_t v[MAX_PATH]; GetPrivateProfileStringW(std::to_wstring(i).c_str(), key, L"", v, MAX_PATH, file.c_str()); return wstring(v); };
        const Emu e = {read(L"type"), read(L"exe"), read(L"roms"), read(L"core")};
        if (!e.exe.empty() && e.type != L"qemu") { emus.push_back(e); scanRoms(e, e.roms, 3); }
    }
}
static wstring pickFile(const wchar_t* title, const wchar_t* filter, const wstring& dir) {
    wchar_t file[MAX_PATH] = L""; OPENFILENAMEW o{sizeof o};
    o.hwndOwner = win; o.lpstrFile = file; o.nMaxFile = MAX_PATH; o.lpstrFilter = filter; o.lpstrTitle = title;
    o.lpstrInitialDir = dir.empty() ? 0 : dir.c_str(); o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
    return GetOpenFileNameW(&o) ? wstring(file) : wstring();
}
static void addEmu(int kind) {          // 0 RetroArch, 1 Eden, 2 PCSX2, 3 Cemu
    hidden = false;
    const wchar_t* types_[] = {L"retroarch", L"eden", L"pcsx2", L"cemu"};
    const wchar_t* ask_[] = {L"Choose retroarch.exe", L"Choose eden.exe", L"Choose pcsx2-qt.exe", L"Choose Cemu.exe"};
    Emu e; e.type = types_[kind];
    e.exe = pickFile(ask_[kind], L"Programs\0*.exe\0", L"");
    if (e.exe.empty()) return;
    if (!kind) { e.core = pickFile(L"Choose the core for this system", L"RetroArch cores\0*.dll\0", e.exe.substr(0, e.exe.find_last_of(L'\\')) + L"\\cores"); if (e.core.empty()) return; }
    BROWSEINFOW bi{}; bi.hwndOwner = win; bi.lpszTitle = L"ROM folder"; bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE p = SHBrowseForFolderW(&bi); wchar_t path[MAX_PATH] = L"";
    if (p) SHGetPathFromIDListW(p, path); CoTaskMemFree(p);
    if (!*path) return;
    e.roms = path; emus.push_back(e); saveEmus(); scanRoms(e, e.roms, 3); sortLibrary(); freeArt(); redraw();
}
static void removeEmu(int i) {
    if (i < 0 || i >= (int)emus.size() || autoBusy) return;
    const wstring root = emus[i].roms + L"\\";
    games.erase(std::remove_if(games.begin(), games.end(), [&](const Game& g) { return !g.f[18].empty() && !_wcsnicmp(g.f[1].c_str(), root.c_str(), root.size()); }), games.end());
    emus.erase(emus.begin() + i); saveEmus(); queue.clear(); found.clear(); freeArt(); sel = pos = 0; selX = cam = 0; redraw();
}
static void drawEmus(float W, ID2D1SolidColorBrush* b) {
    panelBg(W, {0, 0, W, 1080});
    text(L"Emulators", 42, true, 0xffffff, {80, 50, W - 80, 120});
    const int n = (int)emus.size(), first = std::max(0, item - 12);
    const wchar_t* adds[] = {L"+ Add RetroArch system", L"+ Add Eden (Switch)", L"+ Add PCSX2 (PS2)", L"+ Add Cemu (Wii U)"};
    for (int i = first; i < n + 4 && i < first + 13; i++) {
        const float y = 160 + (i - first) * 66.f;
        b->SetColor(D2D1::ColorF(i == item ? pickColour(menuSel) : 0x000000, i == item ? 1.f : .3f)); rt->FillRectangle({80, y, W - 80, y + 58}, b);
        const wstring t = i >= n ? wstring(adds[i - n]) : platformOf(emus[i]) + L"     " + emus[i].roms;
        text(t, 24, false, i == item ? inkOn(pickColour(menuSel)) : 0xf5f5f5, {104, y + 13, W - 100, y + 54});
    }
    hintsRight(W, {{Btn::X, L"Remove", -1}, {Btn::A, L"Select", -1}, {Btn::B, L"Back", -1}});
}
#include "tasks.h"
static void drawShot(float W) {
    if (!shotBmp && !shot.empty()) rt->CreateBitmap(D2D1::SizeU(shotW, shotH), shot.data(), shotW * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE)), &shotBmp);
    if (shotBmp) rt->DrawBitmap(shotBmp, D2D1::RectF(0, 0, W, 1080));
}
static wstring ini();
#include "lossless.h"
#include "menuthemes.h"
static void paint(RECT dirty) {
    RECT rc; GetClientRect(win, &rc);
    if (rt && onGpu != wantGpu()) { drop(shotBmp); freeArt(); }   // BETA-GPU
    if (!rt) dirty = rc;   // BETA-GPU (a new target starts empty)
    if (!rt && wantGpu()) gpuTarget(&rt, rc);   // BETA-GPU
    // Software target: artwork stays in system memory, not in VRAM.
    if (!rt) d2d->CreateHwndRenderTarget(D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        D2D1::PixelFormat(), 96, 96), D2D1::HwndRenderTargetProperties(win, D2D1::SizeU(rc.right, rc.bottom), D2D1_PRESENT_OPTIONS_RETAIN_CONTENTS), &rt);
    if (!rt) return;
    float k = rc.bottom / 1080.f, W = rc.right / k;
    ID2D1SolidColorBrush* b = 0;
    const float rawPage = page, rawTitle = titleT;
    page = ease(mnCurve, page);
    titleT = std::max(0.f, std::min(1.f, ease(lgCurve, titleT)));
    rt->BeginDraw();
    rt->SetTransform(D2D1::Matrix3x2F::Identity());
    rt->PushAxisAlignedClip(D2D1::RectF((float)dirty.left, (float)dirty.top, (float)dirty.right, (float)dirty.bottom), D2D1_ANTIALIAS_MODE_ALIASED);
    rt->SetTransform(D2D1::Matrix3x2F::Scale(k, k));
    rt->Clear(D2D1::ColorF(0x141414));
    rt->CreateSolidColorBrush(D2D1::ColorF(0, .5f), &b);
    auto box = [&](D2D1_RECT_F r, UINT32 rgb, float a) { b->SetColor(D2D1::ColorF(rgb, a)); rt->FillRectangle(r, b); };
    SYSTEMTIME t; GetLocalTime(&t); wchar_t clock[8]; wsprintfW(clock, L"%02d:%02d", t.wHour, t.wMinute);
    if (inOverlay() || state == MENU) {}
    else if (games.empty()) text(L"No library.tsv found. Run export.ps1 in Playnite.", 32, false, 0xf5f5f5, {80, 80, W, 200});
    else {
        const Game& g = games[sel];
        auto art = [&](ID2D1Bitmap* m, float alpha, float zoom = 0) {
            if (!m) return;
            D2D1_SIZE_F z = m->GetSize();
            const bool hero = bgMode == 3 || (bgMode == 4 && z.width / z.height > W / 1080 * 1.25f);
            float hh = bgMode == 2 ? 1080 * bgHeight / 100.f : hero ? (bgHeight < 100 ? 1080 * bgHeight / 100.f : std::min(1080.f, W * z.height / z.width)) : 1080;
            D2D1_RECT_F src = {0, 0, z.width, z.height};
            if (bgMode) {                      // crop to fill; height mode stays pinned to the top
                float sc = std::max(W / z.width, hh / z.height), cw = W / sc, ch = hh / sc;
                float x = (z.width - cw) / 2, y = bgMode == 2 || hero ? 0 : (z.height - ch) / 2;
                src = {x, y, x + cw, y + ch};
            }
            if (bgZoom) {                      // drifts toward a point chosen per game
                const float ph = (1 - std::cos(GetTickCount64() % 36000 / 36000.f * 6.2832f)) / 2, in = .13f * ph;
                const float ax_ = .5f, ay_ = .38f, sw_ = src.right - src.left, sh_ = src.bottom - src.top;
                src = {src.left + sw_ * in * ax_, src.top + sh_ * in * ay_, src.right - sw_ * in * (1 - ax_), src.bottom - sh_ * in * (1 - ay_)};
            }
            const D2D1_RECT_F hd = {-zoom, -zoom * .56f, W + zoom, hh + zoom * .56f};
            ID2D1Bitmap* soft_ = m == prevBg && prevHeavy ? prevHeavy : heavyBg;
            if (hero && hh < 1080 && heroFill && soft_) {
                rt->DrawBitmap(soft_, D2D1::RectF(0, 0, W, 1080), alpha);
                if (fillMirror) {
                    const D2D1_SIZE_F q_ = soft_->GetSize(); const float kx = q_.width / z.width, ky = q_.height / z.height;
                    D2D1_MATRIX_3X2_F keep_; rt->GetTransform(&keep_);
                    rt->SetTransform(D2D1::Matrix3x2F::Scale(1, -1, {0, hh}) * keep_);
                    rt->DrawBitmap(soft_, D2D1::RectF(0, 0, W, hh), alpha, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, D2D1::RectF(src.left * kx, src.top * ky, src.right * kx, src.bottom * ky));
                    rt->SetTransform(keep_);
                }
                if (heroFill == 2) { ID2D1SolidColorBrush* t_ = 0; if (SUCCEEDED(rt->CreateSolidColorBrush(D2D1::ColorF(accent, .35f * alpha), &t_))) rt->FillRectangle({0, hh * .6f, W, 1080}, t_); drop(t_); }
                ID2D1GradientStopCollection* st = 0; ID2D1LinearGradientBrush* gr = 0; ID2D1Layer* ly_ = 0;
                D2D1_GRADIENT_STOP sp_[2] = {{0, D2D1::ColorF(0, 1)}, {1, D2D1::ColorF(0, 0)}};
                if (SUCCEEDED(rt->CreateGradientStopCollection(sp_, 2, &st)) && SUCCEEDED(rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({0, hh * .6f}, {0, hh}), st, &gr)) && SUCCEEDED(rt->CreateLayer(&ly_))) {
                    rt->PushLayer(D2D1::LayerParameters(D2D1::RectF(0, 0, W, hh), 0, D2D1_ANTIALIAS_MODE_ALIASED, D2D1::IdentityMatrix(), alpha, gr), ly_);
                    rt->DrawBitmap(m, hd, 1, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, src);
                    rt->PopLayer();
                }
                drop(ly_); drop(gr); drop(st); return;
            }
            if (hero && hh < 1080) {           // soft join into the blurred lower part
                rt->DrawBitmap(m, hd, alpha, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, src);
                ID2D1GradientStopCollection* st = 0; ID2D1LinearGradientBrush* gr = 0;
                const UINT32 tint = ((accent >> 16 & 255) / 5) << 16 | ((accent >> 8 & 255) / 5) << 8 | ((accent & 255) / 5);
                D2D1_GRADIENT_STOP sp_[2] = {{0, D2D1::ColorF(tint, 0)}, {1, D2D1::ColorF(tint, alpha)}};
                if (SUCCEEDED(rt->CreateGradientStopCollection(sp_, 2, &st)) && SUCCEEDED(rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({0, hh * .5f}, {0, hh}), st, &gr)))
                    rt->FillRectangle({0, hh * .5f, W, hh}, gr);
                ID2D1SolidColorBrush* below = 0;
                if (SUCCEEDED(rt->CreateSolidColorBrush(D2D1::ColorF(tint, alpha), &below))) rt->FillRectangle({0, hh - 1, W, 1080}, below);
                drop(below);
                drop(gr); drop(st); return;
            }
            rt->DrawBitmap(m, D2D1::RectF(-zoom, -zoom * .56f, W + zoom, hh + zoom * .56f), alpha, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, src);
        };
        if (fade < 1) art(prevBg, 1, 0);
        art(bg, std::min(1.f, ease(bgCurve, fade)), bgStyle ? (1 - ease(bgCurve, fade)) * 50 : 0);
        if (bgMode == 2 && bgHeight < 100) {
            float hh = 1080 * bgHeight / 100.f;
            ID2D1GradientStopCollection* st = 0; ID2D1LinearGradientBrush* gr = 0;
            D2D1_GRADIENT_STOP stops[2] = {{0, D2D1::ColorF(0x141414, 0)}, {1, D2D1::ColorF(0x141414, 1)}};
            if (SUCCEEDED(rt->CreateGradientStopCollection(stops, 2, &st)) &&
                SUCCEEDED(rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({0, hh - 300}, {0, hh}), st, &gr)))
                rt->FillRectangle({0, hh - 300, W, hh + 1}, gr);
            drop(gr); drop(st);
        }
        float slide = (1 - page) * 40;
        if (state == LAUNCHING || state == PLAYING) {
            box({0, 0, W, 1080}, 0, .7f);
            text(g.f[0], 56, true, 0xf5f5f5, {80, 880, W - 80, 960});
            int dots = (int)(GetTickCount64() / 400 % 4);
            text(L"Launching" + wstring(dots, L'.'), 24, false, accent, {80, 960, W, 1000});
            hintsRight(W, {{Btn::B, L"Back", -1}});
        } else {
            const float step = (W - marL - marR + spacing) / columns, cw = step - spacing, ch = cw * tallRatio[tallAR], y = coverBase() - ch;
            // A bar that is always there stays solid; only one that exists just for details fades.
            barFade = mainHints ? 1.f : glide(transC, 7, 9);
            if (barFade > 0) hintBar(W);
            barFade = 1;
            const float e = glide(transC, 7, 9), botK = detGrad ? 1.f : 1 - e;
            const float searchTo = state == SEARCH ? 1.f : 0.f;
            if (std::abs(searchTo - searchT) > .004f) { searchT += (searchTo - searchT) * .28f; uiAnim = true; } else searchT = searchTo;
            titleT *= noResult ? 0.f : 1 - searchT;                  // titles make room for the keyboard
            const float barTo = state == SEARCH || filtering() ? 1.f : 0.f;
            if (std::abs(barTo - barT) > .004f) { barT += (barTo - barT) * .28f; uiAnim = true; } else barT = barTo;
            drawShade(W, botK, detLeft ? 1.f : 1 - e);
            if (botK < 1) {           // keeps the bar area evenly dark while the gradient under it leaves
                const float s_ = shade / 100.f, want = s_ * (1 - e) + .95f * s_ * e * barAlpha / 100.f;
                box({0, 1080.f - barH, W, 1080}, 0, std::max(0.f, 1 - (1 - want) / std::max(.01f, 1 - s_ * (1 - e))));
            }
            
            // Covers and the buttons above them move up by as much as the keyboard needs.
            const float lift = searchT * std::max(0.f, std::min(rowTop(W) - 24, coverBase() + 12 - (1080.f - barH - KB_H)));
            D2D1_MATRIX_3X2_F flat; rt->GetTransform(&flat);
            rt->SetTransform(D2D1::Matrix3x2F::Translation(0, -lift) * flat);
            if (noResult) { const float w_ = centred(L"No result", 0, 34, 0, 0, 0, 1, true); centred(L"No result", 0, 34, 0xf5f5f5, (W - w_) / 2, y + ch / 2, 1); }
            int n = (int)games.size(), first = (int)std::floor(cam) - 1, last = first + columns + 3;
            if (!loops()) { first = std::max(0, first); last = std::min(n, last); }
            const float wide = horizontal ? ch * wideRatio[wideAR] - cw : 0;
            auto growOf = [&](int i) { return i == wCur ? ease(4, gp) : i == wOld ? 1 - ease(5, sp) : 0.f; };
            auto snap = [&](float v) { return std::floor(v * k + .5f) / k; };
            auto place = [&](int i) {
                float d = i - selX;
                float x = marL + (i - cam) * step + wide * std::max(0.f, std::min(1.f, d));
                float x2 = x + cw + wide * std::max(0.f, 1 - std::abs(d));
                return D2D1::RectF(snap(x), y, snap(x2), y + ch);    // both edges snapped: no jitter
            };
            auto paintArt = [&](int key, D2D1_RECT_F r, float alpha) {
                ID2D1BitmapBrush* bb = 0;
                if (!covers.count(key) || !covers[key] || FAILED(rt->CreateBitmapBrush(covers[key], &bb))) return false;
                D2D1_SIZE_F z = covers[key]->GetSize();            // crop to fit, never stretch
                float m = std::max((r.right - r.left) / z.width, (r.bottom - r.top) / z.height);
                bb->SetTransform(D2D1::Matrix3x2F::Scale(m, m) * D2D1::Matrix3x2F::Translation((r.left + r.right - z.width * m) / 2, (r.top + r.bottom - z.height * m) / 2));
                bb->SetOpacity(alpha);
                rt->FillRoundedRectangle({r, (float)corner, (float)corner}, bb); drop(bb);
                return true;
            };
            auto cover = [&](int i, D2D1_RECT_F r) {
                int gi = loops() ? wrap(i) : i;
                float sx = std::cos(shadowDir * .7854f) * shadowDist, sy = std::sin(shadowDir * .7854f) * shadowDist;
                for (int q = 0; q < 8 && shadowDist; q++) {      // many faint layers = soft edge
                    float e = q * 1.6f - 3;
                    b->SetColor(D2D1::ColorF(0, .06f));
                    rt->FillRoundedRectangle({{r.left + sx - e, r.top + sy - e, r.right + sx + e, r.bottom + sy + e}, corner + std::max(0.f, e), corner + std::max(0.f, e)}, b);
                }
                D2D1_ROUNDED_RECT rr = {r, (float)corner, (float)corner};
                if (gi >= n) {                       // return to start: the same surface as the details card
                    if (cardAero) aeroFill(W, rr, cardTone, cardGrad != 0, false);
                    b->SetColor(D2D1::ColorF(boxColour(detColour), detAlpha / 100.f)); rt->FillRoundedRectangle(rr, b);
                    b->SetColor(D2D1::ColorF(1, 1, 1, .22f)); rt->DrawRoundedRectangle(rr, b, 1);
                    const float aw = centred(L"\u21BB", L"Segoe UI Symbol", 90, 0, 0, 0, 1, true);
                    centred(L"\u21BB", L"Segoe UI Symbol", 90, 0xffffff, (r.left + r.right - aw) / 2, (r.top + r.bottom) / 2, 1);
                    return;
                }
                float mix = !wide ? 0 : i == wCur ? ease(6, ip) : i == wOld ? 1 - ease(6, ip) : 0;
                if (!paintArt(gi, r, 1)) { b->SetColor(D2D1::ColorF(0x262626)); rt->FillRoundedRectangle(rr, b); text(games[gi].f[0], 20, true, 0xf5f5f5, r); }
                if (mix > 0) paintArt(100000 + gi, r, mix * (gi == sel ? std::min(1.f, (GetTickCount64() - wideAt) / std::max(1.f, (float)artMs)) : 1.f));
            };
            auto mirror = [&](int i, D2D1_RECT_F r) {
                if (i == pos ? !mirSel : !mirAll) return;
                int gi = loops() ? wrap(i) : i; ID2D1BitmapBrush* bb = 0;
                if (gi >= n) return;
                int key = i == pos && horizontal && covers.count(100000 + gi) && covers[100000 + gi] ? 100000 + gi : gi;
                if (!covers.count(key) || !covers[key] || FAILED(rt->CreateBitmapBrush(covers[key], &bb))) return;
                D2D1_SIZE_F z = covers[key]->GetSize();
                float m = std::max((r.right - r.left) / z.width, (r.bottom - r.top) / z.height), top = r.bottom + mirGap;
                bb->SetTransform(D2D1::Matrix3x2F::Scale(m, -m) * D2D1::Matrix3x2F::Translation((r.left + r.right - z.width * m) / 2, top + z.height * m));
                for (int q = 0; q < 8; q++) {
                    bb->SetOpacity(.32f * (8 - q) / 8);
                    rt->FillRectangle({r.left, top + q * 11.f, r.right, top + (q + 1) * 11.f}, bb);
                }
                drop(bb);
            };
            D2D1_MATRIX_3X2_F base_; rt->GetTransform(&base_);
            const int how = state == DETAILS ? coverD : coverH;
            const D2D1_POINT_2F off = {how == 1 ? -e * (W + 200) : how == 2 ? e * (W + 200) : 0, how == 0 ? e * 520 : 0};
            rt->SetTransform(D2D1::Matrix3x2F::Translation(off.x, off.y) * base_);
            ID2D1Layer* faded = 0;
            if (how == 3 && e > 0 && e < 1 && SUCCEEDED(rt->CreateLayer(&faded)))
                rt->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), 0, D2D1_ANTIALIAS_MODE_ALIASED, D2D1::IdentityMatrix(), 1 - e), faded);
            if (e < 1 && !noResult) for (int i = first; i < last; i++) if (!(hideLeft && horizontal && i < pos)) { cover(i, place(i)); mirror(i, place(i)); }
            if (faded) { rt->PopLayer(); drop(faded); }
            rt->SetTransform(base_);
            D2D1_RECT_F r = place(pos);
            float rad = (float)corner;
            auto ring = [&](float out, float width, UINT32 c, float a) {
                b->SetColor(D2D1::ColorF(c, a));
                rt->DrawRoundedRectangle({{r.left - out, r.top - out, r.right + out, r.bottom + out}, rad ? rad + out : 0, rad ? rad + out : 0}, b, width);
            };
            const D2D1_RECT_F cr = r;
            const float bh = (float)btnH, by0 = rowTop(W), pr = std::min((float)btnRound, bh / 2);
            const D2D1_RECT_F play_ = btnRect(0, by0);
            auto square = [&](int n) { return btnRect(n + 1, by0); };
            homeButtons(W, by0, b);
            fam = 1;
            const float m = glide(trans, 8, 10);
            const float gone = zone < 0 ? e : m;       // the cover selector shares the covers' clock
            if (gone < 1 && searchT == 0 && !noResult) {   // leaves here as the other fades in
                D2D1_RECT_F q = zone < 0 ? D2D1::RectF(r.left + off.x, r.top + off.y, r.right + off.x, r.bottom + off.y) : zone ? barShift(square(zone - 1), zone - 1) : play_;
                if (zone < 0) ringAround(b, q, rad, selGap, thick, glow, selColor, how == 3 ? 1 - e : 1);
                else ringAround(b, q, std::min((float)btnRound, (q.bottom - q.top) / 2), btnGap, bThick, bGlow, bSel, 1 - m);
            }
            if (m > 0 && searchT == 0 && !(state == DETAILS && detFocus)) ringAround(b, barShift(btnRect(state == DETAILS ? item : 0, by0), state == DETAILS ? item - 1 : -1), state == DETAILS && item ? std::min((float)btnRound, smSize / 2.f) : pr, btnGap, bThick, bGlow, bSel, m);
            float ly = rowTop(W) - 42 - genreHeight() - (showTime ? 100 * (1 - glide(trans, 8, 10)) : 0); fam = 1;
            const D2D1_MATRIX_3X2_F o3 = nudge_(rt, statDX, statDY);
            const float fold = (1 - glide(trans, 8, 10)) * (noResult ? 0.f : 1 - searchT);
            { D2D1_MATRIX_3X2_F now_; rt->GetTransform(&now_); rt->SetTransform(D2D1::Matrix3x2F::Scale(1, fold, {0, rowTop(W) - 30}) * now_); }
            if (showTime && fold > .03f) {
                const wstring info = played(sel); const size_t cut = info.find(L"  \u2022  ");
                                const wstring heads[] = {L"PLAY TIME", L"LAST PLAYED", L"HLTB"};
                // The third box slides out from behind the second when there is a time, and back when there is none.
                static wstring beatLast; static float beatIn;
                wstring beat;
                const auto hl = hltbCache.find(g.id);
                if (hltbOn && hl != hltbCache.end() && !hl->second.list.empty()) {
                    const int secs = hltbValue(hl->second.list[hl->second.pick]);
                    if (secs > 0) beat = hltbHours(secs);
                }
                const float target = beat.empty() ? 0.f : 1.f;
                if (!beat.empty()) beatLast = beat;
                if (std::abs(target - beatIn) > .01f) { beatIn += (target - beatIn) * .25f; uiAnim = true; } else beatIn = target;
                if (beatIn > 0) beat = beatLast;
                const wstring vals[] = {info.substr(7, cut - 7), info.substr(cut + 5), beat};
                float bx = (float)contentX, top_ = rowTop(W) - 110; fam = 0;
                for (int i = 0; i < 3; i++) {
                    if (vals[i].empty()) continue;
                    fam = 10; const float vw = textWidth(vals[i], 26, true); fam = 9;
                    const float want_ = std::max(vw, textWidth(heads[i], 13, true) + heads[i].size() * 2) + 38;
                    static float widths[3]; float& bw = widths[i];
                    if (bw > 0 && std::abs(want_ - bw) > .6f) { bw += (want_ - bw) * .25f; uiAnim = true; } else bw = want_;
                    ID2D1Layer* slide = 0; D2D1_MATRIX_3X2_F still; rt->GetTransform(&still);
                    const bool moving = i == 2 && beatIn < 1;
                    if (moving && SUCCEEDED(rt->CreateLayer(&slide))) {
                        rt->PushLayer(D2D1::LayerParameters(D2D1::RectF(bx - 2, top_ - 4, bx + bw + 24, top_ + 84), 0, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, D2D1::IdentityMatrix(), beatIn), slide);
                        rt->SetTransform(D2D1::Matrix3x2F::Translation(-(1 - beatIn) * (bw + 16), 0) * still);
                    }
                    const D2D1_ROUNDED_RECT sb_ = {{bx, top_, bx + bw, top_ + 80}, 12, 12};
                    if (statAero) aeroFill(W, sb_, -30, false);
                    b->SetColor(D2D1::ColorF(boxColour(stColor), stAlpha / 100.f)); rt->FillRoundedRectangle(sb_, b);
                    fam = 9; spacedText(heads[i], 13, 0xb4b8bf, bx + 18, top_ + 13, 2, true);
                    fam = 10; text(vals[i], 26, true, 0xffffff, {bx + 18, top_ + 36, bx + bw + 20, top_ + 74});
                    if (slide) { rt->SetTransform(still); rt->PopLayer(); drop(slide); }
                    bx += bw + 16;
                }
                fam = 1;
            }
            rt->SetTransform(o3);
            auto lg = covers.find(200000 + sel);
            if (showLogo && lg != covers.end() && lg->second) {
                D2D1_SIZE_F z = lg->second->GetSize();
                float ls = logoSize / 100.f, hh = ls * std::min(160.f, 460 * z.height / z.width), ww = hh * z.width / z.height;
                float in = titleT, rest = 1 - ease(lgCurve, rawTitle), lx = contentX - (lgStyle == 0 ? rest * 60 : 0), by = ly + (lgStyle == 2 ? rest * 40 : 0);
                if (lgStyle == 3) { ww *= 1 - rest * .2f; hh *= 1 - rest * .2f; }
                const D2D1_MATRIX_3X2_F o1 = nudge_(rt, logoDX, logoDY);
                rt->DrawBitmap(lg->second, D2D1::RectF(lx, by - hh, lx + ww, by), in);
                rt->SetTransform(o1);
            } else if (!showLogo || g.f[20].empty()) text(g.f[0], 56, true, 0xf5f5f5, {(float)contentX, ly - 76, W - 80, ly}, titleT);
            fam = 2; const D2D1_MATRIX_3X2_F o2 = nudge_(rt, subDX, subDY);
            spacedText(subLine(sel), 20, lighten(accent), (float)contentX, ly + 16, (float)lineSpace, lineCaps != 0, titleT);
            const wstring age = ageLabel(g.f[15]);
            if (showAge && !age.empty()) {
                wstring line = subLine(sel); if (lineCaps) CharUpperW(&line[0]);
                float ax = contentX + textWidth(line, 20, true) + line.size() * lineSpace;
                if (!line.empty()) { spacedText(L"  \u00B7  ", 20, lighten(accent), ax, ly + 16, (float)lineSpace, false, titleT); ax += textWidth(L"  \u00B7  ", 20, true) + 5 * lineSpace; }
                spacedText(age, 20, lighten(accent), ax, ly + 16, (float)lineSpace, lineCaps != 0, titleT);
                if (age.back() == L'+') {
                    const float px_ = ax + textWidth(age.substr(0, age.size() - 1), 20, true) + (age.size() - 1) * lineSpace;
                    for (float o_ = .5f; o_ <= 1.f; o_ += .5f) { spacedText(L"+", 20, lighten(accent), px_ + o_, ly + 16, 0, false, titleT); spacedText(L"+", 20, lighten(accent), px_, ly + 16 + o_, 0, false, titleT); }
                }
            }
            rt->SetTransform(o2);
            float x = cr.left + 12;
            if (e < 1) {
            fam = 1; if (showTitle) text(g.f[0], 20, true, 0xf5f5f5, {x - 12 + titleMX, y + e * 520 + ch + 28 + titleMY, x + 620 + titleMX, y + e * 520 + ch + 66 + titleMY}, titleT * (1 - e));
            fam = 6; if (showGenre) text(g.f[11], 16, false, 0xbbbbbb, {x - 12 + titleMX, y + e * 520 + ch + 56 + titleMY + titleGap + (showPlayed ? 24 : 0), x + 620 + titleMX, y + e * 520 + ch + 92 + titleMY + titleGap + (showPlayed ? 24 : 0)}, titleT * (1 - e));
            if (showPlayed) text(played(sel), 16, false, 0xbbbbbb, {x - 12 + titleMX, y + e * 520 + ch + 56 + titleMY + titleGap, x + 620 + titleMX, y + e * 520 + ch + 90 + titleMY + titleGap}, titleT * (1 - e));
            }
            fam = 1;
            rt->SetTransform(flat);
            barFade = mainHints ? 1.f : e;
            if (barFade > 0) aeroTop(W);
            barFade = 1;
            const float ed = glide(transD, 11, 12);
            if (ed > 0) {
                const int motion = state == DETAILS ? cardIn : cardOut;
                const float alpha = motion == 0 ? 1.f : std::min(1.f, ed);
                ID2D1Layer* layer = 0;
                if (alpha < 1 && SUCCEEDED(rt->CreateLayer(&layer))) rt->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), 0, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, D2D1::IdentityMatrix(), alpha), layer);
                fam = 0; drawCards(W, motion == 1 ? 1.f : ed, b);
                if (layer) { rt->PopLayer(); drop(layer); }
            }
            fam = 0;
            if (hintMask[0] && state != SEARCH && state != FILTER) hint((float)hintEdge, Btn::Guide, L"Menu");
            std::vector<Hint> hs;
                        if (hintMask[2]) hs.push_back({Btn::A, L"Details", -1});
            if (hintMask[3]) { hs.push_back({Btn::LT, L"", -1}); hs.push_back({Btn::RT, L"Jump", -1}); }
            if (hintMask[4]) hs.push_back({Btn::Menu, L"Options", -1});
            if (state == BROWSE && filtering()) hs.insert(hs.begin(), {Btn::B, L"Clear search", -1});
            if (state == DETAILS) {
                hs = {{Btn::A, L"Select", -1}, {Btn::B, L"Back", -1}};
                const auto h = hltbCache.find(g.id);
                if (detFocus == 2 && hltbOn && h != hltbCache.end() && h->second.list.size() > 1) hs.insert(hs.begin(), {Btn::Y, L"Next chapter", -1});
            }
            if (state != SEARCH && state != FILTER) hintsRight(W, hs);
        }
    }
    if ((state == MENU || state == INGAME) && menuTheme) {
        if (state == INGAME) drawShot(W);
        else if (menuTheme == 7 && custBg == 1 && bg) { D2D1_RECT_F src, dst; coverRects(bg, W, src, dst); rt->DrawBitmap(bg, dst, 1, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, src); }
        else drawBlur(W, {0, 0, W, 1080});
        mediaLight = false; needScroll = false; fam = 0;
        drawThemedMenu(W, b);
        if (menuTheme == 7 && lsAdd && item == (int)menuItems().size() + 3)
            hintsRight(W, {{Btn::X, L"Countdown", -1}, {Btn::A, L"Scale", -1}, {Btn::B, lsPending ? L"Cancel" : L"Back", -1}});
        else hintsRight(W, {{Btn::A, L"Select", -1}, {Btn::B, L"Back", -1}});
    } else if (state == MENU || state == INGAME) {
        const float px = -(1 - page) * 520;
        if (state == INGAME) {
            drawShot(W);
        } else drawBlur(W, {0, 0, W, 1080});
        box({0, 0, W, 1080}, 0, .35f);
        panelBg(W, {px, 0, px + 520, 1080});
        fam = 8; text(state == MENU && libMenu ? L"LIBRARY" : L"MENU", 42, true, accent, {px + 48 + menuX, 60.f + menuY, px + 700 + menuX, 150.f + menuY}); fam = 0;
        const auto items = menuItems(); const int nm = (int)items.size();
        for (int i = 0; i < nm; i++) {
            float y = 220 + i * 76.f;
            if (i == item) {
                ID2D1GradientStopCollection* st = 0; ID2D1LinearGradientBrush* gr = 0;
                D2D1_GRADIENT_STOP stops[2] = {{0, D2D1::ColorF(pickColour(menuSel), 1)}, {1, D2D1::ColorF(pickColour(menuSel), .45f)}};
                if (SUCCEEDED(rt->CreateGradientStopCollection(stops, 2, &st)) &&
                    SUCCEEDED(rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({px + 32, 0}, {px + 488, 0}), st, &gr)))
                    rt->FillRectangle({px + 32, y, px + 488, y + 66}, gr);
                drop(gr); drop(st);
            }
            UINT32 ink = i == item ? inkOn(pickColour(menuSel)) : 0xf5f5f5;
            text(items[i].mark, 22, false, ink, {px + 52, y + 13, px + 100, y + 60});
            text(items[i].label, 22, false, ink, {px + 112, y + 14, px + 488, y + 62});
        }
        const UINT32 sc = pickColour(menuSel);
        const float mx = 520 + (W - 520) / 2;
        mediaLight = state == INGAME && (ultraLight || overlayPlayer == 1);
        if (!(state == INGAME && overlayPlayer == 2)) {       // no player in the light overlay
        const bool open = item >= nm, has = !mediaTitle.empty();
        const float want = open ? 1.f : 0.f;
        if (std::abs(want - openP) > .01f) { openP += (want - openP) * .45f; playerAnim = true; } else openP = want;
        needScroll = false;
        if (has || open) {
        const float p = openP, sc_ = playerSize / 100.f, CW = 562, CH = has ? 100 + 254 * p : 84.f;
        const float L = W - 28 - CW + playerX, T = 96.f + clockY + playerY;
        D2D1_MATRIX_3X2_F flat; rt->GetTransform(&flat);
        rt->SetTransform(D2D1::Matrix3x2F::Scale(sc_, sc_, {L + CW, T}) * flat);
        const D2D1_ROUNDED_RECT card_ = {{L, T, L + CW, T + CH}, 20, 20};
        if (playerAero && !mediaLight) aeroFill(W, card_, -35, false);
        b->SetColor(D2D1::ColorF(0x141416, mediaLight ? .45f : playerAero ? .6f : .9f)); rt->FillRoundedRectangle(card_, b);
        if (open) ringAround(b, card_.rect, 20, selGap, thick, glow, selColor);
        auto speaker = [&](float x, float cy) {                       // filled speaker
            ID2D1Factory* fac = 0; ID2D1PathGeometry* g_ = 0; ID2D1GeometrySink* k_ = 0; rt->GetFactory(&fac);
            b->SetColor(D2D1::ColorF(0xf5f5f5));
            if (SUCCEEDED(fac->CreatePathGeometry(&g_)) && SUCCEEDED(g_->Open(&k_))) {
                k_->BeginFigure({x, cy - 6}, D2D1_FIGURE_BEGIN_FILLED);
                const D2D1_POINT_2F pts[] = {{x + 7, cy - 6}, {x + 17, cy - 14}, {x + 17, cy + 14}, {x + 7, cy + 6}, {x, cy + 6}};
                k_->AddLines(pts, 5); k_->EndFigure(D2D1_FIGURE_END_CLOSED); k_->Close(); rt->FillGeometry(g_, b);
                rt->DrawLine({x + 22, cy - 6}, {x + 22, cy + 6}, b, 3); rt->DrawLine({x + 27, cy - 11}, {x + 27, cy + 11}, b, 3);
            }
            drop(k_); drop(g_); drop(fac);
        };
        const float vy = has ? T + 314 - 40 * (1 - p) : T + 42, va = has ? p : 1;
        if (has) {
            const float side = 148, tx = L + 24 + (mediaLight ? 0 : p * 170), barR = L + CW - 40;
            auto art = covers.find(950000);
            if (!mediaLight && p > .02f && art != covers.end() && art->second) rt->DrawBitmap(art->second, D2D1::RectF(L + 21 - 30 * (1 - p), T + 21, L + 21 + side - 30 * (1 - p), T + 21 + side), p);
            const float tw = centred(mediaTitle, 0, 19, 0, 0, 0, 1, true), room = barR - tx;
            float shift = 0;
            static ULONGLONG rest; static wstring shown;               // scrolling starts over once the card is still
            if (openP != want || shown != mediaTitle) { rest = GetTickCount64(); shown = mediaTitle; }
            if (tw > room && openP == want) {                          // back and forth, resting at the ends
                const float span = tw - room + 40, t_ = std::fmod((GetTickCount64() - rest) / 25.f, span * 2);
                shift = std::max(0.f, std::min(tw - room, (t_ < span ? t_ : span * 2 - t_) - 20));
                needScroll = true;
                const float k_ = sc_ * W / W; const float px_ = GetSystemMetrics(SM_CYSCREEN) / 1080.f * k_;
                scrollRect = {(LONG)((L + CW - CW * sc_ - 10) * px_ / k_), (LONG)((T - 10) * px_ / k_), (LONG)((L + CW + 20) * px_ / k_), (LONG)((T + 80) * px_ / k_)};
            }
            rt->PushAxisAlignedClip({tx, T + 6, barR, T + 44}, D2D1_ANTIALIAS_MODE_ALIASED);
            centred(mediaTitle, 0, 19, 0xf5f5f5, tx - shift, T + 26);
            rt->PopAxisAlignedClip();
            centred(mediaArtist, 0, 14, 0xc8c8cc, tx, T + 52);
            const float by_ = T + 77 + 53 * p, frac = mediaEnd ? std::min(1.f, mediaPos / (float)mediaEnd) : 0;
            box({tx, by_, barR, by_ + 5}, 0xffffff, .2f); box({tx, by_, tx + (barR - tx) * frac, by_ + 5}, accent, 1);
            if (p > .02f) {
                auto clockText = [](int t_) { wchar_t v_[16]; wsprintfW(v_, L"%d:%02d", t_ / 60, t_ % 60); return wstring(v_); };
                centred(clockText(mediaPos), 0, 14, 0xdddddd, tx, by_ + 20, p); centred(clockText(mediaEnd), 0, 14, 0xdddddd, barR - 36, by_ + 20, p);
                const wchar_t* glyph[] = {L"-10", L"\xE892", mediaPlaying ? L"\xE769" : L"\xE768", L"\xE893", L"+10"};
                for (int i = 0; i < 5; i++) {
                    const float cx = L + CW / 2 + (i - 2) * 92.f, cy = T + 222 + 30 * (1 - p), rr = i == 2 ? 37.f : 30.f;
                    b->SetColor(i == 2 ? D2D1::ColorF(accent, p) : D2D1::ColorF(0xffffff, .05f * p)); rt->FillEllipse({{cx, cy}, rr, rr}, b);
                    b->SetColor(D2D1::ColorF(0xffffff, .18f * p)); rt->DrawEllipse({{cx, cy}, rr, rr}, b, 2);
                    if (item == nm && mbtn == i) { b->SetColor(D2D1::ColorF(pickColour(menuSel))); rt->DrawEllipse({{cx, cy}, rr + 5, rr + 5}, b, 4); }
                    const wchar_t* face = glyph[i][0] > 0xE000 ? L"Segoe MDL2 Assets" : 0;
                    const float gw = centred(glyph[i], face, 20, 0, 0, 0, 1, true);
                    centred(glyph[i], face, 20, i == 2 ? inkOn(accent) : 0xf5f5f5, cx - gw / 2, cy, p);
                }
                box({L + 21, T + 275, L + CW - 21, T + 276}, 0xffffff, .2f * p);
            }
        }
        if (va > .5f) {
            const float v = volume(0), vl = L + 90, vr = L + CW - 100, hx = vl + (vr - vl) * v;
            if (item == nm + 1) box({L + 14, vy - 26, L + CW - 14, vy + 28}, 0xffffff, .14f);
            speaker(L + 36, vy);
            box({vl, vy - 6, vr, vy + 6}, 0xffffff, .35f); box({vl, vy - 6, hx, vy + 6}, accent, 1);
            b->SetColor(D2D1::ColorF(0)); rt->DrawRectangle({vl, vy - 6, vr, vy + 6}, b, 2);
            box({hx - 3, vy - 11, hx + 3, vy + 11}, accent, 1); b->SetColor(D2D1::ColorF(0)); rt->DrawRectangle({hx - 3, vy - 11, hx + 3, vy + 11}, b, 2);
            centred(std::to_wstring((int)(v * 100 + .5f)), 0, 20, 0xf5f5f5, L + CW - 72, vy);
        }
        rt->SetTransform(flat);
        }
        }
        hintsRight(W, {{Btn::A, L"Select", -1}, {Btn::B, L"Back", -1}});
    }
    if (state == SWITCH || state == TASKS) {
        if (fromMenu) drawBlur(W, {0, 0, W, 1080}); else drawShot(W);
        box({0, 0, W, 1080}, 0, .55f);
        fam = 0;
        if (state == SWITCH) drawSwitcher(W, k, b); else drawTasks(W, b);
    }
    if (state == OPTIONS && !games.empty()) {
        drawBlur(W, {0, 0, W, 1080});
        box({0, 0, W, 1080}, 0, .4f * page);
        const int count = removeAsk ? 2 : 5;
        const float L = W / 2 - 280, top = 540 - (count * 76 + 150) / 2.f + (1 - page) * 40;
        panelBg(W, {L, top, L + 560, top + count * 76 + 160});
        fam = 8; text(removeAsk ? L"Remove this game?" : games[sel].f[0], 34, true, accent, {L + 40, top + 36, L + 540, top + 90}); fam = 0;
        const wchar_t* names[] = {L"Play", L"Details", L"Edit game", L"Remove game", L"Cancel"}, *yn[] = {L"Keep it", L"Remove (files stay)"};
        const wchar_t* marks[] = {L"\u25B6", L"\u2139", L"\u270E", L"\u2715", L"\u21A9"};
        for (int i = 0; i < count; i++) {
            const float y = top + 120 + i * 76;
            if (i == item) fade2({L + 32, y, L + 528, y + 66}, {L + 32, 0}, {L + 528, 0}, pickColour(menuSel), 1, pickColour(menuSel), .45f);
            const UINT32 ink = i == item ? inkOn(pickColour(menuSel)) : 0xf5f5f5;
            if (!removeAsk) text(marks[i], 28, false, ink, {L + 52, y + 13, L + 100, y + 60});
            text(removeAsk ? yn[i] : names[i], 28, false, ink, {L + 112, y + 14, L + 528, y + 62});
        }
        hintsRight(W, {{Btn::A, L"Select", -1}, {Btn::B, L"Back", -1}});
    }
    if (state == EDIT) {
        box({0, 0, W, 1080}, 0x1c1c1c, .97f);
        text(games[sel].f[0], 36, true, 0xf5f5f5, {80, 30, W - 200, 90});
        drawButton(rt, dw, Btn::LB, 80, 130);
        for (int i = 0; i < 4; i++) {
            float x = 140 + i * 200.f;
            if (i == tab) box({x, 154, x + 170, 158}, accent, 1);
            text(tabNames[i], 28, i == tab, i == tab ? accent : 0xbbbbbb, {x, 112, x + 190, 150});
        }
        drawButton(rt, dw, Btn::RB, 950, 130);
        auto row = [&](int i, const wchar_t* label, wstring v, float y, float h) {
            bool on = i == item;
            if (editing && on) v = (h < 100 && draft.size() > 90 ? draft.substr(draft.size() - 90) : draft) + L"_";
            text(label, 22, false, 0xbbbbbb, {80, y + 8, 380, y + 48});
            box({400, y, W - 80, y + h}, on ? accent : 0x2b2b2b, 1);
            text(v, 22, false, on ? 0x141414 : 0xf5f5f5, {416, y + 8, W - 96, y + h - 6});
        };
        if (tab == 2) {
            for (int i = 0; i < 6; i++) {
                float x = 80 + (i % 3) * 600.f, y = 200 + (i / 3) * 400.f;
                D2D1_RECT_F q = {x, y, x + 560, y + 340};
                box(q, 0x2b2b2b, 1);
                if (i < 5) {
                    int key = (i + 3) * 100000 + sel;
                    if (covers.count(key) && covers[key]) {
                        D2D1_SIZE_F z = covers[key]->GetSize();
                        float m = std::min(540 / z.width, 290 / z.height), w2 = z.width * m / 2, h2 = z.height * m / 2;
                        rt->DrawBitmap(covers[key], D2D1::RectF(x + 280 - w2, y + 150 - h2, x + 280 + w2, y + 150 + h2));
                    }
                    text(fields[tabStart() + i].label, 22, false, 0xf5f5f5, {x + 16, y + 305, x + 560, y + 340});
                } else text(L"Open game folder", 28, true, 0xf5f5f5, {x + 160, y + 150, x + 560, y + 200});
                if (i == item) { b->SetColor(D2D1::ColorF(accent)); rt->DrawRectangle(q, b, 5); }
            }
        }
        else if (tab < 3) for (int i = 0; i < tabSize(); i++) {
            const Field& f = fields[tabStart() + i];
            row(i, f.label, f.col == 24 ? wstring(games[sel].f[24] == L"1" ? L"\u2611  Application" : L"\u2610  Game") : games[sel].f[f.col], 190 + i * 62.f, f.col == 7 ? 310.f : 50.f);
        } else {
            auto grad = [&](D2D1_RECT_F r, D2D1_POINT_2F a, D2D1_POINT_2F z, const D2D1_GRADIENT_STOP* st, int n) {
                ID2D1GradientStopCollection* c = 0; ID2D1LinearGradientBrush* g = 0;
                if (SUCCEEDED(rt->CreateGradientStopCollection(st, n, &c)) && SUCCEEDED(rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(a, z), c, &g)))
                    rt->FillRectangle(r, g);
                drop(g); drop(c);
            };
            D2D1_GRADIENT_STOP white[] = {{0, D2D1::ColorF(1, 1, 1, 1)}, {1, D2D1::ColorF(1, 1, 1, 0)}};
            D2D1_GRADIENT_STOP black[] = {{0, D2D1::ColorF(0, 0)}, {1, D2D1::ColorF(0, 1)}};
            D2D1_GRADIENT_STOP rainbow[7];
            for (int i = 0; i < 7; i++) rainbow[i] = {i / 6.f, D2D1::ColorF(fromHsv(i / 6.f, 1, 1))};
            D2D1_RECT_F q = {80, 200, 580, 700}, bar = {620, 200, 670, 700};
            box(q, fromHsv(hue, 1, 1), 1);
            grad(q, {80, 0}, {580, 0}, white, 2); grad(q, {0, 200}, {0, 700}, black, 2);
            grad(bar, {0, 200}, {0, 700}, rainbow, 7);
            b->SetColor(D2D1::ColorF(item == 0 ? 0xffffff : 0x888888));
            rt->DrawEllipse({{80 + sv * 500, 700 - val * 500}, 11, 11}, b, grab && item == 0 ? 6.f : 3.f);
            b->SetColor(D2D1::ColorF(item == 1 ? 0xffffff : 0x888888));
            rt->DrawRectangle({612, 196 + hue * 500, 678, 204 + hue * 500}, b, grab && item == 1 ? 6.f : 3.f);
            box({720, 200, 920, 330}, accent, 1);
            wstring a = get(sel, L"accent", L"0");
            text(a[0] == L'#' ? L"Manual" : L"Auto (from cover)", 24, false, 0xf5f5f5, {720, 345, 1100, 385});
            wchar_t hex[8]; wsprintfW(hex, L"#%06x", accent);
            row(2, L"", editing ? draft : wstring(L"Code   ") + hex, 730, 50);
            row(3, L"", L"Reset to auto", 792, 50);
            const wchar_t* from[] = {L"Cover", L"Logo", L"Background"};
            row(4, L"", wstring(L"Auto source:  < ") + from[_wtoi(get(sel, L"source", L"0").c_str()) % 3] + L" >", 854, 50);
        }
        if (picking) {
            box({0, 0, W, 1080}, 0, .85f);
            const wstring all = L", " + games[sel].f[11] + L",";
            for (int i = 0; i < (int)genres.size(); i++) {
                const float x = W / 2 - 570 + (i % 3) * 380.f, y = 180 + (i / 3) * 62.f;
                box({x, y, x + 360, y + 54}, i == pickAt ? accent : 0x2b2b2b, 1);
                const bool on = all.find(L", " + genres[i] + L",") != wstring::npos;
                text((on ? L"\u2611  " : L"\u2610  ") + genres[i], 24, false, i == pickAt ? 0x141414 : 0xf5f5f5, {x + 18, y + 11, x + 360, y + 52});
            }
        }
        if (popup >= 0) {
            const wchar_t* from[] = {L"SteamGridDB", L"Steam", L"IGDB", L"Search Google Images", L"Pick from file", L"Paste image URL"};
            box({0, 0, W, 1080}, 0, .7f);
            for (int i = 0; i < 6; i++) {
                float y = 280 + i * 80.f;
                box({W / 2 - 240, y, W / 2 + 240, y + 66}, i == popup ? accent : 0x2b2b2b, 1);
                text(from[i], 28, true, i == popup ? 0x141414 : 0xf5f5f5, {W / 2 - 210, y + 14, W / 2 + 240, y + 66});
            }
        }
        if (tab == 1) text(L"\u25BC", 24, true, 0xf5f5f5, {W - 122, 198, W - 80, 236});
        if (exePick >= 0) {
            box({380, 240, W - 60, 250 + exes.size() * 52.f}, 0x101010, 1);
            for (int i = 0; i < (int)exes.size(); i++) {
                float y = 245 + i * 52.f;
                if (i == exePick) box({390, y, W - 70, y + 48}, accent, 1);
                text(exes[i], 20, false, i == exePick ? 0x141414 : 0xf5f5f5, {406, y + 10, W - 80, y + 46});
            }
        }
        hintsRight(W, {{Btn::X, L"Download", -1}, {Btn::A, editing ? L"Save" : L"Select", -1}, {Btn::B, editing || grab ? L"Done" : L"Back", -1}});
        if (tab == 2) text(L"A picks an image file", 20, false, 0xbbbbbb, {80, 1031, 700, 1062});
    }
    if (state == SCRAPE) drawScrape(W, b);
    if (state == UPDATE) {
        box({0, 0, W, 1080}, 0x1c1c1c, .97f);
        text(pickGames ? L"Choose games (A marks, B done)" : L"Update metadata", 36, true, 0xf5f5f5, {80, 30, W - 600, 90});
        int total = pickGames ? (int)games.size() : 9, first = std::max(0, item - 14);
        for (int i = first; i < total && i < first + 16; i++) {
            float y = 120 + (i - first) * 54.f;
            wstring v = pickGames ? (marked[i] ? L"[x]  " : L"[  ]  ") + games[i].f[0] : i < 7 ? (upMask >> i & 1 ? L"[x]  " : L"[  ]  ") + wstring(partNames[i])
                        : i == 7 ? L"Games:  < " + wstring(scopeNames[upScope]) + L" >" : L"Start";
            box({80, y, 900, y + 48}, i == item ? accent : 0x2b2b2b, 1);
            text(v, 22, false, i == item ? 0x141414 : 0xf5f5f5, {100, y + 10, 900, y + 46});
        }
        hintsRight(W, {{Btn::B, L"Back", -1}});
    }
    if (state == SETTINGS) settingsPage(W, b);
    if (searchT > 0 && (state == SEARCH || state == BROWSE)) {
        drawKeyboard(W, b);
        if (!mainHints) { barFade = searchT; hintBar(W); barFade = 1; }
    }
    if (state == SEARCH || state == FILTER) drawFinder(W, b);
    if (state == EMU) drawEmus(W, b);
    fam = 4;
    if (state != LAUNCHING && state != SWITCH && state != TASKS) {
        wchar_t day[40] = L""; GetDateFormatEx(LOCALE_NAME_INVARIANT, 0, 0, clockYear ? L"ddd, MMM d, yyyy" : L"ddd, MMM d", day, 40, 0);
        const wstring parts[] = {clockRight ? wstring(clock) : wstring(day), clockRight ? wstring(day) : wstring(clock), weather};
        float cx_ = W - 60 + clockX;
        
        const float cy_ = 62.f + clockY;
        for (int i = 0; i < 3; i++) {
            if (parts[i].empty()) continue;
            const bool sky = i == 2 && parts[i].size() > 2;          // weather: icon and temperature apart
            const wstring ic = sky ? parts[i].substr(0, 1) : L"", tx_ = sky ? parts[i].substr(2) : parts[i];
            const float tw = centred(tx_, 0, 26, 0, 0, 0, 1, true), iw = sky ? centred(ic, L"Segoe UI Symbol", 26, 0, 0, 0, 1, true) + 8 : 0;
            cx_ -= tw; centred(tx_, 0, 26, 0xf5f5f5, cx_, cy_);
            if (sky) { cx_ -= iw; centred(ic, L"Segoe UI Symbol", 26, 0xf5f5f5, cx_, cy_); }
            if (clockSep == 2 && i < 2 && !(i == 1 && weather.empty())) { b->SetColor(D2D1::ColorF(0xffffff, .7f)); rt->FillEllipse({{cx_ - clockPad / 2.f, cy_}, 3, 3}, b); }
            if (clockSep == 1 && i < 2 && !(i == 1 && weather.empty())) box({cx_ - clockPad / 2.f, cy_ - 13, cx_ - clockPad / 2.f + 2, cy_ + 13}, 0xffffff, .6f);
            cx_ -= clockPad;
        }
    }
    fam = 0;
    if (state == BROWSE && !queue.empty()) text(L"Updating metadata: " + std::to_wstring(queue.size()) + L" left", 20, false, 0xf5f5f5, {80, 40, 700, 80});
    drop(b);
    page = rawPage; titleT = rawTitle;
    rt->PopAxisAlignedClip();
    fam = 0;
    if (rt->EndDraw() == (HRESULT)D2DERR_RECREATE_TARGET) freeArt();
}
static void onTop(bool top) { SetWindowPos(win, top ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }
static void finderClear();
static void go(State s) { if (s == state && (s == MENU || s == INGAME)) return; if (s == MENU) libMenu = libMenu && (state == UPDATE || state == EMU); full = false; descScroll = 0; detFocus = 0; removeAsk = false; exePick = -1; state = s; page = 0; item = 0; onTop(s == LAUNCHING || (s != PLAYING && GetForegroundWindow() == win)); if (s == SEARCH) { item = 15; keyWant = 1.7f; kbShift = false; caret = query.size(); } if (noResult && s != SEARCH && s != FILTER) finderClear(); redraw(); }
static void move(int d) {
    if (games.empty()) return;
    if (state == MENU || state == INGAME || state == OPTIONS) { int c = state == OPTIONS ? (removeAsk ? 2 : 5) : (int)menuItems().size() + 2; item = (item + (d > 0 ? 1 : c - 1)) % c; redraw(); return; }
    if (state != BROWSE && state != DETAILS) return;
    descScroll = 0; if (detFocus == 2 && !hltbOn) detFocus = 1;
    int next = sel;
    if (!loops()) pos = next = std::max(0, std::min((int)games.size() - 1, sel + d));
    else for (int i = 0; i < std::abs(d); i++) {
        pos += d > 0 ? 1 : -1;
        if (wrap(pos) == (int)games.size()) pos += d > 0 ? 1 : -1;
        next = wrap(pos);
    }
    if (next == sel) return;
    oldSel = sel; sel = next; accentTo = accentFor(sel); dir = d > 0 ? 1 : -1; titleT = 0; pop = 0;
    moved = GetTickCount64();
    redraw();
}
static wstring ini() { return data() + L"settings.ini"; }
static void loadSettings() {
    for (auto& o : opts) if (o.v) *o.v = std::max(o.lo, std::min(o.hi, (int)GetPrivateProfileIntW(L"ui", o.key, *o.v, ini().c_str())));
}
static void saveStyle(int i) {
    wstring v = std::to_wstring(styles[i].size) + L"," + std::to_wstring(styles[i].shadow) + L"," + std::to_wstring(styles[i].alpha) + L"," + styles[i].font;
    WritePrivateProfileStringW(L"text", std::to_wstring(i).c_str(), v.c_str(), ini().c_str());
}
static void textChanged(bool element) {      // the sliders mirror the chosen element
    Style& t = styles[tElem];
    if (element) { tSize = t.size; tShadow = t.shadow; tAlpha = t.alpha; }
    else { t.size = tSize; t.shadow = tShadow; t.alpha = tAlpha; saveStyle(tElem); }
}
static void cacheFont(const wstring& name);
static void cycleTextFont(int d);
static void cycleFace(int, int);
static wstring faceName(int);
static void saveCurve(int);
static void adjust(int d) {
    const Opt& o = opts[curOpt()];
    if (!o.v) {
        if (!o.key || !d) return;
        if (o.key[0] == L'f') cycleFont(d);
        else if (o.key[0] == L'q') {
            int c = _wtoi(o.key + 1), at = 0;
            for (int n = 0; n < 5; n++) if (std::equal(presetPts[n], presetPts[n] + 4, curves[c])) at = n;
            at = (at + d + 5) % 5; std::copy(presetPts[at], presetPts[at] + 4, curves[c]); saveCurve(c); redraw();
        } else if (!wcscmp(o.key, L"tfont")) { cycleTextFont(d); styles[tElem].weight = 0; styles[tElem].stretch = 5; styles[tElem].slant = 0; redraw(); }
        else if (!wcscmp(o.key, L"tvar")) { cycleFace(tElem, d); redraw(); }
        return;
    }
    *o.v = std::max(o.lo, std::min(o.hi, *o.v + d * o.step));
    if (o.v == &lsAdd) {                          // adding asks for the program, removing forgets it
        wstring path;
        if (lsAdd) {
            const wchar_t* v_ = L"";
            wchar_t had[MAX_PATH] = L""; GetPrivateProfileStringW(L"lossless", L"path", v_, had, MAX_PATH, ini().c_str());
            path = *had ? wstring(had) : pickFile(L"Choose LosslessScaling.exe", L"Programs\0*.exe\0", L"");
            if (path.empty()) lsAdd = 0;
        }
        WritePrivateProfileStringW(L"lossless", L"path", path.empty() ? nullptr : path.c_str(), ini().c_str());
    }
    if (o.v == &tElem || o.v == &tSize || o.v == &tShadow || o.v == &tAlpha) { textChanged(o.v == &tElem); redraw(); return; }
    WritePrivateProfileStringW(L"ui", o.key, std::to_wstring(*o.v).c_str(), ini().c_str());
    freeArt();                                   // art is decoded at its drawn size
    pos = sel; selX = cam = (float)sel;
    if (!games.empty()) accentTo = accentFor(sel);
    redraw();
}
static void commit() {
    if (state == SETTINGS) {
        wstring key = opts[curOpt()].key; size_t at = key.find(L':');
        WritePrivateProfileStringW(key.substr(0, at).c_str(), key.substr(at + 1).c_str(), draft.c_str(), (data() + L"keys.ini").c_str());
        editing = false; redraw(); return;
    }
    if (state == SCRAPE) { scrapeCommit(); return; }
    if (tab == 3) {
        if (draft.size() == 7 && draft[0] == L'#') { put(sel, L"accent", draft); accentTo = accentFor(sel); readHsv(); }
    } else {
        const Field& f = fields[tabStart() + item];
        put(sel, f.key, draft); games[sel].f[f.col] = draft;
    }
    editing = false; redraw();
}
static wstring folderName(int i) {
    wstring n = games[i].id;
    for (auto& c : n) if (wcschr(L"\\/:*?\"<>|.'", c)) c = L'_';
    return n;
}
static wstring mediaDir(int i) {
    CreateDirectoryW((data() + L"art").c_str(), 0);
    wstring d = data() + L"art\\" + folderName(i);
    CreateDirectoryW(d.c_str(), 0);
    return d;
}
#include "scraper.h"
static void browseImage(const Field& f) {
    wchar_t file[MAX_PATH] = L"";
    OPENFILENAMEW o{sizeof o};
    o.hwndOwner = win; o.lpstrFile = file; o.nMaxFile = MAX_PATH;
    o.lpstrFilter = L"Images\0*.png;*.jpg;*.jpeg;*.webp;*.ico;*.gif;*.bmp\0";
    o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
    hidden = false;
    if (!GetOpenFileNameW(&o)) return;
    mediaDir(sel);
    const wchar_t* ext = wcsrchr(file, L'.');
    wstring rel = L"art\\" + folderName(sel) + L"\\" + std::to_wstring(GetTickCount64()) + L"_" + f.key + (ext ? ext : L"");
    if (!CopyFileW(file, (data() + rel).c_str(), FALSE)) return;
    shrinkImage(data() + rel, f.col);
    put(sel, f.key, rel); games[sel].f[f.col] = rel;
    freeArt(); redraw();                     // reload with the new image
}
static wstring folderSetting() {
    wchar_t v[MAX_PATH]; GetPrivateProfileStringW(L"library", L"folder", L"", v, MAX_PATH, ini().c_str()); return v;
}
static void findExe(const wstring& dir, int depth, wstring& best, ULONGLONG& size) {
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        wstring n = f.cFileName, low = n; CharLowerW(&low[0]);
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (depth && n[0] != L'.') findExe(dir + L"\\" + n, depth - 1, best, size); continue; }
        if (low.size() < 4 || low.compare(low.size() - 4, 4, L".exe")) continue;
        bool tool = false;
        for (auto w : {L"unins", L"setup", L"redist", L"crash", L"vc_", L"dxweb", L"dotnet"}) tool |= low.find(w) != wstring::npos;
        ULONGLONG sz = (ULONGLONG)f.nFileSizeHigh << 32 | f.nFileSizeLow;
        if (!tool && sz > size) { size = sz; best = dir + L"\\" + n; }
    } while (FindNextFileW(h, &f));
    FindClose(h);
}
static void addFolder(const wstring& dir, int depth) {
    wstring exe, prefix = dir + L"\\"; ULONGLONG size = 0;
    for (auto& g : games) if (!_wcsnicmp(g.f[1].c_str(), prefix.c_str(), prefix.size())) return;
    findExe(dir, depth, exe, size);
    if (exe.empty() || isRemoved(dir.substr(dir.find_last_of(L'\\') + 1))) return;
    Game g; g.id = g.f[0] = dir.substr(dir.find_last_of(L'\\') + 1); g.f[1] = exe; g.f[3] = dir; g.f[10] = L"PC (Windows)";
    games.push_back(g);
    int i = (int)games.size() - 1;
    applyFields(i);
    if (games[i].f[7].empty() && games[i].f[4].empty()) queue.push_back(i);
    measureSize(i);
}
static wstring listFile(const wchar_t* name) { return data() + name; }
static ULONGLONG folderBytes(const wstring& dir, int depth) {
    WIN32_FIND_DATAW f; ULONGLONG total = 0;
    HANDLE h = FindFirstFileExW((dir + L"\\*").c_str(), FindExInfoBasic, &f, FindExSearchNameMatch, 0, FIND_FIRST_EX_LARGE_FETCH);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (f.cFileName[0] == L'.' || (f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) continue;
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (depth) total += folderBytes(dir + L"\\" + f.cFileName, depth - 1); }
        else total += (ULONGLONG)f.nFileSizeHigh << 32 | f.nFileSizeLow;
    } while (FindNextFileW(h, &f));
    FindClose(h); return total;
}
static void measureSize(int i) {
    const wstring dir = games[i].f[3], id = games[i].id;
    if (dir.size() < 4 || !games[i].f[17].empty()) return;          // never a whole drive, never twice
    std::thread([=, to = win] {
        SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN);
        const ULONGLONG n = folderBytes(dir, 8);
        wchar_t text_[32]; swprintf(text_, 32, L"%.1f GB", n / 1073741824.0);
        auto* fn = new std::function<void()>([id, v = wstring(text_)] {
            for (int k = 0; k < (int)games.size(); k++) if (games[k].id == id) { games[k].f[17] = v; put(k, L"size", v); redraw(); }
        });
        if (!PostMessageW(to, WM_APP + 2, 0, (LPARAM)fn)) delete fn;
    }).detach();
}
static int addExe(const wstring& exe, bool keep) {
    for (int i = 0; i < (int)games.size(); i++) if (!_wcsicmp(games[i].f[1].c_str(), exe.c_str())) return i;
    size_t slash = exe.find_last_of(L'\\');
    wstring name = exe.substr(slash + 1); name = name.substr(0, name.find_last_of(L'.'));
    wstring id = name;
    for (int n = 2; std::any_of(games.begin(), games.end(), [&](const Game& g) { return g.id == id; }); n++) id = name + L" (" + std::to_wstring(n) + L")";
    Game g; g.id = id; g.f[0] = name; g.f[1] = exe; g.f[3] = exe.substr(0, slash); g.f[10] = L"PC (Windows)";
    games.push_back(g);
    int i = (int)games.size() - 1;
    applyFields(i);
    if (keep) {
        measureSize(i);
        WritePrivateProfileStringW(L"removed", id.c_str(), 0, listFile(L"removed.ini").c_str());
        WritePrivateProfileStringW(L"added", id.c_str(), exe.c_str(), listFile(L"added.ini").c_str());
    }
    return i;
}
static bool isRemoved(const wstring& id) { return GetPrivateProfileIntW(L"removed", id.c_str(), 0, listFile(L"removed.ini").c_str()) != 0; }
static void loadAdded() {
    static wchar_t all[32768];
    GetPrivateProfileSectionW(L"added", all, 32768, listFile(L"added.ini").c_str());
    for (wchar_t* p = all; *p; p += wcslen(p) + 1)
        if (wchar_t* eq = wcschr(p, L'=')) addExe(eq + 1, false);
    games.erase(std::remove_if(games.begin(), games.end(), [](const Game& g) { return isRemoved(g.id); }), games.end());
}
static void openNew(const wstring& exe) {
    sel = pos = addExe(exe, true); selX = cam = (float)sel; sortLibrary();
    freeArt(); accentTo = accentFor(sel); tab = 0; grab = editing = false; go(EDIT);
}
static void addDialog() {
    wchar_t file[MAX_PATH] = L"";
    OPENFILENAMEW o{sizeof o};
    o.hwndOwner = win; o.lpstrFile = file; o.nMaxFile = MAX_PATH; o.lpstrFilter = L"Programs\0*.exe\0";
    o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR; hidden = false;
    if (GetOpenFileNameW(&o)) openNew(file);
}
static void removeGame() {
    if (autoBusy) { MessageBeep(MB_ICONWARNING); return; }
    WritePrivateProfileStringW(L"removed", games[sel].id.c_str(), L"1", listFile(L"removed.ini").c_str());
    WritePrivateProfileStringW(L"added", games[sel].id.c_str(), 0, listFile(L"added.ini").c_str());
    games.erase(games.begin() + sel); queue.clear(); found.clear(); freeArt(); playing = -1; ++scrapeGen;
    sel = pos = std::max(0, std::min(sel, (int)games.size() - 1)); selX = cam = (float)sel;
}
static void listExes(const wstring& dir, int depth) {
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        wstring n = f.cFileName, full = dir + L"\\" + n;
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (depth && n[0] != L'.') listExes(full, depth - 1); }
        else if (n.size() > 4 && !_wcsicmp(n.c_str() + n.size() - 4, L".exe") && exes.size() < 12) exes.push_back(full);
    } while (FindNextFileW(h, &f));
    FindClose(h);
}
static void openExeList() {
    wstring dir = games[sel].f[3];
    if (dir.empty()) dir = games[sel].f[1].substr(0, games[sel].f[1].find_last_of(L'\\'));
    exes.clear(); listExes(dir, 2);
    if (exes.empty()) MessageBeep(MB_ICONWARNING); else exePick = 0;
    redraw();
}
static void scanFolder() {
    wstring root = folderSetting();
    if (root.empty()) return;
    if (root.back() == L'\\') root.pop_back();
    wstring own; ULONGLONG size = 0; findExe(root, 0, own, size);
    if (!own.empty()) addFolder(root, 2);          // the folder itself is one game
    else {
        WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((root + L"\\*").c_str(), &f);
        if (h == INVALID_HANDLE_VALUE) return;
        do if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && f.cFileName[0] != L'.') addFolder(root + L"\\" + f.cFileName, 2);
        while (FindNextFileW(h, &f));
        FindClose(h);
    }
    redraw();
}
static void chooseFolder() {
    BROWSEINFOW b{}; b.hwndOwner = win; b.lpszTitle = L"Games folder"; b.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    hidden = false;
    PIDLIST_ABSOLUTE p = SHBrowseForFolderW(&b);
    wchar_t path[MAX_PATH];
    if (p && SHGetPathFromIDListW(p, path)) { WritePrivateProfileStringW(L"library", L"folder", path, ini().c_str()); scanFolder(); sortLibrary(); }
    CoTaskMemFree(p); redraw();
}
static void pasteUrl(const Field& f) {
    wstring url;
    if (OpenClipboard(win)) {
        if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) if (auto p = (const wchar_t*)GlobalLock(h)) { url = p; GlobalUnlock(h); }
        CloseClipboard();
    }
    if (url.compare(0, 8, L"https://")) { MessageBeep(MB_ICONWARNING); return; }
    wstring low = url; CharLowerW(&low[0]);
    const wchar_t* ext = low.find(L".png") != wstring::npos ? L".png" : low.find(L".webp") != wstring::npos ? L".webp" : L".jpg";
    mediaDir(sel);
    wstring rel = L"art\\" + folderName(sel) + L"\\" + std::to_wstring(GetTickCount64()) + L"_" + f.key + ext;
    if (!save(url, data() + rel)) { MessageBeep(MB_ICONWARNING); return; }
    shrinkImage(data() + rel, f.col); put(sel, f.key, rel); games[sel].f[f.col] = rel; freeArt();
}
static wstring keySaved(const wchar_t* k) {
    wstring key = k; size_t at = key.find(L':');
    wchar_t v[256]; GetPrivateProfileStringW(key.substr(0, at).c_str(), key.substr(at + 1).c_str(), L"", v, 256, (data() + L"keys.ini").c_str());
    return *v ? L"saved" : L"not set";
}
static void saveCurve(int i) {
    wchar_t v[64]; wsprintfW(v, L"%d,%d,%d,%d", curves[i][0], curves[i][1], curves[i][2], curves[i][3]);
    WritePrivateProfileStringW(L"curve", curveNames[i], v, ini().c_str());
}
static void moveCurve(int dx, int dy) {
    int* c = curves[editCurve] + point * 2;
    c[0] = std::max(0, std::min(100, c[0] + dx)); c[1] = std::max(-60, std::min(160, c[1] + dy));
    saveCurve(editCurve); redraw();
}
static void presetCurve() {
    static int n; n = (n + 1) % 5;
    std::copy(presetPts[n], presetPts[n] + 4, curves[editCurve]); saveCurve(editCurve); redraw();
}
static void applyFont(int i) {
    fontAt = i; useFont(i ? here() + L"fonts\\" + fontList[i] : L"");
}
static void loadFont() {
    wchar_t v[MAX_PATH]; GetPrivateProfileStringW(L"ui", L"font", L"", v, MAX_PATH, ini().c_str());
    listFonts();
    for (int i = 1; i < (int)fontList.size(); i++) if (fontList[i] == v) applyFont(i);
}
static void cycleFont(int d) {
    listFonts();                              // picks up fonts added while running
    applyFont(((fontAt + d) % (int)fontList.size() + (int)fontList.size()) % (int)fontList.size());
    WritePrivateProfileStringW(L"ui", L"font", fontAt ? fontList[fontAt].c_str() : L"", ini().c_str());
    redraw();
}
static void cacheFont(const wstring& name) {
    if (name.empty() || fontCache.count(name)) return;
    wstring keep = fontName; IDWriteFontCollection* keepSet = fontSet;
    useFont(here() + L"fonts\\" + name);
    if (fontSet) fontCache[name] = {fontName, fontSet};
    fontName = keep; fontSet = keepSet;
}
static void cycleTextFont(int d) {
    listFonts();
    int n = (int)fontList.size(), at = 0;
    for (int i = 1; i < n; i++) if (fontList[i] == styles[tElem].font) at = i;
    at = (at + d + n) % n;
    styles[tElem].font = at ? fontList[at] : L""; cacheFont(styles[tElem].font); saveStyle(tElem);
}
static void loadStyles() {
    for (int i = 0; i < 11; i++) {
        wchar_t v[300]; GetPrivateProfileStringW(L"text", std::to_wstring(i).c_str(), L"100,0,70,", v, 300, ini().c_str());
        Style& t = styles[i]; wchar_t name[260] = L"";
        swscanf(v, L"%d,%d,%d,%259[^\n]", &t.size, &t.shadow, &t.alpha, name); t.font = name; cacheFont(t.font);
    }
    for (int i = 0; i < 11; i++) {
        wchar_t v[64]; GetPrivateProfileStringW(L"variant", std::to_wstring(i).c_str(), L"0,5,0", v, 64, ini().c_str());
        swscanf(v, L"%d,%d,%d", &styles[i].weight, &styles[i].stretch, &styles[i].slant);
    }
    textChanged(true);
}
struct Face { int weight, stretch, slant; wstring name; };
static std::vector<Face> faces(int element) {       // every variant the family really has
    std::vector<Face> out = {{0, 5, 0, L"Default"}};
    const wchar_t* name; IDWriteFontCollection* set; famFont(element, name, set);
    IDWriteFontCollection* sys = 0; if (!set) { dw->GetSystemFontCollection(&sys); set = sys; }
    UINT32 at = 0; BOOL has = FALSE; IDWriteFontFamily* f = 0;
    if (set && SUCCEEDED(set->FindFamilyName(name, &at, &has)) && has && SUCCEEDED(set->GetFontFamily(at, &f)))
        for (UINT32 i = 0; i < f->GetFontCount(); i++) {
            IDWriteFont* one = 0; IDWriteLocalizedStrings* n = 0; wchar_t w[64] = L"";
            if (FAILED(f->GetFont(i, &one))) continue;
            if (one->GetSimulations() == DWRITE_FONT_SIMULATIONS_NONE && SUCCEEDED(one->GetFaceNames(&n))) {
                n->GetString(0, w, 64);
                out.push_back({one->GetWeight(), one->GetStretch(), one->GetStyle(), w});
            }
            drop(n); drop(one);
        }
    drop(f); drop(sys); return out;
}
static wstring faceName(int e) {
    for (auto& f : faces(e)) if (f.weight == styles[e].weight && f.stretch == styles[e].stretch && f.slant == styles[e].slant) return f.name;
    return L"Default";
}
static void cycleFace(int e, int d) {
    auto list = faces(e); int at = 0;
    for (int i = 0; i < (int)list.size(); i++) if (list[i].weight == styles[e].weight && list[i].stretch == styles[e].stretch && list[i].slant == styles[e].slant) at = i;
    const Face& f = list[(at + d + list.size()) % list.size()];
    styles[e].weight = f.weight; styles[e].stretch = f.stretch; styles[e].slant = f.slant;
    wchar_t v[64]; wsprintfW(v, L"%d,%d,%d", f.weight, f.stretch, f.slant);
    WritePrivateProfileStringW(L"variant", std::to_wstring(e).c_str(), v, ini().c_str());
}
static void resetTab() {
    for (const Group* g : tabGroups()) for (auto& r : groupRows(*g)) {
        const Opt& o = opts[r.opt];
        if (o.v) { *o.v = defaults[r.opt]; WritePrivateProfileStringW(L"ui", o.key, std::to_wstring(*o.v).c_str(), ini().c_str()); }
    }
    if (stab == 1) { for (int i = 0; i < 11; i++) { styles[i] = Style(); saveStyle(i); } textChanged(true); }
    if (stab == 3) resetAnimations();
    freeArt(); redraw();
}
static void resetAnimations() {
    scMode = bgStyle = lgStyle = 0; scMs = 250; imgMs = 220; bgMs = 450; lgMs = 250; mnMs = 140; cdMs = chMs = 300; ldMs = lhMs = 280; coverD = coverH = 0; cardIn = cardOut = 0; cardInMs = cardOutMs = 300;
    for (auto& o : opts) if (o.tab == 6 && o.v) WritePrivateProfileStringW(L"ui", o.key, std::to_wstring(*o.v).c_str(), ini().c_str());
    std::copy(&defCurves[0][0], &defCurves[0][0] + 52, &curves[0][0]);
    for (int i = 0; i < 13; i++) saveCurve(i);
    redraw();
}
static void setTab(int d) { if (editCurve >= 0) { point = !point; redraw(); return; } if (editing) return;
    if (state == TASKS) { taskPage(d); return; }
    if (state == SEARCH) { moveCaret(d); return; }
    if (state == SWITCH) { switchNav(d, 0); return; }
    if (state == SETTINGS) { stab = (stab + d + 5) % 5; item = 0; aSel = 0; inRight = 0; slideSel = false; redraw(); return; }
    if (state != EDIT || editing || popup >= 0) return; tab = (tab + d + 4) % 4; item = 0; grab = false; if (tab == 3) readHsv(); redraw(); }
static void nudge(int d) {
    const Opt& o = opts[curOpt()];
    if (o.v) { *o.v = std::max(o.lo, std::min(o.hi, *o.v + d)); adjust(0); }
}
static bool themeNav(int dx, int dy);
static void nav(int dx, int dy) {
    if (state == SWITCH) { switchNav(dx, dy); return; }
    if (state == TASKS) { taskNav(dx, dy); return; }
    if (state == EMU) { const int n = (int)emus.size() + 4; item = (item + dy + n) % n; redraw(); return; }
    if (themeNav(dx, dy)) return;
    if (picking) { const int n = (int)genres.size(); pickAt = (pickAt + dx + dy * 3 + n) % n; redraw(); return; }
    if ((state == MENU || state == INGAME) && dy) {
        const int nm = (int)menuItems().size();
        if (item < nm) item = (item + dy + nm) % nm; else item = mediaTitle.empty() ? nm + 1 : nm + (dy > 0);
        redraw(); return;
    }
    if ((state == MENU || state == INGAME) && dx < 0 && item == (int)menuItems().size() + 1 && mediaTitle.empty()) { item = 0; redraw(); return; }
    if (state == SEARCH || state == FILTER) { finderNav(dx, dy); return; }
    if ((state == MENU || state == INGAME) && dx) {
        const int nm = (int)menuItems().size();
        if (item < nm) { if (dx > 0 && !(state == INGAME && overlayPlayer == 2)) { item = mediaTitle.empty() ? nm + 1 : nm; mbtn = 2; } }
        else if (item == nm + 1 && mediaTitle.empty() && dx < 0 && volume(0) <= 0) item = 0;
        else if (item == nm + 1) volume(dx * .05f);
        else if (mbtn + dx < 0) item = 0; else mbtn = std::min(4, mbtn + dx);
        redraw(); return;
    }
    if (state == UPDATE) {
        int total = pickGames ? (int)games.size() : 9;
        if (dy) item = (item + dy + total) % total; else if (!pickGames && item == 7) upScope = (upScope + dx + 4) % 4;
        redraw(); return;
    }
    if (editCurve >= 0) { moveCurve(dx * 4, -dy * 4); return; }
    if (state == BROWSE) {
        if (dy) { zone = dy < 0 ? 0 : -1; redraw(); return; }
        if (zone >= 0) { zone = std::max(0, std::min(3, zone + dx)); redraw(); return; }
    }
    if (state == SETTINGS && editing) return;
    if (state == SETTINGS && editCurve < 0) {
        if (!inRight) {
            if (dy) aSel = (aSel + dy + (int)tabGroups().size()) % (int)tabGroups().size(); else if (dx > 0) { inRight = 1; item = 0; }
        } else if (slideSel) { if (dx) nudge(dx); }
        else if (dy) item = (item + dy + rowCount()) % rowCount();
        else adjust(dx);
        redraw(); return;
    }
    if (state == DETAILS) {
        // Down goes from the buttons to the cards, left and right pick a card, up returns. The right stick scrolls.
        if (!detFocus) { if (dx) item = std::max(0, std::min(3, item + dx)); else if (dy > 0) detFocus = 1; }
        else if (dy < 0) detFocus = 0;
        else if (dx) detFocus = dx > 0 && hltbOn ? 2 : 1;
        redraw(); return;
    }
    if (state == EDIT && exePick >= 0) { exePick = (exePick + (dy ? dy : dx) + (int)exes.size()) % (int)exes.size(); redraw(); return; }
    if (state == EDIT && tab == 1 && item == 0 && dx > 0 && !editing) { openExeList(); return; }
    if (state == SCRAPE) { scrapeNav(dx, dy); return; }
    if (state == EDIT) {
        if (editing) return;
        if (grab) {
            if (item == 0) { sv = std::max(0.f, std::min(1.f, sv + dx * .03f)); val = std::max(0.f, std::min(1.f, val - dy * .03f)); }
            else hue = std::max(0.f, std::min(.999f, hue + (dx + dy) * .015f));
            pick();
        } else if (tab == 3 && item == 4 && dx) {
            put(sel, L"source", std::to_wstring((_wtoi(get(sel, L"source", L"0").c_str()) + dx + 3) % 3));
            put(sel, L"accent", L"0"); accentTo = accentFor(sel); readHsv();
        } else if (popup >= 0) popup = (popup + (dy ? dy : dx) + 6) % 6;
        else item = (item + (tab == 2 ? dx + dy * 3 : dy ? dy : dx) + tabSize() * 3) % tabSize();
        redraw();
    }
    else if (state != SETTINGS) move(dx ? dx : dy);
    else if (dy) { item = (item + dy + optCount()) % optCount(); redraw(); }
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
    appRunning = games[sel].f[24] == L"1";   // BETA-GPU
    go(LAUNCHING);
    launched = GetTickCount64(); seen = 0;
    UpdateWindow(win);
    if (!ShellExecuteExW(&s)) { MessageBeep(MB_ICONWARNING); go(BROWSE); return; }
    running = s.hProcess;
    if (games[sel].f[7].empty() && games[sel].f[4].empty()) queue.push_back(sel);
    record(sel, 0); playing = sel; playStart = unixNow();
}
static void startUpdate() {
    for (int i = 0; i < (int)games.size(); i++) {
        const Game& g = games[i];
        bool use = upScope == 0 || (upScope == 1 && (g.f[4].empty() || g.f[5].empty() || g.f[20].empty())) || (upScope == 2 && i == sel) || (upScope == 3 && i < (int)marked.size() && marked[i]);
        if (use && upMask) queue.push_back(i | upMask << 20);
    }
    go(BROWSE);
}
static void resetAnimations();
static void adjust(int);
static void back();
static void confirm() {
    if ((state == MENU || state == INGAME) && menuTheme == 7) {
        const int n = (int)menuItems().size();
        if (item == n + 2) { nextOutput(); redraw(); return; }
        if (item == n + 3) { lsPress(); return; }
    }
    if (state == SWITCH) { switchPick(); return; }
    if (state == TASKS) { endTask(); return; }
    if (state == EMU) { if (item >= (int)emus.size()) addEmu(item - (int)emus.size()); return; }
    if (picking) {
        wstring& v = games[sel].f[11]; wstring all = L", " + v + L",", key = L", " + genres[pickAt] + L",";
        const size_t at = all.find(key);
        if (v.empty()) v = genres[pickAt];
        else if (at == wstring::npos) v += L", " + genres[pickAt];
        else { all.erase(at, key.size() - 1); v = all.size() > 3 ? all.substr(2, all.size() - 3) : L""; }
        put(sel, L"genres", v); redraw(); return;
    }
    if (state == SEARCH) {
        pressKey(item);
        return;
    }
    if (state == FILTER) { if (item == 3) finderClear(); else finderNav(1, 0); return; }
    if (state == MENU || state == INGAME) {
        const auto items = menuItems(); const int nm = (int)items.size();
        if (item < nm) menuAct(items[item].act);
        else if (item == nm) { if (mbtn == 0 || mbtn == 4) mediaSeek(mbtn ? 10 : -10); else mediaCommand(mbtn == 1 ? "prev" : mbtn == 2 ? "play" : "next"); }
        return;
    }
    if (state == UPDATE) {
        if (pickGames) marked[item] = !marked[item];
        else if (item < 7) upMask ^= 1 << item;
        else if (item == 7 && upScope == 3) { marked.resize(games.size()); pickGames = 1; item = 0; }
        else if (item == 8) startUpdate();
        redraw(); return;
    }
    if (state == DETAILS && detFocus) { if (detFocus == 2) hltbNext(); return; }
    if (state == DETAILS) { if (item == 0) play(); else if (item == 1) go(OPTIONS); else go(item == 2 ? SEARCH : FILTER); return; }
    if (state == SETTINGS) { const Opt& o = opts[curOpt()];
        if (!inRight) { inRight = 1; item = 0; redraw(); }
        else if (o.v && !o.names) { slideSel = !slideSel; typed.clear(); redraw(); }
        else if (o.v) { *o.v = *o.v >= o.hi ? o.lo : *o.v + 1; adjust(0); }
        else if (o.key && (o.key[0] == L'q' || !wcscmp(o.key, L"tfont") || !wcscmp(o.key, L"tvar"))) adjust(1);
        else if (!o.v && o.key && o.key[0] == L'f') cycleFont(1);
        else if (!o.v && o.key && o.key[0] == L'y') { for (int i = 0; i < (int)games.size(); i++) setStatus(i, L"Plan to Play"); typed = L"done"; redraw(); }
        else if (!o.v && o.key && o.key[0] == L'c') { editCurve = _wtoi(o.key + 1); point = 0; redraw(); }
        else if (editing) commit(); else if (!o.v && o.key) { draft = L""; editing = true; redraw(); } else if (!o.v) chooseFolder();
        return; }
    if (state == SCRAPE) { scrapeConfirm(); return; }
    if (games.empty()) return;
    if (state == BROWSE && zone == 0) play();
    else if (state == BROWSE && zone == 1) go(OPTIONS);
    else if (state == BROWSE && zone > 1) go(zone == 2 ? SEARCH : FILTER);
    else if (state == BROWSE) go(DETAILS);
    else if (state == DETAILS && !detFocus) play();
    else if (state == OPTIONS) {
        if (removeAsk) { bool yes = item == 1; removeAsk = false; if (yes) removeGame(); go(BROWSE); }
        else if (item == 3) { removeAsk = true; item = 0; redraw(); }
        else if (item == 0) play(); else if (item == 1) go(DETAILS); else if (item == 2) { tab = 0; grab = false; go(EDIT); } else go(BROWSE);
    }
    else if (state == EDIT) {
        if (exePick >= 0) { games[sel].f[1] = exes[exePick]; put(sel, L"path", exes[exePick]); exePick = -1; redraw(); }
        else if (editing) commit();
        else if (tab == 3) {
            if (item < 2) grab = !grab;
            else if (item == 2) { draft = L"#"; editing = true; }
            else if (item == 3) { put(sel, L"accent", L"0"); accentTo = accentFor(sel); readHsv(); }
            redraw();
        } else if (tab == 2) {
            if (popup >= 0) {
                int choice = popup; popup = -1;
                const int sec[] = {2, 1, 1, 3, 4}, fil[] = {0, 1, 2, 0, 0};
                if (choice < 3) { srcArt = choice; section = sec[item]; filter = fil[item]; scrape(); }
                else if (choice == 3) ShellExecuteW(0, L"open", (L"https://www.google.com/search?tbm=isch&q=" + urlText(games[sel].f[0] + L" " + fields[tabStart() + item].label)).c_str(), 0, 0, SW_SHOWNORMAL);
                else if (choice == 4) browseImage(fields[tabStart() + item]);
                else pasteUrl(fields[tabStart() + item]);
                redraw();
            }
            else if (item < 5) { popup = 0; redraw(); }
            else ShellExecuteW(0, L"open", mediaDir(sel).c_str(), 0, 0, SW_SHOWNORMAL);
        }
        else if (fields[tabStart() + item].col == 24) {                 // checkbox
            games[sel].f[24] = games[sel].f[24] == L"1" ? L"" : L"1"; put(sel, L"app", games[sel].f[24]); redraw();
        }
        else if (fields[tabStart() + item].col == 16) {
            int at = 0; for (int i = 0; i < 7; i++) if (games[sel].f[16] == statusNames[i]) at = i;
            setStatus(sel, statusNames[(at + 1) % 7]); redraw();
        }
        else if (fields[tabStart() + item].col == 11) {
            genres = {L"Action", L"Adventure", L"Arcade", L"Card", L"Fighting", L"Horror", L"Indie", L"Music", L"Platformer", L"Puzzle", L"Racing", L"RPG", L"Shooter", L"Simulation", L"Sports", L"Strategy"};
            for (auto& g : games) { std::wstringstream in(g.f[11]); wstring w; while (std::getline(in, w, L',')) {
                if (!w.empty() && w[0] == L' ') w.erase(0, 1);
                if (!w.empty() && genres.size() < 36 && std::find(genres.begin(), genres.end(), w) == genres.end()) genres.push_back(w); } }
            picking = true; pickAt = 0; redraw();
        }
        else { draft = games[sel].f[fields[tabStart() + item].col]; editing = true; redraw(); }
    }
    
}
static void back() { if (lsPending) { lsPending = false; redraw(); } else if (state == MENU && libMenu) menuAct(14); else if (state == SWITCH) toOverlay(11); else if (state == TASKS) { if (!killPids.empty()) { killPids.clear(); redraw(); } else toOverlay(12); } else if (state == EMU) go(MENU); else if (picking) { picking = false; redraw(); } else if (state == INGAME) dismissOverlay(); else if ((state == SEARCH || state == FILTER) && (noResult || games.empty())) { finderClear(); go(BROWSE); } else if (slideSel) { slideSel = false; redraw(); } else if (state == SETTINGS && inRight && editCurve < 0 && !editing) { inRight = 0; redraw(); } else if (state == UPDATE) { if (pickGames) { pickGames = 0; item = 7; redraw(); } else go(MENU); } else if (editCurve >= 0) { editCurve = -1; redraw(); } else if (full) { full = false; redraw(); } else if (exePick >= 0) { exePick = -1; redraw(); } else if (popup >= 0) { popup = -1; redraw(); } else if (editing) { editing = false; redraw(); } else if (grab) { grab = false; redraw(); } else if (state == SCRAPE) { ++scrapeGen; go(EDIT); } else if (state == EDIT) go(OPTIONS); else if (state == SETTINGS) go(MENU); else if (state != BROWSE) go(BROWSE); else if (filtering()) { finderClear(); redraw(); } }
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
        gameWnd = big ? f : GetForegroundWindow();
        if (hideMouse) SetCursorPos(GetSystemMetrics(SM_CXSCREEN) - 1, GetSystemMetrics(SM_CYSCREEN) - 1);
        state = PLAYING; onTop(false); ShowWindow(win, SW_MINIMIZE); freeArt();
        SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
    } else if (now - launched > 90000) go(BROWSE);
}
typedef DWORD(WINAPI* PadFn)(DWORD, XINPUT_STATE*);
static PadFn getPad = XInputGetState;
static ULONGLONG now_() { return GetTickCount64(); }
static void poll() {
    lsTick();
    if (hltbOn && !games.empty() && !IsIconic(win) && ((state == DETAILS && trans >= 1) || (state == BROWSE && showTime && GetTickCount64() - moved > 600))) hltbWant(sel);   // waits for scrolling to stop
    if (state != SWITCH && !wins.empty()) clearWins();
    if (state != TASKS && (task.processes || taskFresh)) closeTasks();
    if (state == TASKS && taskFresh) takeSample();
    if (state == SWITCH && GetTickCount64() - winsAt > 500) listWindows();
    if (running && WaitForSingleObject(running, 0) == WAIT_OBJECT_0) {
        CloseHandle(running); running = 0;
        // A starter that exits at once is not the game closing.
        if (state == PLAYING || inOverlay()) { if (playing >= 0) record(playing, unixNow() - playStart); playing = -1; show(); }
    }
    if (!queue.empty() && !autoBusy) { int q = queue.front() & 0xfffff, mask = queue.front() >> 20; queue.erase(queue.begin());
        if (q < (int)games.size()) autoDownload(q, games[q].f[0], mask ? mask : 127); }
    if (accent != accentTo) {
        UINT32 out = 0;
        for (int sh = 16; sh >= 0; sh -= 8) { int a_ = accent >> sh & 255, b_ = accentTo >> sh & 255, d = (b_ - a_) / 5; if (!d && b_ != a_) d = b_ > a_ ? 1 : -1; out |= (UINT32)(a_ + d) << sh; }
        accent = out; uiAnim = true;
    }
    { static ULONGLONG drift; if (bgZoom && (state == BROWSE || state == DETAILS || state == SEARCH || state == FILTER) && !IsIconic(win) && GetForegroundWindow() == win && GetTickCount64() - drift > 40) { drift = GetTickCount64(); redraw(); } }
    { static ULONGLONG raise; if (inOverlay() && GetTickCount64() - raise > 400) { raise = GetTickCount64(); onTop(true); } }
    if (needScroll && (state == MENU || state == INGAME)) InvalidateRect(win, &scrollRect, FALSE);
    if (playerAnim) {
        playerAnim = false; animating = true; RECT rc_; GetClientRect(win, &rc_);
        RECT corner_{rc_.right - rc_.bottom * 700 / 1080, 0, rc_.right, rc_.bottom * 3 / 5}; InvalidateRect(win, &corner_, FALSE);
    }
    if (uiAnim) { uiAnim = false; animating = true; redraw(); }
    {
        static ULONGLONG last_; ULONGLONG t_ = GetTickCount64(); float dt_ = (float)std::min<ULONGLONG>(50, t_ - last_); last_ = t_;
        const bool det = state == DETAILS;
        const float want = det ? 1.f : 0.f;
        auto run = [&](float& p, int ms) {
            if (p == want) return;
            p = !ms ? want : det ? std::min(1.f, p + dt_ / ms) : std::max(0.f, p - dt_ / ms);
            animating = true; redraw();
        };
        if (state == DETAILS || state == BROWSE || state == SEARCH || state == FILTER) { run(trans, det ? ldMs : lhMs); run(transC, det ? cdMs : chMs); run(transD, det ? cardInMs : cardOutMs); }
    }
    mediaUpdate((state == MENU || (state == INGAME && overlayPlayer != 2)) && page >= 1);     // start it after the slide
        if (state == LAUNCHING) { watchLaunch(); redraw(); }
    {
        static bool was; static ULONGLONG at; bool now_b = false;
        static int skip[4];                    // empty controller slots are costly to query
        for (DWORD i = 0; i < 4; i++) {
            if (skip[i]) { skip[i]--; continue; }
            struct { XINPUT_STATE x; DWORD spare; } p{};
            if (getPad(i, &p.x)) skip[i] = 8; else if (p.x.Gamepad.wButtons & 0x0400) now_b = true;
        }
        const bool press = now_b && !was && GetTickCount64() - at > 350; was = now_b;
        if (press && state != LAUNCHING && !editing) {
            at = GetTickCount64();
            if (inOverlay()) dismissOverlay();
            else if (state == PLAYING || IsIconic(win) || GetForegroundWindow() != win) openOverlay();
            else go(state == MENU ? BROWSE : MENU);
            return;
        }
        if (state == PLAYING) return;
    }
    if (IsIconic(win)) return;
    if (!games.empty()) {
        RECT rc; GetClientRect(win, &rc);
        if (!loops() && !games.empty()) pos = sel;       // the list may have become too short to loop
        float k = rc.bottom / 1080.f, W = rc.right / k, c = camTarget(W), x = (float)pos;
        if (rt && !busy && state == EDIT && tab == 2)
            for (int i = 0; i < 5; i++) {
                int key = (i + 3) * 100000 + sel; const wstring& p = games[sel].f[fields[tabStart() + i].col];
                if (!covers.count(key) && !p.empty()) { request(key, p, 480, 0); break; }
            }
        if (rt && !busy && state == SCRAPE)
            for (int i = 0; i < 8 && pageAt + i < (int)arts.size(); i++)
                if (!covers.count(900000 + pageAt + i) && !arts[pageAt + i].file.empty()) { request(900000 + pageAt + i, arts[pageAt + i].file, 420, 0); break; }
        if (rt && !busy && !inOverlay()) {
            if (bgFor != sel && GetTickCount64() - moved > 220) { bgFor = sel; request(-1 - sel, games[sel].f[5], (UINT)(rc.right * (bgZoom ? 1.15f : 1)), (UINT)(rc.bottom * (bgZoom ? 1.15f : 1))); }
            else if ([&] {
                for (int o : {0, 1, -1, 2, -2}) {
                    int i = loops() ? wrap(sel + o) : sel + o;
                    if (!showLogo || i < 0 || i >= (int)games.size() || covers.count(200000 + i) || games[i].f[20].empty()) continue;
                    request(200000 + i, games[i].f[20], (UINT)(560 * k), 0);
                    return true;
                }
                return false; }()) {}
            else if ([&] {
                if (!horizontal) return false;
                float cw = (W - marL - marR + spacing) / columns - spacing;
                for (int o : {0, 1, -1, 2, -2}) {
                    int i = loops() ? wrap(sel + o) : sel + o;
                    if (i < 0 || i >= (int)games.size() || covers.count(100000 + i)) continue;
                    request(100000 + i, games[i].f[19].empty() ? games[i].f[5] : games[i].f[19], (UINT)(cw * tallRatio[tallAR] * wideRatio[wideAR] * k + 2), 0);
                    return true;
                }
                return false; }()) {}
            else if ((state == DETAILS || (state == BROWSE && showLogo)) && !covers.count(200000 + sel) && !games[sel].f[20].empty()) request(200000 + sel, games[sel].f[20], (UINT)(560 * k), 0);
            else for (int o = 0; o <= 2 * columns + 8; o++) {  // visible first, then neighbours
                int m = columns + 2, i = (int)c + (o < m ? o : o % 2 ? (o - m + 1) / 2 + m - 1 : -(o - m + 2) / 2);
                if (loops()) i = wrap(i);
                if (i >= 0 && i < (int)games.size() && !covers.count(i)) {
                    float cw = (W - marL - marR + spacing) / columns - spacing;
                    request(i, games[i].f[4], (UINT)(cw * k), 0); break;
                }
            }
        }
        for (auto i = covers.begin(); i != covers.end();) {
            int d = std::abs(i->first % 100000 - sel);
            if (loops()) d = std::min(d, slots() - d);
            if (i->first < 800000 && d > 2 * columns + 8) { drop(i->second); i = covers.erase(i); }
            else ++i;
        }
        ULONGLONG now = GetTickCount64();
        float dt = std::min(50.f, (float)(now - tick)); tick = now;
        bool row = std::abs(c - cam) > .003f || std::abs(x - selX) > .003f || titleT < 1;
        bool whole = fade < 1 || page < 1;
        if (GetTickCount64() - wideAt < 200) row = true;
        animating = row || whole || ((state == BROWSE || state == DETAILS || state == SEARCH || state == FILTER) && (trans != (state == DETAILS ? 1.f : 0.f) || transC != (state == DETAILS ? 1.f : 0.f) || transD != (state == DETAILS ? 1.f : 0.f)));
        if (!scMode) {
            float a = scMs ? 1 - std::exp(-dt / (scMs * .22f)) : 1;    // 250 ms = the original feel
            selX = std::abs(x - selX) > .003f ? selX + (x - selX) * a : x;
            cam = std::abs(c - cam) > .003f ? cam + (c - cam) * a : c;
            selTo = x; camTo = c; selP = camP = 1;
        } else {
            if (x != selTo || c != camTo) { selFrom = selX; camFrom = cam; selTo = x; camTo = c; selP = camP = 0; }
            selP = camP = scMs ? std::min(1.f, selP + dt / scMs) : 1;
            selX = selFrom + (selTo - selFrom) * ease(0, selP);
            cam = camFrom + (camTo - camFrom) * ease(0, camP);
        }
        titleT = lgMs ? std::min(1.f, titleT + dt / lgMs) : 1;
        if (pos != wCur) { wOld = wCur; wCur = pos; gp = sp = ip = 0; }
        if (gp < 1 || sp < 1 || ip < 1) row = animating = true;
        ip = imgMs ? std::min(1.f, ip + dt / imgMs) : 1;
        gp = growMs ? std::min(1.f, gp + dt / growMs) : 1;
        sp = shrinkMs ? std::min(1.f, sp + dt / shrinkMs) : 1;
        titleT = lgMs ? std::min(1.f, titleT + dt / lgMs) : 1;
        if (whole && now - fullAt >= ((state == MENU || state == INGAME) && fade >= 1 ? 0u : 30u)) {
            float step = (float)std::min<ULONGLONG>(50, now - fullAt); fullAt = now;
            const bool panelOnly = !menuTheme && (state == MENU || state == INGAME) && fade >= 1 && page < 1;
            fade = bgMs ? std::min(1.f, fade + step / bgMs) : 1; page = mnMs ? std::min(1.f, page + step / mnMs) : 1;
            if (panelOnly && page < 1) { RECT side{0, 0, (LONG)(540 * k), rc.bottom}; InvalidateRect(win, &side, FALSE); }
            else redraw();
        } else if (row && state == BROWSE) {
            float top = 920 - ((W - marL - marR + spacing) / columns - spacing) * tallRatio[tallAR] - 30;
            if (titleT < 1) top = 0;
            RECT band{0, (LONG)(std::max(0.f, top) * k), rc.right, (LONG)(1028 * k) + 1};
            InvalidateRect(win, &band, FALSE);
        }
    }
    static ULONGLONG wx; if (!wx || now_() - wx > 1800000) { wx = now_(); fetchWeather(); }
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
    if (state == DETAILS && std::abs(s.Gamepad.sThumbRY) > 12000) { descScroll = std::max(0.f, descScroll - s.Gamepad.sThumbRY / 3000.f); redraw(); }
    static bool lt, rt_;
    bool l2 = s.Gamepad.bLeftTrigger > 100, r2 = s.Gamepad.bRightTrigger > 100;
    if (state == BROWSE) { if (l2 && !lt) move(-7); if (r2 && !rt_) move(7); }
    if (state == SEARCH) {                               // left trigger shifts, right trigger is Enter
        if (l2 && !lt) { kbShift = !kbShift; redraw(); }
        if (r2 && !rt_) back();
        if (down & XINPUT_GAMEPAD_LEFT_THUMB) { kbCaps = !kbCaps; redraw(); }
    }
    lt = l2; rt_ = r2;
    static ULONGLONG heldAt; static bool fired;
    if (state == SETTINGS && (b & XINPUT_GAMEPAD_START) && editCurve < 0 && !editing) {
        if (!heldAt) heldAt = GetTickCount64();
        holdP = fired ? 0.f : (GetTickCount64() - heldAt) / 900.f; redraw();
        if (holdP >= 1) { fired = true; holdP = 0; resetTab(); }
    } else { if (heldAt) redraw(); heldAt = 0; fired = false; holdP = 0; }
    if (state == LAUNCHING) { if (down & XINPUT_GAMEPAD_B) go(BROWSE); return; }
    if (down & XINPUT_GAMEPAD_DPAD_LEFT) nav(-1, 0);
    if (down & XINPUT_GAMEPAD_DPAD_RIGHT) nav(1, 0);
    if (down & XINPUT_GAMEPAD_DPAD_UP) nav(0, -1);
    if (down & XINPUT_GAMEPAD_DPAD_DOWN) nav(0, 1);
    if (down & XINPUT_GAMEPAD_LEFT_SHOULDER) { setTab(-1); if (state == DETAILS) move(-1); }
    if (down & XINPUT_GAMEPAD_RIGHT_SHOULDER) { setTab(1); if (state == DETAILS) move(1); }
    if (down & XINPUT_GAMEPAD_A) confirm();
    if (down & XINPUT_GAMEPAD_B) back();
    if ((down & XINPUT_GAMEPAD_X) && state == EMU) removeEmu(item);
    if ((down & XINPUT_GAMEPAD_X) && state == SWITCH) switchClose();
    if ((down & XINPUT_GAMEPAD_X) && state == TASKS) askEnd();
    if ((down & XINPUT_GAMEPAD_X) && menuTheme == 7 && lsAdd && (state == MENU || state == INGAME) && item == (int)menuItems().size() + 3 && !lsPending) {
        lsDelay = (lsDelay + 1) % 11; WritePrivateProfileStringW(L"ui", L"lsdelay", std::to_wstring(lsDelay).c_str(), ini().c_str()); redraw();
    }
    if ((down & XINPUT_GAMEPAD_Y) && state == TASKS) cycleSort();
    if ((down & XINPUT_GAMEPAD_Y) && state == DETAILS && detFocus == 2) hltbNext();
    if ((down & XINPUT_GAMEPAD_X) && state == FILTER) finderClear();
    if ((down & XINPUT_GAMEPAD_X) && state == SEARCH) typeKey(8);
    if ((down & XINPUT_GAMEPAD_Y) && state == SEARCH) typeKey(L' ');
    if ((down & XINPUT_GAMEPAD_X) && editCurve >= 0) presetCurve();
        if ((down & XINPUT_GAMEPAD_X) && state == EDIT && !editing) scrape();
    
    if ((down & XINPUT_GAMEPAD_START) && state == SEARCH) back();
    else if ((down & XINPUT_GAMEPAD_START) && !games.empty() && (state == BROWSE || state == DETAILS || state == OPTIONS))
        go(state == OPTIONS ? BROWSE : OPTIONS);
    
}
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_PAINT: { RECT u{}; if (GetUpdateRect(w, &u, FALSE)) paint(u); ValidateRect(w, 0); return 0; }
    case WM_APP: show(); return 0;
    case WM_APP + 2: { auto* f = (std::function<void()>*)lp; (*f)(); delete f; return 0; }
    case WM_APP + 1: arrived((Job*)lp); return 0;
    case WM_SIZE: drop(shotBmp); freeArt(); return 0;
    case WM_SETCURSOR: if (hidden) { SetCursor(0); return TRUE; } break;
    case WM_MOUSEMOVE: {
        POINT now_; GetCursorPos(&now_);
        if (hidden && std::abs(now_.x - curAt.x) + std::abs(now_.y - curAt.y) > 4) { hidden = false; SetCursor(LoadCursor(0, IDC_ARROW)); }
        curAt = now_;
        if (editCurve >= 0 && (wp & MK_LBUTTON)) {
            RECT rc; GetClientRect(w, &rc); float k = rc.bottom / 1080.f, x = (short)LOWORD(lp) / k, y = (short)HIWORD(lp) / k;
            float px = (x - 550) / 6.4f, py = (940 - y) / 3.f;
            int* c = curves[editCurve];
            point = std::hypot(px - c[2], py - c[3]) < std::hypot(px - c[0], py - c[1]);
            c[point * 2] = (int)px; c[point * 2 + 1] = (int)py; moveCurve(0, 0);
        }
        if (state == EDIT && tab == 3 && !editing && (wp & MK_LBUTTON)) {
            RECT rc; GetClientRect(w, &rc); float k = rc.bottom / 1080.f, x = (short)LOWORD(lp) / k, y = (short)HIWORD(lp) / k;
            if (y >= 200 && y <= 700 && x >= 80 && x <= 670) {
                if (x <= 580) { item = 0; sv = (x - 80) / 500; val = (700 - y) / 500; }
                else if (x >= 610) { item = 1; hue = std::min(.999f, (y - 200) / 500); }
                pick(); redraw();
            }
        }
        return 0;
    }
    case WM_CHAR:
        if (state == SEARCH) { if (wp == 13 || wp == 27) back(); else typeKey((wchar_t)wp); return 0; }
        if (slideSel && state == SETTINGS && wp >= L'0' && wp <= L'9') {
            const Opt& o = opts[curOpt()];
            typed += (wchar_t)wp; if (typed.size() > 4) typed = typed.substr(typed.size() - 4);
            *o.v = std::max(o.lo, std::min(o.hi, _wtoi(typed.c_str()))); adjust(0); return 0;
        }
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
    case WM_MOUSEWHEEL: if (state == TASKS) taskNav(0, (short)HIWORD(wp) > 0 ? -1 : 1); if (state == SCRAPE) scrollArt((short)HIWORD(wp) > 0 ? -1 : 1); return 0;
    case WM_ACTIVATE:
        if (state == PLAYING && LOWORD(wp) != WA_INACTIVE && !HIWORD(wp)) { go(BROWSE); moved = 0; }
        break;
    case WM_ACTIVATEAPP:
        if (!inOverlay() && state != LAUNCHING) onTop(wp != 0);
        break;
    case WM_DROPFILES: {
        wchar_t p[MAX_PATH];
        if (DragQueryFileW((HDROP)wp, 0, p, MAX_PATH)) {
            size_t n = wcslen(p);
            if (n > 4 && !_wcsicmp(p + n - 4, L".exe") && state != LAUNCHING && state != PLAYING) openNew(p);
        }
        DragFinish((HDROP)wp); return 0;
    }
    case WM_LBUTTONDOWN:
        if (state == SWITCH) {
            RECT rc; GetClientRect(w, &rc); float k = rc.bottom / 1080.f, x = (short)LOWORD(lp) / k, y = (short)HIWORD(lp) / k;
            const int first = std::max(0, std::min(winSel / 4 - 1, ((int)wins.size() - 1) / 4 - 2));
            for (int i = first * 4; i < (int)wins.size() && i < first * 4 + 12; i++) {
                const D2D1_RECT_F r = cardRect(rc.right / k, i);
                if (x >= r.left && x <= r.right && y >= r.top && y <= r.bottom) { winSel = i; switchPick(); break; }
            }
            return 0;
        }
        if (state == EDIT && tab == 1 && !editing) {
            RECT rc; GetClientRect(w, &rc); float k = rc.bottom / 1080.f, x = (short)LOWORD(lp) / k, y = (short)HIWORD(lp) / k;
            if (x > rc.right / k - 140 && y >= 190 && y <= 240) { item = 0; openExeList(); }
        }
        return 0;
    case WM_KEYDOWN:
        skipChar = false;
        if (state == SEARCH && wp != VK_LEFT && wp != VK_RIGHT && wp != VK_UP && wp != VK_DOWN) return 0;
        if (editing) return 0;
        if (wp == VK_RETURN) skipChar = true;
        if (wp == VK_PRIOR) { setTab(-1); return 0; }
        if (wp == VK_DELETE && state == SWITCH) { switchClose(); return 0; }
        if (wp == VK_DELETE && state == TASKS) { askEnd(); return 0; }
        if (wp == 'S' && state == TASKS) { cycleSort(); return 0; }
        if (wp == 'C' && state == DETAILS && detFocus == 2) { hltbNext(); return 0; }
        if (wp == VK_ESCAPE && (state == SWITCH || state == TASKS)) { back(); return 0; }
        if (wp == VK_NEXT) { setTab(1); return 0; }
        if (wp == VK_F5 && state == EDIT) { scrape(); return 0; }
        if (wp == 'P' && editCurve >= 0) { presetCurve(); return 0; }
        if (wp == VK_DELETE && state == EMU) { removeEmu(item); return 0; }
        if (wp == 'O' && state == BROWSE && !games.empty()) { go(OPTIONS); return 0; }
        if (wp == VK_LEFT) nav(-1, 0); else if (wp == VK_RIGHT) nav(1, 0);
        else if (wp == VK_UP) nav(0, -1); else if (wp == VK_DOWN) nav(0, 1);
        else if (wp == VK_RETURN) confirm();
        else if (wp == VK_BACK) back();
        else if (wp == 'D' && state == BROWSE && !games.empty()) go(DETAILS);
        else if (wp == VK_ESCAPE && state == MENU && libMenu) back();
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
    hltbLoadAll();
    applyEdits();
    loadAdded();
    scanFolder();
    loadEmus();
    for (int i = 0; i < (int)games.size(); i++) autoStatus(i, 0, stat(i, L"seconds", 8), stat(i, L"last", 9), unixNow());
    if (HMODULE xi = LoadLibraryW(L"xinput1_4.dll"))
        if (auto f = GetProcAddress(xi, (LPCSTR)100)) getPad = (PadFn)(void*)f;
    for (auto& o : opts) defaults.push_back(o.v ? *o.v : 0);
    { const int n = listGpus(); for (auto& o : opts) if (o.v == &gpuChoice) o.hi = n; }    // before the saved value is clamped
    loadSettings();
    loadFont();
    sortLibrary(); sel = pos = 0; selX = cam = 0; if (!games.empty()) accentTo = accentFor(0);
    loadStyles();
    std::copy(&curves[0][0], &curves[0][0] + 52, &defCurves[0][0]);
    for (int i = 0; i < 13; i++) {
        wchar_t v[64]; GetPrivateProfileStringW(L"curve", curveNames[i], L"", v, 64, ini().c_str());
        int p[4]; if (swscanf(v, L"%d,%d,%d,%d", p, p + 1, p + 2, p + 3) == 4) std::copy(p, p + 4, curves[i]);
    }
    loadButtons(data() + L"buttons.txt");
    if (!games.empty()) accentTo = accentFor(0);
    WNDCLASSW wc{}; wc.lpfnWndProc = proc; wc.hInstance = h; wc.lpszClassName = L"MdbLauncher";
    wc.hCursor = LoadCursor(0, IDC_ARROW);
    RegisterClassW(&wc);
    win = CreateWindowExW(WS_EX_ACCEPTFILES, L"MdbLauncher", L"Launcher", WS_POPUP | WS_VISIBLE, 0, 0,
        GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), 0, 0, h, 0);
    MSG msg;
    { const BOOL off = TRUE; DwmSetWindowAttribute(win, 3, &off, sizeof off); }
    onTop(GetForegroundWindow() == win);
    for (;;) {
        while (PeekMessageW(&msg, 0, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) return 0;
            TranslateMessage(&msg); DispatchMessageW(&msg);
        }
        poll();
        UpdateWindow(win);
        // Animating: one step per screen refresh. Idle: sleep until input or 33 ms.
        if (animating && !IsIconic(win) && state != PLAYING) { if (DwmFlush() != S_OK) Sleep(10); }
        else { animating = false; MsgWaitForMultipleObjects(0, 0, FALSE, state == PLAYING || IsIconic(win) ? 35 : 33, QS_ALLINPUT); }
    }
    return 0;
}
