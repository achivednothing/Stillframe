#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <dwmapi.h>
#include <string_view>
#include "controls.h"
#include "engine.h"
#include "export.h"
#include "paint.h"
#include "probe.h"

namespace {
constexpr wchar_t title[] = L"Stillframe";
constexpr DWORD normalStyle = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
enum Clock : UINT_PTR { Hide = 1, Click, Probe, Notice, Encoding };
struct Player {
    HWND window{}, surface{}, panel{};
    WINDOWPLACEMENT saved{};
    Canvas canvas;
    Engine engine;
    encode::Job job;
    fs::path current;
    View s;
    float scale = 1;
    bool testing{}, closing{}, hidden{}, openingDialog{};
    ULONGLONG lastDraw{};
    std::wstring queued;
    int64_t playingId = -1;
    uint64_t loadSerial = Engine::Load;
    Id down{};
    float viewWidth{}, viewHeight{};
    int px(float x) const { return int(std::round(x * scale)); }
    void paint() {
        if (panel)
            InvalidateRect(panel, nullptr, FALSE);
    }
    void arrange() {
        if (!panel || IsIconic(window))
            return;
        RECT r{};
        GetClientRect(window, &r);
        if (!r.right || !r.bottom)
            return;
        viewWidth = r.right / scale;
        viewHeight = r.bottom / scale;
        s.layout = Layout(viewWidth, s.loaded, s.video, s.adjust, s.still);
        if (!s.layout.find(s.focus))
            s.focus = Id::None;
        if (!s.layout.find(s.hot))
            s.hot = Id::None;
        if (s.drag != Id::None && !s.layout.find(s.drag))
            cancelDrag();
        int bar = px(s.layout.height);
        int top = (s.video && s.loaded) ? std::max(0, int(r.bottom) - bar) : 0;
        s.offset = top ? 0 : std::max(0.f, viewHeight - s.layout.height);
        SetWindowPos(surface, HWND_BOTTOM, 0, 0, r.right, s.full ? r.bottom : std::max(1L, r.bottom - bar),
                     SWP_NOACTIVATE | ((s.video && s.loaded) ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
        SetWindowPos(panel, HWND_TOP, 0, top, r.right, r.bottom - top,
                     SWP_NOACTIVATE | (hidden ? SWP_HIDEWINDOW : SWP_SHOWWINDOW));
        paint();
    }
    void showUI() {
        KillTimer(window, Hide);
        if (hidden) {
            hidden = false;
            arrange();
            SetCursor(LoadCursorW(nullptr, IDC_ARROW));
        }
        if (s.full && s.loaded && s.video && !s.adjust && !s.paused && !s.ended && s.drag == Id::None)
            SetTimer(window, Hide, 2100, nullptr);
    }
    void message(const std::wstring& msg) {
        s.notice = msg;
        SetTimer(window, Notice, 2800, nullptr);
        paint();
    }
    void fullscreen() {
        if (!s.full) {
            saved.length = sizeof(saved);
            GetWindowPlacement(window, &saved);
            MONITORINFO mi{};
            mi.cbSize = sizeof(mi);
            if (!GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &mi))
                return;
            s.full = true;
            auto r = mi.rcMonitor;
            SetWindowLongPtrW(window, GWL_STYLE, WS_POPUP | WS_VISIBLE | WS_CLIPCHILDREN);
            SetWindowPos(window, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top,
                         SWP_FRAMECHANGED | SWP_NOACTIVATE);
        } else {
            s.full = false;
            SetWindowLongPtrW(window, GWL_STYLE, normalStyle | WS_VISIBLE);
            SetWindowPlacement(window, &saved);
            SetWindowPos(window, nullptr, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        }
        showUI();
        arrange();
    }
    void fail() {
        s.loaded = s.loading = s.video = s.adjust = false;
        s.error = true;
        SetWindowTextW(window, title);
        showUI();
        arrange();
    }
    void next() {
        if (!queued.empty()) {
            auto name = std::exchange(queued, {});
            open(name);
        }
    }
    void open(const std::wstring& input) {
        if (closing || input.empty() || job.active())
            return;
        if (s.loading) {
            queued = input;
            return;
        }
        std::error_code ec;
        fs::path file = fs::absolute(input, ec);
        // Accept a single local drive path, never a URL, directory, device or playlist.
        if (ec || !encode::media(file)) {
            if (!s.loaded)
                fail();
            else
                message(L"Choose a local media file");
            return;
        }
        KillTimer(window, Click);
        cancelDrag();
        s.hot = s.focus = Id::None;
        s.pos = s.duration = s.fps = 0;
        s.limit = s.saturation = s.height = 0;
        s.video = s.loaded = s.ended = s.error = s.adjust = s.paused = s.seekable = false;
        current = file;
        s.still = encode::picture(file);
        s.adjust = s.still;
        s.name = file.filename().native();
        s.notice.clear();
        s.loading = true;
        SetWindowTextW(window, (s.name + L"  —  " + title).c_str());
        showUI();
        arrange();
        auto bytes = utf8(file.native());
        engine.cmd({"set", "vf", ""});
        engine.number("saturation", 0);
        engine.flag("pause", false);
        if (bytes.empty() || !engine.cmd({"loadfile", bytes.c_str(), "replace"}, ++loadSerial))
            fail();
    }
    void dialog() {
        if (openingDialog || closing || job.active())
            return;
        KillTimer(window, Click);
        openingDialog = true;
        ComPtr<IFileOpenDialog> dlg;
        if (SUCCEEDED(
                CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg)))) {
            const COMDLG_FILTERSPEC types[] = {
                {L"Video, images and audio",
                 L"*.mp4;*.m4v;*.mkv;*.webm;*.mov;*.avi;*.mpg;*.mpeg;*.ts;*.m2ts;*.wmv;*.flv;*.ogv;*.mp3;*."
                 L"aac;*.flac;*.ogg;*.oga;*.opus;*.wav;*.m4a;*.wma;*.aiff;*.png;*.jpg;*.jpeg;*.bmp"}};
            dlg->SetFileTypes(1, types);
            dlg->SetOptions(FOS_FILEMUSTEXIST | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR |
                            FOS_DONTADDTORECENT);
            if (SUCCEEDED(dlg->Show(window))) {
                ComPtr<IShellItem> item;
                PWSTR path = nullptr;
                if (SUCCEEDED(dlg->GetResult(&item)) &&
                    SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
                    open(path);
                    CoTaskMemFree(path);
                }
            }
        }
        openingDialog = false;
    }
    void exportStatus(encode::Result result) {
        s.exporting = job.active();
        if (result == encode::Result::Running) {
            if (!SetTimer(window, Encoding, 220, nullptr)) {
                job.cancel();
                exportStatus(encode::Result::Failed);
                return;
            }
            paint();
            return;
        }
        KillTimer(window, Encoding);
        if (result == encode::Result::Saved) {
            message(L"MP4 saved");
            return;
        }
        const wchar_t* reason = L"Could not start the export. Please try again.";
        switch (result) {
        case encode::Result::Taken:
            reason = L"That file already exists. Choose a new name to keep both copies.";
            break;
        case encode::Result::BadInput:
            reason = L"The original file is unavailable. Reopen it from a local folder.";
            break;
        case encode::Result::BadTarget:
            reason = L"Choose an MP4 name in a local folder, not a network drive, link or cloud placeholder.";
            break;
        case encode::Result::NoWrite:
            reason = L"Can't create a temporary file here. Choose a writable folder with enough free space.";
            break;
        case encode::Result::NoEncoder:
            reason = L"Can't start ffmpeg.exe. Keep it beside Stillframe.exe or run Setup.cmd again.";
            break;
        case encode::Result::EncodeError:
            reason = L"FFmpeg could not finish encoding. Check the source file and free space on the "
                     L"destination drive.";
            break;
        case encode::Result::SaveError:
            reason =
                L"Windows could not save the finished video. Try a shorter name or another local folder.";
            break;
        default:
            break;
        }
        paint();
        MessageBoxW(window, reason, L"MP4 not saved", MB_OK | MB_ICONWARNING);
    }
    void save() {
        if (openingDialog || !s.loaded || !s.video || closing)
            return;
        if (job.active()) {
            bool discarded = job.cancel();
            if (job.active()) {
                message(L"Couldn’t stop export");
                return;
            }
            KillTimer(window, Encoding);
            s.exporting = false;
            message(discarded ? L"Export cancelled" : L"Temporary file remains");
            return;
        }
        if (!s.adjust) {
            s.adjust = true;
            arrange();
        }
        KillTimer(window, Click);
        int rate = s.limit ? s.limit : 60;
        int saturation = 100 + s.saturation;
        auto source = current;
        auto suggested = encode::suggest(source, rate);
        ComPtr<IFileSaveDialog> dlg;
        if (FAILED(
                CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg)))) {
            message(L"Can’t open Save As");
            return;
        }
        COMDLG_FILTERSPEC type{L"MP4 video", L"*.mp4"};
        dlg->SetTitle(L"Export MP4 — choose a new name");
        dlg->SetFileTypes(1, &type);
        dlg->SetDefaultExtension(L"mp4");
        ComPtr<IShellItem> folder;
        if (SUCCEEDED(
                SHCreateItemFromParsingName(source.parent_path().c_str(), nullptr, IID_PPV_ARGS(&folder))))
            dlg->SetFolder(folder.Get());
        if (!suggested.empty())
            dlg->SetFileName(suggested.filename().c_str());
        if (FAILED(dlg->SetOptions(FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR |
                                   FOS_DONTADDTORECENT | FOS_STRICTFILETYPES))) {
            message(L"Can’t configure Save As");
            return;
        }
        openingDialog = true;
        HRESULT result = dlg->Show(window);
        openingDialog = false;
        if (closing || result == HRESULT_FROM_WIN32(ERROR_CANCELLED))
            return;
        ComPtr<IShellItem> item;
        PWSTR path = nullptr;
        if (FAILED(result) || FAILED(dlg->GetResult(&item)) ||
            FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
            message(L"Can’t save there");
            return;
        }
        fs::path target = path;
        CoTaskMemFree(path);
        auto resultStatus = job.start(source, target, rate, saturation);
        if (resultStatus == encode::Result::Taken) {
            auto other = encode::suggest(target, rate);
            if (!other.empty()) {
                auto prompt = L"That file already exists. Save a separate copy as:\n\n" +
                              other.filename().native() + L"?";
                if (MessageBoxW(window, prompt.c_str(), L"Keep both files", MB_YESNO | MB_ICONQUESTION) !=
                    IDYES)
                    return;
                resultStatus = job.start(source, other, rate, saturation);
            }
        }
        if (resultStatus == encode::Result::Running)
            engine.flag("pause", true);
        exportStatus(resultStatus);
    }
    void drop(HDROP files) {
        std::wstring name;
        if (DragQueryFileW(files, 0xffffffff, nullptr, 0) == 1) {
            UINT size = DragQueryFileW(files, 0, nullptr, 0) + 1;
            name.resize(size);
            name.resize(DragQueryFileW(files, 0, name.data(), size));
        }
        DragFinish(files);
        if (!name.empty() && !openingDialog)
            open(name);
    }
    void property(const mpv_event_property& p) {
        if (!p.data || p.format == MPV_FORMAT_NONE)
            return;
        std::string_view key = p.name;
        if (p.format == MPV_FORMAT_FLAG) {
            bool b = *static_cast<int*>(p.data) != 0;
            if (key == "pause") {
                s.paused = b;
                showUI();
            }
            if (key == "mute")
                s.muted = b;
            if (key == "eof-reached") {
                s.ended = b;
                showUI();
            }
            if (key == "seekable")
                s.seekable = b;
        } else if (p.format == MPV_FORMAT_INT64) {
            int v = int(*static_cast<int64_t*>(p.data));

            if (key == "height") {
                s.height = v;
                if (s.loaded && !s.video && v > 0) {
                    s.video = true;
                    arrange();
                }
            }
        } else if (p.format == MPV_FORMAT_DOUBLE) {
            double v = *static_cast<double*>(p.data);
            if (!std::isfinite(v))
                return;
            if (key == "time-pos") {
                s.pos = v;
                auto now = GetTickCount64();
                if (now - lastDraw < 90 && !s.paused)
                    return;
                lastDraw = now;
            }
            if (key == "volume")
                s.volume = v;
            if (key == "duration")
                s.duration = v;
            if (key == "container-fps")
                s.fps = v;
        }
        if (!hidden)
            paint();
    }
    void pump() {
        engine.pending = false;
        while (engine.ctx) {
            auto* ev = engine.wait_event(engine.ctx, 0);
            if (!ev || ev->event_id == MPV_EVENT_NONE)
                break;
            if (ev->event_id == MPV_EVENT_SHUTDOWN) {
                engine.finish();
                DestroyWindow(window);
                return;
            }
            if (closing) {
                if (ev->event_id == MPV_EVENT_COMMAND_REPLY && ev->reply_userdata == Engine::Quit &&
                    ev->error < 0) {
                    engine.finish();
                    DestroyWindow(window);
                    return;
                }
                continue;
            }
            switch (ev->event_id) {
            case MPV_EVENT_START_FILE:
                playingId = static_cast<mpv_event_start_file*>(ev->data)->playlist_entry_id;
                break;
            case MPV_EVENT_FILE_LOADED:
                if (!s.loading) {
                    engine.cmd({"stop"});
                    break;
                }
                s.loaded = true;
                s.loading = false;
                s.height = int(engine.get("height", MPV_FORMAT_INT64, int64_t(0)));
                s.video = s.height > 0;
                s.fps = engine.get("container-fps", MPV_FORMAT_DOUBLE, 0.);
                s.duration = engine.get("duration", MPV_FORMAT_DOUBLE, 0.);
                s.seekable = engine.get("seekable", MPV_FORMAT_FLAG, 0) != 0;
                showUI();
                arrange();
                next();
                break;
            case MPV_EVENT_END_FILE: {
                auto* end = static_cast<mpv_event_end_file*>(ev->data);
                if (end->playlist_entry_id == playingId && (end->reason == MPV_END_FILE_REASON_ERROR ||
                                                            end->reason == MPV_END_FILE_REASON_REDIRECT)) {
                    if (end->reason == MPV_END_FILE_REASON_REDIRECT) {
                        engine.cmd({"stop"});
                        engine.cmd({"playlist-clear"});
                    }
                    fail();
                    next();
                }
                break;
            }
            case MPV_EVENT_PROPERTY_CHANGE:
                property(*static_cast<mpv_event_property*>(ev->data));
                break;
            case MPV_EVENT_COMMAND_REPLY:
            case MPV_EVENT_SET_PROPERTY_REPLY:
                if (ev->error < 0) {
                    if (ev->reply_userdata == loadSerial) {
                        fail();
                        next();
                    } else if (ev->reply_userdata == Engine::Limit) {
                        engine.cmd({"set", "vf", ""});
                        message(L"FPS preview unavailable");
                    } else if (ev->reply_userdata == Engine::Saturate)
                        message(L"Saturation unavailable");
                }
                break;
            default:
                break;
            }
        }
    }
    void play() {
        if (!s.loaded || s.still)
            return;
        if (s.ended) {
            engine.cmd({"seek", "0", "absolute+exact"});
            engine.flag("pause", false);
        } else
            engine.cmd({"cycle", "pause"});
    }
    void seek(double value, bool relative = false) {
        if (s.loaded && s.seekable && s.duration > 0)
            engine.cmd(
                {"seek", std::to_string(value).c_str(), relative ? "relative+exact" : "absolute+exact"});
    }
    void saturate(int n) {
        if (s.video && !s.exporting) {
            // The requested settings belong to the export, not to async preview events.
            s.saturation = std::clamp(n, -100, 100);
            if (!engine.number("saturation", s.saturation, Engine::Saturate))
                message(L"Preview unavailable");
            paint();
        }
    }
    void volume(double v) {
        engine.number("volume", std::clamp(v, 0., 100.));
        engine.flag("mute", false);
    }
    void fps(int n) {
        if (!s.video || s.exporting)
            return;
        if (s.still || s.fps <= 0) {
            s.limit = n;
            paint();
            return;
        }
        auto filter = fpsFilter(n, s.fps);
        if (!engine.cmd({"set", "vf", filter.c_str()}, Engine::Limit))
            message(L"FPS preview unavailable");
        s.limit = n;
        paint();
    }
    void action(Id id) {
        switch (id) {
        case Id::Open:
            dialog();
            break;
        case Id::Play:
            play();
            break;
        case Id::Mute:
            if (s.volume <= 0)
                volume(30);
            else
                engine.cmd({"cycle", "mute"});
            break;
        case Id::Full:
            fullscreen();
            break;
        case Id::Adjust:
            if (s.video) {
                s.adjust = !s.adjust;
                arrange();
            }
            break;
        case Id::Export:
            save();
            break;
        case Id::Rate24:
            fps(24);
            break;
        case Id::Rate30:
            fps(30);
            break;
        case Id::Rate60:
            fps(60);
            break;
        case Id::Reset:
            fps(0);
            saturate(0);
            break;
        default:
            break;
        }
        showUI();
    }
    void key(UINT k, bool repeat) {
        if (closing)
            return;
        bool ctrl = GetKeyState(VK_CONTROL) < 0;
        if (k == 'O' && ctrl && !repeat) {
            dialog();
            return;
        }
        if (k == 'E' && ctrl && !repeat && !job.active()) {
            save();
            return;
        }
        if (k == VK_ESCAPE) {
            if (s.full)
                fullscreen();
            else if (s.adjust)
                action(Id::Adjust);
            s.focus = Id::None;
            paint();
            return;
        }
        if (!s.loaded) {
            if (k == VK_TAB)
                s.focus = Id::Open;
            if ((k == VK_RETURN || k == VK_SPACE) && !repeat && !s.loading)
                dialog();
            paint();
            return;
        }
        showUI();
        if (k == VK_TAB) {
            auto& a = s.layout.items;
            int count = int(a.size());
            int i = 0;
            while (i < count && a[i].id != s.focus)
                ++i;
            int dest = GetKeyState(VK_SHIFT) < 0 ? (i + count - 1) % count : i == count ? 0 : (i + 1) % count;
            s.focus = a[dest].id;
            paint();
            return;
        }
        if (k == VK_LEFT || k == VK_RIGHT) {
            int d = k == VK_LEFT ? -5 : 5;
            if (s.focus == Id::Saturation)
                saturate(s.saturation + d);
            else if (s.focus == Id::Volume)
                volume(s.volume + d);
            else
                seek(d, true);
            return;
        }
        if (k == VK_UP || k == VK_DOWN) {
            volume(s.volume + (k == VK_UP ? 5 : -5));
            return;
        }
        if (k == VK_OEM_4 || k == VK_OEM_6) {
            saturate(s.saturation + (k == VK_OEM_4 ? -5 : 5));
            return;
        }
        if (repeat)
            return;
        switch (k) {
        case VK_RETURN:
            action(s.focus == Id::None ? Id::Full : s.focus);
            break;
        case VK_SPACE:
            play();
            break;
        case 'M':
            action(Id::Mute);
            break;
        case 'F':
        case VK_F11:
            fullscreen();
            break;
        case 'P':
            action(Id::Adjust);
            break;
        case 'R':
            action(Id::Reset);
            break;
        case '0':
            fps(0);
            break;
        case '2':
            fps(24);
            break;
        case '3':
            fps(30);
            break;
        case '6':
            fps(60);
            break;
        default:
            break;
        }
    }
    Id hit(float x, float y) const {
        if (!s.loaded)
            return !s.loading && Box{Id::Open, viewWidth / 2 - 91, viewHeight / 2 + 41, 182, 46}.inside(x, y)
                       ? Id::Open
                       : Id::None;
        return s.layout.hit(x, y - (viewHeight - s.layout.height));
    }
    void cancelDrag() {
        s.drag = down = Id::None;
        if (GetCapture() == window)
            ReleaseCapture();
        paint();
    }
    void pointer(UINT msg, LPARAM lp) {
        float x = GET_X_LPARAM(lp) / scale, y = GET_Y_LPARAM(lp) / scale;
        showUI();
        Id id = hit(x, y);
        bool videoArea = s.loaded && y < viewHeight - s.layout.height;
        s.pointer = x;
        if (s.hot != id || id == Id::Seek) {
            s.hot = id;
            paint();
        }
        if (msg == WM_MOUSEMOVE) {
            TRACKMOUSEEVENT t{sizeof(t), TME_LEAVE, window, 0};
            TrackMouseEvent(&t);
            SetCursor(LoadCursorW(nullptr, id == Id::None ? IDC_ARROW : IDC_HAND));
        }
        if (msg == WM_LBUTTONDBLCLK && videoArea) {
            KillTimer(window, Click);
            fullscreen();
            return;
        }
        if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONDBLCLK) {
            s.focus = Id::None;
            down = id;
            paint();
            if (videoArea) {
                SetTimer(window, Click, GetDoubleClickTime(), nullptr);
                return;
            }
            if (id == Id::Seek || id == Id::Saturation || id == Id::Volume) {
                s.drag = id;
                SetCapture(window);
            }
        }
        if (s.drag != Id::None) {
            auto b = s.layout.find(s.drag);
            if (!b) {
                cancelDrag();
                return;
            }
            s.preview = b->fraction(x);
            if (s.drag == Id::Volume)
                volume(std::round(s.preview * 100));
            if (s.drag == Id::Saturation)
                saturate(saturationAt(s.preview));
            if (msg == WM_LBUTTONUP) {
                if (s.drag == Id::Seek)
                    seek(s.preview * s.duration);
                cancelDrag();
                showUI();
            }
            paint();
            return;
        }
        if (msg == WM_LBUTTONUP && std::exchange(down, Id::None) == id && id != Id::None)
            action(id);
    }
    void timer(UINT_PTR id) {
        if (closing)
            return;
        if (id == Probe) {
            if (testing)
                report(window, panel, engine, s);
            return;
        }
        if (id == Encoding) {
            auto result = job.poll();
            if (result != encode::Result::Running)
                exportStatus(result);
            return;
        }
        KillTimer(window, id);
        if (id == Click)
            play();
        if (id == Notice) {
            s.notice.clear();
            paint();
        }
        if (id == Hide && s.full && s.video && !s.adjust && !s.paused && !s.ended && s.drag == Id::None &&
            !openingDialog) {
            hidden = true;
            ShowWindow(panel, SW_HIDE);
            POINT pt{};
            GetCursorPos(&pt);
            if (WindowFromPoint(pt) == window)
                SetCursor(nullptr);
        }
    }
    LRESULT dispatch(UINT msg, WPARAM wp, LPARAM lp) {
        if (closing && msg == WM_TIMER && wp == 99) {
            engine.finish();
            DestroyWindow(window);
            return 0;
        }
        if (closing && msg != EngineReady && msg != WM_DESTROY && msg != WM_NCDESTROY && msg != WM_CLOSE)
            return DefWindowProcW(window, msg, wp, lp);
        switch (msg) {
        case EngineReady:
            pump();
            return 0;
        case WM_GETMINMAXINFO: {
            RECT r{0, 0, px(540), px(330)};
            AdjustWindowRectExForDpi(&r, normalStyle, FALSE, 0, GetDpiForWindow(window));
            reinterpret_cast<MINMAXINFO*>(lp)->ptMinTrackSize = {r.right - r.left, r.bottom - r.top};
            return 0;
        }
        case WM_SIZE:
            arrange();
            return 0;
        case WM_DPICHANGED: {
            scale = LOWORD(wp) / 96.f;
            auto r = reinterpret_cast<RECT*>(lp);
            MONITORINFO mi{};
            mi.cbSize = sizeof(mi);
            if (s.full && GetMonitorInfoW(MonitorFromRect(r, MONITOR_DEFAULTTONEAREST), &mi))
                r = &mi.rcMonitor;
            SetWindowPos(window, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                         SWP_NOACTIVATE | SWP_NOZORDER);
            arrange();
            return 0;
        }
        case WM_TIMER:
            timer(wp);
            return 0;
        case WM_DROPFILES:
            drop(reinterpret_cast<HDROP>(wp));
            return 0;
        case WM_KEYDOWN:
            key(UINT(wp), (lp & (1LL << 30)) != 0);
            return 0;
        case WM_MOUSEWHEEL:
            if (s.loaded)
                volume(s.volume + GET_WHEEL_DELTA_WPARAM(wp) / 24.);
            return 0;
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_LBUTTONDBLCLK:
        case WM_MOUSEMOVE:
            pointer(msg, lp);
            return 0;
        case WM_MOUSELEAVE:
            s.hot = Id::None;
            paint();
            return 0;
        case WM_CAPTURECHANGED:
        case WM_CANCELMODE:
            KillTimer(window, Click);
            cancelDrag();
            return 0;
        case WM_SETCURSOR:
            if (LOWORD(lp) == HTCLIENT) {
                SetCursor(hidden ? nullptr : LoadCursorW(nullptr, s.hot == Id::None ? IDC_ARROW : IDC_HAND));
                return TRUE;
            }
            break;
        case WM_CLOSE:
            if (job.active() && MessageBoxW(window, L"Cancel the unfinished export and close Stillframe?",
                                            title, MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES)
                return 0;
            if (!job.cancel() && job.active())
                return 0;
            if (!closing) {
                closing = true;
                ShowWindow(window, SW_HIDE);
                if (!engine.ctx || !engine.cmd({"quit"}, Engine::Quit) ||
                    !SetTimer(window, 99, 3000, nullptr)) {
                    engine.finish();
                    DestroyWindow(window);
                }
            }
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(window, msg, wp, lp);
    }
    static LRESULT CALLBACK windowProc(HWND h, UINT m, WPARAM w, LPARAM l) {
        auto app = reinterpret_cast<Player*>(GetWindowLongPtrW(h, GWLP_USERDATA));
        if (m == WM_NCCREATE) {
            app = static_cast<Player*>(reinterpret_cast<CREATESTRUCT*>(l)->lpCreateParams);
            SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
            app->window = h;
        }
        return app ? app->dispatch(m, w, l) : DefWindowProcW(h, m, w, l);
    }
    static LRESULT CALLBACK panelProc(HWND h, UINT m, WPARAM w, LPARAM l) {
        if (m == WM_ERASEBKGND)
            return 1;
        if (m == WM_NCHITTEST)
            return HTTRANSPARENT;
        if (m == WM_PAINT) {
            PAINTSTRUCT ps{};
            BeginPaint(h, &ps);
            auto app = reinterpret_cast<Player*>(GetWindowLongPtrW(GetParent(h), GWLP_USERDATA));
            if (app)
                app->canvas.draw(h, app->s, 96 * app->scale);
            EndPaint(h, &ps);
            return 0;
        }
        return DefWindowProcW(h, m, w, l);
    }
    int run(HINSTANCE instance, int show) {
        int argc = 0;
        wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        if (argc > 1 && std::wstring_view(argv[1]) == L"--export") {
            int result = encode::run(argc, argv);
            LocalFree(argv);
            return result;
        }
        testing = argc > 1 && std::wstring_view(argv[1]) == L"--probe";
        int at = testing ? 2 : 1;
        std::wstring initial = argc > at ? argv[at] : L"";
        if (argv)
            LocalFree(argv);
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_DBLCLKS;
        wc.hInstance = instance;
        wc.lpfnWndProc = windowProc;
        wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
        wc.lpszClassName = L"Stillframe.Window";
        if (!RegisterClassExW(&wc) || !canvas.init())
            return 2;
        wc.lpszClassName = L"Stillframe.Panel";
        wc.lpfnWndProc = panelProc;
        if (!RegisterClassExW(&wc))
            return 2;
        scale = GetDpiForSystem() / 96.f;
        RECT work{};
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
        int w = std::min(px(1024), int(work.right - work.left)),
            h = std::min(px(691), int(work.bottom - work.top));
        if (!CreateWindowExW(0, L"Stillframe.Window", title, normalStyle, (work.right + work.left - w) / 2,
                             (work.bottom + work.top - h) / 2, w, h, nullptr, nullptr, instance, this))
            return 2;
        scale = GetDpiForWindow(window) / 96.f;
        BOOL dark = TRUE;
        COLORREF bg = RGB(11, 11, 11);
        DwmSetWindowAttribute(window, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
        DwmSetWindowAttribute(window, DWMWA_CAPTION_COLOR, &bg, sizeof(bg));
        constexpr DWORD child = WS_CHILD | WS_CLIPSIBLINGS | WS_DISABLED;
        surface = CreateWindowExW(0, L"STATIC", nullptr, child | WS_CLIPCHILDREN | SS_BLACKRECT, 0, 0, w, h,
                                  window, nullptr, instance, nullptr);
        panel = CreateWindowExW(0, L"Stillframe.Panel", nullptr, child, 0, 0, w, h, window, nullptr, instance,
                                nullptr);
        if (!surface || !panel || !engine.start(window, surface)) {
            if (!testing)
                MessageBoxW(window, L"Can’t start playback. Keep libmpv-2.dll beside Stillframe.exe.", title,
                            MB_OK | MB_ICONERROR);
            DestroyWindow(window);
            return 3;
        }
        DragAcceptFiles(window, TRUE);
        arrange();
        ShowWindow(window, testing ? SW_SHOWNOACTIVATE : show);
        UpdateWindow(window);
        if (testing)
            SetTimer(window, Probe, 200, nullptr);
        if (!initial.empty())
            open(initial);
        MSG msg{};
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        return 0;
    }
};
} // namespace
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32 | LOAD_LIBRARY_SEARCH_APPLICATION_DIR);
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)))
        return 1;
    int result = Player{}.run(instance, show);
    CoUninitialize();
    return result;
}
