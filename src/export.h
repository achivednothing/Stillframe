#pragma once
#include <objbase.h>
#include <filesystem>
#include <string_view>

namespace encode {
namespace fs = std::filesystem;
inline std::wstring extension(const fs::path& file) {
    auto ext = file.extension().native();
    CharLowerBuffW(ext.data(), DWORD(ext.size()));
    return ext;
}
inline bool picture(const fs::path& file) {
    auto ext = extension(file);
    return ext == L".jpg" || ext == L".jpeg" || ext == L".png" || ext == L".bmp";
}
inline bool local(const fs::path& file, bool newFile = false) {
    const auto& s = file.native();
    if (!file.is_absolute() || s.size() < 4 || s[1] != L':' || s.find(L':', 2) != s.npos ||
        s.find_first_of(L"\"\r\n|*?") != s.npos)
        return false;
    fs::path prefix = file.root_path();
    auto drive = GetDriveTypeW(prefix.c_str());
    if (drive != DRIVE_FIXED && drive != DRIVE_REMOVABLE && drive != DRIVE_CDROM && drive != DRIVE_RAMDISK)
        return false;
    for (const auto& name : file.relative_path()) {
        if (name == L".." || name == L".")
            return false;
        prefix /= name;
        DWORD attrs = GetFileAttributesW(prefix.c_str());
        if (attrs == INVALID_FILE_ATTRIBUTES) {
            DWORD error = GetLastError();
            return newFile && error == ERROR_FILE_NOT_FOUND && prefix == file;
        }
        if (attrs & FILE_ATTRIBUTE_REPARSE_POINT)
            return false;
    }
    return true;
}
inline bool media(const fs::path& file) {
    if (!local(file))
        return false;
    static constexpr std::wstring_view formats =
        L"|.mp4|.m4v|.mkv|.webm|.mov|.avi|.mpg|.mpeg|.ts|.m2ts|.wmv|.flv|.ogv|.mp3|.aac|.flac|.ogg|.oga|."
        L"opus|.wav|.m4a|.wma|.aiff|";
    std::error_code ec;
    return (picture(file) || formats.find(L"|" + extension(file) + L"|") != formats.npos) &&
           fs::is_regular_file(file, ec);
}

// Suggestions are advisory. MoveFileW below still refuses to replace a racing writer.
inline fs::path suggest(const fs::path& source, int fps) {
    auto stem = source.stem().native() + L" - " + std::to_wstring(fps) + L"fps";
    auto dir = source.parent_path();
    for (int n = 1; n <= 999; ++n) {
        auto suffix = n == 1 ? std::wstring{} : L" (" + std::to_wstring(n) + L")";
        auto candidate = dir / (stem + suffix + L".mp4");
        std::error_code ec;
        if (!fs::exists(candidate, ec))
            return candidate;
    }
    return {};
}

enum class Result {
    Running,
    Saved,
    Taken,
    Failed,
    BadInput,
    BadTarget,
    NoWrite,
    NoEncoder,
    EncodeError,
    SaveError
};
enum class Completion { Discard, Retry, Publish };
inline Completion onExit(bool cancelled, bool accelerated, DWORD code) {
    if (cancelled)
        return Completion::Discard;
    if (code == 0)
        return Completion::Publish;
    return accelerated ? Completion::Retry : Completion::Discard;
}
// One snapshot of the caller's settings. Work happens in a separate encoder process.
class Job {
    fs::path input, destination, dir, part, encoder;
    HANDLE process{};
    bool accelerated{}, cancelled{};
    int rate{}, percent{};
    bool clean() {
        if (!dir.empty()) {
            if (!DeleteFileW(part.c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND)
                return false;
            if (!RemoveDirectoryW(dir.c_str()))
                return false;
            dir.clear();
        }
        return true;
    }
    bool launch(bool gpu) {
        accelerated = gpu;
        auto fps = std::to_wstring(rate);
        std::wstring args = L"ffmpeg.exe -hide_banner -loglevel error -nostdin -n -xerror -abort_on "
                            L"empty_output -protocol_whitelist file ";
        bool still = picture(input);
        if (still)
            args += L"-f image2 -pattern_type none -loop 1 -framerate " + fps + L" ";
        else
            args += L"-format_whitelist mov,mp4,m4a,3gp,3g2,mj2,matroska,webm,avi,mpeg,mpegts,asf,flv,ogg ";
        args += L"-i \"" + input.native() + L"\" -map 0:V:0 -map 0:a:0? -map_metadata -1 -map_chapters -1 ";
        if (still)
            args += L"-t 5 ";
        args += L"-vf \"scale=w='min(iw,if(gte(iw,ih),2560,1440))':h='min(ih,if(gte(iw,ih),1440,2560))':"
                L"force_original_aspect_ratio=decrease:force_divisible_by=2:reset_sar=1:flags=lanczos,format="
                L"yuv420p";
        if (percent != 100)
            args += L",hue=s=" + std::to_wstring(percent) + L"/100";
        args += L",fps=" + fps + L"\" -fps_mode cfr ";
        args += gpu ? L"-c:v h264_nvenc -preset p4 -tune hq -rc vbr -cq 16 -b:v 0 "
                    : L"-c:v libx264 -preset veryfast -crf 16 ";
        args += L"-c:a aac -b:a 192k -movflags +faststart -f mp4 \"" + part.native() + L"\"";
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(encoder.c_str(), args.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                            encoder.parent_path().c_str(), &si, &pi))
            return false;
        CloseHandle(pi.hThread);
        process = pi.hProcess;
        return true;
    }

