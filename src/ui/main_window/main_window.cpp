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
    inspectorDlg_.Close();
    releaseNotesDlg_.Close();
    trayPopup_.Destroy();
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
    if (d2dFactory_ && dwriteFactory_) return true;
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
    {
        float dashes[2] = { 3.0f, 3.0f };
        D2D1_STROKE_STYLE_PROPERTIES dp = D2D1::StrokeStyleProperties(
            D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT,
            D2D1_LINE_JOIN_MITER, 2.0f, D2D1_DASH_STYLE_CUSTOM, 0.0f);
        d2dFactory_->CreateStrokeStyle(dp, dashes, 2, dashStroke_.GetAddressOf());
    }
    return CreateTextFormats();
}

void MainWindow::EnsureOverlayCreated() {
    if (overlayCreated_ || !hInst_ || !InitDirect2D()) return;
    overlayCreated_ = true;
    overlay_.Create(hInst_, d2dFactory_.Get(), dwriteFactory_.Get());
    overlay_.SetTheme(theme_);
    overlay_.ApplySettings(settings_);
    overlay_.onRequestShowMain = [this]() {
        RestoreFromTray();
    };
    overlay_.onRequestOpenSettings = [this]() {
        RestoreFromTray();
        OpenSettingsPage(1, false);
    };
    overlay_.onRequestToggleRecord = [this]() {
        ToggleRecordFromOverlay();
    };
    overlay_.onRequestRemoveWatch = [this](const std::wstring& groupKey) {
        grouper_.RemoveWatchGroup(groupKey);
        grouper_.CollectWatchedSnapshots(watchedSnapshots_);
        overlay_.UpdateData(sysSnap_, watchedSnapshots_);
        RebuildRowsOnly();
        if (hwnd_ && IsWindowVisible(hwnd_)) InvalidateRect(hwnd_, nullptr, FALSE);
    };
    overlay_.onSettingsChangedByOverlay = [this](const AppSettings& updated) {
        settings_.overlayStyle       = updated.overlayStyle;
        settings_.overlayUseCustomBg = updated.overlayUseCustomBg;
        settings_.overlayLayout      = updated.overlayLayout;
        settings_.overlayWidthScale  = updated.overlayWidthScale;
        settings_.overlayPosX        = updated.overlayPosX;
        settings_.overlayPosY        = updated.overlayPosY;
        SaveAppSettings(settings_);
        if (hwnd_ && IsWindowVisible(hwnd_)) InvalidateRect(hwnd_, nullptr, FALSE);
    };
    overlay_.onStateChanged = [this]() {
        const bool wantOpen = overlay_.IsVisible();
        if (settings_.overlayWasOpen != wantOpen) {
            settings_.overlayWasOpen = wantOpen;
            SaveAppSettings(settings_);
        }
        if (overlay_.IsClickThrough()) {
            EnsureTrayIcon(); // Guarantee user always has a tray unlock path even if Ctrl+Alt+U is taken!
        }
        const bool mainOnScreen = (hwnd_ && IsWindowVisible(hwnd_) && !IsIconic(hwnd_));
        if (hwnd_ && !mainOnScreen && !overlay_.IsPhysicallyVisible()) {
            collector_.TrimTransientMemory(true);
            grouper_.TrimTransientMemory();
            trayTrimPending_ = true;
        } else if (hwnd_ && !mainOnScreen && overlay_.IsPhysicallyVisible()) {
            // Overlay just became visible (e.g. exiting fullscreen app) -> push live data immediately
            if ((GetTickCount64() - lastSysSampleTick_) > 1200) {
                RefreshTelemetry();
            }
        }
        if (hwnd_ && IsWindowVisible(hwnd_)) InvalidateRect(hwnd_, nullptr, FALSE);
    };
}

void MainWindow::EnsureTrayPopupReady() {
    if (trayPopupReady_ || !hInst_ || !InitDirect2D()) return;
    trayPopupReady_ = true;
    trayPopup_.Init(hInst_, d2dFactory_.Get(), dwriteFactory_.Get());
}

bool MainWindow::EnsureDirect2D() {
    return InitDirect2D();
}

