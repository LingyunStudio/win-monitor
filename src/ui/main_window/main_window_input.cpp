#include "main_window_internal.h"
#include <psapi.h>
#include <windowsx.h>

using namespace MwInternal;

LRESULT CALLBACK MainWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    MainWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        const auto* cs = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        self = static_cast<MainWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->HandleMessage(msg, wParam, lParam) : DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT MainWindow::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    auto clientToDip = [&](LPARAM lp, float& outX, float& outY) {
        float scale = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
        outX = static_cast<float>(GET_X_LPARAM(lp)) / scale;
        outY = static_cast<float>(GET_Y_LPARAM(lp)) / scale;
    };

    auto hitRowAtDipY = [&](float my) -> int {
        if (my < rcTableBody_.top || my > rcTableBody_.bottom) return -1;
        const float gH = GroupRowH();
        const float cH = ChildRowH();
        const float sH = SecRowH();
        float y = rcTableBody_.top - scrollY_;
        if (activeTab_ == MainTab::Processes) {
            for (size_t i = 0; i < flatRows_.size(); ++i) {
                float rh = (flatRows_[i].isGroupHeader || flatRows_[i].isFlatDetail) ? gH : cH;
                if (my >= y && my < y + rh) return static_cast<int>(i);
                y += rh;
                if (y > rcTableBody_.bottom) break;
            }
        } else if (activeTab_ == MainTab::Network) {
            for (size_t i = 0; i < filteredConnIndices_.size(); ++i) {
                if (my >= y && my < y + sH) return static_cast<int>(i);
                y += sH;
                if (y > rcTableBody_.bottom) break;
            }
        } else if (activeTab_ == MainTab::Services) {
            for (size_t i = 0; i < filteredServiceIndices_.size(); ++i) {
                if (my >= y && my < y + sH) return static_cast<int>(i);
                y += sH;
                if (y > rcTableBody_.bottom) break;
            }
        } else if (activeTab_ == MainTab::Startup) {
            for (size_t i = 0; i < filteredStartupIndices_.size(); ++i) {
                if (my >= y && my < y + sH) return static_cast<int>(i);
                y += sH;
                if (y > rcTableBody_.bottom) break;
            }
        }
        return -1;
    };

    if (msg == TaskbarCreatedMessage()) {
        RecreateTrayIconAfterExplorerRestart();
        return 0;
    }
    if (msg == RestoreMainMessage()) {
        RestoreFromTray();
        return 0;
    }

    switch (msg) {
    case WM_ERASEBKGND:
        return 1;

    case WM_GETMINMAXINFO: {
        auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
        float scale = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
        mmi->ptMinTrackSize.x = static_cast<LONG>(880.0f * scale);
        mmi->ptMinTrackSize.y = static_cast<LONG>(540.0f * scale);
        return 0;
    }

    case WM_SIZE:
        if (wParam == SIZE_MINIMIZED) {
            DiscardDeviceResources(true);
            return 0;
        }
        if ((wParam == SIZE_RESTORED || wParam == SIZE_MAXIMIZED) &&
            IsWindowVisible(hwnd_) && rawProcs_.empty() && activeTab_ == MainTab::Processes) {
            RefreshTelemetry(true);
        }
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;

    case WM_DPICHANGED: {
        DiscardDeviceResources(false);
        const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
        if (suggested) {
            SetWindowPos(hwnd_, nullptr,
                         suggested->left, suggested->top,
                         suggested->right - suggested->left,
                         suggested->bottom - suggested->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
        }
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    }

    case WM_DISPLAYCHANGE: {
        if (IsWindowVisible(hwnd_) && !IsIconic(hwnd_) && !IsZoomed(hwnd_)) {
            RECT rc{};
            if (GetWindowRect(hwnd_, &rc)) {
                int w = rc.right - rc.left;
                int h = rc.bottom - rc.top;
                HMONITOR hMon = MonitorFromRect(&rc, MONITOR_DEFAULTTONEAREST);
                MONITORINFO mi{};
                mi.cbSize = sizeof(mi);
                if (hMon && GetMonitorInfoW(hMon, &mi)) {
                    const RECT& area = mi.rcWork;
                    int nx = std::clamp<int>(rc.left, area.left, std::max<int>(area.left, area.right - w));
                    int ny = std::clamp<int>(rc.top, area.top, std::max<int>(area.top, area.bottom - h));
                    if (nx != rc.left || ny != rc.top) {
                        SetWindowPos(hwnd_, nullptr, nx, ny, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
                    }
                }
            }
        }
        return 0;
    }

    case WM_EXITSIZEMOVE:
        SaveMainWindowPlacement();
        SaveAppSettings(settings_);
        return 0;

    case WM_TIMER:
        if (wParam == kTimerRefresh && (settings_.refreshIntervalMs > 0 || recorder_.IsRecording())) {
            ULONGLONG now = GetTickCount64();
            if (releasesCopiedTick_ != 0 && (now - releasesCopiedTick_) >= 2200) {
                releasesCopiedTick_ = 0;
            }
            if (resetConfirmTick_ != 0 && (now - resetConfirmTick_) >= 3000) {
                resetConfirmTick_ = 0;
            }
            if (clearPinsConfirmTick_ != 0 && (now - clearPinsConfirmTick_) >= 3000) {
                clearPinsConfirmTick_ = 0;
            }
            if (recToastTick_ != 0 && (now - recToastTick_) >= 3200) {
                recToastTick_ = 0;
                recToastText_.clear();
            }
            RefreshTelemetry();
        } else if (wParam == kTimerCaret) {
            if (searchFocused_) {
                caretVisible_ = !caretVisible_;
                InvalidateSearchBox();
            } else {
                KillTimer(hwnd_, kTimerCaret);
            }
        } else if (wParam == kTimerAutoUpdate) {
            KillTimer(hwnd_, kTimerAutoUpdate);
            if (settings_.autoCheckUpdates) {
                updater_.CheckForUpdatesAsync(true);
            }
        } else if (wParam == kTimerTooltip) {
            KillTimer(hwnd_, kTimerTooltip);
            if (!tooltipPendingText_.empty()) {
                tooltipVisible_ = true;
                tooltipVisibleText_ = tooltipPendingText_;
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
        } else if (wParam == kTimerTrayTip) {
            const ULONGLONG now = GetTickCount64();
            if (!trayAdded_ || !IsCursorOverTrayIcon()) {
                HideTrayPopup();
            } else if (trayPopupOpenPending_) {
                POINT curPt{};
                if (GetCursorPos(&curPt)) {
                    if (hasTrayHoverCursorPos_ &&
                        (std::abs(curPt.x - trayHoverCursorPos_.x) > 3 ||
                         std::abs(curPt.y - trayHoverCursorPos_.y) > 3)) {
                        trayHoverCursorPos_  = curPt;
                        trayHoverStillSince_ = now;
                        return 0;
                    }
                    trayHoverCursorPos_    = curPt;
                    hasTrayHoverCursorPos_ = true;
                }
                UINT sysHoverMs = 600;
                SystemParametersInfoW(SPI_GETMOUSEHOVERTIME, 0, &sysHoverMs, 0);
                const ULONGLONG dwellMs = std::clamp<UINT>(sysHoverMs, 600u, 1000u);
                const ULONGLONG stillElapsed = (trayHoverStillSince_ != 0 && now >= trayHoverStillSince_)
                    ? (now - trayHoverStillSince_)
                    : 0;
                // Warm up baseline silently halfway through dwell so CPU/Net deltas are live on frame 1
                if (stillElapsed >= 250 && (now - lastSysSampleTick_) > 1200) {
                    collector_.CollectSystemOnly(sysSnap_);
                    lastSysSampleTick_ = now;
                }
                if (stillElapsed >= dwellMs) {
                    if ((now - lastSysSampleTick_) > 150) {
                        collector_.CollectSystemOnly(sysSnap_);
                        lastSysSampleTick_ = now;
                    }
                    ShowTrayPopup();
                }
            } else if (trayPopup_.IsVisible()) {
                if ((now - trayPopupLastRefreshTick_) >= 950) {
                    if ((now - lastSysSampleTick_) >= 900) {
                        collector_.CollectSystemOnly(sysSnap_);
                        lastSysSampleTick_ = now;
                    }
                    trayPopup_.UpdateIfVisible(theme_, BuildTrayPopupData());
                    trayPopupLastRefreshTick_ = now;
                }
            } else {
                HideTrayPopup();
            }
        } else if (wParam == kTimerRestoreWarmup) {
            KillTimer(hwnd_, kTimerRestoreWarmup);
            if (IsWindowVisible(hwnd_) && !IsIconic(hwnd_)) {
                RefreshTelemetry();
            }
        } else if (wParam == kTimerUiFeedback) {
            const ULONGLONG now = GetTickCount64();
            bool anyRemaining = false;
            bool changed = false;
            if (releasesCopiedTick_ != 0) {
                if ((now - releasesCopiedTick_) >= 2200) { releasesCopiedTick_ = 0; changed = true; }
                else anyRemaining = true;
            }
            if (resetConfirmTick_ != 0) {
                if ((now - resetConfirmTick_) >= 3000) { resetConfirmTick_ = 0; changed = true; }
                else anyRemaining = true;
            }
            if (clearPinsConfirmTick_ != 0) {
                if ((now - clearPinsConfirmTick_) >= 3000) { clearPinsConfirmTick_ = 0; changed = true; }
                else anyRemaining = true;
            }
            if (recToastTick_ != 0) {
                if ((now - recToastTick_) >= 3200) { recToastTick_ = 0; recToastText_.clear(); changed = true; }
                else anyRemaining = true;
            }
            if (!anyRemaining) KillTimer(hwnd_, kTimerUiFeedback);
            if (changed && IsWindowVisible(hwnd_)) InvalidateRect(hwnd_, nullptr, FALSE);
        } else if (wParam == kTimerTrayRetry) {
            if (!trayAdded_) EnsureTrayIcon();
            if (trayAdded_ || trayRetryCount_ >= 5) {
                KillTimer(hwnd_, kTimerTrayRetry);
                trayRetryCount_ = 0;
            } else {
                ++trayRetryCount_;
            }
        }
        return 0;

    case kWmUpdateNotify: {
        updater_.ReapFinishedWorker();
        const UpdateStatus ust = updater_.GetStatus();
        if (releaseNotesDlg_.IsOpen()) {
            releaseNotesDlg_.UpdateStatusAndRedraw(ust);
        }
        if (hwnd_ && IsWindowVisible(hwnd_)) {
            InvalidateRect(hwnd_, nullptr, FALSE);
            if (ust.phase == UpdatePhase::UpToDate || ust.phase == UpdatePhase::Failed) {
                OptimizeProcessHeaps();
                EmptyWorkingSet(GetCurrentProcess());
            }
        } else {
            if (ust.phase != UpdatePhase::Checking && ust.phase != UpdatePhase::Downloading) {
                trayTrimPending_ = true;
                OptimizeProcessHeaps();
                EmptyWorkingSet(GetCurrentProcess());
            }
        }
        return 0;
    }

    case kWmUpdateExit:
        DestroyWindow(hwnd_);
        return 0;

    case kWmAsyncRestartDone: {
        const bool ok = (wParam != 0);
        const int kind = static_cast<int>(lParam); // 1 = Explorer, 2 = Service
        if (IsWindowVisible(hwnd_) && !IsIconic(hwnd_)) {
            RefreshTelemetry();
            if (activeTab_ == MainTab::Services) RefreshServicesData();
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        if (!ok) {
            if (kind == 1) {
                MessageBoxW(hwnd_, I18n::Tr(I18n::S::MsgRestartExplorerFail),
                            I18n::Tr(I18n::S::MsgRestartFailTitle), MB_ICONINFORMATION);
            } else if (kind == 2) {
                MessageBoxW(hwnd_, I18n::Tr(I18n::S::MsgSvcRestartFail),
                            I18n::Tr(I18n::S::MsgSvcTitle), MB_ICONINFORMATION);
            }
        }
        return 0;
    }

    case WM_KILLFOCUS:
        KillTimer(hwnd_, kTimerCaret);
        pressedBtnId_ = -1;
        if (searchFocused_) {
            caretVisible_ = false;
            InvalidateSearchBox();
        }
        return 0;

    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT) {
            if (draggingSidebarSplitter_ || draggingColDivider_ >= 0 ||
                hoveredSidebarSplitter_ || hoveredColDivider_ >= 0) {
                SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
                return TRUE;
            }
            POINT pt{};
            GetCursorPos(&pt);
            ScreenToClient(hwnd_, &pt);
            float scale = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
            float mx = static_cast<float>(pt.x) / scale;
            float my = static_cast<float>(pt.y) / scale;
            if (draggingSearchSel_ ||
                (HitRect(rcSearchBox_, mx, my) && !(!searchText_.empty() && HitRect(rcSearchClear_, mx, my)))) {
                SetCursor(LoadCursorW(nullptr, IDC_IBEAM));
                return TRUE;
            }
            if (hoveredBtnId_ != -1 || hoveredCard_ != -1 || hoveredColHdr_ != -1 || hoveredStartupPill_ ||
                (!settingsOpen_ && activeTab_ == MainTab::Performance && (perfHoveredRailIdx_ >= 0 || perfHoveredModeBtn_ >= 0))) {
                SetCursor(LoadCursorW(nullptr, IDC_HAND));
                return TRUE;
            }
            if (!settingsOpen_ && activeTab_ == MainTab::Recorder) {
                if (recHoveredHitIdx_ >= 0) {
                    SetCursor(LoadCursorW(nullptr, IDC_HAND));
                    return TRUE;
                }
                if (recHoverSampleIdx_ >= 0) {
                    SetCursor(LoadCursorW(nullptr, IDC_CROSS));
                    return TRUE;
                }
            }
            if (settingsOpen_) {
                if (HitRect(rcOpacitySlider_, mx, my) || HitRect(rcWidthSlider_, mx, my) ||
                    HitRect(rcCornerSlider_, mx, my) || HitRect(rcFontScaleSlider_, mx, my) ||
                    HitRect(rcSettingsScrollThumb_, mx, my) || HitRect(rcSettingsScrollTrack_, mx, my)) {
                    SetCursor(LoadCursorW(nullptr, IDC_HAND));
                    return TRUE;
                }
                for (const auto& item : settingsHits_) {
                    if (HitRect(item.rect, mx, my)) {
                        SetCursor(LoadCursorW(nullptr, IDC_HAND));
                        return TRUE;
                    }
                }
            }
        }
        break;

    case WM_HOTKEY:
        if (wParam == kHotkeyOverlay) {
            ToggleOverlayWithFreshData();
        } else if (wParam == kHotkeyUnlock) {
            overlay_.SetClickThrough(false);
        }
        return 0;

    case kWmTrayIcon: {
        const UINT ev = trayVersion4_ ? LOWORD(lParam) : static_cast<UINT>(lParam);
        if (ev == WM_MOUSEMOVE || ev == NIN_POPUPOPEN) {
            const ULONGLONG now = GetTickCount64();
            POINT curPt{};
            const bool gotPt = (GetCursorPos(&curPt) != FALSE);
            const bool moved = gotPt && hasTrayHoverCursorPos_ &&
                               (std::abs(curPt.x - trayHoverCursorPos_.x) > 3 ||
                                std::abs(curPt.y - trayHoverCursorPos_.y) > 3);
            trayHoverTick_ = now;
            if (gotPt) {
                trayHoverCursorPos_    = curPt;
                hasTrayHoverCursorPos_ = true;
            }
            if (trayAdded_ && !trayPopup_.IsVisible()) {
                // Never pop up immediately on WM_MOUSEMOVE or Win11's eager NIN_POPUPOPEN:
                // require the cursor to stay stationary inside the tray icon for >= 600ms.
                if (!trayPopupOpenPending_) {
                    trayPopupOpenPending_ = true;
                    trayHoverStillSince_  = now;
                    trayTipTimerActive_   = true;
                    SetTimer(hwnd_, kTimerTrayTip, 100, nullptr);
                } else if (moved) {
                    trayHoverStillSince_ = now;
                }
            }
        } else if (ev == NIN_POPUPCLOSE || ev == WM_LBUTTONDOWN || ev == WM_RBUTTONDOWN) {
            HideTrayPopup();
        } else if (trayVersion4_ ? (ev == NIN_SELECT || ev == NIN_KEYSELECT)
                                 : (ev == WM_LBUTTONUP || ev == WM_LBUTTONDBLCLK)) {
            HideTrayPopup();
            RestoreFromTray();
        } else if (trayVersion4_ ? (ev == WM_CONTEXTMENU) : (ev == WM_RBUTTONUP)) {
            HideTrayPopup();
            ShowTrayContextMenu();
        }
        return 0;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC paintDc = BeginPaint(hwnd_, &ps);
        Render(paintDc);
        EndPaint(hwnd_, &ps);
        return 0;
    }

    case WM_MOUSEWHEEL: {
        int delta = GET_WHEEL_DELTA_WPARAM(wParam);
        if (settingsOpen_) {
            settingsScrollY_ = std::clamp(settingsScrollY_ - (static_cast<float>(delta) / 120.0f) * 48.0f,
                                          0.0f, settingsMaxScrollY_);
            hoveredSettingsHitIdx_ = -1;
            hoveredOpacitySlider_ = false;
            hoveredWidthSlider_ = false;
            hoveredCornerSlider_ = false;
            hoveredFontScaleSlider_ = false;
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        if (activeTab_ == MainTab::Recorder) {
            POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            ScreenToClient(hwnd_, &pt);
            float scale = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
            HandleRecorderMouseWheel(delta, static_cast<float>(pt.x) / scale, static_cast<float>(pt.y) / scale);
            return 0;
        }
        if (activeTab_ == MainTab::Performance) {
            POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            ScreenToClient(hwnd_, &pt);
            float scale = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
            HandlePerformanceMouseWheel(delta, static_cast<float>(pt.x) / scale, static_cast<float>(pt.y) / scale);
            return 0;
        }
        if (activeTab_ != MainTab::Performance) {
            scrollY_ -= (static_cast<float>(delta) / 120.0f) * (GroupRowH() * 3.0f);
            ClampScrollOffset();
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return 0;
    }

    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd_, 0 };
        TrackMouseEvent(&tme);

        float mx = 0.0f, my = 0.0f;
        clientToDip(lParam, mx, my);

        if (draggingSidebarSplitter_) {
            const float rawW = sidebarDragStartW_ + (mx - sidebarDragStartMouseX_);
            const float minExp = I18n::ActiveLangIndex() >= 2 ? 152.0f : 142.0f;
            const float maxSb  = std::min(240.0f, lastClientW_ - 720.0f);
            const uint16_t nextW = (rawW < 86.0f || maxSb < minExp)
                ? 56u
                : static_cast<uint16_t>(std::clamp(std::round(rawW), minExp, maxSb));
            if (nextW >= static_cast<uint16_t>(minExp)) {
                sidebarLastExpandedW_ = static_cast<float>(nextW);
            }
            if (nextW != settings_.sidebarWidthDip) {
                settings_.sidebarWidthDip = nextW;
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }
        if (draggingColDivider_ >= 0) {
            UpdateColumnDividerDrag(mx);
            return 0;
        }

        if (draggingSearchSel_) {
            size_t newIdx = HitTestSearchTextIndex(mx);
            if (newIdx != searchCaret_) {
                searchCaret_ = newIdx;
                EnsureSearchCaretVisible();
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }
        if (draggingOpacitySlider_) {
            UpdateOpacityFromMouseX(mx);
            return 0;
        }
        if (draggingWidthSlider_) {
            UpdateWidthScaleFromMouseX(mx);
            return 0;
        }
        if (draggingCornerSlider_) {
            UpdateCornerRadiusFromMouseX(mx);
            return 0;
        }
        if (draggingFontScaleSlider_) {
            UpdateFontScaleFromMouseX(mx);
            return 0;
        }
        if (draggingSettingsScrollbar_) {
            float trackH = rcSettingsScrollTrack_.bottom - rcSettingsScrollTrack_.top;
            float thumbH = rcSettingsScrollThumb_.bottom - rcSettingsScrollThumb_.top;
            if (trackH > thumbH && settingsMaxScrollY_ > 0.0f) {
                float dy = my - settingsScrollDragStartMouseY_;
                settingsScrollY_ = std::clamp(
                    settingsScrollDragStartY_ + (dy / (trackH - thumbH)) * settingsMaxScrollY_,
                    0.0f, settingsMaxScrollY_);
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }
        if (settingsOpen_) {
            bool newSbSplit = HitRect(rcSidebarSplitter_, mx, my);
            int newBtn = -1;
            if (!newSbSplit) {
                if (HitRect(rcBtnSidebarToggle_, mx, my)) newBtn = 28;
                else if (HitRect(rcTabProc_, mx, my)) newBtn = 1;
                else if (HitRect(rcTabPerf_, mx, my)) newBtn = 2;
                else if (HitRect(rcTabNet_, mx, my)) newBtn = 29;
                else if (HitRect(rcTabSvc_, mx, my)) newBtn = 11;
                else if (HitRect(rcTabStartup_, mx, my)) newBtn = 12;
                else if (HitRect(rcTabRecorder_, mx, my)) newBtn = 27;
                else if (HitRect(rcBtnSettings_, mx, my)) newBtn = 10;
                else if (HitRect(rcBtnTheme_, mx, my)) newBtn = 7;
                else if (HitRect(rcBtnUpdateBadge_, mx, my)) newBtn = 17;
                else if (HitRect(rcSettingsCats_[0], mx, my)) newBtn = 20;
                else if (HitRect(rcSettingsCats_[1], mx, my)) newBtn = 21;
                else if (HitRect(rcSettingsCats_[2], mx, my)) newBtn = 22;
                else if (HitRect(rcSettingsCats_[3], mx, my)) newBtn = 23;
                else if (HitRect(rcSettingsReset_, mx, my)) newBtn = 24;
                else if (HitRect(rcSettingsClose_, mx, my)) newBtn = 25;
            }

            int newSetHit = -1;
            if (!newSbSplit) {
                for (size_t i = 0; i < settingsHits_.size(); ++i) {
                    if (HitRect(settingsHits_[i].rect, mx, my)) {
                        newSetHit = static_cast<int>(i);
                        break;
                    }
                }
            }
            bool newHovOp = !newSbSplit && HitRect(rcOpacitySlider_, mx, my);
            bool newHovWd = !newSbSplit && HitRect(rcWidthSlider_, mx, my);
            bool newHovCr = !newSbSplit && HitRect(rcCornerSlider_, mx, my);
            bool newHovFs = !newSbSplit && HitRect(rcFontScaleSlider_, mx, my);

            if (newBtn != hoveredBtnId_ || newSetHit != hoveredSettingsHitIdx_ ||
                newHovOp != hoveredOpacitySlider_ || newHovWd != hoveredWidthSlider_ ||
                newHovCr != hoveredCornerSlider_ || newHovFs != hoveredFontScaleSlider_ ||
                newSbSplit != hoveredSidebarSplitter_ || hoveredColDivider_ != -1) {
                hoveredBtnId_ = newBtn;
                hoveredSettingsHitIdx_ = newSetHit;
                hoveredOpacitySlider_ = newHovOp;
                hoveredWidthSlider_ = newHovWd;
                hoveredCornerSlider_ = newHovCr;
                hoveredFontScaleSlider_ = newHovFs;
                hoveredSidebarSplitter_ = newSbSplit;
                hoveredColDivider_ = -1;
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            UpdateHoverTooltipState(mx, my);
            return 0;
        }

        if (draggingScrollbar_) {
            float trackH = rcScrollTrack_.bottom - rcScrollTrack_.top;
            float thumbH = rcScrollThumb_.bottom - rcScrollThumb_.top;
            if (trackH > thumbH && maxScrollY_ > 0.0f) {
                float dy = my - scrollbarDragStartMouseY_;
                scrollY_ = scrollbarDragStartScrollY_ + (dy / (trackH - thumbH)) * maxScrollY_;
                ClampScrollOffset();
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }

        const bool newSbSplit = HitRect(rcSidebarSplitter_, mx, my);
        const int newColDiv = newSbSplit ? -1 : HitTestColumnDivider(mx, my);

        int newCard = -1;
        if (!newSbSplit && newColDiv == -1 && activeTab_ != MainTab::Recorder) {
            for (int i = 0; i < 4; ++i) {
                if (HitRect(rcCards_[i], mx, my)) { newCard = i; break; }
            }
        }

        int newBtn = -1;
        if (!newSbSplit && newColDiv == -1) {
            if (HitRect(rcBtnSidebarToggle_, mx, my)) newBtn = 28;
            else if (HitRect(rcTabProc_, mx, my)) newBtn = 1;
            else if (HitRect(rcTabPerf_, mx, my)) newBtn = 2;
            else if (HitRect(rcTabNet_, mx, my)) newBtn = 29;
            else if (HitRect(rcTabSvc_, mx, my)) newBtn = 11;
            else if (HitRect(rcTabStartup_, mx, my)) newBtn = 12;
            else if (HitRect(rcTabRecorder_, mx, my)) newBtn = 27;
            else if (!searchText_.empty() && HitRect(rcSearchClear_, mx, my)) newBtn = 16;
            else if (HitRect(rcBtnOnlyWatched_, mx, my)) newBtn = 3;
            else if (HitRect(rcBtnOverlay_, mx, my)) newBtn = 4;
            else if (activeTab_ == MainTab::Processes && HitRect(rcBtnViewMode_, mx, my)) newBtn = 13;
            else if (HitRect(rcBtnRefreshRate_, mx, my)) newBtn = 6;
            else if (HitRect(rcBtnTheme_, mx, my)) newBtn = 7;
            else if (HitRect(rcBtnSettings_, mx, my)) newBtn = 10;
            else if (HitRect(rcBtnRestart_, mx, my)) newBtn = 19;
            else if (HitRect(rcBtnKill_, mx, my)) newBtn = 8;
            else if (HitRect(rcBtnSecAction_, mx, my)) newBtn = 18;
            else if (HitRect(rcBtnOpenLoc_, mx, my)) newBtn = 14;
            else if (HitRect(rcBtnInspect_, mx, my)) newBtn = 36;
            else if (HitRect(rcBtnLocateProc_, mx, my)) newBtn = 35;
            else if (HitRect(rcBtnRecordRow_, mx, my)) newBtn = 26;
            else if (HitRect(rcBtnRunTask_, mx, my)) newBtn = 15;
            else if (HitRect(rcBtnUpdateBadge_, mx, my)) newBtn = 17;
            else if (HitRect(rcBtnUnlockOverlay_, mx, my)) newBtn = 9;
            else if (activeTab_ == MainTab::Network) {
                for (int f = 0; f < 5; ++f) {
                    if (HitRect(rcNetFilterPills_[static_cast<size_t>(f)], mx, my)) {
                        newBtn = 30 + f;
                        break;
                    }
                }
            }
        }

        if (activeTab_ == MainTab::Performance) {
            if (!newSbSplit && newColDiv == -1) {
                HandlePerformanceMouseMove(mx, my);
            }
        } else {
            perfHoveredRailIdx_ = -1;
            perfHoveredModeBtn_ = -1;
        }

        if (activeTab_ == MainTab::Recorder) {
            if (!newSbSplit && newColDiv == -1) {
                HandleRecorderMouseMove(mx, my);
            }
            if (newBtn != hoveredBtnId_ || hoveredCard_ != -1 || hoveredRow_ != -1 || hoveredColHdr_ != -1 ||
                newSbSplit != hoveredSidebarSplitter_ || newColDiv != hoveredColDivider_) {
                hoveredBtnId_ = newBtn;
                hoveredCard_ = -1;
                hoveredRow_ = -1;
                hoveredColHdr_ = -1;
                hoveredStartupPill_ = false;
                hoveredSidebarSplitter_ = newSbSplit;
                hoveredColDivider_ = newColDiv;
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            UpdateHoverTooltipState(mx, my);
            return 0;
        }

        int newColHdr = -1;
        if (!newSbSplit && newColDiv == -1 && newBtn == -1 && activeTab_ != MainTab::Performance && HitRect(rcTableHeader_, mx, my)) {
            if (activeTab_ == MainTab::Processes) {
                if (mx >= cols_.nameLeft && mx < cols_.nameRight) newColHdr = 0;
                else if (mx >= cols_.pidLeft && mx < cols_.pidRight) newColHdr = 1;
                else if (mx >= cols_.cpuLeft && mx < cols_.cpuRight) newColHdr = 2;
                else if (mx >= cols_.memLeft && mx < cols_.memRight) newColHdr = 3;
                else if (mx >= cols_.diskLeft && mx < cols_.diskRight) newColHdr = 4;
                else if (mx >= cols_.extraLeft && mx <= cols_.extraRight) newColHdr = 5;
            } else if (activeTab_ == MainTab::Network) {
                if (mx >= netCols_.c0L && mx < netCols_.c0R) newColHdr = 0;
                else if (mx >= netCols_.c1L && mx < netCols_.c1R) newColHdr = 1;
                else if (mx >= netCols_.c2L && mx < netCols_.c2R) newColHdr = 2;
                else if (mx >= netCols_.c3L && mx < netCols_.c3R) newColHdr = 3;
                else if (mx >= netCols_.c4L && mx < netCols_.c4R) newColHdr = 4;
                else if (mx >= netCols_.c5L && mx <= netCols_.c5R) newColHdr = 5;
            } else if (activeTab_ == MainTab::Services) {
                if (mx >= svcCols_.c0L && mx < svcCols_.c0R) newColHdr = 0;
                else if (mx >= svcCols_.c1L && mx < svcCols_.c1R) newColHdr = 1;
                else if (mx >= svcCols_.c2L && mx < svcCols_.c2R) newColHdr = 2;
                else if (mx >= svcCols_.c3L && mx <= svcCols_.c3R) newColHdr = 3;
            } else if (activeTab_ == MainTab::Startup) {
                if (mx >= stCols_.c0L && mx < stCols_.c0R) newColHdr = 0;
                else if (mx >= stCols_.c1L && mx < stCols_.c1R) newColHdr = 1;
                else if (mx >= stCols_.c2L && mx < stCols_.c2R) newColHdr = 2;
                else if (mx >= stCols_.c3L && mx <= stCols_.c3R) newColHdr = 3;
            }
        }

        int newRow = (!newSbSplit && newColDiv == -1 && activeTab_ != MainTab::Performance && HitRect(rcTableBody_, mx, my))
            ? hitRowAtDipY(my) : -1;
        bool newStartupPill = (activeTab_ == MainTab::Startup && newRow >= 0 && mx >= stCols_.c3L);

        if (newCard != hoveredCard_ || newBtn != hoveredBtnId_ || newRow != hoveredRow_ ||
            newColHdr != hoveredColHdr_ || newStartupPill != hoveredStartupPill_ ||
            newSbSplit != hoveredSidebarSplitter_ || newColDiv != hoveredColDivider_) {
            hoveredCard_ = newCard;
            hoveredBtnId_ = newBtn;
            hoveredRow_ = newRow;
            hoveredColHdr_ = newColHdr;
            hoveredStartupPill_ = newStartupPill;
            hoveredSidebarSplitter_ = newSbSplit;
            hoveredColDivider_ = newColDiv;
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        UpdateHoverTooltipState(mx, my);
        return 0;
    }

    case WM_MOUSELEAVE:
        KillTimer(hwnd_, kTimerTooltip);
        tooltipPendingText_.clear();
        if (hoveredCard_ != -1 || hoveredBtnId_ != -1 || hoveredRow_ != -1 ||
            hoveredColHdr_ != -1 || hoveredStartupPill_ || pressedBtnId_ != -1 ||
            hoveredSettingsHitIdx_ != -1 || hoveredOpacitySlider_ || hoveredWidthSlider_ ||
            hoveredCornerSlider_ || hoveredFontScaleSlider_ || tooltipVisible_ ||
            recHoveredHitIdx_ != -1 || recHoverSampleIdx_ != -1 ||
            perfHoveredRailIdx_ != -1 || perfHoveredModeBtn_ != -1 ||
            hoveredSidebarSplitter_ || hoveredColDivider_ != -1) {
            hoveredCard_ = -1;
            hoveredBtnId_ = -1;
            pressedBtnId_ = -1;
            hoveredRow_ = -1;
            hoveredColHdr_ = -1;
            hoveredStartupPill_ = false;
            hoveredSidebarSplitter_ = false;
            hoveredColDivider_ = -1;
            hoveredSettingsHitIdx_ = -1;
            hoveredOpacitySlider_ = false;
            hoveredWidthSlider_ = false;
            hoveredCornerSlider_ = false;
            hoveredFontScaleSlider_ = false;
            recHoveredHitIdx_ = -1;
            recHoverSampleIdx_ = -1;
            recHoverChartKind_ = -1;
            perfHoveredRailIdx_ = -1;
            perfHoveredModeBtn_ = -1;
            tooltipVisible_ = false;
            tooltipVisibleText_.clear();
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return 0;

    case WM_LBUTTONDOWN: {
        SetFocus(hwnd_);
        KillTimer(hwnd_, kTimerTooltip);
        if (tooltipVisible_) {
            tooltipVisible_ = false;
            tooltipVisibleText_.clear();
        }
        pressedBtnId_ = hoveredBtnId_;
        float mx = 0.0f, my = 0.0f;
        clientToDip(lParam, mx, my);

        if (HitRect(rcSidebarSplitter_, mx, my)) {
            draggingSidebarSplitter_ = true;
            sidebarDragStartMouseX_ = mx;
            sidebarDragStartW_ = ResolveEffectiveSidebarWidth(lastClientW_);
            SetCapture(hwnd_);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        if (settingsOpen_) {
            if (HandleSettingsMouseDown(mx, my)) return 0;
        } else {
            int hitDiv = HitTestColumnDivider(mx, my);
            if (hitDiv >= 0) {
                BeginColumnDividerDrag(hitDiv, mx);
                SetCapture(hwnd_);
                InvalidateRect(hwnd_, nullptr, FALSE);
                return 0;
            }
        }

        if (!searchText_.empty() && HitRect(rcSearchClear_, mx, my)) {
            searchText_.clear();
            searchCaret_ = 0;
            searchSelAnchor_ = 0;
            searchScrollX_ = 0.0f;
            RebuildRowsOnly();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        bool wasSearchFocused = searchFocused_;
        searchFocused_ = HitRect(rcSearchBox_, mx, my);
        if (searchFocused_) {
            if (activeTab_ == MainTab::Recorder && !recorder_.IsActive()) {
                recPickerOpen_ = true;
                recPickerScrollY_ = 0.0f;
            }
            size_t hitIdx = HitTestSearchTextIndex(mx);
            bool shiftDown = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            searchCaret_ = hitIdx;
            if (!shiftDown) {
                searchSelAnchor_ = hitIdx;
            }
            draggingSearchSel_ = true;
            SetCapture(hwnd_);
            EnsureSearchCaretVisible();
            ResetCaretBlink();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        if (wasSearchFocused) {
            KillTimer(hwnd_, kTimerCaret);
            ClearSearchSelectionToCaret();
            InvalidateRect(hwnd_, nullptr, FALSE);
        }

        if (HitRect(rcBtnSidebarToggle_, mx, my)) { pressedBtnId_ = -1; ToggleSidebarCollapsed(); return 0; }
        if (HitRect(rcTabProc_, mx, my))     { CloseSettingsPage(); SwitchTab(MainTab::Processes); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
        if (HitRect(rcTabPerf_, mx, my))     { CloseSettingsPage(); SwitchTab(MainTab::Performance); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
        if (HitRect(rcTabNet_, mx, my))      { CloseSettingsPage(); SwitchTab(MainTab::Network); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
        if (HitRect(rcTabSvc_, mx, my))      { CloseSettingsPage(); SwitchTab(MainTab::Services); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
        if (HitRect(rcTabStartup_, mx, my))  { CloseSettingsPage(); SwitchTab(MainTab::Startup); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
        if (HitRect(rcTabRecorder_, mx, my)) { CloseSettingsPage(); SwitchTab(MainTab::Recorder); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }

        if (HitRect(rcBtnOnlyWatched_, mx, my)) {
            CloseSettingsPage();
            onlyWatchedFilter_ = !onlyWatchedFilter_;
            SwitchTab(MainTab::Processes);
            scrollY_ = 0.0f;
            RebuildRowsOnly();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        if (HitRect(rcBtnOverlay_, mx, my)) {
            ToggleOverlayWithFreshData();
            return 0;
        }
        if (HitRect(rcBtnUnlockOverlay_, mx, my)) {
            overlay_.SetClickThrough(false);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        if (HitRect(rcBtnRefreshRate_, mx, my)) { CycleRefreshRate(); return 0; }
        if (HitRect(rcBtnSettings_, mx, my)) {
            if (settingsOpen_) {
                CloseSettingsPage();
            } else {
                OpenSettingsPage(-1, false);
            }
            return 0;
        }
        if (HitRect(rcBtnTheme_, mx, my))    { pressedBtnId_ = -1; ToggleTheme(); return 0; }
        if (HitRect(rcBtnRestart_, mx, my))  { pressedBtnId_ = -1; RestartSelectedExplorer(); return 0; }
        if (HitRect(rcBtnKill_, mx, my))     { pressedBtnId_ = -1; TerminateSelectedRow(false); return 0; }
        if (HitRect(rcBtnSecAction_, mx, my)) {
            pressedBtnId_ = -1;
            if (activeTab_ == MainTab::Services) ToggleSelectedServiceRunning();
            else if (activeTab_ == MainTab::Startup) ToggleSelectedStartupEnabled();
            return 0;
        }
        if (HitRect(rcBtnOpenLoc_, mx, my)) {
            pressedBtnId_ = -1;
            if (activeTab_ == MainTab::Startup) OpenSelectedStartupLocation();
            else OpenSelectedFileLocation();
            return 0;
        }
        if (HitRect(rcBtnInspect_, mx, my)) {
            pressedBtnId_ = -1;
            OpenProcessInspectorForSelectedRow(InspectorTab::Modules);
            return 0;
        }
        if (HitRect(rcBtnLocateProc_, mx, my)) {
            pressedBtnId_ = -1;
            if (activeTab_ == MainTab::Network && selectedRow_ >= 0 &&
                static_cast<size_t>(selectedRow_) < filteredConnIndices_.size()) {
                LocateProcessByPid(connections_[filteredConnIndices_[selectedRow_]].pid);
            }
            return 0;
        }
        if (activeTab_ == MainTab::Network) {
            for (int f = 0; f < 5; ++f) {
                if (HitRect(rcNetFilterPills_[static_cast<size_t>(f)], mx, my)) {
                    pressedBtnId_ = -1;
                    netFilterMode_ = static_cast<NetworkFilterMode>(f);
                    scrollY_ = 0.0f;
                    RebuildFilteredConnections();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
            }
        }
        if (HitRect(rcBtnRecordRow_, mx, my)) {
            pressedBtnId_ = -1;
            ToggleSelectedRowRecordTarget();
            return 0;
        }
        if (HitRect(rcBtnRunTask_, mx, my))  { pressedBtnId_ = -1; RunNewTaskDialog(); return 0; }
        if (HitRect(rcBtnUpdateBadge_, mx, my)) {
            OpenReleaseNotesDialog();
            return 0;
        }
        if (settingsOpen_) return 0;
        if (activeTab_ == MainTab::Recorder) {
            HandleRecorderMouseDown(mx, my);
            return 0;
        }

        for (int i = 0; i < 4; ++i) {
            if (HitRect(rcCards_[i], mx, my)) {
                MetricKind mk = settings_.dashboardMetrics[i];
                if (mk == MetricKind::Cpu) { SwitchTab(MainTab::Processes); sortCol_ = SortColumn::Cpu; sortDesc_ = true; }
                else if (mk == MetricKind::Memory) { SwitchTab(MainTab::Processes); sortCol_ = SortColumn::Memory; sortDesc_ = true; }
                else if (mk == MetricKind::Disk) { SwitchTab(MainTab::Processes); sortCol_ = SortColumn::DiskIo; sortDesc_ = true; }
                else { SwitchTab(activeTab_ == MainTab::Performance ? MainTab::Processes : MainTab::Performance); }
                RebuildRowsOnly();
                InvalidateRect(hwnd_, nullptr, FALSE);
                return 0;
            }
        }

        if (activeTab_ == MainTab::Performance) {
            HandlePerformanceMouseDown(mx, my);
            return 0;
        }

        if (HitRect(rcScrollThumb_, mx, my)) {
            draggingScrollbar_ = true;
            scrollbarDragStartMouseY_ = my;
            scrollbarDragStartScrollY_ = scrollY_;
            SetCapture(hwnd_);
            return 0;
        }
        if (HitRect(rcScrollTrack_, mx, my) && maxScrollY_ > 0.0f) {
            float ratio = (my - rcScrollTrack_.top) / std::max(1.0f, rcScrollTrack_.bottom - rcScrollTrack_.top);
            scrollY_ = ratio * maxScrollY_;
            ClampScrollOffset();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        if (activeTab_ == MainTab::Network) {
            if (HitRect(rcTableHeader_, mx, my)) {
                auto toggleNetSort = [&](NetworkSortColumn sc) {
                    if (netSortCol_ == sc) netSortDesc_ = !netSortDesc_;
                    else { netSortCol_ = sc; netSortDesc_ = (sc == NetworkSortColumn::State); }
                    SortFilteredConnections();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                };
                if (mx >= netCols_.c0L && mx < netCols_.c0R) toggleNetSort(NetworkSortColumn::Process);
                else if (mx >= netCols_.c1L && mx < netCols_.c1R) toggleNetSort(NetworkSortColumn::Pid);
                else if (mx >= netCols_.c2L && mx < netCols_.c2R) toggleNetSort(NetworkSortColumn::Protocol);
                else if (mx >= netCols_.c3L && mx < netCols_.c3R) toggleNetSort(NetworkSortColumn::Local);
                else if (mx >= netCols_.c4L && mx < netCols_.c4R) toggleNetSort(NetworkSortColumn::Remote);
                else if (mx >= netCols_.c5L && mx <= netCols_.c5R) toggleNetSort(NetworkSortColumn::State);
                return 0;
            }
            if (HitRect(rcTableBody_, mx, my)) {
                selectedRow_ = hitRowAtDipY(my);
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }

        if (activeTab_ == MainTab::Services) {
            if (HitRect(rcTableHeader_, mx, my)) {
                auto toggleSvcSort = [&](ServiceSortColumn sc) {
                    if (svcSortCol_ == sc) svcSortDesc_ = !svcSortDesc_;
                    else { svcSortCol_ = sc; svcSortDesc_ = (sc == ServiceSortColumn::Status || sc == ServiceSortColumn::Pid); }
                    SortFilteredServices();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                };
                if (mx >= svcCols_.c0L && mx < svcCols_.c0R) toggleSvcSort(ServiceSortColumn::Name);
                else if (mx >= svcCols_.c1L && mx < svcCols_.c1R) toggleSvcSort(ServiceSortColumn::Description);
                else if (mx >= svcCols_.c2L && mx < svcCols_.c2R) toggleSvcSort(ServiceSortColumn::Pid);
                else if (mx >= svcCols_.c3L && mx <= svcCols_.c3R) toggleSvcSort(ServiceSortColumn::Status);
                return 0;
            }
            if (HitRect(rcTableBody_, mx, my)) {
                selectedRow_ = hitRowAtDipY(my);
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }

        if (activeTab_ == MainTab::Startup) {
            if (HitRect(rcTableHeader_, mx, my)) {
                auto toggleStSort = [&](StartupSortColumn sc) {
                    if (stSortCol_ == sc) stSortDesc_ = !stSortDesc_;
                    else { stSortCol_ = sc; stSortDesc_ = (sc == StartupSortColumn::Status); }
                    SortFilteredStartupApps();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                };
                if (mx >= stCols_.c0L && mx < stCols_.c0R) toggleStSort(StartupSortColumn::Name);
                else if (mx >= stCols_.c1L && mx < stCols_.c1R) toggleStSort(StartupSortColumn::Command);
                else if (mx >= stCols_.c2L && mx < stCols_.c2R) toggleStSort(StartupSortColumn::Scope);
                else if (mx >= stCols_.c3L && mx <= stCols_.c3R) toggleStSort(StartupSortColumn::Status);
                return 0;
            }
            if (HitRect(rcTableBody_, mx, my)) {
                int idx = hitRowAtDipY(my);
                selectedRow_ = idx;
                if (idx >= 0 && static_cast<size_t>(idx) < filteredStartupIndices_.size() &&
                    mx >= stCols_.c3L) {
                    ToggleSelectedStartupEnabled();
                    return 0;
                }
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }

        if (HitRect(rcBtnViewMode_, mx, my)) {
            using S = I18n::S;
            enum : UINT { Grouped = 1, Flat, Expand, Compact };
            const bool flat = settings_.flatProcessView;
            std::vector<UiMenuItem> menu = {
                UiMenuItem::Action(Grouped, I18n::Tr(S::PillGroupView), MenuIcon::None, {}, true, !flat),
                UiMenuItem::Action(Flat, I18n::Tr(S::PillFlatView), MenuIcon::None, {}, true, flat),
                UiMenuItem::Separator(),
                UiMenuItem::Action(Expand, I18n::Tr(allExpanded_ ? S::PillCollapseAll : S::PillExpandAll),
                                   allExpanded_ ? MenuIcon::Collapse : MenuIcon::Expand, {}, !flat),
                UiMenuItem::Action(Compact, I18n::Tr(S::DensityCompact), MenuIcon::None, {}, true, settings_.compactTableRows)
            };
            const float scale = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
            POINT pt{ static_cast<LONG>(rcBtnViewMode_.left * scale), static_cast<LONG>((rcBtnViewMode_.bottom + 4) * scale) };
            ClientToScreen(hwnd_, &pt);
            pressedBtnId_ = -1;
            const UINT cmd = UiContextMenu::Show(hInst_, hwnd_, d2dFactory_.Get(), dwriteFactory_.Get(), theme_, menu, pt.x, pt.y);
            if (cmd == Expand && !flat) {
                allExpanded_ = !allExpanded_;
                if (allExpanded_) grouper_.ExpandAll();
                else grouper_.CollapseAll();
                RebuildRowsOnly();
            } else if (cmd == Grouped || cmd == Flat || cmd == Compact) {
                if (cmd == Compact) settings_.compactTableRows = !settings_.compactTableRows;
                else settings_.flatProcessView = (cmd == Flat);
                ApplySettingsToAll(true);
            }
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        if (HitRect(rcTableHeader_, mx, my)) {
            auto toggleSort = [&](SortColumn sc) {
                if (sortCol_ == sc) sortDesc_ = !sortDesc_;
                else { sortCol_ = sc; sortDesc_ = (sc != SortColumn::Name && sc != SortColumn::Pid); }
                settings_.defaultSortCol  = static_cast<uint8_t>(sortCol_);
                settings_.defaultSortDesc = sortDesc_;
                SaveAppSettings(settings_);
                RebuildRowsOnly();
                InvalidateRect(hwnd_, nullptr, FALSE);
            };
            SortColumn extraSort = (settings_.extraColumn == ExtraColumnMode::Handles) ? SortColumn::Handles :
                                   (settings_.extraColumn == ExtraColumnMode::Commit ? SortColumn::Commit : SortColumn::Threads);
            if (mx >= cols_.nameLeft && mx < cols_.nameRight) toggleSort(SortColumn::Name);
            else if (mx >= cols_.pidLeft && mx < cols_.pidRight) toggleSort(SortColumn::Pid);
            else if (mx >= cols_.cpuLeft && mx < cols_.cpuRight) toggleSort(SortColumn::Cpu);
            else if (mx >= cols_.memLeft && mx < cols_.memRight) toggleSort(SortColumn::Memory);
            else if (mx >= cols_.diskLeft && mx < cols_.diskRight) toggleSort(SortColumn::DiskIo);
            else if (mx >= cols_.extraLeft && mx <= cols_.extraRight) toggleSort(extraSort);
            return 0;
        }

        if (HitRect(rcTableBody_, mx, my)) {
            int rowIdx = hitRowAtDipY(my);
            if (rowIdx >= 0 && static_cast<size_t>(rowIdx) < flatRows_.size()) {
                const auto& row = flatRows_[rowIdx];
                const auto& groups = grouper_.GetFullGroups();
                if (row.groupIndex < groups.size()) {
                    const auto& grp = groups[row.groupIndex];
                    selectedRow_ = rowIdx;
                    selectedGroupKey_ = grp.groupKey;
                    selectedMemberPid_ = (row.isGroupHeader) ? 0
                        : (row.memberIndex < grp.members.size() ? grp.members[row.memberIndex].pid : 0);

                    if (mx >= cols_.watchLeft && mx <= cols_.watchRight && (row.isGroupHeader || row.isFlatDetail)) {
                        grouper_.ToggleWatchGroup(grp.groupKey);
                        grouper_.CollectWatchedSnapshots(watchedSnapshots_);
                        overlay_.UpdateData(sysSnap_, watchedSnapshots_);
                        RebuildRowsOnly();
                    } else if (row.isGroupHeader && mx >= cols_.nameLeft && mx <= cols_.nameLeft + 24.0f) {
                        grouper_.ToggleExpandGroup(grp.groupKey);
                        RebuildRowsOnly();
                    }
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
            }
        }
        return 0;
    }

    case WM_LBUTTONUP:
    case WM_CAPTURECHANGED:
        if (pressedBtnId_ != -1) {
            pressedBtnId_ = -1;
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        if (draggingSearchSel_) {
            draggingSearchSel_ = false;
            if (msg == WM_LBUTTONUP) ReleaseCapture();
        }
        if (draggingOpacitySlider_) {
            draggingOpacitySlider_ = false;
            if (msg == WM_LBUTTONUP) ReleaseCapture();
            SaveAppSettings(settings_);
        }
        if (draggingWidthSlider_) {
            draggingWidthSlider_ = false;
            if (msg == WM_LBUTTONUP) ReleaseCapture();
            if (overlay_.IsVisible() && !overlay_.IsClickThrough() && settings_.overlayPosX != INT32_MIN) {
                int ox = 0, oy = 0;
                if (overlay_.GetCurrentWindowPos(ox, oy)) {
                    settings_.overlayPosX = ox;
                    settings_.overlayPosY = oy;
                }
            }
            SaveAppSettings(settings_);
        }
        if (draggingCornerSlider_) {
            draggingCornerSlider_ = false;
            if (msg == WM_LBUTTONUP) ReleaseCapture();
            SaveAppSettings(settings_);
        }
        if (draggingFontScaleSlider_) {
            draggingFontScaleSlider_ = false;
            if (msg == WM_LBUTTONUP) ReleaseCapture();
            SaveAppSettings(settings_);
        }
        if (draggingSettingsScrollbar_) {
            draggingSettingsScrollbar_ = false;
            if (msg == WM_LBUTTONUP) ReleaseCapture();
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        if (draggingScrollbar_) {
            draggingScrollbar_ = false;
            if (msg == WM_LBUTTONUP) ReleaseCapture();
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        if (draggingSidebarSplitter_) {
            draggingSidebarSplitter_ = false;
            if (msg == WM_LBUTTONUP) ReleaseCapture();
            SaveAppSettings(settings_);
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        if (draggingColDivider_ >= 0) {
            draggingColDivider_ = -1;
            if (msg == WM_LBUTTONUP) ReleaseCapture();
            SaveAppSettings(settings_);
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return 0;

    case WM_LBUTTONDBLCLK: {
        float mx = 0.0f, my = 0.0f;
        clientToDip(lParam, mx, my);
        if (HitRect(rcSidebarSplitter_, mx, my)) {
            ToggleSidebarCollapsed();
            return 0;
        }
        if (!settingsOpen_ && HitTestColumnDivider(mx, my) >= 0) {
            ResetActiveTableColumnWidths();
            return 0;
        }
        if (HitRect(rcSearchBox_, mx, my) && !(!searchText_.empty() && HitRect(rcSearchClear_, mx, my))) {
            searchFocused_ = true;
            if (!searchText_.empty()) {
                SelectSearchWordAt(HitTestSearchTextIndex(mx));
            }
            ResetCaretBlink();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        if (settingsOpen_) return 0;
        if (activeTab_ == MainTab::Network && HitRect(rcTableBody_, mx, my)) {
            int rowIdx = hitRowAtDipY(my);
            if (rowIdx >= 0 && static_cast<size_t>(rowIdx) < filteredConnIndices_.size()) {
                const uint32_t pid = connections_[filteredConnIndices_[rowIdx]].pid;
                if (pid > 4) OpenProcessInspectorForPid(pid, InspectorTab::Network);
                else if (pid > 0) LocateProcessByPid(pid);
                return 0;
            }
        }
        if (activeTab_ == MainTab::Processes && !settings_.flatProcessView &&
            HitRect(rcTableBody_, mx, my) && mx > cols_.watchRight) {
            int rowIdx = hitRowAtDipY(my);
            if (rowIdx >= 0 && static_cast<size_t>(rowIdx) < flatRows_.size()) {
                const std::wstring& gk = grouper_.GetRowGroupKey(flatRows_[rowIdx]);
                if (!gk.empty()) {
                    grouper_.ToggleExpandGroup(gk);
                    RebuildRowsOnly();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
            }
        }
        return 0;
    }

    case WM_RBUTTONUP: {
        if (settingsOpen_) return 0;
        float mx = 0.0f, my = 0.0f;
        clientToDip(lParam, mx, my);

        POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        ClientToScreen(hwnd_, &pt);

        if (activeTab_ != MainTab::Performance && activeTab_ != MainTab::Recorder && HitRect(rcTableHeader_, mx, my)) {
            ShowTableColumnHeaderMenu(pt.x, pt.y);
            return 0;
        }

        if (!HitRect(rcTableBody_, mx, my)) return 0;
        int rowIdx = hitRowAtDipY(my);
        if (rowIdx < 0) return 0;

        if (activeTab_ == MainTab::Network) {
            selectedRow_ = rowIdx;
            InvalidateRect(hwnd_, nullptr, FALSE);
            ShowNetworkContextMenu(pt.x, pt.y, rowIdx);
            return 0;
        }
        if (activeTab_ == MainTab::Services) {
            selectedRow_ = rowIdx;
            InvalidateRect(hwnd_, nullptr, FALSE);
            ShowServiceContextMenu(pt.x, pt.y, rowIdx);
            return 0;
        }
        if (activeTab_ == MainTab::Startup) {
            selectedRow_ = rowIdx;
            InvalidateRect(hwnd_, nullptr, FALSE);
            ShowStartupContextMenu(pt.x, pt.y, rowIdx);
            return 0;
        }
        if (activeTab_ == MainTab::Processes && static_cast<size_t>(rowIdx) < flatRows_.size()) {
            const auto& row = flatRows_[rowIdx];
            const auto& groups = grouper_.GetFullGroups();
            if (row.groupIndex < groups.size()) {
                selectedRow_ = rowIdx;
                selectedGroupKey_ = groups[row.groupIndex].groupKey;
                selectedMemberPid_ = row.isGroupHeader ? 0
                    : (row.memberIndex < groups[row.groupIndex].members.size() ? groups[row.groupIndex].members[row.memberIndex].pid : 0);
                InvalidateRect(hwnd_, nullptr, FALSE);
                ShowRowContextMenu(pt.x, pt.y, rowIdx);
            }
        }
        return 0;
    }

    case WM_KEYDOWN: {
        bool ctrl  = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        if (wParam == VK_ESCAPE && settingsOpen_) {
            CloseSettingsPage();
            return 0;
        }
        if (ctrl && wParam == 'F') {
            if (settingsOpen_ || activeTab_ == MainTab::Performance) return 0;
            searchFocused_ = true;
            searchSelAnchor_ = 0;
            searchCaret_ = searchText_.size();
            EnsureSearchCaretVisible();
            ResetCaretBlink();
            if (activeTab_ == MainTab::Recorder && !recorder_.IsActive()) {
                recPickerOpen_ = true;
                recPickerScrollY_ = 0.0f;
            }
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        if (ctrl && wParam == 'N') {
            RunNewTaskDialog();
            return 0;
        }
        if (searchFocused_) {
            auto moveWordLeft = [&](size_t pos) -> size_t {
                while (pos > 0 && std::iswspace(searchText_[pos - 1])) --pos;
                while (pos > 0 && !std::iswspace(searchText_[pos - 1])) --pos;
                return pos;
            };
            auto moveWordRight = [&](size_t pos) -> size_t {
                size_t n = searchText_.size();
                while (pos < n && !std::iswspace(searchText_[pos])) ++pos;
                while (pos < n && std::iswspace(searchText_[pos])) ++pos;
                return pos;
            };

            if (wParam == VK_ESCAPE) {
                if (!searchText_.empty()) {
                    searchText_.clear();
                    searchCaret_ = 0;
                    searchSelAnchor_ = 0;
                    searchScrollX_ = 0.0f;
                    RebuildRowsOnly();
                } else {
                    searchFocused_ = false;
                    KillTimer(hwnd_, kTimerCaret);
                }
                InvalidateRect(hwnd_, nullptr, FALSE);
                return 0;
            }
            if (ctrl && wParam == 'A') {
                searchSelAnchor_ = 0;
                searchCaret_ = searchText_.size();
                EnsureSearchCaretVisible();
                ResetCaretBlink();
                InvalidateRect(hwnd_, nullptr, FALSE);
                return 0;
            }
            if (ctrl && wParam == 'C') {
                CopySearchSelectionToClipboard();
                return 0;
            }
            if (ctrl && wParam == 'X') {
                if (HasSearchSelection()) {
                    CopySearchSelectionToClipboard();
                    DeleteSearchSelection();
                    scrollY_ = 0.0f;
                    RebuildRowsOnly();
                    ResetCaretBlink();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
                return 0;
            }
            if (ctrl && wParam == 'V') {
                if (OpenClipboard(hwnd_)) {
                    HANDLE hData = GetClipboardData(CF_UNICODETEXT);
                    if (hData) {
                        const wchar_t* txt = static_cast<const wchar_t*>(GlobalLock(hData));
                        if (txt) {
                            ReplaceSearchSelection(txt);
                            GlobalUnlock(hData);
                        }
                    }
                    CloseClipboard();
                    scrollY_ = 0.0f;
                    RebuildRowsOnly();
                    ResetCaretBlink();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
                return 0;
            }
            if (wParam == VK_LEFT) {
                if (!shift && HasSearchSelection()) {
                    searchCaret_ = std::min(searchCaret_, searchSelAnchor_);
                    searchSelAnchor_ = searchCaret_;
                } else {
                    searchCaret_ = ctrl ? moveWordLeft(searchCaret_) : (searchCaret_ > 0 ? searchCaret_ - 1 : 0);
                    if (!shift) searchSelAnchor_ = searchCaret_;
                }
                EnsureSearchCaretVisible();
                ResetCaretBlink();
                InvalidateRect(hwnd_, nullptr, FALSE);
                return 0;
            }
            if (wParam == VK_RIGHT) {
                if (!shift && HasSearchSelection()) {
                    searchCaret_ = std::max(searchCaret_, searchSelAnchor_);
                    searchSelAnchor_ = searchCaret_;
                } else {
                    searchCaret_ = ctrl ? moveWordRight(searchCaret_) : std::min(searchText_.size(), searchCaret_ + 1);
                    if (!shift) searchSelAnchor_ = searchCaret_;
                }
                EnsureSearchCaretVisible();
                ResetCaretBlink();
                InvalidateRect(hwnd_, nullptr, FALSE);
                return 0;
            }
            if (wParam == VK_HOME) {
                searchCaret_ = 0;
                if (!shift) searchSelAnchor_ = 0;
                EnsureSearchCaretVisible();
                ResetCaretBlink();
                InvalidateRect(hwnd_, nullptr, FALSE);
                return 0;
            }
            if (wParam == VK_END) {
                searchCaret_ = searchText_.size();
                if (!shift) searchSelAnchor_ = searchCaret_;
                EnsureSearchCaretVisible();
                ResetCaretBlink();
                InvalidateRect(hwnd_, nullptr, FALSE);
                return 0;
            }
            if (wParam == VK_BACK) {
                if (HasSearchSelection()) {
                    DeleteSearchSelection();
                } else if (searchCaret_ > 0) {
                    size_t newPos = ctrl ? moveWordLeft(searchCaret_) : (searchCaret_ - 1);
                    searchText_.erase(newPos, searchCaret_ - newPos);
                    searchCaret_ = newPos;
                    searchSelAnchor_ = newPos;
                    EnsureSearchCaretVisible();
                }
                scrollY_ = 0.0f;
                RebuildRowsOnly();
                ResetCaretBlink();
                InvalidateRect(hwnd_, nullptr, FALSE);
                return 0;
            }
            if (wParam == VK_DELETE) {
                if (HasSearchSelection()) {
                    DeleteSearchSelection();
                } else if (searchCaret_ < searchText_.size()) {
                    size_t endPos = ctrl ? moveWordRight(searchCaret_) : (searchCaret_ + 1);
                    searchText_.erase(searchCaret_, endPos - searchCaret_);
                    EnsureSearchCaretVisible();
                }
                scrollY_ = 0.0f;
                RebuildRowsOnly();
                ResetCaretBlink();
                InvalidateRect(hwnd_, nullptr, FALSE);
                return 0;
            }
            return 0;
        }

        if (wParam == VK_DELETE && !settingsOpen_ && selectedRow_ >= 0 && activeTab_ == MainTab::Processes) {
            TerminateSelectedRow(false);
            return 0;
        }
        if (wParam == VK_F5) {
            if (activeTab_ == MainTab::Network) RefreshNetworkData();
            else if (activeTab_ == MainTab::Services) RefreshServicesData();
            else if (activeTab_ == MainTab::Startup) RefreshStartupData();
            else RefreshTelemetry();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        if (settingsOpen_) {
            if (wParam == VK_PRIOR) { settingsScrollY_ = std::clamp(settingsScrollY_ - 200.0f, 0.0f, settingsMaxScrollY_); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
            if (wParam == VK_NEXT)  { settingsScrollY_ = std::clamp(settingsScrollY_ + 200.0f, 0.0f, settingsMaxScrollY_); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
            return 0;
        }
        if (activeTab_ != MainTab::Performance && activeTab_ != MainTab::Recorder) {
            auto syncProcSelectionKey = [&]() {
                if (activeTab_ != MainTab::Processes) return;
                if (selectedRow_ >= 0 && static_cast<size_t>(selectedRow_) < flatRows_.size()) {
                    const auto& r = flatRows_[selectedRow_];
                    const auto& groups = grouper_.GetFullGroups();
                    if (r.groupIndex < groups.size()) {
                        selectedGroupKey_ = groups[r.groupIndex].groupKey;
                        selectedMemberPid_ = r.isGroupHeader ? 0
                            : (r.memberIndex < groups[r.groupIndex].members.size() ? groups[r.groupIndex].members[r.memberIndex].pid : 0);
                    }
                }
            };
            const int totalRows = (activeTab_ == MainTab::Processes) ? static_cast<int>(flatRows_.size()) :
                                  (activeTab_ == MainTab::Network ? static_cast<int>(filteredConnIndices_.size()) :
                                  (activeTab_ == MainTab::Services ? static_cast<int>(filteredServiceIndices_.size()) :
                                   static_cast<int>(filteredStartupIndices_.size())));
            if ((wParam == VK_UP || wParam == VK_DOWN) && totalRows > 0) {
                if (selectedRow_ < 0) selectedRow_ = (wParam == VK_DOWN) ? 0 : (totalRows - 1);
                else selectedRow_ = std::clamp(selectedRow_ + (wParam == VK_DOWN ? 1 : -1), 0, totalRows - 1);
                syncProcSelectionKey();
                EnsureSelectedRowVisible();
                InvalidateRect(hwnd_, nullptr, FALSE);
                return 0;
            }
            if (activeTab_ == MainTab::Network && wParam == VK_RETURN &&
                selectedRow_ >= 0 && static_cast<size_t>(selectedRow_) < filteredConnIndices_.size()) {
                const uint32_t pid = connections_[filteredConnIndices_[selectedRow_]].pid;
                if (pid > 4) OpenProcessInspectorForPid(pid, InspectorTab::Network);
                else if (pid > 0) LocateProcessByPid(pid);
                return 0;
            }
            if (activeTab_ == MainTab::Processes && !settings_.flatProcessView &&
                selectedRow_ >= 0 && static_cast<size_t>(selectedRow_) < flatRows_.size()) {
                const auto& r = flatRows_[selectedRow_];
                const auto& groups = grouper_.GetFullGroups();
                if (r.groupIndex < groups.size()) {
                    const auto& grp = groups[r.groupIndex];
                    if (wParam == VK_RIGHT && r.isGroupHeader && grp.totalProcessCount > 1 && !r.isExpanded) {
                        grouper_.ToggleExpandGroup(grp.groupKey);
                        RebuildRowsOnly();
                        EnsureSelectedRowVisible();
                        InvalidateRect(hwnd_, nullptr, FALSE);
                        return 0;
                    }
                    if (wParam == VK_LEFT) {
                        if (r.isGroupHeader && r.isExpanded) {
                            grouper_.ToggleExpandGroup(grp.groupKey);
                            RebuildRowsOnly();
                            EnsureSelectedRowVisible();
                            InvalidateRect(hwnd_, nullptr, FALSE);
                            return 0;
                        } else if (!r.isGroupHeader) {
                            selectedGroupKey_ = grp.groupKey;
                            selectedMemberPid_ = 0;
                            grouper_.ToggleExpandGroup(grp.groupKey);
                            RebuildRowsOnly();
                            EnsureSelectedRowVisible();
                            InvalidateRect(hwnd_, nullptr, FALSE);
                            return 0;
                        }
                    }
                    if ((wParam == VK_RETURN || wParam == VK_SPACE) && r.isGroupHeader && grp.totalProcessCount > 1) {
                        grouper_.ToggleExpandGroup(grp.groupKey);
                        RebuildRowsOnly();
                        EnsureSelectedRowVisible();
                        InvalidateRect(hwnd_, nullptr, FALSE);
                        return 0;
                    }
                }
            } else if (activeTab_ == MainTab::Startup && (wParam == VK_RETURN || wParam == VK_SPACE) && selectedRow_ >= 0) {
                ToggleSelectedStartupEnabled();
                return 0;
            }
            if ((wParam == VK_APPS || (shift && wParam == VK_F10)) && selectedRow_ >= 0 && selectedRow_ < totalRows) {
                const float gH = GroupRowH();
                const float cH = ChildRowH();
                const float sH = SecRowH();
                float rowY = rcTableBody_.top - scrollY_;
                if (activeTab_ == MainTab::Processes) {
                    for (int i = 0; i < selectedRow_; ++i) {
                        rowY += (flatRows_[i].isGroupHeader || flatRows_[i].isFlatDetail) ? gH : cH;
                    }
                    rowY += gH * 0.45f;
                } else {
                    rowY += static_cast<float>(selectedRow_) * sH + sH * 0.45f;
                }
                float scale = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
                POINT pt{ static_cast<LONG>((rcTableBody_.left + 140.0f) * scale),
                          static_cast<LONG>(std::clamp(rowY, rcTableBody_.top + 8.0f, rcTableBody_.bottom - 8.0f) * scale) };
                ClientToScreen(hwnd_, &pt);
                if (activeTab_ == MainTab::Processes) ShowRowContextMenu(pt.x, pt.y, selectedRow_);
                else if (activeTab_ == MainTab::Network) ShowNetworkContextMenu(pt.x, pt.y, selectedRow_);
                else if (activeTab_ == MainTab::Services) ShowServiceContextMenu(pt.x, pt.y, selectedRow_);
                else if (activeTab_ == MainTab::Startup) ShowStartupContextMenu(pt.x, pt.y, selectedRow_);
                return 0;
            }
        }
        if (wParam == VK_PRIOR) { scrollY_ -= 300.0f; ClampScrollOffset(); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
        if (wParam == VK_NEXT)  { scrollY_ += 300.0f; ClampScrollOffset(); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
        if (wParam == VK_HOME)  { scrollY_ = 0.0f;    ClampScrollOffset(); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
        if (wParam == VK_END)   { scrollY_ = maxScrollY_; ClampScrollOffset(); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
        return 0;
    }

    case WM_CHAR:
        if (searchFocused_) {
            wchar_t ch = static_cast<wchar_t>(wParam);
            if (ch >= 32 && ch != 127) {
                ReplaceSearchSelection(std::wstring_view(&ch, 1));
                scrollY_ = 0.0f;
                RebuildRowsOnly();
                ResetCaretBlink();
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }
        break;

    case WM_CLOSE:
        SaveMainWindowPlacement();
        SaveAppSettings(settings_);
        // Clicking the top-right Close button minimizes to System Tray by default (never exits directly!)
        if (settings_.closeToTray) {
            MinimizeToTray();
            return 0;
        }
        DestroyWindow(hwnd_);
        return 0;

    case WM_ENDSESSION:
        if (wParam != FALSE) {
            SaveMainWindowPlacement();
            SaveAppSettings(settings_);
        }
        return 0;

    case WM_DESTROY:
        SaveMainWindowPlacement();
        SaveAppSettings(settings_);
        inspectorDlg_.Close();
        releaseNotesDlg_.Close();
        KillTimer(hwnd_, kTimerTooltip);
        KillTimer(hwnd_, kTimerTrayTip);
        trayTipTimerActive_ = false;
        KillTimer(hwnd_, kTimerTrayRetry);
        KillTimer(hwnd_, kTimerRestoreWarmup);
        KillTimer(hwnd_, kTimerUiFeedback);
        UnregisterHotKey(hwnd_, kHotkeyOverlay);
        UnregisterHotKey(hwnd_, kHotkeyUnlock);
        RemoveTrayIcon();
        overlay_.Destroy();
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}
