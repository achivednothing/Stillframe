#pragma once
#include <mpv/client.h>
#include <atomic>
#include <bit>
#include <filesystem>
#include <initializer_list>
#include <utility>
#include <vector>

namespace fs = std::filesystem;
constexpr UINT EngineReady = WM_APP + 10;
struct Engine {
    HMODULE library{};
    mpv_handle* ctx{};
    HWND notify{};
    std::atomic<bool> pending{};
    enum Tag : uint64_t { Normal = 1, Limit, Saturate, Quit, Load = 100 };
    // clang-format off
#define MPV_API(X)              \
    X(create)                   \
    X(initialize)               \
    X(set_option_string)        \
    X(command_async)            \
    X(wait_event)               \
    X(set_wakeup_callback)      \
    X(terminate_destroy)        \
    X(observe_property)         \
    X(get_property)             \
    X(get_property_string)      \
    X(free)                     \
    X(set_property_async)
    // clang-format on
#define DECLARE(name) decltype(&mpv_##name) name{};
    MPV_API(DECLARE)
#undef DECLARE
    bool start(HWND parent, HWND video) {
        notify = parent;
        wchar_t exe[32768];
        auto n = GetModuleFileNameW(nullptr, exe, DWORD(std::size(exe)));
        if (!n || n >= std::size(exe))
            return false;
        auto path = fs::path(exe).parent_path() / L"libmpv-2.dll";
        library = LoadLibraryExW(path.c_str(), nullptr,
                                 LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!library)
            return false;
#define BIND(name)                                                                                           \
    name = std::bit_cast<decltype(name)>(GetProcAddress(library, "mpv_" #name));                             \
    if (!name)                                                                                               \
        return false;
        MPV_API(BIND)
#undef BIND
#undef MPV_API
        ctx = create();
        if (!ctx)
            return false;
        std::string id = std::to_string(HandleToULong(video));
        const std::pair<const char*, const char*> options[] = {
            {"wid", id.c_str()},
            {"config", "no"},
            {"load-scripts", "no"},
            {"osc", "no"},
            {"input-default-bindings", "no"},
            {"input-vo-keyboard", "no"},
            {"input-cursor", "no"},
            {"input-builtin-drag-and-drop", "no"},
            {"window-dragging", "no"},
            {"osd-level", "0"},
            {"access-references", "no"},
            {"autoload-files", "no"},
            {"audio-display", "no"},
            {"ytdl", "no"},
            {"demuxer", "lavf"},
            {"demuxer-lavf-o",
             "protocol_whitelist=file,format_whitelist=[mov,mp4,m4a,3gp,3g2,mj2,matroska,webm,avi,mpeg,"
             "mpegts,asf,flv,ogg,mp3,aac,flac,wav,aiff,png_pipe,jpeg_pipe,bmp_pipe]"},
            {"idle", "yes"},
            {"keep-open", "yes"},
            {"image-display-duration", "5"},
            {"save-position-on-quit", "no"},
            {"resume-playback", "no"},
            {"volume-max", "100"},
            {"volume", "80"},
            {"vo", "gpu-next"},
            {"gpu-api", "d3d11"},
            {"hwdec", "d3d11va"},
            {"video-sync", "audio"},
            {"dscale", "lanczos"},
            {"correct-downscaling", "yes"},
            {"interpolation", "no"},
            {"framedrop", "vo"}};
        for (auto [key, value] : options)
            if (set_option_string(ctx, key, value) < 0)
                return false;
        if (initialize(ctx) < 0)
            return false;
        for (auto key : {"pause", "mute", "eof-reached", "seekable"})
            observe_property(ctx, 0, key, MPV_FORMAT_FLAG);
        for (auto key : {"time-pos", "duration", "container-fps", "volume"})
            observe_property(ctx, 0, key, MPV_FORMAT_DOUBLE);
        for (auto key : {"width", "height"})
            observe_property(ctx, 0, key, MPV_FORMAT_INT64);
        set_wakeup_callback(
            ctx,
            [](void* data) {
                auto& e = *static_cast<Engine*>(data);
                if (!e.pending.exchange(true) && !PostMessageW(e.notify, EngineReady, 0, 0))
                    e.pending = false;
            },
            this);
        return true;
    }
    void finish() {
        if (ctx) {
            set_wakeup_callback(ctx, nullptr, nullptr);
            terminate_destroy(ctx);
            ctx = nullptr;
        }
        if (library) {
            FreeLibrary(library);
            library = nullptr;
        }
    }
    ~Engine() { finish(); }
    bool cmd(std::initializer_list<const char*> args, uint64_t tag = Normal) {
        std::vector<const char*> a(args);
        a.push_back(nullptr);
        return command_async(ctx, tag, a.data()) >= 0;
    }
    bool flag(const char* key, bool value) {
        int v = value;
        return set_property_async(ctx, Normal, key, MPV_FORMAT_FLAG, &v) >= 0;
    }
    bool number(const char* key, double v, uint64_t tag = Normal) {
        return set_property_async(ctx, tag, key, MPV_FORMAT_DOUBLE, &v) >= 0;
    }
    template <typename T> T get(const char* key, mpv_format fmt, T fallback) const {
        T v{};
        return get_property(ctx, key, fmt, &v) < 0 ? fallback : v;
    }
    std::string text(const char* key) const {
        char* data = get_property_string(ctx, key);
        std::string result = data ? data : "";
        if (data)
            free(data);
        return result;
    }
};

inline std::string utf8(const std::wstring& s) {
    const int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s.data(), int(s.size()), nullptr, 0,
                                         nullptr, nullptr);
    std::string bytes(size, '\0');
    if (size)
        WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s.data(), int(s.size()), bytes.data(), size,
                            nullptr, nullptr);
    return bytes;
}