bool MainWindow::CreateTextFormats() {
    if (!dwriteFactory_) return false;
    textWidthCache_.fill(TextWidthCacheEntry{});
    const wchar_t* locale = I18n::GetLocaleName();
    activeFontLangIdx_ = I18n::ActiveLangIndex();

    const wchar_t* uiFont         = UiDraw::PickUiFontFamily(dwriteFactory_.Get(), activeFontLangIdx_);
    const wchar_t* dispFont       = UiDraw::PickDisplayFontFamily(dwriteFactory_.Get(), activeFontLangIdx_);
    const wchar_t* metricFont     = UiDraw::PickMetricFontFamily(dwriteFactory_.Get());
    const wchar_t* metricDispFont = UiDraw::PickMetricDisplayFontFamily(dwriteFactory_.Get());

    auto makeFmt = [&](const wchar_t* font, DWRITE_FONT_WEIGHT weight, float sizeDip, ComPtr<IDWriteTextFormat>& out) {
        out.Reset();
        dwriteFactory_->CreateTextFormat(
            font, nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
            sizeDip, locale, out.GetAddressOf());
        if (!out) {
            dwriteFactory_->CreateTextFormat(
                L"Segoe UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                sizeDip, locale, out.GetAddressOf());
        }
        if (out) {
            out->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            DWRITE_TRIMMING trim{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
            ComPtr<IDWriteInlineObject> ellipsis;
            dwriteFactory_->CreateEllipsisTrimmingSign(out.Get(), ellipsis.GetAddressOf());
            out->SetTrimming(&trim, ellipsis.Get());
        }
    };

    makeFmt(dispFont,       DWRITE_FONT_WEIGHT_SEMI_BOLD, 18.5f, fmtPageTitle_);
    makeFmt(uiFont,         DWRITE_FONT_WEIGHT_NORMAL,    13.2f, fmtNav_);
    makeFmt(uiFont,         DWRITE_FONT_WEIGHT_SEMI_BOLD, 12.6f, fmtCardTitle_);
    makeFmt(metricDispFont, DWRITE_FONT_WEIGHT_SEMI_BOLD, 21.5f, fmtCardValue_);
    makeFmt(uiFont,         DWRITE_FONT_WEIGHT_NORMAL,    11.4f, fmtCardSub_);
    makeFmt(uiFont,         DWRITE_FONT_WEIGHT_MEDIUM,    11.8f, fmtColHeader_);
    makeFmt(uiFont,         DWRITE_FONT_WEIGHT_MEDIUM,    13.2f, fmtGroupName_);
    makeFmt(uiFont,         DWRITE_FONT_WEIGHT_NORMAL,    12.4f, fmtChildName_);
    makeFmt(metricFont,     DWRITE_FONT_WEIGHT_MEDIUM,    12.5f, fmtMetric_);
    makeFmt(uiFont,         DWRITE_FONT_WEIGHT_MEDIUM,    11.2f, fmtBadge_);
    return true;
}

bool MainWindow::Create(HINSTANCE hInst, int nCmdShow, bool startInTray) {
    hInst_ = hInst;
    LoadAppSettings(settings_);
    if (settings_.sidebarWidthDip >= 142) {
        sidebarLastExpandedW_ = static_cast<float>(settings_.sidebarWidthDip);
    }
    SyncLaunchAtStartupPathIfEnabled();
    settings_.launchAtStartup = IsLaunchAtStartupEnabled();
    I18n::SetLanguage(settings_.language);
    sortCol_  = static_cast<SortColumn>(std::clamp<uint8_t>(settings_.defaultSortCol, 0, 7));
    sortDesc_ = settings_.defaultSortDesc;
    recorder_.SetIntervalMs(settings_.recordIntervalMs);
    recorder_.SetPlannedDurationSec(settings_.recordDurationSec);
    metricEditMask_ = 0;
    for (MetricKind mk : settings_.dashboardMetrics) {
        metricEditMask_ |= static_cast<uint8_t>(1u << static_cast<uint8_t>(mk));
    }
    theme_ = ThemePalette::Resolve(settings_);

    // Defer Direct2D / DirectWrite / FontCollection initialization when launched silently in tray without overlay!
    if (!startInTray || settings_.overlayWasOpen) {
        if (!InitDirect2D()) return false;
    }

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
    int minW = static_cast<int>(880.0f * scale);
    int minH = static_cast<int>(540.0f * scale);
    int winW = (settings_.mainWinW >= minW) ? settings_.mainWinW : static_cast<int>(1120.0f * scale);
    int winH = (settings_.mainWinH >= minH) ? settings_.mainWinH : static_cast<int>(730.0f * scale);

    RECT workArea{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
    int winX = workArea.left + std::max<int>(20, ((workArea.right - workArea.left) - winW) / 2);
    int winY = workArea.top + std::max<int>(20, ((workArea.bottom - workArea.top) - winH) / 2);

    if (settings_.mainWinX != INT32_MIN && settings_.mainWinY != INT32_MIN) {
        POINT center{ settings_.mainWinX + winW / 2, settings_.mainWinY + winH / 2 };
        HMONITOR hMon = MonitorFromPoint(center, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        RECT area = workArea;
        if (hMon && GetMonitorInfoW(hMon, &mi)) area = mi.rcWork;
        winW = std::clamp<int>(winW, minW, std::max<int>(minW, area.right - area.left));
        winH = std::clamp<int>(winH, minH, std::max<int>(minH, area.bottom - area.top));
        winX = std::clamp<int>(settings_.mainWinX, area.left, std::max<int>(area.left, area.right - winW));
        winY = std::clamp<int>(settings_.mainWinY, area.top,  std::max<int>(area.top,  area.bottom - winH));
    }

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
    ChangeWindowMessageFilterEx(hwnd_, RestoreMainMessage(), MSGFLT_ALLOW, nullptr);

    ApplyWindowChromeAndTopmost();

    if (settings_.overlayWasOpen) {
        EnsureOverlayCreated();
    }

    RegisterHotKey(hwnd_, kHotkeyOverlay, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'O');
    RegisterHotKey(hwnd_, kHotkeyUnlock,  MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'U');

    SyncRefreshTimer();

    updater_.SetNotifyCallback([this]() {
        if (hwnd_) PostMessageW(hwnd_, kWmUpdateNotify, 0, 0);
    });
    releaseNotesDlg_.onRequestDownload = [this]() {
        updater_.DownloadAndApplyAsync([this]() {
            if (hwnd_) PostMessageW(hwnd_, kWmUpdateExit, 0, 0);
        });
    };
    releaseNotesDlg_.onRequestCheck = [this]() {
        updater_.CheckForUpdatesAsync(false);
    };
    if (settings_.autoCheckUpdates) {
        SetTimer(hwnd_, kTimerAutoUpdate, 4500, nullptr);
    }

    if (startInTray) {
        // Launched silently at Windows startup: register tray icon, never pop up main window,
        // and restore remembered overlay open state automatically.
        collector_.CollectSystemOnly(sysSnap_);
        lastSysSampleTick_ = GetTickCount64();
        EnsureTrayIcon();
        if (settings_.overlayWasOpen) {
            overlay_.UpdateData(sysSnap_, watchedSnapshots_);
            overlay_.Show(false);
            if (overlay_.IsPhysicallyVisible()) {
                Sleep(50);
                RefreshTelemetry(false);
            }
        } else {
            trayTrimPending_ = true;
            OptimizeProcessHeaps();
            EmptyWorkingSet(GetCurrentProcess());
        }
    } else {
        // Warm up two samples so initial CPU/Network deltas are live immediately
        RefreshTelemetry(true);
        Sleep(50);
        RefreshTelemetry(true);

        if (settings_.overlayWasOpen) {
            grouper_.CollectWatchedSnapshots(watchedSnapshots_);
            overlay_.UpdateData(sysSnap_, watchedSnapshots_);
            overlay_.Show(false);
        }

        ShowWindow(hwnd_, nCmdShow);
        UpdateWindow(hwnd_);
    }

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
    COLORREF capCol = RGB(
        static_cast<BYTE>(std::clamp(theme_.bgWindow.r * 255.0f + 0.5f, 0.0f, 255.0f)),
        static_cast<BYTE>(std::clamp(theme_.bgWindow.g * 255.0f + 0.5f, 0.0f, 255.0f)),
        static_cast<BYTE>(std::clamp(theme_.bgWindow.b * 255.0f + 0.5f, 0.0f, 255.0f)));
    DwmSetWindowAttribute(hwnd_, DWMWA_CAPTION_COLOR, &capCol, sizeof(capCol));

    SetWindowPos(hwnd_, settings_.mainAlwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST,
                 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void MainWindow::ApplySettingsToAll(bool persist) {
    I18n::SetLanguage(settings_.language);
    if (dwriteFactory_ && I18n::ActiveLangIndex() != activeFontLangIdx_) {
        CreateTextFormats();
    }
    theme_ = ThemePalette::Resolve(settings_);
    ApplyWindowChromeAndTopmost();
    if (overlayCreated_) {
        overlay_.SetTheme(theme_);
        overlay_.ApplySettings(settings_);
    }
    releaseNotesDlg_.SetTheme(theme_);
    inspectorDlg_.SetTheme(theme_);
    if (trayAdded_) {
        UpdateTrayTooltip(true);
    }

    SyncRefreshTimer();

    RebuildRowsOnly();
    if (persist) {
        SaveAppSettings(settings_);
    }
    if (hwnd_ && IsWindowVisible(hwnd_)) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

std::wstring MainWindow::FormatTrayTooltip() const {
    std::wstring cpuStr = FormatPercent(sysSnap_.totalCpuPercent, settings_.showDecimals);
    std::wstring memPct = FormatPercent(sysSnap_.memUsagePercent, settings_.showDecimals);
    std::wstring dnStr  = FormatCompactRate(sysSnap_.netRecvBytesPerSec, settings_.netUnitMode);
    std::wstring upStr  = FormatCompactRate(sysSnap_.netSendBytesPerSec, settings_.netUnitMode);

    wchar_t buf[128]{};
    if (sysSnap_.memTotalBytes > 0) {
        double usedGb  = static_cast<double>(sysSnap_.memUsedBytes)  / (1024.0 * 1024.0 * 1024.0);
        double totalGb = static_cast<double>(sysSnap_.memTotalBytes) / (1024.0 * 1024.0 * 1024.0);
        std::swprintf(buf, 128,
                      L"WinMonitor\nCPU: %s\n%s: %s (%.1f/%.1f GB)\n↓ %s: %s\n↑ %s: %s",
                      cpuStr.c_str(),
                      I18n::Tr(I18n::S::OvMemShort), memPct.c_str(), usedGb, totalGb,
                      I18n::Tr(I18n::S::OvDown), dnStr.c_str(),
                      I18n::Tr(I18n::S::OvUp), upStr.c_str());
    } else {
        std::swprintf(buf, 128,
                      L"WinMonitor\nCPU: %s\n%s: %s\n↓ %s: %s\n↑ %s: %s",
                      cpuStr.c_str(),
                      I18n::Tr(I18n::S::OvMemShort), memPct.c_str(),
                      I18n::Tr(I18n::S::OvDown), dnStr.c_str(),
                      I18n::Tr(I18n::S::OvUp), upStr.c_str());
    }
    return buf;
}

bool MainWindow::GetTrayIconScreenRect(RECT& outRect) const noexcept {
    if (!hwnd_ || !trayAdded_) return false;
    NOTIFYICONIDENTIFIER nii{};
    nii.cbSize = sizeof(nii);
    nii.hWnd   = hwnd_;
    nii.uID    = nid_.uID;
    RECT rcIcon{};
    if (SUCCEEDED(Shell_NotifyIconGetRect(&nii, &rcIcon)) &&
        rcIcon.right > rcIcon.left && rcIcon.bottom > rcIcon.top) {
        outRect = rcIcon;
        return true;
    }
    return false;
}

bool MainWindow::IsCursorOverTrayIcon() const noexcept {
    if (!hwnd_ || !trayAdded_) return false;
    POINT pt{};
    if (!GetCursorPos(&pt)) return false;

    RECT rcIcon{};
    if (GetTrayIconScreenRect(rcIcon)) {
        InflateRect(&rcIcon, 1, 1);
        return PtInRect(&rcIcon, pt) != FALSE;
    }

    // Fallback when Shell_NotifyIconGetRect is unavailable on custom shells
    const ULONGLONG now = GetTickCount64();
    if (hasTrayHoverCursorPos_) {
        int dx = std::abs(pt.x - trayHoverCursorPos_.x);
        int dy = std::abs(pt.y - trayHoverCursorPos_.y);
        if (dx <= 10 && dy <= 10 && (now - trayHoverTick_) <= 10000) {
            return true;
        }
    }
    return false;
}

TrayPopupData MainWindow::BuildTrayPopupData() const noexcept {
    TrayPopupData d{};
    d.sys          = sysSnap_;
    d.netUnitMode  = settings_.netUnitMode;
    d.showDecimals = settings_.showDecimals;
    return d;
}

void MainWindow::ShowTrayPopup() {
    if (!hwnd_ || !trayAdded_ || !EnsureDirect2D()) return;
    EnsureTrayPopupReady();
    RECT iconRc{};
    const bool hasRect = GetTrayIconScreenRect(iconRc);
    POINT pt{};
    if (!GetCursorPos(&pt)) pt = trayHoverCursorPos_;
    trayPopup_.ShowOrUpdate(iconRc, hasRect, pt, theme_, BuildTrayPopupData());
    trayPopupOpenPending_     = false;
    trayPopupLastRefreshTick_ = GetTickCount64();
    SetTimer(hwnd_, kTimerTrayTip, 150, nullptr);
    trayTipTimerActive_ = true;
}

void MainWindow::HideTrayPopup() {
    if (hwnd_ && trayTipTimerActive_) {
        KillTimer(hwnd_, kTimerTrayTip);
        trayTipTimerActive_ = false;
    }
    trayPopupOpenPending_  = false;
    trayHoverStillSince_   = 0;
    hasTrayHoverCursorPos_ = false;
    trayPopup_.Hide();
}

void MainWindow::UpdateTrayTooltip(bool force) {
    if (!hwnd_ || !trayAdded_) return;
    if (trayPopup_.IsVisible()) {
        trayPopup_.UpdateIfVisible(theme_, BuildTrayPopupData());
        trayPopupLastRefreshTick_ = GetTickCount64();
    }
    // Only fall back to legacy plain-text tooltip if NOTIFYICON_VERSION_4 failed to activate
    if (trayVersion4_) return;
    std::wstring tip = FormatTrayTooltip();
    if (!force && tip == lastTrayTip_) return;

    NOTIFYICONDATAW mod{};
    mod.cbSize = sizeof(mod);
    mod.hWnd   = hwnd_;
    mod.uID    = nid_.uID;
    mod.uFlags = NIF_TIP;
    wcsncpy_s(mod.szTip, tip.c_str(), _TRUNCATE);
    if (Shell_NotifyIconW(NIM_MODIFY, &mod) != FALSE) {
        wcsncpy_s(nid_.szTip, tip.c_str(), _TRUNCATE);
        lastTrayTip_ = std::move(tip);
    }
}

void MainWindow::EnsureTrayIcon() {
    if (!hwnd_) return;
    wantTrayIcon_ = true;
    if (trayAdded_) return;
    nid_                  = NOTIFYICONDATAW{};
    nid_.cbSize           = sizeof(nid_);
    nid_.hWnd             = hwnd_;
    nid_.uID              = 1;
    // Omit NIF_SHOWTIP under NOTIFYICON_VERSION_4 so Windows keeps "WinMonitor" as the
    // accessible/settings icon name while letting our themed Direct2D TrayPopupWindow
    // handle hover popups without overlapping the legacy grey system tooltip.
    nid_.uFlags           = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid_.uCallbackMessage = kWmTrayIcon;
    nid_.hIcon            = LoadIconW(hInst_, MAKEINTRESOURCEW(IDI_APP_ICON));
    if (!nid_.hIcon) nid_.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wcsncpy_s(nid_.szTip, L"WinMonitor", _TRUNCATE);
    trayAdded_ = (Shell_NotifyIconW(NIM_ADD, &nid_) == TRUE);
    if (trayAdded_) {
        NOTIFYICONDATAW ver{};
        ver.cbSize   = sizeof(ver);
        ver.hWnd     = hwnd_;
        ver.uID      = nid_.uID;
        ver.uVersion = NOTIFYICON_VERSION_4;
        trayVersion4_ = (Shell_NotifyIconW(NIM_SETVERSION, &ver) != FALSE);
        lastTrayTip_  = L"WinMonitor";
        if (!trayVersion4_) {
            UpdateTrayTooltip(true);
        }
        KillTimer(hwnd_, kTimerTrayRetry);
        trayRetryCount_ = 0;
    } else if (trayRetryCount_ == 0) {
        // Explorer notification area may still be initializing at Windows boot; retry a few times.
        trayRetryCount_ = 1;
        SetTimer(hwnd_, kTimerTrayRetry, 1200, nullptr);
    }
}

void MainWindow::RecreateTrayIconAfterExplorerRestart() {
    // The old icon was wiped together with the previous Explorer instance.
    // Only restore it if we wanted one; otherwise keep the lazy-add behavior.
    if (!wantTrayIcon_) return;
    HideTrayPopup();
    trayAdded_ = false;
    trayVersion4_ = false;
    trayRetryCount_ = 0;
    EnsureTrayIcon();
}

void MainWindow::RemoveTrayIcon() {
    wantTrayIcon_ = false;
    HideTrayPopup();
    if (hwnd_) {
        KillTimer(hwnd_, kTimerTrayRetry);
    }
    trayRetryCount_ = 0;
    if (trayAdded_) {
        Shell_NotifyIconW(NIM_DELETE, &nid_);
        trayAdded_ = false;
        trayVersion4_ = false;
    }
}

void MainWindow::RestoreFromTray() {
    if (!hwnd_ || !EnsureDirect2D()) return;
    trayTrimPending_ = false;
    HideTrayPopup();

    const bool alreadyVisible = (IsWindowVisible(hwnd_) && !IsIconic(hwnd_));
    if (alreadyVisible) {
        SetForegroundWindow(hwnd_);
        if (rawProcs_.empty() || (GetTickCount64() - lastSysSampleTick_) > 400) {
            RefreshTelemetry(true);
            if (activeTab_ == MainTab::Network && connections_.empty()) RefreshNetworkData();
            else if (activeTab_ == MainTab::Services && services_.empty()) RefreshServicesData();
            else if (activeTab_ == MainTab::Startup && startupApps_.empty()) RefreshStartupData();
            RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        }
        return;
    }

    // Populate telemetry & active tab data BEFORE ShowWindow so the first visible frame is never blank!
    const bool hadPrevProc = collector_.HasPrevProcSample();
    RefreshTelemetry(true);
    if (activeTab_ == MainTab::Network) RefreshNetworkData();
    else if (activeTab_ == MainTab::Services) RefreshServicesData();
    else if (activeTab_ == MainTab::Startup) RefreshStartupData();

    if (IsIconic(hwnd_)) ShowWindow(hwnd_, SW_RESTORE);
    ShowWindow(hwnd_, SW_SHOW);
    SetForegroundWindow(hwnd_);
    RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);

    // If waking from tray sleep without a previous process delta, take a fast 260ms warmup tick
    // so per-process CPU% becomes live right away instead of showing 0.0% until the next 1-2s tick.
    if (!hadPrevProc && settings_.refreshIntervalMs > 0) {
        SetTimer(hwnd_, kTimerRestoreWarmup, 260, nullptr);
    }
}

void MainWindow::OpenSettingsPage(int category, bool scrollToBottom) {
    EnsureOverlayCreated();
    searchFocused_ = false;
    if (hwnd_) KillTimer(hwnd_, kTimerCaret);
    settingsOpen_ = true;
    settings_.launchAtStartup = IsLaunchAtStartupEnabled();
    if (category >= 0 && category <= 3) {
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
    // Also clear any active column/sidebar hover on tab switch
    hoveredColDivider_ = -1;
    draggingColDivider_ = -1;
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::CloseSettingsPage() {
    if (!settingsOpen_) return;
    FinalizeDashboardMetricSelection();
    settingsOpen_ = false;
    if (activeTab_ == MainTab::Processes && (rawProcs_.empty() || !collector_.HasPrevProcSample())) {
        const bool hadPrevProc = collector_.HasPrevProcSample();
        RefreshTelemetry(true);
        if (!hadPrevProc && hwnd_ && settings_.refreshIntervalMs > 0) {
            SetTimer(hwnd_, kTimerRestoreWarmup, 260, nullptr);
        }
    }
    // Also clear any active column/sidebar hover on tab switch
    hoveredColDivider_ = -1;
    draggingColDivider_ = -1;
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::OpenReleaseNotesDialog() {
    if (!EnsureDirect2D()) return;
    releaseNotesDlg_.Show(hInst_, hwnd_, d2dFactory_.Get(), dwriteFactory_.Get(), theme_, updater_.GetStatus());
}

void MainWindow::DrawTableCardShell(const D2D1_RECT_F& rcContainer, float hdrH, bool drawShadow) {
    const bool hasJoinedActionBar = (activeTab_ != MainTab::Recorder);
    constexpr float kRad = 11.0f;
    if (drawShadow && !hasJoinedActionBar) {
        UiDraw::DrawCardShadow(rt_, brush_.Get(), rcContainer, kRad, theme_.isDark);
    }
    brush_->SetColor(theme_.bgSurface);
    rt_->FillRoundedRectangle(D2D1::RoundedRect(rcContainer, kRad, kRad), brush_.Get());
    if (hasJoinedActionBar) {
        // Fill top corners flat so the list table joins seamlessly with the action strip above.
        rt_->FillRectangle(D2D1::RectF(rcContainer.left, rcContainer.top,
                                      rcContainer.right, rcContainer.top + kRad), brush_.Get());
    }
    brush_->SetColor(theme_.bgElevated);
    if (activeTab_ == MainTab::Recorder) {
        rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(
            rcContainer.left, rcContainer.top, rcContainer.right, rcContainer.top + hdrH + 6.0f), kRad, kRad), brush_.Get());
        brush_->SetColor(theme_.bgSurface);
        rt_->FillRectangle(D2D1::RectF(rcContainer.left, rcContainer.top + hdrH,
                                      rcContainer.right, rcContainer.top + hdrH + 8.0f), brush_.Get());
    } else {
        // List headers meet the action strip above them with a straight edge.
        rt_->FillRectangle(D2D1::RectF(rcContainer.left, rcContainer.top,
                                      rcContainer.right, rcContainer.top + hdrH), brush_.Get());
    }
    if (hasJoinedActionBar) {
        UiDraw::DrawHairlineH(rt_, brush_.Get(), rcContainer.left + 1.0f, rcContainer.right - 1.0f, rcContainer.top, theme_.borderSubtle);
    } else {
        brush_->SetColor(theme_.borderSubtle);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rcContainer), kRad, kRad), brush_.Get(), 1.0f);
    }
    UiDraw::DrawHairlineH(rt_, brush_.Get(), rcContainer.left + 1.0f, rcContainer.right - 1.0f, rcContainer.top + hdrH, theme_.borderSubtle);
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
    HideTrayPopup();
    EnsureTrayIcon();
    inspectorDlg_.Close();
    releaseNotesDlg_.Close();
    settingsOpen_ = false;
    ShowWindow(hwnd_, SW_HIDE);

    // Release UI & transient buffers so background tray footprint stays ultra-tiny!
    ReleaseSecondaryTabData();
    flatRows_.clear();
    flatRows_.shrink_to_fit();
    rawProcs_.clear();
    rawProcs_.shrink_to_fit();
    const bool releaseProcCaches = !recorder_.IsRecording() &&
                                   !(overlay_.IsVisible() && settings_.ovShowPinned && grouper_.GetWatchedCount() > 0);
    KillTimer(hwnd_, kTimerRestoreWarmup);
    collector_.TrimTransientMemory(releaseProcCaches);
    if (!recorder_.IsRecording()) {
        grouper_.TrimTransientMemory();
    }
    DiscardDeviceResources(true);
    trayTrimPending_ = true;
}

void MainWindow::ReleaseDibSurface() noexcept {
    if (memDc_) {
        if (oldBmp_) {
            SelectObject(memDc_, oldBmp_);
            oldBmp_ = nullptr;
        }
        if (hBmp_) {
            DeleteObject(hBmp_);
            hBmp_ = nullptr;
        }
        DeleteDC(memDc_);
        memDc_ = nullptr;
    }
    surfW_ = 0;
    surfH_ = 0;
}

bool MainWindow::EnsureRenderTarget() {
    if (!hwnd_ || IsIconic(hwnd_) || !EnsureDirect2D()) return false;

    D2D1_SIZE_U pxSize{};
    float effDpiX = 96.0f, effDpiY = 96.0f;
    ComputeBoundedRtSpec(hwnd_, pxSize, effDpiX, effDpiY);
    if (pxSize.width == 0 || pxSize.height == 0) return false;

    if (!dcRt_ || !brush_ || std::fabs(effDpiX - surfDpi_) > 0.05f) {
        iconCache_.ClearRenderTargetBitmaps();
        brush_.Reset();
        dcRt_.Reset();
        ReleaseDibSurface();

        D2D1_RENDER_TARGET_PROPERTIES rtProps = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_SOFTWARE,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
            effDpiX, effDpiY);
        if (FAILED(d2dFactory_->CreateDCRenderTarget(&rtProps, dcRt_.GetAddressOf())) || !dcRt_) {
            rt_ = nullptr;
            return false;
        }
        dcRt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
        dcRt_->CreateSolidColorBrush(theme_.textPrimary, brush_.GetAddressOf());
        if (!brush_) {
            dcRt_.Reset();
            rt_ = nullptr;
            return false;
        }
        surfDpi_ = effDpiX;
    }

    if (!memDc_ || !hBmp_ || surfW_ != pxSize.width || surfH_ != pxSize.height) {
        ReleaseDibSurface();
        HDC scr = GetDC(nullptr);
        memDc_ = CreateCompatibleDC(scr);
        ReleaseDC(nullptr, scr);
        if (!memDc_) {
            rt_ = nullptr;
            return false;
        }

        BITMAPINFO bmi{};
        bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth       = static_cast<LONG>(pxSize.width);
        bmi.bmiHeader.biHeight      = -static_cast<LONG>(pxSize.height); // Top-down 32bpp DIB
        bmi.bmiHeader.biPlanes      = 1;
        bmi.bmiHeader.biBitCount    = 32;
        bmi.bmiHeader.biCompression = BI_RGB;

        void* bits = nullptr;
        hBmp_ = CreateDIBSection(memDc_, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!hBmp_ || !bits) {
            ReleaseDibSurface();
            rt_ = nullptr;
            return false;
        }
        oldBmp_ = SelectObject(memDc_, hBmp_);
        surfW_  = pxSize.width;
        surfH_  = pxSize.height;
    }

    rt_ = dcRt_.Get();
    return true;
}

void MainWindow::DiscardDeviceResources(bool trimWorkingSet) {
    iconCache_.ClearRenderTargetBitmaps();
    brush_.Reset();
    dcRt_.Reset();
    rt_ = nullptr;
    ReleaseDibSurface();
    surfDpi_ = 96.0f;
    if (trimWorkingSet) {
        OptimizeProcessHeaps();
        EmptyWorkingSet(GetCurrentProcess());
    }
}

void MainWindow::ReleaseSecondaryTabData() {
    connections_.clear();
    connections_.shrink_to_fit();
    filteredConnIndices_.clear();
    filteredConnIndices_.shrink_to_fit();
    netTotalEstab_ = 0;
    netTotalListen_ = 0;
    services_.clear();
    services_.shrink_to_fit();
    filteredServiceIndices_.clear();
    filteredServiceIndices_.shrink_to_fit();
    startupApps_.clear();
    startupApps_.shrink_to_fit();
    filteredStartupIndices_.clear();
    filteredStartupIndices_.shrink_to_fit();
}

void MainWindow::ToggleSidebarCollapsed() {
    if (railCollapsed_ || settings_.sidebarWidthDip <= 85) {
        const float minExp = I18n::ActiveLangIndex() >= 2 ? 152.0f : 142.0f;
        const float maxSb  = std::min(240.0f, std::max(minExp, lastClientW_ - 720.0f));
        settings_.sidebarWidthDip = static_cast<uint16_t>(std::clamp(std::round(sidebarLastExpandedW_), minExp, maxSb));
    } else {
        sidebarLastExpandedW_ = static_cast<float>(settings_.sidebarWidthDip);
        settings_.sidebarWidthDip = 56;
    }
    SaveAppSettings(settings_);
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::RefreshNetworkData() {
    collector_.QueryNetworkConnections(rawProcs_, connections_);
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

void MainWindow::RebuildFilteredConnections() {
    filteredConnIndices_.clear();
    filteredConnIndices_.reserve(connections_.size());
    for (size_t i = 0; i < connections_.size(); ++i) {
        const auto& c = connections_[i];
        const bool isUdp = (c.protocol == NetProtocol::Udp4 || c.protocol == NetProtocol::Udp6);
        if (netFilterMode_ == NetworkFilterMode::Established && (isUdp || c.tcpState != 5)) continue;
        if (netFilterMode_ == NetworkFilterMode::Listening   && (isUdp || c.tcpState != 2)) continue;
        if (netFilterMode_ == NetworkFilterMode::TcpOnly     && isUdp) continue;
        if (netFilterMode_ == NetworkFilterMode::UdpOnly     && !isUdp) continue;

        if (!searchText_.empty()) {
            const wchar_t* protoStr = (c.protocol == NetProtocol::Tcp4) ? L"TCP" :
                                      (c.protocol == NetProtocol::Tcp6) ? L"TCPv6" :
                                      (c.protocol == NetProtocol::Udp4) ? L"UDP" : L"UDPv6";
            wchar_t pidStr[24]{};
            std::swprintf(pidStr, 24, L"%u", c.pid);
            if (!ContainsIgnoreCase(c.processName, searchText_) &&
                !ContainsIgnoreCase(pidStr, searchText_) &&
                !ContainsIgnoreCase(c.localEndpoint, searchText_) &&
                !ContainsIgnoreCase(c.remoteEndpoint, searchText_) &&
                !ContainsIgnoreCase(protoStr, searchText_)) {
                continue;
            }
        }
        filteredConnIndices_.push_back(i);
    }
    SortFilteredConnections();
    if (selectedRow_ >= static_cast<int>(filteredConnIndices_.size())) selectedRow_ = -1;
    ClampScrollOffset();
}

void MainWindow::SortFilteredConnections() {
    auto stateRank = [](const NetworkConnectionItem& c) noexcept -> int {
        const bool isUdp = (c.protocol == NetProtocol::Udp4 || c.protocol == NetProtocol::Udp6);
        if (isUdp) return 1;
        if (c.tcpState == 5) return 5;
        if (c.tcpState == 2) return 4;
        if (c.tcpState == 3 || c.tcpState == 4 || c.tcpState == 8) return 3;
        return 2;
    };

    std::sort(filteredConnIndices_.begin(), filteredConnIndices_.end(), [&](size_t ia, size_t ib) {
        const auto& a = connections_[ia];
        const auto& b = connections_[ib];
        int cmp = 0;
        switch (netSortCol_) {
        case NetworkSortColumn::Process:
            cmp = _wcsicmp(a.processName.c_str(), b.processName.c_str());
            break;
        case NetworkSortColumn::Pid:
            cmp = (a.pid < b.pid) ? -1 : (a.pid > b.pid ? 1 : 0);
            break;
        case NetworkSortColumn::Protocol:
            cmp = (static_cast<int>(a.protocol) < static_cast<int>(b.protocol)) ? -1 :
                  (static_cast<int>(a.protocol) > static_cast<int>(b.protocol) ? 1 : 0);
            break;
        case NetworkSortColumn::Local:
            if (a.localPort != b.localPort) cmp = (a.localPort < b.localPort) ? -1 : 1;
            else cmp = _wcsicmp(a.localEndpoint.c_str(), b.localEndpoint.c_str());
            break;
        case NetworkSortColumn::Remote:
            cmp = _wcsicmp(a.remoteEndpoint.c_str(), b.remoteEndpoint.c_str());
            break;
        case NetworkSortColumn::State: {
            int ra = stateRank(a);
            int rb = stateRank(b);
            cmp = (ra < rb) ? -1 : (ra > rb ? 1 : 0);
            break;
        }
        }
        if (cmp == 0) cmp = _wcsicmp(a.processName.c_str(), b.processName.c_str());
        if (cmp == 0) cmp = (a.localPort < b.localPort) ? -1 : (a.localPort > b.localPort ? 1 : 0);
        return netSortDesc_ ? (cmp > 0) : (cmp < 0);
    });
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
    SortFilteredServices();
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
    SortFilteredStartupApps();
    ClampScrollOffset();
}

void MainWindow::SortFilteredServices() {
    std::sort(filteredServiceIndices_.begin(), filteredServiceIndices_.end(), [&](size_t ia, size_t ib) {
        const auto& a = services_[ia];
        const auto& b = services_[ib];
        int cmp = 0;
        switch (svcSortCol_) {
        case ServiceSortColumn::Name:
            cmp = _wcsicmp(a.serviceName.c_str(), b.serviceName.c_str());
            break;
        case ServiceSortColumn::Description:
            cmp = _wcsicmp(a.displayName.c_str(), b.displayName.c_str());
            break;
        case ServiceSortColumn::Pid:
            cmp = (a.pid < b.pid) ? -1 : (a.pid > b.pid ? 1 : 0);
            break;
        case ServiceSortColumn::Status: {
            int sa = (a.currentState == SERVICE_RUNNING) ? 1 : 0;
            int sb = (b.currentState == SERVICE_RUNNING) ? 1 : 0;
            cmp = (sa < sb) ? -1 : (sa > sb ? 1 : 0);
            break;
        }
        }
        if (cmp == 0) cmp = _wcsicmp(a.serviceName.c_str(), b.serviceName.c_str());
        return svcSortDesc_ ? (cmp > 0) : (cmp < 0);
    });
}

void MainWindow::SortFilteredStartupApps() {
    std::sort(filteredStartupIndices_.begin(), filteredStartupIndices_.end(), [&](size_t ia, size_t ib) {
        const auto& a = startupApps_[ia];
        const auto& b = startupApps_[ib];
        int cmp = 0;
        switch (stSortCol_) {
        case StartupSortColumn::Name:
            cmp = _wcsicmp(a.name.c_str(), b.name.c_str());
            break;
        case StartupSortColumn::Command:
            cmp = _wcsicmp(a.command.c_str(), b.command.c_str());
            break;
        case StartupSortColumn::Scope:
            cmp = (static_cast<int>(a.isMachineScope) < static_cast<int>(b.isMachineScope)) ? -1 :
                  (static_cast<int>(a.isMachineScope) > static_cast<int>(b.isMachineScope) ? 1 : 0);
            break;
        case StartupSortColumn::Status:
            cmp = (static_cast<int>(a.isEnabled) < static_cast<int>(b.isEnabled)) ? -1 :
                  (static_cast<int>(a.isEnabled) > static_cast<int>(b.isEnabled) ? 1 : 0);
            break;
        }
        if (cmp == 0) cmp = _wcsicmp(a.name.c_str(), b.name.c_str());
        return stSortDesc_ ? (cmp > 0) : (cmp < 0);
    });
}

void MainWindow::SwitchTab(MainTab tab) {
    if (activeTab_ == tab) return;
    activeTab_ = tab;
    scrollY_ = 0.0f;
    hoveredRow_ = -1;
    selectedRow_ = -1;

    if (tab != MainTab::Network && !connections_.empty()) {
        connections_.clear();
        connections_.shrink_to_fit();
        filteredConnIndices_.clear();
        filteredConnIndices_.shrink_to_fit();
    }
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

    if (tab == MainTab::Network) {
        if (rawProcs_.empty()) collector_.Collect(rawProcs_, sysSnap_);
        RefreshNetworkData();
    } else if (tab == MainTab::Services) {
        RefreshServicesData();
    } else if (tab == MainTab::Startup) {
        RefreshStartupData();
    } else if (tab == MainTab::Processes || tab == MainTab::Recorder) {
        recHoveredHitIdx_ = -1;
        recHoverSampleIdx_ = -1;
        recHoverChartKind_ = -1;
        if (rawProcs_.empty() || !collector_.HasPrevProcSample()) {
            const bool hadPrevProc = collector_.HasPrevProcSample();
            RefreshTelemetry(true);
            if (!hadPrevProc && hwnd_ && settings_.refreshIntervalMs > 0) {
                SetTimer(hwnd_, kTimerRestoreWarmup, 260, nullptr);
            }
        } else if (tab == MainTab::Processes) {
            RebuildRowsOnly();
        }
    }

    // Also clear any active column/sidebar hover on tab switch
    hoveredColDivider_ = -1;
    draggingColDivider_ = -1;
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::RefreshTelemetry(bool forceFull) {
    const bool windowOnScreen = (hwnd_ && IsWindowVisible(hwnd_) && !IsIconic(hwnd_));
    const bool mainVisible = forceFull || windowOnScreen;
    const bool overlayVisible = overlay_.IsPhysicallyVisible();
    const bool isRecording = recorder_.IsRecording();

    // When main window and overlay are hidden in tray AND not recording, stay asleep (0% CPU!)
    if (hwnd_ && !mainVisible && !overlayVisible && !isRecording) {
        if (trayTrimPending_) {
            trayTrimPending_ = false;
            OptimizeProcessHeaps();
            EmptyWorkingSet(GetCurrentProcess());
        }
        return;
    }

    const bool overlayNeedsProcs = overlayVisible && settings_.ovShowPinned && grouper_.GetWatchedCount() > 0;
    const bool previewNeedsProcs = mainVisible && settingsOpen_ && settingsCategory_ == 1 &&
                                   settings_.ovShowPinned && grouper_.GetWatchedCount() > 0;
    const bool procTableVisible  = mainVisible && !settingsOpen_ && activeTab_ == MainTab::Processes;
    const bool networkVisible    = mainVisible && !settingsOpen_ && activeTab_ == MainTab::Network;
    const bool recorderVisible   = mainVisible && !settingsOpen_ && activeTab_ == MainTab::Recorder;
    const bool inspectorOpen     = inspectorDlg_.IsOpen();
    const bool needProcessEnum   = forceFull || procTableVisible || networkVisible || recorderVisible ||
                                   inspectorOpen || isRecording || overlayNeedsProcs || previewNeedsProcs || !hwnd_;

    if (needProcessEnum) {
        collector_.Collect(rawProcs_, sysSnap_);
        grouper_.UpdateFullTree(rawProcs_, collector_);
        if (!ecoPids_.empty() || !suspendedPids_.empty()) {
            std::unordered_set<uint32_t> alive;
            alive.reserve(rawProcs_.size());
            for (const auto& p : rawProcs_) alive.insert(p.pid);
            std::erase_if(ecoPids_, [&](uint32_t pid) { return !alive.contains(pid); });
            std::erase_if(suspendedPids_, [&](uint32_t pid) { return !alive.contains(pid); });
        }
        if (isRecording) {
            if (recorder_.OnTelemetryTick(grouper_, sysSnap_, GetTickCount64())) {
                StopRecordingFlow(true);
            }
        }
    } else {
        // Ultra-low-RAM & ultra-low-CPU background path when minimized to tray with overlay!
        collector_.CollectSystemOnly(sysSnap_);
    }
    lastSysSampleTick_ = GetTickCount64();
    if (trayAdded_) {
        UpdateTrayTooltip();
    }

    const float diskR = static_cast<float>(sysSnap_.diskReadBytesPerSec / (1024.0 * 1024.0));
    const float diskW = static_cast<float>(sysSnap_.diskWriteBytesPerSec / (1024.0 * 1024.0));
    const float netD  = static_cast<float>(sysSnap_.netRecvBytesPerSec / (1024.0 * 1024.0));
    const float netU  = static_cast<float>(sysSnap_.netSendBytesPerSec / (1024.0 * 1024.0));

    histCpu_[histHead_]       = static_cast<float>(sysSnap_.totalCpuPercent);
    histCpuKernel_[histHead_] = static_cast<float>(sysSnap_.kernelCpuPercent);
    if (!sysSnap_.perCoreCpuPercent.empty()) {
        if (histCores_.size() != sysSnap_.perCoreCpuPercent.size()) {
            histCores_.assign(sysSnap_.perCoreCpuPercent.size(), std::array<float, 60>{});
        }
        for (size_t c = 0; c < sysSnap_.perCoreCpuPercent.size(); ++c) {
            histCores_[c][histHead_] = static_cast<float>(sysSnap_.perCoreCpuPercent[c]);
        }
    }
    histMem_[histHead_]       = static_cast<float>(sysSnap_.memUsagePercent);
    histDiskRead_[histHead_]  = diskR;
    histDiskWrite_[histHead_] = diskW;
    histDiskTotal_[histHead_] = diskR + diskW;
    histNetDown_[histHead_]   = netD;
    histNetUp_[histHead_]     = netU;
    histNetTotal_[histHead_]  = netD + netU;
    histGpu_[histHead_]       = static_cast<float>(sysSnap_.gpuUsagePercent);

    for (const auto& d : sysSnap_.disks) {
        DiskHistRing* ring = nullptr;
        for (auto& hd : histDisks_) {
            if (hd.driveIndex == d.driveIndex) { ring = &hd; break; }
        }
        if (!ring && histDisks_.size() < 16) {
            histDisks_.push_back(DiskHistRing{ d.driveIndex });
            ring = &histDisks_.back();
        }
        if (ring) {
            ring->active[histHead_]  = static_cast<float>(d.activePercent);
            ring->readMb[histHead_]  = static_cast<float>(d.readBytesPerSec / (1024.0 * 1024.0));
            ring->writeMb[histHead_] = static_cast<float>(d.writeBytesPerSec / (1024.0 * 1024.0));
        }
    }

    for (const auto& nic : sysSnap_.netAdapters) {
        NicHistRing* ring = nullptr;
        for (auto& hn : histNics_) {
            if (hn.luid == nic.luid) { ring = &hn; break; }
        }
        if (!ring && histNics_.size() < 16) {
            histNics_.push_back(NicHistRing{ nic.luid });
            ring = &histNics_.back();
        }
        if (ring) {
            ring->recvMb[histHead_] = static_cast<float>(nic.recvBytesPerSec / (1024.0 * 1024.0));
            ring->sendMb[histHead_] = static_cast<float>(nic.sendBytesPerSec / (1024.0 * 1024.0));
        }
    }

    for (const auto& g : sysSnap_.gpus) {
        GpuHistRing* ring = nullptr;
        for (auto& hg : histGpus_) {
            if (hg.adapterIndex == g.adapterIndex) { ring = &hg; break; }
        }
        if (!ring && histGpus_.size() < 8) {
            histGpus_.push_back(GpuHistRing{ g.adapterIndex });
            ring = &histGpus_.back();
        }
        if (ring) {
            ring->usage[histHead_] = static_cast<float>(g.usagePercent);
            const bool ded = (g.dedicatedTotalBytes >= 256ULL * 1024ULL * 1024ULL);
            const double usedB = static_cast<double>(ded ? g.dedicatedUsedBytes : (g.dedicatedUsedBytes + g.sharedUsedBytes));
            const double totB  = static_cast<double>(ded ? g.dedicatedTotalBytes : (g.dedicatedTotalBytes + g.sharedTotalBytes));
            ring->vramPct[histHead_] = (totB > 0.0) ? static_cast<float>(std::clamp(usedB * 100.0 / totB, 0.0, 100.0)) : 0.0f;
        }
    }

    histHead_ = (histHead_ + 1) % histCpu_.size();

    if (mainVisible && activeTab_ == MainTab::Processes) {
        RebuildRowsOnly();
    } else if (mainVisible && !settingsOpen_ && activeTab_ == MainTab::Network) {
        RefreshNetworkData();
    }

    if (inspectorOpen) {
        inspectorDlg_.OnParentTelemetryTick(rawProcs_);
    }

    if (overlayVisible || (mainVisible && settingsOpen_ && settingsCategory_ == 1)) {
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
        if (rawProcs_.capacity() > rawProcs_.size() * 2 + 128) rawProcs_.shrink_to_fit();
        if (flatRows_.capacity() > flatRows_.size() * 2 + 128) flatRows_.shrink_to_fit();
        if (watchedSnapshots_.empty() && watchedSnapshots_.capacity() > 8) watchedSnapshots_.shrink_to_fit();
        if (!mainVisible && overlayVisible) {
            collector_.TrimTransientMemory(!overlayNeedsProcs);
            if (!overlayNeedsProcs) grouper_.TrimTransientMemory();
            OptimizeProcessHeaps();
            EmptyWorkingSet(GetCurrentProcess());
        } else {
            OptimizeProcessHeaps();
        }
    }

    if (windowOnScreen) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void MainWindow::RebuildRowsOnly() {
    if (activeTab_ == MainTab::Recorder) {
        recPickerScrollY_ = 0.0f;
        return;
    }
    if (activeTab_ == MainTab::Network) {
        RebuildFilteredConnections();
        return;
    }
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
        SortFilteredServices();
        if (selectedRow_ >= static_cast<int>(filteredServiceIndices_.size())) selectedRow_ = -1;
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
        SortFilteredStartupApps();
        if (selectedRow_ >= static_cast<int>(filteredStartupIndices_.size())) selectedRow_ = -1;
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
    const float gH = GroupRowH();
    const float cH = ChildRowH();
    const float sH = SecRowH();
    if (activeTab_ == MainTab::Processes) {
        for (const auto& r : flatRows_) {
            contentH += (r.isGroupHeader || r.isFlatDetail) ? gH : cH;
        }
    } else if (activeTab_ == MainTab::Network) {
        contentH = static_cast<float>(filteredConnIndices_.size()) * sH;
    } else if (activeTab_ == MainTab::Services) {
        contentH = static_cast<float>(filteredServiceIndices_.size()) * sH;
    } else if (activeTab_ == MainTab::Startup) {
        contentH = static_cast<float>(filteredStartupIndices_.size()) * sH;
    }
    float viewH = std::max(0.0f, rcTableBody_.bottom - rcTableBody_.top);
    maxScrollY_ = std::max(0.0f, contentH - viewH);
    scrollY_ = std::clamp(scrollY_, 0.0f, maxScrollY_);
}

void MainWindow::EnsureSelectedRowVisible() {
    if (selectedRow_ < 0) return;
    float viewH = std::max(0.0f, rcTableBody_.bottom - rcTableBody_.top);
    if (viewH <= 0.0f) return;

    const float gH = GroupRowH();
    const float cH = ChildRowH();
    const float sH = SecRowH();
    float rowTop = 0.0f;
    float rowH = sH;
    if (activeTab_ == MainTab::Processes) {
        if (static_cast<size_t>(selectedRow_) >= flatRows_.size()) return;
        for (int i = 0; i < selectedRow_; ++i) {
            rowTop += (flatRows_[i].isGroupHeader || flatRows_[i].isFlatDetail) ? gH : cH;
        }
        rowH = (flatRows_[selectedRow_].isGroupHeader || flatRows_[selectedRow_].isFlatDetail) ? gH : cH;
    } else if (activeTab_ == MainTab::Network) {
        if (static_cast<size_t>(selectedRow_) >= filteredConnIndices_.size()) return;
        rowTop = static_cast<float>(selectedRow_) * sH;
    } else if (activeTab_ == MainTab::Services) {
        if (static_cast<size_t>(selectedRow_) >= filteredServiceIndices_.size()) return;
        rowTop = static_cast<float>(selectedRow_) * sH;
    } else if (activeTab_ == MainTab::Startup) {
        if (static_cast<size_t>(selectedRow_) >= filteredStartupIndices_.size()) return;
        rowTop = static_cast<float>(selectedRow_) * sH;
    } else {
        return;
    }

    if (rowTop < scrollY_) {
        scrollY_ = rowTop;
    } else if (rowTop + rowH > scrollY_ + viewH) {
        scrollY_ = (rowTop + rowH) - viewH;
    }
    ClampScrollOffset();
}

void MainWindow::SaveMainWindowPlacement() {
    if (!hwnd_) return;
    WINDOWPLACEMENT wp{};
    wp.length = sizeof(wp);
    if (!GetWindowPlacement(hwnd_, &wp)) return;
    const RECT& rc = wp.rcNormalPosition;
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w >= 400 && h >= 300) {
        settings_.mainWinX = rc.left;
        settings_.mainWinY = rc.top;
        settings_.mainWinW = w;
        settings_.mainWinH = h;
    }
    settings_.defaultSortCol  = static_cast<uint8_t>(sortCol_);
    settings_.defaultSortDesc = sortDesc_;
}

void MainWindow::InvalidateSearchBox() {
    if (!hwnd_) return;
    if (rcSearchBox_.right <= rcSearchBox_.left) {
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }
    float scale = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
    RECT pxRc{
        static_cast<LONG>(std::floor((rcSearchBox_.left - 2.0f) * scale)),
        static_cast<LONG>(std::floor((rcSearchBox_.top  - 2.0f) * scale)),
        static_cast<LONG>(std::ceil((rcSearchBox_.right + 2.0f) * scale)),
        static_cast<LONG>(std::ceil((rcSearchBox_.bottom + 2.0f) * scale))
    };
    InvalidateRect(hwnd_, &pxRc, FALSE);
}

float MainWindow::MeasureTextWidthDip(std::wstring_view text, IDWriteTextFormat* fmt, float maxW) const {
    if (!dwriteFactory_ || !fmt || text.empty() || maxW <= 0.0f) return 0.0f;

    const uint16_t len16 = static_cast<uint16_t>(std::min<size_t>(text.size(), 0xFFFFu));
    const uint16_t maxWQ = static_cast<uint16_t>(std::clamp(maxW + 0.5f, 1.0f, 8191.0f));
    const wchar_t  cFirst = text.front();
    const wchar_t  cLast  = text.back();

    uint32_t h = 2166136261u;
    for (wchar_t ch : text) {
        h ^= static_cast<uint32_t>(ch);
        h *= 16777619u;
    }
    uint32_t mix = h ^ static_cast<uint32_t>(reinterpret_cast<uintptr_t>(fmt) >> 4) ^ (static_cast<uint32_t>(maxWQ) * 2654435761u);
    const size_t s0 = (mix ^ (mix >> 8)) & 254u; // 2-way associative pair: s0 and s0 + 1

    for (size_t k = 0; k < 2; ++k) {
        const auto& e = textWidthCache_[s0 + k];
        if (e.fmt == fmt && e.hash == h && e.len == len16 &&
            e.maxWQuant == maxWQ && e.firstChar == cFirst && e.lastChar == cLast) {
            return e.width;
        }
    }

    ComPtr<IDWriteTextLayout> layout;
    if (FAILED(dwriteFactory_->CreateTextLayout(
            text.data(), static_cast<UINT32>(text.size()), fmt, maxW, 32.0f, layout.GetAddressOf()))) {
        return static_cast<float>(text.size()) * 7.5f;
    }
    DWRITE_TEXT_METRICS tm{};
    layout->GetMetrics(&tm);
    const float w = tm.widthIncludingTrailingWhitespace;

    size_t dst = (textWidthCache_[s0].fmt == nullptr) ? s0 : ((textWidthCache_[s0 + 1].fmt == nullptr) ? (s0 + 1) : (s0 + (mix & 1u)));
    textWidthCache_[dst] = TextWidthCacheEntry{ fmt, h, len16, maxWQ, cFirst, cLast, w };
    return w;
}

void MainWindow::UpdateHoverTooltipState(float mx, float my) {
    std::wstring nextTip;
    if (railCollapsed_) {
        if (hoveredBtnId_ == 1)       nextTip = I18n::Tr(I18n::S::TabProcesses);
        else if (hoveredBtnId_ == 2)  nextTip = I18n::Tr(I18n::S::TabPerformance);
        else if (hoveredBtnId_ == 29) nextTip = I18n::Tr(I18n::S::TabNetwork);
        else if (hoveredBtnId_ == 11) nextTip = I18n::Tr(I18n::S::TabServices);
        else if (hoveredBtnId_ == 12) nextTip = I18n::Tr(I18n::S::TabStartup);
        else if (hoveredBtnId_ == 27) nextTip = I18n::Tr(I18n::S::TabRecorder);
    }
    if (!nextTip.empty()) {
        // Keep collapsed sidebar tab tooltip
    } else if (hoveredBtnId_ == 28) nextTip = I18n::Tr(railCollapsed_ ? I18n::S::TipSidebarExpand : I18n::S::TipSidebarCollapse);
    else if (hoveredBtnId_ == 35) nextTip = I18n::Tr(I18n::S::NetBtnLocateProc);
    else if (hoveredBtnId_ == 36) nextTip = I18n::Tr(I18n::S::TipInspectBtn);
    else if (hoveredCard_ >= 0 && hoveredCard_ < 4 && HitRect(rcCards_[hoveredCard_], mx, my)) {
        nextTip = cardDetails_[hoveredCard_];
    } else if (hoveredBtnId_ == 10) nextTip = I18n::Tr(I18n::S::TipSettings);
    else if (hoveredBtnId_ == 7) nextTip = I18n::Tr(theme_.isDark ? I18n::S::TipThemeToLight : I18n::S::TipThemeToDark);
    else if (hoveredBtnId_ == 6) nextTip = I18n::Tr(I18n::S::TipRefreshRate);
    else if (hoveredBtnId_ == 4) {
        nextTip = I18n::Tr(overlay_.IsFullscreenSuppressed() ? I18n::S::TipOverlayBtnSuppressed : I18n::S::TipOverlayBtn);
    }
    else if (hoveredBtnId_ == 9) nextTip = I18n::Tr(I18n::S::TrayUnlockOv);
    else if (hoveredBtnId_ == 3) nextTip = I18n::Tr(I18n::S::TipPinnedOnly);
    else if (hoveredBtnId_ == 15) {
        std::wstring_view runTxt = I18n::Tr(I18n::S::BtnRunTask);
        if (runTxt.starts_with(L"+ ")) runTxt.remove_prefix(2);
        nextTip.assign(runTxt);
    }
    else if (hoveredBtnId_ == 26) {
        const bool queued = !selectedGroupKey_.empty() && recorder_.HasTarget(selectedGroupKey_);
        nextTip = I18n::Tr(queued ? I18n::S::RecFooterAdded : I18n::S::RecFooterBtn);
    }
    else if (hoveredBtnId_ == 14) nextTip = I18n::Tr(I18n::S::MenuOpenFileLoc);
    else if (hoveredBtnId_ == 8)  nextTip = std::wstring(I18n::Tr(I18n::S::BtnKillTask)) + L" (Del)";
    else if (hoveredBtnId_ == 19) nextTip = I18n::Tr(I18n::S::BtnRestartTask);
    else if (hoveredBtnId_ == 18) {
        if (activeTab_ == MainTab::Services && selectedRow_ >= 0 &&
            static_cast<size_t>(selectedRow_) < filteredServiceIndices_.size()) {
            const bool running = (services_[filteredServiceIndices_[selectedRow_]].currentState == SERVICE_RUNNING);
            nextTip = I18n::Tr(running ? I18n::S::BtnSvcStop : I18n::S::BtnSvcStart);
        } else if (activeTab_ == MainTab::Startup && selectedRow_ >= 0 &&
                   static_cast<size_t>(selectedRow_) < filteredStartupIndices_.size()) {
            const bool en = startupApps_[filteredStartupIndices_[selectedRow_]].isEnabled;
            nextTip = I18n::Tr(en ? I18n::S::BtnStDisable : I18n::S::BtnStEnable);
        }
    }
    else if (hoveredBtnId_ == 17) {
        UpdateStatus ust = updater_.GetStatus();
        if (ust.phase == UpdatePhase::Available && !ust.latestTag.empty()) {
            wchar_t tipBuf[192]{};
            std::swprintf(tipBuf, 192, I18n::Tr(I18n::S::UpdFooterTipFmt),
                          ust.currentVersion.c_str(), ust.latestTag.c_str());
            nextTip = tipBuf;
        }
    } else if (!settingsOpen_ && activeTab_ == MainTab::Recorder && recHoveredHitIdx_ >= 0 &&
               static_cast<size_t>(recHoveredHitIdx_) < recHits_.size()) {
        int hid = recHits_[static_cast<size_t>(recHoveredHitIdx_)].id;
        if (hid == 1) nextTip = I18n::Tr(I18n::S::RecTipStart);
        else if (hid == 3) nextTip = I18n::Tr(I18n::S::RecTipDuration);
        else if (hid == 4) nextTip = I18n::Tr(I18n::S::RecTipInterval);
        else if (hid == 5) nextTip = I18n::Tr(I18n::S::RecTipAutoExport);
        else if (hid == 6) nextTip = I18n::Tr(I18n::S::RecTipExportHtml);
        else if (hid == 7) nextTip = I18n::Tr(I18n::S::RecTipExportPng);
        else if (hid == 8) nextTip = I18n::Tr(I18n::S::RecTipExportCsv);
        else if (hid == 9) nextTip = I18n::Tr(I18n::S::RecTipOpenDir);
    }

    if (nextTip != tooltipPendingText_) {
        tooltipPendingText_ = std::move(nextTip);
        tooltipAnchorDip_ = D2D1::Point2F(mx, my);
        if (tooltipVisible_) {
            tooltipVisible_ = false;
            tooltipVisibleText_.clear();
            if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
        }
        if (hwnd_) {
            KillTimer(hwnd_, kTimerTooltip);
            if (!tooltipPendingText_.empty()) {
                SetTimer(hwnd_, kTimerTooltip, 450, nullptr);
            }
        }
    } else if (!tooltipPendingText_.empty() && !tooltipVisible_) {
        tooltipAnchorDip_ = D2D1::Point2F(mx, my);
    }
}

void MainWindow::RenderTooltip(float W, float H) {
    if (!tooltipVisible_ || tooltipVisibleText_.empty() || !fmtBadge_) return;
    float tw = MeasureTextWidthDip(tooltipVisibleText_, fmtBadge_.Get(), 400.0f);
    float boxW = std::min(416.0f, tw + 20.0f);
    float boxH = 25.0f;
    float bx = std::clamp(tooltipAnchorDip_.x - boxW * 0.5f, 8.0f, std::max(8.0f, W - boxW - 8.0f));
    float by = tooltipAnchorDip_.y + 20.0f;
    if (by + boxH > H - 8.0f) by = std::max(8.0f, tooltipAnchorDip_.y - boxH - 10.0f);
    D2D1_RECT_F rc = D2D1::RectF(bx, by, bx + boxW, by + boxH);

    brush_->SetColor(ColorHex(0x000000, theme_.isDark ? 0.34f : 0.12f));
    rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rc.left - 0.5f, rc.top + 2.0f, rc.right + 0.5f, rc.bottom + 3.0f), 7.0f, 7.0f), brush_.Get());
    brush_->SetColor(theme_.isDark ? ColorHex(0x222630, 0.98f) : ColorHex(0x181B22, 0.96f));
    rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 6.5f, 6.5f), brush_.Get());
    brush_->SetColor(ColorHex(0xFFFFFF, 0.12f));
    rt_->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rc), 6.5f, 6.5f), brush_.Get(), 1.0f);

    fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    brush_->SetColor(ColorHex(0xF8FAFC));
    rt_->DrawTextW(tooltipVisibleText_.c_str(), static_cast<UINT32>(tooltipVisibleText_.size()), fmtBadge_.Get(), rc, brush_.Get());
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
    if (tickCounter_ == 0 || w < 8.0f || h < 6.0f || !d2dFactory_ || !rt_ || !brush_) return;

    float peak = maxScale;
    if (peak <= 0.0f) {
        peak = 0.5f;
        for (float v : history) {
            if (v > peak) peak = v;
        }
        peak *= 1.18f;
    }

    // Subtle grounded horizon line so flat telemetry curves never dangle in empty air
    D2D1_COLOR_F baseCol = theme_.borderSubtle;
    baseCol.a *= 0.85f;
    UiDraw::DrawHairlineH(rt_, brush_.Get(), rc.left, rc.right, rc.bottom - 1.0f, baseCol);

    const size_t N = history.size();
    auto samplePoint = [&](size_t idx) -> D2D1_POINT_2F {
        float val = history[(headIdx + idx) % N];
        float norm = std::clamp(val / peak, 0.0f, 1.0f);
        float px = rc.left + (static_cast<float>(idx) / static_cast<float>(N - 1)) * w;
        float py = rc.bottom - norm * (h - 4.0f) - 1.5f;
        return D2D1::Point2F(px, py);
    };

    // Unfilled slots in the ring buffer are not zero measurements.
    const size_t first = N - std::min<size_t>(tickCounter_, N);
    std::array<D2D1_POINT_2F, 60> pts{};
    size_t ptCount = 0;
    float highestY = rc.bottom;
    for (size_t i = first; i < N; ++i) {
        D2D1_POINT_2F pt = samplePoint(i);
        highestY = std::min(highestY, pt.y);
        pts[ptCount++] = pt;
    }
    if (ptCount == 0) return;

    if (ptCount >= 2) {
        ComPtr<ID2D1PathGeometry> fillPath;
        ComPtr<ID2D1PathGeometry> linePath;
        if (FAILED(d2dFactory_->CreatePathGeometry(fillPath.GetAddressOf()))) return;
        if (FAILED(d2dFactory_->CreatePathGeometry(linePath.GetAddressOf()))) return;

        ComPtr<ID2D1GeometrySink> fillSink;
        ComPtr<ID2D1GeometrySink> lineSink;
        if (FAILED(fillPath->Open(fillSink.GetAddressOf()))) return;
        if (FAILED(linePath->Open(lineSink.GetAddressOf()))) return;

        fillSink->BeginFigure(D2D1::Point2F(pts[0].x, rc.bottom - 0.5f), D2D1_FIGURE_BEGIN_FILLED);
        fillSink->AddLine(pts[0]);
        lineSink->BeginFigure(pts[0], D2D1_FIGURE_BEGIN_HOLLOW);

        UiDraw::AddSmoothMonotoneBezier(fillSink.Get(), pts.data(), ptCount, rc.top + 0.5f, rc.bottom - 0.5f, lineSink.Get());

        fillSink->AddLine(D2D1::Point2F(pts[ptCount - 1].x, rc.bottom - 0.5f));
        fillSink->EndFigure(D2D1_FIGURE_END_CLOSED);
        lineSink->EndFigure(D2D1_FIGURE_END_OPEN);
        fillSink->Close();
        lineSink->Close();

        // Fade the area smoothly from the actual peak to transparent at the baseline.
        const D2D1_GRADIENT_STOP stops[] = {
            { 0.0f, D2D1::ColorF(color.r, color.g, color.b, fillAlpha) },
            { 0.72f, D2D1::ColorF(color.r, color.g, color.b, fillAlpha * 0.24f) },
            { 1.0f, D2D1::ColorF(color.r, color.g, color.b, 0.0f) }
        };
        ComPtr<ID2D1GradientStopCollection> colors;
        ComPtr<ID2D1LinearGradientBrush> area;
        if (highestY < rc.bottom - 1.5f &&
            SUCCEEDED(rt_->CreateGradientStopCollection(stops, 3, colors.GetAddressOf())) &&
            SUCCEEDED(rt_->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(
                D2D1::Point2F(0, std::min(highestY, rc.bottom - 8.0f)), D2D1::Point2F(0, rc.bottom)),
                colors.Get(), area.GetAddressOf()))) {
            rt_->FillGeometry(fillPath.Get(), area.Get());
        }

        brush_->SetColor(color);
        rt_->DrawGeometry(linePath.Get(), brush_.Get(), 1.65f, roundStroke_.Get());
    }

    const auto last = pts[ptCount - 1];
    auto halo = color;
    halo.a = theme_.isDark ? 0.24f : 0.16f;
    brush_->SetColor(halo);
    rt_->FillEllipse(D2D1::Ellipse(last, 4.2f, 4.2f), brush_.Get());
    brush_->SetColor(theme_.bgSurface);
    rt_->FillEllipse(D2D1::Ellipse(last, 2.7f, 2.7f), brush_.Get());
    brush_->SetColor(color);
    rt_->FillEllipse(D2D1::Ellipse(last, 1.95f, 1.95f), brush_.Get());
}

