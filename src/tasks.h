// Window switcher (Alt+Tab for a controller) and task manager, both inside the overlay.
// Nothing here runs or holds memory while its screen is closed.
#include <pdh.h>
#include <pdhmsg.h>
#include <mutex>
#include <atomic>

static bool sameText(const wstring& a, const wchar_t* b) { return !_wcsicmp(a.c_str(), b); }
static void fill(ID2D1SolidColorBrush* b, D2D1_RECT_F r, float rad, UINT32 rgb, float a) {
    b->SetColor(D2D1::ColorF(rgb, a)); rt->FillRoundedRectangle({r, rad, rad}, b);
}
static void clipped(const wstring& s, float size, bool bold, UINT32 rgb, D2D1_RECT_F r) {   // one line, cut at the edge
    rt->PushAxisAlignedClip({r.left, r.top, r.right, r.top + size * 1.7f}, D2D1_ANTIALIAS_MODE_ALIASED);
    text(s, size, bold, rgb, {r.left, r.top, r.left + 3000, r.bottom});
    rt->PopAxisAlignedClip();
}
// Back to the menu, with the cursor on the entry that was used.
static void toOverlay(int act) {
    go(fromMenu ? MENU : INGAME); page = 1;
    selectAct(act);
}

// ---------------- app icons ----------------
struct Pix { int w = 0, h = 0; std::vector<BYTE> px; };
static std::map<HWND, Pix> appIcons;
static const Pix& iconFor(HWND w) {
    auto have = appIcons.find(w);
    if (have != appIcons.end()) return have->second;
    if (appIcons.size() > 40) appIcons.clear();
    Pix& p = appIcons[w];
    DWORD pid = 0; GetWindowThreadProcessId(w, &pid);
    HICON ic = 0; bool own = false;
    if (HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {      // the program's large icon
        wchar_t path[MAX_PATH] = L""; DWORD n = MAX_PATH;
        if (QueryFullProcessImageNameW(h, 0, path, &n) && SHDefExtractIconW(path, 0, 0, &ic, 0, 128) == S_OK && ic) own = true;
        CloseHandle(h);
    }
    if (!ic) { DWORD_PTR got = 0; if (SendMessageTimeoutW(w, WM_GETICON, ICON_BIG, 0, SMTO_ABORTIFHUNG, 50, &got)) ic = (HICON)got; }
    if (!ic) ic = (HICON)GetClassLongPtrW(w, GCLP_HICON);
    IWICBitmap* bm = 0; IWICFormatConverter* c = 0; UINT iw = 0, ih = 0;
    if (ic && wic && SUCCEEDED(wic->CreateBitmapFromHICON(ic, &bm)) && SUCCEEDED(wic->CreateFormatConverter(&c)) &&
        SUCCEEDED(c->Initialize(bm, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, 0, 0, WICBitmapPaletteTypeCustom)) &&
        SUCCEEDED(c->GetSize(&iw, &ih)) && iw && ih && iw <= 512 && ih <= 512) {
        p.w = (int)iw; p.h = (int)ih; p.px.resize((size_t)iw * ih * 4);
        if (FAILED(c->CopyPixels(0, iw * 4, (UINT)p.px.size(), p.px.data()))) p = Pix();
    }
    drop(c); drop(bm); if (own) DestroyIcon(ic);
    return p;
}
static void drawIcon(HWND w, float cx, float cy, float size) {
    const Pix& p = iconFor(w); ID2D1Bitmap* bm = 0;
    if (!p.px.empty() && SUCCEEDED(rt->CreateBitmap(D2D1::SizeU(p.w, p.h), p.px.data(), p.w * 4,
            D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &bm)))
        rt->DrawBitmap(bm, D2D1::RectF(cx - size / 2, cy - size / 2, cx + size / 2, cy + size / 2));
    drop(bm);
}

// ---------------- window switcher ----------------
struct Win { HWND w; wstring title; HTHUMBNAIL thumb; };
static std::vector<Win> wins;
static int winSel;
static ULONGLONG winsAt;
// A small still of each window, taken while it is visible, shown once it is minimized.
struct Snap { int w, h; std::vector<BYTE> px; };
static std::map<HWND, Snap> snaps;
static std::mutex snapLock;
static std::atomic<bool> snapping;
static void snapOne(HWND w) {
    RECT r;
    if (!IsWindow(w) || IsIconic(w) || IsHungAppWindow(w) || !GetWindowRect(w, &r)) return;
    const int W = r.right - r.left, H = r.bottom - r.top;
    if (W < 100 || H < 60 || W > 16384 || H > 16384) return;
    const int sw = std::min(W, 480), sh = std::max(1, (int)((long long)H * sw / W));
    auto dib = [](HDC dc, int x, int y, void** bits) {
        BITMAPINFO bi{}; bi.bmiHeader = {sizeof(BITMAPINFOHEADER), x, -y, 1, 32, BI_RGB};
        return CreateDIBSection(dc, &bi, DIB_RGB_COLORS, bits, 0, 0);
    };
    HDC screen = GetDC(0), full = CreateCompatibleDC(screen), tiny = CreateCompatibleDC(screen);
    void *fp = 0, *tp = 0;
    HBITMAP fb = dib(screen, W, H, &fp), tb = dib(screen, sw, sh, &tp);
    if (fb && tb) {
        HGDIOBJ of = SelectObject(full, fb), ot = SelectObject(tiny, tb);
        if (PrintWindow(w, full, 2 /* PW_RENDERFULLCONTENT */)) {
            SetStretchBltMode(tiny, HALFTONE);
            StretchBlt(tiny, 0, 0, sw, sh, full, 0, 0, W, H, SRCCOPY);
            GdiFlush();
            Snap s{sw, sh, std::vector<BYTE>((BYTE*)tp, (BYTE*)tp + (size_t)sw * sh * 4)};
            bool any = false;
            for (size_t i = 0; i < s.px.size() && !any; i += 4) any = s.px[i] > 8 || s.px[i + 1] > 8 || s.px[i + 2] > 8;
            if (any) { std::lock_guard<std::mutex> hold(snapLock); snaps[w] = std::move(s); }     // an all-black grab is a failed one
        }
        SelectObject(full, of); SelectObject(tiny, ot);
    }
    if (fb) DeleteObject(fb); if (tb) DeleteObject(tb);
    DeleteDC(full); DeleteDC(tiny); ReleaseDC(0, screen);
}
static void snapGame() { if (IsWindow(gameWnd)) snapOne(gameWnd); }
static BOOL CALLBACK addWindow(HWND w, LPARAM out);
static void snapOthers() {
    if (snapping.exchange(true)) return;
    DWORD game = 0; if (IsWindow(gameWnd)) GetWindowThreadProcessId(gameWnd, &game);
    std::vector<Win> list; EnumWindows(addWindow, (LPARAM)&list);
    std::thread([list, game] {
        {
            std::lock_guard<std::mutex> hold(snapLock);
            for (auto i = snaps.begin(); i != snaps.end();) if (!IsWindow(i->first)) i = snaps.erase(i); else ++i;
        }
        for (auto& w : list) {
            DWORD pid = 0; GetWindowThreadProcessId(w.w, &pid);
            if (!game || pid != game) snapOne(w.w);          // the game's process may be paused by now
        }
        snapping = false;
    }).detach();
}
static void dropThumb(Win& w) { if (w.thumb) DwmUnregisterThumbnail(w.thumb); w.thumb = 0; }
static void clearWins() { for (auto& w : wins) dropThumb(w); wins.clear(); }
static BOOL CALLBACK addWindow(HWND w, LPARAM out) {          // the same windows Alt+Tab shows
    if (w == win || !IsWindowVisible(w)) return TRUE;
    const LONG_PTR ex = GetWindowLongPtrW(w, GWL_EXSTYLE);
    if (!(ex & WS_EX_APPWINDOW) && ((ex & WS_EX_TOOLWINDOW) || GetWindow(w, GW_OWNER))) return TRUE;
    DWORD cloaked = 0; DwmGetWindowAttribute(w, 14, &cloaked, sizeof cloaked);
    if (cloaked) return TRUE;
    wchar_t cls[64] = L"", title[256] = L""; GetClassNameW(w, cls, 64); GetWindowTextW(w, title, 256);
    if (!title[0] || !wcscmp(cls, L"Progman")) return TRUE;
    ((std::vector<Win>*)out)->push_back({w, title, 0});
    return TRUE;
}
static void listWindows() {
    std::vector<Win> now;
    EnumWindows(addWindow, (LPARAM)&now);
    for (size_t i = 1; i < now.size(); i++) if (now[i].w == gameWnd) { std::rotate(now.begin(), now.begin() + i, now.begin() + i + 1); break; }
    bool same = now.size() == wins.size();
    for (size_t i = 0; same && i < now.size(); i++) same = now[i].w == wins[i].w && now[i].title == wins[i].title;
    winsAt = GetTickCount64();
    if (same) return;
    const HWND was = winSel < (int)wins.size() ? wins[winSel].w : 0;
    clearWins(); wins.swap(now);
    for (int i = 0; i < (int)wins.size(); i++) if (wins[i].w == was) winSel = i;
    winSel = std::max(0, std::min(winSel, (int)wins.size() - 1));
    redraw();
}
static float rowAt = -1;                          // scroll position, eased
static void openSwitcher() {
    snapOthers(); clearWins(); go(SWITCH); listWindows();
    rowAt = -1; winSel = wins.size() > 1 && wins[0].w == gameWnd ? 1 : 0;      // like Alt+Tab: start on the previous window
}
static void switchNav(int dx, int dy) {
    const int n = (int)wins.size(); if (!n) return;
    if (!dx) return;                              // one row, like the covers
    winSel = (winSel + dx + n) % n;
    redraw();
}
static void switchPick() {
    if (winSel >= (int)wins.size()) return;
    const HWND to = wins[winSel].w;
    clearWins(); thaw();
    if (!IsWindow(to)) { openSwitcher(); return; }
    // The window being left goes to the taskbar, without Windows choosing what comes forward.
    if (!fromMenu && frontWnd && frontWnd != to && IsWindow(frontWnd)) ShowWindowAsync(frontWnd, SW_SHOWMINNOACTIVE);
    if (to == gameWnd) { menuAct(0); return; }
    awayWnd = to;
    leaveTo(to);
}
static void switchClose() {
    if (winSel >= (int)wins.size()) return;
    const HWND w = wins[winSel].w;
    if (w == gameWnd) thaw();                    // a paused game cannot answer the request
    PostMessageW(w, WM_CLOSE, 0, 0);
}
// A single row of window pictures, laid out like the cover list: the picture only, with the name and
// state under the selected one.
static std::vector<D2D1_RECT_F> winRects;         // where each picture was drawn, for the mouse
static void drawSwitcher(float W, float k, ID2D1SolidColorBrush* b) {
    const int n = (int)wins.size();
    winRects.assign(n, D2D1::RectF(0, 0, 0, 0));
    text(L"Switch window", 42, true, accent, {60, 40, 900, 110});
    if (!n) { text(L"No open windows.", 24, false, 0xf5f5f5, {60, 140, 900, 190}); }
    const float h = swSize * 9 / 16.f, gap = std::max((float)spacing, selGap * 2.f + 16);
    std::vector<float> wide(n), left(n);
    float total = 0;
    for (int i = 0; i < n; i++) {                 // each picture keeps its window's shape
        RECT r{}; WINDOWPLACEMENT p{sizeof p};
        if (IsIconic(wins[i].w) && GetWindowPlacement(wins[i].w, &p)) r = p.rcNormalPosition; else GetWindowRect(wins[i].w, &r);
        const float aspect = r.bottom > r.top ? (r.right - r.left) / (float)(r.bottom - r.top) : 1.78f;
        wide[i] = h * std::max(.6f, std::min(2.2f, aspect));
        left[i] = total; total += wide[i] + (i + 1 < n ? gap : 0);
    }
    float to = total / 2;
    if (n && total > W - 120) to = std::max(W / 2 - 60, std::min(total - W / 2 + 60, left[winSel] + wide[winSel] / 2));
    if (rowAt < 0) rowAt = to;
    if (std::abs(to - rowAt) > .5f) { rowAt += (to - rowAt) * .25f; uiAnim = true; } else rowAt = to;
    const float y = 520 - h / 2;
    for (int i = 0; i < n; i++) {
        Win& w = wins[i];
        const float x = W / 2 - rowAt + left[i];
        const D2D1_RECT_F r = winRects[i] = {x, y, x + wide[i], y + h};
        if (r.right < 0 || r.left > W) { dropThumb(w); continue; }
        const bool min_ = IsIconic(w.w) != 0;
        if (i == winSel) ringAround(b, r, std::min((float)corner, selGap * 2.f + 4), std::max(2, selGap), thick, glow, selColor, 1);
        bool drawn = false;
        if (min_) {                               // the still taken while the window was visible
            std::lock_guard<std::mutex> hold(snapLock);
            const auto sn = snaps.find(w.w);
            ID2D1Bitmap* bm = nullptr;
            if (sn != snaps.end() && SUCCEEDED(rt->CreateBitmap(D2D1::SizeU(sn->second.w, sn->second.h), sn->second.px.data(), sn->second.w * 4,
                    D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE)), &bm))) {
                dropThumb(w); rt->DrawBitmap(bm, r); drop(bm); drawn = true;
            }
        }
        if (!drawn) {                             // Windows draws the live preview itself
            if (!w.thumb && DwmRegisterThumbnail(win, w.w, &w.thumb) != S_OK) w.thumb = 0;
            SIZE z{};
            if (w.thumb && DwmQueryThumbnailSourceSize(w.thumb, &z) == S_OK && z.cx > 0 && z.cy > (min_ ? 100 : 0)) {
                const float sc = std::min(wide[i] / z.cx, h / z.cy), tw = z.cx * sc, th = z.cy * sc;
                const float tx = x + (wide[i] - tw) / 2, ty = y + (h - th) / 2;
                DWM_THUMBNAIL_PROPERTIES p{};
                p.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE | DWM_TNP_OPACITY;
                p.rcDestination = {(LONG)(tx * k), (LONG)(ty * k), (LONG)((tx + tw) * k), (LONG)((ty + th) * k)};
                p.fVisible = TRUE; p.opacity = 255;
                DwmUpdateThumbnailProperties(w.thumb, &p);
            } else {                              // no picture to show: the app's icon
                dropThumb(w);
                fill(b, r, 8, 0x14161c, .9f);
                drawIcon(w.w, x + wide[i] / 2, y + h / 2, std::min(96.f, h * .5f));
            }
        }
        if (i != winSel) continue;
        const float under = y + h + std::max(2, selGap) + thick + 14 + titleMY, span = std::max(wide[i], 640.f);
        const float mx = std::max(span / 2 + 10, std::min(W - span / 2 - 10, x + wide[i] / 2));
        auto line = [&](const wstring& s, float size, UINT32 c, float at) {          // one line, centred, cut if long
            const float tw = centred(s, 0, size, c, 0, 0, 0, true);
            rt->PushAxisAlignedClip({mx - span / 2, at, mx + span / 2, at + size * 2.2f}, D2D1_ANTIALIAS_MODE_ALIASED);
            centred(s, 0, size, c, tw > span ? mx - span / 2 : mx - tw / 2, at + size, 1);
            rt->PopAxisAlignedClip();
        };
        fam = 1; line(w.title, 22, 0xf5f5f5, under);
        fam = 6; line(min_ ? L"Minimized" : w.w == gameWnd ? L"Current game" : L"Running", 16, 0xbbbbbb, under + 40 + titleGap);
        fam = 0;
    }
    hintsRight(W, {{Btn::X, L"Close window", -1}, {Btn::A, L"Switch", -1}, {Btn::B, L"Back", -1}});
}

