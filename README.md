<div align="center">

<img src="docs/readme/banner.svg" alt="Motiva - Your desktop, alive." width="100%" />

**Video, GIF and image-slideshow wallpapers for Windows, running *behind* your icons.**<br/>
Native C++ · Qt 6 · Win32 · DirectComposition · a GPU-drawn UI. No Electron. No browser. No fake fullscreen window.

<br/>

[![Release](https://img.shields.io/badge/release-v2.0.0-7C5CFF?style=for-the-badge)](https://github.com/guptaji0358/Motiva/releases)
[![Platform](https://img.shields.io/badge/Windows-11-0078D4?style=for-the-badge&logo=windows11&logoColor=white)](#)
[![C++](https://img.shields.io/badge/C%2B%2B-Qt%206-41CD52?style=for-the-badge&logo=qt&logoColor=white)](#building)
[![Privacy](https://img.shields.io/badge/telemetry-opt--in,%20off%20by%20default-2ea44f?style=for-the-badge)](#privacy-by-design)

[**Download**](https://github.com/guptaji0358/Motiva/releases) &nbsp;·&nbsp; [**Website**](https://robinlab.pages.dev/projects/Motiva/) &nbsp;·&nbsp; [**How it works**](#under-the-hood) &nbsp;·&nbsp; [**Build it**](#building)

<br/>

<img src="docs/readme/divider.svg" width="100%" alt="" />

<img src="docs/readme/layers.svg" alt="Layer diagram: icons on top, Motiva video in the middle, Windows wallpaper at the bottom" width="760" />

<sub>Three layers. Motiva lives in the middle, so your icons stay on top.</sub>

</div>

## Why it feels different

<img src="docs/readme/features.svg" alt="Truly native, behind your icons, GPU-drawn UI, smart playlists, self-healing, private" width="100%" />

<img src="docs/readme/divider.svg" width="100%" alt="" />

## Feature tour

<details open>
<summary><b>🎬 Play anything</b></summary>

- Video (MP4, MKV, MOV, AVI, WMV, OGV), animated GIFs and still images
- Drag & drop, **Open Video**, or paste a direct `http(s)` link with `Ctrl+V`
- All monitors, primary only, or one specific display
- Fill / Fit / Stretch / Original scaling
- Play, pause, mute, volume, loop
- *Show video on battery* control so laptops stay in charge of their own power

</details>

<details open>
<summary><b>📚 Playlists that think</b></summary>

- **Image**, **video** and **mixed** playlists in a local SQLite library (`.mtv`)
- Images rotate on unlock, on Windows start, or on an interval; videos advance when they end
- **Categories** per playlist: rule-based or hand-picked, nestable, with *include subcategories*
- **Wallpaper Flow**: a node diagram for reordering with undo/redo, zoom, shortcuts and A-Z / Z-A

</details>

<details>
<summary><b>🎨 Make it yours</b></summary>

- Four built-in themes: Dark/Light **Aurora**, Dark/Light **Onyx**
- Single app-wide **Accent Color** (12 presets or custom) that works with every theme, with automatic WCAG contrast
- Tabs, sidebar or grouped Settings layouts
- A custom Motiva tooltip and toast system that follow your theme

</details>

<details>
<summary><b>🧰 Quality-of-life</b></summary>

- **Motiva ▸** Explorer right-click menu (one native `IExplorerCommand`): set as wallpaper, add to your last-used playlist, pick another playlist, or create a new one. It handles a whole multi-file selection at once, and folders that contain images
- **Browser extension** (Chrome / Edge / Brave): right-click or hover any web image or video to set it as wallpaper, add it to a playlist or save it to Motiva's local cache
- **Cloud (read-only)** via the bundled [rclone](https://rclone.org): browse Google Drive, OneDrive and Dropbox, and download pictures and videos into playlists. Motiva never uploads or syncs, and lists only media
- **ChatGPT enhance prompt**: a ready-made prompt, one click from the Playlists window, for upscaling and repairing a low-quality picture
- **Find File** / **Find All at Once** recover moved media in a single pass over your drives
- Optional local **media backup** (off by default) and a **Cleanup & Reset** window
- Start with Windows, Start Menu entry, tray control
- A second launch hands off to the running instance instead of silently doing nothing

</details>

## What's new in v2.0.0

The GPU-drawn interface, mixed playlists, nested categories, Wallpaper Flow, the theme editor,
the Explorer menu, missing-media recovery, unified notifications and a much sturdier startup:
the window appears immediately and desktop attach, media restore and hand-offs follow behind it.

Since then: a single-handler Explorer menu with last-used playlist and whole-selection add, a browser
extension for web images and videos, read-only cloud browsing, and the ChatGPT enhance-prompt helper.

## Under the hood

All raw Win32 desktop logic lives in one file,
[`WindowsDesktopWallpaper.cpp`](scripts/src/WindowsDesktopWallpaper.cpp), and nowhere else.

```mermaid
flowchart LR
    A[Set as Wallpaper] --> B[Find SHELLDLL_DefView<br/>under Progman]
    B --> C[Attach on a worker thread]
    C --> D[SetParent to Progman<br/>SetWindowPos behind icons]
    D --> E{Frames actually<br/>presenting?}
    E -- yes --> F[Report Active]
    E -- no --> G[Retry, bounded]
    H[Explorer restarts] -. TaskbarCreated .-> C
```

1. **Find the icon layer.** On current Windows 11 builds no standalone icon-less `WorkerW` exists, so Motiva attaches to `Progman` directly.
2. **A real window, not a widget.** The render surface is a native Win32 window with `WS_EX_NOREDIRECTIONBITMAP`, drawn via DirectComposition and Direct3D 11.
3. **Place it once.** Parented to `Progman`, z-ordered directly behind `SHELLDLL_DefView`, with no later z-order upkeep and so no flicker.
4. **Never block the UI.** Attach runs off-thread; stale results are discarded if an Explorer restart moved the *attach generation* on.
5. **Honest status.** "Active" means frames are being presented, not merely that `SetParent` returned true.
6. **Recover on its own.** Explorer restarts are caught via `TaskbarCreated`, with a second launch as a safety net.
7. **Respect the user.** Motiva never writes your wallpaper setting, detaches if you pick a new one in Explorer, and only activates on an explicit *Set as Wallpaper*.

If attaching fails, the render window stays hidden rather than becoming a fake fullscreen overlay.

## Building

Requires Qt 6 (Widgets, Multimedia, OpenGL, OpenGLWidgets, SQL), the Visual Studio 2022 (or newer) C++ x64 tools, CMake and Ninja.
On Windows the simplest way is `build-and-deploy.bat`; set `QT_ROOT` to the folder holding the Qt version folders.
To build by hand, use an "x64 Native Tools Command Prompt":

```bash
cmake -S . -B out/build -G Ninja -DCMAKE_PREFIX_PATH="<path-to-Qt>/6.x/msvc2022_64" -DCMAKE_BUILD_TYPE=Release
cmake --build out/build
```

Installer (needs [Inno Setup 6](https://jrsoftware.org/isinfo.php)):

```powershell
scripts\installer\build-installer.ps1
```

This deploys the Qt runtime (including `Qt6OpenGL.dll` and `Qt6OpenGLWidgets.dll`) and writes `out\release\MotivaSetup.exe`.

<details>
<summary><b>Project layout</b></summary>

```text
Motiva/
├── scripts/
│   ├── main/main.cpp     entry point, single-instance lock, logging
│   ├── src/              UI, playlists, library, wallpaper, Win32
│   ├── include/          headers
│   ├── resources/        app.rc, manifest, Qt resources
│   ├── extension/        Manifest V3 browser extension (Chrome / Edge / Brave)
│   ├── installer/        Inno Setup script and build pipeline
│   ├── deploy/           Deploy.ps1 (clean deployment layout)
│   ├── tests/            standalone unit tests
│   └── website/          static project website
├── Assets/               icons and artwork, organised by feature
└── CMakeLists.txt
```

Key pieces: `GlUi` / `GlWindow` / `GlPopups` (GL toolkit), `PlaylistLibrary` / `LibraryDatabase` (SQLite),
`FlowDialog`, `ThemeEditorDialog`, `NotificationManager`, `CleanupManager`, `BackupManager`,
`MediaRecovery`, `CloudManager` / `RcloneRunner`, `WebMediaCache`, `BrowserIntegration`,
`scripts/shell/MotivaShell.cpp` (Explorer menu), `WallpaperManager`, `D3DWallpaperRenderer`, `WindowsDesktopWallpaper`.
Developer notes live in [`.claude/memory/index.md`](.claude/memory/index.md).

</details>

## Privacy by design

- Preferences: `HKCU\Software\Motiva`
- Library: a `.mtv` SQLite file in local app data
- Log: `%TEMP%\Motiva.log`
- Web media cache: `web-cache` in local app data (removed by Cleanup ▸ *Downloaded media*)
- Telemetry is off unless you turn on *Help improve performance (anonymous)* in Settings. It is limited to timing, hardware-class and coarse media-format statistics (never file names, paths or web addresses). No production server or signing key exists yet, so nothing is sent unless a developer endpoint is configured.
- Backups are local, opt-in, and originals are only read.
- Cloud is opt-in and read-only: sign-in is handled by rclone with read-only scopes, its config is encrypted, and nothing is ever uploaded.
- The browser extension talks only to the local Motiva app through Native Messaging.

## Honest limitations

- Motiva relies on Explorer's undocumented desktop hierarchy, like every Windows video-wallpaper tool. A future Windows update may need a small fix in `WindowsDesktopWallpaper.cpp`.
- Built and tested on Windows 11; multi-monitor setups with mixed resolutions have had limited testing.
- The GL interface has no screen-reader support yet, and there is no reduced-motion setting.
- No automatic pause on idle or lock yet.
- The browser extension is loaded unpacked for now, and does not handle streaming (HLS/DRM) sources or sites that block hotlinking.
- Cloud sign-in and downloads are not yet verified against real accounts, and only one account can be connected at a time. A release should ship its own OAuth app registrations (otherwise rclone's shared ones are used, and the Google one may stop working); Dropbox access cannot be restricted to read-only by the client. See [docs/CLOUD_STORAGE.md](docs/CLOUD_STORAGE.md).
- On Windows 11 the Explorer menu appears under *Show more options*; a top-level entry needs a signed package.
- Moving wallpapers use more power than a static one; use *Show video on battery* on laptops.

<br/>

<div align="center">

**Made by [Robin Gupta](https://github.com/guptaji0358)** · RGS™ · Built with Claude

<sub>Copyright © Robin Gupta</sub>

</div>
