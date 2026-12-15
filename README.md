<p align="center">
  <img src="docs/stillframe.png" width="104" height="104" alt="">
</p>

<h1 align="center">Stillframe</h1>

<p align="center">Play local media on Windows and save a new MP4 at up to 1440p60.</p>

<p align="center">
  <a href="CONTRIBUTING.md#build-on-windows"><img src="docs/windows.svg" alt="Windows x64"></a>
  <a href="#export-an-mp4"><img src="docs/codec.svg" alt="Export: 1440p60"></a>
  <a href="https://github.com/achivednothing/Stillframe/releases/tag/v0.1.1"><img src="docs/build.svg" alt="Build 0.1.1"></a>
</p>

<p align="center">
  <a href="docs/Signal.mp4"><img src="docs/signal.gif" width="100%" alt="Two silver ASCII waveforms moving around the Stillframe play button"></a>
</p>

<p align="center">
  <strong><a href="https://github.com/achivednothing/Stillframe/releases/download/v0.1.1/Stillframe-0.1.1-Windows-x64.zip">Download for Windows x64</a></strong> &nbsp;·&nbsp;
  <a href="docs/Signal.mp4">Full-frame MP4</a> &nbsp;·&nbsp;
  <a href="#controls">Controls</a>
</p>

**Stillframe** plays video and audio from your PC. You can also drop in a photo, adjust its color and turn it into a five-second video. The original stays untouched.

The animation above is a cropped preview of *Signal*. Open the [full clip](docs/Signal.mp4) in Stillframe to see all 300 frames at 2560 × 1440.

## Try it

1. Extract the [Windows 11 x64 ZIP](https://github.com/achivednothing/Stillframe/releases/download/v0.1.1/Stillframe-0.1.1-Windows-x64.zip) to a writable local folder. Run **Setup.cmd** once to download and verify libmpv and FFmpeg from GitHub (about 230 MB), then launch **Stillframe.exe**. No installer or admin rights required. Keep the files together.
2. Drop a video onto the window, or press **Ctrl+O** and choose a file. Playback and export work offline after setup.
3. Press **Space** to pause, **F** for full screen or **P** to open the export controls.

![Stillframe playing Signal with the frame rate and saturation controls open](docs/player.png)

## Export an MP4

Choose **24**, **30** or **60 fps**. The saturation slider goes from monochrome at **0%** to double the original saturation at **200%**. Press **R** to return to neutral color and 60 fps export.

Click **Export MP4** or press **Ctrl+E**. The save dialog opens beside the original and suggests a new name. Repeated exports get numbered copies. You can pick a different local folder. Stillframe saves the entire video, even when paused halfway through. It never replaces an existing file. **Cancel export** discards the unfinished copy.

<details>
<summary>What changes in the saved file?</summary>

- Stillframe fits the picture within 2560 × 1440, or 1440 × 2560 for portrait video. It keeps the aspect ratio and doesn't enlarge smaller pictures.
- Frame rate changes don't speed up or slow down the video. A 24 fps source exported at 60 fps repeats frames rather than inventing motion. Lower rates also limit the preview.
- Output is H.264, 8-bit 4:2:0, intended for SDR. It's a new encode, not a lossless copy. The first audio track, if present, becomes AAC. Muting the player doesn't mute the export. Subtitles and additional tracks stay in the original.
- PNG, JPEG and BMP images become five-second clips. The picture controls open automatically for these files.

</details>

## Controls

| Action | Shortcut |
| :--- | :--- |
| Open a file | Ctrl+O or drag and drop |
| Play, pause or replay | Space or click the picture |
| Skip five seconds | ← / → |
| Adjust volume or mute | ↑ / ↓ or M |
| Toggle full screen | F, F11 or double-click. Esc to leave. |
| Show picture controls | P |
| Select 24, 30 or 60 fps | 2 / 3 / 6 |
| Change saturation | `[` / `]` |
| Reset picture settings | R |
| Save an MP4 | Ctrl+E |
| Move between buttons and activate one | Tab / Shift+Tab, then Enter |

## Local files

Use ordinary local paths. Stillframe won't open network drives, folders reached through junctions, symbolic links or cloud placeholders. To open files from Explorer, right-click one, choose **Open with → Choose another app**, select `Stillframe.exe` and choose **Always** for that file type.

<details>
<summary>Export from the command line</summary>

```bat
Stillframe.exe --export input.mp4 output.mp4 60 125
```

The last two values are frames per second and saturation percent. Stillframe adds `.mp4` if you omit the extension. Wait for the process to exit. Exit code `0` means saved, `3` means the name is taken and any other nonzero code means the export failed.

</details>

[Build and test](CONTRIBUTING.md) · [Playback and encoding components](CONTRIBUTING.md#components) · [Home screen](docs/home.png)
