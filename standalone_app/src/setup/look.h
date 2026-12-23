// Copied unchanged from Pebble Shell Setup (the mod's installer, pebble-shell-installer/src/look.h) so that both setups look the same.
// Pebble Shell's own colors and shapes: the same color maths and layers as the mod's settings window.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>

namespace look {

struct Col {
    float r = 0, g = 0, b = 0, a = 1;
    Col alpha(float x) const { return {r, g, b, a * x}; }
    COLORREF rgb() const { return RGB(lroundf(r * 255), lroundf(g * 255), lroundf(b * 255)); }
};
inline Col Hex(unsigned v) { return {(v >> 16 & 255) / 255.f, (v >> 8 & 255) / 255.f, (v & 255) / 255.f, 1}; }
inline Col Mix(Col a, Col b, float t) { return {a.r * t + b.r * (1 - t), a.g * t + b.g * (1 - t), a.b * t + b.b * (1 - t), a.a * t + b.a * (1 - t)}; }

inline bool FromLch(double L, double C, double H, Col& out) {
    const double pi = 3.14159265358979323846;
    double fy = (L + 16) / 116, fx = fy + C * std::cos(H * pi / 180) / 500, fz = fy - C * std::sin(H * pi / 180) / 200;
    auto fi = [](double t) { return t * t * t > 216.0 / 24389 ? t * t * t : (116 * t - 16) * 27 / 24389; };
    double x = fi(fx) * 0.95047, y = fi(fy), z = fi(fz) * 1.08883;
    double c[] = {3.2406 * x - 1.5372 * y - 0.4986 * z, -0.9689 * x + 1.8758 * y + 0.0415 * z, 0.0557 * x - 0.2040 * y + 1.0570 * z};
    bool in = true;
    for (double& v : c) {
        in = in && v >= -1e-4 && v <= 1.0001;
        v = std::clamp(v, 0.0, 1.0);
        v = v <= 0.0031308 ? v * 12.92 : 1.055 * std::pow(v, 1 / 2.4) - 0.055;
    }
    out = {(float)c[0], (float)c[1], (float)c[2], 1};
    return in;
}
inline double Hue(Col k) {
    auto lin = [](double c) { return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4); };
    auto f = [](double t) { return t > 216.0 / 24389 ? std::cbrt(t) : (24389.0 / 27 * t + 16) / 116; };
    double r = lin(k.r), g = lin(k.g), b = lin(k.b);
    double fx = f((0.4124 * r + 0.3576 * g + 0.1805 * b) / 0.95047), fy = f(0.2126 * r + 0.7152 * g + 0.0722 * b), fz = f((0.0193 * r + 0.1192 * g + 0.9505 * b) / 1.08883);
    double h = std::atan2(200 * (fy - fz), 500 * (fx - fy)) * 180 / 3.14159265358979323846;
    return h < 0 ? h + 360 : h;
}
inline Col Tone(double hue, double chroma, double tone) {
    Col c;
    if (FromLch(tone, chroma, hue, c)) return c;
    double lo = 0, hi = chroma;
    for (int i = 0; i < 18; i++) {
        double mid = (lo + hi) / 2;
        (FromLch(tone, mid, hue, c) ? lo : hi) = mid;
    }
    FromLch(tone, lo, hue, c);
    return c;
}

struct Scheme { Col primary, onPrimary, chip, onChip, error, onError, window, border, panel, text, soft, faint; };

// Pebble's main color, Orchid, in its dark form. Always this one: a new user has no theme yet.
inline Scheme Orchid() {
    const double h = Hue(Hex(0x8f6fc1)), p = 36, sp = 16, n = 6, nv = 8;
    Scheme k;
    k.primary = Tone(h, p, 80);
    k.onPrimary = Tone(h, p, 20);
    k.chip = Tone(h, sp, 30);
    k.onChip = Tone(h, sp, 90);
    k.error = Tone(25, 84, 80);
    k.onError = Tone(25, 84, 20);
    k.window = Mix(Tone(h, n, 6), k.primary, 0.99f);
    k.border = Mix(Tone(h, nv, 30), k.window, 0.4f);
    k.panel = Tone(h, n, 10);
    k.text = Tone(h, n, 90);
    k.soft = Tone(h, nv, 80);
    k.faint = Tone(h, nv, 60);
    return k;
}

