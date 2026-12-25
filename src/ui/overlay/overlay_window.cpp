#include "overlay_window_internal.h"
#include "ui/context_menu.h"
#include <dwmapi.h>
#include <windowsx.h>
#include <cmath>

#ifndef DWMWA_CLOAKED
#define DWMWA_CLOAKED 14
#endif

using namespace OvInternal;


OverlayWindow::~OverlayWindow() {
    Destroy();
}

bool OverlayWindow::Create(HINSTANCE hInst, ID2D1Factory* d2dFactory, IDWriteFactory* dwriteFactory) {
    hInst_ = hInst;
    d2dFactory_ = d2dFactory;
    dwriteFactory_ = dwriteFactory;
    roundStroke_ = UiDraw::CreateRoundStrokeStyle(d2dFactory_);

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc   = OverlayWindow::WndProc;
    wc.hInstance     = hInst;
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kOverlayClassName;
    RegisterClassExW(&wc);

    WNDCLASSEXW twc{};
    twc.cbSize        = sizeof(twc);
    twc.style         = CS_HREDRAW | CS_VREDRAW;
    twc.lpfnWndProc   = OverlayWindow::TooltipWndProc;
    twc.hInstance     = hInst;
    twc.lpszClassName = kOvTooltipClassName;
    RegisterClassExW(&twc);

    // Defer CreateTextFormats() until first actual render / preview so hidden overlay uses 0 DirectWrite memory!

    RECT workArea{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
    UINT dpi = GetDpiForSystem();
    float scale = static_cast<float>(dpi) / 96.0f;

    float dipW = 0.0f, dipH = 0.0f;
    ComputeDesiredDipSize(dipW, dipH);
    int initW = static_cast<int>(dipW * scale + 0.5f);
    int initH = static_cast<int>(dipH * scale + 0.5f);
    int initX = std::max<int>(workArea.left + 20, workArea.right - initW - 24);
    int initY = workArea.top + 28;

    hwnd_ = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED,
        kOverlayClassName,
        I18n::Tr(I18n::S::OvWindowTitle),
        WS_POPUP,
        initX, initY, initW, initH,
        nullptr, nullptr, hInst, this);

    return hwnd_ != nullptr;
}

