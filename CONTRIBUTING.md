# Working on Stillframe

Keep the player usable with a mouse or a keyboard. A new picture control should have a neutral default, a visible reset and a test that checks the saved video, not just the preview.

## Build on Windows

Use Windows 11 x64, Visual Studio 2022 Build Tools with **Desktop development with C++** and a Windows SDK, and Python 3.10 or later on `PATH`. In a Command Prompt at the repository root, run:

```bat
build.cmd
out\Stillframe.exe
```

The first build downloads the pinned libmpv SDK and FFmpeg encoder. The scripts in `tools/` verify their SHA-256 hashes. Keep the files in `out` together. The player runs without Python, a system codec pack or a background service.

## Check your change

Run `build.cmd test` for controls, layout and export cancellation. For the media tests, put `ffmpeg` and `ffprobe` on `PATH`. The fixture generator uses NVIDIA H.264, HEVC and AV1 encoders. The playback checks expect D3D11 hardware decoding. The GUI tests launch windows, so don't interact with them while they run.

```bat
python tests\fixtures.py
python tests\export.py
python tests\save_paths.py
python tests\interaction.py
python tests\playback.py build\fixtures\motion.mp4 10
python tests\playback.py build\fixtures\main10.mkv 10
python tests\playback.py build\fixtures\av1.mkv 10
```

`tests/playback.py` reads the player's `--probe` output. It checks media time against elapsed time, the decoder, renderer, filter cadence, A/V sync and dropped frames. It does not measure physical display refresh. For longer tests, use a continuous clip. Looping a file with unequal audio and video durations can introduce gaps at the joins.

For export changes, check frame timestamps and decoded colors, verify the input hasn't changed, and try cancelling while the encoder is running. For UI changes, check keyboard focus, the minimum window width and a scaled display.

## Send a change

Describe the problem, how you reproduced it and what you tested. For playback issues, include the codec, resolution, frame rate and GPU. Use synthetic media for examples. Keep local recordings, machine-specific paths, generated test files and compiled binaries out of commits.

## Components

The Win32 interface uses Direct2D and DirectWrite. Playback loads [libmpv from the shinchiro Windows SDK](https://github.com/shinchiro/mpv-winbuild-cmake/releases/tag/20261210) (`afd386480c`). Export starts a separate [FFmpeg Windows GPL build](https://github.com/FFmpeg-Builds/FFmpeg-Builds/releases/tag/autobuild-2026-12-13-12-49) (`n8.1.4-18-g22b33bc196`), first trying NVENC, then libx264 if encoding fails.

The Windows ZIP contains the player, `tools/Setup.cmd`, `docs/START.txt` and [third-party notices](NOTICE.txt). Setup fetches the two runtime builds from their upstream projects and checks archive and payload hashes. When changing a dependency, update the build scripts, setup script and notices together, then test in a clean folder.
