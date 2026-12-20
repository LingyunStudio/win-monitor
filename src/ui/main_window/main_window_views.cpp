#include "main_window_internal.h"

using namespace MwInternal;

void MainWindow::RenderNavToolbar(float W, float barY, float barH) {
    const float padX = 16.0f;
    const float ctrlH = 32.0f;
    const float y0 = barY + (barH - ctrlH) * 0.5f;
    const float y1 = y0 + ctrlH;

    // 1. 5-Tab Segmented View Switcher (Native Fluent 2 recessed track + elevated active thumb)
    const wchar_t* tabLabels[5] = {
        I18n::Tr(I18n::S::TabProcesses),
        I18n::Tr(I18n::S::TabPerformance),
        I18n::Tr(I18n::S::TabServices),
        I18n::Tr(I18n::S::TabStartup),
        I18n::Tr(I18n::S::TabRecorder)
    };
    const uint8_t langIdx = I18n::ActiveLangIndex();
    float tabWs[5]{};
    float segW = 6.0f;
    const bool recActiveNow = recorder_.IsActive();
    for (int t = 0; t < 5; ++t) {
        float measured = fmtNav_ ? MeasureTextWidthDip(tabLabels[t], fmtNav_.Get(), 110.0f) : 44.0f;
        float pad = (langIdx >= 2) ? 16.0f : 22.0f;
        float minW = (langIdx >= 2) ? 48.0f : 52.0f;
        tabWs[t] = std::max(minW, measured + pad + ((t == 4 && recActiveNow) ? 10.0f : 0.0f));
        segW += tabWs[t];
    }
    D2D1_RECT_F rcSegTrack = D2D1::RectF(padX, y0, padX + segW, y1);
    brush_->SetColor(theme_.bgInput);
    rt_->FillRoundedRectangle(D2D1::RoundedRect(rcSegTrack, 7.0f, 7.0f), brush_.Get());

    float tx = rcSegTrack.left + 3.0f;
    rcTabProc_     = D2D1::RectF(tx, y0 + 3.0f, tx + tabWs[0], y1 - 3.0f); tx += tabWs[0];
    rcTabPerf_     = D2D1::RectF(tx, y0 + 3.0f, tx + tabWs[1], y1 - 3.0f); tx += tabWs[1];
    rcTabSvc_      = D2D1::RectF(tx, y0 + 3.0f, tx + tabWs[2], y1 - 3.0f); tx += tabWs[2];
    rcTabStartup_  = D2D1::RectF(tx, y0 + 3.0f, tx + tabWs[3], y1 - 3.0f); tx += tabWs[3];
    rcTabRecorder_ = D2D1::RectF(tx, y0 + 3.0f, rcSegTrack.right - 3.0f, y1 - 3.0f);

    auto drawSegTab = [&](int id, const D2D1_RECT_F& rc, const wchar_t* label, bool active, bool showRecDot = false) {
        if (active) {
            if (!theme_.isDark) {
                brush_->SetColor(ColorHex(0x000000, 0.06f));
                rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rc.left, rc.top + 1.0f, rc.right, rc.bottom + 1.0f), 5.0f, 5.0f), brush_.Get());
            }
            brush_->SetColor(theme_.isDark ? theme_.bgElevated : theme_.bgSurface);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 5.0f, 5.0f), brush_.Get());
            brush_->SetColor(theme_.borderSubtle);
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(rc, 5.0f, 5.0f), brush_.Get(), 1.0f);
        } else if (hoveredBtnId_ == id) {
            brush_->SetColor(theme_.isDark ? ColorHex(0xFFFFFF, 0.05f) : ColorHex(0x000000, 0.04f));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 5.0f, 5.0f), brush_.Get());
        }
        D2D1_RECT_F rcTxt = rc;
        if (showRecDot) {
            D2D1_COLOR_F dc = recorder_.IsPaused() ? theme_.amber : theme_.red;
            brush_->SetColor(dc);
            rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rc.left + 10.0f, (rc.top + rc.bottom) * 0.5f), 3.4f, 3.4f), brush_.Get());
            rcTxt.left += 10.0f;
        }
        if (fmtNav_) {
            fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(active ? theme_.textPrimary : theme_.textSecondary);
            rt_->DrawTextW(label, static_cast<UINT32>(std::wcslen(label)), fmtNav_.Get(), rcTxt, brush_.Get());
        }
    };
    drawSegTab(1,  rcTabProc_,     tabLabels[0], !settingsOpen_ && activeTab_ == MainTab::Processes);
    drawSegTab(2,  rcTabPerf_,     tabLabels[1], !settingsOpen_ && activeTab_ == MainTab::Performance);
    drawSegTab(11, rcTabSvc_,      tabLabels[2], !settingsOpen_ && activeTab_ == MainTab::Services);
    drawSegTab(12, rcTabStartup_,  tabLabels[3], !settingsOpen_ && activeTab_ == MainTab::Startup);
    drawSegTab(27, rcTabRecorder_, tabLabels[4], !settingsOpen_ && activeTab_ == MainTab::Recorder, recActiveNow);

    // 2. Right-Side Controls (Theme, Settings Gear, Refresh, Pinned Filter, Unlock, Overlay)
    float rx = W - padX;

    // Theme icon button (32x32)
    rcBtnTheme_ = D2D1::RectF(rx - 32.0f, y0, rx, y1);
    rx = rcBtnTheme_.left - 6.0f;

    // Settings Gear button (32x32)
    rcBtnSettings_ = D2D1::RectF(rx - 32.0f, y0, rx, y1);
    rx = rcBtnSettings_.left - 6.0f;

    // Refresh rate pill
    float rateW = (settings_.refreshIntervalMs == 0 && langIdx == 3) ? 66.0f : 56.0f;
    rcBtnRefreshRate_ = D2D1::RectF(rx - rateW, y0, rx, y1);
    rx = rcBtnRefreshRate_.left - 6.0f;

    // Pinned ("钉选") filter pill
    wchar_t watchLabel[64];
    if (grouper_.GetWatchedCount() > 0) {
        std::swprintf(watchLabel, 64, I18n::Tr(I18n::S::BtnPinnedOnlyFmt), grouper_.GetWatchedCount());
    } else {
        wcsncpy_s(watchLabel, I18n::Tr(I18n::S::BtnPinnedOnly), _TRUNCATE);
    }
    float watchBtnW = grouper_.GetWatchedCount() > 0 ? 96.0f : 74.0f;
    rcBtnOnlyWatched_ = D2D1::RectF(rx - watchBtnW, y0, rx, y1);
    rx = rcBtnOnlyWatched_.left - 6.0f;

    // Contextual Unlock click-through pill
    if (overlay_.IsVisible() && overlay_.IsClickThrough()) {
        rcBtnUnlockOverlay_ = D2D1::RectF(rx - 76.0f, y0, rx, y1);
        rx = rcBtnUnlockOverlay_.left - 6.0f;
    } else {
        rcBtnUnlockOverlay_ = D2D1::RectF(0, 0, 0, 0);
    }

    // Primary Desktop Floating Overlay Pill Button
    float ovBtnW = (langIdx == 2) ? 94.0f : ((langIdx == 3) ? 114.0f : 104.0f);
    rcBtnOverlay_ = D2D1::RectF(rx - ovBtnW, y0, rx, y1);
    rx = rcBtnOverlay_.left - 10.0f;

    // 3. Center Search Input Box (Native-feel TextBox with Mouse Selection, Caret & Horizontal Scroll)
    float searchLeft = rcSegTrack.right + 10.0f;
    float searchRight = std::max(searchLeft + 110.0f, rx);
    rcSearchBox_ = D2D1::RectF(searchLeft, y0, searchRight, y1);

    brush_->SetColor(theme_.bgSurface);
    rt_->FillRoundedRectangle(D2D1::RoundedRect(rcSearchBox_, 7.0f, 7.0f), brush_.Get());
    brush_->SetColor(searchFocused_ ? theme_.accent : theme_.borderSubtle);
    rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcSearchBox_, 7.0f, 7.0f), brush_.Get(), searchFocused_ ? 1.25f : 1.0f);

    UiDraw::DrawIconSearch(rt_, brush_.Get(), roundStroke_.Get(),
                           rcSearchBox_.left + 14.0f, (y0 + y1) * 0.5f, 5.8f,
                           searchFocused_ ? theme_.accent : theme_.textMuted);

    D2D1_RECT_F rcTextArea = GetSearchTextRect();
    if (!searchText_.empty()) {
        rcSearchClear_ = D2D1::RectF(rcSearchBox_.right - 24.0f, y0 + 5.0f, rcSearchBox_.right - 4.0f, y1 - 5.0f);
    } else {
        rcSearchClear_ = D2D1::RectF(0, 0, 0, 0);
    }

    if (fmtNav_) {
        rt_->PushAxisAlignedClip(rcTextArea, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        if (searchText_.empty()) {
            fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textMuted);
            const wchar_t* ph = (activeTab_ == MainTab::Services)
                ? I18n::Tr(I18n::S::SearchServices)
                : (activeTab_ == MainTab::Startup
                    ? I18n::Tr(I18n::S::SearchStartup)
                    : (activeTab_ == MainTab::Recorder
                        ? I18n::Tr(I18n::S::SearchRecorder)
                        : I18n::Tr(I18n::S::SearchProcesses)));
            rt_->DrawTextW(ph, static_cast<UINT32>(std::wcslen(ph)), fmtNav_.Get(), rcTextArea, brush_.Get());

            if (searchFocused_ && caretVisible_) {
                float cx = rcTextArea.left + 1.0f;
                brush_->SetColor(theme_.accent);
                rt_->DrawLine(D2D1::Point2F(cx, y0 + 7.5f), D2D1::Point2F(cx, y1 - 7.5f), brush_.Get(), 1.25f);
            }
        } else {
            ComPtr<IDWriteTextLayout> layout = CreateSearchTextLayout();
            if (layout) {
                DWRITE_TEXT_METRICS tm{};
                layout->GetMetrics(&tm);
                float textTop = (y0 + y1 - tm.height) * 0.5f;
                float drawX   = rcTextArea.left - searchScrollX_;

                // Draw calm editorial selection highlight behind selected range
                if (HasSearchSelection()) {
                    size_t selStart = std::min(searchSelAnchor_, searchCaret_);
                    size_t selLen   = std::max(searchSelAnchor_, searchCaret_) - selStart;
                    UINT32 actualCount = 0;
                    DWRITE_HIT_TEST_METRICS htm[4]{};
                    HRESULT hrHit = layout->HitTestTextRange(
                        static_cast<UINT32>(selStart), static_cast<UINT32>(selLen),
                        drawX, textTop, htm, 4, &actualCount);
                    if (SUCCEEDED(hrHit) && actualCount > 0) {
                        brush_->SetColor(theme_.isDark ? ColorHex(0xFFFFFF, 0.22f) : ColorHex(0x18181B, 0.14f));
                        for (UINT32 k = 0; k < actualCount; ++k) {
                            D2D1_RECT_F selRc = D2D1::RectF(
                                htm[k].left, y0 + 6.0f, htm[k].left + htm[k].width, y1 - 6.0f);
                            rt_->FillRoundedRectangle(D2D1::RoundedRect(selRc, 2.5f, 2.5f), brush_.Get());
                        }
                    }
                }

                // Draw crisp search query text
                brush_->SetColor(theme_.textPrimary);
                rt_->DrawTextLayout(D2D1::Point2F(drawX, textTop), layout.Get(), brush_.Get());

                // Draw crisp vertical caret at exact character offset
                if (searchFocused_ && caretVisible_) {
                    FLOAT ptX = 0.0f, ptY = 0.0f;
                    DWRITE_HIT_TEST_METRICS caretMetrics{};
                    if (SUCCEEDED(layout->HitTestTextPosition(
                            static_cast<UINT32>(std::min(searchCaret_, searchText_.size())),
                            FALSE, &ptX, &ptY, &caretMetrics))) {
                        float cx = drawX + ptX;
                        brush_->SetColor(theme_.accent);
                        rt_->DrawLine(D2D1::Point2F(cx, y0 + 7.5f), D2D1::Point2F(cx, y1 - 7.5f), brush_.Get(), 1.25f);
                    }
                }
            }
        }
        rt_->PopAxisAlignedClip();

        if (!searchText_.empty()) {
            if (hoveredBtnId_ == 16) {
                brush_->SetColor(theme_.bgRowHover);
                rt_->FillRoundedRectangle(D2D1::RoundedRect(rcSearchClear_, 4.0f, 4.0f), brush_.Get());
            }
            UiDraw::DrawIconClose(rt_, brush_.Get(), roundStroke_.Get(),
                                  (rcSearchClear_.left + rcSearchClear_.right) * 0.5f,
                                  (y0 + y1) * 0.5f, 3.5f,
                                  hoveredBtnId_ == 16 ? theme_.textPrimary : theme_.textSecondary);
        }
    }

    auto drawPillBtn = [&](int id, const D2D1_RECT_F& rc, const wchar_t* text, bool active, bool amberTone = false) {
        if (rc.right <= rc.left) return;
        bool pressed = (pressedBtnId_ == id);
        D2D1_COLOR_F bg = active ? (amberTone ? theme_.amberSoft : theme_.accentSoft) :
                          (pressed ? theme_.bgRowSelected : (hoveredBtnId_ == id ? theme_.bgRowHover : theme_.bgSurface));
        brush_->SetColor(bg);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 6.5f, 6.5f), brush_.Get());
        brush_->SetColor(active ? (amberTone ? ColorHex(0xB45309, 0.35f) : theme_.accentBorder) :
                         (pressed ? theme_.borderStrong : theme_.borderSubtle));
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(rc, 6.5f, 6.5f), brush_.Get(), 1.0f);

        if (fmtNav_) {
            fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(active ? (amberTone ? theme_.amber : theme_.accent) : (pressed ? theme_.textPrimary : theme_.textSecondary));
            rt_->DrawTextW(text, static_cast<UINT32>(std::wcslen(text)), fmtNav_.Get(), rc, brush_.Get());
        }
    };

    // Draw Overlay Button
    {
        bool ovActive = overlay_.IsVisible();
        bool pressed = (pressedBtnId_ == 4);
        brush_->SetColor(ovActive ? theme_.accentSoft :
                         (pressed ? theme_.bgRowSelected : (hoveredBtnId_ == 4 ? theme_.bgRowHover : theme_.bgSurface)));
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtnOverlay_, 6.5f, 6.5f), brush_.Get());
        brush_->SetColor(ovActive ? theme_.accentBorder : (pressed ? theme_.borderStrong : theme_.borderSubtle));
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcBtnOverlay_, 6.5f, 6.5f), brush_.Get(), 1.0f);

        D2D1_COLOR_F fg = ovActive ? theme_.accent : theme_.textPrimary;
        UiDraw::DrawIconOverlayPip(rt_, brush_.Get(),
                                   rcBtnOverlay_.left + 17.0f, (y0 + y1) * 0.5f, 6.0f, 4.6f, fg);
        if (fmtNav_) {
            fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(fg);
            const wchar_t* ovTxt = I18n::Tr(I18n::S::BtnOverlay);
            rt_->DrawTextW(ovTxt, static_cast<UINT32>(std::wcslen(ovTxt)), fmtNav_.Get(),
                           D2D1::RectF(rcBtnOverlay_.left + 29.0f, y0, rcBtnOverlay_.right - 5.0f, y1), brush_.Get());
        }
    }

    if (rcBtnUnlockOverlay_.right > rcBtnUnlockOverlay_.left) {
        drawPillBtn(9, rcBtnUnlockOverlay_, I18n::Tr(I18n::S::BtnUnlockOverlay), true, true);
    }
    drawPillBtn(3, rcBtnOnlyWatched_, watchLabel, onlyWatchedFilter_);

    const wchar_t* rateStr = (settings_.refreshIntervalMs == 0) ? I18n::Tr(I18n::S::BtnPaused) :
                             (settings_.refreshIntervalMs == 500 ? L"0.5s" :
                             (settings_.refreshIntervalMs == 1000 ? L"1.0s" : L"2.0s"));
    drawPillBtn(6, rcBtnRefreshRate_, rateStr, settings_.refreshIntervalMs == 0, true);

    // Settings Gear Vector Button
    {
        bool active = settingsOpen_;
        bool pressed = (pressedBtnId_ == 10);
        brush_->SetColor(active ? theme_.accentSoft : (pressed ? theme_.bgRowSelected : (hoveredBtnId_ == 10 ? theme_.bgRowHover : theme_.bgSurface)));
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtnSettings_, 6.5f, 6.5f), brush_.Get());
        brush_->SetColor(active ? theme_.accentBorder : (pressed ? theme_.borderStrong : theme_.borderSubtle));
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcBtnSettings_, 6.5f, 6.5f), brush_.Get(), 1.0f);
        UiDraw::DrawIconSettings(rt_, d2dFactory_.Get(), brush_.Get(), roundStroke_.Get(),
                                 (rcBtnSettings_.left + rcBtnSettings_.right) * 0.5f,
                                 (y0 + y1) * 0.5f, 6.5f, active ? theme_.accent : theme_.textSecondary);
        if (updater_.GetStatus().phase == UpdatePhase::Available) {
            brush_->SetColor(theme_.green);
            rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rcBtnSettings_.right - 6.0f, rcBtnSettings_.top + 6.0f), 3.0f, 3.0f), brush_.Get());
        }
    }

    // Theme Vector Button
    {
        bool pressed = (pressedBtnId_ == 7);
        brush_->SetColor(pressed ? theme_.bgRowSelected : (hoveredBtnId_ == 7 ? theme_.bgRowHover : theme_.bgSurface));
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtnTheme_, 6.5f, 6.5f), brush_.Get());
        brush_->SetColor(pressed ? theme_.borderStrong : theme_.borderSubtle);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcBtnTheme_, 6.5f, 6.5f), brush_.Get(), 1.0f);
        UiDraw::DrawIconTheme(rt_, d2dFactory_.Get(), brush_.Get(), roundStroke_.Get(),
                              (rcBtnTheme_.left + rcBtnTheme_.right) * 0.5f,
                              (y0 + y1) * 0.5f, theme_.isDark, theme_.textSecondary);
    }
}

