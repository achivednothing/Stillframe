# Stillframe

A small black-and-white Windows player for local media. Open a file with Ctrl+O, drag one onto the window, or pass its path to `out\Stillframe.exe`.

![Stillframe home window](docs/home.png)

Use ordinary local paths. For privacy, network drives and paths through filesystem links, junctions or cloud placeholders are not supported.

## Save a video or image

1. Open a video and press **P** or click the sliders. For a PNG, JPEG or BMP the controls open automatically.
2. Select **24, 30 or 60 fps** (default 60). Adjust **Saturation**: 0% is monochrome, 100% is unchanged, and 200% is double. Reset returns to 60 fps export and neutral color.
3. Click **Export MP4** or press **Ctrl+E** and pick a new filename. The entire video is exported, not just the visible region or the part after the playhead. Still images become five-second videos. Wait for **MP4 saved**. Cancel export discards the partial file. Existing files are never replaced.

Export reads the original file, not the display. H.264, 8-bit 4:2:0, optional first audio track encoded as AAC. Output fits 2560×1440 (1440×2560 portrait), keeps aspect ratio and does not enlarge smaller images. Best for SDR; not a lossless, HDR or archival conversion. Subtitles and additional tracks are not copied. The selected rate changes cadence, not playback speed. Lower-rate footage uses repeated frames for 60 fps, not generated motion. Choosing a lower rate also previews that limit during playback. Playback volume and mute do not affect the export.

## Controls

| Action | Key |
| --- | --- |
| Play / pause / replay | Space or click the picture |
| Seek by five seconds | Left / Right |
| Volume, mute | Up / Down, M |
| Full screen | F, F11 or double-click; Esc to leave |
| Picture and export | P |
| Output rate | 2 / 3 / 6 for 24 / 30 / 60 |
| Saturation, reset | [ / ], R |
| Move between buttons, activate | Tab / Shift+Tab, Enter |

## Build locally

Windows 11 x64, Visual Studio 2022 Build Tools with Desktop development with C++ and Windows SDK, Python 3.10+ on PATH. From a regular Command Prompt run `build.cmd`. The first build fetches pinned, hash-checked dependencies into `build/` and `out/`. Run `out\Stillframe.exe` and keep the entire `out` directory together. No system codec pack or service is required. Private development build; no public distribution or release.

The native Win32 interface uses Direct2D and DirectWrite. Playback uses libmpv with GPU rendering, Direct3D 11 hardware decode where available and software fallback. MP4 export runs FFmpeg asynchronously (NVENC first, then libx264 if encoding fails). Neither project media nor runtime binaries belong in source control.

## Verification

`build.cmd test` runs the controls tests. The integration suite needs FFmpeg and ffprobe on PATH and an NVIDIA test machine with H.264, HEVC and AV1 encode/decode support. The GUI checks launch real windows; leave them alone during tests.

```bat
python tests\fixtures.py
python tests\export.py
python tests\interaction.py
python tests\playback.py build\fixtures\motion.mp4 10
python tests\playback.py build\fixtures\main10.mkv 10
python tests\playback.py build\fixtures\av1.mkv 10
```

The playback test samples the actual player via `--probe`. It compares media time to elapsed time, checks the renderer, decoder and post-filter cadence and measures changes in the decoder and video-output drop counters. It does not measure panel scanout. The export tests check the saved streams and sample decoded pixels.

For scripted conversion: `out\Stillframe.exe --export input.mp4 output.mp4 60 125` (last two numbers: fps and saturation percent). Wait for process exit: 0 saved, 3 destination exists, other nonzero status indicates failure.

## Components

Build inputs: [libmpv, shinchiro Windows SDK](https://github.com/shinchiro/mpv-winbuild-cmake/releases/tag/20261210) (mpv `afd386480c`) and [FFmpeg Windows GPL build](https://github.com/FFmpeg-Builds/FFmpeg-Builds/releases/tag/autobuild-2026-12-13-12-49) (`n8.1.4-18-g22b33bc196`). See `tools/` for exact artifacts and hashes. The player dynamically loads the SDK DLL and uses a separate encoder executable. Before distributing anything, review the licenses and corresponding-source requirements for the exact builds and all bundled dependencies.
