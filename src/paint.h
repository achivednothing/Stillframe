#pragma once
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <map>
using Microsoft::WRL::ComPtr;
using namespace D2D1;

struct View {
    bool loaded{}, video{}, paused{}, ended{}, muted{}, full{}, adjust{}, seekable{}, loading{}, error{};
    bool exporting{}, still{};
    int height{}, limit{}, saturation{};
    double pos{}, duration{}, volume{80}, fps{};
    std::wstring name, notice;
    Id hot{}, focus{}, drag{};
    double preview{};
    float pointer{};
    Layout layout{0, false, false, false};
    float offset{};
};

struct Canvas {
    ComPtr<ID2D1Factory> factory;
    ComPtr<IDWriteFactory> write;
    ComPtr<ID2D1HwndRenderTarget> rt;
    ComPtr<ID2D1SolidColorBrush> brush;

    std::map<int, ComPtr<IDWriteTextFormat>> fonts;
    bool init() {
        return SUCCEEDED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, factory.GetAddressOf())) &&
               SUCCEEDED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                             reinterpret_cast<IUnknown**>(write.GetAddressOf())));
    }
    void discard() {
        brush.Reset();
        rt.Reset();
    }
    bool begin(HWND hwnd, float dpi) {
        RECT r{};
        GetClientRect(hwnd, &r);
        if (!r.right || !r.bottom)
            return false;
        auto size = SizeU(UINT(r.right), UINT(r.bottom));
        if (rt && (rt->GetPixelSize().width != size.width || rt->GetPixelSize().height != size.height))
            if (FAILED(rt->Resize(size)))
                discard();
        if (!rt) {
            if (FAILED(factory->CreateHwndRenderTarget(
                    RenderTargetProperties(),
                    HwndRenderTargetProperties(hwnd, size, D2D1_PRESENT_OPTIONS_IMMEDIATELY), &rt)))
                return false;
            if (FAILED(rt->CreateSolidColorBrush(ColorF(0xffffff), &brush))) {
                discard();
                return false;
            }
        }
        rt->SetDpi(dpi, dpi);
        rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        rt->BeginDraw();
        rt->Clear(ColorF(0x0b0b0b));
        return true;
    }
    ID2D1Brush* ink(int v) {
        brush->SetColor(ColorF(UINT(v) * 0x10101));
        return brush.Get();
    }
    void round(float x, float y, float w, float h, float r, int c, bool outline = false) {
        auto box = RoundedRect(RectF(x, y, x + w, y + h), r, r);
        if (outline)
            rt->DrawRoundedRectangle(box, ink(c));
        else
            rt->FillRoundedRectangle(box, ink(c));
    }
    void dot(float x, float y, float r, int c) { rt->FillEllipse(Ellipse(Point2F(x, y), r, r), ink(c)); }
    void line(float x, float y, float u, float v, int c, float stroke = 1.6f) {
        rt->DrawLine(Point2F(x, y), Point2F(u, v), ink(c), stroke);
    }
    void path(std::initializer_list<D2D1_POINT_2F> p, int c, bool fill = false, float stroke = 1.7f) {
        ComPtr<ID2D1PathGeometry> geom;
        ComPtr<ID2D1GeometrySink> sink;
        if (FAILED(factory->CreatePathGeometry(&geom)) || FAILED(geom->Open(&sink)))
            return;
        sink->BeginFigure(*p.begin(), fill ? D2D1_FIGURE_BEGIN_FILLED : D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddLines(p.begin() + 1, UINT(p.size() - 1));
        sink->EndFigure(fill ? D2D1_FIGURE_END_CLOSED : D2D1_FIGURE_END_OPEN);
        if (FAILED(sink->Close()))
            return;
        if (fill)
            rt->FillGeometry(geom.Get(), ink(c));
        else
            rt->DrawGeometry(geom.Get(), ink(c), stroke);
    }
    void text(const std::wstring& s, float x, float y, float w, float h, int px, int color, bool bold = false,
              DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_CENTER) {
        auto& f = fonts[px * 2 + int(bold)];
        if (!f) {
            if (FAILED(write->CreateTextFormat(
                    L"Segoe UI", nullptr, bold ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
                    DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, float(px), L"en-us", &f)))
                return;
            f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
            ComPtr<IDWriteInlineObject> dots;
            if (SUCCEEDED(write->CreateEllipsisTrimmingSign(f.Get(), &dots)))
                f->SetTrimming(&trim, dots.Get());
        }
        f->SetTextAlignment(align);
        rt->DrawText(s.data(), UINT(s.size()), f.Get(), RectF(x, y, x + w, y + h), ink(color),
                     D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
    void folder(float x, float y, int c) {
        path({{x - 9, y - 6},
              {x - 3, y - 6},
              {x, y - 3.5f},
              {x + 9, y - 3.5f},
              {x + 9, y + 7},
              {x - 9, y + 7},
              {x - 9, y - 6.8f}},
             c);
        line(x - 9, y - .5f, x + 9, y - .5f, c, 1.35f);
    }
    void waves(float w, float y) {
        // Fine contour lines, drawn only for the empty state.
        for (int i = 0; i < 27; ++i) {
            float f = float(i) / 26, edge = w * .5f - 112;
            for (float side : {-1.f, 1.f}) {
                auto point = [&](float t) {
                    float a = side < 0 ? .4f : 3.55f;
                    float dy = (55 * std::sin(5 * t + a + f * 1.35f) + 95 * (f - .5f)) * t;
                    return Point2F(w * .5f + side * (111 + edge * t), y + dy);
                };
                auto last = point(0);
                for (int j = 1; j <= 65; ++j) {
                    float t = float(j) / 65;
                    auto p = point(t);
                    rt->DrawLine(last, p, ink(11 + int((14 + 21 * f) * t * t)), .85f);
                    last = p;
                }
            }
        }
    }
    void mark(float x, float y) {
        path({{x - 34, y - 35}, {x - 26, y - 31}, {x - 26, y + 31}, {x - 34, y + 35}}, 119, true);
        path({{x - 19, y - 27}, {x - 11, y - 23}, {x - 11, y + 23}, {x - 19, y + 27}}, 184, true);
        path({{x - 4, y - 19}, {x + 32, y}, {x - 4, y + 19}}, 250, true);
    }
    void slider(const Box& b, double val, bool hot, bool center = false) {
        float x = b.x + 5, w = b.w - 10, y = b.cy();
        float px = x + w * float(ratio(val, 1));
        round(x, y - 1.6f, w, 3.2f, 1.6f, 64);
        float start = center ? x + w / 2 : x;
        round(std::min(start, px), y - 1.6f, std::abs(px - start), 3.2f, 1.6f, 235);
        if (center)
            line(start, y - 5, start, y + 5, 168, 1);
        dot(px, y, hot ? 6.6f : 4.7f, 250);
    }
    void button(const Box& b, const View& s) {
        float x = b.cx(), y = b.cy();
        bool hot = s.hot == b.id || s.drag == b.id;
        int c = hot ? 255 : 208;

        if (hot && (b.id == Id::Mute || b.id == Id::Open || b.id == Id::Full || b.id == Id::Adjust))
            round(x - 18, y - 18, 36, 36, 9, 39);
        switch (b.id) {
        case Id::Seek:
            slider(b, s.drag == Id::Seek ? s.preview : ratio(s.pos, s.duration), hot);
            break;
        case Id::Volume:
            slider(b, s.muted ? 0 : s.volume / 100, hot);
            break;
        case Id::Play:
            dot(x, y, hot ? 20.f : 18.f, hot ? 255 : 241);
            if (s.paused || s.ended)
                path({{x - 4.5f, y - 7.5f}, {x + 8, y}, {x - 4.5f, y + 7.5f}}, 14, true);
            else {
                round(x - 6, y - 6.5f, 4, 13, 1, 14);
                round(x + 2, y - 6.5f, 4, 13, 1, 14);
            }
            break;
        case Id::Mute:
            path({{x - 9, y - 3.5f},
                  {x - 5, y - 3.5f},
                  {x, y - 8},
                  {x, y + 8},
                  {x - 5, y + 3.5f},
                  {x - 9, y + 3.5f}},
                 c, true);
            if (s.muted || s.volume <= 0) {
                line(x + 4, y - 3, x + 10, y + 3, c);
                line(x + 4, y + 3, x + 10, y - 3, c);
            } else {
                path({{x + 3, y - 4}, {x + 5, y - 2}, {x + 5, y + 2}, {x + 3, y + 4}}, c);
                if (s.volume > 45)
                    path(
                        {{x + 6, y - 7}, {x + 8.5f, y - 4}, {x + 9.5f, y}, {x + 8.5f, y + 4}, {x + 6, y + 7}},
                        c);
            }
            break;
        case Id::Open:
            folder(x, y, c);
            break;
        case Id::Full:
            for (float i : {-1.f, 1.f})
                for (float j : {-1.f, 1.f}) {
                    float a = s.full ? 3.f : 8.f, b2 = 11 - a;
                    path({{x + i * b2, y + j * a}, {x + i * a, y + j * a}, {x + i * a, y + j * b2}}, c, false,
                         1.9f);
                }
            break;
        case Id::Adjust:
            if (s.adjust) {
                round(x - 18, y - 18, 36, 36, 9, 244);
                c = 12;
            }
            for (float i : {-1.f, 1.f}) {
                float a = y + 4.5f * i;
                line(x - 9, a, x + 9, a, c);
                dot(x - 3 * i, a, 3.4f, c);
                dot(x - 3 * i, a, 1.7f, s.adjust ? 244 : 14);
            }
            break;
        case Id::Saturation:
            text(L"Saturation", b.x - 97, b.y, 93, b.h, 14, 192, true);
            slider(b, (s.saturation + 100.) / 200, hot, true);
            text(std::to_wstring(s.saturation + 100) + L"%", b.x + b.w + 3, b.y, 52, b.h, 13, 229);
            break;
        case Id::Reset:
            text(L"Reset", b.x, b.y, b.w, b.h, 14, c, true);
            break;
        case Id::Export:
            round(b.x + 1, b.y + 1, b.w - 2, b.h - 2, 8, hot ? 210 : 245);
            text(s.exporting ? L"Cancel export" : L"Export MP4", b.x, b.y, b.w, b.h, 14, 12, true);
            break;
        case Id::Rate24:
        case Id::Rate30:
        case Id::Rate60: {
            if (b.id == Id::Rate24)
                text(L"Export fps", 14, b.y, 94, b.h, 14, 195, true);
            int rate = b.id == Id::Rate24 ? 24 : b.id == Id::Rate30 ? 30 : 60;
            bool on = (s.limit ? s.limit : 60) == rate;
            round(b.x + 1, b.y + 2, b.w - 2, b.h - 4, 7, on ? 240 : hot ? 55 : 33);
            text(std::to_wstring(rate), b.x, b.y, b.w, b.h, 13, on ? 12 : 220, true);
            break;
        }
        default:
            break;
        }
    }
    void draw(HWND hwnd, View& s, float dpi) {
        if (!begin(hwnd, dpi))
            return;
        auto size = rt->GetSize();
        float w = size.width, h = size.height, x = w / 2;
        if (!s.loaded || !s.video) {
            float y = (h - s.layout.height) * .5f;
            if (!s.loaded)
                waves(w, y);
            mark(x, y - (s.loaded ? 28 : 76));
            text(s.loaded  ? s.name
                 : s.error ? L"Can’t play this file"
                           : L"Stillframe",
                 24, y + (s.loaded ? 19 : -29), w - 48, 48, s.loaded ? 23 : 31, 249, true);
            if (!s.loaded) {
                if (s.loading)
                    text(L"Opening…", 0, y + 32, w, 42, 15, 175);
                else {
                    Box b{Id::Open, x - 91, y + 41, 182, 46};
                    round(b.x, b.y, b.w, b.h, 12, s.hot == Id::Open ? 217 : 246);
                    folder(x - 65, b.cy(), 20);
                    text(L"Open file", x - 48, b.y, 75, b.h, 15, 13, true);
                    round(x + 32, b.y + 11, 47, 24, 5, 205, true);
                    text(L"Ctrl O", x + 32, b.y, 47, b.h, 12, 76, true);
                    if (s.focus == Id::Open)
                        round(b.x - 4, b.y - 4, b.w + 8, b.h + 8, 15, 198, true);
                    text(s.error ? L"Choose a local video, image or audio file" : L"or drop a file here", 0,
                         y + 96, w, 26, 14, 155);
                }
            }
        }
        if (s.loaded) {
            rt->SetTransform(Matrix3x2F::Translation(0, s.offset));
            float y = s.layout.height - 36;
            round(0, 0, w, s.layout.height, 0, 15);
            for (auto& b : s.layout.items) {
                button(b, s);
                if (b.id == s.focus)
                    round(b.x - 1, b.y - 1, b.w + 2, b.h + 2, 9, 180, true);
            }
            auto vol = s.layout.find(Id::Volume);
            float left = vol ? vol->x + vol->w + 16 : 25;
            double p = s.drag == Id::Seek ? s.preview * s.duration : s.pos;
            std::wstring status = s.exporting ? L"Exporting…" : s.notice;
            auto times = clockText(p) + L"   /   " + clockText(s.duration);
            if (s.still)
                times = L"Still image   ·   5 s video";
            bool meta = w > 725 && s.video && s.height > 0 && !s.still;
            text(!meta && !status.empty() ? status : times, left, y - 18, w - 153 - left, 36, 14, 204, false,
                 DWRITE_TEXT_ALIGNMENT_LEADING);
            if (meta) {
                wchar_t info[64];
                swprintf_s(info, L"%dp   ·   %.2g fps", s.height, s.fps);
                if (s.fps > 0 && s.fps < 100)
                    swprintf_s(info, L"%dp   ·   %g fps", s.height, std::round(s.fps * 100) / 100);

                text(status.empty() ? info : status, w - 374, y - 18, 209, 36, 13, 154, false,
                     DWRITE_TEXT_ALIGNMENT_TRAILING);
            }
            if (s.hot == Id::Seek && s.seekable && w >= 84 && s.layout.find(Id::Seek)) {
                auto b = s.layout.find(Id::Seek);
                float t = std::clamp(s.pointer, 42.f, w - 42);
                round(t - 38, b->cy() - 11, 76, 22, 6, 54);
                text(clockText(s.duration * b->fraction(s.pointer)), t - 38, b->cy() - 11, 76, 22, 12, 255);
            }
            rt->SetTransform(Matrix3x2F::Identity());
        }
        if (FAILED(rt->EndDraw())) {
            discard();
            InvalidateRect(hwnd, nullptr, FALSE);
        }
    }
};
