// HowLongToBeat times: what is shown and what is remembered (data\hltb.ini). The download is in scraper.h.
struct HltbEntry { wstring name; int main, plus, full; };            // seconds
struct Hltb { wstring query, note; std::vector<HltbEntry> list; int pick = 0; bool ready = false, busy = false; };
static std::map<wstring, Hltb> hltbCache;
static int hltbOn = 1;
static wstring hltbQuery(int i) { return games[i].f[23].empty() ? games[i].f[0] : games[i].f[23]; }
static wstring hltbHours(int s) {
    if (s <= 0) return L"--";
    if (s < 3600) return std::to_wstring(std::max(1, s / 60)) + L"m";
    const int half = (s + 900) / 1800;
    return std::to_wstring(half / 2) + (half % 2 ? L"\u00BDh" : L"h");
}