// ---------------- task manager ----------------
struct Proc { wstring name; std::vector<DWORD> pids; double cpu = 0, mem = 0, io = 0, gpu = 0; bool app = false; };
struct Disk { wstring name; double active, read, write; };
struct Sample {
    std::vector<Proc> procs; std::vector<Disk> disks;
    double cpu = 0, mem = 0, memUsed = 0, memTotal = 0, commit = 0, commitMax = 0, down = 0, up = 0, gpu = 0, vram = 0, shared = 0;
    int processes = 0, threads = 0;
};
static std::mutex taskLock;
static Sample shared_, task;                  // filled by the sampler / shown on screen
static std::atomic<int> taskGen;
static std::atomic<bool> taskFresh;
static float hist[6][60];
static Gpu watched;                            // the adapter chosen in settings
static int taskTab, taskSort, taskRow;
static wstring taskSel, killName, taskNote;
static std::vector<DWORD> killPids;
static const wchar_t* sortNames[] = {L"CPU", L"Memory", L"Disk / network I/O", L"GPU", L"Name"};

// What NtQuerySystemInformation returns: every process in one call, without opening any of them.
struct SysProc {
    ULONG next, threads; LARGE_INTEGER privateSet; ULONG hardFaults, peakThreads; ULONGLONG cycles;
    LARGE_INTEGER created, user, kernel; struct { USHORT len, max; PWSTR buf; } name; LONG priority; HANDLE pid, parent;
    ULONG handles, session; ULONG_PTR key; SIZE_T peakVirtual, virtualSize; ULONG faults;
    SIZE_T peakWorking, working, peakPaged, paged, peakNonPaged, nonPaged, pagefile, peakPagefile, privatePages;
    LARGE_INTEGER readOps, writeOps, otherOps, readBytes, writeBytes, otherBytes;
};
static void sortProcs(std::vector<Proc>& v) {
    std::sort(v.begin(), v.end(), [](const Proc& a, const Proc& b) {
        const double x = taskSort == 0 ? a.cpu : taskSort == 1 ? a.mem : taskSort == 2 ? a.io : a.gpu;
        const double y = taskSort == 0 ? b.cpu : taskSort == 1 ? b.mem : taskSort == 2 ? b.io : b.gpu;
        if (taskSort < 4 && x != y) return x > y;
        return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0;
    });
}
static BOOL CALLBACK addOwner(HWND w, LPARAM out) {
    std::vector<Win> one; addWindow(w, (LPARAM)&one);
    if (!one.empty()) { DWORD pid = 0; GetWindowThreadProcessId(w, &pid); ((std::map<DWORD, bool>*)out)->emplace(pid, true); }
    return TRUE;
}
static void sampler(int gen, Gpu gpu) {
    auto mine = [&](const wchar_t* luid) { return gpu.tag.empty() || !_wcsnicmp(luid, gpu.tag.c_str(), gpu.tag.size()); };
    typedef LONG(NTAPI* Query)(int, void*, ULONG, ULONG*);
    const Query query = (Query)(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQuerySystemInformation");
    HMODULE pdh = LoadLibraryW(L"pdh.dll");
#define PDH_FN(n) const auto n##_ = pdh ? (decltype(&::n))(void*)GetProcAddress(pdh, #n) : nullptr
    PDH_FN(PdhOpenQueryW); PDH_FN(PdhAddEnglishCounterW); PDH_FN(PdhCollectQueryData); PDH_FN(PdhGetFormattedCounterArrayW); PDH_FN(PdhCloseQuery);
#undef PDH_FN
    PDH_HQUERY q = 0;
    PDH_HCOUNTER c[8] = {};
    const wchar_t* paths[8] = {L"\\PhysicalDisk(*)\\% Idle Time", L"\\PhysicalDisk(*)\\Disk Read Bytes/sec", L"\\PhysicalDisk(*)\\Disk Write Bytes/sec",
        L"\\Network Interface(*)\\Bytes Received/sec", L"\\Network Interface(*)\\Bytes Sent/sec", L"\\GPU Engine(*)\\Utilization Percentage",
        L"\\GPU Adapter Memory(*)\\Dedicated Usage", L"\\GPU Adapter Memory(*)\\Shared Usage"};
    const bool have = PdhOpenQueryW_ && PdhAddEnglishCounterW_ && PdhCollectQueryData_ && PdhGetFormattedCounterArrayW_ && PdhCloseQuery_ && !PdhOpenQueryW_(0, 0, &q);
    if (have) for (int i = 0; i < 8; i++) if (PdhAddEnglishCounterW_(q, paths[i], 0, &c[i])) c[i] = 0;
    auto read = [&](int i, const std::function<void(const wchar_t*, double)>& each) {
        DWORD bytes = 0, count = 0;
        if (!c[i] || PdhGetFormattedCounterArrayW_(c[i], PDH_FMT_DOUBLE, &bytes, &count, 0) != (PDH_STATUS)PDH_MORE_DATA) return;
        std::vector<BYTE> m(bytes);
        auto items = (PDH_FMT_COUNTERVALUE_ITEM_W*)m.data();
        if (PdhGetFormattedCounterArrayW_(c[i], PDH_FMT_DOUBLE, &bytes, &count, items)) return;
        for (DWORD n = 0; n < count; n++) if (items[n].FmtValue.CStatus <= 1) each(items[n].szName, items[n].FmtValue.doubleValue);
    };
    SYSTEM_INFO si; GetSystemInfo(&si);
    const int cores = std::max<int>(1, GetActiveProcessorCount(ALL_PROCESSOR_GROUPS));
    std::map<DWORD, std::pair<ULONGLONG, ULONGLONG>> before;      // pid -> cpu time, bytes moved
    ULONGLONG idle0 = 0, all0 = 0, at0 = 0;
    std::vector<BYTE> mem(1 << 19);
    for (bool first = true; taskGen == gen; first = false) {
        Sample s;
        FILETIME fi, fk, fu; GetSystemTimes(&fi, &fk, &fu);
        auto u64 = [](FILETIME f) { return (ULONGLONG)f.dwHighDateTime << 32 | f.dwLowDateTime; };
        const ULONGLONG idle = u64(fi), all = u64(fk) + u64(fu), at = GetTickCount64();
        const double secs = at0 ? std::max(1ull, at - at0) / 1000.0 : 0;
        if (all0 && all > all0) s.cpu = 100.0 * (1 - (double)(idle - idle0) / (all - all0));
        idle0 = idle; all0 = all; at0 = at;
        MEMORYSTATUSEX ms{sizeof ms}; GlobalMemoryStatusEx(&ms);
        s.mem = ms.dwMemoryLoad; s.memTotal = (double)ms.ullTotalPhys; s.memUsed = (double)(ms.ullTotalPhys - ms.ullAvailPhys);
        s.commitMax = (double)ms.ullTotalPageFile; s.commit = (double)(ms.ullTotalPageFile - ms.ullAvailPageFile);
        std::map<DWORD, double> gpuOf; std::map<wstring, double> engines; std::map<std::pair<DWORD, wstring>, double> byPid;
        if (have) {
            PdhCollectQueryData_(q);
            std::map<wstring, Disk> disks;
            read(0, [&](const wchar_t* n, double v) { if (wcscmp(n, L"_Total")) { disks[n].name = n; disks[n].active = std::max(0.0, std::min(100.0, 100 - v)); } });
            read(1, [&](const wchar_t* n, double v) { if (disks.count(n)) disks[n].read = v; });
            read(2, [&](const wchar_t* n, double v) { if (disks.count(n)) disks[n].write = v; });
            for (auto& d : disks) s.disks.push_back(d.second);
            read(3, [&](const wchar_t*, double v) { s.down += v; });
            read(4, [&](const wchar_t*, double v) { s.up += v; });
            read(5, [&](const wchar_t* n, double v) {                 // pid_123_luid_..._eng_0_engtype_3D
                const wchar_t* luid = wcsstr(n, L"_luid_");
                if (!luid || wcsncmp(n, L"pid_", 4) || !mine(luid + 1)) return;
                engines[luid] += v; byPid[{(DWORD)_wtoi(n + 4), luid}] += v;
            });
            read(6, [&](const wchar_t* n, double v) { if (mine(n)) s.vram += v; });
            read(7, [&](const wchar_t* n, double v) { if (mine(n)) s.shared += v; });
            for (auto& e : engines) s.gpu = std::max(s.gpu, std::min(100.0, e.second));
            for (auto& p : byPid) gpuOf[p.first.first] = std::max(gpuOf[p.first.first], std::min(100.0, p.second));
        }
        std::map<DWORD, bool> owners; EnumWindows(addOwner, (LPARAM)&owners);
        ULONG need = 0; LONG status = -1;
        for (int tries = 0; query && tries < 3; tries++) {
            status = query(5, mem.data(), (ULONG)mem.size(), &need);
            if (status >= 0) break;
            mem.resize(std::max<size_t>(mem.size() * 2, need + 65536));
        }
        std::map<DWORD, std::pair<ULONGLONG, ULONGLONG>> now;
        std::map<wstring, Proc> groups;
        for (size_t off = 0; status >= 0;) {
            const SysProc& p = *(const SysProc*)(mem.data() + off);
            const DWORD pid = (DWORD)(ULONG_PTR)p.pid;
            if (pid) {
                const wstring name = p.name.buf ? wstring(p.name.buf, p.name.len / 2) : L"System";
                const ULONGLONG cpu = p.user.QuadPart + p.kernel.QuadPart, io = p.readBytes.QuadPart + p.writeBytes.QuadPart + p.otherBytes.QuadPart;
                now[pid] = {cpu, io};
                Proc& g = groups[name]; g.name = name; g.pids.push_back(pid);
                g.mem += (double)p.privateSet.QuadPart;
                auto was = before.find(pid);
                if (was != before.end() && secs > 0 && cpu >= was->second.first && io >= was->second.second) {
                    g.cpu += (cpu - was->second.first) / (secs * 1e7 * cores) * 100;
                    g.io += (io - was->second.second) / secs;
                }
                g.gpu = std::min(100.0, g.gpu + gpuOf[pid]);
                g.app = g.app || owners.count(pid);
                s.processes++; s.threads += p.threads;
            }
            if (!p.next) break;
            off += p.next;
        }
        before.swap(now);
        for (auto& g : groups) s.procs.push_back(g.second);
        {
            std::lock_guard<std::mutex> hold(taskLock);
            if (taskGen != gen) break;
            shared_ = std::move(s); taskFresh = true;
        }
        for (int i = 0; i < (first ? 5 : 10) && taskGen == gen; i++) Sleep(100);
    }
    if (have) PdhCloseQuery_(q);
    if (pdh) FreeLibrary(pdh);
}
static void openTasks() {
    task = Sample(); taskFresh = false; taskTab = 0; taskRow = 0; taskSel.clear(); killPids.clear(); taskNote.clear();
    memset(hist, 0, sizeof hist);
    go(TASKS);
    watched = gpuPick();
    std::thread(sampler, ++taskGen, watched).detach();
}
static void closeTasks() { ++taskGen; std::lock_guard<std::mutex> hold(taskLock); shared_ = Sample(); task = Sample(); taskFresh = false; }
static void followRow() {
    for (int i = 0; i < (int)task.procs.size(); i++) if (task.procs[i].name == taskSel) { taskRow = i; return; }
    taskRow = std::max(0, std::min(taskRow, (int)task.procs.size() - 1));
    if (taskRow < (int)task.procs.size()) taskSel = task.procs[taskRow].name;
}
static void takeSample() {
    { std::lock_guard<std::mutex> hold(taskLock); task = std::move(shared_); shared_ = Sample(); taskFresh = false; }
    sortProcs(task.procs); followRow();
    double disk = 0; for (auto& d : task.disks) disk = std::max(disk, d.active);
    const double v[6] = {task.cpu, task.mem, disk, task.down + task.up, task.gpu, watched.vram >= 536870912.0 ? task.vram : task.shared};
    for (int i = 0; i < 6; i++) { memmove(hist[i], hist[i] + 1, 59 * sizeof(float)); hist[i][59] = (float)v[i]; }
    redraw();
}
static void taskNav(int dx, int dy) {
    if (!killPids.empty() || taskTab || !dy || task.procs.empty()) return;
    taskRow = (taskRow + dy + (int)task.procs.size()) % (int)task.procs.size();
    taskSel = task.procs[taskRow].name; redraw();
}
static void taskPage(int d) { if (killPids.empty()) { taskTab = (taskTab + d + 2) % 2; redraw(); } }
static void cycleSort() {
    if (taskTab || !killPids.empty()) return;
    taskSort = (taskSort + 1) % 5; sortProcs(task.procs); followRow(); redraw();
}
static bool protectedProc(const wstring& n, const std::vector<DWORD>& pids) {
    for (const wchar_t* p : {L"System", L"Registry", L"Memory Compression", L"Secure System", L"smss.exe", L"csrss.exe", L"wininit.exe",
                             L"winlogon.exe", L"services.exe", L"lsass.exe", L"svchost.exe", L"dwm.exe", L"fontdrvhost.exe"})
        if (sameText(n, p)) return true;
    for (DWORD id : pids) if (id == GetCurrentProcessId()) return true;
    return false;
}
static void askEnd() {
    if (taskTab || !killPids.empty() || taskRow >= (int)task.procs.size()) return;
    const Proc& p = task.procs[taskRow];
    taskNote.clear();
    if (protectedProc(p.name, p.pids)) taskNote = p.name + L" is needed by Windows or the launcher and cannot be ended here.";
    else { killName = p.name; killPids = p.pids; }
    redraw();
}
static void endTask() {
    if (killPids.empty()) return;
    int ended = 0;
    for (DWORD id : killPids) {
        HANDLE h = OpenProcess(PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id);
        if (!h) continue;
        wchar_t path[MAX_PATH] = L""; DWORD n = MAX_PATH;
        const bool got = QueryFullProcessImageNameW(h, 0, path, &n);
        const wchar_t* leaf = wcsrchr(path, L'\\'); leaf = leaf ? leaf + 1 : path;
        if ((!got || sameText(killName, leaf)) && TerminateProcess(h, 1)) ended++;      // the id may have been reused
        CloseHandle(h);
    }
    taskNote = ended == (int)killPids.size() ? L"Ended " + killName + L"." : ended ? L"Ended part of " + killName + L"; the rest refused."
             : L"Could not end " + killName + L". It may need administrator rights.";
    killPids.clear(); redraw();
}
static wstring num(double v, const wchar_t* unit, int places = 1) { wchar_t t[48]; swprintf(t, 48, L"%.*f%ls", places, v, unit); return t; }
static wstring bytes(double v) { return v >= 1073741824.0 ? num(v / 1073741824, L" GB") : v >= 1048576 ? num(v / 1048576, L" MB") : num(v / 1024, L" KB", 0); }
static void graph(ID2D1SolidColorBrush* b, D2D1_RECT_F r, const float* v, float top, const wchar_t* title, const wstring& value, const wstring& sub, const std::vector<wstring>& more = {}) {
    fill(b, r, 14, 0x141416, .85f);
    text(title, 22, true, 0xf5f5f5, {r.left + 22, r.top + 16, r.right, r.top + 52});
    text(value, 34, true, accent, {r.left + 22, r.top + 52, r.right, r.top + 100});
    clipped(sub, 16, false, 0xbbbbbb, {r.left + 22, r.top + 104, r.right - 16, r.top + 134});
    float y = r.top + 130;
    for (auto& m : more) { clipped(m, 16, false, 0xbbbbbb, {r.left + 22, y, r.right - 16, y + 28}); y += 26; }
    const D2D1_RECT_F g = {r.left + 22, y + 12, r.right - 22, r.bottom - 20};
    b->SetColor(D2D1::ColorF(0xffffff, .12f));
    for (int i = 0; i <= 4; i++) { const float y = g.top + (g.bottom - g.top) * i / 4; rt->DrawLine({g.left, y}, {g.right, y}, b, 1); }
    b->SetColor(D2D1::ColorF(accent));
    D2D1_POINT_2F last{};
    for (int i = 0; i < 60; i++) {
        const D2D1_POINT_2F p = {g.left + (g.right - g.left) * i / 59, g.bottom - (g.bottom - g.top) * std::max(0.f, std::min(1.f, v[i] / top))};
        if (i) rt->DrawLine(last, p, b, 2.5f);
        last = p;
    }
}
static void drawTasks(float W, ID2D1SolidColorBrush* b) {
    const float L = 60, R = W - 60;
    text(L"Task manager", 42, true, accent, {L, 40, 900, 110});
    drawButton(rt, dw, Btn::LB, L, 150);
    const wchar_t* tabs_[] = {L"Processes", L"Performance"};
    for (int i = 0; i < 2; i++) {
        const float x = L + 58 + i * 210;
        fill(b, {x, 128, x + 196, 172}, 22, i == taskTab ? pickColour(menuSel) : 0x000000, i == taskTab ? 1.f : .45f);
        text(tabs_[i], 22, true, i == taskTab ? inkOn(pickColour(menuSel)) : 0xf5f5f5, {x + 38, 135, x + 196, 172});
    }
    drawButton(rt, dw, Btn::RB, L + 58 + 2 * 210, 150);
    double disk = 0, rd = 0, wr = 0; for (auto& d : task.disks) { disk = std::max(disk, d.active); rd += d.read; wr += d.write; }
    text(L"CPU " + num(task.cpu, L"%", 0) + L"     Memory " + num(task.mem, L"%", 0) + L"     Disk " + num(disk, L"%", 0) + L"     GPU " + num(task.gpu, L"%", 0),
         22, true, 0xf5f5f5, {R - 640, 135, R + 40, 175});
    if (!task.processes) text(L"Reading\u2026", 24, false, 0xf5f5f5, {L, 220, R, 270});
    else if (!taskTab) {
        const float cols[] = {R - 640, R - 480, R - 300, R - 130};
        const wchar_t* heads[] = {L"CPU", L"Memory", L"I/O per sec", L"GPU"};
        fill(b, {L, 196, R, 960}, 14, 0x141416, .85f);
        text(L"Name", 18, true, taskSort == 4 ? accent : 0xbbbbbb, {L + 24, 208, L + 400, 240});
        for (int i = 0; i < 4; i++) text(heads[i], 18, true, taskSort == i ? accent : 0xbbbbbb, {cols[i], 208, cols[i] + 170, 240});
        DWORD gamePid = 0; if (IsWindow(gameWnd)) GetWindowThreadProcessId(gameWnd, &gamePid);
        const int n = (int)task.procs.size(), shown = 15, first = std::max(0, std::min(taskRow - shown / 2, n - shown));
        for (int i = first; i < n && i < first + shown; i++) {
            const Proc& p = task.procs[i];
            const float y = 246 + (i - first) * 47.f;
            const bool on = i == taskRow;
            if (on) fill(b, {L + 10, y, R - 10, y + 44}, 8, pickColour(menuSel), 1);
            const UINT32 ink = on ? inkOn(pickColour(menuSel)) : 0xf5f5f5;
            const bool game = gamePid && std::find(p.pids.begin(), p.pids.end(), gamePid) != p.pids.end();
            wstring label = p.name + (p.pids.size() > 1 ? L"  (" + std::to_wstring(p.pids.size()) + L")" : L"") + (game ? L"   \u2022 Game" : p.app ? L"   \u2022 App" : L"");
            clipped(label, 20, game, ink, {L + 24, y + 9, cols[0] - 20, y + 44});
            const wstring v[] = {num(p.cpu, L"%"), bytes(p.mem), bytes(p.io), num(p.gpu, L"%")};
            for (int c = 0; c < 4; c++) text(v[c], 20, false, ink, {cols[c], y + 9, cols[c] + 170, y + 44});
        }
    } else {
        const float gap = 20, gw = (R - L - 2 * gap) / 3, gh = 370;
        auto cell = [&](int i) { const float x = L + (i % 3) * (gw + gap), y = 196 + (i / 3) * (gh + gap); return D2D1::RectF(x, y, x + gw, y + gh); };
        float peak = 1048576; for (float v : hist[3]) peak = std::max(peak, v);
        const ULONGLONG up = GetTickCount64() / 60000;
        graph(b, cell(0), hist[0], 100, L"CPU", num(task.cpu, L"%", 0), std::to_wstring(task.processes) + L" processes, " + std::to_wstring(task.threads) + L" threads",
              {L"Up " + std::to_wstring(up / 1440) + L"d " + std::to_wstring(up / 60 % 24) + L"h " + std::to_wstring(up % 60) + L"m"});
        graph(b, cell(1), hist[1], 100, L"Memory", bytes(task.memUsed) + L" / " + bytes(task.memTotal), L"Committed " + bytes(task.commit) + L" / " + bytes(task.commitMax));
        std::vector<wstring> each;
        for (int i = 0; i < (int)task.disks.size() && i < 4; i++) {
            const Disk& d = task.disks[i];
            each.push_back(L"Disk " + d.name + L"   " + num(d.active, L"%", 0) + L"   R " + bytes(d.read) + L"/s   W " + bytes(d.write) + L"/s");
        }
        graph(b, cell(2), hist[2], 100, L"Disk active time", num(disk, L"%", 0), L"Read " + bytes(rd) + L"/s    Write " + bytes(wr) + L"/s", each);
        graph(b, cell(3), hist[3], peak, L"Network", bytes(task.down + task.up) + L"/s", L"Down " + bytes(task.down) + L"/s    Up " + bytes(task.up) + L"/s");
        graph(b, cell(4), hist[4], 100, L"GPU", num(task.gpu, L"%", 0), watched.name);
        const bool own = watched.vram >= 536870912.0;          // integrated graphics borrows system memory
        graph(b, cell(5), hist[5], (float)std::max(1.0, own ? watched.vram : task.memTotal / 2), L"VRAM usage",
              own ? bytes(task.vram) + L" / " + bytes(watched.vram) : bytes(task.shared), own ? L"Shared memory in use " + bytes(task.shared) : L"Shared memory (integrated graphics)");
    }
    if (!taskNote.empty()) text(taskNote, 20, false, 0xf5f5f5, {L, 978, R, 1012});
    if (!killPids.empty()) {
        fill(b, {0, 0, W, 1080}, 0, 0, .6f);
        const D2D1_RECT_F q = {W / 2 - 380, 420, W / 2 + 380, 640};
        fill(b, q, 18, 0x1c1d21, 1);
        clipped(L"End " + killName + L"?", 32, true, accent, {q.left + 36, q.top + 34, q.right - 36, q.top + 90});
        text(killPids.size() > 1 ? std::to_wstring(killPids.size()) + L" processes will be closed. Unsaved work is lost." : L"Unsaved work in it is lost.",
             22, false, 0xf5f5f5, {q.left + 36, q.top + 110, q.right - 36, q.bottom});
        hintsRight(W, {{Btn::A, L"End task", -1}, {Btn::B, L"Cancel", -1}});
    } else if (!taskTab) {
        const wstring by = wstring(L"Sort: ") + sortNames[taskSort];
        hintsRight(W, {{Btn::Y, by.c_str(), -1}, {Btn::X, L"End task", -1}, {Btn::B, L"Back", -1}});
    } else hintsRight(W, {{Btn::B, L"Back", -1}});
}
