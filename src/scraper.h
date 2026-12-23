// In-app scraper: Steam store for details (no key), SteamGridDB for art (API key).
struct J {
    wstring s; std::vector<J> a; std::map<wstring, J> o;
    const J& operator[](const wchar_t* k) const { static const J none; auto i = o.find(k); return i == o.end() ? none : i->second; }
};
static J json(const wchar_t*& p, int depth = 0) {
    J j; auto skip = [&] { while (*p && wcschr(L" \t\r\n,:", *p)) p++; };
    auto str = [&] {
        wstring r;
        for (p++; *p && *p != L'"'; p++) {
            if (*p == L'\\' && p[1]) {
                p++;
                if (*p == L'u' && wcslen(p) > 4) { r += (wchar_t)wcstoul(wstring(p + 1, 4).c_str(), 0, 16); p += 4; continue; }
                if (*p == L'n' || *p == L'r' || *p == L't') { r += L' '; continue; }
            }
            r += *p;
        }
        if (*p) p++;
        return r;
    };
    skip(); if (depth > 12) return j;
    if (*p == L'{') { p++; skip(); while (*p == L'"') { wstring k = str(); j.o[k] = json(p, depth + 1); skip(); } if (*p) p++; }
    else if (*p == L'[') { p++; skip(); while (*p && *p != L']') { auto at = p; j.a.push_back(json(p, depth + 1)); skip(); if (p == at) break; } if (*p) p++; }
    else if (*p == L'"') j.s = str();
    else while (*p && !wcschr(L" \t\r\n,:]}", *p)) j.s += *p++;
    return j;
}
static std::string http(const wstring& url, const wstring& header = L"") {
    URL_COMPONENTS u{sizeof u}; wchar_t host[256], path[2048];
    u.lpszHostName = host; u.dwHostNameLength = 256; u.lpszUrlPath = path; u.dwUrlPathLength = 2048;
    wchar_t extra[1024]; u.lpszExtraInfo = extra; u.dwExtraInfoLength = 1024;
    std::string out;
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u)) return out;
    HINTERNET s = WinHttpOpen(L"GameLauncher", 0, 0, 0, 0), c = s ? WinHttpConnect(s, host, u.nPort, 0) : 0;
    HINTERNET r = c ? WinHttpOpenRequest(c, L"GET", (wstring(path) + extra).c_str(), 0, 0, 0, WINHTTP_FLAG_SECURE) : 0;
    if (r && WinHttpSendRequest(r, header.empty() ? 0 : header.c_str(), (DWORD)-1, 0, 0, 0, 0) && WinHttpReceiveResponse(r, 0)) {
        char buf[16384]; DWORD n = 0;
        while (WinHttpReadData(r, buf, sizeof buf, &n) && n) out.append(buf, n);
    }
    if (r) WinHttpCloseHandle(r); if (c) WinHttpCloseHandle(c); if (s) WinHttpCloseHandle(s);
    return out;
}
static J getJson(const wstring& url, const wstring& header = L"") {
    std::string t = http(url, header);
    wstring w(MultiByteToWideChar(CP_UTF8, 0, t.data(), (int)t.size(), 0, 0), 0);
    MultiByteToWideChar(CP_UTF8, 0, t.data(), (int)t.size(), &w[0], (int)w.size());
    const wchar_t* p = w.c_str(); return json(p);
}
static bool save(const wstring& url, const wstring& file) {
    std::string t = http(url); if (t.empty()) return false;
    HANDLE h = CreateFileW(file.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD n; WriteFile(h, t.data(), (DWORD)t.size(), &n, 0); CloseHandle(h); return true;
}
struct Art { wstring url, thumb, size, file; bool wide; };
static std::vector<std::pair<wstring, wstring>> hits;   // SteamGridDB id, name
static std::vector<Art> arts;
static wstring keyword, status;
static int hit, section = 1, filter, pageAt, scrapeGen;
static const wchar_t* sections[] = {L"Details (Steam)", L"Cover", L"Background", L"Logo", L"Icon"};
static const wchar_t* filters[] = {L"All", L"Vertical", L"Horizontal"};
static wstring sgdbKey() { wchar_t v[128]; GetPrivateProfileStringW(L"sgdb", L"key", L"", v, 128, (data() + L"keys.ini").c_str()); return v; }
static wstring urlText(const wstring& s) {
    std::string u(WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), 0, 0, 0, 0), 0);
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), &u[0], (int)u.size(), 0, 0);
    wstring r; wchar_t hex[4];
    for (unsigned char c : u) if (isalnum(c)) r += c; else { wsprintfW(hex, L"%%%02X", c); r += hex; }
    return r;
}
// Runs `work` off the UI thread, then `done` on it. A newer request drops older results.
static void net(std::function<std::function<void()>()> work) {
    int g = ++scrapeGen; status = L"Loading..."; redraw();
    std::thread([=, to = win] {
        auto done = work();
        auto* f = new std::function<void()>([=] { if (g == scrapeGen) { status = L""; done(); redraw(); } });
        if (!PostMessageW(to, WM_APP + 2, 0, (LPARAM)f)) delete f;
    }).detach();
}
static void clearThumbs() { for (auto i = covers.begin(); i != covers.end();) if (i->first >= 900000) { drop(i->second); i = covers.erase(i); } else ++i; gen++; }
static void thumbs() {                      // download only the 8 on screen
    std::vector<Art> list = arts; int from = pageAt;
    wstring dir = data() + L"cache\\"; CreateDirectoryW(dir.c_str(), 0);
    clearThumbs();
    net([=]() mutable {
        for (int i = from; i < from + 8 && i < (int)list.size(); i++) {
            wstring f = dir + L"thumb" + std::to_wstring(i - from);
            list[i].file = save(list[i].thumb, f) ? f : L"";
        }
        return [=] { arts = list; clearThumbs(); };
    });
}
static void loadArt() {
    arts.clear(); pageAt = 0; clearThumbs(); ++scrapeGen; status = L""; redraw();
    if (!section || hits.empty()) return;
    wstring id = hits[hit].first, auth = L"Authorization: Bearer " + sgdbKey(); int sec = section, fl = filter;
    net([=] {
        const wchar_t* kind[] = {L"", L"grids", L"heroes", L"logos", L"icons"};
        J r = getJson(L"https://www.steamgriddb.com/api/v2/" + wstring(kind[sec]) + L"/game/" + id + L"?types=static", auth);
        std::vector<Art> list;
        for (auto& x : r[L"data"].a) {
            int w = _wtoi(x[L"width"].s.c_str()), h = _wtoi(x[L"height"].s.c_str());
            bool wide = w > h;
            if (sec == 1 && ((fl == 1 && wide) || (fl == 2 && !wide))) continue;
            list.push_back({x[L"url"].s, x[L"thumb"].s, std::to_wstring(w) + L" x " + std::to_wstring(h), L"", wide});
        }
        return [=] { arts = list; if (list.empty()) status = L"No images (check the key or filter)"; else thumbs(); };
    });
}
static void search() {
    hits.clear(); arts.clear(); hit = 0; clearThumbs();
    wstring q = urlText(keyword), auth = L"Authorization: Bearer " + sgdbKey(); bool steam = !section;
    net([=] {
        J r = getJson(steam ? L"https://store.steampowered.com/api/storesearch/?cc=us&l=en&term=" + q
                            : L"https://www.steamgriddb.com/api/v2/search/autocomplete/" + q, steam ? L"" : auth);
        std::vector<std::pair<wstring, wstring>> list;
        for (auto& x : r[steam ? L"items" : L"data"].a) list.push_back({x[L"id"].s, x[L"name"].s});
        return [=] { hits = list; if (list.empty()) status = L"Nothing found"; else if (!steam) loadArt(); };
    });
}
static void applyDetails() {
    if (hits.empty()) return;
    wstring id = hits[hit].first; int game = sel;
    net([=] {
        J d = getJson(L"https://store.steampowered.com/api/appdetails?l=en&appids=" + id)[id.c_str()][L"data"];
        auto join = [](const J& l, const wchar_t* k) { wstring r; for (auto& x : l.a) r += (r.empty() ? L"" : L", ") + (k ? x[k].s : x.s); return r; };
        std::vector<std::pair<int, wstring>> v = {{7, d[L"short_description"].s}, {11, join(d[L"genres"], L"description")},
            {12, join(d[L"developers"], 0)}, {13, join(d[L"publishers"], 0)}, {14, d[L"release_date"][L"date"].s}};
        return [=] {
            for (auto& x : v) for (auto& f : fields) if (f.col == x.first && !x.second.empty()) { games[game].f[f.col] = x.second; put(game, f.key, x.second); }
            status = v[0].second.empty() ? L"No details returned" : L"Details applied";
        };
    });
}
static void applyArt(const Art& a) {
    const wchar_t* key = section == 1 ? (a.wide ? L"coverwide" : L"cover") : section == 2 ? L"background" : section == 3 ? L"logo" : L"icon";
    size_t dot = a.url.find_last_of(L'.');
    mediaDir(sel);
    wstring rel = L"art\\" + folderName(sel) + L"\\" + std::to_wstring(GetTickCount64()) + L"_" + key + (dot == wstring::npos ? L"" : a.url.substr(dot));
    wstring url = a.url, file = data() + rel; int game = sel;
    net([=] {
        bool ok = save(url, file);
        return [=] {
            status = ok ? L"Saved as " + wstring(key) : L"Download failed";
            if (ok) for (auto& f : fields) if (!wcscmp(f.key, key)) { games[game].f[f.col] = rel; put(game, f.key, rel); freeArt(); }
        };
    });
}
static void scrape() { keyword = games[sel].f[0]; hits.clear(); arts.clear(); status = L""; go(SCRAPE); item = 0; search(); }
static void scrapeCommit() {
    editing = false;
    if (item == 0) keyword = draft;
    else WritePrivateProfileStringW(L"sgdb", L"key", draft.c_str(), (data() + L"keys.ini").c_str());
    search();
}
static void scrapeConfirm() {
    if (editing) scrapeCommit();
    else if (item < 2) { draft = item ? L"" : keyword; editing = true; redraw(); }
    else if (item == 2 && !section) applyDetails();
    else if (item >= 5 && pageAt + item - 5 < (int)arts.size()) applyArt(arts[pageAt + item - 5]);
}
static void scrapeNav(int dx, int dy) {
    if (editing) return;
    int shown = std::min(8, (int)arts.size() - pageAt);
    if (item >= 5) {
        int next = item + dx + dy * 4;
        if (next < 5) { if (pageAt) { pageAt -= 8; thumbs(); } else item = 4; }
        else if (next - 5 >= shown) { if (dy > 0 && pageAt + 8 < (int)arts.size()) { pageAt += 8; item = 5; thumbs(); } }
        else item = next;
    } else if (dy) item = (dy > 0 && item == 4) ? (shown > 0 ? 5 : 4) : std::max(0, item + dy);
    else if (item == 2 && !hits.empty()) { hit = (hit + dx + (int)hits.size()) % (int)hits.size(); loadArt(); }
    else if (item == 3) { bool steam = !section; section = (section + dx + 5) % 5; if (steam != !section) search(); else loadArt(); }
    else if (item == 4) { filter = (filter + dx + 3) % 3; loadArt(); }
    redraw();
}
static void drawScrape(float W, ID2D1SolidColorBrush* b) {
    auto fill = [&](D2D1_RECT_F r, UINT32 c, float a) { b->SetColor(D2D1::ColorF(c, a)); rt->FillRectangle(r, b); };
    fill({0, 0, W, 1080}, 0x1c1c1c, .97f);
    text(L"Download metadata: " + games[sel].f[0], 36, true, 0xf5f5f5, {80, 30, W - 200, 90});
    wstring rows[] = {L"Keyword:  " + (editing && item == 0 ? draft + L"_" : keyword),
        L"SteamGridDB key:  " + (editing && item == 1 ? wstring(draft.size(), L'*') + L"_" : wstring(sgdbKey().empty() ? L"not set" : L"saved")),
        L"Game:  " + (hits.empty() ? wstring(L"-") : L"< " + hits[hit].second + L" >") + (!section ? L"   (A applies details)" : L""),
        L"Show:  < " + wstring(sections[section]) + L" >", L"Cover filter:  < " + wstring(filters[filter]) + L" >"};
    for (int i = 0; i < 5; i++) {
        float y = 100 + i * 48.f;
        fill({80, y, W - 80, y + 42}, i == item ? accent : 0x2b2b2b, 1);
        text(rows[i], 22, false, i == item ? 0x141414 : 0xf5f5f5, {96, y + 6, W - 96, y + 42});
    }
    for (int i = 0; i < 8 && pageAt + i < (int)arts.size(); i++) {
        float x = 80 + (i % 4) * 445.f, y = 350 + (i / 4) * 330.f;
        fill({x, y, x + 425, y + 310}, 0x2b2b2b, 1);
        if (covers.count(900000 + i) && covers[900000 + i]) {
            D2D1_SIZE_F z = covers[900000 + i]->GetSize();
            float m = std::min(405 / z.width, 260 / z.height), w2 = z.width * m / 2, h2 = z.height * m / 2;
            rt->DrawBitmap(covers[900000 + i], D2D1::RectF(x + 212 - w2, y + 138 - h2, x + 212 + w2, y + 138 + h2));
        }
        text(arts[pageAt + i].size, 20, false, 0xf5f5f5, {x + 12, y + 276, x + 420, y + 308});
        if (item == 5 + i) { b->SetColor(D2D1::ColorF(accent)); rt->DrawRectangle({x, y, x + 425, y + 310}, b, 5); }
    }
    text(status, 22, false, accent, {260, 1031, W - 80, 1065});
    hint(80, Btn::B, L"Back");
}