float MainWindow::DrawDualSparkline(
    const D2D1_RECT_F& rc,
    const std::array<float, 60>& histA,
    const std::array<float, 60>& histB,
    size_t headIdx,
    const D2D1_COLOR_F& colA,
    const D2D1_COLOR_F& colB) {
    float peak = 0.0f;
    for (float v : histA) if (v > peak) peak = v;
    for (float v : histB) if (v > peak) peak = v;
    const float scale = std::max(0.5f, peak) * 1.18f;
    DrawSparkline(rc, histA, headIdx, scale, colA, 0.18f);
    DrawSparkline(rc, histB, headIdx, scale, colB, 0.12f);
    return peak;
}

float MainWindow::ResolveEffectiveSidebarWidth(float winW) const noexcept {
    if (settings_.sidebarWidthDip <= 85) {
        return 56.0f;
    }
    const float maxAllowed = winW - 720.0f;
    const float minExpanded = I18n::ActiveLangIndex() >= 2 ? 152.0f : 142.0f;
    if (maxAllowed < minExpanded) {
        return 56.0f; // Narrow window auto-compacts to clean icon-only rail
    }
    return std::clamp(static_cast<float>(settings_.sidebarWidthDip), minExpanded, std::min(240.0f, maxAllowed));
}

int MainWindow::HitTestColumnDivider(float mx, float my) const noexcept {
    if (settingsOpen_) return -1;
    constexpr float kGrabTol = 5.0f;
    auto checkList = [&](const D2D1_RECT_F& hdr, const float* xs, int count) -> int {
        if (hdr.bottom <= hdr.top || my < hdr.top || my > hdr.bottom) return -1;
        for (int i = 0; i < count; ++i) {
            if (std::fabs(mx - xs[i]) <= kGrabTol) return i;
        }
        return -1;
    };

    if (activeTab_ == MainTab::Processes) {
        const float xs[6] = { cols_.watchRight, cols_.pidLeft, cols_.cpuLeft, cols_.memLeft, cols_.diskLeft, cols_.extraLeft };
        return checkList(rcTableHeader_, xs, 6);
    }
    if (activeTab_ == MainTab::Network) {
        const float xs[5] = { netCols_.c0R, netCols_.c1R, netCols_.c2R, netCols_.c3R, netCols_.c4R };
        return checkList(rcTableHeader_, xs, 5);
    }
    if (activeTab_ == MainTab::Services) {
        const float xs[3] = { svcCols_.c0R, svcCols_.c1R, svcCols_.c2R };
        return checkList(rcTableHeader_, xs, 3);
    }
    if (activeTab_ == MainTab::Startup) {
        const float xs[3] = { stCols_.c0R, stCols_.c1R, stCols_.c2R };
        return checkList(rcTableHeader_, xs, 3);
    }
    if (activeTab_ == MainTab::Recorder) {
        const float xs[5] = {
            recStatsCols_.edges[1], recStatsCols_.edges[2], recStatsCols_.edges[3],
            recStatsCols_.edges[4], recStatsCols_.edges[5]
        };
        return checkList(recStatsCols_.hdrRect, xs, 5);
    }
    return -1;
}

