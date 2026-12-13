#pragma once
#include <algorithm>
#include <cmath>
#include <cwchar>
#include <string>
#include <vector>

inline std::wstring clockText(double seconds) {
    int t = std::isfinite(seconds) ? int(std::clamp(seconds, 0., 999999999.)) : 0;
    wchar_t result[32];
    if (t >= 3600)
        swprintf_s(result, L"%d:%02d:%02d", t / 3600, t / 60 % 60, t % 60);
    else
        swprintf_s(result, L"%d:%02d", t / 60, t % 60);
    return result;
}
inline double ratio(double x, double extent) {
    return extent > 0 && std::isfinite(x) ? std::clamp(x / extent, 0., 1.) : 0.;
}
inline int saturationAt(double t) {
    int s = int(std::round(ratio(t, 1) * 200)) - 100;
    return std::abs(s) <= 2 ? 0 : s;
}
inline std::string fpsFilter(int limit, double source) {
    if (!limit || !(source > limit + .01))
        return {};
    return "lavfi=[fps=" + std::to_string(limit) + "]";
}

enum class Id {
    None,
    Open,
    Seek,
    Play,
    Mute,
    Volume,
    Adjust,
    Full,
    Export,
    Rate24,
    Rate30,
    Rate60,
    Saturation,
    Reset
};
struct Box {
    Id id;
    float x, y, w, h;
    float cx() const { return x + w / 2; }
    float cy() const { return y + h / 2; }
    double fraction(float px) const { return ratio(px - x - 5, w - 10); }
    bool inside(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};
struct Layout {
    std::vector<Box> items;
    float height;
    Layout(float width, bool loaded, bool video, bool adjust, bool still = false) {
        width = std::max(width, 540.f);
        height = 0;
        if (!loaded)
            return;
        if (adjust && video) {
            bool narrow = width < 780;
            float sx = narrow ? 112.f : 360.f, sy = narrow ? 55.f : 12.f;
            float end = narrow ? width - 140 : width - 262;
            items = {{Id::Rate24, 112, 12, 44, 34},     {Id::Rate30, 156, 12, 44, 34},
                     {Id::Rate60, 200, 12, 44, 34},     {Id::Saturation, sx, sy, end - sx, 34},
                     {Id::Reset, end + 60, sy, 62, 34}, {Id::Export, width - 132, 12, 112, 34}};
            height = sy + 43;
        }
        float y = height;
        if (!still) {
            items.push_back({Id::Seek, 15, y, width - 30, 22});
            y += 23;
            items.push_back({Id::Play, 16, y, 44, 44});
            items.push_back({Id::Mute, 71, y, 38, 44});
            items.push_back({Id::Volume, 109, y, width < 660 ? 68.f : 103.f, 44});
        } else
            y += 8;
        items.push_back({Id::Open, width - 151, y, 42, 44});
        if (video)
            items.push_back({Id::Adjust, width - 104, y, 42, 44});
        items.push_back({Id::Full, width - 57, y, 42, 44});
        height += still ? 66 : 81;
    }
    const Box* find(Id id) const {
        for (auto& b : items)
            if (b.id == id)
                return &b;
        return nullptr;
    }
    Id hit(float x, float y) const {
        for (auto& b : items)
            if (b.inside(x, y))
                return b.id;
        return Id::None;
    }
};
