// HowLongToBeat times: what is shown and what is remembered (data\hltb.tsv). The download is in scraper.h.
struct HltbEntry { wstring name; int main, plus, full; };            // seconds
struct Hltb { wstring query, note; std::vector<HltbEntry> list; int pick = 0; bool ready = false, busy = false; unsigned long long at = 0; };
static std::map<wstring, Hltb> hltbCache;
static int hltbOn = 1, hltbShow;        // which time the main page box and the progress bar use
static const wchar_t* hltbShowNames[] = {L"Main", L"Main + Extra", L"Completionist"};
static int hltbValue(const HltbEntry& e) { return hltbShow == 1 ? e.plus : hltbShow == 2 ? e.full : e.main; }
static wstring hltbQuery(int i) { return games[i].f[23].empty() ? games[i].f[0] : games[i].f[23]; }
static wstring hltbHours(int s) {
    if (s <= 0) return L"--";
    if (s < 3600) return std::to_wstring(std::max(1, s / 60)) + L"m";
    const int half = (s + 900) / 1800;
    return std::to_wstring(half / 2) + (half % 2 ? L".5h" : L"h");
}