void MainWindow::BeginColumnDividerDrag(int divIdx, float mx) {
    draggingColDivider_ = divIdx;
    draggingColTab_ = activeTab_;
    colDragStartMouseX_ = mx;
    colDragStartW_.fill(0.0f);

    if (activeTab_ == MainTab::Processes) {
        colDragStartW_[0] = cols_.watchRight - cols_.watchLeft;
        colDragStartW_[1] = cols_.nameRight  - cols_.nameLeft;
        colDragStartW_[2] = cols_.pidRight   - cols_.pidLeft;
        colDragStartW_[3] = cols_.cpuRight   - cols_.cpuLeft;
        colDragStartW_[4] = cols_.memRight   - cols_.memLeft;
        colDragStartW_[5] = cols_.diskRight  - cols_.diskLeft;
        colDragStartW_[6] = cols_.extraRight - cols_.extraLeft;
    } else if (activeTab_ == MainTab::Network) {
        colDragStartW_[0] = netCols_.c0R - netCols_.c0L;
        colDragStartW_[1] = netCols_.c1R - netCols_.c1L;
        colDragStartW_[2] = netCols_.c2R - netCols_.c2L;
        colDragStartW_[3] = netCols_.c3R - netCols_.c3L;
        colDragStartW_[4] = netCols_.c4R - netCols_.c4L;
        colDragStartW_[5] = netCols_.c5R - netCols_.c5L;
    } else if (activeTab_ == MainTab::Services) {
        colDragStartW_[0] = svcCols_.c0R - svcCols_.c0L;
        colDragStartW_[1] = svcCols_.c1R - svcCols_.c1L;
        colDragStartW_[2] = svcCols_.c2R - svcCols_.c2L;
        colDragStartW_[3] = svcCols_.c3R - svcCols_.c3L;
    } else if (activeTab_ == MainTab::Startup) {
        colDragStartW_[0] = stCols_.c0R - stCols_.c0L;
        colDragStartW_[1] = stCols_.c1R - stCols_.c1L;
        colDragStartW_[2] = stCols_.c2R - stCols_.c2L;
        colDragStartW_[3] = stCols_.c3R - stCols_.c3L;
    } else if (activeTab_ == MainTab::Recorder) {
        for (int i = 0; i < 6; ++i) {
            colDragStartW_[i] = recStatsCols_.edges[i + 1] - recStatsCols_.edges[i];
        }
    }
}

