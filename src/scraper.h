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
    J r = igdb("search \"" + u + "\"; fields name,total_rating_count; limit 25;");
    auto rank = [&](const J& g) {
        wstring a = g[L"name"].s, b_ = name; CharUpperW(&a[0]); CharUpperW(&b_[0]);
        return (a == b_ ? 1000000 : 0) + _wtoi(g[L"total_rating_count"].s.c_str());
    };
    std::stable_sort(r.a.begin(), r.a.end(), [&](const J& x, const J& y) { return rank(x) > rank(y); });
    return r;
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
        J r = igdb("fields name,aggregated_rating,rating,age_ratings.*,age_ratings.organization.name,age_ratings.rating_category.rating,summary,genres.name,first_release_date,involved_companies.developer,involved_companies.publisher,involved_companies.company.name; where id = " +
                   std::to_string(_wtoi(id.c_str())) + ";");
        J g = r.a.empty() ? J() : r.a[0];
        auto add = [](wstring& to, const wstring& v) { to += (to.empty() ? L"" : L", ") + v; };
        wstring genres, dev, pub, date;
        for (auto& x : g[L"genres"].a) add(genres, x[L"name"].s);
        for (auto& x : g[L"involved_companies"].a) {
            if (x[L"developer"].s == L"true") add(dev, x[L"company"][L"name"].s);
            if (x[L"publisher"].s == L"true") add(pub, x[L"company"][L"name"].s);
        }
        if (!g[L"first_release_date"].s.empty()) {
            ULONGLONG t = (_wtoi64(g[L"first_release_date"].s.c_str()) + 11644473600LL) * 10000000ULL;
            FILETIME f{(DWORD)t, (DWORD)(t >> 32)}; SYSTEMTIME s; wchar_t d[16];
            if (FileTimeToSystemTime(&f, &s)) { wsprintfW(d, L"%04d-%02d-%02d", s.wYear, s.wMonth, s.wDay); date = d; }
        }
        wstring age;
        for (auto& x : g[L"age_ratings"].a) {
            wstring org = x[L"organization"][L"name"].s, r_ = x[L"rating_category"][L"rating"].s;
            if (org.empty()) { const wstring id_ = x[L"organization"].s.empty() ? x[L"category"].s : x[L"organization"].s; org = id_ == L"1" ? L"ESRB" : id_ == L"2" ? L"PEGI" : L""; }
            if (r_.empty()) {
                const wchar_t* old_[] = {L"", L"3", L"7", L"12", L"16", L"18", L"", L"E", L"E", L"E10", L"T", L"M", L"18"};
                const int n = _wtoi(x[L"rating"].s.c_str()); if (n > 0 && n < 13) r_ = old_[n];
            }
            if ((org == L"PEGI" || org == L"ESRB") && !r_.empty() && (age.empty() || org == L"PEGI")) age = org + L" " + r_;
        }
        auto score = [&](const wchar_t* k) { return g[k].s.empty() ? wstring() : std::to_wstring((int)(_wtof(g[k].s.c_str()) + .5)); };
        return {{0, g[L"name"].s}, {15, age}, {-1, score(L"aggregated_rating")}, {-2, score(L"rating")}, {7, g[L"summary"].s}, {11, genres}, {12, dev}, {13, pub}, {14, date}};
    }
    J d = steamDetails(id);
    auto join = [](const J& l, const wchar_t* k) { wstring r; for (auto& x : l.a) r += (r.empty() ? L"" : L", ") + (k ? x[k].s : x.s); return r; };
    const wstring need = d[L"required_age"].s;
    return {{0, d[L"name"].s}, {15, _wtoi(need.c_str()) > 0 ? L"PEGI " + need : L""}, {-1, d[L"metacritic"][L"score"].s}, {7, d[L"short_description"].s}, {11, join(d[L"genres"], L"description")},
        {12, join(d[L"developers"], 0)}, {13, join(d[L"publishers"], 0)}, {14, d[L"release_date"][L"date"].s}};
}
static void setFields(int game, std::vector<std::pair<int, wstring>> v) {
    for (auto& x : v) if (x.first == 0)                      // store titles without trademark signs
        x.second.erase(std::remove_if(x.second.begin(), x.second.end(), [](wchar_t c) { return c == 0x2122 || c == 0xAE || c == 0xA9; }), x.second.end());
    for (auto& x : v) if (x.first < 0 && !x.second.empty()) put(game, x.first == -1 ? L"critic" : L"score", x.second);
    for (auto& x : v) for (auto& f : fields) if (f.col == x.first && !x.second.empty()) { games[game].f[f.col] = x.second; put(game, f.key, x.second); }
}
static void applyDetails() {
    if (hits.empty()) return;
    wstring id = hits[hit].first; int game = sel;
    net([=] { auto v = detailsOf(id); return [=] { setFields(game, v); status = v.empty() ? L"No details returned" : L"Details applied"; }; });
}
static void autoDownload(int game, wstring name, int mask) {
    if (mask & 64) measureSize(game);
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
    wchar_t lat[32], lon[32];
    GetPrivateProfileStringW(L"weather", L"lat", L"", lat, 32, (data() + L"settings.ini").c_str());
    GetPrivateProfileStringW(L"weather", L"lon", L"", lon, 32, (data() + L"settings.ini").c_str());
    if (!*city && !(*lat && *lon)) return;
    std::thread([q = urlText(city), la = wstring(lat), lo = wstring(lon), to = win] {
        wstring y = la, x = lo;
        if (y.empty() || x.empty()) {
            J g = getJson(L"https://geocoding-api.open-meteo.com/v1/search?count=1&name=" + q);
            if (g[L"results"].a.empty()) return;
            y = g[L"results"].a[0][L"latitude"].s; x = g[L"results"].a[0][L"longitude"].s;
        }
        J w = getJson(L"https://api.open-meteo.com/v1/forecast?current=temperature_2m,weather_code&latitude=" + y + L"&longitude=" + x);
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

// ---------------- HowLongToBeat ----------------
// No public API: this follows what the howlongtobeatpy library does. Find the search address in the
// site's own script, ask it for a short-lived token, then search.
static std::string utf8(const wstring& w) {
    std::string r(WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), 0, 0, 0, 0), 0);
    if (!r.empty()) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &r[0], (int)r.size(), 0, 0);
    return r;
}
// One session for all three requests, so cookies carry over.
static std::string hltbGet(HINTERNET s, const wstring& path, const wstring& header, const std::string* post, DWORD& code) {
    std::string out; code = 0;
    HINTERNET c = WinHttpConnect(s, L"howlongtobeat.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET r = c ? WinHttpOpenRequest(c, post ? L"POST" : L"GET", path.c_str(), 0, 0, 0, WINHTTP_FLAG_SECURE) : 0;
    const wstring head = L"Referer: https://howlongtobeat.com/\r\nOrigin: https://howlongtobeat.com\r\n" + header;
    DWORD len = sizeof code;
    if (r && WinHttpSendRequest(r, head.c_str(), (DWORD)-1, post ? (LPVOID)post->data() : 0, post ? (DWORD)post->size() : 0, post ? (DWORD)post->size() : 0, 0) &&
        WinHttpReceiveResponse(r, 0) && WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, 0, &code, &len, 0) && code < 300) {
        char buf[16384]; DWORD n = 0;
        while (out.size() < 8u << 20 && WinHttpReadData(r, buf, sizeof buf, &n) && n) out.append(buf, n);
    }
    if (r) WinHttpCloseHandle(r); if (c) WinHttpCloseHandle(c);
    return out;
}
// fetch("/api/xxx", { ... method: "POST" ... })
static std::string hltbPath(const std::string& js) {
    for (size_t at = js.find("fetch("); at != std::string::npos; at = js.find("fetch(", at + 6)) {
        size_t p = at + 6;
        while (p < js.size() && isspace((unsigned char)js[p])) p++;
        if (p >= js.size() || (js[p] != '"' && js[p] != '\'') || js.compare(p + 1, 5, "/api/")) continue;
        size_t q = p + 6;
        while (q < js.size() && (isalnum((unsigned char)js[q]) || js[q] == '_' || js[q] == '/')) q++;
        std::string path = js.substr(p + 1, q - p - 1);
        const size_t quote = js.find_first_of("\"'", q), open = quote == std::string::npos ? quote : js.find('{', quote);
        if (open == std::string::npos || open - quote > 8) continue;
        const std::string opts_ = js.substr(open, js.find('}', open) - open);
        const size_t m = opts_.find("method:");
        if (m == std::string::npos || opts_.find("POST", m) > m + 12) continue;
        while (!path.empty() && path.back() == '/') path.pop_back();
        return path;
    }
    return "";
}
// Lower case words only, so "Title: Sub-title(TM)" and "Title Sub title" match.
static std::vector<wstring> words(const wstring& s) {
    std::vector<wstring> r; wstring w;
    for (wchar_t c : s + L" ") {
        if (iswalnum(c)) w += towlower(c);
        else if (c != L'\'' && c != 0x2019 && !w.empty()) { r.push_back(w); w.clear(); }
    }
    return r;
}
static bool chapterWord(const wstring& w) { return w == L"chapter" || w == L"chapters" || w == L"episode" || w == L"act"; }
static Hltb hltbFetch(const wstring& query) {
    static std::string path;                    // found once per run; only one lookup runs at a time
    Hltb out; out.query = query; out.ready = true;
    HINTERNET s = WinHttpOpen(L"GameLauncher/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    auto fail = [&](const wchar_t* step, DWORD code) {
        out.note = wstring(L"HowLongToBeat: ") + step + (code ? L" (HTTP " + std::to_wstring(code) + L")" : L" (no connection)");
        out.ready = false; path.clear(); if (s) WinHttpCloseHandle(s); return out;
    };
    if (!s) return fail(L"network unavailable", 0);
    DWORD code = 0;
    if (path.empty()) {
        const std::string home = hltbGet(s, L"/", L"", 0, code);
        if (home.empty()) return fail(L"site did not answer", code);
        for (size_t at = home.find("/_next/static/chunks/"); at != std::string::npos && path.empty(); at = home.find("/_next/static/chunks/", at + 1)) {
            const size_t end = home.find_first_of("\"'\\ >", at);
            const std::string src = home.substr(at, end - at);
            if (src.size() < 3 || src.compare(src.size() - 3, 3, ".js")) continue;
            DWORD c2; path = hltbPath(hltbGet(s, wstring(src.begin(), src.end()), L"", 0, c2));
        }
        if (path.empty()) path = "/api/s";
    }
    const wstring base(path.begin(), path.end());
    FILETIME ft; GetSystemTimeAsFileTime(&ft);
    const ULONGLONG ms = (((ULONGLONG)ft.dwHighDateTime << 32 | ft.dwLowDateTime) - 116444736000000000ULL) / 10000;
    const J auth = parseText(hltbGet(s, base + L"/init?t=" + std::to_wstring(ms), L"", 0, code));
    const wstring token = auth[L"token"].s;
    if (token.empty()) return fail(L"could not get a token", code);
    wstring key, val;
    for (auto& f : auth.o) {
        wstring n = f.first; CharLowerW(&n[0]);
        if (n.find(L"key") != wstring::npos) key = f.second.s; else if (n.find(L"val") != wstring::npos) val = f.second.s;
    }
    const wstring header = L"Content-Type: application/json\r\nx-auth-token: " + token + L"\r\nx-hp-key: " + key + L"\r\nx-hp-val: " + val;
    auto quoted = [](const wstring& w) {
        std::string r = "\"";
        for (char c : utf8(w)) { if (c == '"' || c == '\\') r += '\\'; if ((unsigned char)c >= 32) r += c; }
        return r + "\"";
    };
    // "Name: Chapter 2" searches for "Name", so that every chapter is found.
    const std::vector<wstring> q = words(query);
    std::vector<wstring> stem;
    for (auto& w : q) { if (chapterWord(w)) break; stem.push_back(w); }
    if (stem.empty()) stem = q;
    if (stem.empty()) { out.note = L"No HowLongToBeat match"; WinHttpCloseHandle(s); return out; }
    struct Found { HltbEntry e; std::vector<wstring> w, alias; int popular; };
    std::vector<Found> all; std::map<wstring, bool> seen_;
    auto search = [&](const std::vector<wstring>& terms) {
        std::string t;
        for (auto& w : terms) t += (t.empty() ? "" : ",") + quoted(w);
        std::string body = "{\"searchType\":\"games\",\"searchTerms\":[" + t + "],\"searchPage\":1,\"size\":20,\"searchOptions\":{\"games\":{\"userId\":0,\"platform\":\"\","
            "\"sortCategory\":\"popular\",\"rangeCategory\":\"main\",\"rangeTime\":{\"min\":0,\"max\":0},\"gameplay\":{\"perspective\":\"\",\"flow\":\"\",\"genre\":\"\",\"difficulty\":\"\"},"
            "\"rangeYear\":{\"max\":\"\",\"min\":\"\"},\"modifier\":\"\"},\"users\":{\"sortCategory\":\"postcount\"},\"lists\":{\"sortCategory\":\"follows\"},\"filter\":\"\",\"sort\":0,\"randomizer\":0},\"useCache\":true";
        if (!key.empty()) body += "," + quoted(key) + ":" + quoted(val);
        body += "}";
        const std::string reply = hltbGet(s, base, header, &body, code);
        if (reply.empty()) return false;
        const J r = parseText(reply);
        for (const J& g : r[L"data"].a) {
            if (seen_[g[L"game_id"].s]) continue;
            seen_[g[L"game_id"].s] = true;
            all.push_back({{g[L"game_name"].s, _wtoi(g[L"comp_main"].s.c_str()), _wtoi(g[L"comp_plus"].s.c_str()), _wtoi(g[L"comp_100"].s.c_str())},
                           words(g[L"game_name"].s), words(g[L"game_alias"].s), (int)all.size()});
        }
        return true;
    };
    if (!search(q)) return fail(L"search was refused", code);
    for (const wchar_t* extra : {L"chapter", L"episode"}) { auto t = stem; t.push_back(extra); search(t); }
    WinHttpCloseHandle(s);
    // Shared words over all words; an exact title beats everything.
    auto score = [&](const std::vector<wstring>& w) {
        if (w == q) return 2.0;
        int same = 0;
        for (auto& x : q) if (std::find(w.begin(), w.end(), x) != w.end()) same++;
        return (double)same / std::max<size_t>(1, q.size() + w.size() - same);
    };
    const Found* best = nullptr; double top = .45;
    for (auto& f : all) { const double v = std::max(score(f.w), score(f.alias)); if (v > top) { top = v; best = &f; } }
    if (best) out.list.push_back(best->e);
    std::vector<HltbEntry> parts;
    for (auto& f : all) {
        if (&f == best || f.w.size() <= stem.size() || !std::equal(stem.begin(), stem.end(), f.w.begin())) continue;
        if (std::any_of(f.w.begin() + stem.size(), f.w.end(), chapterWord)) parts.push_back(f.e);
    }
    std::sort(parts.begin(), parts.end(), [](const HltbEntry& a, const HltbEntry& b) { return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0; });
    for (auto& p : parts) if (out.list.size() < 12) out.list.push_back(p);
    if (out.list.empty()) out.note = L"No HowLongToBeat match. Edit the game to set its title.";
    return out;
}
// data\hltb.tsv, one game per line: id, searched title, time fetched, chosen entry, then main|extra|all|name.
static void hltbStore() {
    std::string out;
    auto clean = [](wstring v) { for (auto& c : v) if (c == L'\t' || c == L'\r' || c == L'\n') c = L' '; return utf8(v); };
    for (auto& g : hltbCache) {
        const Hltb& h = g.second;
        if (!h.ready) continue;                              // failed lookups are not remembered
        out += clean(g.first) + "\t" + clean(h.query) + "\t" + std::to_string(h.at) + "\t" + std::to_string(h.pick);
        for (auto& e : h.list) out += "\t" + std::to_string(e.main) + "|" + std::to_string(e.plus) + "|" + std::to_string(e.full) + "|" + clean(e.name);
        out += "\n";
    }
    const wstring file = data() + L"hltb.tsv", next = file + L".tmp";
    HANDLE f = CreateFileW(next.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD n = 0; const bool ok = WriteFile(f, out.data(), (DWORD)out.size(), &n, 0) && n == out.size();
    CloseHandle(f);
    if (ok) MoveFileExW(next.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING);   // never leaves half a file
}
static void hltbLoadAll() {
    HANDLE f = CreateFileW((data() + L"hltb.tsv").c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (f == INVALID_HANDLE_VALUE) return;
    std::string bytes_(GetFileSize(f, 0), 0); DWORD n = 0;
    if (!bytes_.empty()) ReadFile(f, &bytes_[0], (DWORD)bytes_.size(), &n, 0);
    CloseHandle(f);
    wstring all(MultiByteToWideChar(CP_UTF8, 0, bytes_.data(), (int)n, 0, 0), 0);
    if (!all.empty()) MultiByteToWideChar(CP_UTF8, 0, bytes_.data(), (int)n, &all[0], (int)all.size());
    for (size_t from = 0, to; (to = all.find(L'\n', from)) != wstring::npos; from = to + 1) {
        std::vector<wstring> col;
        for (size_t a = from;;) {
            const size_t tab = all.find(L'\t', a);
            if (tab == wstring::npos || tab > to) { col.push_back(all.substr(a, to - a)); break; }
            col.push_back(all.substr(a, tab - a)); a = tab + 1;
        }
        if (col.size() < 4) continue;
        Hltb h; h.query = col[1]; h.at = _wcstoui64(col[2].c_str(), 0, 10); h.ready = true;
        for (size_t i = 4; i < col.size(); i++) {
            HltbEntry e{L"", 0, 0, 0}; int used = 0;
            if (swscanf(col[i].c_str(), L"%d|%d|%d|%n", &e.main, &e.plus, &e.full, &used) == 3) { e.name = col[i].substr(used); h.list.push_back(e); }
        }
        if (h.list.empty()) {                                // "no match" is asked again after a month
            if (unixNow() - h.at > 30 * 86400ull) continue;
            h.note = L"No HowLongToBeat match. Edit the game to set its title.";
        } else h.pick = std::max(0, std::min((int)h.list.size() - 1, _wtoi(col[3].c_str())));
        hltbCache[col[0]] = h;
    }
}
static void hltbWant(int i) {
    static bool fetching; static ULONGLONG failedAt;
    const wstring id = games[i].id, query = hltbQuery(i);
    Hltb& h = hltbCache[id];
    if (h.busy || (h.ready && h.query == query)) return;
    if (h.query != query) h = Hltb();
    if (fetching || (!h.note.empty() && GetTickCount64() - failedAt < 60000)) return;     // one at a time; retry after a minute
    fetching = h.busy = true; h.query = query; redraw();
    std::thread([id, query, to = win] {
        const Hltb got = hltbFetch(query);
        auto* f = new std::function<void()>([id, got] {
            fetching = false;
            Hltb keep = got; keep.at = unixNow();
            hltbCache[id] = keep;
            if (keep.ready) hltbStore(); else failedAt = GetTickCount64();
            redraw();
        });
        if (!PostMessageW(to, WM_APP + 2, 0, (LPARAM)f)) delete f;
    }).detach();
}
static void hltbNext() {
    if (games.empty() || !hltbOn) return;
    Hltb& h = hltbCache[games[sel].id];
    if (h.list.size() < 2) return;
    h.pick = (h.pick + 1) % (int)h.list.size();
    hltbStore();
    redraw();
}
