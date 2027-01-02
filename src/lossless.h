// Lossless Scaling card: presses the Scale button in its own window (as a click would), not the hotkey.
// The launcher and Lossless Scaling stay unelevated; nothing is typed into or injected into the game.
#include <uiautomation.h>
#include <tlhelp32.h>
static bool lsPending, lsRunning, lsScaling;
static ULONGLONG lsEnd;
static wstring lsNote;
static wstring lsPath() { wchar_t v[MAX_PATH] = L""; GetPrivateProfileStringW(L"lossless", L"path", L"", v, MAX_PATH, ini().c_str()); return v; }
static DWORD lsPid() {
    const wstring path = lsPath(); const size_t cut = path.find_last_of(L'\\');
    const wstring leaf = cut == wstring::npos ? path : path.substr(cut + 1);
    if (leaf.empty()) return 0;
    DWORD found_ = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W e{sizeof e};
    if (snap != INVALID_HANDLE_VALUE) {
        if (Process32FirstW(snap, &e)) do if (!_wcsicmp(e.szExeFile, leaf.c_str())) { found_ = e.th32ProcessID; break; } while (Process32NextW(snap, &e));
        CloseHandle(snap);
    }
    return found_;
}
struct LsWins { DWORD pid; HWND main; bool scaling; };
static BOOL CALLBACK lsEach(HWND w, LPARAM p) {
    LsWins& s = *(LsWins*)p; DWORD pid = 0; GetWindowThreadProcessId(w, &pid);
    if (pid != s.pid) return TRUE;
    wchar_t title[128] = L""; GetWindowTextW(w, title, 128);
    if (wcsstr(title, L"Lossless Scaling") && !GetWindow(w, GW_OWNER) && (!s.main || IsWindowVisible(w))) s.main = w;
    return TRUE;
}
// While scaling, Lossless Scaling covers a whole screen with a window of its own.
static BOOL CALLBACK lsCover(HWND w, LPARAM p) {
    LsWins& s = *(LsWins*)p; DWORD pid = 0; GetWindowThreadProcessId(w, &pid);
    if (pid != s.pid || w == s.main || !IsWindowVisible(w) || IsIconic(w)) return TRUE;
    RECT r; MONITORINFO m{sizeof m};
    if (GetWindowRect(w, &r) && GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST), &m) &&
        r.right - r.left >= m.rcMonitor.right - m.rcMonitor.left && r.bottom - r.top >= m.rcMonitor.bottom - m.rcMonitor.top) s.scaling = true;
    return TRUE;
}
static LsWins lsLook() {
    LsWins s{lsPid(), 0, false};
    if (s.pid) { EnumWindows(lsEach, (LPARAM)&s); EnumWindows(lsCover, (LPARAM)&s); }
    return s;
}
static void lsStart() {
    const wstring path = lsPath();
    SHELLEXECUTEINFOW x{sizeof x}; x.lpFile = path.c_str(); x.nShow = SW_SHOWMINNOACTIVE; x.fMask = SEE_MASK_FLAG_NO_UI;
    const wstring dir = path.substr(0, path.find_last_of(L'\\')); x.lpDirectory = dir.c_str();
    ShellExecuteExW(&x);
}
// Invokes the button with this caption inside the window. Runs on its own thread.
static bool lsInvoke(HWND w, const wchar_t* caption) {
    IUIAutomation* ui = 0; IUIAutomationElement* root = 0; IUIAutomationCondition* any = 0; IUIAutomationElementArray* all = 0;
    bool done = false;
    typedef void(WINAPI* FreeStr)(BSTR);
    const FreeStr freeStr = (FreeStr)(void*)GetProcAddress(LoadLibraryW(L"oleaut32.dll"), "SysFreeString");
    if (SUCCEEDED(CoCreateInstance(__uuidof(CUIAutomation), 0, CLSCTX_INPROC_SERVER, __uuidof(IUIAutomation), (void**)&ui)) &&
        SUCCEEDED(ui->ElementFromHandle(w, &root)) && root && SUCCEEDED(ui->CreateTrueCondition(&any)) &&
        SUCCEEDED(root->FindAll(TreeScope_Descendants, any, &all)) && all) {
        int n = 0; all->get_Length(&n);
        for (int i = 0; i < n && !done; i++) {
            IUIAutomationElement* e = 0; BSTR name = 0; CONTROLTYPEID type = 0;
            if (FAILED(all->GetElement(i, &e)) || !e) continue;
            e->get_CurrentControlType(&type); e->get_CurrentName(&name);
            if (type == UIA_ButtonControlTypeId && name && !_wcsicmp(name, caption)) {
                IUnknown* u = 0; IUIAutomationInvokePattern* press = 0;
                if (SUCCEEDED(e->GetCurrentPattern(UIA_InvokePatternId, &u)) && u && SUCCEEDED(u->QueryInterface(__uuidof(IUIAutomationInvokePattern), (void**)&press)))
                    done = SUCCEEDED(press->Invoke());
                drop(press); drop(u);
            }
            if (name && freeStr) freeStr(name);
            drop(e);
        }
    }
    drop(all); drop(any); drop(root); drop(ui);
    return done;
}
static void lsClick(HWND game, HWND to) {
    CoInitializeEx(0, COINIT_MULTITHREADED);
    wchar_t caption[64] = L""; GetPrivateProfileStringW(L"lossless", L"button", L"Scale", caption, 64, ini().c_str());
    Sleep(700);                                          // let the game take the screen back first
    wstring note = L"Could not find Lossless Scaling's window";
    for (int attempt = 0; attempt < 30; attempt++, Sleep(500)) {
        const LsWins s = lsLook();
        if (!s.main) { if (!s.pid && attempt == 0) lsStart(); continue; }
        if (!IsWindowVisible(s.main)) { ShowWindowAsync(s.main, SW_SHOWMINNOACTIVE); Sleep(500); }
        if (attempt > 2 && IsIconic(s.main)) { ShowWindowAsync(s.main, SW_SHOWNOACTIVATE); Sleep(400); }   // some versions build no controls while minimized
        if (lsInvoke(s.main, caption)) {
            note = L"Scale pressed";
            ShowWindowAsync(s.main, SW_SHOWMINNOACTIVE);
            if (IsWindow(game) && GetForegroundWindow() != game) SetForegroundWindow(game);
            break;
        }
        note = L"No \"" + wstring(caption) + L"\" button found in Lossless Scaling";
    }
    auto* f = new std::function<void()>([note] { lsNote = note; });
    if (!PostMessageW(to, WM_APP + 2, 0, (LPARAM)f)) delete f;
    CoUninitialize();
}
static void lsPress() {
    if (lsPending || !IsWindow(gameWnd) || state != INGAME) return;
    lsPending = true; lsNote.clear(); lsEnd = GetTickCount64() + lsDelay * 1000ull;
    if (!lsPid()) std::thread(lsStart).detach();          // started now so it is ready when the countdown ends
    redraw();
}
static void lsTick() {
    static ULONGLONG seen_; static int shown = -1;
    if (lsPending) {
        if (state != INGAME) { lsPending = false; return; }
        const ULONGLONG now = GetTickCount64();
        if (now >= lsEnd) { lsPending = false; const HWND game = gameWnd; menuAct(0); std::thread(lsClick, game, win).detach(); return; }
        const int left = (int)((lsEnd - now + 999) / 1000);
        if (left != shown) { shown = left; redraw(); }
    }
    if (menuTheme == 7 && lsAdd && (state == MENU || state == INGAME) && !IsIconic(win) && GetTickCount64() - seen_ > 1000) {
        seen_ = GetTickCount64();
        const LsWins s = lsLook();
        if ((s.pid != 0) != lsRunning || s.scaling != lsScaling) { lsRunning = s.pid != 0; lsScaling = s.scaling; redraw(); }
        static ULONGLONG listed; if (seen_ - listed > 3000) { listed = seen_; listOutputs(); redraw(); }
    } else if (menuTheme == 7 && (state == MENU || state == INGAME) && !IsIconic(win) && GetTickCount64() - seen_ > 3000) {
        seen_ = GetTickCount64(); listOutputs(); redraw();
    }
}
