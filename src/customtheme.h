// The "Custom" menu theme: PS5's bottom row, using the home screen's own buttons and the details card surface.
static void cardSurface(float W, ID2D1SolidColorBrush* b, D2D1_RECT_F r) {
    const float rad = (float)std::max(8, corner);
    const D2D1_ROUNDED_RECT q = {r, rad, rad};
    if (cardAero) aeroFill(W, q, cardTone, cardGrad != 0, false);
    b->SetColor(D2D1::ColorF(boxColour(detColour), custCard / 100.f)); rt->FillRoundedRectangle(q, b);
    b->SetColor(D2D1::ColorF(1, 1, 1, .22f)); rt->DrawRoundedRectangle(q, b, 1);
}
static void drawCustomMenu(float W, ID2D1SolidColorBrush* b, const std::vector<MenuItem>& items, bool player, float in) {
    const int n = (int)items.size();
    const float off = 1 - in, rad = (float)std::max(8, corner);
    if (custBg == 1) {                                    // gradients over the sharp picture
        fade2({0, 0, W, 460}, {0, 0}, {0, 460}, 0, custTop / 100.f * in, 0, 0);
        fade2({0, 520, W, 1080}, {0, 520}, {0, 1080}, 0, 0, 0, custBottom / 100.f * in);
    } else fade2({0, 300, W, 1080}, {0, 300}, {0, 1080}, 0, 0, 0, .85f * in);
    // Bottom row: small buttons like those beside Play; the selected one opens out into a Play button.
    static float open_[20];
    const float k = custSize / 100.f, sm = smSize * k, gap = 16 * k, fs = 24 * k;
    std::vector<float> extra(n);
    float total = 0;
    for (int i = 0; i < n && i < 20; i++) {
        const float to = i == item ? 1.f : 0.f;
        if (std::abs(to - open_[i]) > .01f) { open_[i] += (to - open_[i]) * .3f; uiAnim = true; } else open_[i] = to;
        Fam f(11);
        extra[i] = open_[i] * (centred(items[i].label, 0, fs, 0, 0, 0, 1, true) + 34 * k);
        total += sm + extra[i] + (i ? gap : 0);
    }
    const float rowY = 1080 - barH - sm - 26 + off * 200;
    float x = (W - total) / 2;
    for (int i = 0; i < n; i++) {
        const D2D1_RECT_F r = menuBox[i] = {x, rowY, x + sm + extra[i], rowY + sm};
        const float pr = std::min((float)btnRound * k, sm / 2), cy = rowY + sm / 2;
        const bool on = i == item;
        const int lum = ((accent >> 16 & 255) * 3 + (accent >> 8 & 255) * 6 + (accent & 255)) / 10;
        const UINT32 ink = on ? (lum > 150 ? 0x141414 : 0xffffff) : 0xffffff;
        if (on) { ringAround(b, r, pr, btnGap, bThick, bGlow, bSel, 1); playSurface(b, r, pr); }
        else smallSurface(W, b, r, pr, custAero, custTone, custAeroLeft);
        icon(items[i].act, 30 * sm / 72.f * iconSize / 100.f, ink, x + sm / 2, cy);
        if (extra[i] > 4) {                     // the name slides out beside the icon
            Fam f(11);
            rt->PushAxisAlignedClip({x + sm - 8, r.top, r.right - 6, r.bottom}, D2D1_ANTIALIAS_MODE_ALIASED);
            say(items[i].label, fs, ink, x + sm - 4, cy);
            rt->PopAxisAlignedClip();
        }
        x += sm + extra[i] + gap;
    }
    if (state == MENU && libMenu) sayMid(L"Library", 30, 0xffffff, W / 2, rowY - 380);
    // Cards above the row: media, sound, and the app running underneath.
    const float bottom = rowY - 40, top = bottom - 260;
    const bool app = IsWindow(gameWnd);
    const float mw = player ? 540.f : 0, vw = 420, aw = app ? 360.f : 0;
    x = (W - (mw + (player ? 20 : 0) + vw + (app ? 20 + aw : 0))) / 2;
    if (player) {
        const D2D1_RECT_F r = menuBox[n] = {x, top, x + mw, bottom};
        cardSurface(W, b, r);
        mediaCard(b, r, rad, 0, 0, item == n);
        x += mw + 20;
    }
    {
        const D2D1_RECT_F r = {x, top, x + vw, bottom};
        cardSurface(W, b, r);
        say(L"VOLUME", 14, lighten(accent), r.left + 24, r.top + 30);
        const D2D1_RECT_F bar = menuBox[n + 1] = {r.left + 24, r.top + 54, r.right - 24, r.top + 116};
        volumeBar(b, bar, std::min(rad, 30.f), 0xffffff, .14f, 0xe8e8ee, item == n + 1);
        say(L"OUTPUT", 14, lighten(accent), r.left + 24, r.top + 152);
        const D2D1_RECT_F dev = menuBox[n + 2] = {r.left + 24, r.top + 172, r.right - 24, r.top + 234};
        const bool on = item == n + 2;
        fill(b, dev, std::min(rad, 16.f), on ? pickColour(menuSel) : 0xffffff, on ? 1.f : .12f);
        const UINT32 ink = on ? inkOn(pickColour(menuSel)) : 0xf5f5f5;
        within(outputs.empty() || outputAt >= (int)outputs.size() ? wstring(L"No audio output") : outputs[outputAt].name, 18, ink,
               {dev.left + 16, dev.top, dev.right - 44, dev.bottom});
        if (outputs.size() > 1) sayMid(L"\xE72A", 18, ink, dev.right - 24, (dev.top + dev.bottom) / 2, L"Segoe MDL2 Assets");
        x += vw + 20;
    }
    if (app) {
        const D2D1_RECT_F r = menuBox[n + 3] = {x, top, x + aw, bottom};
        cardSurface(W, b, r);
        if (item == n + 3) outline(b, r, rad, pickColour(menuSel), 4);
        say(L"NOW RUNNING", 14, lighten(accent), r.left + 24, r.top + 30);
        const float mid = (r.left + r.right) / 2;
        drawIcon(gameWnd, mid, r.top + 100, 92);
        DWORD pid = 0; GetWindowThreadProcessId(gameWnd, &pid);
        const bool ours = running && GetProcessId(running) == pid;          // started from this library
        wchar_t title[256] = L""; GetWindowTextW(gameWnd, title, 256);
        const wstring name = ours && playing >= 0 && playing < (int)games.size() ? games[playing].f[0] : wstring(*title ? title : L"Application");
        const float nw = centred(name, 0, 22, 0, 0, 0, 1, true), room = aw - 40;
        rt->PushAxisAlignedClip({r.left + 20, r.top + 158, r.right - 20, r.top + 196}, D2D1_ANTIALIAS_MODE_ALIASED);
        say(name, 22, 0xffffff, nw > room ? r.left + 20 : mid - nw / 2, r.top + 176);
        rt->PopAxisAlignedClip();
        wstring status = frozen ? L"Paused" : IsIconic(gameWnd) ? L"Minimized" : L"Running";
        if (ours && launched) status += L"  \u00B7  " + std::to_wstring((GetTickCount64() - launched) / 60000) + L" min";
        sayMid(status, 17, 0xb8bcc4, mid, r.top + 214);
    }
}