void MainWindow::UpdateColumnDividerDrag(float mx) {
    if (draggingColDivider_ < 0) return;

    auto applyCascade = [&](float* w, const float* minW, const float* maxW, int count, int div, float dx) {
        if (div < 0 || div + 1 >= count || std::fabs(dx) < 0.01f) return;
        if (dx > 0.0f) {
            float availGrowLeft = 0.0f;
            for (int i = div; i >= 0; --i) availGrowLeft += std::max(0.0f, maxW[i] - w[i]);
            float availShrinkRight = 0.0f;
            for (int i = div + 1; i < count; ++i) availShrinkRight += std::max(0.0f, w[i] - minW[i]);
            float actual = std::min({ dx, availGrowLeft, availShrinkRight });
            float addRem = actual;
            for (int i = div; i >= 0 && addRem > 0.01f; --i) {
                float give = std::min(addRem, std::max(0.0f, maxW[i] - w[i]));
                w[i] += give;
                addRem -= give;
            }
            float subRem = actual;
            for (int i = div + 1; i < count && subRem > 0.01f; ++i) {
                float take = std::min(subRem, std::max(0.0f, w[i] - minW[i]));
                w[i] -= take;
                subRem -= take;
            }
        } else {
            float want = -dx;
            float availGrowRight = 0.0f;
            for (int i = div + 1; i < count; ++i) availGrowRight += std::max(0.0f, maxW[i] - w[i]);
            float availShrinkLeft = 0.0f;
            for (int i = div; i >= 0; --i) availShrinkLeft += std::max(0.0f, w[i] - minW[i]);
            float actual = std::min({ want, availGrowRight, availShrinkLeft });
            float addRem = actual;
            for (int i = div + 1; i < count && addRem > 0.01f; ++i) {
                float give = std::min(addRem, std::max(0.0f, maxW[i] - w[i]));
                w[i] += give;
                addRem -= give;
            }
            float subRem = actual;
            for (int i = div; i >= 0 && subRem > 0.01f; --i) {
                float take = std::min(subRem, std::max(0.0f, w[i] - minW[i]));
                w[i] -= take;
                subRem -= take;
            }
        }
    };

    const float dx = mx - colDragStartMouseX_;
    std::array<float, 7> w = colDragStartW_;
    auto roundU16 = [](float v) -> uint16_t { return static_cast<uint16_t>(std::max(1.0f, std::round(v))); };

    if (draggingColTab_ == MainTab::Processes) {
        static constexpr float kMin[7] = { 36.0f, 160.0f, 52.0f, 64.0f, 86.0f, 72.0f, 60.0f };
        static constexpr float kMax[7] = { 84.0f, 4096.0f, 4096.0f, 4096.0f, 4096.0f, 4096.0f, 4096.0f };
        applyCascade(w.data(), kMin, kMax, 7, draggingColDivider_, dx);
        settings_.procColWatchW = roundU16(w[0]);
        settings_.procColPidW   = roundU16(w[2]);
        settings_.procColCpuW   = roundU16(w[3]);
        settings_.procColMemW   = roundU16(w[4]);
        settings_.procColDiskW  = roundU16(w[5]);
        settings_.procColExtraW = roundU16(w[6]);
    } else if (draggingColTab_ == MainTab::Network) {
        static constexpr float kMin[6] = { 100.0f, 52.0f, 56.0f, 110.0f, 120.0f, 80.0f };
        static constexpr float kMax[6] = { 4096.0f, 4096.0f, 4096.0f, 4096.0f, 4096.0f, 4096.0f };
        applyCascade(w.data(), kMin, kMax, 6, draggingColDivider_, dx);
        settings_.netColNameW  = roundU16(w[0]);
        settings_.netColPidW   = roundU16(w[1]);
        settings_.netColProtoW = roundU16(w[2]);
        settings_.netColLocalW = roundU16(w[3]);
        settings_.netColStateW = roundU16(w[5]);
    } else if (draggingColTab_ == MainTab::Services) {
        static constexpr float kMin[4] = { 100.0f, 140.0f, 52.0f, 76.0f };
        static constexpr float kMax[4] = { 4096.0f, 4096.0f, 4096.0f, 4096.0f };
        applyCascade(w.data(), kMin, kMax, 4, draggingColDivider_, dx);
        settings_.svcColNameW   = roundU16(w[0]);
        settings_.svcColPidW    = roundU16(w[2]);
        settings_.svcColStatusW = roundU16(w[3]);
    } else if (draggingColTab_ == MainTab::Startup) {
        static constexpr float kMin[4] = { 100.0f, 140.0f, 64.0f, 74.0f };
        static constexpr float kMax[4] = { 4096.0f, 4096.0f, 4096.0f, 4096.0f };
        applyCascade(w.data(), kMin, kMax, 4, draggingColDivider_, dx);
        settings_.stColNameW   = roundU16(w[0]);
        settings_.stColScopeW  = roundU16(w[2]);
        settings_.stColStatusW = roundU16(w[3]);
    } else if (draggingColTab_ == MainTab::Recorder) {
        static constexpr float kMin[6] = { 110.0f, 84.0f, 100.0f, 72.0f, 96.0f, 88.0f };
        static constexpr float kMax[6] = { 4096.0f, 4096.0f, 4096.0f, 4096.0f, 4096.0f, 4096.0f };
        applyCascade(w.data(), kMin, kMax, 6, draggingColDivider_, dx);
        settings_.recColCpuW   = roundU16(w[1]);
        settings_.recColMemW   = roundU16(w[2]);
        settings_.recColDeltaW = roundU16(w[3]);
        settings_.recColDiskW  = roundU16(w[4]);
        settings_.recColPthW   = roundU16(w[5]);
    }
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::ResetActiveTableColumnWidths() {
    if (activeTab_ == MainTab::Processes) {
        settings_.procColWatchW = 44;
        settings_.procColPidW   = 74;
        settings_.procColCpuW   = 92;
        settings_.procColMemW   = 130;
        settings_.procColDiskW  = 102;
        settings_.procColExtraW = 0;
    } else if (activeTab_ == MainTab::Network) {
        settings_.netColNameW  = 186;
        settings_.netColPidW   = 72;
        settings_.netColProtoW = 76;
        settings_.netColLocalW = 196;
        settings_.netColStateW = 114;
    } else if (activeTab_ == MainTab::Services) {
        settings_.svcColNameW   = 220;
        settings_.svcColPidW    = 76;
        settings_.svcColStatusW = 108;
    } else if (activeTab_ == MainTab::Startup) {
        settings_.stColNameW    = 220;
        settings_.stColScopeW   = 90;
        settings_.stColStatusW  = 102;
    } else if (activeTab_ == MainTab::Recorder) {
        settings_.recColCpuW    = 0;
        settings_.recColMemW    = 0;
        settings_.recColDeltaW  = 0;
        settings_.recColDiskW   = 0;
        settings_.recColPthW    = 0;
    }
    SaveAppSettings(settings_);
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::DrawActiveColumnDividerOverlay(
    const D2D1_RECT_F& hdrRc,
    const D2D1_RECT_F& bodyRc,
    const float* divXs,
    int divCount) {
    const int activeDiv = (draggingColDivider_ >= 0 && draggingColTab_ == activeTab_)
        ? draggingColDivider_
        : hoveredColDivider_;
    if (activeDiv < 0 || activeDiv >= divCount) return;

    const float x = std::floor(divXs[activeDiv]) + 0.5f;
    const bool dragging = (draggingColDivider_ >= 0 && draggingColTab_ == activeTab_);
    if (dragging && bodyRc.bottom > bodyRc.top) {
        D2D1_COLOR_F guide = theme_.accent;
        guide.a = theme_.isDark ? 0.36f : 0.28f;
        brush_->SetColor(guide);
        rt_->DrawLine(D2D1::Point2F(x, bodyRc.top), D2D1::Point2F(x, bodyRc.bottom), brush_.Get(), 1.0f);
    }
    brush_->SetColor(dragging ? theme_.accent : theme_.borderStrong);
    rt_->FillRoundedRectangle(
        D2D1::RoundedRect(D2D1::RectF(x - 1.25f, hdrRc.top + 7.0f, x + 1.25f, hdrRc.bottom - 7.0f), 1.25f, 1.25f),
        brush_.Get());
}

void MainWindow::DrawAllToCurrentTarget() {
    rt_->Clear(theme_.bgWindow);

    D2D1_SIZE_F sz = rt_->GetSize();
    const float W = sz.width;
    const float H = sz.height;
    lastClientW_ = W;

    const float navY          = 12.0f;
    const float navH          = 34.0f;
    const float railW         = ResolveEffectiveSidebarWidth(W);
    railCollapsed_            = (railW <= 78.0f);
    const float contentL      = railW + 10.0f;
    const float contentTop    = navY + navH + 12.0f;
    const float statusH       = 26.0f;
    const float contentBottom = H - statusH;
    const float padR          = 14.0f;

    // Clear per-page hit areas before laying out the visible controls.
    rcCards_ = {};
    rcNetFilterPills_ = {};
    rcBtnViewMode_ = rcBtnOnlyWatched_ = {};
    rcBtnRestart_ = rcBtnKill_ = rcBtnRecordRow_ = rcBtnOpenLoc_ = rcBtnInspect_ = rcBtnLocateProc_ = rcBtnSecAction_ = {};
    RenderSidebar(railW, navY, H, railCollapsed_);
    RenderNavToolbar(contentL, W, navY, navH);

    if (settingsOpen_) {
        RenderSettingsPage(contentL, W, contentTop, contentBottom);
    } else if (activeTab_ == MainTab::Recorder) {
        RenderRecorderView(contentL, W, contentTop, contentBottom);
    } else if (activeTab_ == MainTab::Performance) {
        RenderPerformanceView(contentL, W, contentTop, contentBottom);
    } else {
        float listTop = contentTop;
        if (activeTab_ == MainTab::Processes) {
            const float cardH = H < 600.0f ? 60.0f : 70.0f;
            RenderTopCards(contentL, W, contentTop, cardH);
            listTop += cardH + 10.0f;
        }
        const float headerTop = listTop + (settings_.compactTableRows ? 36.0f : 42.0f);
        const D2D1_RECT_F fullCardRc = D2D1::RectF(contentL, listTop, W - padR, contentBottom);
        UiDraw::DrawCardShadow(rt_, brush_.Get(), fullCardRc, 11.0f, theme_.isDark);
        RenderListActions(D2D1::RectF(contentL, listTop, W - padR, headerTop));
        if (activeTab_ == MainTab::Processes) {
            RenderProcessTable(contentL, W, headerTop, contentBottom);
        } else if (activeTab_ == MainTab::Network) {
            RenderNetworkView(contentL, W, headerTop, contentBottom);
        } else if (activeTab_ == MainTab::Services) {
            RenderServicesView(contentL, W, headerTop, contentBottom);
        } else {
            RenderStartupView(contentL, W, headerTop, contentBottom);
        }
        brush_->SetColor(theme_.borderSubtle);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(fullCardRc), 11.0f, 11.0f), brush_.Get(), 1.0f);
    }

    RenderStatusBar(contentL, W, H - statusH, H);
    RenderTooltip(W, H);
}

