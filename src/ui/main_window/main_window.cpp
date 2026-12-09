#include "main_window_internal.h"
#include <dwmapi.h>
#include <psapi.h>

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWA_CAPTION_COLOR
#define DWMWA_CAPTION_COLOR 35
#endif

using namespace MwInternal;

MainWindow::MainWindow() : iconCache_(72) {}

MainWindow::~MainWindow() {
    RemoveTrayIcon();
    overlay_.Destroy();
    DiscardDeviceResources();
}

void MainWindow::OptimizeProcessHeaps() noexcept {
#ifdef HEAP_OPTIMIZE_RESOURCES_CURRENT_VERSION
    HEAP_OPTIMIZE_RESOURCES_INFORMATION hori{};
    hori.Version = HEAP_OPTIMIZE_RESOURCES_CURRENT_VERSION;
    hori.Flags = 0;
    HeapSetInformation(nullptr, HeapOptimizeResources, &hori, sizeof(hori));
#endif
    HeapCompact(GetProcessHeap(), 0);
}

bool MainWindow::InitDirect2D() {
    D2D1_FACTORY_OPTIONS opts{};
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory),
                                 &opts, reinterpret_cast<void**>(d2dFactory_.GetAddressOf())))) {
        return false;
    }
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   reinterpret_cast<IUnknown**>(dwriteFactory_.GetAddressOf())))) {
        return false;
    }
    roundStroke_ = UiDraw::CreateRoundStrokeStyle(d2dFactory_.Get());
    return CreateTextFormats();
}

