# WinMonitor

[简体中文](../README.md) | [繁體中文](README.zh-TW.md) | **English** | [日本語](README.ja.md)

[![Release](https://img.shields.io/github/v/release/LingyunStudio/win-monitor?label=Release&color=1f2329)](https://github.com/LingyunStudio/win-monitor/releases/latest)
![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20x64-1f2329)
![Stack](https://img.shields.io/badge/C%2B%2B20-Win32%20%2F%20Direct2D-1f2329)

A lightweight, high-performance native Windows system resource monitor built with **C++20 + Win32 + Direct2D / DirectWrite**. Zero third-party frameworks, calm **Porcelain Light + Obsidian Graphite** native aesthetics, ~**15 MB** active Private Working Set, **< 1 MB** when minimized to the system tray, and ~**6 MB** with the desktop overlay open.

![WinMonitor Main Window & 3 Desktop Overlay Layouts](images/winmonitor-showcase.png)

## Quick Download

- Grab the latest standalone `WinMonitor.exe` (~685 KB) from **[GitHub Releases](https://github.com/LingyunStudio/win-monitor/releases/latest)**.
- **Zero-Dependency Portable Binary**: Statically linked CRT — no installer, no VC++ Redistributable, and no .NET required. Double-click to run on any 64-bit Windows 10 (1703+) or Windows 11 PC.
- **Built-in Online Auto-Updater & Release Notes**: Automatically checks GitHub Releases (system proxy first, direct fallback), displays side-by-side `Current → New` version comparison and formatted Release Notes right inside Settings, and updates in-place with one click.

---

## Screenshots

| 2×2 Performance View (Multi-Drive & GPU) | Midnight Navy Dark Theme |
| :---: | :---: |
| ![WinMonitor Performance View](images/main-performance-light.png) | ![WinMonitor Dark Theme](images/main-processes-dark.png) |

---

## Key Features

### 1. Modern Task Manager & 4-Layer Smart Process Grouping
- **4-Layer Attribution & Grouping**: Intelligently groups processes by UWP/MSIX `PackageFamilyName`, parent-child process tree, isolated system hosts (`svchost.exe`, `dllhost.exe`, `conhost.exe`, `RuntimeBroker.exe`, `msedgewebview2.exe`), and executable path, with clear child role tags (`Main`, `GPU Process`, `Renderer`, `Utility`, `Service`, `COM Host`).
- **Grouped Tree & Flat Details**: Switch seamlessly between grouped app trees and flat process lists; sort by CPU, Memory (Active Private Working Set), Disk I/O, PID, Threads, Handles, or Commit size.
- **Full Process Control & Safety Guards**: Context menu support for Priority Class, Windows 11 **Efficiency Mode (EcoQoS)**, Suspend/Resume, Open File Location, Properties, and `Ctrl+N` Run New Task, with built-in critical OS process protection (`csrss`, `lsass`, `dwm`, `System`, etc.).
- **Native-Feel Search Box**: Comma-separated multi-term filtering (e.g., `chrome, gpu`) with full mouse caret positioning, drag selection, double-click word selection, `Ctrl+A/C/X/V`, and arrow/Shift/Ctrl navigation.

### 2. Configurable 4-of-5 Metrics, Multi-Drive & GPU Telemetry
- **Pick Any 4 of 5 Metrics**: In **Settings → Display & Format**, choose any 4 metrics from **CPU, Memory, Storage, Network, and GPU** to display across both the top 4 KPI cards and the 2×2 Performance view.
- **Multi-Drive Storage Telemetry**: Automatically enumerates all physical drives (`PhysicalDrive0..15`) without Administrator privileges, mapping logical drive letters and hardware models with per-drive read/write rates and live activity bars in the Performance view.
- **Zero-Bloat GPU & System-Wide VRAM Monitoring**: Queries adapter metadata via transient DXGI enumeration (immediately unloaded to save RAM) and samples real-time GPU engine utilization and system-wide VRAM usage directly through `gdi32.dll` `D3DKMTQueryStatistics` (the same kernel interface used by Windows Task Manager).
- **On-Demand Services & Startup Apps**: Lazily loaded only when viewing the **Services** or **Startup** tabs and freed immediately upon leaving; supports starting/stopping/restarting Windows services and toggling startup items.

### 3. Translucent Floating Overlay & Pinned App Monitoring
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
    │       ├── main_window_views.cpp     # Nav toolbar, 4 configurable KPI cards & status bar
    │       ├── main_window_process_table.cpp # Virtualized grouped tree / flat details table
    │       ├── main_window_tabs.cpp      # 2×2 Performance (multi-drive & GPU), Services & Startup
    │       ├── main_window_settings.cpp  # Native WinUI 3 settings page & 4-of-5 metric picker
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

```bat
build.bat
```

Output binary: `build\WinMonitor.exe` (~685 KB standalone executable, statically linked CRT — zero VC++ Redistributable required, runs out of the box on any 64-bit Windows 10/11 PC).
