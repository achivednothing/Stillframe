#pragma once
#include <cstdio>

// Enabled only by the explicit --probe test switch. Never record a filename.
inline void report(HWND hwnd, HWND panel, const Engine& e, const View& s) {
    auto number = [&](const char* name) { return e.get(name, MPV_FORMAT_DOUBLE, -1.); };
    auto count = [&](const char* name) { return e.get(name, MPV_FORMAT_INT64, int64_t(-1)); };
    char data[1500];
    int n = sprintf_s(
        data,
        "{\"hwnd\":%lu,\"panel\":%lu,\"ms\":%llu,\"loaded\":%d,\"video\":%d,\"error\":%d,"
        "\"paused\":%d,\"ended\":%d,\"full\":%d,\"adjust\":%d,\"limit\":%d,\"muted\":%d,\"volume\":%.1f,"
        "\"pos\":%.4f,\"speed\":%.3f,\"width\":%lld,\"height\":%lld,\"fps\":%.4f,\"filtered\":%.4f,"
        "\"hw\":\"%s\",\"vo\":\"%s\",\"drops\":%lld,\"decoder\":%lld,\"saturation\":%lld,\"avsync\":%.4f}\n",
        HandleToULong(hwnd), HandleToULong(panel), GetTickCount64(), s.loaded, s.video, s.error, s.paused,
        s.ended, s.full, s.adjust, s.limit, s.muted, s.volume, number("time-pos"), number("speed"),
        count("width"), count("height"), number("container-fps"), number("estimated-vf-fps"),
        e.text("hwdec-current").c_str(), e.text("current-vo").c_str(), count("frame-drop-count"),
        count("decoder-frame-drop-count"), count("saturation"), number("avsync"));
    DWORD written = 0;
    if (n > 0)
        WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), data, DWORD(n), &written, nullptr);
}