bool MainWindow::CreateTextFormats() {
    if (!dwriteFactory_) return false;

    auto makeFmt = [&](const wchar_t* font, DWRITE_FONT_WEIGHT weight, float sizeDip, ComPtr<IDWriteTextFormat>& out) {
        dwriteFactory_->CreateTextFormat(
            font, nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
            sizeDip, L"zh-CN", out.GetAddressOf());
        if (!out) {
            dwriteFactory_->CreateTextFormat(
                L"Segoe UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                sizeDip, L"zh-CN", out.GetAddressOf());
        }
        if (out) {
            out->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            DWRITE_TRIMMING trim{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
            ComPtr<IDWriteInlineObject> ellipsis;
            dwriteFactory_->CreateEllipsisTrimmingSign(out.Get(), ellipsis.GetAddressOf());
            out->SetTrimming(&trim, ellipsis.Get());
        }
    };

    makeFmt(L"Segoe UI Variable Text",    DWRITE_FONT_WEIGHT_MEDIUM,    12.3f, fmtNav_);
    makeFmt(L"Segoe UI Variable Text",    DWRITE_FONT_WEIGHT_MEDIUM,    11.5f, fmtCardTitle_);
    makeFmt(L"Segoe UI Variable Display", DWRITE_FONT_WEIGHT_BOLD,      20.0f, fmtCardValue_);
    makeFmt(L"Segoe UI Variable Text",    DWRITE_FONT_WEIGHT_NORMAL,    11.0f, fmtCardSub_);
    makeFmt(L"Segoe UI Variable Text",    DWRITE_FONT_WEIGHT_SEMI_BOLD, 11.8f, fmtColHeader_);
    makeFmt(L"Segoe UI Variable Text",    DWRITE_FONT_WEIGHT_SEMI_BOLD, 12.6f, fmtGroupName_);
    makeFmt(L"Segoe UI Variable Text",    DWRITE_FONT_WEIGHT_NORMAL,    12.0f, fmtChildName_);
    makeFmt(L"Segoe UI Variable Text",    DWRITE_FONT_WEIGHT_SEMI_BOLD, 12.2f, fmtMetric_);
    makeFmt(L"Segoe UI Variable Text",    DWRITE_FONT_WEIGHT_MEDIUM,    10.8f, fmtBadge_);
    return true;
}

bool MainWindow::Create(HINSTANCE hInst, int nCmdShow) {
    hInst_ = hInst;
    LoadAppSettings(settings_);
    I18n::SetLanguage(settings_.language);
    metricEditMask_ = 0;
    for (MetricKind mk : settings_.dashboardMetrics) {
        metricEditMask_ |= static_cast<uint8_t>(1u << static_cast<uint8_t>(mk));
    }
    theme_ = settings_.isDarkTheme ? ThemePalette::Dark() : ThemePalette::Light();

    if (!InitDirect2D()) return false;

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc   = MainWindow::WndProc;
    wc.hInstance     = hInst;
    wc.hIcon         = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON));
    wc.hIconSm       = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON));
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kMainClassName;
    RegisterClassExW(&wc);

    UINT dpi = GetDpiForSystem();
    float scale = static_cast<float>(dpi) / 96.0f;
    int winW = static_cast<int>(1120.0f * scale);
    int winH = static_cast<int>(730.0f * scale);

    RECT workArea{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
    int winX = workArea.left + std::max<int>(20, ((workArea.right - workArea.left) - winW) / 2);
    int winY = workArea.top + std::max<int>(20, ((workArea.bottom - workArea.top) - winH) / 2);

    hwnd_ = CreateWindowExW(
        0,
        kMainClassName,
        L"WinMonitor",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        winX, winY, winW, winH,
        nullptr, nullptr, hInst, this);

    if (!hwnd_) return false;

    // Explorer broadcasts "TaskbarCreated" after it restarts (crash, update, driver reset).
    // Allow it through UIPI in case we run elevated, so the tray icon can be re-registered.
    ChangeWindowMessageFilterEx(hwnd_, TaskbarCreatedMessage(), MSGFLT_ALLOW, nullptr);

    ApplyWindowChromeAndTopmost();

    overlay_.Create(hInst, d2dFactory_.Get(), dwriteFactory_.Get());
    overlay_.SetTheme(theme_);
    overlay_.ApplySettings(settings_);
    overlay_.onRequestShowMain = [this]() {
        RestoreFromTray();
    };
    overlay_.onRequestOpenSettings = [this]() {
        RestoreFromTray();
        OpenSettingsPage(0, false);
    };
    overlay_.onRequestRemoveWatch = [this](const std::wstring& groupKey) {
        grouper_.RemoveWatchGroup(groupKey);
        grouper_.CollectWatchedSnapshots(watchedSnapshots_);
        overlay_.UpdateData(sysSnap_, watchedSnapshots_);
        RebuildRowsOnly();
        InvalidateRect(hwnd_, nullptr, FALSE);
    };
    overlay_.onSettingsChangedByOverlay = [this](const AppSettings& updated) {
        settings_.overlayStyle      = updated.overlayStyle;
        settings_.overlayLayout     = updated.overlayLayout;
        settings_.overlayWidthScale = updated.overlayWidthScale;
        settings_.overlayPosX       = updated.overlayPosX;
        settings_.overlayPosY       = updated.overlayPosY;
        SaveAppSettings(settings_);
        if (hwnd_ && IsWindowVisible(hwnd_)) InvalidateRect(hwnd_, nullptr, FALSE);
    };
    overlay_.onStateChanged = [this]() {
        if (overlay_.IsClickThrough()) {
            EnsureTrayIcon(); // Guarantee user always has a tray unlock path even if Ctrl+Alt+U is taken!
        }
        if (hwnd_ && !IsWindowVisible(hwnd_) && !overlay_.IsVisible()) {
            collector_.TrimTransientMemory(true);
            grouper_.TrimTransientMemory();
            trayTrimPending_ = true;
        }
        if (hwnd_ && IsWindowVisible(hwnd_)) InvalidateRect(hwnd_, nullptr, FALSE);
    };

    RegisterHotKey(hwnd_, kHotkeyOverlay, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'O');
    RegisterHotKey(hwnd_, kHotkeyUnlock,  MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'U');

    // Warm up two samples so initial CPU/Network deltas are live immediately
    RefreshTelemetry();
    Sleep(50);
    RefreshTelemetry();

    if (settings_.refreshIntervalMs > 0) {
        SetTimer(hwnd_, kTimerRefresh, settings_.refreshIntervalMs, nullptr);
    }

    updater_.SetNotifyCallback([this]() {
        if (hwnd_) PostMessageW(hwnd_, kWmUpdateNotify, 0, 0);
    });
    if (settings_.autoCheckUpdates) {
        SetTimer(hwnd_, kTimerAutoUpdate, 4500, nullptr);
    }

    ShowWindow(hwnd_, nCmdShow);
    UpdateWindow(hwnd_);

    OptimizeProcessHeaps();
    return true;
}