void MainWindow::RenderTopCards(float W, float topY, float cardH) {
    const float padX = 16.0f;
    const float gap = 12.0f;
    const float cardW = (W - padX * 2.0f - gap * 3.0f) / 4.0f;

    struct CardSpec {
        const wchar_t* title;
        std::wstring mainVal;
        std::wstring subVal;
        D2D1_COLOR_F color;
        const std::array<float, 60>* hist;
        float fixedScale;
        bool isActiveSort;
    };

    auto makeCardSpec = [&](MetricKind kind) -> CardSpec {
        wchar_t buf[96]{};
        switch (kind) {
        case MetricKind::Cpu:
            std::swprintf(buf, 96, I18n::Tr(I18n::S::CpuSubFmt), sysSnap_.logicalCoreCount, sysSnap_.kernelCpuPercent);
            return { I18n::Tr(I18n::S::MetricCpu), FormatPercent(sysSnap_.totalCpuPercent, settings_.showDecimals), buf,
                     theme_.chartBlue, &histCpu_, 100.0f,
                     activeTab_ == MainTab::Processes && sortCol_ == SortColumn::Cpu };

        case MetricKind::Memory: {
            std::swprintf(buf, 96, L"%.1f / %.1f GB",
                          static_cast<double>(sysSnap_.memUsedBytes) / (1024.0 * 1024.0 * 1024.0),
                          static_cast<double>(sysSnap_.memTotalBytes) / (1024.0 * 1024.0 * 1024.0));
            return { I18n::Tr(I18n::S::MetricMem),
                     FormatPercent(sysSnap_.memUsagePercent, settings_.showDecimals), buf,
                     theme_.purple, &histMem_, 100.0f,
                     activeTab_ == MainTab::Processes && sortCol_ == SortColumn::Memory };
        }

        case MetricKind::Disk: {
            if (sysSnap_.disks.size() > 1) {
                std::swprintf(buf, 96, I18n::Tr(I18n::S::DiskSubMultiFmt),
                              sysSnap_.disks.size(),
                              FormatCompactRate(sysSnap_.diskReadBytesPerSec).c_str(),
                              FormatCompactRate(sysSnap_.diskWriteBytesPerSec).c_str());
            } else if (sysSnap_.disks.size() == 1 && !sysSnap_.disks[0].driveLetters.empty()) {
                std::swprintf(buf, 96, I18n::Tr(I18n::S::DiskSubSingleFmt),
                              sysSnap_.disks[0].driveLetters.c_str(),
                              FormatCompactRate(sysSnap_.diskReadBytesPerSec).c_str(),
                              FormatCompactRate(sysSnap_.diskWriteBytesPerSec).c_str());
            } else {
                std::swprintf(buf, 96, I18n::Tr(I18n::S::DiskSubPlainFmt),
                              FormatCompactRate(sysSnap_.diskReadBytesPerSec).c_str(),
                              FormatCompactRate(sysSnap_.diskWriteBytesPerSec).c_str());
            }
            return { I18n::Tr(I18n::S::MetricDisk),
                     FormatCompactRate(sysSnap_.diskReadBytesPerSec + sysSnap_.diskWriteBytesPerSec),
                     buf, theme_.green, &histDiskTotal_, 0.0f,
                     activeTab_ == MainTab::Processes && sortCol_ == SortColumn::DiskIo };
        }

        case MetricKind::Network:
            std::swprintf(buf, 96, I18n::Tr(I18n::S::NetSubFmt),
                          FormatCompactRate(sysSnap_.netRecvBytesPerSec, settings_.netUnitMode).c_str(),
                          FormatCompactRate(sysSnap_.netSendBytesPerSec, settings_.netUnitMode).c_str());
            return { I18n::Tr(I18n::S::MetricNet),
                     FormatCompactRate(sysSnap_.netRecvBytesPerSec + sysSnap_.netSendBytesPerSec, settings_.netUnitMode),
                     buf, theme_.amber, &histNetTotal_, 0.0f, false };

        case MetricKind::Gpu: {
            std::wstring val = sysSnap_.gpuAvailable
                ? FormatPercent(sysSnap_.gpuUsagePercent, settings_.showDecimals)
                : I18n::Tr(I18n::S::GpuUnavailable);
            if (sysSnap_.gpuAvailable && sysSnap_.gpuVramTotalBytes > 0) {
                std::swprintf(buf, 96, I18n::Tr(I18n::S::GpuVramSubFmt),
                              static_cast<double>(sysSnap_.gpuVramUsedBytes) / (1024.0 * 1024.0 * 1024.0),
                              static_cast<double>(sysSnap_.gpuVramTotalBytes) / (1024.0 * 1024.0 * 1024.0));
            } else if (sysSnap_.gpuAvailable && !sysSnap_.gpuName.empty()) {
                wcsncpy_s(buf, sysSnap_.gpuName.c_str(), _TRUNCATE);
            } else {
                wcsncpy_s(buf, I18n::Tr(I18n::S::GpuNoHardware), _TRUNCATE);
            }
            return { I18n::Tr(I18n::S::MetricGpu), val, buf,
                     theme_.cyan, &histGpu_, 100.0f, false };
        }
        }
        return { I18n::Tr(I18n::S::MetricCpu), L"0%", L"", theme_.chartBlue, &histCpu_, 100.0f, false };
    };

    CardSpec specs[4] = {
        makeCardSpec(settings_.dashboardMetrics[0]),
        makeCardSpec(settings_.dashboardMetrics[1]),
        makeCardSpec(settings_.dashboardMetrics[2]),
        makeCardSpec(settings_.dashboardMetrics[3])
    };

    for (int i = 0; i < 4; ++i) {
        float x = padX + static_cast<float>(i) * (cardW + gap);
        D2D1_RECT_F rc = D2D1::RectF(x, topY, x + cardW, topY + cardH);
        rcCards_[i] = rc;

        // Calm native elevation shadow
        if (!theme_.isDark) {
            brush_->SetColor(ColorHex(0x000000, 0.035f));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rc.left + 0.5f, rc.top + 1.5f, rc.right - 0.5f, rc.bottom + 1.2f), 8.0f, 8.0f), brush_.Get());
        }

        brush_->SetColor(hoveredCard_ == i ? theme_.bgElevated : theme_.bgSurface);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 8.0f, 8.0f), brush_.Get());

        // Clean borderless sparkline floating gently on the right side of the card
        float splitX = rc.left + cardW * 0.55f;
        D2D1_RECT_F rcChart = D2D1::RectF(splitX, rc.top + 12.0f, rc.right - 12.0f, rc.bottom - 24.0f);
        if (rcChart.right - rcChart.left >= 44.0f) {
            DrawSparkline(rcChart, *specs[i].hist, histHead_, specs[i].fixedScale, specs[i].color, 0.13f);
            brush_->SetColor(theme_.borderSubtle);
            rt_->DrawLine(D2D1::Point2F(rcChart.left, rcChart.bottom), D2D1::Point2F(rcChart.right, rcChart.bottom), brush_.Get(), 1.0f);
        }

        // Calm neutral card outline (no rainbow perimeter borders!)
        brush_->SetColor(hoveredCard_ == i ? theme_.borderStrong : theme_.borderSubtle);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(rc, 8.0f, 8.0f), brush_.Get(), 1.0f);

        // Subtle Win11-style bottom indicator bar ONLY for active sorted card
        if (specs[i].isActiveSort) {
            brush_->SetColor(theme_.accent);
            rt_->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(rc.left + 14.0f, rc.bottom - 2.5f, rc.right - 14.0f, rc.bottom - 0.5f), 1.0f, 1.0f),
                brush_.Get());
        }

        float textRight = (rcChart.right - rcChart.left >= 44.0f) ? (splitX - 6.0f) : (rc.right - 12.0f);

        if (fmtCardTitle_) {
            fmtCardTitle_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtCardTitle_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(specs[i].isActiveSort ? theme_.accent : theme_.textSecondary);
            rt_->DrawTextW(specs[i].title, static_cast<UINT32>(std::wcslen(specs[i].title)), fmtCardTitle_.Get(),
                           D2D1::RectF(rc.left + 13.0f, rc.top + 8.0f, textRight, rc.top + 25.0f), brush_.Get());
        }
        if (fmtCardValue_) {
            fmtCardValue_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtCardValue_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textPrimary);
            rt_->DrawTextW(specs[i].mainVal.c_str(), static_cast<UINT32>(specs[i].mainVal.size()), fmtCardValue_.Get(),
                           D2D1::RectF(rc.left + 13.0f, rc.top + 26.0f, textRight, rc.top + 53.0f), brush_.Get());
        }
        if (fmtCardSub_) {
            fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textMuted);
            rt_->DrawTextW(specs[i].subVal.c_str(), static_cast<UINT32>(specs[i].subVal.size()), fmtCardSub_.Get(),
                           D2D1::RectF(rc.left + 13.0f, rc.bottom - 22.0f, rc.right - 12.0f, rc.bottom - 6.0f), brush_.Get());
        }
    }
}