  public:
    Job() = default;
    Job(const Job&) = delete;
    Job& operator=(const Job&) = delete;
    ~Job() { cancel(); }
    bool active() const { return process != nullptr; }
    bool cancel() {
        if (active()) {
            cancelled = true;
            if (WaitForSingleObject(process, 0) != WAIT_OBJECT_0 && !TerminateProcess(process, 1) &&
                WaitForSingleObject(process, 0) != WAIT_OBJECT_0)
                return false;
            if (WaitForSingleObject(process, 3000) != WAIT_OBJECT_0)
                return false;
            CloseHandle(process);
            process = nullptr;
        }
        return clean();
    }
    Result start(const fs::path& source, const fs::path& target, int fps, int saturation) {
        if (active() || !clean() || (fps != 24 && fps != 30 && fps != 60) || saturation < 0 ||
            saturation > 200)
            return Result::Failed;
        std::error_code ec;
        input = fs::absolute(source, ec);
        if (ec || !media(input))
            return Result::BadInput;
        if (target.empty() || !target.has_filename() || target.filename() == L"." ||
            target.filename() == L"..")
            return Result::BadTarget;
        destination = fs::absolute(target, ec);
        if (!ec && !destination.has_extension())
            destination += L".mp4";
        if (ec || !local(destination, true) || extension(destination) != L".mp4")
            return Result::BadTarget;
        if (fs::exists(destination, ec))
            return Result::Taken;
        if (ec)
            return Result::BadTarget;
        wchar_t exe[32768];
        auto n = GetModuleFileNameW(nullptr, exe, DWORD(std::size(exe)));
        if (!n || n >= std::size(exe))
            return Result::Failed;
        encoder = fs::path(exe).parent_path() / L"ffmpeg.exe";
        GUID id{};
        wchar_t text[40];
        if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id, text, 40))
            return Result::Failed;
        auto staging = destination.parent_path() / (std::wstring(L".stillframe-") + text);
        if (!CreateDirectoryW(staging.c_str(), nullptr))
            return Result::NoWrite;
        dir = staging;
        cancelled = false;
        part = dir / L"render.mp4";
        rate = fps;
        percent = saturation;
        if (!launch(true)) {
            clean();
            return Result::NoEncoder;
        }
        return Result::Running;
    }
    Result poll(DWORD timeout = 0) {
        if (!active())
            return Result::Failed;
        DWORD wait = WaitForSingleObject(process, timeout);
        if (wait == WAIT_TIMEOUT)
            return Result::Running;
        if (wait != WAIT_OBJECT_0) {
            cancel();
            return Result::Failed;
        }
        DWORD rc = 1;
        GetExitCodeProcess(process, &rc);
        CloseHandle(process);
        process = nullptr;
        Result status = cancelled ? Result::Failed : Result::EncodeError;
        auto action = onExit(cancelled, accelerated, rc);
        if (action == Completion::Publish) {
            status = Result::SaveError;
            // Same-directory rename with no replacement, even if a file appeared during encoding.
            std::error_code ec;
            auto size = fs::file_size(part, ec);
            if (!ec && size > 0 && local(destination, true)) {
                if (MoveFileW(part.c_str(), destination.c_str()))
                    status = Result::Saved;
                else if (GetLastError() == ERROR_ALREADY_EXISTS || GetLastError() == ERROR_FILE_EXISTS)
                    status = Result::Taken;
            }
        } else if (action == Completion::Retry) {
            DeleteFileW(part.c_str());
            if (launch(false))
                return Result::Running;
        }
        clean();
        return status;
    }
};
inline int run(int argc, wchar_t** argv) {
    if (argc != 6)
        return 2;
    auto value = [](std::wstring_view arg) {
        if (arg.empty() || arg.size() > 3 || arg.find_first_not_of(L"0123456789") != arg.npos)
            return -1;
        int v = 0;
        for (auto c : arg)
            v = v * 10 + (c - L'0');
        return v;
    };
    Job job;
    auto status = job.start(argv[2], argv[3], value(argv[4]), value(argv[5]));
    while (status == Result::Running)
        status = job.poll(INFINITE);
    return status == Result::Saved ? 0 : status == Result::Taken ? 3 : 1;
}
} // namespace encode
