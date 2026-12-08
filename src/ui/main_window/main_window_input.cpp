#include "main_window_internal.h"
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
        float y = rcTableBody_.top - scrollY_;
        if (activeTab_ == MainTab::Processes) {
            for (size_t i = 0; i < flatRows_.size(); ++i) {
                float rh = (flatRows_[i].isGroupHeader || flatRows_[i].isFlatDetail) ? kGroupRowH : kChildRowH;
                if (my >= y && my < y + rh) return static_cast<int>(i);
                y += rh;
                if (y > rcTableBody_.bottom) break;
            }
        } else if (activeTab_ == MainTab::Services) {
            for (size_t i = 0; i < filteredServiceIndices_.size(); ++i) {
                if (my >= y && my < y + kSecRowH) return static_cast<int>(i);
                y += kSecRowH;
                if (y > rcTableBody_.bottom) break;
            }
        } else if (activeTab_ == MainTab::Startup) {
            for (size_t i = 0; i < filteredStartupIndices_.size(); ++i) {
                if (my >= y && my < y + kSecRowH) return static_cast<int>(i);
                y += kSecRowH;
                if (y > rcTableBody_.bottom) break;
            }
        }
        return -1;
    };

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
            DiscardDeviceResources();
            return 0;
        }
        if (hwndRt_) {
            D2D1_SIZE_U pxSize{};
            float effDpiX = 96.0f, effDpiY = 96.0f;
            ComputeBoundedRtSpec(hwnd_, pxSize, effDpiX, effDpiY);
            hwndRt_->Resize(pxSize);
            hwndRt_->SetDpi(effDpiX, effDpiY);
        }
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;

    case WM_DPICHANGED: {
        DiscardDeviceResources();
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

    case WM_TIMER:
        if (wParam == kTimerRefresh && settings_.refreshIntervalMs > 0) {
            if (releasesCopiedTick_ != 0 && (GetTickCount64() - releasesCopiedTick_) >= 2200) {
                releasesCopiedTick_ = 0;
            }
            RefreshTelemetry();
        } else if (wParam == kTimerCaret) {
            if (searchFocused_) {
                caretVisible_ = !caretVisible_;
                InvalidateRect(hwnd_, nullptr, FALSE);
            } else {
                KillTimer(hwnd_, kTimerCaret);
            }
        } else if (wParam == kTimerAutoUpdate) {
            KillTimer(hwnd_, kTimerAutoUpdate);
            if (settings_.autoCheckUpdates) {
                updater_.CheckForUpdatesAsync(true);
            }
        }
        return 0;

    case kWmUpdateNotify:
        if (hwnd_ && IsWindowVisible(hwnd_)) {
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return 0;

    case kWmUpdateExit:
        DestroyWindow(hwnd_);
        return 0;

    case WM_KILLFOCUS:
        KillTimer(hwnd_, kTimerCaret);
        if (searchFocused_) {
            caretVisible_ = false;
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return 0;

    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT) {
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
            if (hoveredBtnId_ != -1 || hoveredCard_ != -1) {
                SetCursor(LoadCursorW(nullptr, IDC_HAND));
                return TRUE;
            }
            if (settingsOpen_) {
                if (HitRect(rcOpacitySlider_, mx, my) || HitRect(rcWidthSlider_, mx, my)) {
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
            overlay_.Toggle();
        } else if (wParam == kHotkeyUnlock) {
            overlay_.SetClickThrough(false);
        }
        return 0;

    case kWmTrayIcon:
        if (lParam == WM_LBUTTONUP || lParam == WM_LBUTTONDBLCLK) {
            RestoreFromTray();
        } else if (lParam == WM_RBUTTONUP) {
            ShowTrayContextMenu();
        }
        return 0;

    case WM_PAINT: {
        PAINTSTRUCT ps{};
        BeginPaint(hwnd_, &ps);
        Render();
        EndPaint(hwnd_, &ps);
        return 0;
    }

    case WM_MOUSEWHEEL: {
        int delta = GET_WHEEL_DELTA_WPARAM(wParam);
        if (settingsOpen_) {
            settingsScrollY_ = std::clamp(settingsScrollY_ - (static_cast<float>(delta) / 120.0f) * 48.0f,
                                          0.0f, settingsMaxScrollY_);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        if (activeTab_ != MainTab::Performance) {
            scrollY_ -= (static_cast<float>(delta) / 120.0f) * (kGroupRowH * 3.0f);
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
        if (settingsOpen_) {
            int newBtn = -1;
            if (HitRect(rcTabProc_, mx, my)) newBtn = 1;
            else if (HitRect(rcTabPerf_, mx, my)) newBtn = 2;
            else if (HitRect(rcTabSvc_, mx, my)) newBtn = 11;
            else if (HitRect(rcTabStartup_, mx, my)) newBtn = 12;
            else if (!searchText_.empty() && HitRect(rcSearchClear_, mx, my)) newBtn = 16;
            else if (HitRect(rcBtnOverlay_, mx, my)) newBtn = 4;
            else if (HitRect(rcBtnOnlyWatched_, mx, my)) newBtn = 3;
            else if (HitRect(rcBtnRefreshRate_, mx, my)) newBtn = 6;
            else if (HitRect(rcBtnSettings_, mx, my)) newBtn = 10;
            else if (HitRect(rcBtnTheme_, mx, my)) newBtn = 7;
            else if (HitRect(rcSettingsCats_[0], mx, my)) newBtn = 20;
            else if (HitRect(rcSettingsCats_[1], mx, my)) newBtn = 21;
            else if (HitRect(rcSettingsCats_[2], mx, my)) newBtn = 22;
            else if (HitRect(rcSettingsReset_, mx, my)) newBtn = 24;
            else if (HitRect(rcSettingsClose_, mx, my)) newBtn = 25;
            if (newBtn != hoveredBtnId_) {
                hoveredBtnId_ = newBtn;
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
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

        int newCard = -1;
        for (int i = 0; i < 4; ++i) {
            if (HitRect(rcCards_[i], mx, my)) { newCard = i; break; }
        }

        int newBtn = -1;
        if (HitRect(rcTabProc_, mx, my)) newBtn = 1;
        else if (HitRect(rcTabPerf_, mx, my)) newBtn = 2;
        else if (HitRect(rcTabSvc_, mx, my)) newBtn = 11;
        else if (HitRect(rcTabStartup_, mx, my)) newBtn = 12;
        else if (!searchText_.empty() && HitRect(rcSearchClear_, mx, my)) newBtn = 16;
        else if (HitRect(rcBtnOnlyWatched_, mx, my)) newBtn = 3;
        else if (HitRect(rcBtnOverlay_, mx, my)) newBtn = 4;
        else if (activeTab_ == MainTab::Processes && HitRect(rcBtnExpandAll_, mx, my)) newBtn = 5;
        else if (activeTab_ == MainTab::Processes && HitRect(rcBtnViewMode_, mx, my)) newBtn = 13;
        else if (HitRect(rcBtnRefreshRate_, mx, my)) newBtn = 6;
        else if (HitRect(rcBtnTheme_, mx, my)) newBtn = 7;
        else if (HitRect(rcBtnSettings_, mx, my)) newBtn = 10;
        else if (HitRect(rcBtnKill_, mx, my)) newBtn = 8;
        else if (HitRect(rcBtnOpenLoc_, mx, my)) newBtn = 14;
        else if (HitRect(rcBtnRunTask_, mx, my)) newBtn = 15;
        else if (HitRect(rcBtnUpdateBadge_, mx, my)) newBtn = 17;
        else if (HitRect(rcBtnUnlockOverlay_, mx, my)) newBtn = 9;

        int newRow = (activeTab_ != MainTab::Performance && HitRect(rcTableBody_, mx, my))
            ? hitRowAtDipY(my) : -1;

        if (newCard != hoveredCard_ || newBtn != hoveredBtnId_ || newRow != hoveredRow_) {
            hoveredCard_ = newCard;
            hoveredBtnId_ = newBtn;
            hoveredRow_ = newRow;
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return 0;
    }

    case WM_MOUSELEAVE:
        if (hoveredCard_ != -1 || hoveredBtnId_ != -1 || hoveredRow_ != -1) {
            hoveredCard_ = -1;
            hoveredBtnId_ = -1;
            hoveredRow_ = -1;
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return 0;

    case WM_LBUTTONDOWN: {
        SetFocus(hwnd_);
        float mx = 0.0f, my = 0.0f;
        clientToDip(lParam, mx, my);

        if (settingsOpen_) {
            if (HandleSettingsMouseDown(mx, my)) return 0;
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
            if (settingsOpen_) {
                FinalizeDashboardMetricSelection();
                settingsOpen_ = false;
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

        if (HitRect(rcTabProc_, mx, my))    { FinalizeDashboardMetricSelection(); settingsOpen_ = false; SwitchTab(MainTab::Processes); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
        if (HitRect(rcTabPerf_, mx, my))    { FinalizeDashboardMetricSelection(); settingsOpen_ = false; SwitchTab(MainTab::Performance); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
        if (HitRect(rcTabSvc_, mx, my))     { FinalizeDashboardMetricSelection(); settingsOpen_ = false; SwitchTab(MainTab::Services); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
        if (HitRect(rcTabStartup_, mx, my)) { FinalizeDashboardMetricSelection(); settingsOpen_ = false; SwitchTab(MainTab::Startup); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }

        if (HitRect(rcBtnOnlyWatched_, mx, my)) {
            FinalizeDashboardMetricSelection();
            settingsOpen_ = false;
            onlyWatchedFilter_ = !onlyWatchedFilter_;
            SwitchTab(MainTab::Processes);
            scrollY_ = 0.0f;
            RebuildRowsOnly();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        if (HitRect(rcBtnOverlay_, mx, my)) {
            overlay_.Toggle();
            if (overlay_.IsVisible()) {
                grouper_.CollectWatchedSnapshots(watchedSnapshots_);
                overlay_.UpdateData(sysSnap_, watchedSnapshots_);
            }
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        if (HitRect(rcBtnUnlockOverlay_, mx, my)) {
            overlay_.SetClickThrough(false);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        if (HitRect(rcBtnRefreshRate_, mx, my)) { CycleRefreshRate(); return 0; }
        if (HitRect(rcBtnSettings_, mx, my)) {
            if (settingsOpen_) FinalizeDashboardMetricSelection();
            settingsOpen_ = !settingsOpen_;
            settingsScrollY_ = 0.0f;
            if (settingsOpen_) {
                metricEditMask_ = 0;
                for (MetricKind mk : settings_.dashboardMetrics) {
                    metricEditMask_ |= static_cast<uint8_t>(1u << static_cast<uint8_t>(mk));
                }
                grouper_.CollectWatchedSnapshots(watchedSnapshots_);
                overlay_.UpdateData(sysSnap_, watchedSnapshots_);
            }
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        if (HitRect(rcBtnTheme_, mx, my))    { ToggleTheme(); return 0; }
        if (HitRect(rcBtnKill_, mx, my))     { TerminateSelectedRow(false); return 0; }
        if (HitRect(rcBtnOpenLoc_, mx, my))  { OpenSelectedFileLocation(); return 0; }
        if (HitRect(rcBtnRunTask_, mx, my))  { RunNewTaskDialog(); return 0; }
        if (HitRect(rcBtnUpdateBadge_, mx, my)) {
            settingsOpen_ = true;
            settingsCategory_ = 2;
            settingsScrollY_ = settingsMaxScrollY_;
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        if (settingsOpen_) return 0;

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

        if (activeTab_ == MainTab::Performance) return 0;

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

        if (activeTab_ == MainTab::Services) {
            if (HitRect(rcTableBody_, mx, my)) {
                selectedRow_ = hitRowAtDipY(my);
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }

        if (activeTab_ == MainTab::Startup) {
            if (HitRect(rcTableBody_, mx, my)) {
                int idx = hitRowAtDipY(my);
                selectedRow_ = idx;
                if (idx >= 0 && static_cast<size_t>(idx) < filteredStartupIndices_.size() &&
                    mx >= rcTableBody_.right - 96.0f) {
                    auto& app = startupApps_[filteredStartupIndices_[idx]];
                    if (NtTelemetryCollector::SetStartupAppEnabled(app, !app.isEnabled)) {
                        app.isEnabled = !app.isEnabled;
                    }
                }
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }

        // Processes Tab Header Actions
        if (HitRect(rcBtnExpandAll_, mx, my)) {
            allExpanded_ = !allExpanded_;
            if (allExpanded_) grouper_.ExpandAll();
            else grouper_.CollapseAll();
            RebuildRowsOnly();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        if (HitRect(rcBtnViewMode_, mx, my)) {
            settings_.flatProcessView = !settings_.flatProcessView;
            ApplySettingsToAll(true);
            return 0;
        }

        if (HitRect(rcTableHeader_, mx, my)) {
            auto toggleSort = [&](SortColumn sc) {
                if (sortCol_ == sc) sortDesc_ = !sortDesc_;
                else { sortCol_ = sc; sortDesc_ = (sc != SortColumn::Name && sc != SortColumn::Pid); }
                RebuildRowsOnly();
                InvalidateRect(hwnd_, nullptr, FALSE);
            };
            SortColumn extraSort = (settings_.extraColumn == ExtraColumnMode::Handles) ? SortColumn::Handles :
                                   (settings_.extraColumn == ExtraColumnMode::Commit ? SortColumn::Commit : SortColumn::Threads);
            if (mx >= cols_.nameLeft && mx < cols_.nameRight - 130.0f) toggleSort(SortColumn::Name);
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
        if (draggingSearchSel_) {
            draggingSearchSel_ = false;
            ReleaseCapture();
        }
        if (draggingOpacitySlider_) {
            draggingOpacitySlider_ = false;
            ReleaseCapture();
            SaveAppSettings(settings_);
        }
        if (draggingWidthSlider_) {
            draggingWidthSlider_ = false;
            ReleaseCapture();
            if (overlay_.IsVisible() && !overlay_.IsClickThrough() && settings_.overlayPosX != INT32_MIN) {
                int ox = 0, oy = 0;
                if (overlay_.GetCurrentWindowPos(ox, oy)) {
                    settings_.overlayPosX = ox;
                    settings_.overlayPosY = oy;
                }
            }
            SaveAppSettings(settings_);
        }
        if (draggingScrollbar_) {
            draggingScrollbar_ = false;
            ReleaseCapture();
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return 0;

    case WM_LBUTTONDBLCLK: {
        float mx = 0.0f, my = 0.0f;
        clientToDip(lParam, mx, my);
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
        if (!HitRect(rcTableBody_, mx, my)) return 0;
        int rowIdx = hitRowAtDipY(my);
        if (rowIdx < 0) return 0;

        POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        ClientToScreen(hwnd_, &pt);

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
            FinalizeDashboardMetricSelection();
            settingsOpen_ = false;
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        if (ctrl && wParam == 'F') {
            FinalizeDashboardMetricSelection();
            settingsOpen_ = false;
            searchFocused_ = true;
            searchSelAnchor_ = 0;
            searchCaret_ = searchText_.size();
            EnsureSearchCaretVisible();
            ResetCaretBlink();
            if (activeTab_ == MainTab::Performance) SwitchTab(MainTab::Processes);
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
            if (activeTab_ == MainTab::Services) RefreshServicesData();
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
        // Clicking the top-right Close button minimizes to System Tray by default (never exits directly!)
        if (settings_.closeToTray) {
            MinimizeToTray();
            return 0;
        }
        DestroyWindow(hwnd_);
        return 0;

    case WM_DESTROY:
        UnregisterHotKey(hwnd_, kHotkeyOverlay);
        UnregisterHotKey(hwnd_, kHotkeyUnlock);
        RemoveTrayIcon();
        overlay_.Destroy();
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}