void MainWindow::RenderStatusBar(float W, float barTop, float H) {
    const float padX = 16.0f;
    const float midY = (barTop + H) * 0.5f;

    std::wstring leftText;
    if (!settingsOpen_ && hoveredRow_ >= 0) {
        if (activeTab_ == MainTab::Processes && static_cast<size_t>(hoveredRow_) < flatRows_.size()) {
            const auto& r = flatRows_[hoveredRow_];
            const auto& groups = grouper_.GetFullGroups();
            if (r.groupIndex < groups.size()) {
                const auto& g = groups[r.groupIndex];
                if (!r.isGroupHeader && r.memberIndex < g.members.size() && !g.members[r.memberIndex].FullPath().empty()) {
                    leftText = std::wstring(I18n::Tr(I18n::S::StatusPathPrefix)) + std::wstring(g.members[r.memberIndex].FullPath());
                } else if (!g.iconExePath.empty()) {
                    leftText = std::wstring(I18n::Tr(I18n::S::StatusPathPrefix)) + g.iconExePath;
                }
            }
        } else if (activeTab_ == MainTab::Services && static_cast<size_t>(hoveredRow_) < filteredServiceIndices_.size()) {
            const auto& svc = services_[filteredServiceIndices_[hoveredRow_]];
            leftText = svc.serviceName + L"  ·  " + svc.displayName;
        } else if (activeTab_ == MainTab::Startup && static_cast<size_t>(hoveredRow_) < filteredStartupIndices_.size()) {
            const auto& app = startupApps_[filteredStartupIndices_[hoveredRow_]];
            if (!app.command.empty()) {
                leftText = std::wstring(I18n::Tr(I18n::S::StatusPathPrefix)) + app.command;
            }
        }
    }
    if (leftText.empty()) {
        wchar_t leftBuf[192];
        if (settingsOpen_) {
            wcsncpy_s(leftBuf, I18n::Tr(I18n::S::StatusSettingsSaved), _TRUNCATE);
        } else if (activeTab_ == MainTab::Services) {
            std::swprintf(leftBuf, 192, I18n::Tr(I18n::S::StatusSvcFmt),
                          services_.size(), filteredServiceIndices_.size());
        } else if (activeTab_ == MainTab::Startup) {
            std::swprintf(leftBuf, 192, I18n::Tr(I18n::S::StatusStFmt),
                          startupApps_.size());
        } else if (activeTab_ == MainTab::Recorder) {
            std::swprintf(leftBuf, 192, I18n::Tr(I18n::S::RecStatusBarFmt),
                          recorder_.GetDraftTargets().size(),
                          recorder_.GetHistorySessions().size());
        } else {
            std::swprintf(leftBuf, 192,
                          I18n::Tr(I18n::S::StatusProcFmt),
                          sysSnap_.totalProcesses,
                          grouper_.GetFullGroups().size(),
                          grouper_.GetWatchedCount());
        }
        leftText = leftBuf;
    }

    // Quiet self memory readout on Footer Right (no decorative online-status dot)
    double selfMb = static_cast<double>(sysSnap_.selfPrivateWorkingSet) / (1024.0 * 1024.0);
    wchar_t selfBuf[64];
    std::swprintf(selfBuf, 64, I18n::Tr(I18n::S::StatusSelfMemFmt), selfMb);

    float selfRight = W - padX;
    float selfLeft  = selfRight - 118.0f;

    if (fmtCardSub_) {
        fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
        fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(theme_.textMuted);
        rt_->DrawTextW(selfBuf, static_cast<UINT32>(std::wcslen(selfBuf)), fmtCardSub_.Get(),
                       D2D1::RectF(selfLeft, barTop, selfRight, H), brush_.Get());
    }

    float actionRight = selfLeft - 10.0f;

    // Contextual row action pills when a row is selected in Processes / Services / Startup
    rcBtnRestart_   = D2D1::RectF(0, 0, 0, 0);
    rcBtnKill_      = D2D1::RectF(0, 0, 0, 0);
    rcBtnOpenLoc_   = D2D1::RectF(0, 0, 0, 0);
    rcBtnRecordRow_ = D2D1::RectF(0, 0, 0, 0);
    rcBtnSecAction_ = D2D1::RectF(0, 0, 0, 0);

    if (!settingsOpen_ && selectedRow_ >= 0 && activeTab_ == MainTab::Processes &&
        static_cast<size_t>(selectedRow_) < flatRows_.size()) {
        if (IsSelectedRowExplorer()) {
            const wchar_t* rstTxt = I18n::Tr(I18n::S::BtnRestartTask);
            rcBtnRestart_ = D2D1::RectF(actionRight - 72.0f, midY - 10.5f, actionRight, midY + 10.5f);
            actionRight = rcBtnRestart_.left - 6.0f;
            bool activeHov = (hoveredBtnId_ == 19 || pressedBtnId_ == 19);
            brush_->SetColor(activeHov ? theme_.accent : theme_.accentSoft);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtnRestart_, 5.0f, 5.0f), brush_.Get());
            brush_->SetColor(activeHov ? theme_.accent : theme_.accentBorder);
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcBtnRestart_, 5.0f, 5.0f), brush_.Get(), 1.0f);
            if (fmtBadge_) {
                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                float lum = 0.299f * theme_.accent.r + 0.587f * theme_.accent.g + 0.114f * theme_.accent.b;
                brush_->SetColor(activeHov ? ((lum > 0.58f) ? ColorHex(0x111317) : ColorHex(0xFFFFFF)) : theme_.accent);
                rt_->DrawTextW(rstTxt, static_cast<UINT32>(std::wcslen(rstTxt)), fmtBadge_.Get(), rcBtnRestart_, brush_.Get());
            }
        } else {
            const wchar_t* killTxt = I18n::Tr(I18n::S::BtnKillTask);
            rcBtnKill_ = D2D1::RectF(actionRight - 72.0f, midY - 10.5f, actionRight, midY + 10.5f);
            actionRight = rcBtnKill_.left - 6.0f;
            brush_->SetColor((hoveredBtnId_ == 8 || pressedBtnId_ == 8) ? theme_.red : theme_.redSoft);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtnKill_, 5.0f, 5.0f), brush_.Get());
            if (fmtBadge_) {
                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor((hoveredBtnId_ == 8 || pressedBtnId_ == 8) ? ColorHex(0xFFFFFF) : theme_.red);
                rt_->DrawTextW(killTxt, static_cast<UINT32>(std::wcslen(killTxt)), fmtBadge_.Get(), rcBtnKill_, brush_.Get());
            }
        }

        const wchar_t* locTxt = I18n::Tr(I18n::S::BtnOpenLoc);
        rcBtnOpenLoc_ = D2D1::RectF(actionRight - 70.0f, midY - 10.5f, actionRight, midY + 10.5f);
        actionRight = rcBtnOpenLoc_.left - 6.0f;
        brush_->SetColor(pressedBtnId_ == 14 ? theme_.bgRowSelected : (hoveredBtnId_ == 14 ? theme_.bgRowHover : theme_.bgSurface));
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtnOpenLoc_, 5.0f, 5.0f), brush_.Get());
        brush_->SetColor(theme_.borderSubtle);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcBtnOpenLoc_, 5.0f, 5.0f), brush_.Get(), 1.0f);
        if (fmtBadge_) {
            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textSecondary);
            rt_->DrawTextW(locTxt, static_cast<UINT32>(std::wcslen(locTxt)), fmtBadge_.Get(), rcBtnOpenLoc_, brush_.Get());
        }

        // Contextual [录制图表 / 已选录制] pill for quick single-app chart recording
        {
            const bool queued = !selectedGroupKey_.empty() && recorder_.HasTarget(selectedGroupKey_);
            const wchar_t* recTxt = I18n::Tr(queued ? I18n::S::RecFooterAdded : I18n::S::RecFooterBtn);
            rcBtnRecordRow_ = D2D1::RectF(actionRight - 70.0f, midY - 10.5f, actionRight, midY + 10.5f);
            actionRight = rcBtnRecordRow_.left - 6.0f;
            bool hov = (hoveredBtnId_ == 26 || pressedBtnId_ == 26);
            brush_->SetColor(queued ? theme_.accentSoft : (hov ? theme_.bgRowHover : theme_.bgSurface));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtnRecordRow_, 5.0f, 5.0f), brush_.Get());
            brush_->SetColor(queued ? theme_.accentBorder : (hov ? theme_.borderStrong : theme_.borderSubtle));
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcBtnRecordRow_, 5.0f, 5.0f), brush_.Get(), 1.0f);
            if (fmtBadge_) {
                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(queued ? theme_.accent : theme_.textSecondary);
                rt_->DrawTextW(recTxt, static_cast<UINT32>(std::wcslen(recTxt)), fmtBadge_.Get(), rcBtnRecordRow_, brush_.Get());
            }
        }
    } else if (!settingsOpen_ && selectedRow_ >= 0 && activeTab_ == MainTab::Services &&
               static_cast<size_t>(selectedRow_) < filteredServiceIndices_.size()) {
        const auto& svc = services_[filteredServiceIndices_[selectedRow_]];
        bool running = (svc.currentState == SERVICE_RUNNING);
        const wchar_t* actTxt = I18n::Tr(running ? I18n::S::BtnSvcStop : I18n::S::BtnSvcStart);
        rcBtnSecAction_ = D2D1::RectF(actionRight - 72.0f, midY - 10.5f, actionRight, midY + 10.5f);
        actionRight = rcBtnSecAction_.left - 6.0f;
        bool activeHov = (hoveredBtnId_ == 18 || pressedBtnId_ == 18);
        brush_->SetColor(running ? (activeHov ? theme_.red : theme_.redSoft) : (activeHov ? theme_.green : theme_.greenSoft));
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtnSecAction_, 5.0f, 5.0f), brush_.Get());
        if (fmtBadge_) {
            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(activeHov ? ColorHex(0xFFFFFF) : (running ? theme_.red : theme_.green));
            rt_->DrawTextW(actTxt, static_cast<UINT32>(std::wcslen(actTxt)), fmtBadge_.Get(), rcBtnSecAction_, brush_.Get());
        }
    } else if (!settingsOpen_ && selectedRow_ >= 0 && activeTab_ == MainTab::Startup &&
               static_cast<size_t>(selectedRow_) < filteredStartupIndices_.size()) {
        const auto& app = startupApps_[filteredStartupIndices_[selectedRow_]];
        const wchar_t* actTxt = I18n::Tr(app.isEnabled ? I18n::S::BtnStDisable : I18n::S::BtnStEnable);
        rcBtnSecAction_ = D2D1::RectF(actionRight - 64.0f, midY - 10.5f, actionRight, midY + 10.5f);
        actionRight = rcBtnSecAction_.left - 6.0f;
        bool activeHov = (hoveredBtnId_ == 18 || pressedBtnId_ == 18);
        brush_->SetColor(app.isEnabled ? (activeHov ? theme_.amber : theme_.amberSoft) : (activeHov ? theme_.green : theme_.greenSoft));
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtnSecAction_, 5.0f, 5.0f), brush_.Get());
        if (fmtBadge_) {
            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(activeHov ? ColorHex(0xFFFFFF) : (app.isEnabled ? theme_.amber : theme_.green));
            rt_->DrawTextW(actTxt, static_cast<UINT32>(std::wcslen(actTxt)), fmtBadge_.Get(), rcBtnSecAction_, brush_.Get());
        }
        if (!app.exePath.empty()) {
            const wchar_t* locTxt = I18n::Tr(I18n::S::BtnOpenLoc);
            rcBtnOpenLoc_ = D2D1::RectF(actionRight - 70.0f, midY - 10.5f, actionRight, midY + 10.5f);
            actionRight = rcBtnOpenLoc_.left - 6.0f;
            brush_->SetColor(pressedBtnId_ == 14 ? theme_.bgRowSelected : (hoveredBtnId_ == 14 ? theme_.bgRowHover : theme_.bgSurface));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtnOpenLoc_, 5.0f, 5.0f), brush_.Get());
            brush_->SetColor(theme_.borderSubtle);
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcBtnOpenLoc_, 5.0f, 5.0f), brush_.Get(), 1.0f);
            if (fmtBadge_) {
                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textSecondary);
                rt_->DrawTextW(locTxt, static_cast<UINT32>(std::wcslen(locTxt)), fmtBadge_.Get(), rcBtnOpenLoc_, brush_.Get());
            }
        }
    }

    // [运行新任务] Task Manager button in footer
    const wchar_t* runTxt = I18n::Tr(I18n::S::BtnRunTask);
    rcBtnRunTask_ = D2D1::RectF(actionRight - 92.0f, midY - 10.5f, actionRight, midY + 10.5f);
    actionRight = rcBtnRunTask_.left - 10.0f;
    brush_->SetColor(hoveredBtnId_ == 15 ? theme_.accentSoft : theme_.bgSurface);
    rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtnRunTask_, 5.0f, 5.0f), brush_.Get());
    brush_->SetColor(hoveredBtnId_ == 15 ? theme_.accentBorder : theme_.borderSubtle);
    rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcBtnRunTask_, 5.0f, 5.0f), brush_.Get(), 1.0f);
    if (fmtBadge_) {
        fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(hoveredBtnId_ == 15 ? theme_.accent : theme_.textSecondary);
        rt_->DrawTextW(runTxt, static_cast<UINT32>(std::wcslen(runTxt)), fmtBadge_.Get(), rcBtnRunTask_, brush_.Get());
    }

    // Subtle clickable update badge in footer when a new GitHub release is detected
    UpdateStatus updSt = updater_.GetStatus();
    if (updSt.phase == UpdatePhase::Available && !updSt.latestTag.empty()) {
        wchar_t updTxt[64];
        std::swprintf(updTxt, 64, I18n::Tr(I18n::S::UpdFooterBadgeFmt), updSt.latestTag.c_str());
        rcBtnUpdateBadge_ = D2D1::RectF(actionRight - 96.0f, midY - 10.5f, actionRight, midY + 10.5f);
        actionRight = rcBtnUpdateBadge_.left - 8.0f;
        brush_->SetColor(hoveredBtnId_ == 17 ? theme_.green : theme_.greenSoft);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtnUpdateBadge_, 5.0f, 5.0f), brush_.Get());
        if (fmtBadge_) {
            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(hoveredBtnId_ == 17 ? ColorHex(0xFFFFFF) : theme_.green);
            rt_->DrawTextW(updTxt, static_cast<UINT32>(std::wcslen(updTxt)), fmtBadge_.Get(), rcBtnUpdateBadge_, brush_.Get());
        }
    } else {
        rcBtnUpdateBadge_ = D2D1::RectF(0, 0, 0, 0);
    }

    if (fmtCardSub_) {
        fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(theme_.textMuted);
        rt_->DrawTextW(leftText.c_str(), static_cast<UINT32>(leftText.size()), fmtCardSub_.Get(),
                       D2D1::RectF(padX, barTop, std::max(padX + 60.0f, actionRight), H), brush_.Get());
    }
}

