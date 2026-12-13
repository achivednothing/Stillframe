#include <cassert>
#include <cstdio>
#ifdef NDEBUG
#error Tests require assertions
#endif
#include "../src/controls.h"
int main() {
    assert(clockText(0) == L"0:00");
    assert(clockText(75.8) == L"1:15");
    assert(clockText(3602) == L"1:00:02");
    assert(clockText(-1) == L"0:00");
    assert(ratio(3, 0) == 0 && ratio(7, 5) == 1 && ratio(-5, 6) == 0);
    assert(ratio(1, 4) == .25);
    assert(saturationAt(.5) == 0 && saturationAt(0) == -100 && saturationAt(1) == 100);
    assert(saturationAt(.51) == 0 && saturationAt(.6) == 20);
    assert(fpsFilter(0, 60).empty() && fpsFilter(60, 59.94).empty());
    assert(fpsFilter(30, 23.976).empty() && fpsFilter(24, 0).empty());
    assert(fpsFilter(30, 60) == "lavfi=[fps=30]");
    assert(fpsFilter(24, 30) == "lavfi=[fps=24]");
    assert(fpsFilter(60, 120) == "lavfi=[fps=60]");
    for (int w : {540, 600, 800, 1024, 1800}) {
        Layout l(float(w), true, true, true);
        for (auto& a : l.items) {
            assert(a.x >= 0 && a.x + a.w <= w && a.y >= 0 && a.y + a.h <= l.height);
            assert(l.hit(a.x + a.w / 2, a.y + a.h / 2) == a.id);
            for (auto& b : l.items)
                if (a.id != b.id)
                    assert(a.x + a.w <= b.x || b.x + b.w <= a.x || a.y + a.h <= b.y || b.y + b.h <= a.y);
        }
        assert(l.find(Id::Rate60) && l.find(Id::Adjust) && l.find(Id::Saturation));
        assert(l.find(Id::Export) && l.find(Id::Export)->w >= 100);
        assert(!Layout(float(w), true, false, false).find(Id::Export));
        assert(l.find(Id::Seek)->fraction(-1) == 0 && l.find(Id::Seek)->fraction(9999) == 1);
        Layout image(float(w), true, true, true, true);
        assert(image.find(Id::Export) && !image.find(Id::Volume) && !image.find(Id::Seek));
        assert(!image.find(Id::Play) && image.find(Id::Saturation));
        Layout audio(float(w), true, false, false);
        assert(!audio.find(Id::Adjust) && audio.find(Id::Play));
    }
    puts("PASS: timeline, neutral saturation, FPS limits, layout & hit tests");
}
