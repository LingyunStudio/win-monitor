#include "main_window_internal.h"

using namespace MwInternal;

template <typename DrawFn>
static bool SaveDcRenderToBmp(
    ID2D1Factory* factory,
    uint32_t w, uint32_t h,
    const std::wstring& outFile,
    DrawFn&& drawFn) {
    D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        96.0f, 96.0f);
    ComPtr<ID2D1DCRenderTarget> dcRt;
    if (FAILED(factory->CreateDCRenderTarget(&props, dcRt.GetAddressOf()))) return false;
    dcRt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);

    HDC scr = GetDC(nullptr);
    HDC memDc = CreateCompatibleDC(scr);
    ReleaseDC(nullptr, scr);

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth       = static_cast<LONG>(w);
    bmi.bmiHeader.biHeight      = -static_cast<LONG>(h);
    bmi.bmiHeader.biPlanes      = 1;
    bmi.bmiHeader.biBitCount    = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP hBmp = CreateDIBSection(memDc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!hBmp || !bits) {
        DeleteDC(memDc);
        return false;
    }
    HGDIOBJ oldObj = SelectObject(memDc, hBmp);

    RECT bindRc{ 0, 0, static_cast<LONG>(w), static_cast<LONG>(h) };
    dcRt->BindDC(memDc, &bindRc);
    dcRt->BeginDraw();
    drawFn(dcRt.Get());
    dcRt->EndDraw();

    BITMAPFILEHEADER bfh{};
    DWORD imgBytes = w * h * 4;
    bfh.bfType    = 0x4D42;
    bfh.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    bfh.bfSize    = bfh.bfOffBits + imgBytes;

    BITMAPINFOHEADER outHdr = bmi.bmiHeader;
    outHdr.biHeight = static_cast<LONG>(h);

    HANDLE hFile = CreateFileW(outFile.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(hFile, &bfh, sizeof(bfh), &written, nullptr);
        WriteFile(hFile, &outHdr, sizeof(outHdr), &written, nullptr);
        const auto* srcBytes = static_cast<const uint8_t*>(bits);
        for (int row = static_cast<int>(h) - 1; row >= 0; --row) {
            WriteFile(hFile, srcBytes + static_cast<size_t>(row) * w * 4, w * 4, &written, nullptr);
        }
        CloseHandle(hFile);
    }

    SelectObject(memDc, oldObj);
    DeleteObject(hBmp);
    DeleteDC(memDc);
    return true;
}

