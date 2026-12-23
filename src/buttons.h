// Controller button icons as vectors. Edit here to restyle; no other code changes.
#pragma once
#include <d2d1.h>
#include <dwrite.h>

struct ButtonTheme { UINT32 fill = 0xffffff, line = 0x000000, shade = 0x6e6e6e; float outline = 3; };
enum class Btn { A, B, X, Y, LB, RB, LT, RT, View, Menu, DPad, Guide, LStick, RStick, L3, R3 };

// Draws one icon inside a 40x40 box whose left-centre is (x, cy).
inline void drawButton(ID2D1RenderTarget* rt, IDWriteFactory* dw, Btn id, float x, float cy,
                       const ButtonTheme& t = ButtonTheme()) {
    ID2D1SolidColorBrush *fill = 0, *line = 0, *shade = 0;
    ID2D1Factory* fac = 0;
    rt->GetFactory(&fac);
    rt->CreateSolidColorBrush(D2D1::ColorF(t.fill), &fill);
    rt->CreateSolidColorBrush(D2D1::ColorF(t.line), &line);
    rt->CreateSolidColorBrush(D2D1::ColorF(t.shade), &shade);
    D2D1_MATRIX_3X2_F old;
    rt->GetTransform(&old);
    rt->SetTransform(D2D1::Matrix3x2F::Translation(x, cy - 20) * old);
    auto stroke = [&](D2D1_POINT_2F a, D2D1_POINT_2F b, float w) { rt->DrawLine(a, b, line, w); };
    auto rounded = [&](D2D1_RECT_F r, float rad) {
        rt->FillRoundedRectangle({r, rad, rad}, fill);
        rt->DrawRoundedRectangle({r, rad, rad}, line, t.outline);
    };
    // Closed shape from quadratic curves: start, then {control, end} pairs.
    auto shape = [&](const D2D1_POINT_2F* p, int n, bool mirror, ID2D1Brush* body) {
        ID2D1PathGeometry* g = 0; ID2D1GeometrySink* s = 0;
        auto m = [&](D2D1_POINT_2F q) { return D2D1::Point2F(mirror ? 40 - q.x : q.x, q.y); };
        if (FAILED(fac->CreatePathGeometry(&g))) return;
        g->Open(&s);
        s->BeginFigure(m(p[0]), D2D1_FIGURE_BEGIN_FILLED);
        for (int i = 1; i + 1 < n; i += 2) s->AddQuadraticBezier({m(p[i]), m(p[i + 1])});
        s->EndFigure(D2D1_FIGURE_END_CLOSED);
        s->Close(); s->Release();
        rt->FillGeometry(g, body);
        rt->DrawGeometry(g, line, t.outline);
        g->Release();
    };
    const wchar_t* label = 0;
    float size = 22, top = 0;
    bool circle = id <= Btn::Y || id == Btn::View || id == Btn::Menu || id == Btn::Guide ||
                  id == Btn::LStick || id == Btn::RStick;
    if (circle) {
        rt->FillEllipse({{20, 20}, 18, 18}, fill);
        rt->DrawEllipse({{20, 20}, 18, 18}, line, t.outline);
    }
    switch (id) {
    case Btn::A: label = L"A"; break;
    case Btn::B: label = L"B"; break;
    case Btn::X: label = L"X"; break;
    case Btn::Y: label = L"Y"; break;
    case Btn::LStick: label = L"L"; break;
    case Btn::RStick: label = L"R"; break;
    case Btn::LB: case Btn::RB: {
        D2D1_POINT_2F p[] = {{1, 31}, {1, 30}, {4, 18}, {7, 9}, {22, 9}, {39, 9}, {39, 20}, {39, 31}, {39, 31}};
        shape(p, 9, id == Btn::RB, fill);
        label = id == Btn::LB ? L"LB" : L"RB"; size = 16; top = 1;
        break;
    }
    case Btn::LT: case Btn::RT: {
        D2D1_POINT_2F p[] = {{4, 3}, {20, 3}, {36, 3}, {38, 6}, {37, 12}, {39, 34}, {24, 37}, {14, 37}, {4, 37}, {8, 20}, {4, 3}};
        shape(p, 11, id == Btn::RT, fill);
        label = id == Btn::LT ? L"LT" : L"RT"; size = 17;
        break;
    }
    case Btn::View:
        rt->DrawRoundedRectangle({{10, 11, 24, 24}, 3, 3}, line, 2.5f);
        rounded({17, 17, 31, 30}, 3);
        break;
    case Btn::Menu:
        for (int i = 0; i < 3; i++) stroke({11, 13.f + i * 7}, {29, 13.f + i * 7}, 3);
        break;
    case Btn::Guide:      // a neutral home symbol
        stroke({9, 20}, {20, 10}, 3.5f); stroke({20, 10}, {31, 20}, 3.5f);
        rt->FillRectangle({13, 19, 27, 30}, line);
        break;
    case Btn::DPad: {
        D2D1_POINT_2F p[] = {{14, 2}, {20, 2}, {26, 2}, {26, 8}, {26, 14}, {32, 14}, {38, 14}, {38, 20}, {38, 26},
            {32, 26}, {26, 26}, {26, 32}, {26, 38}, {20, 38}, {14, 38}, {14, 32}, {14, 26}, {8, 26}, {2, 26},
            {2, 20}, {2, 14}, {8, 14}, {14, 14}, {14, 8}, {14, 2}};
        shape(p, 25, false, shade);
        break;
    }
    case Btn::L3: case Btn::R3: {
        rounded({8, 17, 32, 38}, 2);
        rounded({3, 14, 37, 22}, 4);
        D2D1_POINT_2F p[] = {{13, 2}, {20, 2}, {27, 2}, {24, 6}, {20, 11}, {16, 6}, {13, 2}};
        shape(p, 7, false, fill);
        label = id == Btn::L3 ? L"L" : L"R"; size = 15; top = 10;
        break;
    }
    }
    if (label) {
        IDWriteTextFormat* f = 0;
        dw->CreateTextFormat(L"Segoe UI", 0, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL,
                             DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", &f);
        if (f) {
            f->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            rt->DrawTextW(label, lstrlenW(label), f, D2D1::RectF(0, top, 40, 40 + top), line);
            f->Release();
        }
    }
    rt->SetTransform(old);
    if (fill) fill->Release();
    if (line) line->Release();
    if (shade) shade->Release();
    if (fac) fac->Release();
}
