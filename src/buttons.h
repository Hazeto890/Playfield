// Button icons are read from data\buttons.txt (written on first run; edit freely).
#pragma once
#include <d2d1.h>
#include <dwrite.h>
#include <string>
#include <sstream>
#include <map>
enum class Btn { A, B, X, Y, LB, RB, LT, RT, View, Menu, DPad, Guide, LStick, RStick, L3, R3 };
static std::map<int, std::string> icons;
static const char* defaultIcons =
"# 40x40 box. c cx cy r | r x1 y1 x2 y2 radius | l x1 y1 x2 y2 width | p/s N points (curve: control,end) | t size dy TEXT\r\n"
"fill ffffff\r\nline 000000\r\nshade 6e6e6e\r\noutline 3\r\n"
"A: c 20 20 18; t 22 0 A\r\nB: c 20 20 18; t 22 0 B\r\nX: c 20 20 18; t 22 0 X\r\nY: c 20 20 18; t 22 0 Y\r\n"
"LB: p 9 1 31 1 30 4 18 7 9 22 9 39 9 39 20 39 31 39 31; t 16 1 LB\r\n"
"RB: p 9 39 31 39 30 36 18 33 9 18 9 1 9 1 20 1 31 1 31; t 16 1 RB\r\n"
"LT: p 11 4 3 20 3 36 3 38 6 37 12 39 34 24 37 14 37 4 37 8 20 4 3; t 17 0 LT\r\n"
"RT: p 11 36 3 20 3 4 3 2 6 3 12 1 34 16 37 26 37 36 37 32 20 36 3; t 17 0 RT\r\n"
"View: c 20 20 18; r 10 11 24 24 3; r 17 17 31 30 3\r\n"
"Menu: c 20 20 18; l 11 13 29 13 3; l 11 20 29 20 3; l 11 27 29 27 3\r\n"
"DPad: s 25 14 2 20 2 26 2 26 8 26 14 32 14 38 14 38 20 38 26 32 26 26 26 26 32 26 38 20 38 14 38 14 32 14 26 8 26 2 26 2 20 2 14 8 14 14 14 14 8 14 2\r\n"
"Guide: c 20 20 18; l 9 20 20 10 4; l 20 10 31 20 4; l 20 20 20 30 12\r\n"
"LStick: c 20 20 18; t 22 0 L\r\nRStick: c 20 20 18; t 22 0 R\r\n"
"L3: r 8 17 32 38 2; r 3 14 37 22 4; p 7 13 2 20 2 27 2 24 6 20 11 16 6 13 2; t 15 10 L\r\n"
"R3: r 8 17 32 38 2; r 3 14 37 22 4; p 7 13 2 20 2 27 2 24 6 20 11 16 6 13 2; t 15 10 R\r\n";
static UINT32 bFill = 0xffffff, bLine = 0, bShade = 0x6e6e6e;
static float bOut = 3;
inline void loadButtons(const std::wstring& path) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    std::string t = defaultIcons; DWORD n = 0;
    if (h != INVALID_HANDLE_VALUE) { t.assign(GetFileSize(h, 0), 0); ReadFile(h, &t[0], (DWORD)t.size(), &n, 0); CloseHandle(h); }
    else {
        h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, 0, CREATE_NEW, 0, 0);
        if (h != INVALID_HANDLE_VALUE) { WriteFile(h, t.data(), (DWORD)t.size(), &n, 0); CloseHandle(h); }
    }
    const char* names[] = {"A","B","X","Y","LB","RB","LT","RT","View","Menu","DPad","Guide","LStick","RStick","L3","R3"};
    std::istringstream in(t); std::string line, key;
    while (std::getline(in, line)) {
        std::istringstream l(line); l >> key;
        if (key == "fill") l >> std::hex >> bFill;
        else if (key == "line") l >> std::hex >> bLine;
        else if (key == "shade") l >> std::hex >> bShade;
        else if (key == "outline") l >> bOut;
        else for (int i = 0; i < 16; i++)
            if (key == std::string(names[i]) + ":") icons[i] = line.substr(line.find(':') + 1);
    }
}
inline void drawButton(ID2D1RenderTarget* rt, IDWriteFactory* dw, Btn id, float x, float cy) {
    ID2D1SolidColorBrush *fill = 0, *line = 0, *shade = 0; ID2D1Factory* fac = 0;
    rt->GetFactory(&fac);
    rt->CreateSolidColorBrush(D2D1::ColorF(bFill), &fill);
    rt->CreateSolidColorBrush(D2D1::ColorF(bLine), &line);
    rt->CreateSolidColorBrush(D2D1::ColorF(bShade), &shade);
    D2D1_MATRIX_3X2_F old; rt->GetTransform(&old);
    rt->SetTransform(D2D1::Matrix3x2F::Translation(x, cy - 20) * old);
    std::istringstream all(icons[(int)id]); std::string part;
    while (std::getline(all, part, ';')) {
        std::istringstream s(part); char c = 0; float a = 0, b = 0, d = 0, e = 0, f = 0;
        s >> c;
        if (c == 'c') { s >> a >> b >> d; rt->FillEllipse({{a, b}, d, d}, fill); rt->DrawEllipse({{a, b}, d, d}, line, bOut); }
        else if (c == 'r') { s >> a >> b >> d >> e >> f; rt->FillRoundedRectangle({{a, b, d, e}, f, f}, fill); rt->DrawRoundedRectangle({{a, b, d, e}, f, f}, line, bOut); }
        else if (c == 'l') { s >> a >> b >> d >> e >> f; rt->DrawLine({a, b}, {d, e}, line, f); }
        else if (c == 'p' || c == 's') {
            int n = 0; s >> n >> a >> b;
            ID2D1PathGeometry* g = 0; ID2D1GeometrySink* k = 0;
            if (FAILED(fac->CreatePathGeometry(&g))) continue;
            g->Open(&k); k->BeginFigure({a, b}, D2D1_FIGURE_BEGIN_FILLED);
            for (int i = 1; i + 1 < n && s >> a >> b >> d >> e; i += 2) k->AddQuadraticBezier({{a, b}, {d, e}});
            k->EndFigure(D2D1_FIGURE_END_CLOSED); k->Close(); k->Release();
            rt->FillGeometry(g, c == 's' ? shade : fill); rt->DrawGeometry(g, line, bOut); g->Release();
        } else if (c == 't') {
            std::string word; s >> a >> b >> word;
            std::wstring w(word.begin(), word.end());
            IDWriteTextFormat* tf = 0;
            dw->CreateTextFormat(L"Segoe UI", 0, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, a, L"en-us", &tf);
            if (!tf) continue;
            tf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER); tf->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            rt->DrawTextW(w.c_str(), (UINT32)w.size(), tf, D2D1::RectF(0, b, 40, 40 + b), line); tf->Release();
        }
    }
    rt->SetTransform(old);
    if (fill) fill->Release(); if (line) line->Release(); if (shade) shade->Release(); if (fac) fac->Release();
}
