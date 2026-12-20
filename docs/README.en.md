# WinMonitor

[简体中文](../README.md) | [繁體中文](README.zh-TW.md) | **English** | [日本語](README.ja.md)

[![Release](https://img.shields.io/github/v/release/LingyunStudio/win-monitor?label=Release&color=2456bd)](https://github.com/LingyunStudio/win-monitor/releases/latest)
![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20x64-1f2329)
![Stack](https://img.shields.io/badge/C%2B%2B20-Win32%20%2F%20Direct2D-1f2329)
[![MIT License](https://img.shields.io/badge/license-MIT-2456bd)](../LICENSE)

A lightweight system monitor for Windows 10 and 11 x64. Compare CPU, memory and disk usage by app, pin apps to a desktop overlay, or record a session to see what spiked during a slowdown. The default report folder is `%USERPROFILE%\Documents\WinMonitor Reports`.

**[Download WinMonitor.exe](https://github.com/LingyunStudio/win-monitor/releases/latest/download/WinMonitor.exe)** · x64 · 885 KiB · [v1.6.0 release notes](https://github.com/LingyunStudio/win-monitor/releases/tag/v1.6.0)

Double-click the downloaded file to run it. To update an existing copy, open **Settings → General**. WinMonitor uses C++20, Win32 and Direct2D / DirectWrite. No installer, separate VC++ Redistributable or .NET runtime is required.

## Record app resource usage in v1.6.0

1. Open **Record → Pick Apps**, select up to 8 apps and click **Done**. You can also use **Import Pinned** to add apps from the overlay.
2. Pick a sampling interval of 0.5, 1, 2 or 5 seconds and click **Start**. To investigate a slowdown, try a five-minute recording with one sample per second, then repeat the action that triggers it. You can pause and resume.
3. Click **Stop & Chart** or let the timer finish. Hover over a chart to compare CPU, private working set and disk I/O at the same instant. Turn on **Sys Line** to compare against system activity.
4. With **Auto-Save** on, WinMonitor saves an interactive HTML report and a PNG chart at the end of each recording. Click **Folder** to find them or **CSV** to export the samples.

**History** holds the 12 most recent completed recordings from the current run. Save reports before quitting if you want to keep them.

![Recording view with sample data](images/recorder-light.png)

## Live metrics and process sorting

The top bar and **Performance** tab share four configurable metrics. Click CPU, Memory or Storage in the top bar to sort processes by that metric. Bars scale to the largest value in the filtered results so you can compare relative usage.

| Light theme with GPU activity | Midnight Navy with network traffic |
| :---: | :---: |
| ![Light theme with GPU activity](images/main-performance-light.png) | ![Midnight Navy with network traffic](images/main-performance-dark.png) |

## Key Features

### 1. Modern Task Manager & 4-Layer Smart Process Grouping
- **4-Layer Attribution & Grouping**: Intelligently groups processes by UWP/MSIX `PackageFamilyName`, parent-child process tree, isolated system hosts (`svchost.exe`, `dllhost.exe`, `conhost.exe`, `RuntimeBroker.exe`, `msedgewebview2.exe`), and executable path, with clear child role tags (`Main`, `GPU Process`, `Renderer`, `Utility`, `Service`, `COM Host`).
- **Grouped Tree & Flat Details**: Switch seamlessly between grouped app trees and flat process lists; sort by CPU, Memory (Active Private Working Set), Disk I/O, PID, Threads, Handles, or Commit size.
- **Full Process Control & Safety Guards**: Context menu support for Priority Class, Windows 11 **Efficiency Mode (EcoQoS)**, Suspend/Resume, Open File Location, Properties, and `Ctrl+N` Run New Task, with built-in critical OS process protection (`csrss`, `lsass`, `dwm`, `System`, etc.).
- **Native-Feel Search Box**: Comma-separated multi-term filtering (e.g., `chrome, gpu`) with full mouse caret positioning, drag selection, double-click word selection, `Ctrl+A/C/X/V`, and arrow/Shift/Ctrl navigation.

### 2. Configurable 4-of-5 Metrics, Multi-Drive & GPU Telemetry
- **Pick Any 4 of 5 Metrics**: In **Settings → Display & Format**, choose any 4 metrics from **CPU, Memory, Storage, Network, and GPU** to display across both the live metrics bar and the 2×2 Performance view.
- **Multi-Drive Storage Telemetry**: Automatically enumerates all physical drives (`PhysicalDrive0..15`) without Administrator privileges, mapping logical drive letters and hardware models with per-drive read/write rates and live activity bars in the Performance view.
- **Zero-Bloat GPU & System-Wide VRAM Monitoring**: Queries adapter metadata via transient DXGI enumeration (immediately unloaded to save RAM) and samples real-time GPU engine utilization and system-wide VRAM usage directly through `gdi32.dll` `D3DKMTQueryStatistics` (the same kernel interface used by Windows Task Manager).
- **On-Demand Services & Startup Apps**: Lazily loaded only when viewing the **Services** or **Startup** tabs and freed immediately upon leaving; supports starting/stopping/restarting Windows services and toggling startup items.

### 3. Translucent Floating Overlay & Pinned App Monitoring

| Standard card | Compact bar | Mini card |
| :---: | :---: | :---: |
| ![Standard card](images/overlay-dark-glass.png) | ![Compact bar](images/overlay-compact-bar.png) | ![Mini card](images/overlay-mini-clean.png) |

- **Per-Pixel Premultiplied Alpha (`UpdateLayeredWindow`)**: Four calibrated styles (**Dark Glass**, **Sheer HUD**, **Theme**, **Light Glass**), three distinct layouts (**Standard Card**, **Compact Bar**, and a sleek headerless vertical **Mini Card** capsule with hover-only quick controls), plus live `35%–100%` opacity preview.
- **Adjustable Width & Smart Edge Anchoring**: Resize overlay width (`70%–140%`) via the Settings slider or by **dragging the left/right edges** directly on the desktop, with responsive narrow-width typography. Nearest-edge anchoring keeps overlays flush against the right or bottom screen edge when locking click-through or resizing.
- **Pinned Apps, Multi-Monitor Fullscreen Auto-Hide & State Memory**: Click the pin icon on any process group to monitor aggregated CPU & Private Working Set across its entire process tree directly inside the overlay, with click-through mode (`Ctrl+Alt+U` to unlock), per-monitor fullscreen auto-hide (remains hidden even when moving focus to another monitor), and automatic persistence of the overlay open state across restarts.

### 4. Instant Multi-Language Switching, Silent Autostart & Ultra-Low Tray Footprint
- **4 Languages Built-In**: **Auto (System) / 简体中文 / 繁體中文 / English / 日本語** — hot-switches every UI surface, role badge, overlay, and context menu without restarting.
- **Optional Start with Windows & Minimize to Tray**: Enable **Start with Windows** in **Settings → General** to launch silently in the system tray at login without popping up the main window (automatically restoring the overlay if it was open). Closing the window minimizes to tray by default, freeing Direct2D surfaces and transient buffers down to **< 1 MB** Private Working Set. Settings persist to `%LOCALAPPDATA%\WinMonitor\settings.ini`.
- **GitHub Online Auto-Update (Version Comparison + Release Notes + Proxy First)**: Uses delay-loaded WinHTTP (zero idle RAM, instant cancellation on exit) to check GitHub Releases automatically or on demand. Prefers Windows system proxy (manual proxy or PAC/WPAD) with automatic direct fallback; displays current vs. target version comparison and formatted Release Notes inline, enforces HTTPS + GitHub host allowlist, x64 PE validation, atomic self-replace & relaunch, and provides a direct copy/open Releases link.

---

## Keyboard Shortcuts

| Shortcut | Action |
| :--- | :--- |
| `Ctrl + Alt + O` | Toggle Floating Overlay (global hotkey) |
| `Ctrl + Alt + U` | Unlock Overlay Click-Through (global hotkey) |
| `Ctrl + F` | Focus & select search query |
| `Ctrl + N` | Open Windows "Run New Task" dialog |
| `F5` | Refresh current view immediately |
| `Delete` | End selected process / process group |
| `Esc` | Clear search box or exit Settings |

---

## Modular Architecture

```text
.
├── README.md                             # Simplified Chinese README
├── docs/                                 # Localized docs (zh-TW / English / Japanese)
├── CMakeLists.txt
├── build.bat
└── src/
    ├── main.cpp                          # Entry point, single-instance guard, --verify & --preview
    ├── core/
    │   ├── common.h                      # ComPtr, AppSettings INI persistence, ThemePalette, formatters
    │   ├── version.h                     # Version constants & GitHub repository metadata
    │   ├── i18n.h / i18n.cpp             # Zero-allocation 4-language engine & role localization
    │   └── updater.h / updater.cpp       # Proxy-first WinHTTP GitHub Releases auto-updater
    ├── telemetry/
    │   ├── nt_queries.h / _internal.h    # Telemetry interfaces & internal NT/D3DKMT declarations
    │   ├── nt_queries.cpp                # Core CPU, memory & process snapshot collector
    │   ├── nt_queries_meta.cpp           # Static process metadata cache & command-line role parser
    │   ├── nt_queries_devices.cpp        # Multi-drive storage, network interfaces & D3DKMT GPU/VRAM
    │   ├── nt_queries_system.cpp         # Services, startup apps, Priority / EcoQoS / Suspend controls
    │   ├── resource_recorder.h / .cpp    # Recording sessions and statistics
    │   ├── resource_recorder_export.cpp  # HTML, PNG and CSV exports
    │   └── process_grouper.h / .cpp      # 4-layer grouping tree, filtering, sorting & pinned totals
    ├── ui/
    │   ├── ui_drawing.h                  # Pure Direct2D vector icons & native UI primitives
    │   ├── icon_cache.h / .cpp           # Bounded PE executable icon bitmap cache
    │   ├── overlay/
    │   │   ├── overlay_window.h / _internal.h
    │   │   ├── overlay_window.cpp        # Overlay lifecycle, layered DIB surface & input handling
    │   │   └── overlay_window_render.cpp # 4 glass styles & 3 overlay layout renderers
    │   └── main_window/
    │       ├── main_window.h / _internal.h
    │       ├── main_window.cpp           # Lifecycle, Direct2D target, tray & telemetry loop
    │       ├── main_window_views.cpp     # Nav toolbar, live metrics bar & status bar
    │       ├── main_window_process_table.cpp # Virtualized grouped tree / flat details table
    │       ├── main_window_tabs.cpp      # 2×2 Performance (multi-drive & GPU), Services & Startup
    │       ├── main_window_recorder.cpp  # App picker, charts and history
    │       ├── main_window_settings.cpp  # Direct2D settings page & 4-of-5 metric picker
    │       ├── main_window_actions.cpp   # Process/Service/Startup/Tray context menus & actions
    │       ├── main_window_search.cpp    # DirectWrite search hit-testing, selection & editing
    │       ├── main_window_input.cpp     # Main window WndProc, mouse, keyboard & cursor handling
    │       └── main_window_preview.cpp   # Headless preview renderer (--preview)
    └── resources/
        └── app.ico / app.rc / app.manifest / resource.h
```

---

## Build & Run

Requirements: Windows 10 / 11 (x64), CMake 3.20+, MSVC (Visual Studio Build Tools, C++20).

Run these commands in the **x64 Native Tools Command Prompt for VS**. If you use `build.bat`, adjust the Visual Studio and CMake paths in the script first.

```bat
cmake -S . -B build -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Output binary: `build\WinMonitor.exe` (~885 KiB standalone executable, statically linked CRT — zero VC++ Redistributable required, runs out of the box on any 64-bit Windows 10/11 PC).

## License

WinMonitor is licensed under the [MIT License](../LICENSE).

Copyright (c) 2026 LingyunStudio
