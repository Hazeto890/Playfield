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
    // Bottom row: the first entry is a Play button, the rest are the small buttons beside it.
    const float big = std::max((float)btnW, 240.f), sm = (float)smSize, gap = 16;
    const float total = big + (n - 1) * (sm + gap), tall = std::max((float)btnH, sm);
    const float rowY = 1080 - barH - tall - 26 + off * 200;
    float x = (W - total) / 2;
    for (int i = 0; i < n; i++) {
        const float w = i ? sm : big, h = i ? sm : (float)btnH;
        const D2D1_RECT_F r = menuBox[i] = {x, rowY + (tall - h) / 2, x + w, rowY + (tall + h) / 2};
        const float pr = std::min((float)btnRound, h / 2), cy = (r.top + r.bottom) / 2;
        const bool on = i == item;
        if (on) ringAround(b, r, pr, btnGap, bThick, bGlow, bSel, 1);
        if (i == 0) {
            playSurface(b, r, pr);
            const int lum = ((accent >> 16 & 255) * 3 + (accent >> 8 & 255) * 6 + (accent & 255)) / 10;
            const UINT32 ink = lum > 150 ? 0x141414 : 0xffffff;
            const float tw = centred(items[i].label, 0, 26, 0, 0, 0, 1, true), left = (r.left + r.right - tw - 40) / 2;
            icon(items[i].act, 26, ink, left + 13, cy);
            say(items[i].label, 26, ink, left + 40, cy);
        } else {
            smallSurface(W, b, r, pr);
            icon(items[i].act, 30 * sm / 72.f * iconSize / 100.f, 0xffffff, (r.left + r.right) / 2, cy);
        }
        if (on && i) sayMid(items[i].label, 22, 0xffffff, (r.left + r.right) / 2, rowY - 30);
        x += w + gap;
    }
    if (state == MENU && libMenu) sayMid(L"Library", 30, 0xffffff, W / 2, rowY - 380);
    // Cards above the row: media, sound, Lossless Scaling.
    const float bottom = rowY - 62, top = bottom - 260;
    const float mw = player ? 540.f : 0, vw = 420, lw = lsAdd ? 360.f : 0;
    x = (W - (mw + (player ? 20 : 0) + vw + (lsAdd ? 20 + lw : 0))) / 2;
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
    if (lsAdd) {
        const D2D1_RECT_F r = menuBox[n + 3] = {x, top, x + lw, bottom};
        cardSurface(W, b, r);
        const bool on = item == n + 3, game = state == INGAME && IsWindow(gameWnd);
        if (on) outline(b, r, rad, pickColour(menuSel), 4);
        say(L"LOSSLESS SCALING", 14, lighten(accent), r.left + 24, r.top + 30);
        const UINT32 dot = lsScaling ? 0x3ddc84 : lsRunning ? 0x4aa8ff : 0x8a8f98;
        b->SetColor(D2D1::ColorF(dot)); rt->FillEllipse({{r.left + 32, r.top + 68}, 7, 7}, b);
        say(lsScaling ? L"Scaling" : lsRunning ? L"Ready" : L"Not running", 22, 0xffffff, r.left + 50, r.top + 68);
        within(!lsNote.empty() ? lsNote : !game ? wstring(L"Open the overlay over a game") : wstring(L"Countdown ") + std::to_wstring(lsDelay) + L" s",
               16, 0xb8bcc4, {r.left + 24, r.top + 92, r.right - 20, r.top + 122});
        const D2D1_RECT_F go_ = {r.left + 24, r.top + 150, r.right - 24, r.top + 220};
        const float pr = std::min((float)btnRound, 35.f);
        if (game) playSurface(b, go_, pr); else fill(b, go_, pr, 0xffffff, .1f);
        const int lum = ((accent >> 16 & 255) * 3 + (accent >> 8 & 255) * 6 + (accent & 255)) / 10;
        const ULONGLONG now = GetTickCount64();
        const wstring cap = lsPending ? L"Scaling in " + std::to_wstring(lsEnd > now ? (lsEnd - now + 999) / 1000 : 0) : wstring(L"Scale");
        sayMid(cap, 28, !game ? 0x8a8f98 : lum > 150 ? 0x141414 : 0xffffff, (go_.left + go_.right) / 2, (go_.top + go_.bottom) / 2);
    }
}