void MainWindow::Render(HDC targetDc) {
    if (!EnsureRenderTarget()) return;

    RECT bindRc{ 0, 0, static_cast<LONG>(surfW_), static_cast<LONG>(surfH_) };
    if (FAILED(dcRt_->BindDC(memDc_, &bindRc))) {
        DiscardDeviceResources(false);
        return;
    }

    rt_->BeginDraw();
    DrawAllToCurrentTarget();
    if (rt_->EndDraw() == D2DERR_RECREATE_TARGET) {
        DiscardDeviceResources(false);
        return;
    }

    RECT cli{};
    GetClientRect(hwnd_, &cli);
    const int cliW = std::max<int>(1, cli.right - cli.left);
    const int cliH = std::max<int>(1, cli.bottom - cli.top);

    HDC outDc = targetDc ? targetDc : GetDC(hwnd_);
    if (outDc) {
        if (static_cast<uint32_t>(cliW) == surfW_ && static_cast<uint32_t>(cliH) == surfH_) {
            BitBlt(outDc, 0, 0, cliW, cliH, memDc_, 0, 0, SRCCOPY);
        } else {
            SetStretchBltMode(outDc, HALFTONE);
            SetBrushOrgEx(outDc, 0, 0, nullptr);
            StretchBlt(outDc, 0, 0, cliW, cliH, memDc_, 0, 0,
                       static_cast<int>(surfW_), static_cast<int>(surfH_), SRCCOPY);
        }
        if (!targetDc) ReleaseDC(hwnd_, outDc);
    }
}