void OverlayWindow::CreateTextFormats() {
    if (!dwriteFactory_) return;
    const wchar_t* locale = I18n::GetLocaleName();
    activeFontLangIdx_ = I18n::ActiveLangIndex();
    activeFontScale_   = std::clamp<uint8_t>(settings_.overlayFontScale, 85, 120);
    const float fs = static_cast<float>(activeFontScale_) / 100.0f;

    const wchar_t* uiFont         = UiDraw::PickUiFontFamily(dwriteFactory_, activeFontLangIdx_);
    const wchar_t* metricFont     = UiDraw::PickMetricFontFamily(dwriteFactory_);
    const wchar_t* metricDispFont = UiDraw::PickMetricDisplayFontFamily(dwriteFactory_);

    auto makeFmt = [&](const wchar_t* font, DWRITE_FONT_WEIGHT weight, float sz, ComPtr<IDWriteTextFormat>& out) {
        out.Reset();
        dwriteFactory_->CreateTextFormat(
            font, nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
            sz * fs, locale, out.GetAddressOf());
        if (!out) {
            dwriteFactory_->CreateTextFormat(
                L"Microsoft YaHei UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                sz * fs, locale, out.GetAddressOf());
        }
        if (out) {
            out->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            DWRITE_TRIMMING trim{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
            ComPtr<IDWriteInlineObject> ellipsis;
            dwriteFactory_->CreateEllipsisTrimmingSign(out.Get(), ellipsis.GetAddressOf());
            out->SetTrimming(&trim, ellipsis.Get());
        }
    };

    makeFmt(uiFont,         DWRITE_FONT_WEIGHT_SEMI_BOLD, 11.4f, fmtHeader_);
    makeFmt(metricDispFont, DWRITE_FONT_WEIGHT_SEMI_BOLD, 14.5f, fmtBigVal_);
    makeFmt(metricFont,     DWRITE_FONT_WEIGHT_SEMI_BOLD, 11.8f, fmtNetVal_);
    makeFmt(uiFont,         DWRITE_FONT_WEIGHT_NORMAL,    11.8f, fmtRowName_);
    makeFmt(metricFont,     DWRITE_FONT_WEIGHT_MEDIUM,    11.6f, fmtRowMetric_);
    makeFmt(uiFont,         DWRITE_FONT_WEIGHT_NORMAL,    10.8f, fmtCaption_);
}

void OverlayWindow::Destroy() {
    HideOverlayTooltip();
    if (tipHwnd_) {
        DestroyWindow(tipHwnd_);
        tipHwnd_ = nullptr;
    }
    DiscardDeviceResources();
    if (hwnd_) {
        KillTimer(hwnd_, kTimerOvTooltip);
        if (fullscreenTimerOn_) KillTimer(hwnd_, kTimerFullscreenCheck);
        fullscreenTimerOn_ = false;
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
}

void OverlayWindow::ClampPositionToMonitor(int& x, int& y, int w, int h) const noexcept {
    POINT pt{ x + w / 2, y + h / 2 };
    HMONITOR hMon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    RECT area{};
    if (hMon && GetMonitorInfoW(hMon, &mi)) {
        area = mi.rcWork;
    } else {
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    }
    int maxX = std::max<int>(area.left, area.right - w);
    int maxY = std::max<int>(area.top, area.bottom - h);
    x = std::clamp<int>(x, area.left, maxX);
    y = std::clamp<int>(y, area.top, maxY);
}

void OverlayWindow::Show(bool explicitUserAction) {
    if (!hwnd_) return;
    userVisible_ = true;
    HWND fs = settings_.overlayHideOnFullscreen ? FindForeignFullscreenWindow() : nullptr;
    // Only override fullscreen auto-hide when the user explicitly triggers Show while that
    // fullscreen window itself is focused (e.g. pressing Ctrl+Alt+O inside a fullscreen game).
    HWND fgRoot = GetForegroundWindow();
    if (fgRoot) {
        if (HWND r = GetAncestor(fgRoot, GA_ROOT)) fgRoot = r;
    }
    const bool allowOverride = explicitUserAction && (fs != nullptr) && (fs == fgRoot);
    if (fs != nullptr && !allowOverride) {
        // Another app is fullscreen on the overlay's monitor -> stay suppressed without flashing.
        fullscreenSuppressed_ = true;
        fullscreenOverrideWnd_ = nullptr;
        UpdateFullscreenWatch();
        if (onStateChanged) onStateChanged();
        return;
    }
    fullscreenSuppressed_ = false;
    fullscreenOverrideWnd_ = allowOverride ? fs : nullptr;
    ShowPhysically();
    UpdateFullscreenWatch();
    if (onStateChanged) onStateChanged();
}

void OverlayWindow::ShowPhysically() {
    UpdateWindowSizeToFit();
    ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
    SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    Render();
}

void OverlayWindow::Hide() {
    if (!hwnd_) return;
    HideOverlayTooltip();
    if (tipHwnd_) {
        DestroyWindow(tipHwnd_);
        tipHwnd_ = nullptr;
    }
    userVisible_ = false;
    fullscreenSuppressed_ = false;
    fullscreenOverrideWnd_ = nullptr;
    resizeEdge_ = ResizeEdge::None;
    mouseInside_ = false;
    hoverBtn_ = -1;
    hoverRemoveRow_ = -1;
    ShowWindow(hwnd_, SW_HIDE);
    DiscardDeviceResources();
    items_.clear();
    items_.shrink_to_fit();
    UpdateFullscreenWatch();
    if (onStateChanged) onStateChanged();
}

void OverlayWindow::Toggle() {
    if (IsVisible()) Hide();
    else Show();
}

bool OverlayWindow::IsVisible() const noexcept {
    // A fullscreen-suppressed overlay still counts as "shown" from the user's point of view.
    return hwnd_ && (IsWindowVisible(hwnd_) || fullscreenSuppressed_);
}

void OverlayWindow::UpdateFullscreenWatch() {
    if (!hwnd_) return;
    const bool want = userVisible_ && settings_.overlayHideOnFullscreen;
    if (want && !fullscreenTimerOn_) {
        fullscreenTimerOn_ = SetTimer(hwnd_, kTimerFullscreenCheck, kFullscreenCheckMs, nullptr) != 0;
    } else if (!want && fullscreenTimerOn_) {
        KillTimer(hwnd_, kTimerFullscreenCheck);
        fullscreenTimerOn_ = false;
    }
    if (!want) {
        fullscreenOverrideWnd_ = nullptr;
        if (fullscreenSuppressed_) {
            // Option was switched off while hidden: bring the overlay back right away.
            fullscreenSuppressed_ = false;
            if (userVisible_) ShowPhysically();
        }
    } else {
        CheckFullscreenState();
    }
}

void OverlayWindow::CheckFullscreenState() {
    if (!hwnd_ || !userVisible_ || !settings_.overlayHideOnFullscreen) return;

    // While the overlay itself has focus (dragging/resizing), or our main window has focus on
    // the SAME monitor as the overlay, keep the current state so it doesn't flicker under the cursor.
    // Focusing our main window on a DIFFERENT monitor must NOT block fullscreen hiding on this monitor!
    if (HWND fg = GetForegroundWindow()) {
        if (HWND root = GetAncestor(fg, GA_ROOT)) fg = root;
        DWORD pid = 0;
        GetWindowThreadProcessId(fg, &pid);
        if (pid == GetCurrentProcessId()) {
            if (fg == hwnd_) return;
            HMONITOR fgMon = MonitorFromWindow(fg, MONITOR_DEFAULTTONULL);
            HMONITOR ovMon = MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST);
            if (fgMon && fgMon == ovMon) return;
        }
    }

    HWND fs = FindForeignFullscreenWindow();
    if (fullscreenOverrideWnd_ && fs != fullscreenOverrideWnd_) {
        fullscreenOverrideWnd_ = nullptr; // That fullscreen session is over
    }
    const bool shouldHide = (fs != nullptr && fs != fullscreenOverrideWnd_);
    if (shouldHide && !fullscreenSuppressed_) {
        HideOverlayTooltip();
        if (tipHwnd_) {
            DestroyWindow(tipHwnd_);
            tipHwnd_ = nullptr;
        }
        fullscreenSuppressed_ = true;
        ShowWindow(hwnd_, SW_HIDE);
        DiscardDeviceResources();
        if (onStateChanged) onStateChanged();
    } else if (!shouldHide && fullscreenSuppressed_) {
        fullscreenSuppressed_ = false;
        ShowPhysically();
        if (onStateChanged) onStateChanged();
    }
}

HWND OverlayWindow::FindForeignFullscreenWindow() const noexcept {
    if (!hwnd_) return nullptr;

    // Inspect the overlay's own monitor in top-to-bottom Z-order (EnumWindows), rather than
    // only GetForegroundWindow(). That way, moving focus/mouse to another monitor keeps the
    // overlay hidden as long as a fullscreen app is still visibly covering this monitor.
    HMONITOR ovMon = MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST);
    if (!ovMon) return nullptr;

    MONITORINFO ovMi{};
    ovMi.cbSize = sizeof(ovMi);
    if (!GetMonitorInfoW(ovMon, &ovMi)) return nullptr;

    HWND fgRoot = GetForegroundWindow();
    if (fgRoot) {
        if (HWND r = GetAncestor(fgRoot, GA_ROOT)) fgRoot = r;
    }

    const bool taskbarAutoHidden =
        (ovMi.rcWork.left == ovMi.rcMonitor.left && ovMi.rcWork.top == ovMi.rcMonitor.top &&
         ovMi.rcWork.right == ovMi.rcMonitor.right && ovMi.rcWork.bottom == ovMi.rcMonitor.bottom);

    struct SearchCtx {
        HMONITOR ovMon;
        RECT     monRc;
        DWORD    selfPid;
        HWND     fgRoot;
        bool     taskbarAutoHidden;
        HWND     foundFs = nullptr;
    };
    SearchCtx ctx{ ovMon, ovMi.rcMonitor, GetCurrentProcessId(), fgRoot, taskbarAutoHidden, nullptr };

    EnumWindows([](HWND w, LPARAM lp) -> BOOL {
        auto* c = reinterpret_cast<SearchCtx*>(lp);
        if (!IsWindowVisible(w) || IsIconic(w)) return TRUE;

        DWORD pid = 0;
        GetWindowThreadProcessId(w, &pid);
        if (pid == c->selfPid) return TRUE;

        // Skip cloaked UWP / virtual-desktop / suspended shell windows.
        DWORD cloaked = 0;
        if (SUCCEEDED(DwmGetWindowAttribute(w, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked != 0) {
            return TRUE;
        }

        const LONG_PTR exStyle = GetWindowLongPtrW(w, GWL_EXSTYLE);
        // Skip tool windows, non-activating overlays/toasts, and click-through layered HUDs.
        if ((exStyle & WS_EX_TOOLWINDOW) != 0) return TRUE;
        if ((exStyle & WS_EX_NOACTIVATE) != 0) return TRUE;
        if ((exStyle & (WS_EX_LAYERED | WS_EX_TRANSPARENT)) == (WS_EX_LAYERED | WS_EX_TRANSPARENT)) {
            return TRUE;
        }
        if ((exStyle & WS_EX_LAYERED) != 0) {
            BYTE alpha = 255;
            DWORD lwaFlags = 0;
            if (GetLayeredWindowAttributes(w, nullptr, &alpha, &lwaFlags) &&
                (lwaFlags & LWA_ALPHA) != 0 && alpha == 0) {
                return TRUE;
            }
        }

        // Desktop, taskbar, and system shell surfaces are never "fullscreen apps" nor normal blockers.
        wchar_t cls[64]{};
        GetClassNameW(w, cls, static_cast<int>(std::size(cls)));
        if (wcscmp(cls, L"Progman") == 0 ||
            wcscmp(cls, L"WorkerW") == 0 ||
            wcscmp(cls, L"Shell_TrayWnd") == 0 ||
            wcscmp(cls, L"Shell_SecondaryTrayWnd") == 0 ||
            wcscmp(cls, L"Windows.UI.Core.CoreWindow") == 0 ||
            wcscmp(cls, L"Shell_InputSwitchTopLevelWindow") == 0 ||
            wcscmp(cls, L"TaskListThumbnailWnd") == 0 ||
            wcscmp(cls, L"NotifyIconOverflowWindow") == 0 ||
            wcscmp(cls, L"TopLevelWindowForOverflowXamlIsland") == 0 ||
            wcscmp(cls, L"Xaml_WindowedPopupClass") == 0 ||
            wcscmp(cls, L"EdgeUiInputTopWndClass") == 0 ||
            wcscmp(cls, L"ForegroundStaging") == 0 ||
            wcscmp(cls, L"ApplicationManager_DesktopShellWindow") == 0) {
            return TRUE;
        }

        RECT wr{};
        if (!GetWindowRect(w, &wr) || wr.right <= wr.left || wr.bottom <= wr.top) return TRUE;

        const RECT& m = c->monRc;
        const bool coversMonitor =
            (wr.left <= m.left && wr.top <= m.top && wr.right >= m.right && wr.bottom >= m.bottom);

        // A regular maximized window (with caption) is not fullscreen, even with an auto-hide taskbar.
        // Borderless fullscreen apps that cover the exact monitor rect without resize-border overhang
        // are still recognized as fullscreen even if they retain WS_CAPTION.
        const LONG_PTR style = GetWindowLongPtrW(w, GWL_STYLE);
        const bool hasFrameOverhang = (wr.left < m.left && wr.right > m.right);
        const bool isNormalMaximized =
            IsZoomed(w) && ((style & WS_CAPTION) == WS_CAPTION) && (c->taskbarAutoHidden || hasFrameOverhang);

        if (coversMonitor && !isNormalMaximized) {
            c->foundFs = w;
            return FALSE; // Found topmost visible fullscreen window covering the overlay's monitor!
        }

        // Only stop the Z-order scan if an actual foreground or maximized desktop window sits in
        // front on the SAME monitor (e.g. user Alt+Tabbed to a normal app on Monitor A).
        // Stray small/unfocused helper windows on Monitor A or any window on Monitor B cannot break
        // fullscreen detection on Monitor A.
        if ((exStyle & WS_EX_TOPMOST) == 0 && GetWindow(w, GW_OWNER) == nullptr) {
            HMONITOR wMon = MonitorFromWindow(w, MONITOR_DEFAULTTONULL);
            if (wMon == c->ovMon &&
                (w == c->fgRoot || IsZoomed(w)) &&
                (wr.right - wr.left) >= 200 && (wr.bottom - wr.top) >= 140) {
                return FALSE;
            }
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&ctx));

    return ctx.foundFs;
}

void OverlayWindow::SetClickThrough(bool enable) {
    if (!hwnd_ || clickThrough_ == enable) return;
    clickThrough_ = enable;
    if (enable) {
        HideOverlayTooltip();
        mouseInside_ = false;
        hoverBtn_ = -1;
        hoverRemoveRow_ = -1;
    }
    LONG_PTR exStyle = GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
    if (enable) exStyle |= WS_EX_TRANSPARENT;
    else exStyle &= ~static_cast<LONG_PTR>(WS_EX_TRANSPARENT);
    SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, exStyle);
    if (IsPhysicallyVisible()) {
        UpdateWindowSizeToFit();
        Render();
    }
    if (onStateChanged) onStateChanged();
}

void OverlayWindow::SetTheme(const ThemePalette& palette) {
    mainTheme_ = palette;
    if (IsPhysicallyVisible()) Render();
}

void OverlayWindow::ApplySettings(const AppSettings& settings) {
    const bool firstPosRestore = (settings_.overlayPosX == INT32_MIN && settings.overlayPosX != INT32_MIN);
    settings_ = settings;
    const uint8_t targetFontScale = std::clamp<uint8_t>(settings_.overlayFontScale, 85, 120);
    if (I18n::ActiveLangIndex() != activeFontLangIdx_ || targetFontScale != activeFontScale_) {
        if (fmtHeader_) CreateTextFormats();
        if (hwnd_) SetWindowTextW(hwnd_, I18n::Tr(I18n::S::OvWindowTitle));
    }
    if (hwnd_ && firstPosRestore && settings_.overlayPosX != INT32_MIN && settings_.overlayPosY != INT32_MIN) {
        UINT dpi = GetDpiForWindow(hwnd_);
        float scale = static_cast<float>(dpi) / 96.0f;
        float dipW = 0.0f, dipH = 0.0f;
        ComputeDesiredDipSize(dipW, dipH);
        int w = static_cast<int>(dipW * scale + 0.5f);
        int h = static_cast<int>(dipH * scale + 0.5f);
        int x = settings_.overlayPosX;
        int y = settings_.overlayPosY;
        ClampPositionToMonitor(x, y, w, h);
        SetWindowPos(hwnd_, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_NOZORDER);
    }
    if (IsPhysicallyVisible()) {
        UpdateWindowSizeToFit();
        Render();
    }
    UpdateFullscreenWatch();
}

bool OverlayWindow::GetCurrentWindowPos(int& outX, int& outY) const noexcept {
    if (!hwnd_) return false;
    RECT rc{};
    if (!GetWindowRect(hwnd_, &rc)) return false;
    outX = rc.left;
    outY = rc.top;
    return true;
}

uint8_t OverlayWindow::WidthScaleFromTargetDipWidth(float targetDipW) const noexcept {
    const bool showPinned = settings_.ovShowPinned && !items_.empty();
    if (settings_.overlayLayout == OverlayLayout::CompactBar) {
        uint8_t bestScale = settings_.overlayWidthScale;
        float bestDiff = 1e9f;
        for (int s = 70; s <= 140; ++s) {
            CompactBarSpec sp = BuildCompactBarSpec(settings_, clickThrough_, showPinned, static_cast<uint8_t>(s));
            float d = std::abs(sp.totalW - targetDipW);
            if (d < bestDiff) {
                bestDiff = d;
                bestScale = static_cast<uint8_t>(s);
            }
        }
        return bestScale;
    }
    if (settings_.overlayLayout == OverlayLayout::MiniCard) {
        uint8_t bestScale = settings_.overlayWidthScale;
        float bestDiff = 1e9f;
        for (int s = 70; s <= 140; ++s) {
            MiniTileSpec sp = BuildMiniTileSpec(settings_, showPinned, static_cast<uint8_t>(s));
            float d = std::abs(sp.totalW - targetDipW);
            if (d < bestDiff) {
                bestDiff = d;
                bestScale = static_cast<uint8_t>(s);
            }
        }
        return bestScale;
    }
    int s = static_cast<int>(std::round((targetDipW / kStandardWidthDip) * 100.0f));
    return static_cast<uint8_t>(std::clamp(s, 70, 140));
}

void OverlayWindow::ComputeDesiredDipSize(float& outW, float& outH) const noexcept {
    const bool showPinned = settings_.ovShowPinned && !items_.empty();

    if (settings_.overlayLayout == OverlayLayout::CompactBar) {
        CompactBarSpec sp = BuildCompactBarSpec(settings_, clickThrough_, showPinned, settings_.overlayWidthScale);
        const bool showHoverBar = (!clickThrough_ && mouseInside_);
        outW = showHoverBar ? std::max(sp.totalW, 134.0f) : sp.totalW;

        float h = (showHoverBar ? kMiniHoverBarH : 0.0f) + kCompactBarH;
        if (showPinned) {
            int visCount = std::min<int>(static_cast<int>(items_.size()), 5);
            h += 4.0f + static_cast<float>(visCount) * 28.0f + 4.0f;
        }
        outH = h;
        return;
    }

    if (settings_.overlayLayout == OverlayLayout::MiniCard) {
        MiniTileSpec sp = BuildMiniTileSpec(settings_, showPinned, settings_.overlayWidthScale);
        const bool showMiniBar = (!clickThrough_ && mouseInside_);
        outW = showMiniBar ? std::max(sp.totalW, 134.0f) : sp.totalW;
        float h = (showMiniBar ? kMiniHoverBarH : 0.0f) + kMiniTileH;
        if (showPinned) {
            int visCount = std::min<int>(static_cast<int>(items_.size()), 5);
            h += 3.0f + static_cast<float>(visCount) * 22.0f + 3.0f;
        }
        outH = std::max(kMiniTileH, h);
        return;
    }

    const float wScale = std::clamp(static_cast<float>(settings_.overlayWidthScale) / 100.0f, 0.70f, 1.40f);
    outW = std::clamp(std::round(kStandardWidthDip * wScale), 176.0f, 336.0f);

    const bool showHeader = !clickThrough_ && (!settings_.overlayAutoHideHeader || mouseInside_);
    float h = showHeader ? (kHeaderHeightDip + 4.0f) : 6.0f;

    const bool anyGauge = settings_.ovShowCpu || settings_.ovShowMem || settings_.ovShowGpu ||
                          (!settings_.ovShowNet && !settings_.ovShowDisk);
    bool hasRow = false;
    if (anyGauge) {
        h += kGaugeRowH;
        hasRow = true;
    }
    if (settings_.ovShowNet) {
        if (hasRow) h += 4.0f;
        h += kNetRowH;
        hasRow = true;
    }
    if (settings_.ovShowDisk) {
        if (hasRow) h += 3.0f;
        h += kDiskRowH;
        hasRow = true;
    }
    if (hasRow) {
        h += 6.0f; // bottom pad
    }

    if (showPinned) {
        int visCount = std::min<int>(static_cast<int>(items_.size()), kMaxVisibleRows);
        h += 2.0f + kWatchHdrHeightDip + static_cast<float>(visCount) * kRowHeightDip + 4.0f;
        if (items_.size() >= 2) {
            h += kFooterHeightDip + 2.0f;
        }
    }
    outH = std::max(40.0f, h);
}

void OverlayWindow::UpdateWindowSizeToFit() {
    if (!hwnd_) return;
    UINT dpi = GetDpiForWindow(hwnd_);
    float scale = static_cast<float>(dpi) / 96.0f;

    float dipW = 0.0f, dipH = 0.0f;
    ComputeDesiredDipSize(dipW, dipH);

    RECT rc{};
    GetWindowRect(hwnd_, &rc);
    int curW = rc.right - rc.left;
    int curH = rc.bottom - rc.top;
    int desiredW = static_cast<int>(dipW * scale + 0.5f);
    int desiredH = static_cast<int>(dipH * scale + 0.5f);
    int desiredX = rc.left;
    int desiredY = rc.top;

    // Smart nearest-edge anchoring: if placed on the right (or bottom) half of the monitor,
    // preserve the right (or bottom) edge when width/height changes (e.g., locking CompactBar!).
    if (curW > 0 && curH > 0 && (desiredW != curW || desiredH != curH)) {
        POINT center{ rc.left + curW / 2, rc.top + curH / 2 };
        HMONITOR hMon = MonitorFromPoint(center, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        RECT area{};
        if (hMon && GetMonitorInfoW(hMon, &mi)) {
            area = mi.rcWork;
        } else {
            SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
        }

        if (desiredW != curW) {
            int distLeft  = rc.left - area.left;
            int distRight = area.right - rc.right;
            if (distRight < distLeft) {
                desiredX = rc.right - desiredW;
            }
        }
        if (desiredH != curH) {
            int distTop    = rc.top - area.top;
            int distBottom = area.bottom - rc.bottom;
            if (distBottom < distTop) {
                desiredY = rc.bottom - desiredH;
            }
        }
    }

    ClampPositionToMonitor(desiredX, desiredY, desiredW, desiredH);

    if (desiredX != rc.left || desiredY != rc.top ||
        curW != desiredW || curH != desiredH) {
        SetWindowPos(hwnd_, HWND_TOPMOST, desiredX, desiredY, desiredW, desiredH,
                     SWP_NOACTIVATE | SWP_NOZORDER);
    }
}

void OverlayWindow::UpdateData(const OverlaySystemMetrics& sys, const std::vector<WatchedAppItem>& watchedItems) {
    sys_ = sys;
    const bool countChanged = (items_.size() != watchedItems.size());
    items_ = watchedItems;

    int maxVis = (settings_.overlayLayout == OverlayLayout::StandardCard) ? kMaxVisibleRows : 5;
    int maxScroll = std::max<int>(0, static_cast<int>(items_.size()) - maxVis);
    if (scrollOffset_ > maxScroll) scrollOffset_ = maxScroll;

    if (hwnd_ && IsPhysicallyVisible()) {
        if (countChanged) UpdateWindowSizeToFit();
        Render();
    }
}

void OverlayWindow::SetRecordingState(
    bool isRecording,
    bool isPaused,
    const std::unordered_set<std::wstring>& recordedGroupKeys) {
    isRecording_       = isRecording;
    isRecordingPaused_ = isPaused;
    recordedGroupKeys_ = recordedGroupKeys;
    if (hwnd_ && IsPhysicallyVisible()) {
        Render();
    }
}

bool OverlayWindow::EnsureLayeredSurface(uint32_t pxW, uint32_t pxH, float dpi) {
    if (pxW == 0 || pxH == 0 || !d2dFactory_) return false;
    if (dcRt_ && hBmp_ && memDc_ && surfW_ == pxW && surfH_ == pxH && std::abs(surfDpi_ - dpi) < 0.1f) {
        return true;
    }

    DiscardDeviceResources();

    D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        dpi, dpi);

    if (FAILED(d2dFactory_->CreateDCRenderTarget(&props, dcRt_.GetAddressOf()))) {
        return false;
    }
    dcRt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    dcRt_->CreateSolidColorBrush(ColorHex(0xFFFFFF), brush_.GetAddressOf());

    HDC scr = GetDC(nullptr);
    memDc_ = CreateCompatibleDC(scr);
    ReleaseDC(nullptr, scr);

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth       = static_cast<LONG>(pxW);
    bmi.bmiHeader.biHeight      = -static_cast<LONG>(pxH);
    bmi.bmiHeader.biPlanes      = 1;
    bmi.bmiHeader.biBitCount    = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    hBmp_ = CreateDIBSection(memDc_, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!hBmp_) {
        DiscardDeviceResources();
        return false;
    }
    oldBmp_ = SelectObject(memDc_, hBmp_);
    surfW_ = pxW;
    surfH_ = pxH;
    surfDpi_ = dpi;
    return static_cast<bool>(brush_);
}

void OverlayWindow::DiscardDeviceResources() {
    iconCache_.ClearRenderTargetBitmaps();
    brush_.Reset();
    dcRt_.Reset();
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

void OverlayWindow::ShowContextMenu(int screenX, int screenY) {
    std::vector<UiMenuItem> styleItems = {
        UiMenuItem::Action(OV_CMD_STYLE_DARK_GLASS,   I18n::Tr(I18n::S::StyleDarkGlass),   MenuIcon::None, L"", true, settings_.overlayStyle == OverlayStyle::DarkTranslucent),
        UiMenuItem::Action(OV_CMD_STYLE_ULTRA_CLEAR,  I18n::Tr(I18n::S::StyleUltraClear),  MenuIcon::None, L"", true, settings_.overlayStyle == OverlayStyle::UltraClearDark),
        UiMenuItem::Action(OV_CMD_STYLE_FOLLOW_THEME, I18n::Tr(I18n::S::StyleFollowTheme), MenuIcon::None, L"", true, settings_.overlayStyle == OverlayStyle::FollowTheme),
        UiMenuItem::Action(OV_CMD_STYLE_LIGHT_GLASS,  I18n::Tr(I18n::S::StyleLightGlass),  MenuIcon::None, L"", true, settings_.overlayStyle == OverlayStyle::LightTranslucent)
    };
    std::vector<UiMenuItem> layoutItems = {
        UiMenuItem::Action(OV_CMD_LAYOUT_STANDARD,    I18n::Tr(I18n::S::LayoutStandard),   MenuIcon::None, L"", true, settings_.overlayLayout == OverlayLayout::StandardCard),
        UiMenuItem::Action(OV_CMD_LAYOUT_COMPACT_BAR, I18n::Tr(I18n::S::LayoutCompactBar), MenuIcon::None, L"", true, settings_.overlayLayout == OverlayLayout::CompactBar),
        UiMenuItem::Action(OV_CMD_LAYOUT_MINI_CARD,   I18n::Tr(I18n::S::LayoutMiniCard),   MenuIcon::None, L"", true, settings_.overlayLayout == OverlayLayout::MiniCard)
    };

    const bool recActive = (isRecording_ || isRecordingPaused_);
    std::vector<UiMenuItem> menu = {
        UiMenuItem::Action(OV_CMD_TOGGLE_RECORD,
                           I18n::Tr(recActive ? I18n::S::OvMenuRecordStop : I18n::S::OvMenuRecordStart),
                           recActive ? MenuIcon::StopSquare : MenuIcon::RecordDot,
                           L"", true, false, false, recActive),
        UiMenuItem::Separator(),
        UiMenuItem::Submenu(I18n::Tr(I18n::S::OvMenuStyle),  MenuIcon::Style,  std::move(styleItems)),
        UiMenuItem::Submenu(I18n::Tr(I18n::S::OvMenuLayout), MenuIcon::Layout, std::move(layoutItems)),
        UiMenuItem::Separator(),
        UiMenuItem::Action(OV_CMD_TOGGLE_LOCK,   I18n::Tr(I18n::S::TrayLockOvShort), MenuIcon::Lock, L"Ctrl+Alt+U"),
        UiMenuItem::Action(OV_CMD_OPEN_SETTINGS, I18n::Tr(I18n::S::OvMenuSettings),  MenuIcon::Settings),
        UiMenuItem::Action(OV_CMD_OPEN_MAIN,     I18n::Tr(I18n::S::OvMenuMain),      MenuIcon::OverlayPip),
        UiMenuItem::Separator(),
        UiMenuItem::Action(OV_CMD_HIDE,          I18n::Tr(I18n::S::OvMenuHide),      MenuIcon::KillCircle)
    };

    UINT cmd = UiContextMenu::Show(hInst_, hwnd_, d2dFactory_, dwriteFactory_, mainTheme_, menu, screenX, screenY);

    bool changed = false;
    switch (cmd) {
    case OV_CMD_TOGGLE_RECORD:      if (onRequestToggleRecord) onRequestToggleRecord(); break;
    case OV_CMD_STYLE_DARK_GLASS:   settings_.overlayStyle = OverlayStyle::DarkTranslucent;  settings_.overlayUseCustomBg = false; changed = true; break;
    case OV_CMD_STYLE_ULTRA_CLEAR:  settings_.overlayStyle = OverlayStyle::UltraClearDark;   settings_.overlayUseCustomBg = false; changed = true; break;
    case OV_CMD_STYLE_FOLLOW_THEME: settings_.overlayStyle = OverlayStyle::FollowTheme;      settings_.overlayUseCustomBg = false; changed = true; break;
    case OV_CMD_STYLE_LIGHT_GLASS:  settings_.overlayStyle = OverlayStyle::LightTranslucent; settings_.overlayUseCustomBg = false; changed = true; break;
    case OV_CMD_LAYOUT_STANDARD:    settings_.overlayLayout = OverlayLayout::StandardCard;   changed = true; break;
    case OV_CMD_LAYOUT_COMPACT_BAR: settings_.overlayLayout = OverlayLayout::CompactBar;     changed = true; break;
    case OV_CMD_LAYOUT_MINI_CARD:   settings_.overlayLayout = OverlayLayout::MiniCard;       changed = true; break;
    case OV_CMD_TOGGLE_LOCK:        SetClickThrough(true); break;
    case OV_CMD_OPEN_SETTINGS:      if (onRequestOpenSettings) onRequestOpenSettings(); break;
    case OV_CMD_OPEN_MAIN:          if (onRequestShowMain) onRequestShowMain(); break;
    case OV_CMD_HIDE:               Hide(); break;
    }

    if (changed) {
        UpdateWindowSizeToFit();
        Render();
        if (onSettingsChangedByOverlay) onSettingsChangedByOverlay(settings_);
    }
}

LRESULT CALLBACK OverlayWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    OverlayWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        const auto* cs = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        self = static_cast<OverlayWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<OverlayWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->HandleMessage(msg, wParam, lParam) : DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK OverlayWindow::TooltipWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* self = reinterpret_cast<OverlayWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        const auto* cs = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        self = static_cast<OverlayWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    if (msg == WM_PAINT && self) {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc{};
        GetClientRect(hwnd, &rc);
        UINT dpi = GetDpiForWindow(hwnd);
        int fontH = -MulDiv(9, static_cast<int>(dpi), 72);
        HFONT hFont = CreateFontW(fontH, 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE,
                                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        HGDIOBJ oldFont = hFont ? SelectObject(hdc, hFont) : nullptr;
        COLORREF bgCol  = self->tipDark_ ? RGB(28, 32, 40) : RGB(248, 250, 252);
        COLORREF brdCol = self->tipDark_ ? RGB(72, 80, 96) : RGB(196, 202, 212);
        COLORREF txtCol = self->tipDark_ ? RGB(244, 246, 250) : RGB(24, 24, 27);
        HBRUSH hBr = CreateSolidBrush(bgCol);
        HPEN hPen = CreatePen(PS_SOLID, 1, brdCol);
        HGDIOBJ oldBr = SelectObject(hdc, hBr);
        HGDIOBJ oldPen = SelectObject(hdc, hPen);
        Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, txtCol);
        DrawTextW(hdc, self->tipText_.c_str(), static_cast<int>(self->tipText_.size()),
                  &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(hdc, oldBr);
        SelectObject(hdc, oldPen);
        DeleteObject(hBr);
        DeleteObject(hPen);
        if (oldFont) SelectObject(hdc, oldFont);
        if (hFont) DeleteObject(hFont);
        EndPaint(hwnd, &ps);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void OverlayWindow::ShowOverlayTooltip(int btnId) {
    if (!hwnd_ || clickThrough_ || !IsWindowVisible(hwnd_)) return;
    const wchar_t* text = nullptr;
    D2D1_RECT_F btnRc{};
    if (btnId == 0) { text = I18n::Tr(I18n::S::TipOvStyle); btnRc = rcBtnStyle_; }
    else if (btnId == 1) { text = I18n::Tr(I18n::S::TipOvSettings); btnRc = rcBtnSettings_; }
    else if (btnId == 2) { text = I18n::Tr(I18n::S::TipOvLock); btnRc = rcBtnLock_; }
    else if (btnId == 3) { text = I18n::Tr(I18n::S::TipOvMain); btnRc = rcBtnMain_; }
    else if (btnId == 4) { text = I18n::Tr(I18n::S::TipOvClose); btnRc = rcBtnClose_; }
    else if (btnId == 5) {
        text = I18n::Tr((isRecording_ || isRecordingPaused_) ? I18n::S::TipOvRecordStop : I18n::S::TipOvRecordStart);
        btnRc = rcBtnRecord_;
    }
    if (!text || btnRc.right <= btnRc.left) return;

    tipText_ = text;
    tipDark_ = ResolveColors().isDarkGlass;
    if (!tipHwnd_) {
        tipHwnd_ = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
            kOvTooltipClassName, L"", WS_POPUP,
            0, 0, 10, 10, hwnd_, nullptr, hInst_, this);
        if (!tipHwnd_) return;
    }

    UINT dpi = GetDpiForWindow(hwnd_);
    float scale = static_cast<float>(dpi) / 96.0f;
    HDC hdc = GetDC(tipHwnd_);
    int fontH = -MulDiv(9, static_cast<int>(dpi), 72);
    HFONT hFont = CreateFontW(fontH, 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    HGDIOBJ oldFont = hFont ? SelectObject(hdc, hFont) : nullptr;
    SIZE sz{};
    GetTextExtentPoint32W(hdc, tipText_.c_str(), static_cast<int>(tipText_.size()), &sz);
    if (oldFont) SelectObject(hdc, oldFont);
    if (hFont) DeleteObject(hFont);
    ReleaseDC(tipHwnd_, hdc);

    int padX = static_cast<int>(10.0f * scale + 0.5f);
    int padY = static_cast<int>(5.0f * scale + 0.5f);
    int w = sz.cx + padX * 2;
    int h = sz.cy + padY * 2;

    RECT wndRc{};
    GetWindowRect(hwnd_, &wndRc);
    int cx = wndRc.left + static_cast<int>(((btnRc.left + btnRc.right) * 0.5f) * scale);
    int x = cx - w / 2;
    int y = wndRc.bottom + static_cast<int>(6.0f * scale);

    HMONITOR hMon = MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (hMon && GetMonitorInfoW(hMon, &mi)) {
        if (y + h > mi.rcWork.bottom) y = wndRc.top - h - static_cast<int>(6.0f * scale);
        x = std::clamp<int>(x, mi.rcWork.left + 4, std::max<int>(mi.rcWork.left + 4, mi.rcWork.right - w - 4));
        y = std::clamp<int>(y, mi.rcWork.top + 4, std::max<int>(mi.rcWork.top + 4, mi.rcWork.bottom - h - 4));
    }

    SetWindowPos(tipHwnd_, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(tipHwnd_, nullptr, TRUE);
}

void OverlayWindow::HideOverlayTooltip() {
    tipPendingBtn_ = -1;
    if (hwnd_) KillTimer(hwnd_, kTimerOvTooltip);
    if (tipHwnd_ && IsWindowVisible(tipHwnd_)) {
        ShowWindow(tipHwnd_, SW_HIDE);
    }
}

LRESULT OverlayWindow::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_TIMER:
        if (wParam == kTimerFullscreenCheck) {
            CheckFullscreenState();
            return 0;
        }
        if (wParam == kTimerOvTooltip) {
            KillTimer(hwnd_, kTimerOvTooltip);
            if (hoverBtn_ != -1 && hoverBtn_ == tipPendingBtn_) {
                ShowOverlayTooltip(hoverBtn_);
            }
            return 0;
        }
        break;

    case WM_DISPLAYCHANGE:
        if (IsWindowVisible(hwnd_)) {
            UpdateWindowSizeToFit();
            Render();
        }
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_EXITSIZEMOVE: {
        RECT rc{};
        if (GetWindowRect(hwnd_, &rc)) {
            int x = rc.left, y = rc.top;
            int w = rc.right - rc.left, h = rc.bottom - rc.top;
            ClampPositionToMonitor(x, y, w, h);
            if (x != rc.left || y != rc.top) {
                SetWindowPos(hwnd_, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_NOZORDER);
            }
            settings_.overlayPosX = x;
            settings_.overlayPosY = y;
            if (onSettingsChangedByOverlay) onSettingsChangedByOverlay(settings_);
            fullscreenOverrideWnd_ = nullptr;
            CheckFullscreenState();
        }
        return 0;
    }

    case WM_DPICHANGED: {
        DiscardDeviceResources();
        const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
        const UINT newDpi = HIWORD(wParam) ? HIWORD(wParam) : GetDpiForWindow(hwnd_);
        const float scale = static_cast<float>(newDpi) / 96.0f;
        float dipW = 0.0f, dipH = 0.0f;
        ComputeDesiredDipSize(dipW, dipH);
        int w = static_cast<int>(dipW * scale + 0.5f);
        int h = static_cast<int>(dipH * scale + 0.5f);
        int x = suggested ? suggested->left : 0;
        int y = suggested ? suggested->top : 0;
        if (!suggested) {
            RECT rc{};
            GetWindowRect(hwnd_, &rc);
            x = rc.left;
            y = rc.top;
        }
        ClampPositionToMonitor(x, y, w, h);
        SetWindowPos(hwnd_, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_NOZORDER);
        Render();
        return 0;
    }

    case WM_MOUSEWHEEL: {
        if (settings_.ovShowPinned && !items_.empty()) {
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            int maxVis = (settings_.overlayLayout == OverlayLayout::StandardCard) ? kMaxVisibleRows : 5;
            int maxScroll = std::max<int>(0, static_cast<int>(items_.size()) - maxVis);
            scrollOffset_ = std::clamp(scrollOffset_ - (delta > 0 ? 1 : -1), 0, maxScroll);
            Render();
        }
        return 0;
    }

    case WM_SETCURSOR:
        if (!clickThrough_ && LOWORD(lParam) == HTCLIENT) {
            if (resizeEdge_ != ResizeEdge::None) {
                SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
                return TRUE;
            }
            POINT pt{};
            RECT wndRc{};
            if (GetCursorPos(&pt) && GetWindowRect(hwnd_, &wndRc)) {
                float scale = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
                float localDipX = static_cast<float>(pt.x - wndRc.left) / scale;
                float curDipW   = static_cast<float>(wndRc.right - wndRc.left) / scale;
                if (localDipX <= kResizeEdgeDip || localDipX >= curDipW - kResizeEdgeDip) {
                    SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
                    return TRUE;
                }
            }
        }
        break;

    case WM_MOUSEMOVE: {
        if (resizeEdge_ != ResizeEdge::None) {
            POINT pt{};
            if (GetCursorPos(&pt)) {
                float scale = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
                int startW = resizeStartRect_.right - resizeStartRect_.left;
                int dx = pt.x - resizeStartCursorX_;
                int targetPxW = (resizeEdge_ == ResizeEdge::Right) ? (startW + dx) : (startW - dx);
                float targetDipW = static_cast<float>(targetPxW) / scale;
                uint8_t newScale = WidthScaleFromTargetDipWidth(targetDipW);
                if (newScale != settings_.overlayWidthScale) {
                    settings_.overlayWidthScale = newScale;
                    float dipW = 0.0f, dipH = 0.0f;
                    ComputeDesiredDipSize(dipW, dipH);
                    int newPxW = static_cast<int>(dipW * scale + 0.5f);
                    int newPxH = static_cast<int>(dipH * scale + 0.5f);
                    int newX = (resizeEdge_ == ResizeEdge::Left)
                        ? (resizeStartRect_.right - newPxW)
                        : resizeStartRect_.left;
                    int newY = resizeStartRect_.top;
                    ClampPositionToMonitor(newX, newY, newPxW, newPxH);
                    SetWindowPos(hwnd_, HWND_TOPMOST, newX, newY, newPxW, newPxH,
                                 SWP_NOACTIVATE | SWP_NOZORDER);
                    Render();
                }
            }
            return 0;
        }

        TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd_, 0 };
        TrackMouseEvent(&tme);

        float scale = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
        float mx = static_cast<float>(GET_X_LPARAM(lParam)) / scale;
        float my = static_cast<float>(GET_Y_LPARAM(lParam)) / scale;

        auto hit = [&](const D2D1_RECT_F& r) {
            return r.right > r.left && mx >= r.left && mx <= r.right && my >= r.top && my <= r.bottom;
        };

        int newHoverBtn = -1;
        if (hit(rcBtnRecord_)) newHoverBtn = 5;
        else if (hit(rcBtnStyle_)) newHoverBtn = 0;
        else if (hit(rcBtnSettings_)) newHoverBtn = 1;
        else if (hit(rcBtnLock_)) newHoverBtn = 2;
        else if (hit(rcBtnMain_)) newHoverBtn = 3;
        else if (hit(rcBtnClose_)) newHoverBtn = 4;

        int newHoverRm = -1;
        for (size_t i = 0; i < rowRemoveRects_.size(); ++i) {
            if (hit(rowRemoveRects_[i])) {
                newHoverRm = static_cast<int>(i);
                break;
            }
        }

        const bool enterChanged = !mouseInside_;
        const bool btnChanged = (newHoverBtn != hoverBtn_);
        if (enterChanged || btnChanged || newHoverRm != hoverRemoveRow_) {
            mouseInside_ = true;
            hoverBtn_ = newHoverBtn;
            hoverRemoveRow_ = newHoverRm;
            if (btnChanged) {
                HideOverlayTooltip();
                if (hoverBtn_ != -1 && !clickThrough_) {
                    tipPendingBtn_ = hoverBtn_;
                    SetTimer(hwnd_, kTimerOvTooltip, 450, nullptr);
                }
            }
            if (enterChanged &&
                ((settings_.overlayAutoHideHeader && settings_.overlayLayout == OverlayLayout::StandardCard) ||
                 (!clickThrough_ && (settings_.overlayLayout == OverlayLayout::MiniCard ||
                                     settings_.overlayLayout == OverlayLayout::CompactBar)))) {
                UpdateWindowSizeToFit();
            }
            Render();
        }
        return 0;
    }

    case WM_MOUSELEAVE:
        HideOverlayTooltip();
        if (mouseInside_ || hoverBtn_ != -1 || hoverRemoveRow_ != -1) {
            mouseInside_ = false;
            hoverBtn_ = -1;
            hoverRemoveRow_ = -1;
            if ((settings_.overlayAutoHideHeader && settings_.overlayLayout == OverlayLayout::StandardCard) ||
                (!clickThrough_ && (settings_.overlayLayout == OverlayLayout::MiniCard ||
                                    settings_.overlayLayout == OverlayLayout::CompactBar))) {
                UpdateWindowSizeToFit();
            }
            Render();
        }
        return 0;

    case WM_RBUTTONUP: {
        HideOverlayTooltip();
        POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        ClientToScreen(hwnd_, &pt);
        ShowContextMenu(pt.x, pt.y);
        return 0;
    }

    case WM_LBUTTONDOWN: {
        HideOverlayTooltip();
        float scale = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
        float mx = static_cast<float>(GET_X_LPARAM(lParam)) / scale;
        float my = static_cast<float>(GET_Y_LPARAM(lParam)) / scale;

        if (!clickThrough_) {
            RECT wndRc{};
            if (GetWindowRect(hwnd_, &wndRc)) {
                float curDipW = static_cast<float>(wndRc.right - wndRc.left) / scale;
                if (mx <= kResizeEdgeDip || mx >= curDipW - kResizeEdgeDip) {
                    POINT pt{};
                    GetCursorPos(&pt);
                    resizeEdge_ = (mx <= kResizeEdgeDip) ? ResizeEdge::Left : ResizeEdge::Right;
                    resizeStartCursorX_ = pt.x;
                    resizeStartRect_ = wndRc;
                    SetCapture(hwnd_);
                    return 0;
                }
            }
        }

        auto hit = [&](const D2D1_RECT_F& r) {
            return r.right > r.left && mx >= r.left && mx <= r.right && my >= r.top && my <= r.bottom;
        };

        if (hit(rcBtnRecord_)) {
            if (onRequestToggleRecord) onRequestToggleRecord();
            return 0;
        }
        if (hit(rcBtnStyle_)) {
            settings_.overlayStyle = static_cast<OverlayStyle>((static_cast<uint8_t>(settings_.overlayStyle) + 1) % 4);
            settings_.overlayUseCustomBg = false;
            Render();
            if (onSettingsChangedByOverlay) onSettingsChangedByOverlay(settings_);
            return 0;
        }
        if (hit(rcBtnSettings_)) {
            if (onRequestOpenSettings) onRequestOpenSettings();
            return 0;
        }
        if (hit(rcBtnLock_)) {
            SetClickThrough(true);
            return 0;
        }
        if (hit(rcBtnMain_)) {
            if (onRequestShowMain) onRequestShowMain();
            return 0;
        }
        if (hit(rcBtnClose_)) {
            Hide();
            return 0;
        }
        for (size_t i = 0; i < rowRemoveRects_.size() && i < items_.size(); ++i) {
            if (hit(rowRemoveRects_[i])) {
                std::wstring key = items_[i].groupKey;
                if (onRequestRemoveWatch) onRequestRemoveWatch(key);
                return 0;
            }
        }

        ReleaseCapture();
        SendMessageW(hwnd_, WM_NCLBUTTONDOWN, HTCAPTION, 0);
        return 0;
    }

    case WM_LBUTTONUP:
    case WM_CAPTURECHANGED:
        if (resizeEdge_ != ResizeEdge::None) {
            resizeEdge_ = ResizeEdge::None;
            if (msg == WM_LBUTTONUP && GetCapture() == hwnd_) {
                ReleaseCapture();
            }
            RECT rc{};
            if (GetWindowRect(hwnd_, &rc)) {
                settings_.overlayPosX = rc.left;
                settings_.overlayPosY = rc.top;
            }
            if (onSettingsChangedByOverlay) onSettingsChangedByOverlay(settings_);
            return 0;
        }
        break;

    case WM_LBUTTONDBLCLK:
        if (onRequestShowMain) onRequestShowMain();
        return 0;
    }

    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}