int MainWindow::RunMessageLoop() {
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

void MainWindow::ApplyWindowChromeAndTopmost() {
    if (!hwnd_) return;
    BOOL dark = theme_.isDark ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd_, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    DWORD corner = 2; // DWMWCP_ROUND
    DwmSetWindowAttribute(hwnd_, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
    COLORREF capCol = theme_.isDark ? RGB(24, 26, 30) : RGB(243, 243, 245);
    DwmSetWindowAttribute(hwnd_, DWMWA_CAPTION_COLOR, &capCol, sizeof(capCol));

    SetWindowPos(hwnd_, settings_.mainAlwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST,
                 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void MainWindow::ApplySettingsToAll(bool persist) {
    I18n::SetLanguage(settings_.language);
    theme_ = settings_.isDarkTheme ? ThemePalette::Dark() : ThemePalette::Light();
    ApplyWindowChromeAndTopmost();
    overlay_.SetTheme(theme_);
    overlay_.ApplySettings(settings_);
    if (trayAdded_) {
        wcsncpy_s(nid_.szTip, I18n::Tr(I18n::S::TrayTip), _TRUNCATE);
        Shell_NotifyIconW(NIM_MODIFY, &nid_);
    }

    if (hwnd_) {
        KillTimer(hwnd_, kTimerRefresh);
        if (settings_.refreshIntervalMs > 0) {
            SetTimer(hwnd_, kTimerRefresh, settings_.refreshIntervalMs, nullptr);
        }
    }

    RebuildRowsOnly();
    if (persist) {
        SaveAppSettings(settings_);
    }
    if (hwnd_ && IsWindowVisible(hwnd_)) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void MainWindow::EnsureTrayIcon() {
    if (!hwnd_ || trayAdded_) return;
    nid_.cbSize           = sizeof(nid_);
    nid_.hWnd             = hwnd_;
    nid_.uID              = 1;
    nid_.uFlags           = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid_.uCallbackMessage = kWmTrayIcon;
    nid_.hIcon            = LoadIconW(hInst_, MAKEINTRESOURCEW(IDI_APP_ICON));
    if (!nid_.hIcon) nid_.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wcsncpy_s(nid_.szTip, I18n::Tr(I18n::S::TrayTip), _TRUNCATE);
    trayAdded_ = (Shell_NotifyIconW(NIM_ADD, &nid_) == TRUE);
}

void MainWindow::RecreateTrayIconAfterExplorerRestart() {
    // The old icon was wiped together with the previous Explorer instance.
    // Only restore it if we had one before; otherwise keep the lazy-add behavior.
    if (!trayAdded_) return;
    trayAdded_ = false;
    EnsureTrayIcon();
}

void MainWindow::RemoveTrayIcon() {
    if (trayAdded_) {
        Shell_NotifyIconW(NIM_DELETE, &nid_);
        trayAdded_ = false;
    }
}

void MainWindow::RestoreFromTray() {
    if (!hwnd_) return;
    trayTrimPending_ = false;
    if (IsIconic(hwnd_)) ShowWindow(hwnd_, SW_RESTORE);
    ShowWindow(hwnd_, SW_SHOW);
    SetForegroundWindow(hwnd_);
    RefreshTelemetry();
    if (activeTab_ == MainTab::Services) RefreshServicesData();
    else if (activeTab_ == MainTab::Startup) RefreshStartupData();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::OpenSettingsPage(int category, bool scrollToBottom) {
    settingsOpen_ = true;
    if (category >= 0 && category <= 2) {
        settingsCategory_ = category;
    }
    settingsScrollY_ = 0.0f;
    scrollSettingsToBottom_ = scrollToBottom;
    metricEditMask_ = 0;
    for (MetricKind mk : settings_.dashboardMetrics) {
        metricEditMask_ |= static_cast<uint8_t>(1u << static_cast<uint8_t>(mk));
    }
    grouper_.CollectWatchedSnapshots(watchedSnapshots_);
    overlay_.UpdateData(sysSnap_, watchedSnapshots_);
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::DrawTableCardShell(const D2D1_RECT_F& rcContainer, float hdrH, bool drawShadow) {
    if (drawShadow && !theme_.isDark) {
        brush_->SetColor(ColorHex(0x0F172A, 0.04f));
        rt_->FillRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(rcContainer.left + 1.0f, rcContainer.top + 2.0f,
                                          rcContainer.right - 1.0f, rcContainer.bottom + 1.5f), 10.0f, 10.0f),
            brush_.Get());
    }
    brush_->SetColor(theme_.bgSurface);
    rt_->FillRoundedRectangle(D2D1::RoundedRect(rcContainer, 10.0f, 10.0f), brush_.Get());
    brush_->SetColor(theme_.bgElevated);
    rt_->FillRoundedRectangle(
        D2D1::RoundedRect(D2D1::RectF(rcContainer.left, rcContainer.top, rcContainer.right, rcContainer.top + hdrH + 6.0f), 10.0f, 10.0f),
        brush_.Get());
    brush_->SetColor(theme_.bgSurface);
    rt_->FillRectangle(D2D1::RectF(rcContainer.left, rcContainer.top + hdrH, rcContainer.right, rcContainer.top + hdrH + 8.0f), brush_.Get());
    brush_->SetColor(theme_.borderSubtle);
    rt_->DrawLine(D2D1::Point2F(rcContainer.left, rcContainer.top + hdrH),
                  D2D1::Point2F(rcContainer.right, rcContainer.top + hdrH), brush_.Get(), 1.0f);
}

void MainWindow::DrawVerticalScrollbar() {
    float trackH = rcScrollTrack_.bottom - rcScrollTrack_.top;
    if (maxScrollY_ > 1.0f && trackH > 20.0f) {
        float viewH = rcTableBody_.bottom - rcTableBody_.top;
        float thumbH = std::clamp((viewH / (viewH + maxScrollY_)) * trackH, 28.0f, trackH);
        float thumbY = rcScrollTrack_.top + (scrollY_ / maxScrollY_) * (trackH - thumbH);
        rcScrollThumb_ = D2D1::RectF(rcScrollTrack_.left + 1.5f, thumbY, rcScrollTrack_.right - 1.5f, thumbY + thumbH);
        brush_->SetColor(draggingScrollbar_ ? theme_.accent : theme_.borderStrong);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcScrollThumb_, 3.0f, 3.0f), brush_.Get());
    } else {
        rcScrollThumb_ = D2D1::RectF(0, 0, 0, 0);
    }
}

void MainWindow::MinimizeToTray() {
    if (!hwnd_) return;
    EnsureTrayIcon();
    settingsOpen_ = false;
    ShowWindow(hwnd_, SW_HIDE);

    // Release UI & transient buffers so background tray footprint stays ultra-tiny!
    ReleaseSecondaryTabData();
    flatRows_.clear();
    flatRows_.shrink_to_fit();
    rawProcs_.clear();
    rawProcs_.shrink_to_fit();
    const bool releaseProcCaches = !(overlay_.IsVisible() && settings_.ovShowPinned && grouper_.GetWatchedCount() > 0);
    collector_.TrimTransientMemory(releaseProcCaches);
    grouper_.TrimTransientMemory();
    DiscardDeviceResources();
    trayTrimPending_ = true;
}

bool MainWindow::EnsureRenderTarget() {
    if (hwndRt_) {
        rt_ = hwndRt_.Get();
        return true;
    }
    if (!hwnd_ || !d2dFactory_ || IsIconic(hwnd_)) return false;

    D2D1_SIZE_U pxSize{};
    float effDpiX = 96.0f, effDpiY = 96.0f;
    ComputeBoundedRtSpec(hwnd_, pxSize, effDpiX, effDpiY);

    D2D1_RENDER_TARGET_PROPERTIES rtProps = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
        effDpiX, effDpiY);

    D2D1_HWND_RENDER_TARGET_PROPERTIES hwndProps = D2D1::HwndRenderTargetProperties(
        hwnd_, pxSize, D2D1_PRESENT_OPTIONS_NONE);

    if (FAILED(d2dFactory_->CreateHwndRenderTarget(rtProps, hwndProps, hwndRt_.GetAddressOf()))) {
        return false;
    }
    rt_ = hwndRt_.Get();
    rt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    rt_->CreateSolidColorBrush(theme_.textPrimary, brush_.GetAddressOf());
    return static_cast<bool>(brush_);
}

void MainWindow::DiscardDeviceResources() {
    iconCache_.ClearRenderTargetBitmaps();
    brush_.Reset();
    hwndRt_.Reset();
    rt_ = nullptr;
    OptimizeProcessHeaps();
    EmptyWorkingSet(GetCurrentProcess());
}

void MainWindow::ReleaseSecondaryTabData() {
    services_.clear();
    services_.shrink_to_fit();
    filteredServiceIndices_.clear();
    filteredServiceIndices_.shrink_to_fit();
    startupApps_.clear();
    startupApps_.shrink_to_fit();
    filteredStartupIndices_.clear();
    filteredStartupIndices_.shrink_to_fit();
}

void MainWindow::RefreshServicesData() {
    NtTelemetryCollector::QueryWindowsServices(services_);
    filteredServiceIndices_.clear();
    for (size_t i = 0; i < services_.size(); ++i) {
        const auto& s = services_[i];
        if (searchText_.empty() ||
            ContainsIgnoreCase(s.serviceName, searchText_) ||
            ContainsIgnoreCase(s.displayName, searchText_)) {
            filteredServiceIndices_.push_back(i);
        }
    }
    ClampScrollOffset();
}

void MainWindow::RefreshStartupData() {
    NtTelemetryCollector::QueryStartupApps(startupApps_);
    filteredStartupIndices_.clear();
    for (size_t i = 0; i < startupApps_.size(); ++i) {
        const auto& a = startupApps_[i];
        if (searchText_.empty() ||
            ContainsIgnoreCase(a.name, searchText_) ||
            ContainsIgnoreCase(a.command, searchText_)) {
            filteredStartupIndices_.push_back(i);
        }
    }
    ClampScrollOffset();
}

void MainWindow::SwitchTab(MainTab tab) {
    if (activeTab_ == tab) return;
    activeTab_ = tab;
    scrollY_ = 0.0f;
    hoveredRow_ = -1;
    selectedRow_ = -1;

    if (tab != MainTab::Services && !services_.empty()) {
        services_.clear();
        services_.shrink_to_fit();
        filteredServiceIndices_.clear();
        filteredServiceIndices_.shrink_to_fit();
    }
    if (tab != MainTab::Startup && !startupApps_.empty()) {
        startupApps_.clear();
        startupApps_.shrink_to_fit();
        filteredStartupIndices_.clear();
        filteredStartupIndices_.shrink_to_fit();
    }

    if (tab == MainTab::Services) {
        RefreshServicesData();
    } else if (tab == MainTab::Startup) {
        RefreshStartupData();
    } else if (tab == MainTab::Processes) {
        if (rawProcs_.empty()) RefreshTelemetry();
        else RebuildRowsOnly();
    }

    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::RefreshTelemetry() {
    const bool mainVisible = (hwnd_ && IsWindowVisible(hwnd_) && !IsIconic(hwnd_));
    const bool overlayVisible = overlay_.IsVisible();

    // When both main window and overlay are hidden in tray, stay completely asleep (0% CPU, minimal RAM!)
    if (hwnd_ && !mainVisible && !overlayVisible) {
        if (trayTrimPending_) {
            trayTrimPending_ = false;
            OptimizeProcessHeaps();
            EmptyWorkingSet(GetCurrentProcess());
        }
        return;
    }

    const bool overlayNeedsProcs = overlayVisible && settings_.ovShowPinned && grouper_.GetWatchedCount() > 0;
    const bool needProcessEnum = mainVisible || overlayNeedsProcs || !hwnd_;

    if (needProcessEnum) {
        collector_.Collect(rawProcs_, sysSnap_);
        grouper_.UpdateFullTree(rawProcs_, collector_);
    } else {
        // Ultra-low-RAM & ultra-low-CPU background path when minimized to tray with overlay!
        collector_.CollectSystemOnly(sysSnap_);
    }

    const float diskR = static_cast<float>(sysSnap_.diskReadBytesPerSec / (1024.0 * 1024.0));
    const float diskW = static_cast<float>(sysSnap_.diskWriteBytesPerSec / (1024.0 * 1024.0));
    const float netD  = static_cast<float>(sysSnap_.netRecvBytesPerSec / (1024.0 * 1024.0));
    const float netU  = static_cast<float>(sysSnap_.netSendBytesPerSec / (1024.0 * 1024.0));

    histCpu_[histHead_]       = static_cast<float>(sysSnap_.totalCpuPercent);
    histMem_[histHead_]       = static_cast<float>(sysSnap_.memUsagePercent);
    histDiskRead_[histHead_]  = diskR;
    histDiskWrite_[histHead_] = diskW;
    histDiskTotal_[histHead_] = diskR + diskW;
    histNetDown_[histHead_]   = netD;
    histNetUp_[histHead_]     = netU;
    histNetTotal_[histHead_]  = netD + netU;
    histGpu_[histHead_]       = static_cast<float>(sysSnap_.gpuUsagePercent);
    histHead_ = (histHead_ + 1) % histCpu_.size();

    if (mainVisible && activeTab_ == MainTab::Processes) {
        RebuildRowsOnly();
    }

    if (overlayVisible || (mainVisible && settingsOpen_ && settingsCategory_ == 0)) {
        if (overlayNeedsProcs || (mainVisible && settingsOpen_ && settings_.ovShowPinned && grouper_.GetWatchedCount() > 0)) {
            grouper_.CollectWatchedSnapshots(watchedSnapshots_);
        } else {
            watchedSnapshots_.clear();
        }
        overlay_.UpdateData(sysSnap_, watchedSnapshots_);
    }

    ++tickCounter_;
    if (tickCounter_ == 3) {
        collector_.TrimTransientMemory();
        OptimizeProcessHeaps();
        EmptyWorkingSet(GetCurrentProcess());
    } else if (trayTrimPending_) {
        trayTrimPending_ = false;
        OptimizeProcessHeaps();
        EmptyWorkingSet(GetCurrentProcess());
    } else if (tickCounter_ % 25 == 0) {
        OptimizeProcessHeaps();
    }

    if (mainVisible) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void MainWindow::RebuildRowsOnly() {
    if (activeTab_ == MainTab::Services) {
        filteredServiceIndices_.clear();
        for (size_t i = 0; i < services_.size(); ++i) {
            const auto& s = services_[i];
            if (searchText_.empty() ||
                ContainsIgnoreCase(s.serviceName, searchText_) ||
                ContainsIgnoreCase(s.displayName, searchText_)) {
                filteredServiceIndices_.push_back(i);
            }
        }
        ClampScrollOffset();
        return;
    }
    if (activeTab_ == MainTab::Startup) {
        filteredStartupIndices_.clear();
        for (size_t i = 0; i < startupApps_.size(); ++i) {
            const auto& a = startupApps_[i];
            if (searchText_.empty() ||
                ContainsIgnoreCase(a.name, searchText_) ||
                ContainsIgnoreCase(a.command, searchText_)) {
                filteredStartupIndices_.push_back(i);
            }
        }
        ClampScrollOffset();
        return;
    }

    grouper_.BuildPresentationRows(
        searchText_, onlyWatchedFilter_, sortCol_, sortDesc_, flatRows_, settings_.flatProcessView);

    selectedRow_ = -1;
    if (!selectedGroupKey_.empty()) {
        const auto& groups = grouper_.GetFullGroups();
        for (size_t i = 0; i < flatRows_.size(); ++i) {
            const auto& r = flatRows_[i];
            if (r.groupIndex >= groups.size()) continue;
            if (groups[r.groupIndex].groupKey != selectedGroupKey_) continue;
            if (selectedMemberPid_ == 0 && r.isGroupHeader) {
                selectedRow_ = static_cast<int>(i);
                break;
            }
            if (selectedMemberPid_ != 0 && (!r.isGroupHeader || r.isFlatDetail)) {
                const auto& g = groups[r.groupIndex];
                if (r.memberIndex < g.members.size() && g.members[r.memberIndex].pid == selectedMemberPid_) {
                    selectedRow_ = static_cast<int>(i);
                    break;
                }
            }
        }
    }
    ClampScrollOffset();
}

void MainWindow::ClampScrollOffset() {
    float contentH = 0.0f;
    if (activeTab_ == MainTab::Processes) {
        for (const auto& r : flatRows_) {
            contentH += (r.isGroupHeader || r.isFlatDetail) ? kGroupRowH : kChildRowH;
        }
    } else if (activeTab_ == MainTab::Services) {
        contentH = static_cast<float>(filteredServiceIndices_.size()) * kSecRowH;
    } else if (activeTab_ == MainTab::Startup) {
        contentH = static_cast<float>(filteredStartupIndices_.size()) * kSecRowH;
    }
    float viewH = std::max(0.0f, rcTableBody_.bottom - rcTableBody_.top);
    maxScrollY_ = std::max(0.0f, contentH - viewH);
    scrollY_ = std::clamp(scrollY_, 0.0f, maxScrollY_);
}

void MainWindow::DrawSparkline(
    const D2D1_RECT_F& rc,
    const std::array<float, 60>& history,
    size_t headIdx,
    float maxScale,
    const D2D1_COLOR_F& color,
    float fillAlpha) {

    const float w = rc.right - rc.left;
    const float h = rc.bottom - rc.top;
    if (w < 8.0f || h < 6.0f || !d2dFactory_ || !rt_ || !brush_) return;

    float peak = maxScale;
    if (peak <= 0.0f) {
        peak = 0.5f;
        for (float v : history) {
            if (v > peak) peak = v;
        }
        peak *= 1.18f;
    }

    ComPtr<ID2D1PathGeometry> fillPath;
    ComPtr<ID2D1PathGeometry> linePath;
    if (FAILED(d2dFactory_->CreatePathGeometry(fillPath.GetAddressOf()))) return;
    if (FAILED(d2dFactory_->CreatePathGeometry(linePath.GetAddressOf()))) return;

    ComPtr<ID2D1GeometrySink> fillSink;
    ComPtr<ID2D1GeometrySink> lineSink;
    if (FAILED(fillPath->Open(fillSink.GetAddressOf()))) return;
    if (FAILED(linePath->Open(lineSink.GetAddressOf()))) return;

    const size_t N = history.size();
    auto samplePoint = [&](size_t idx) -> D2D1_POINT_2F {
        float val = history[(headIdx + idx) % N];
        float norm = std::clamp(val / peak, 0.0f, 1.0f);
        float px = rc.left + (static_cast<float>(idx) / static_cast<float>(N - 1)) * w;
        float py = rc.bottom - norm * (h - 3.0f) - 1.0f;
        return D2D1::Point2F(px, py);
    };

    D2D1_POINT_2F p0 = samplePoint(0);
    fillSink->BeginFigure(D2D1::Point2F(rc.left, rc.bottom), D2D1_FIGURE_BEGIN_FILLED);
    fillSink->AddLine(p0);
    lineSink->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);

    for (size_t i = 1; i < N; ++i) {
        D2D1_POINT_2F pt = samplePoint(i);
        fillSink->AddLine(pt);
        lineSink->AddLine(pt);
    }

    fillSink->AddLine(D2D1::Point2F(rc.right, rc.bottom));
    fillSink->EndFigure(D2D1_FIGURE_END_CLOSED);
    lineSink->EndFigure(D2D1_FIGURE_END_OPEN);
    fillSink->Close();
    lineSink->Close();

    D2D1_COLOR_F fillCol = color;
    fillCol.a = fillAlpha;
    brush_->SetColor(fillCol);
    rt_->FillGeometry(fillPath.Get(), brush_.Get());

    brush_->SetColor(color);
    rt_->DrawGeometry(linePath.Get(), brush_.Get(), 1.5f, roundStroke_.Get());
}

void MainWindow::DrawDualSparkline(
    const D2D1_RECT_F& rc,
    const std::array<float, 60>& histA,
    const std::array<float, 60>& histB,
    size_t headIdx,
    const D2D1_COLOR_F& colA,
    const D2D1_COLOR_F& colB) {
    float peak = 0.5f;
    for (float v : histA) if (v > peak) peak = v;
    for (float v : histB) if (v > peak) peak = v;
    peak *= 1.18f;
    DrawSparkline(rc, histA, headIdx, peak, colA, 0.18f);
    DrawSparkline(rc, histB, headIdx, peak, colB, 0.12f);
}

void MainWindow::DrawAllToCurrentTarget() {
    rt_->Clear(theme_.bgWindow);

    D2D1_SIZE_F sz = rt_->GetSize();
    const float W = sz.width;
    const float H = sz.height;

    const float navY      = 6.0f;
    const float navH      = 44.0f;
    const float topCardY  = navY + navH + 6.0f;
    const float topCardH  = 80.0f;
    const float statusH   = 32.0f;
    const float contentY0 = topCardY + topCardH + 10.0f;
    const float contentY1 = std::max(contentY0 + 60.0f, H - statusH);

    RenderNavToolbar(W, navY, navH);

    if (settingsOpen_) {
        RenderSettingsPage(W, navY + navH + 4.0f, H - statusH);
    } else {
        RenderTopCards(W, topCardY, topCardH);
        if (activeTab_ == MainTab::Processes) {
            RenderProcessTable(W, contentY0, contentY1);
        } else if (activeTab_ == MainTab::Performance) {
            RenderPerformanceView(W, contentY0, contentY1);
        } else if (activeTab_ == MainTab::Services) {
            RenderServicesView(W, contentY0, contentY1);
        } else {
            RenderStartupView(W, contentY0, contentY1);
        }
    }

    RenderStatusBar(W, H - statusH, H);
}

void MainWindow::Render() {
    if (!EnsureRenderTarget()) return;

    rt_->BeginDraw();
    DrawAllToCurrentTarget();
    if (rt_->EndDraw() == D2DERR_RECREATE_TARGET) {
        DiscardDeviceResources();
    }
}

