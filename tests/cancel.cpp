#include <windows.h>
#include <cassert>
#include <cstdio>
#include <fstream>
#include "../src/export.h"
int main() {
    using namespace encode;
    assert(onExit(true, true, 1) == Completion::Discard);
    assert(onExit(true, false, 0) == Completion::Discard);
    assert(onExit(true, true, 0) == Completion::Discard);
    assert(onExit(false, true, 1) == Completion::Retry);
    assert(onExit(false, false, 1) == Completion::Discard);
    assert(onExit(false, true, 0) == Completion::Publish);
    auto source = fs::absolute(L"build/suggest/test clip.mp4");
    auto dir = source.parent_path();
    assert(fs::create_directory(dir));
    auto first = dir / L"test clip - 60fps.mp4";
    assert(suggest(source, 60) == first);
    std::ofstream(first).put('x');
    assert(suggest(source, 60) == dir / L"test clip - 60fps (2).mp4");
    assert(suggest(source, 30) == dir / L"test clip - 30fps.mp4");
    assert(fs::remove(first));
    assert(fs::remove(dir));
    puts("PASS: cancellation blocks retry and publication even after a timeout");
}
