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
static wstring ask(const wchar_t* file, const wchar_t* sec, const wchar_t* key) {
    wchar_t v[256]; GetPrivateProfileStringW(sec, key, L"", v, 256, (data() + file).c_str()); return v;
}
static std::string http(const wstring& url, const wstring& header = L"", const char* post = 0) {
    URL_COMPONENTS u{sizeof u}; wchar_t host[256], path[2048];
    u.lpszHostName = host; u.dwHostNameLength = 256; u.lpszUrlPath = path; u.dwUrlPathLength = 2048;
    wchar_t extra[1024]; u.lpszExtraInfo = extra; u.dwExtraInfoLength = 1024;
    std::string out;
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u)) return out;
    // Hidden setting: data\settings.ini [proxy]. A set proxy is never bypassed on failure.
    wstring h = host, proxy;
    if (h.find(L"steamgriddb") != wstring::npos) proxy = ask(L"settings.ini", L"proxy", L"steamgrid");
    if (h.find(L"igdb") != wstring::npos || h.find(L"twitch") != wstring::npos) proxy = ask(L"settings.ini", L"proxy", L"igdb");
    HINTERNET s = WinHttpOpen(L"GameLauncher", proxy.empty() ? WINHTTP_ACCESS_TYPE_DEFAULT_PROXY : WINHTTP_ACCESS_TYPE_NAMED_PROXY,
                              proxy.empty() ? WINHTTP_NO_PROXY_NAME : proxy.c_str(), WINHTTP_NO_PROXY_BYPASS, 0), c = s ? WinHttpConnect(s, host, u.nPort, 0) : 0;
    HINTERNET r = c ? WinHttpOpenRequest(c, post ? L"POST" : L"GET", (wstring(path) + extra).c_str(), 0, 0, 0, WINHTTP_FLAG_SECURE) : 0;
    DWORD code = 0, len = sizeof code;
    if (r && WinHttpSendRequest(r, header.empty() ? 0 : header.c_str(), header.empty() ? 0 : (DWORD)-1, (LPVOID)post, post ? (DWORD)strlen(post) : 0, post ? (DWORD)strlen(post) : 0, 0) && WinHttpReceiveResponse(r, 0) &&
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, 0, &code, &len, 0) && code < 300) {
        char buf[16384]; DWORD n = 0;
        while (WinHttpReadData(r, buf, sizeof buf, &n) && n) out.append(buf, n);
    }
    if (r) WinHttpCloseHandle(r); if (c) WinHttpCloseHandle(c); if (s) WinHttpCloseHandle(s);
    return out;
}
static J parseText(const std::string& t) {
    wstring w(MultiByteToWideChar(CP_UTF8, 0, t.data(), (int)t.size(), 0, 0), 0);
    MultiByteToWideChar(CP_UTF8, 0, t.data(), (int)t.size(), &w[0], (int)w.size());
    const wchar_t* p = w.c_str(); return json(p);
}
static J getJson(const wstring& url, const wstring& header = L"") { return parseText(http(url, header)); }
static bool hasIgdb() { return !ask(L"keys.ini", L"igdb", L"id").empty() && !ask(L"keys.ini", L"igdb", L"secret").empty(); }
static J igdb(const std::string& query) {
    wstring id = ask(L"keys.ini", L"igdb", L"id");
    J t = parseText(http(L"https://id.twitch.tv/oauth2/token?grant_type=client_credentials&client_id=" + id +
                         L"&client_secret=" + ask(L"keys.ini", L"igdb", L"secret"), L"", ""));
    wstring token = t[L"access_token"].s;
    if (token.empty()) return J();
    return parseText(http(L"https://api.igdb.com/v4/games", L"Client-ID: " + id + L"\r\nAuthorization: Bearer " + token, query.c_str()));
}
static J igdbSearch(const wstring& name) {
    std::string u(WideCharToMultiByte(CP_UTF8, 0, name.c_str(), (int)name.size(), 0, 0, 0, 0), 0);
    WideCharToMultiByte(CP_UTF8, 0, name.c_str(), (int)name.size(), &u[0], (int)u.size(), 0, 0);
    u.erase(std::remove(u.begin(), u.end(), '"'), u.end()); u.erase(std::remove(u.begin(), u.end(), '\\'), u.end());
    return igdb("search \"" + u + "\"; fields name; limit 15;");
}
static bool save(const wstring& url, const wstring& file) {
    std::string t = http(url); if (t.empty()) return false;
    HANDLE h = CreateFileW(file.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD n; WriteFile(h, t.data(), (DWORD)t.size(), &n, 0); CloseHandle(h); return true;
}
// Resizes a stored image to its target width with WIC's high-quality filter.
static void shrinkImage(const wstring& path, int col) {
    UINT limit = col == 4 ? maxCover : col == 19 ? maxWide : col == 5 ? maxBg : col == 20 ? maxLogo : maxIcon;
    CoInitializeEx(0, COINIT_MULTITHREADED);
    IWICImagingFactory* fac = 0; IWICBitmapDecoder* d = 0; IWICBitmapFrameDecode* f = 0; IWICBitmapScaler* sc = 0;
    IWICStream* st = 0; IWICBitmapEncoder* e = 0; IWICBitmapFrameEncode* out = 0;
    wstring low = path, temp = path + L".tmp"; CharLowerW(&low[0]);
    bool jpg = low.find(L".jpg") != wstring::npos || low.find(L".jpeg") != wstring::npos, png = low.find(L".png") != wstring::npos, ok = false;
    UINT w = 0, hh = 0;
    if ((jpg || png) && SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, 0, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (void**)&fac)) &&
        SUCCEEDED(fac->CreateDecoderFromFilename(path.c_str(), 0, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &d)) && SUCCEEDED(d->GetFrame(0, &f)) &&
        SUCCEEDED(f->GetSize(&w, &hh)) && w > limit) {
        hh = std::max(1u, (UINT)((ULONGLONG)hh * limit / w));
        ok = SUCCEEDED(fac->CreateBitmapScaler(&sc)) && SUCCEEDED(sc->Initialize(f, limit, hh, WICBitmapInterpolationModeFant)) &&
             SUCCEEDED(fac->CreateStream(&st)) && SUCCEEDED(st->InitializeFromFilename(temp.c_str(), GENERIC_WRITE)) &&
             SUCCEEDED(fac->CreateEncoder(jpg ? GUID_ContainerFormatJpeg : GUID_ContainerFormatPng, 0, &e)) &&
             SUCCEEDED(e->Initialize(st, WICBitmapEncoderNoCache)) && SUCCEEDED(e->CreateNewFrame(&out, 0)) && SUCCEEDED(out->Initialize(0)) &&
             SUCCEEDED(out->WriteSource(sc, 0)) && SUCCEEDED(out->Commit()) && SUCCEEDED(e->Commit());
    }
    drop(out); drop(e); drop(st); drop(sc); drop(f); drop(d); drop(fac);
    if (ok) MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING); else DeleteFileW(temp.c_str());
    CoUninitialize();
}
struct Art { wstring url, thumb, size, file; bool wide; };
static std::vector<std::pair<wstring, wstring>> hits;   // SteamGridDB id, name
static std::vector<Art> arts;
static wstring keyword, status;
static int hit, section = 1, filter, pageAt, scrapeGen, listId;
static const wchar_t* sections[] = {L"Details", L"Cover", L"Background", L"Logo", L"Icon"};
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
static void thumbs() {                      // fetch only what is on screen and not cached yet
    if (!pageAt) srcSize.clear();
    std::vector<Art> list = arts; int from = pageAt, id = listId;
    wstring dir = data() + L"cache\\"; CreateDirectoryW(dir.c_str(), 0);
    net([=]() mutable {
        for (int i = from; i < from + 8 && i < (int)list.size(); i++) if (list[i].file.empty()) {
            wstring f = dir + L"t" + std::to_wstring(id) + L"_" + std::to_wstring(i);
            if (save(list[i].thumb, f)) list[i].file = f;
        }
        return [=] { arts = list; };
    });
}
static void scrollArt(int rows) {
    int next = std::max(0, std::min(pageAt + rows * 4, std::max(0, ((int)arts.size() - 5) / 4 * 4)));
    if (next != pageAt) { pageAt = next; thumbs(); redraw(); }
}
static J steamDetails(const wstring& id) { return getJson(L"https://store.steampowered.com/api/appdetails?l=en&appids=" + id)[id.c_str()][L"data"]; }
static wstring steamId(const wstring& name) {
    J r = getJson(L"https://store.steampowered.com/api/storesearch/?cc=us&l=en&term=" + urlText(name));
    return r[L"items"].a.empty() ? L"" : r[L"items"].a[0][L"id"].s;
}
static std::vector<Art> sgdbArt(int sec, const wstring& id, const wstring& auth) {
    const wchar_t* kind[] = {L"", L"grids", L"heroes", L"logos", L"icons"};
    std::vector<Art> list;
    for (int page = 0; page < 5; page++) {          // the API returns 50 at a time
        J r = getJson(L"https://www.steamgriddb.com/api/v2/" + wstring(kind[sec]) + L"/game/" + id + L"?types=static&page=" + std::to_wstring(page), auth);
        for (auto& x : r[L"data"].a) {
            int w = _wtoi(x[L"width"].s.c_str()), hh = _wtoi(x[L"height"].s.c_str());
            list.push_back({x[L"url"].s, x[L"thumb"].s, std::to_wstring(w) + L" x " + std::to_wstring(hh), L"", w > hh});
        }
        if (r[L"data"].a.size() < 50) break;
    }
    return list;
}
static std::vector<Art> artList(int sec, int from, const wstring& id, const wstring& name, const wstring& auth) {
        std::vector<Art> all;
        auto add = [&](const wstring& url, const wstring& thumb, const wchar_t* size, bool wide) { all.push_back({url, thumb, size, L"", wide}); };
        if (from == 0 && !id.empty()) all = sgdbArt(sec, id, auth);
        if (from == 1) {
            wstring sid = steamId(name), base = L"https://cdn.cloudflare.steamstatic.com/steam/apps/" + sid + L"/";
            if (!sid.empty()) {
                if (sec == 1) { add(base + L"library_600x900_2x.jpg", base + L"library_600x900.jpg", L"1200 x 1800", false); add(base + L"header.jpg", base + L"header.jpg", L"460 x 215", true); add(base + L"capsule_616x353.jpg", base + L"capsule_616x353.jpg", L"616 x 353", true); }
                if (sec == 3) add(base + L"logo.png", base + L"logo.png", L"", true);
                if (sec == 2) {
                    add(base + L"library_hero.jpg", base + L"library_hero.jpg", L"3840 x 1240", true);
                    J d = steamDetails(sid);
                    for (auto& x : d[L"screenshots"].a) add(x[L"path_full"].s, x[L"path_thumbnail"].s, L"1920 x 1080", true);
                }
            }
        }
        if (from == 2 && (sec == 1 || sec == 2) && hasIgdb()) {
            J m = igdbSearch(name);
            J r = m.a.empty() ? J() : igdb("fields cover.image_id,artworks.image_id,screenshots.image_id; where id = " + std::to_string(_wtoi(m.a[0][L"id"].s.c_str())) + ";");
            wstring base = L"https://images.igdb.com/igdb/image/upload/";
            auto img = [&](const J& x, const wchar_t* full, const wchar_t* small, const wchar_t* size, bool wide) {
                wstring file = x[L"image_id"].s; if (file.empty()) return;
                add(base + full + L"/" + file + L".jpg", base + small + L"/" + file + L".jpg", size, wide);
            };
            if (!r.a.empty()) {
                if (sec == 1) img(r.a[0][L"cover"], L"t_cover_big_2x", L"t_cover_big", L"528 x 748", false);
                else for (auto key : {L"artworks", L"screenshots"}) for (auto& x : r.a[0][key].a) img(x, L"t_1080p", L"t_screenshot_med", L"", true);
            }
        }
        return all;
}
static void loadArt() {
    arts.clear(); pageAt = 0; listId++; clearThumbs(); ++scrapeGen; status = L""; redraw();
    if (!section || (hits.empty() && !srcArt)) return;
    wstring id = hits.empty() ? L"" : hits[hit].first, name = hits.empty() ? keyword : hits[hit].second, auth = L"Authorization: Bearer " + sgdbKey();
    int sec = section, fl = filter, from = srcArt;
    net([=] {
        std::vector<Art> list, all = artList(sec, from, id, name, auth);
        for (auto& a : all) if (sec != 1 || !fl || (fl == 2) == a.wide) list.push_back(a);
        return [=] { arts = list; if (list.empty()) status = L"No images from this source"; else { status = std::to_wstring(list.size()) + L" images"; thumbs(); } };
    });
}
static void search() {
    hits.clear(); arts.clear(); hit = 0; clearThumbs();
    wstring q = urlText(keyword), auth = L"Authorization: Bearer " + sgdbKey(), name = keyword; bool steam = !section;
    if (steam && hasIgdb()) {
        net([=] {
            J r = igdbSearch(name);
            std::vector<std::pair<wstring, wstring>> list;
            for (auto& x : r.a) list.push_back({x[L"id"].s, x[L"name"].s});
            return [=] { hits = list; if (list.empty()) status = L"IGDB: nothing found (check keys or proxy)"; };
        });
        return;
    }
    net([=] {
        J r = getJson(steam ? L"https://store.steampowered.com/api/storesearch/?cc=us&l=en&term=" + q
                            : L"https://www.steamgriddb.com/api/v2/search/autocomplete/" + q, steam ? L"" : auth);
        std::vector<std::pair<wstring, wstring>> list;
        for (auto& x : r[steam ? L"items" : L"data"].a) list.push_back({x[L"id"].s, x[L"name"].s});
        return [=] { hits = list; if (list.empty()) status = L"Nothing found"; if (!steam) loadArt(); };
    });
}
// First match from whichever details source is in use.
static wstring detailsId(const wstring& name) {
    if (!hasIgdb()) return steamId(name);
    J r = igdbSearch(name); return r.a.empty() ? L"" : r.a[0][L"id"].s;
}
static std::vector<std::pair<int, wstring>> detailsOf(const wstring& id, bool useIgdb = hasIgdb()) {
    if (useIgdb) {
        J r = igdb("fields summary,genres.name,platforms.name,first_release_date,involved_companies.developer,involved_companies.publisher,involved_companies.company.name; where id = " +
                   std::to_string(_wtoi(id.c_str())) + ";");
        J g = r.a.empty() ? J() : r.a[0];
        auto add = [](wstring& to, const wstring& v) { to += (to.empty() ? L"" : L", ") + v; };
        wstring genres, platforms, dev, pub, date;
        for (auto& x : g[L"genres"].a) add(genres, x[L"name"].s);
        for (auto& x : g[L"platforms"].a) add(platforms, x[L"name"].s);
        for (auto& x : g[L"involved_companies"].a) {
            if (x[L"developer"].s == L"true") add(dev, x[L"company"][L"name"].s);
            if (x[L"publisher"].s == L"true") add(pub, x[L"company"][L"name"].s);
        }
        if (!g[L"first_release_date"].s.empty()) {
            ULONGLONG t = (_wtoi64(g[L"first_release_date"].s.c_str()) + 11644473600LL) * 10000000ULL;
            FILETIME f{(DWORD)t, (DWORD)(t >> 32)}; SYSTEMTIME s; wchar_t d[16];
            if (FileTimeToSystemTime(&f, &s)) { wsprintfW(d, L"%04d-%02d-%02d", s.wYear, s.wMonth, s.wDay); date = d; }
        }
        return {{7, g[L"summary"].s}, {10, platforms}, {11, genres}, {12, dev}, {13, pub}, {14, date}};
    }
    J d = steamDetails(id);
    auto join = [](const J& l, const wchar_t* k) { wstring r; for (auto& x : l.a) r += (r.empty() ? L"" : L", ") + (k ? x[k].s : x.s); return r; };
    return {{7, d[L"short_description"].s}, {11, join(d[L"genres"], L"description")},
        {12, join(d[L"developers"], 0)}, {13, join(d[L"publishers"], 0)}, {14, d[L"release_date"][L"date"].s}};
}
static void setFields(int game, const std::vector<std::pair<int, wstring>>& v) {
    for (auto& x : v) for (auto& f : fields) if (f.col == x.first && !x.second.empty()) { games[game].f[f.col] = x.second; put(game, f.key, x.second); }
}
static void applyDetails() {
    if (hits.empty()) return;
    wstring id = hits[hit].first; int game = sel;
    net([=] { auto v = detailsOf(id); return [=] { setFields(game, v); status = v[0].second.empty() ? L"No details returned" : L"Details applied"; }; });
}
static void autoDownload(int game, wstring name, int mask) {
    mediaDir(game); autoBusy = true; status = L"Downloading...";
    wstring rel = L"art\\" + folderName(game) + L"\\", root = data(), auth = L"Authorization: Bearer " + sgdbKey();
    std::thread([=, to = win] {
        std::vector<std::pair<int, wstring>> v;
        if (mask & 1) {                              // details provider preference
            bool useIgdb = pref[0] != 2 && hasIgdb();
            wstring id;
            if (useIgdb) { J r = igdbSearch(name); if (!r.a.empty()) id = r.a[0][L"id"].s; } else id = steamId(name);
            if (!id.empty()) v = detailsOf(id, useIgdb);
        }
        J r = getJson(L"https://www.steamgriddb.com/api/v2/search/autocomplete/" + urlText(name), auth);
        wstring id = r[L"data"].a.empty() ? L"" : r[L"data"].a[0][L"id"].s, stamp = std::to_wstring(GetTickCount64());
        const int cols[] = {0, 4, 19, 5, 20, 21}, secs[] = {0, 1, 1, 2, 3, 4}, limits[] = {0, maxCover, maxWide, maxBg, maxLogo, maxIcon};
        for (int part = 1; part < 6; part++) {
            if (!(mask >> part & 1)) continue;
            auto list = artList(secs[part], pref[part], id, name, auth);
            const Art* best = 0; long long score = 0;
            for (auto& a : list) {
                if (part == 1 && a.wide) continue;
                if (part == 2 && !a.wide) continue;
                long long w = _wtoi(a.size.c_str());
                long long s = !w ? -1000000 : resP[part] == 0 ? w : resP[part] == 2 ? -w : -std::llabs(w - limits[part]);
                if (!best || s > score) { best = &a; score = s; }
            }
            if (!best) continue;
            wstring clean = best->url.substr(0, best->url.find(L'?'));
            size_t dot = clean.find_last_of(L'.');
            wstring file = rel + stamp + L"_" + std::to_wstring(cols[part]) + (dot == wstring::npos ? L"" : clean.substr(dot));
            if (save(best->url, root + file)) { shrinkImage(root + file, cols[part]); v.push_back({cols[part], file}); }
        }
        auto* f = new std::function<void()>([=] { setFields(game, v); freeArt(); autoBusy = false; status = v.empty() ? L"Nothing found" : L"Auto download finished"; redraw(); });
        if (!PostMessageW(to, WM_APP + 2, 0, (LPARAM)f)) delete f;
    }).detach();
}
static void fetchWeather() {
    wchar_t city[64];
    GetPrivateProfileStringW(L"weather", L"city", L"", city, 64, (data() + L"settings.ini").c_str());
    if (!*city) return;
    std::thread([q = urlText(city), to = win] {
        J g = getJson(L"https://geocoding-api.open-meteo.com/v1/search?count=1&name=" + q);
        if (g[L"results"].a.empty()) return;
        const J& p = g[L"results"].a[0];
        J w = getJson(L"https://api.open-meteo.com/v1/forecast?current=temperature_2m,weather_code&latitude=" + p[L"latitude"].s + L"&longitude=" + p[L"longitude"].s);
        const J& c = w[L"current"];
        if (c[L"temperature_2m"].s.empty()) return;
        int code = _wtoi(c[L"weather_code"].s.c_str());
        const wchar_t* icon = code == 0 ? L"\u2600" : code < 50 ? L"\u2601" : (code >= 71 && code <= 77) ? L"\u2744" : code >= 95 ? L"\u26A1" : L"\u2602";
        wstring t = wstring(icon) + L" " + std::to_wstring((int)(_wtof(c[L"temperature_2m"].s.c_str()) + .5)) + L"\u00B0C";
        auto* f = new std::function<void()>([t] { weather = t; redraw(); });
        if (!PostMessageW(to, WM_APP + 2, 0, (LPARAM)f)) delete f;
    }).detach();
}
static void applyArt(const Art& a) {
    const wchar_t* key = section == 1 ? (a.wide ? L"coverwide" : L"cover") : section == 2 ? L"background" : section == 3 ? L"logo" : L"icon";
    wstring clean = a.url.substr(0, a.url.find(L'?'));       // "?t=123" is not part of a file name
    size_t dot = clean.find_last_of(L'.');
    mediaDir(sel);
    wstring rel = L"art\\" + folderName(sel) + L"\\" + std::to_wstring(GetTickCount64()) + L"_" + key + (dot == wstring::npos ? L"" : clean.substr(dot));
    wstring url = a.url, file = data() + rel; int game = sel;
    net([=] {
        bool ok = save(url, file);
        if (ok) shrinkImage(file, !wcscmp(key, L"cover") ? 4 : !wcscmp(key, L"coverwide") ? 19 : !wcscmp(key, L"background") ? 5 : !wcscmp(key, L"logo") ? 20 : 21);
        return [=] {
            status = ok ? L"Saved as " + wstring(key) : L"Download failed";
            if (ok) for (auto& f : fields) if (!wcscmp(f.key, key)) { games[game].f[f.col] = rel; put(game, f.key, rel); freeArt(); }
        };
    });
}
static void scrape() { listId = (int)GetTickCount64(); keyword = games[sel].f[0]; hits.clear(); arts.clear(); status = L""; go(SCRAPE); item = 0; search(); }
static void scrapeCommit() {
    editing = false;
    if (item == 0) keyword = draft;
    else WritePrivateProfileStringW(L"sgdb", L"key", draft.c_str(), (data() + L"keys.ini").c_str());
    search();
}
static void scrapeConfirm() {
    if (editing) scrapeCommit();
    else if (item == 0) { draft = keyword; editing = true; redraw(); }
    else if (item == 2 && !section) applyDetails();
    else if (item == 3) autoDownload(sel, keyword, 63);
    else if (item >= 5 && pageAt + item - 5 < (int)arts.size()) applyArt(arts[pageAt + item - 5]);
}
static void scrapeNav(int dx, int dy) {
    if (editing) return;
    int shown = std::min(8, (int)arts.size() - pageAt);
    if (item >= 5) {
        int next = item + dx + dy * 4;
        if (next < 5) { if (pageAt) scrollArt(-1); else item = 4; }
        else if (next - 5 >= shown) { if (dy > 0) scrollArt(1); }
        else item = next;
    } else if (dy) item = (dy > 0 && item == 4) ? (shown > 0 ? 5 : 4) : std::max(0, item + dy);
    else if (item == 1) { srcArt = (srcArt + dx + 3) % 3; loadArt(); }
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
        L"",
        L"Game:  " + (hits.empty() ? wstring(L"-") : L"< " + hits[hit].second + L" >") + (!section ? L"   (A applies details)" : L""),
        L"Show:  < " + wstring(sections[section]) + L" >     (A = auto download everything)", L"Cover filter:  < " + wstring(filters[filter]) + L" >"};
    for (int i = 0; i < 5; i++) {
        float y = 100 + i * 48.f;
        if (i == 1) {
            const wchar_t* from[] = {L"SteamGridDB", L"Steam", L"IGDB"};
            for (int n = 0; n < 3; n++) {
                float x = 80 + n * 260.f;
                fill({x, y, x + 250, y + 42}, n == srcArt ? accent : 0x2b2b2b, 1);
                if (item == 1 && n == srcArt) { b->SetColor(D2D1::ColorF(0xffffff)); rt->DrawRectangle({x, y, x + 250, y + 42}, b, 3); }
                text(from[n], 22, true, n == srcArt ? 0x141414 : 0xf5f5f5, {x + 40, y + 6, x + 250, y + 42});
            }
            continue;
        }
        fill({80, y, W - 80, y + 42}, i == item ? accent : 0x2b2b2b, 1);
        text(rows[i], 22, false, i == item ? 0x141414 : 0xf5f5f5, {96, y + 6, W - 96, y + 42});
    }
    for (int i = 0; i < 8 && pageAt + i < (int)arts.size(); i++) {
        float x = 80 + (i % 4) * 445.f, y = 350 + (i / 4) * 330.f;
        fill({x, y, x + 425, y + 310}, 0x2b2b2b, 1);
        if (covers.count(900000 + pageAt + i) && covers[900000 + pageAt + i]) {
            D2D1_SIZE_F z = covers[900000 + pageAt + i]->GetSize();
            float m = std::min(405 / z.width, 260 / z.height), w2 = z.width * m / 2, h2 = z.height * m / 2;
            rt->DrawBitmap(covers[900000 + pageAt + i], D2D1::RectF(x + 212 - w2, y + 138 - h2, x + 212 + w2, y + 138 + h2));
        }
        text(arts[pageAt + i].size.empty() ? srcSize[900000 + pageAt + i] : arts[pageAt + i].size, 20, false, 0xf5f5f5, {x + 12, y + 276, x + 420, y + 308});
        if (item == 5 + i) { b->SetColor(D2D1::ColorF(accent)); rt->DrawRectangle({x, y, x + 425, y + 310}, b, 5); }
    }
    text(status, 22, false, accent, {260, 1031, W - 80, 1065});
    hintsRight(W, {{Btn::B, L"Back", -1}});
}
// Extensions: extensions\\<folder>\\extension.json. Delete the folder to detach one.
static wstring findExtension(const wchar_t* type) {
    wstring root = here() + L"extensions\\", out; WIN32_FIND_DATAW f;
    HANDLE h = FindFirstFileW((root + L"*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || f.cFileName[0] == L'.') continue;
        wstring dir = root + f.cFileName + L"\\";
        HANDLE x = CreateFileW((dir + L"extension.json").c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
        if (x == INVALID_HANDLE_VALUE) continue;
        std::string t(4096, 0); DWORD n = 0; ReadFile(x, &t[0], 4096, &n, 0); CloseHandle(x); t.resize(n);
        J j = parseText(t);
        if (j[L"type"].s == type && !j[L"run"].s.empty()) out = dir + j[L"run"].s;
    } while (out.empty() && FindNextFileW(h, &f));
    FindClose(h); return out;
}
static HANDLE extProc;
static wstring extId;
static void extensionDone() {
    if (!extProc || WaitForSingleObject(extProc, 0) != WAIT_OBJECT_0) return;
    CloseHandle(extProc); extProc = 0;
    HANDLE x = CreateFileW((data() + L"cache\\times.txt").c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (x == INVALID_HANDLE_VALUE) return;
    char t[64] = {}; DWORD n = 0; ReadFile(x, t, 63, &n, 0); CloseHandle(x);
    wstring v(t, t + n);
    WritePrivateProfileStringW(L"hltb", extId.c_str(), v.c_str(), (data() + L"ttb.ini").c_str());
    redraw();
}
static void runExtension(int game) {
    static std::map<wstring, bool> tried;
    wstring id = games[game].id, name = games[game].f[0];
    wchar_t v[64];
    if (extProc || tried[id] || GetPrivateProfileStringW(L"hltb", id.c_str(), L"", v, 64, (data() + L"ttb.ini").c_str())) return;
    tried[id] = true;
    wstring script = findExtension(L"times");
    if (script.empty()) return;
    CreateDirectoryW((data() + L"cache").c_str(), 0);
    wstring out = data() + L"cache\\times.txt"; DeleteFileW(out.c_str());
    name.erase(std::remove(name.begin(), name.end(), L'"'), name.end());
    wstring args = L"-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"" + script + L"\" -Name \"" + name + L"\" -Out \"" + out + L"\"";
    SHELLEXECUTEINFOW e{sizeof e};
    e.fMask = SEE_MASK_NOCLOSEPROCESS; e.lpFile = L"powershell.exe"; e.lpParameters = args.c_str(); e.nShow = SW_HIDE;
    if (ShellExecuteExW(&e)) { extProc = e.hProcess; extId = id; }
}
// Time to beat from IGDB, cached in data\\ttb.ini as seconds.
static void fetchTimes(int game) {
    if (timeSource == 2) return;
    if (timeSource == 0) { runExtension(game); return; }
    static std::map<wstring, bool> tried;
    wstring id = games[game].id, name = games[game].f[0], file = data() + L"ttb.ini";
    if (tried[id] || !hasIgdb()) return;
    tried[id] = true;
    wchar_t v[64]; if (GetPrivateProfileStringW(L"ttb", id.c_str(), L"", v, 64, file.c_str())) return;
    std::thread([=, to = win] {
        J m = igdbSearch(name); if (m.a.empty()) return;
        std::string q = "fields hastily,normally,completely; where game_id = " + std::to_string(_wtoi(m.a[0][L"id"].s.c_str())) + ";";
        wstring cid = ask(L"keys.ini", L"igdb", L"id");
        J t = parseText(http(L"https://id.twitch.tv/oauth2/token?grant_type=client_credentials&client_id=" + cid + L"&client_secret=" + ask(L"keys.ini", L"igdb", L"secret"), L"", ""));
        J r = parseText(http(L"https://api.igdb.com/v4/game_time_to_beats", L"Client-ID: " + cid + L"\r\nAuthorization: Bearer " + t[L"access_token"].s, q.c_str()));
        J g = r.a.empty() ? J() : r.a[0];
        auto num = [&](const wchar_t* k) { return g[k].s.empty() ? wstring(L"0") : g[k].s; };
        wstring out = num(L"hastily") + L"," + num(L"normally") + L"," + num(L"completely");
        auto* f = new std::function<void()>([=] { WritePrivateProfileStringW(L"ttb", id.c_str(), out.c_str(), file.c_str()); redraw(); });
        if (!PostMessageW(to, WM_APP + 2, 0, (LPARAM)f)) delete f;
    }).detach();
}
