# WinMonitor

[简体中文](../README.md) | [繁體中文](README.zh-TW.md) | **English** | [日本語](README.ja.md)

[![Release](https://img.shields.io/github/v/release/LingyunStudio/win-monitor?label=Release&color=2456bd)](https://github.com/LingyunStudio/win-monitor/releases/latest)
![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20x64-1f2329)
![Stack](https://img.shields.io/badge/C%2B%2B20-Win32%20%2F%20Direct2D-1f2329)
[![MIT License](https://img.shields.io/badge/license-MIT-2456bd)](../LICENSE)

A lightweight native system monitor for Windows 10 and 11 x64. Inspect grouped CPU, memory, disk I/O, and live network connections by app, drill into process modules/threads/handles, pin apps to a translucent desktop overlay, or record sessions into interactive HTML and PNG reports.

**[Download WinMonitor.exe](https://github.com/LingyunStudio/win-monitor/releases/latest/download/WinMonitor.exe)** · x64 · 1,008.5 KiB · [v1.7.1 release notes](https://github.com/LingyunStudio/win-monitor/releases/tag/v1.7.1)

Double-click the downloaded file to run it — no installer required. To update an existing copy, open **Settings → General**. Built natively with C++20, Win32, and Direct2D / DirectWrite with no separate VC++ Redistributable or .NET runtime required.

## What's New in v1.7

**v1.7.1** fixes blurry text in the main window and Process Inspector on high-resolution displays. Both windows now render at native resolution, including at 250% Windows scaling.

v1.7.0 introduces a collapsible/resizable sidebar, a Windows 11-style Performance view with per-logical-core CPU graphs, a live Network Connections tab, an on-demand Process Inspector (Modules / Threads / Handles / Network), themed Direct2D context menus, a tray hover quick-glance card, and deep performance, binary-size, and memory optimizations.

| Grouped Process Tree (Porcelain Light) | Grouped Process Tree (Midnight Navy) |
| :---: | :---: |
| ![Grouped Process Tree (Light)](images/main-processes-light.png) | ![Grouped Process Tree (Midnight Navy)](images/main-processes-dark.png) |

| Win11-Style Per-Core Performance (Light) | Performance View (Midnight Navy) |
| :---: | :---: |
| ![Win11-Style Per-Core Performance (Light)](images/main-performance-light.png) | ![Performance View (Midnight Navy)](images/main-performance-dark.png) |

| Live Network Connections | Process Inspector (Modules / Threads / Handles / Network) |
| :---: | :---: |
| ![Live Network Connections](images/main-network-light.png) | ![Process Inspector](images/inspector-modules-light.png) |

## Record App Resource Usage

1. Open **Record → Pick Apps**, select up to 8 apps, and click **Done**. You can also click **Import Pinned** to pull apps from the overlay, or right-click any process group to record it immediately.
2. Pick a sampling interval (0.5, 1, 2, or 5 seconds) and optional duration, then click **Start**. Pause and resume at any time.
3. Click **Stop & Chart** or wait for the timer to finish. Hover over any chart to compare CPU, memory, and disk I/O at the exact same timestamp, and toggle **Sys Line** to compare against system-wide load.
4. With **Auto-Save** enabled, WinMonitor saves an interactive HTML report and a PNG chart upon completion, plus on-demand CSV export. Reports save to `%USERPROFILE%\Documents\WinMonitor Reports`.

**History** retains the 12 most recent completed recordings in the current run. Save reports before quitting if you want to keep them permanently.

![Recording view with sample data](images/recorder-light.png)

## Key Features

### 1. Modern Task Manager & 4-Layer Smart Process Grouping
- **4-Layer Attribution & Grouping**: Automatically groups processes by UWP/MSIX `PackageFamilyName`, parent-child process tree, isolated system hosts (`svchost.exe`, `dllhost.exe`, `conhost.exe`, `RuntimeBroker.exe`, `msedgewebview2.exe`), and executable path, with clear child role tags (`Main`, `GPU Process`, `Renderer`, `Utility`, `Service`, `COM Host`) and WebView2 host attribution.
- **Grouped Tree / Flat Details & Free Column Resizing**: Sort by CPU, Memory, Disk I/O, PID, Threads, Handles, or Commit size; drag any table divider freely across both windowed and fullscreen layouts (double-click any divider to reset widths), and resize or collapse the left navigation rail to an icon-only bar.
- **On-Demand Process Inspector**: Click **Inspect** or use the context menu on any process to view loaded modules (DLL base address, size, path), live threads (TID, per-thread CPU%, priority, state), kernel handles, and process-level network endpoints. All diagnostic buffers are freed immediately upon closing.
- **Full Process Control & Themed Direct2D Menus**: Custom Direct2D context menus with Priority Class, Windows 11 **Efficiency Mode (EcoQoS)**, Suspend/Resume, Open File Location, Properties, `Ctrl+N` Run New Task, and built-in critical OS process protection.

### 2. Win11-Style Performance View, Live Network Tab & On-Demand Services
- **Per-Core Performance View & Multi-Hardware Telemetry**: Left device rail with live sparklines for CPU, Memory, all physical disks, network adapters, and GPUs; supports CPU per-logical-core grid vs. overall utilization toggle, memory composition bar and kernel pool breakdown, per-drive throughput and response time, and zero-bloat GPU/VRAM monitoring via `gdi32.dll` `D3DKMTQueryStatistics`.
- **Configurable 4-of-5 Top Metrics**: In **Settings → Monitor & Table**, choose any 4 metrics from **CPU, Memory, Storage, Network, and GPU** for the top telemetry bar; click CPU, Memory, or Storage to sort processes immediately.
- **Live Network Connections Tab**: Inspect active TCP / TCPv6 / UDP / UDPv6 endpoints with quick filter pills (`All`, `Established`, `Listening`, `TCP`, `UDP`), instant search by process/PID/IP/port, one-click **Locate Process**, and endpoint copying.
- **On-Demand Services & Startup Apps**: Loaded lazily when visiting **Services** or **Startup** and released upon leaving; supports start/stop/restart for Windows services and toggling startup entries.

### 3. Translucent Floating Overlay, Pinned Apps & Tray Hover Card

| Standard Card | Compact Bar | Mini Card | Tray Hover Card |
| :---: | :---: | :---: | :---: |
| ![Standard Card](images/overlay-dark-glass.png) | ![Compact Bar](images/overlay-compact-bar.png) | ![Mini Card](images/overlay-mini-clean.png) | ![Tray Hover Card](images/tray-popup-light.png) |

- **Per-Pixel Premultiplied Alpha (`UpdateLayeredWindow`)**: Four calibrated styles (**Dark Glass**, **Sheer HUD**, **Theme**, **Light Glass**) and three distinct layouts (**Standard Card**, **Compact Bar**, and headerless **Mini Card**), with live opacity (`35%–100%`), width (`70%–140%`, or drag edges directly), corner radius, and font scale controls.
- **Pinned Apps, Multi-Monitor Fullscreen Auto-Hide & Smart Edge Anchoring**: Pin any process group to monitor aggregated CPU & memory across its entire process tree directly inside the overlay, with click-through mode (`Ctrl+Alt+U` to unlock), per-monitor fullscreen auto-hide, edge-flush anchoring on resize, and automatic state persistence across restarts.
- **Themed Tray Hover Popup**: Hover over the system tray icon to reveal a compact Direct2D telemetry card showing live CPU, memory, and network throughput without opening the main window.

### 4. Instant Multi-Language Switching, `< 1 MB` Tray Footprint & Auto-Update
- **4 Languages Built-In**: **Auto (System) / 简体中文 / 繁體中文 / English / 日本語** — hot-switches every UI surface, role badge, overlay, and context menu without restarting.
- **Silent Autostart & `< 1 MB` Background Footprint**: Enable **Start with Windows** in **Settings → General** to start silently in the tray and restore your overlay. Closing the main window minimizes to tray by default, releasing Direct2D surfaces, icon caches, and process metadata down to **< 1 MB** Private Working Set. Settings persist to `%LOCALAPPDATA%\WinMonitor\settings.ini`.
- **GitHub Online Auto-Update**: Delay-loaded WinHTTP client (zero idle RAM) prefers Windows system proxy with seamless direct fallback; includes a themed Release Notes dialog with version comparison, HTTPS + GitHub host allowlist, x64 PE verification, and atomic self-replace & relaunch.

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
├── docs/                                 # Localized docs (zh-TW / English / Japanese) & images
├── CMakeLists.txt
├── build.bat
└── src/
    ├── main.cpp                          # Entry point, single-instance guard, --verify & --preview
    ├── core/
    │   ├── common.h / common.cpp         # ComPtr, AppSettings INI persistence, ThemePalette, formatters
    │   ├── version.h                     # Version constants & GitHub repository metadata
    │   ├── i18n.h / i18n.cpp             # Zero-allocation 4-language engine & role localization
    │   └── updater.h / updater.cpp       # Proxy-first WinHTTP GitHub Releases auto-updater
    ├── telemetry/
    │   ├── nt_queries.h / _internal.h    # Telemetry interfaces & internal NT/D3DKMT declarations
    │   ├── nt_queries.cpp                # Core CPU, memory & process snapshot collector
    │   ├── nt_queries_meta.cpp           # Static process metadata cache, role & WebView2 attribution
    │   ├── nt_queries_devices.cpp        # Multi-drive storage, NIC/TCP/UDP connections & D3DKMT GPU/VRAM
    │   ├── nt_queries_system.cpp         # Services, startup apps, Priority / EcoQoS / Suspend controls
    │   ├── nt_queries_inspector.cpp      # On-demand Process Inspector queries (Modules/Threads/Handles/Net)
    │   ├── resource_recorder.h / .cpp    # Recording sessions and statistics
    │   ├── resource_recorder_export.cpp  # HTML, PNG and CSV report exports
    │   └── process_grouper.h / .cpp      # 4-layer grouping tree, filtering, sorting & pinned totals
    ├── ui/
    │   ├── ui_drawing.h / ui_drawing.cpp # Pure Direct2D vector icons & native UI primitives
    │   ├── icon_cache.h / .cpp           # Bounded PE executable icon bitmap cache
    │   ├── context_menu.h / .cpp         # Themed custom Direct2D context menu
    │   ├── tray_popup.h / .cpp           # Tray hover quick-glance popup with dwell detection
    │   ├── overlay/
    │   │   ├── overlay_window.h / _internal.h
    │   │   ├── overlay_window.cpp        # Overlay lifecycle, layered DIB surface & input handling
    │   │   └── overlay_window_render.cpp # 4 glass styles & 3 overlay layout renderers
    │   └── main_window/
    │       ├── main_window.h / _internal.h
    │       ├── main_window.cpp           # Lifecycle, Direct2D target, column drag, tray & telemetry loop
    │       ├── main_window_views.cpp     # Collapsible sidebar, live metrics bar, toolbars & status bar
    │       ├── main_window_process_table.cpp # Virtualized grouped tree / flat details table
    │       ├── main_window_perf.cpp      # Win11-style Performance view (per-core CPU/Mem/Disk/Net/GPU)
    │       ├── main_window_tabs.cpp      # Network connections, Services & Startup views
    │       ├── main_window_recorder.cpp  # App picker, charts and history
    │       ├── main_window_settings.cpp  # Direct2D settings page & 4-of-5 metric picker
    │       ├── main_window_actions.cpp   # Process/Network/Service/Startup context menus & actions
    │       ├── main_window_search.cpp    # DirectWrite search hit-testing, selection & editing
    │       ├── main_window_input.cpp     # Main window WndProc, mouse, keyboard & cursor handling
    │       ├── main_window_preview.cpp   # Sanitized headless preview renderer (--preview)
    │       ├── process_inspector_dialog.h / .cpp # Process Inspector dialog
    │       └── release_notes_dialog.h / .cpp     # Themed Release Notes dialog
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

Output binary: `build\WinMonitor.exe` (~1,008.5 KiB standalone executable using Windows 10/11 inbox Universal CRT — zero VC++ Redistributable or .NET required, runs out of the box on any 64-bit Windows 10/11 PC).

## License

WinMonitor is licensed under the [MIT License](../LICENSE).

Copyright (c) 2026 LingyunStudio