// Direct2D on a memory bitmap, copied in one go so nothing flickers.
class Canvas {
    ID2D1Factory* factory_ = nullptr;
    IDWriteFactory* write_ = nullptr;
    ID2D1DCRenderTarget* rt_ = nullptr;
    ID2D1SolidColorBrush* brush_ = nullptr;
    ID2D1PathGeometry* logo_ = nullptr;
    ID2D1StrokeStyle* round_ = nullptr;
    ID2D1SolidColorBrush* Ink(Col c) { brush_->SetColor({c.r, c.g, c.b, c.a}); return brush_; }

public:
    bool Init() {
        D2D1_RENDER_TARGET_PROPERTIES p{D2D1_RENDER_TARGET_TYPE_DEFAULT, {DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE}, 96, 96, D2D1_RENDER_TARGET_USAGE_NONE, D2D1_FEATURE_LEVEL_DEFAULT};
        if (!factory_) {
            if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory), nullptr, (void**)&factory_)) ||
                FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)&write_))) return false;
            static const float l[][2] = {{96,278},{96,202},{108,134},{134,124},{156,116},{184,152},{200,176},{234,166},{278,166},{312,176},{328,152},{356,116},{378,124},{404,134},{416,202},{416,278},{416,352},{348,394},{256,394},{164,394},{96,352},{96,278}};
            auto at = [](int i) { return D2D1_POINT_2F{l[i][0], l[i][1]}; };
            ID2D1GeometrySink* s = nullptr;
            if (FAILED(factory_->CreatePathGeometry(&logo_)) || FAILED(logo_->Open(&s))) return false;
            s->BeginFigure(at(0), D2D1_FIGURE_BEGIN_HOLLOW);
            for (int i = 1; i + 2 < (int)std::size(l); i += 3) { D2D1_BEZIER_SEGMENT b{at(i), at(i + 1), at(i + 2)}; s->AddBezier(&b); }
            s->EndFigure(D2D1_FIGURE_END_CLOSED);
            s->Close();
            s->Release();
            D2D1_STROKE_STYLE_PROPERTIES r{D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND, 10, D2D1_DASH_STYLE_SOLID, 0};
            factory_->CreateStrokeStyle(&r, nullptr, 0, &round_);
        }
        if (rt_) return true;
        D2D1_COLOR_F black{0, 0, 0, 1};
        return SUCCEEDED(factory_->CreateDCRenderTarget(&p, &rt_)) && SUCCEEDED(rt_->CreateSolidColorBrush(black, &brush_));
    }

    // The clip keeps what children have drawn.
    template <class F> void Paint(HDC to, int w, int h, F draw) {
        if (w <= 0 || h <= 0 || !Init()) return;
        HDC dc = CreateCompatibleDC(to);
        BITMAPINFO bi{};
        bi.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
        void* bits;
        HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0), was = (HBITMAP)SelectObject(dc, bmp);
        RECT r{0, 0, w, h};
        if (SUCCEEDED(rt_->BindDC(dc, &r))) {
            rt_->BeginDraw();
            rt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
            draw();
            if (FAILED(rt_->EndDraw())) { brush_->Release(); rt_->Release(); brush_ = nullptr; rt_ = nullptr; }
            BitBlt(to, 0, 0, w, h, dc, 0, 0, SRCCOPY);
        }
        SelectObject(dc, was);
        DeleteObject(bmp);
        DeleteDC(dc);
    }
    void Clear(Col c) { D2D1_COLOR_F d{c.r, c.g, c.b, 1}; rt_->Clear(&d); }
    void Fill(D2D1_RECT_F r, float radius, Col c) { D2D1_ROUNDED_RECT q{r, radius, radius}; rt_->FillRoundedRectangle(&q, Ink(c)); }
    void Stroke(D2D1_RECT_F r, float radius, Col c, float width) {
        float i = width / 2;
        D2D1_ROUNDED_RECT q{{r.left + i, r.top + i, r.right - i, r.bottom - i}, radius - i, radius - i};
        rt_->DrawRoundedRectangle(&q, Ink(c), width);
    }
    void Cross(float x, float y, float half, Col c, float width) {
        rt_->DrawLine({x - half, y - half}, {x + half, y + half}, Ink(c), width, round_);
        rt_->DrawLine({x - half, y + half}, {x + half, y - half}, Ink(c), width, round_);
    }
    void Logo(float x, float y, float size, Col c) {
        float k = size / 360;
        D2D1_MATRIX_3X2_F m = {{{k, 0, 0, k, x - 256 * k, y - 258 * k}}}, one = {{{1, 0, 0, 1, 0, 0}}};
        rt_->SetTransform(&m);
        rt_->DrawGeometry(logo_, Ink(c), 28, round_);
        for (float e : {198.f, 314.f}) { D2D1_ELLIPSE o{{e, 284}, 19, 19}; rt_->FillEllipse(&o, Ink(c)); }
        rt_->SetTransform(&one);
    }
    void Text(const std::wstring& s, const wchar_t* font, float size, int weight, D2D1_RECT_F r, Col c) {
        IDWriteTextFormat* f = nullptr;
        if (FAILED(write_->CreateTextFormat(font, nullptr, (DWRITE_FONT_WEIGHT)weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"", &f))) return;
        f->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        rt_->DrawText(s.c_str(), (UINT32)s.size(), f, &r, Ink(c));
        f->Release();
    }
};

}  // namespace look
