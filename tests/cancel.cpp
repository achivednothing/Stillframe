#include <windows.h>
#include <cassert>
#include <cstdio>
#include "../src/export.h"
int main() {
    using namespace encode;
    assert(onExit(true, true, 1) == Completion::Discard);
    assert(onExit(true, false, 0) == Completion::Discard);
    assert(onExit(true, true, 0) == Completion::Discard);
    assert(onExit(false, true, 1) == Completion::Retry);
    assert(onExit(false, false, 1) == Completion::Discard);
    assert(onExit(false, true, 0) == Completion::Publish);
    puts("PASS: cancellation blocks retry and publication even after a timeout");
}