bool MainWindow::GeneratePreviewBitmaps(const std::wstring& outDir) {
    hInst_ = GetModuleHandleW(nullptr);
    if (!InitDirect2D()) return false;
    settings_ = AppSettings{};
    I18n::SetLanguage(AppLanguage::ZhCN);
    theme_ = ThemePalette::Light();
    EnsureOverlayCreated();
    overlay_.SetTheme(theme_);
    overlay_.ApplySettings(settings_);

    for (size_t s = 0; s < histCpu_.size(); ++s) {
        RefreshTelemetry(s == 0 || s + 1 == histCpu_.size());
        Sleep(20);
    }

    // Sanitize live telemetry for clean, privacy-safe preview screenshots (no personal apps, IPs, or MACs)
    {
        auto isPublicPreviewProc = [](std::wstring_view img) noexcept -> bool {
            static constexpr std::wstring_view kAllow[] = {
                L"explorer.exe", L"msedge.exe", L"chrome.exe", L"pwsh.exe", L"powershell.exe",
                L"windowsterminal.exe", L"notepad.exe", L"dwm.exe", L"csrss.exe", L"svchost.exe",
                L"taskhostw.exe", L"searchhost.exe", L"startmenuexperiencehost.exe",
                L"shellexperiencehost.exe", L"memory compression", L"system", L"registry",
                L"secure system", L"winmonitor.exe", L"msmpeng.exe", L"runtimebroker.exe",
                L"ctfmon.exe", L"fontdrvhost.exe", L"sihost.exe", L"conhost.exe",
                L"winlogon.exe", L"lsass.exe", L"services.exe", L"smss.exe", L"audiodg.exe",
                L"spoolsv.exe"
            };
            for (auto a : kAllow) {
                if (EqualsIgnoreCase(img, a)) return true;
            }
            return false;
        };
        std::erase_if(rawProcs_, [&](const RawProcessSample& p) { return !isPublicPreviewProc(p.imageName); });
        sysSnap_.totalProcesses = static_cast<uint32_t>(rawProcs_.size());
        grouper_.UpdateFullTree(rawProcs_, collector_);

        if (sysSnap_.disks.size() > 2) sysSnap_.disks.resize(2);
        for (size_t di = 0; di < sysSnap_.disks.size(); ++di) {
            auto& dk = sysSnap_.disks[di];
            dk.driveIndex   = static_cast<uint32_t>(di);
            dk.driveLetters = (di == 0) ? L"C:" : L"D:";
            dk.modelName    = (di == 0) ? L"NVMe System SSD" : L"NVMe Data SSD";
            dk.mediaTypeTag = L"SSD (NVMe)";
            dk.isSystemDisk = (di == 0);
            dk.hasPageFile  = (di == 0);
        }

        if (sysSnap_.netAdapters.size() > 1) sysSnap_.netAdapters.resize(1);
        for (size_t ni = 0; ni < sysSnap_.netAdapters.size(); ++ni) {
            auto& na = sysSnap_.netAdapters[ni];
            na.friendlyName = na.isWifi ? L"WLAN" : L"\u4ee5\u592a\u7f51";
            na.description  = na.isWifi ? L"Intel(R) Wi-Fi 6E AX211 160MHz" : L"Realtek PCIe 2.5GbE Family Controller";
            na.ipv4Address  = L"192.0.2.10";
            na.ipv6Address  = L"2001:db8::10";
            na.macAddress   = L"00-00-5E-00-53-01";
        }
    }

    RebuildRowsOnly();
    const auto& groups = grouper_.GetFullGroups();
    bool expandedOne = false;
    for (const auto& r : flatRows_) {
        if (r.isGroupHeader && r.totalMemberCount >= 3 && r.groupIndex < groups.size()) {
            const auto& g = groups[r.groupIndex];
            if (ContainsIgnoreCase(g.displayName, L"Chrome") || ContainsIgnoreCase(g.displayName, L"Edge")) {
                grouper_.ToggleExpandGroup(g.groupKey);
                expandedOne = true;
                break;
            }
        }
    }
    if (!expandedOne) {
        for (const auto& r : flatRows_) {
            if (r.isGroupHeader && r.totalMemberCount >= 3 && r.totalMemberCount <= 10 && r.groupIndex < groups.size()) {
                grouper_.ToggleExpandGroup(groups[r.groupIndex].groupKey);
                break;
            }
        }
    }
    int pinned = 0;
    for (const auto& r : flatRows_) {
        if (r.isGroupHeader && r.groupIndex < groups.size()) {
            grouper_.AddWatchGroup(groups[r.groupIndex].groupKey);
            if (++pinned >= 3) break;
        }
    }
    RebuildRowsOnly();
    if (!flatRows_.empty() && flatRows_[0].groupIndex < groups.size()) {
        selectedRow_ = 0;
        selectedGroupKey_ = groups[flatRows_[0].groupIndex].groupKey;
    }

    auto renderMainTo = [&](const std::wstring& fileName, uint32_t w = 1120, uint32_t h = 730) {
        if (activeFontLangIdx_ != I18n::ActiveLangIndex()) CreateTextFormats();
        SaveDcRenderToBmp(d2dFactory_.Get(), w, h, outDir + L"\\" + fileName, [&](ID2D1DCRenderTarget* dcRt) {
            rt_ = dcRt;
            iconCache_.ClearRenderTargetBitmaps();
            brush_.Reset();
            dcRt->CreateSolidColorBrush(theme_.textPrimary, brush_.GetAddressOf());
            DrawAllToCurrentTarget();
            rt_ = nullptr;
        });
    };

    // 1. Default Light Mode Main Window (Processes)
    grouper_.CollectWatchedSnapshots(watchedSnapshots_);
    overlay_.UpdateData(sysSnap_, watchedSnapshots_);
    activeTab_ = MainTab::Processes;
    settingsOpen_ = false;
    renderMainTo(L"main_light.bmp");
    {
        // Exercise list toolbars without depending on local service or startup entries.
        const int savedRow = selectedRow_;
        selectedRow_ = -1;
        renderMainTo(L"main_light_unselected.bmp");
        activeTab_ = MainTab::Network;
        {
            wchar_t selfPath[MAX_PATH]{};
            GetModuleFileNameW(nullptr, selfPath, MAX_PATH);
            std::wstring edgeIcon, chromeIcon, expIcon = L"C:\\Windows\\explorer.exe";
            for (const auto& g : groups) {
                if (edgeIcon.empty() && ContainsIgnoreCase(g.displayName, L"Edge")) edgeIcon = g.iconExePath;
                if (chromeIcon.empty() && ContainsIgnoreCase(g.displayName, L"Chrome")) chromeIcon = g.iconExePath;
            }
            connections_ = {
                { 12480, NetProtocol::Tcp4, 5, 0, 52418, 443,  L"192.0.2.10:52418", L"198.51.100.14:443", L"chrome.exe",     chromeIcon },
                { 12480, NetProtocol::Tcp4, 5, 0, 52424, 443,  L"192.0.2.10:52424", L"203.0.113.42:443",  L"chrome.exe",     chromeIcon },
                {  9320, NetProtocol::Tcp4, 5, 0, 51890, 443,  L"192.0.2.10:51890", L"198.51.100.88:443", L"msedge.exe",     edgeIcon   },
                {  4216, NetProtocol::Tcp4, 5, 0, 53102, 443,  L"192.0.2.10:53102", L"203.0.113.19:443",  L"WinMonitor.exe", selfPath   },
                {  2140, NetProtocol::Tcp4, 2, 0, 5040,  0,    L"0.0.0.0:5040",     L"*:*",               L"svchost.exe",    L""        },
                {     4, NetProtocol::Tcp4, 2, 0, 445,   0,    L"0.0.0.0:445",      L"*:*",               L"System",         L""        },
                {  6180, NetProtocol::Tcp4, 2, 0, 8080,  0,    L"127.0.0.1:8080",   L"*:*",               L"pwsh.exe",       L""        },
                {  1984, NetProtocol::Udp4, 0, 0, 5353,  0,    L"0.0.0.0:5353",     L"*:*",               L"svchost.exe",    L""        },
                {  8420, NetProtocol::Tcp6, 5, 0, 54012, 443,  L"[2001:db8::10]:54012", L"[2001:db8::88]:443", L"explorer.exe", expIcon },
                {  9320, NetProtocol::Tcp4, 11, 0, 51704, 443, L"192.0.2.10:51704", L"198.51.100.88:443", L"msedge.exe",     edgeIcon   }
            };
            netTotalEstab_ = 0;
            netTotalListen_ = 0;
            for (const auto& c : connections_) {
                if (c.protocol == NetProtocol::Tcp4 || c.protocol == NetProtocol::Tcp6) {
                    if (c.tcpState == 5) ++netTotalEstab_;
                    else if (c.tcpState == 2) ++netTotalListen_;
                }
            }
            RebuildFilteredConnections();
        }
        if (!filteredConnIndices_.empty()) selectedRow_ = 0;
        renderMainTo(L"main_light_network.bmp");
        connections_.clear();
        filteredConnIndices_.clear();

        selectedRow_ = 0;
        activeTab_ = MainTab::Services;
        services_ = { { L"AudioSrv", L"Windows Audio", 2584, SERVICE_RUNNING },
                      { L"WSearch", L"Windows Search", 0, SERVICE_STOPPED } };
        filteredServiceIndices_ = { 0, 1 };
        renderMainTo(L"main_light_services.bmp");
        services_.clear();
        filteredServiceIndices_.clear();

        activeTab_ = MainTab::Startup;
        startupApps_ = { { L"WinMonitor", L"WinMonitor.exe --autostart", L"WinMonitor.exe", false, true },
                         { L"Notes", L"Notes.exe", L"Notes.exe", false, false } };
        filteredStartupIndices_ = { 0, 1 };
        renderMainTo(L"main_light_startup.bmp");
        startupApps_.clear();
        filteredStartupIndices_.clear();
        activeTab_ = MainTab::Processes;
        selectedRow_ = savedRow;
    }

    // 1a. Collapsed Icon-Only Sidebar (56 DIP) + Resized Table Columns & Active Drag Guide
    {
        const AppSettings saved = settings_;
        settings_.sidebarWidthDip = 56;
        settings_.procColMemW     = 176;
        settings_.procColDiskW    = 128;
        hoveredSidebarSplitter_   = true;
        draggingColDivider_       = 3; // Divider between CPU and Memory
        draggingColTab_           = MainTab::Processes;
        renderMainTo(L"main_light_sidebar_compact.bmp");
        hoveredSidebarSplitter_   = false;
        draggingColDivider_       = -1;
        settings_                 = saved;
    }

    // 1b. Themed Direct2D Context Menu Previews (Light, Obsidian Dark, and Midnight Navy + Violet)
    {
        wchar_t killAllBuf[64]{};
        std::swprintf(killAllBuf, 64, I18n::Tr(I18n::S::MenuEndGroupFmt), 4u);
        std::vector<UiMenuItem> samplePrio = {
            UiMenuItem::Action(1, I18n::Tr(I18n::S::MenuPrioHigh)),
            UiMenuItem::Action(2, I18n::Tr(I18n::S::MenuPrioNormal), MenuIcon::None, L"", true, true)
        };
        std::vector<UiMenuItem> sampleRec = {
            UiMenuItem::Action(1, I18n::Tr(I18n::S::RecMenuQuickRecord), MenuIcon::RecordDot)
        };
        std::vector<UiMenuItem> sampleCopy = {
            UiMenuItem::Action(1, I18n::Tr(I18n::S::MenuCopyName)),
            UiMenuItem::Action(2, I18n::Tr(I18n::S::MenuCopyPath))
        };
        std::vector<UiMenuItem> sampleMenu = {
            UiMenuItem::Action(1, killAllBuf, MenuIcon::KillCircle, L"Del", true, false, true),
            UiMenuItem::Separator(),
            UiMenuItem::Action(2, I18n::Tr(I18n::S::MenuSuspendShort), MenuIcon::Pause),
            UiMenuItem::Action(3, I18n::Tr(I18n::S::MenuEcoMode), MenuIcon::EcoLeaf, L"", true, true, false, true),
            UiMenuItem::Submenu(I18n::Tr(I18n::S::MenuPriority), MenuIcon::Gauge, std::move(samplePrio)),
            UiMenuItem::Separator(),
            UiMenuItem::Action(4, I18n::Tr(I18n::S::MenuPinOverlay), MenuIcon::Pin),
            UiMenuItem::Submenu(I18n::Tr(I18n::S::MenuRecordSub), MenuIcon::RecordDot, std::move(sampleRec)),
            UiMenuItem::Separator(),
            UiMenuItem::Action(8, I18n::Tr(I18n::S::MenuInspectModules), MenuIcon::Layout),
            UiMenuItem::Action(9, I18n::Tr(I18n::S::MenuInspectThreads), MenuIcon::Gauge),
            UiMenuItem::Action(10, I18n::Tr(I18n::S::MenuInspectHandles), MenuIcon::Info),
            UiMenuItem::Separator(),
            UiMenuItem::Action(5, I18n::Tr(I18n::S::MenuExpandShort), MenuIcon::Expand),
            UiMenuItem::Action(6, I18n::Tr(I18n::S::MenuOpenFileLoc), MenuIcon::Folder),
            UiMenuItem::Submenu(I18n::Tr(I18n::S::MenuCopySub), MenuIcon::Copy, std::move(sampleCopy)),
            UiMenuItem::Action(7, I18n::Tr(I18n::S::MenuFileProp), MenuIcon::Info)
        };
        float mw = 0.0f, mh = 0.0f;
        UiContextMenu::MeasureCardDip(dwriteFactory_.Get(), sampleMenu, mw, mh);
        const uint32_t imgW = static_cast<uint32_t>(mw + 40.0f);
        const uint32_t imgH = static_cast<uint32_t>(mh + 40.0f);
        auto renderMenuPreview = [&](const ThemePalette& pal, const std::wstring& fname, int hovIdx) {
            SaveDcRenderToBmp(d2dFactory_.Get(), imgW, imgH, outDir + L"\\" + fname, [&](ID2D1DCRenderTarget* dcRt) {
                dcRt->Clear(pal.bgWindow);
                UiContextMenu::RenderPreview(dcRt, d2dFactory_.Get(), dwriteFactory_.Get(), pal, sampleMenu, 10.0f, 10.0f, hovIdx);
            });
        };
        renderMenuPreview(ThemePalette::Light(), L"context_menu_light.bmp", 2);
        renderMenuPreview(ThemePalette::Dark(), L"context_menu_dark.bmp", 0);
        renderMenuPreview(ThemePalette::FromPreset(AppThemePreset::MidnightNavy, AccentColorPreset::Violet), L"context_menu_midnight.bmp", 6);

        // Also render Light Main Window WITH the context menu overlaid in-context!
        SaveDcRenderToBmp(d2dFactory_.Get(), 1120, 730, outDir + L"\\main_light_with_menu.bmp", [&](ID2D1DCRenderTarget* dcRt) {
            rt_ = dcRt;
            iconCache_.ClearRenderTargetBitmaps();
            brush_.Reset();
            dcRt->CreateSolidColorBrush(theme_.textPrimary, brush_.GetAddressOf());
            DrawAllToCurrentTarget();
            rt_ = nullptr;
            UiContextMenu::RenderPreview(dcRt, d2dFactory_.Get(), dwriteFactory_.Get(), theme_, sampleMenu, 340.0f, 220.0f, 0);
        });
    }

    // 2. Native Fluent Settings Pages (4 Categories)
    settingsOpen_ = true;
    settingsCategory_ = 0; // Appearance & Themes
    renderMainTo(L"main_light_settings_theme.bmp");

    // 2a. Category 1: Overlay with Live Preview
    settingsCategory_ = 1;
    renderMainTo(L"main_light_settings.bmp");

    // 2b. Category 2: Monitor & Table
    settingsCategory_ = 2;
    renderMainTo(L"main_light_settings_display.bmp");

    // 2c. Category 3: General & Update (Idle + Available with Release Notes)
    settingsCategory_ = 3;
    renderMainTo(L"main_light_settings_gen.bmp");

    {
        UpdateStatus demo{};
        demo.phase = UpdatePhase::Available;
        demo.currentVersion = WINMONITOR_VERSION_STR_W;
        demo.latestTag = L"v1.8.0";
        demo.assetSizeBytes = 1024000;
        demo.releaseHtmlUrl = L"https://github.com/LingyunStudio/win-monitor/releases/tag/v1.8.0";
        demo.releaseNotes =
            L"## WinMonitor v1.8.0\n\n"
            L"### 新功能\n"
            L"- **开机自动启动（静默驻留托盘）**：在「设置 → 常规」中支持一键开关，开机后自动后台运行，不弹出主界面。\n"
            L"- **记忆悬浮窗开启状态**：重启软件或开机自启时自动恢复上次悬浮窗的开启状态。\n"
            L"- **在线更新支持版本对比与 Release Notes**：发现新版本时清晰展示 `当前版本 → 新版本` 与更新日志。\n\n"
            L"### Bug 修复\n"
            L"- **修复多显示器全屏隐藏悬浮窗失效**：按 Z 序扫描悬浮窗所在显示器，鼠标移至副屏不再误触发恢复显示。\n";
        updater_.SetPreviewStatus(demo);
        settingsScrollY_ = 0.0f;
        renderMainTo(L"main_light_settings_update.bmp");

        // Render dedicated Release Notes Dialog preview (Light + Dark)!
        SaveDcRenderToBmp(d2dFactory_.Get(), 640, 520, outDir + L"\\release_notes_dialog_light.bmp", [&](ID2D1DCRenderTarget* dcRt) {
            ReleaseNotesDialog dlg;
            dlg.RenderPreview(dcRt, dwriteFactory_.Get(), ThemePalette::Light(), demo, 640.0f, 520.0f);
        });
        SaveDcRenderToBmp(d2dFactory_.Get(), 640, 520, outDir + L"\\release_notes_dialog_dark.bmp", [&](ID2D1DCRenderTarget* dcRt) {
            ReleaseNotesDialog dlg;
            dlg.RenderPreview(dcRt, dwriteFactory_.Get(), ThemePalette::Dark(), demo, 640.0f, 520.0f);
        });

        updater_.SetPreviewStatus(UpdateStatus{ UpdatePhase::Idle, UpdateError::None, false, WINMONITOR_VERSION_STR_W });
    }

    // 2d. Midnight Navy + Violet Accent Theme Preview
    settings_.themePreset = AppThemePreset::MidnightNavy;
    settings_.isDarkTheme = true;
    settings_.accentPreset = AccentColorPreset::Violet;
    theme_ = ThemePalette::Resolve(settings_);
    settingsCategory_ = 0;
    renderMainTo(L"main_midnight_settings_theme.bmp");
    settingsOpen_ = false;
    activeTab_ = MainTab::Processes;
    renderMainTo(L"main_midnight_procs.bmp");
    activeTab_ = MainTab::Performance;
    renderMainTo(L"main_midnight_perf.bmp");

    // Restore default Porcelain Light for remaining renders
    settings_.themePreset = AppThemePreset::PorcelainLight;
    settings_.isDarkTheme = false;
    settings_.accentPreset = AccentColorPreset::Auto;
    theme_ = ThemePalette::Resolve(settings_);
    settingsCategory_ = 0;

    // 3. Light Mode Win11-style Performance Views (CPU Logical Cores Grid, Memory Composition, Physical Disk)
    activeTab_ = MainTab::Performance;
    perfSelKind_ = PerfDeviceKind::Cpu;
    perfCpuPerCoreGrid_ = true;
    renderMainTo(L"main_light_perf.bmp");
    perfSelKind_ = PerfDeviceKind::Memory;
    renderMainTo(L"main_light_perf_mem.bmp");
    if (!sysSnap_.disks.empty()) {
        perfSelKind_  = PerfDeviceKind::Disk;
        perfSelIndex_ = sysSnap_.disks[0].driveIndex;
        renderMainTo(L"main_light_perf_disk.bmp");
    }
    perfSelKind_ = PerfDeviceKind::Cpu;

    // 3a. Process Inspector Dialog Previews (Modules, Threads, Handles — inspecting live self PID!)
    {
        wchar_t selfExe[MAX_PATH]{};
        GetModuleFileNameW(nullptr, selfExe, MAX_PATH);
        const uint32_t selfPid = GetCurrentProcessId();
        SaveDcRenderToBmp(d2dFactory_.Get(), 840, 540, outDir + L"\\inspector_modules_light.bmp", [&](ID2D1DCRenderTarget* dcRt) {
            ProcessInspectorDialog dlg;
            dlg.RenderPreview(dcRt, d2dFactory_.Get(), dwriteFactory_.Get(), ThemePalette::Light(),
                              &collector_, selfPid, L"WinMonitor.exe", selfExe, rawProcs_, InspectorTab::Modules, 840.0f, 540.0f);
        });
        SaveDcRenderToBmp(d2dFactory_.Get(), 840, 540, outDir + L"\\inspector_threads_light.bmp", [&](ID2D1DCRenderTarget* dcRt) {
            ProcessInspectorDialog dlg;
            dlg.RenderPreview(dcRt, d2dFactory_.Get(), dwriteFactory_.Get(), ThemePalette::Light(),
                              &collector_, selfPid, L"WinMonitor.exe", selfExe, rawProcs_, InspectorTab::Threads, 840.0f, 540.0f);
        });
        SaveDcRenderToBmp(d2dFactory_.Get(), 840, 540, outDir + L"\\inspector_handles_dark.bmp", [&](ID2D1DCRenderTarget* dcRt) {
            ProcessInspectorDialog dlg;
            dlg.RenderPreview(dcRt, d2dFactory_.Get(), dwriteFactory_.Get(), ThemePalette::Dark(),
                              &collector_, selfPid, L"WinMonitor.exe", selfExe, rawProcs_, InspectorTab::Handles, 840.0f, 540.0f);
        });
    }

    // 3b. Main Light Mode with GPU card + Search Box Selected Text Demo
    activeTab_ = MainTab::Processes;
    searchText_ = L"webview";
    settings_.flatProcessView = true;
    RebuildRowsOnly();
    renderMainTo(L"main_light_webview_flat.bmp");
    settings_.flatProcessView = false;
    RebuildRowsOnly();
    renderMainTo(L"main_light_webview_grouped.bmp");

    searchText_ = L"chrome, edge";
    searchFocused_ = true;
    searchSelAnchor_ = 0;
    searchCaret_ = 6; // Select "chrome" to visually verify native selection highlight + caret!
    caretVisible_ = true;
    RebuildRowsOnly();
    renderMainTo(L"main_light_search_sel.bmp");
    searchText_.clear();
    searchFocused_ = false;
    searchSelAnchor_ = 0;
    searchCaret_ = 0;
    settings_.dashboardMetrics = { MetricKind::Cpu, MetricKind::Memory, MetricKind::Disk, MetricKind::Network };
    RebuildRowsOnly();

    // 3c. Resource Recorder & Auto-Chart Report Preview (Light Picker, Light Charts, Dark Charts, PNG & HTML export!)
    {
        settingsOpen_ = false;
        activeTab_ = MainTab::Recorder;
        recorder_.LoadPreviewDemoSession(grouper_, sysSnap_, collector_.GetCpuBrandString());

        // App Picker view
        recPickerOpen_ = true;
        renderMainTo(L"main_light_recorder_picker.bmp");

        // 2x2 Charts + Auto-Saved Banner + Summary Table + Interactive Crosshair Tooltip (Light Mode)
        recPickerOpen_ = false;
        recBannerDismissed_ = false;
        recChartFocus_ = RecorderChartFocus::Grid2x2;
        recHoverSampleIdx_ = 88;
        recHoverChartKind_ = 0;
        recHoverMouseDip_ = D2D1::Point2F(310.0f, 225.0f);
        renderMainTo(L"main_light_recorder_charts.bmp");
        renderMainTo(L"main_light_recorder_narrow.bmp", 880, 540);

        // Real standalone PNG, HTML & CSV exports from the demo session
        if (const auto* demoSess = recorder_.GetViewedSession()) {
            ResourceRecorder::ExportPngChartReport(d2dFactory_.Get(), dwriteFactory_.Get(), theme_, *demoSess, outDir + L"\\recorder_export_light.png");
            ResourceRecorder::ExportHtmlReport(*demoSess, outDir + L"\\recorder_export_light.html", false);
            ResourceRecorder::ExportCsvReport(*demoSess, outDir + L"\\recorder_export_demo.csv");
        }

        // Dark Mode (Obsidian Dark) Recorder Charts + Dark PNG export
        settings_.themePreset = AppThemePreset::ObsidianDark;
        settings_.isDarkTheme = true;
        theme_ = ThemePalette::Resolve(settings_);
        renderMainTo(L"main_dark_recorder_charts.bmp");
        if (const auto* demoSess = recorder_.GetViewedSession()) {
            ResourceRecorder::ExportPngChartReport(d2dFactory_.Get(), dwriteFactory_.Get(), theme_, *demoSess, outDir + L"\\recorder_export_dark.png");
        }

        // Restore Light mode and clear hover state
        recHoverSampleIdx_ = -1;
        recHoverChartKind_ = -1;
        settings_.themePreset = AppThemePreset::PorcelainLight;
        settings_.isDarkTheme = false;
        theme_ = ThemePalette::Resolve(settings_);
    }

    // 3d. English & Japanese Live i18n Preview Verification!
    I18n::SetLanguage(AppLanguage::EnUS);
    settings_.language = AppLanguage::EnUS;
    settingsOpen_ = true;
    settingsCategory_ = 2;
    renderMainTo(L"main_en_settings_display.bmp");
    renderMainTo(L"main_en_settings_narrow.bmp", 880, 540);
    settingsOpen_ = false;
    activeTab_ = MainTab::Processes;
    renderMainTo(L"main_en_procs.bmp");
    renderMainTo(L"main_en_narrow.bmp", 864, 500);

    I18n::SetLanguage(AppLanguage::JaJP);
    settings_.language = AppLanguage::JaJP;
    activeTab_ = MainTab::Processes;
    renderMainTo(L"main_ja_procs.bmp");
    renderMainTo(L"main_ja_narrow.bmp", 864, 500);

    I18n::SetLanguage(AppLanguage::ZhTW);
    settings_.language = AppLanguage::ZhTW;
    renderMainTo(L"main_tw_narrow.bmp", 864, 500);

    I18n::SetLanguage(AppLanguage::ZhCN);
    settings_.language = AppLanguage::ZhCN;

    // 4. All 4 Overlay Styles over PURE WHITE (#FFFFFF) worst-case background to verify readability!
    grouper_.CollectWatchedSnapshots(watchedSnapshots_);
    auto renderOverlayStylePreview = [&](OverlayStyle st, OverlayLayout lay, const std::wstring& fileName, bool withPinned) {
        settings_.overlayStyle = st;
        settings_.overlayLayout = lay;
        settings_.overlayOpacity = 72;
        overlay_.ApplySettings(settings_);
        std::vector<WatchedAppItem> emptyW;
        overlay_.UpdateData(sysSnap_, withPinned ? watchedSnapshots_ : emptyW);
        float ow = 0, oh = 0;
        overlay_.ComputeDesiredDipSize(ow, oh);
        SaveDcRenderToBmp(d2dFactory_.Get(), static_cast<uint32_t>(ow + 20), static_cast<uint32_t>(oh + 20),
                          outDir + L"\\" + fileName, [&](ID2D1DCRenderTarget* dcRt) {
            dcRt->Clear(ColorHex(0xFFFFFF)); // Pure white worst-case backdrop!
            overlay_.RenderPreviewAt(dcRt, 10.0f, 10.0f, ow, oh);
        });
    };

    renderOverlayStylePreview(OverlayStyle::DarkTranslucent,  OverlayLayout::StandardCard, L"overlay_dark_glass.bmp",   true);
    renderOverlayStylePreview(OverlayStyle::UltraClearDark,   OverlayLayout::StandardCard, L"overlay_ultra_clear.bmp",  true);
    renderOverlayStylePreview(OverlayStyle::LightTranslucent, OverlayLayout::StandardCard, L"overlay_light_glass.bmp",  true);
    renderOverlayStylePreview(OverlayStyle::FollowTheme,      OverlayLayout::StandardCard, L"overlay_follow_theme.bmp", true);
    renderOverlayStylePreview(OverlayStyle::DarkTranslucent,  OverlayLayout::CompactBar,   L"overlay_compact_bar.bmp",  false);
    {
        settings_.overlayStyle  = OverlayStyle::DarkTranslucent;
        settings_.overlayLayout = OverlayLayout::CompactBar;
        settings_.overlayOpacity = 72;
        overlay_.ApplySettings(settings_);
        std::vector<WatchedAppItem> emptyW;
        overlay_.UpdateData(sysSnap_, emptyW);
        float ow = 0, oh = 0;
        overlay_.ComputeDesiredDipSize(ow, oh);
        const float hoverW = std::max(ow, 134.0f);
        const float hoverH = oh + 22.0f;
        SaveDcRenderToBmp(d2dFactory_.Get(), static_cast<uint32_t>(hoverW + 20), static_cast<uint32_t>(hoverH + 20),
                          outDir + L"\\overlay_compact_hover.bmp", [&](ID2D1DCRenderTarget* dcRt) {
            dcRt->Clear(ColorHex(0xFFFFFF));
            overlay_.RenderPreviewAt(dcRt, 10.0f, 10.0f, hoverW, hoverH, true);
        });
    }

    // 5. Verify new sleek vertical MiniCard, locked StandardCard, and narrow widths (70%)!
    renderOverlayStylePreview(OverlayStyle::DarkTranslucent,  OverlayLayout::MiniCard,     L"overlay_mini_clean.bmp",      false);
    renderOverlayStylePreview(OverlayStyle::DarkTranslucent,  OverlayLayout::MiniCard,     L"overlay_mini_pinned.bmp",     true);

    // 5b. Verify MiniCard Hover Toolbar (with Record button) + Pinned Process Recording Dot (Idle & Recording)!
    {
        settings_.overlayStyle = OverlayStyle::LightTranslucent;
        settings_.overlayLayout = OverlayLayout::MiniCard;
        settings_.overlayOpacity = 78;
        overlay_.ApplySettings(settings_);
        overlay_.UpdateData(sysSnap_, watchedSnapshots_);
        float ow = 0, oh = 0;
        overlay_.ComputeDesiredDipSize(ow, oh);
        const float hoverH = oh + 22.0f;

        // Idle hover bar (showing Record icon button)
        overlay_.SetRecordingState(false, false, {});
        SaveDcRenderToBmp(d2dFactory_.Get(), static_cast<uint32_t>(ow + 20), static_cast<uint32_t>(hoverH + 20),
                          outDir + L"\\overlay_mini_hover_idle.bmp", [&](ID2D1DCRenderTarget* dcRt) {
            dcRt->Clear(ColorHex(0xFFFFFF));
            overlay_.RenderPreviewAt(dcRt, 10.0f, 10.0f, ow, hoverH, true);
        });

        // Active recording hover bar (showing Stop icon + little crimson dot in front of pinned processes!)
        std::unordered_set<std::wstring> recKeys;
        for (const auto& w : watchedSnapshots_) recKeys.insert(w.groupKey);
        overlay_.SetRecordingState(true, false, recKeys);
        SaveDcRenderToBmp(d2dFactory_.Get(), static_cast<uint32_t>(ow + 20), static_cast<uint32_t>(hoverH + 20),
                          outDir + L"\\overlay_mini_hover_recording.bmp", [&](ID2D1DCRenderTarget* dcRt) {
            dcRt->Clear(ColorHex(0xFFFFFF));
            overlay_.RenderPreviewAt(dcRt, 10.0f, 10.0f, ow, hoverH, true);
        });
        overlay_.SetRecordingState(false, false, {});
    }
    overlay_.SetClickThrough(true);
    renderOverlayStylePreview(OverlayStyle::DarkTranslucent,  OverlayLayout::StandardCard, L"overlay_standard_locked.bmp", true);
    overlay_.SetClickThrough(false);
    settings_.overlayWidthScale = 70;
    renderOverlayStylePreview(OverlayStyle::DarkTranslucent,  OverlayLayout::StandardCard, L"overlay_standard_narrow.bmp", true);
    renderOverlayStylePreview(OverlayStyle::DarkTranslucent,  OverlayLayout::MiniCard,     L"overlay_mini_narrow.bmp",     true);
    renderOverlayStylePreview(OverlayStyle::DarkTranslucent,  OverlayLayout::CompactBar,   L"overlay_compact_narrow.bmp",  false);
    settings_.overlayWidthScale = 100;

    // 6. Simple Themed Tray Hover Tooltip Previews (Light, Dark, English)
    {
        auto renderTrayPopupPreview = [&](const ThemePalette& pal, const TrayPopupData& td, const std::wstring& fname, D2D1_COLOR_F bg) {
            float cw = 0.0f, ch = 0.0f;
            TrayPopupWindow::ComputeCardDipSize(cw, ch);
            const uint32_t imgW = static_cast<uint32_t>(cw + 36.0f);
            const uint32_t imgH = static_cast<uint32_t>(ch + 36.0f);
            SaveDcRenderToBmp(d2dFactory_.Get(), imgW, imgH, outDir + L"\\" + fname, [&](ID2D1DCRenderTarget* dcRt) {
                dcRt->Clear(bg);
                TrayPopupWindow::RenderPreview(dcRt, d2dFactory_.Get(), dwriteFactory_.Get(), pal, td, 18.0f, 18.0f);
            });
        };

        TrayPopupData td = BuildTrayPopupData();
        td.sys.netRecvBytesPerSec = 1304576.0;
        td.sys.netSendBytesPerSec = 86220.0;

        renderTrayPopupPreview(ThemePalette::Light(), td, L"tray_popup_light.bmp", ColorHex(0xE6ECF5));
        renderTrayPopupPreview(ThemePalette::Dark(),  td, L"tray_popup_dark.bmp",  ColorHex(0x0B0F17));

        I18n::SetLanguage(AppLanguage::EnUS);
        renderTrayPopupPreview(ThemePalette::Light(), td, L"tray_popup_en.bmp", ColorHex(0xE6ECF5));
        I18n::SetLanguage(AppLanguage::ZhCN);
    }

    return true;
}

