#include "main_window_internal.h"

using namespace MwInternal;

namespace {
void DrawTabIcon(ID2D1RenderTarget* rt, ID2D1SolidColorBrush* brush, ID2D1StrokeStyle* stroke,
                 MainTab tab, float x, float y) {
    auto line = [&](float x0, float y0, float x1, float y1) {
        rt->DrawLine(D2D1::Point2F(x + x0, y + y0), D2D1::Point2F(x + x1, y + y1), brush, 1.5f, stroke);
    };
    switch (tab) {
    case MainTab::Processes:
        for (float dy : { -4.5f, 0.0f, 4.5f }) {
            line(-6, dy, -5, dy);
            line(-2, dy, 6, dy);
        }
        break;
    case MainTab::Performance:
        line(-7, 1, -4, 1);
        line(-4, 1, -1.5f, -6);
        line(-1.5f, -6, 1.5f, 6);
        line(1.5f, 6, 4, -1);
        line(4, -1, 7, -1);
        break;
    case MainTab::Services:
        for (float dy : { -3.5f, 3.5f }) {
            rt->DrawRoundedRectangle(D2D1::RoundedRect(
                D2D1::RectF(x - 6, y + dy - 2.5f, x + 6, y + dy + 2.5f), 1.5f, 1.5f), brush, 1.3f);
            line(-3.5f, dy, -2.5f, dy);
        }
        break;
    case MainTab::Startup:
        line(0, 2, 0, -6);
        line(0, -6, -4, -2);
        line(0, -6, 4, -2);
        line(-6, 2, -6, 5.5f);
        line(-6, 5.5f, 6, 5.5f);
        line(6, 5.5f, 6, 2);
        break;
    case MainTab::Recorder:
        rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x, y), 6, 6), brush, 1.4f);
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y), 2.8f, 2.8f), brush);
        break;
    }
}
} // namespace

void MainWindow::RenderNavToolbar(float W, float barY, float barH) {
    const float padX = 16.0f;
    const float midY = barY + barH * 0.5f;
    const float y0 = midY - 17.0f;
    const float y1 = midY + 17.0f;
    const wchar_t* tabLabels[5] = {
        I18n::Tr(I18n::S::TabProcesses),
        I18n::Tr(I18n::S::TabPerformance),
        I18n::Tr(I18n::S::TabServices),
        I18n::Tr(I18n::S::TabStartup),
        I18n::Tr(I18n::S::TabRecorder)
    };
    const uint8_t langIdx = I18n::ActiveLangIndex();
    float rx = W - padX;

    // Theme and settings
    rcBtnTheme_ = D2D1::RectF(rx - 32.0f, y0, rx, y1);
    rx = rcBtnTheme_.left - 6.0f;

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
    const float watchBtnW = std::ceil(MeasureTextWidthDip(watchLabel, fmtNav_.Get(), 160)) + 34.0f;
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
    const float ovBtnW = std::ceil(MeasureTextWidthDip(I18n::Tr(I18n::S::BtnOverlay), fmtNav_.Get(), 160)) + 40.0f;
    rcBtnOverlay_ = D2D1::RectF(rx - ovBtnW, y0, rx, y1);
    rx = rcBtnOverlay_.left - 10.0f;

    // Fit the navigation to the remaining space, including the optional unlock button.
    const int ids[] = { 1, 2, 11, 12, 27 };
    D2D1_RECT_F* tabs[] = { &rcTabProc_, &rcTabPerf_, &rcTabSvc_, &rcTabStartup_, &rcTabRecorder_ };
    float widths[5]{};
    float totalText = 0;
    for (int i = 0; i < 5; ++i) {
        widths[i] = std::ceil(MeasureTextWidthDip(tabLabels[i], fmtNav_.Get(), 160.0f));
        totalText += widths[i];
    }
    const bool compactOverlay = rx - padX - totalText < 175.0f;
    if (compactOverlay) {
        rcBtnOverlay_.left = rcBtnOverlay_.right - 34;
        rx = rcBtnOverlay_.left - 10;
    }
    const float available = rx - padX - totalText - 12.0f;
    const bool withIcons = available >= 350.0f;
    const float iconSpace = withIcons ? 20.0f : 0.0f;
    const float dotSpace = !withIcons && recorder_.IsActive() ? 12.0f : 0.0f;
    const float padding = std::clamp(std::floor((available - 130.0f - dotSpace) / 5) - iconSpace, 6.0f, 24.0f);
    float tx = padX;
    for (int i = 0; i < 5; ++i) {
        const auto tab = static_cast<MainTab>(i);
        const bool active = !settingsOpen_ && tab == activeTab_;
        const bool recording = tab == MainTab::Recorder && recorder_.IsActive();
        const float leading = iconSpace + (recording ? dotSpace : 0.0f);
        const float tabW = widths[i] + padding + leading;
        const auto rc = D2D1::RectF(tx, y0, tx + tabW, y1);
        *tabs[i] = rc;
        tx += tabW;
        if (active || hoveredBtnId_ == ids[i]) {
            brush_->SetColor(active ? theme_.accent : theme_.bgSurface);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 8, 8), brush_.Get());
        }
        const auto fg = active ? AccentContrastFg(theme_.accent) : theme_.textSecondary;
        const float left = rc.left + padding * 0.5f;
        if (withIcons) {
            brush_->SetColor(fg);
            DrawTabIcon(rt_, brush_.Get(), roundStroke_.Get(), tab, left + 7, midY);
        }
        if (recording) {
            const auto center = D2D1::Point2F(left + (withIcons ? 7.0f : 4.0f), midY);
            brush_->SetColor(recorder_.IsPaused() ? theme_.amber : theme_.red);
            rt_->FillEllipse(D2D1::Ellipse(center, 3.5f, 3.5f), brush_.Get());
        }
        if (fmtNav_) {
            fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(fg);
            rt_->DrawTextW(tabLabels[i], static_cast<UINT32>(std::wcslen(tabLabels[i])), fmtNav_.Get(),
                           D2D1::RectF(rc.left + leading, y0, rc.right, y1), brush_.Get());
        }
    }

    const float searchLeft = tx + 12.0f;
    const float searchRight = rx;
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
            const float space = rcTextArea.right - rcTextArea.left;
            float hintWidth = MeasureTextWidthDip(ph, fmtNav_.Get(), 512);
            if (hintWidth > space) {
                ph = I18n::Tr(I18n::S::SearchCompact);
                hintWidth = MeasureTextWidthDip(ph, fmtNav_.Get(), 512);
            }
            rt_->DrawTextW(ph, static_cast<UINT32>(std::wcslen(ph)), fmtNav_.Get(), rcTextArea, brush_.Get());

            if (!searchFocused_ && fmtBadge_ && space >= hintWidth + 56) {
                const auto key = D2D1::RectF(rcTextArea.right - 43, midY - 10, rcTextArea.right, midY + 10);
                brush_->SetColor(theme_.bgElevated);
                rt_->FillRoundedRectangle(D2D1::RoundedRect(key, 4, 4), brush_.Get());
                brush_->SetColor(theme_.borderSubtle);
                rt_->DrawRoundedRectangle(D2D1::RoundedRect(key, 4, 4), brush_.Get());
                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textMuted);
                rt_->DrawTextW(L"Ctrl+F", 6, fmtBadge_.Get(), key, brush_.Get());
            }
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
                        auto selection = theme_.accent;
                        selection.a = theme_.isDark ? 0.26f : 0.18f;
                        brush_->SetColor(selection);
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
            auto labelRc = rc;
            if (id == 3) {
                UiDraw::DrawIconPin(rt_, brush_.Get(), roundStroke_.Get(), rc.left + 15, midY, 1.15f, active, brush_->GetColor());
                labelRc.left += 16;
            } else if (id == 6 && !active) {
                const float cx = rc.left + 12;
                rt_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, midY), 5, 5), brush_.Get(), 1.3f);
                rt_->DrawLine(D2D1::Point2F(cx, midY - 3), D2D1::Point2F(cx, midY), brush_.Get(), 1.3f);
                rt_->DrawLine(D2D1::Point2F(cx, midY), D2D1::Point2F(cx + 2, midY + 1), brush_.Get(), 1.3f);
                labelRc.left += 15;
            }
            rt_->DrawTextW(text, static_cast<UINT32>(std::wcslen(text)), fmtNav_.Get(), labelRc, brush_.Get());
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
        if (!compactOverlay && fmtNav_) {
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
        if (active || pressed || hoveredBtnId_ == 10) {
            brush_->SetColor(active ? theme_.accentSoft : (pressed ? theme_.bgRowSelected : theme_.bgSurface));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtnSettings_, 7, 7), brush_.Get());
        }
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
        if (pressed || hoveredBtnId_ == 7) {
            brush_->SetColor(pressed ? theme_.bgRowSelected : theme_.bgSurface);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtnTheme_, 7, 7), brush_.Get());
        }
        UiDraw::DrawIconTheme(rt_, d2dFactory_.Get(), brush_.Get(), roundStroke_.Get(),
                              (rcBtnTheme_.left + rcBtnTheme_.right) * 0.5f,
                              (y0 + y1) * 0.5f, theme_.isDark, theme_.textSecondary);
    }
}

void MainWindow::RenderTopCards(float W, float topY, float cardH) {
    const float padX = 16.0f;
    const float cardW = (W - padX * 2.0f) / 4.0f;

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

    const auto band = D2D1::RoundedRect(D2D1::RectF(padX, topY, W - padX, topY + cardH), 11, 11);
    brush_->SetColor(theme_.bgSurface);
    rt_->FillRoundedRectangle(band, brush_.Get());
    brush_->SetColor(theme_.borderSubtle);
    rt_->DrawRoundedRectangle(band, brush_.Get(), 1);

    auto label = [&](std::wstring_view text, IDWriteTextFormat* fmt, float left, float right,
                     float center, const D2D1_COLOR_F& color) {
        if (!fmt || text.empty()) return;
        fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(color);
        rt_->DrawTextW(text.data(), static_cast<UINT32>(text.size()), fmt,
                       D2D1::RectF(left, center - 15, right, center + 15), brush_.Get());
    };

    for (int i = 0; i < 4; ++i) {
        const auto& spec = specs[i];
        const float x = padX + static_cast<float>(i) * cardW;
        const auto rc = D2D1::RectF(x, topY, x + cardW, topY + cardH);
        rcCards_[i] = rc;
        if (i > 0) {
            brush_->SetColor(theme_.borderSubtle);
            rt_->DrawLine(D2D1::Point2F(x, rc.top + 14), D2D1::Point2F(x, rc.bottom - 14), brush_.Get());
        }
        if (hoveredCard_ == i || spec.isActiveSort) {
            auto tint = spec.color;
            tint.a = (theme_.isDark ? 0.09f : 0.045f) + (hoveredCard_ == i ? 0.055f : 0.0f);
            brush_->SetColor(tint);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(
                D2D1::RectF(rc.left + 4, rc.top + 4, rc.right - 4, rc.bottom - 4), 8, 8), brush_.Get());
        }
        const float inset = cardW < 230 ? 12.0f : 17.0f;
        const float left = x + inset;
        const float right = rc.right - inset;
        const float cy = topY + cardH * 0.5f;
        const float titleY = topY + (cardH < 90 ? 16.0f : 20.0f);
        UiDraw::DrawMetricIcon(rt_, brush_.Get(), roundStroke_.Get(), settings_.dashboardMetrics[i],
                               left + 7, titleY, spec.color);
        label(spec.title, fmtCardTitle_.Get(), left + 21, right, titleY, theme_.textSecondary);
        float titleEnd = left + 21 + MeasureTextWidthDip(spec.title, fmtCardTitle_.Get(), cardW);
        if (spec.isActiveSort) {
            UiDraw::DrawIconArrowVertical(rt_, brush_.Get(), roundStroke_.Get(),
                                          titleEnd + 10, titleY, 4.0f, sortDesc_, spec.color);
            titleEnd += 16;
        }

        // Reserve space for the entire reading, even in fixed KB/s mode.
        const std::wstring_view value(spec.mainVal);
        const size_t split = value.find_first_of(L" %");
        const auto number = value.substr(0, split);
        auto unit = value.substr(number.size());
        if (unit.starts_with(L' ')) unit.remove_prefix(1);
        const float numberW = MeasureTextWidthDip(number, fmtCardValue_.Get(), cardW);
        const float unitX = left + numberW + 4;
        label(number, fmtCardValue_.Get(), left, right, cy - 1, theme_.textPrimary);
        label(unit, fmtGroupName_.Get(), unitX, right, cy + 3, theme_.textSecondary);
        label(spec.subVal, fmtCardSub_.Get(), left, right, rc.bottom - (cardH < 90 ? 15.0f : 18.0f), theme_.textMuted);

        const float valueEnd = unitX + MeasureTextWidthDip(unit, fmtGroupName_.Get(), cardW);
        const float chartLeft = std::max({ x + cardW * 0.48f, titleEnd + 10, valueEnd + 10 });
        if (right - chartLeft >= 34) {
            DrawSparkline(D2D1::RectF(chartLeft, titleY - 3, right - 4, rc.bottom - 32),
                          *spec.hist, histHead_, spec.fixedScale, spec.color, 0.24f);
        }
    }
}

void MainWindow::RenderStatusBar(float W, float barTop, float H) {
    const float padX = 16.0f;
    const float midY = (barTop + H) * 0.5f;
    const float btnH = 32.0f;
    const float btnY0 = midY - btnH * 0.5f;
    const float btnY1 = midY + btnH * 0.5f;
    const float btnGap = 8.0f;

    std::wstring leftText;
    bool showingHoverPath = false;
    if (!settingsOpen_ && hoveredRow_ >= 0) {
        if (activeTab_ == MainTab::Processes && static_cast<size_t>(hoveredRow_) < flatRows_.size()) {
            const auto& r = flatRows_[hoveredRow_];
            const auto& groups = grouper_.GetFullGroups();
            if (r.groupIndex < groups.size()) {
                const auto& g = groups[r.groupIndex];
                if (!r.isGroupHeader && r.memberIndex < g.members.size() && !g.members[r.memberIndex].FullPath().empty()) {
                    leftText = std::wstring(I18n::Tr(I18n::S::StatusPathPrefix)) + std::wstring(g.members[r.memberIndex].FullPath());
                    showingHoverPath = true;
                } else if (!g.iconExePath.empty()) {
                    leftText = std::wstring(I18n::Tr(I18n::S::StatusPathPrefix)) + g.iconExePath;
                    showingHoverPath = true;
                }
            }
        } else if (activeTab_ == MainTab::Services && static_cast<size_t>(hoveredRow_) < filteredServiceIndices_.size()) {
            const auto& svc = services_[filteredServiceIndices_[hoveredRow_]];
            leftText = svc.serviceName + L"  ·  " + svc.displayName;
            showingHoverPath = true;
        } else if (activeTab_ == MainTab::Startup && static_cast<size_t>(hoveredRow_) < filteredStartupIndices_.size()) {
            const auto& app = startupApps_[filteredStartupIndices_[hoveredRow_]];
            if (!app.command.empty()) {
                leftText = std::wstring(I18n::Tr(I18n::S::StatusPathPrefix)) + app.command;
                showingHoverPath = true;
            }
        }
    }

    double selfMb = static_cast<double>(sysSnap_.selfPrivateWorkingSet) / (1024.0 * 1024.0);
    wchar_t selfBuf[64];
    std::swprintf(selfBuf, 64, I18n::Tr(I18n::S::StatusSelfMemFmt), selfMb);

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
    if (!showingHoverPath) {
        leftText += L"  ·  ";
        leftText += selfBuf;
    }

    // Flush-right comfortable 32 DIP action buttons (far easier to hit than old 24 DIP corner pills!)
    float actionRight = W - padX;

    rcBtnRestart_   = D2D1::RectF(0, 0, 0, 0);
    rcBtnKill_      = D2D1::RectF(0, 0, 0, 0);
    rcBtnOpenLoc_   = D2D1::RectF(0, 0, 0, 0);
    rcBtnRecordRow_ = D2D1::RectF(0, 0, 0, 0);
    rcBtnSecAction_ = D2D1::RectF(0, 0, 0, 0);
    rcBtnRunTask_   = D2D1::RectF(0, 0, 0, 0);
    rcBtnUpdateBadge_ = D2D1::RectF(0, 0, 0, 0);

    enum class FooterTone : uint8_t { Neutral, Danger, Accent, Green, Amber };
    enum class FooterIcon : uint8_t { None, Kill, Restart, Folder, Record, Plus, Play, Ban };

    auto drawFooterBtn = [&](D2D1_RECT_F& outRc, int btnId, std::wstring_view label,
                             FooterTone tone, FooterIcon icon, bool activeToggle = false, float minW = 86.0f) {
        IDWriteTextFormat* fmt = fmtNav_ ? fmtNav_.Get() : fmtBadge_.Get();
        const bool hasIcon = (icon != FooterIcon::None);
        const float textW = std::ceil(MeasureTextWidthDip(label, fmt, 180.0f));
        const float iconBlock = hasIcon ? 18.0f : 0.0f;
        const float padH = 24.0f;
        const float w = std::max(minW, textW + iconBlock + padH);

        outRc = D2D1::RectF(actionRight - w, btnY0, actionRight, btnY1);
        actionRight = outRc.left - btnGap;

        const bool hov = (hoveredBtnId_ == btnId);
        const bool prs = (pressedBtnId_ == btnId);
        const bool hot = hov || prs;

        D2D1_COLOR_F bg = theme_.bgSurface;
        D2D1_COLOR_F brd = theme_.borderStrong;
        brd.a = theme_.isDark ? 0.24f : 0.22f;
        D2D1_COLOR_F fg = theme_.textPrimary;

        if (tone == FooterTone::Danger) {
            bg = hot ? theme_.red : theme_.redSoft;
            brd = theme_.red;
            if (!hot) brd.a = theme_.isDark ? 0.42f : 0.34f;
            fg = hot ? ColorHex(0xFFFFFF) : theme_.red;
        } else if (tone == FooterTone::Accent) {
            bg = hot ? theme_.accent : theme_.accentSoft;
            brd = hot ? theme_.accent : theme_.accentBorder;
            fg = hot ? AccentContrastFg(theme_.accent) : theme_.accent;
        } else if (tone == FooterTone::Green) {
            bg = hot ? theme_.green : theme_.greenSoft;
            brd = theme_.green;
            if (!hot) brd.a = theme_.isDark ? 0.42f : 0.34f;
            fg = hot ? ColorHex(0xFFFFFF) : theme_.green;
        } else if (tone == FooterTone::Amber) {
            bg = hot ? theme_.amber : theme_.amberSoft;
            brd = theme_.amber;
            if (!hot) brd.a = theme_.isDark ? 0.42f : 0.34f;
            fg = hot ? ColorHex(0xFFFFFF) : theme_.amber;
        } else {
            if (activeToggle) {
                bg = hot ? theme_.accentSoft : theme_.accentSoft;
                brd = theme_.accentBorder;
                fg = theme_.accent;
            } else {
                bg = prs ? theme_.bgRowSelected : (hov ? theme_.bgRowHover : theme_.bgSurface);
                if (hot) brd = theme_.borderStrong;
            }
        }

        brush_->SetColor(bg);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(outRc, 7.0f, 7.0f), brush_.Get());
        brush_->SetColor(brd);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(outRc, 7.0f, 7.0f), brush_.Get(), 1.0f);

        const float contentW = iconBlock + textW;
        const float startX = outRc.left + (w - contentW) * 0.5f;
        if (hasIcon) {
            const float icX = startX + 6.0f;
            switch (icon) {
            case FooterIcon::Kill:
                UiDraw::DrawIconKillCircle(rt_, brush_.Get(), roundStroke_.Get(), icX, midY, 5.6f, fg);
                break;
            case FooterIcon::Restart:
                UiDraw::DrawIconRestart(rt_, d2dFactory_.Get(), brush_.Get(), roundStroke_.Get(), icX, midY, 5.5f, fg);
                break;
            case FooterIcon::Folder:
                UiDraw::DrawIconFolder(rt_, d2dFactory_.Get(), brush_.Get(), roundStroke_.Get(), icX, midY, 5.6f, fg);
                break;
            case FooterIcon::Record:
                UiDraw::DrawIconRecordDot(rt_, brush_.Get(), icX, midY, 3.6f, activeToggle ? theme_.accent : theme_.red);
                break;
            case FooterIcon::Plus:
                UiDraw::DrawIconPlus(rt_, brush_.Get(), roundStroke_.Get(), icX, midY, 4.6f, fg);
                break;
            case FooterIcon::Play:
                UiDraw::DrawIconPlay(rt_, d2dFactory_.Get(), brush_.Get(), roundStroke_.Get(), icX, midY, 5.5f, fg);
                break;
            case FooterIcon::Ban:
                UiDraw::DrawIconBan(rt_, brush_.Get(), roundStroke_.Get(), icX, midY, 5.5f, fg);
                break;
            default:
                break;
            }
        }

        if (fmt) {
            fmt->SetTextAlignment(hasIcon ? DWRITE_TEXT_ALIGNMENT_LEADING : DWRITE_TEXT_ALIGNMENT_CENTER);
            fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(fg);
            D2D1_RECT_F textRc = hasIcon
                ? D2D1::RectF(startX + iconBlock, btnY0, outRc.right - 6.0f, btnY1)
                : outRc;
            rt_->DrawTextW(label.data(), static_cast<UINT32>(label.size()), fmt, textRc, brush_.Get());
        }
    };

    if (!settingsOpen_ && selectedRow_ >= 0 && activeTab_ == MainTab::Processes &&
        static_cast<size_t>(selectedRow_) < flatRows_.size()) {
        if (IsSelectedRowExplorer()) {
            drawFooterBtn(rcBtnRestart_, 19, I18n::Tr(I18n::S::BtnRestartTask), FooterTone::Accent, FooterIcon::Restart, false, 98.0f);
        } else {
            drawFooterBtn(rcBtnKill_, 8, I18n::Tr(I18n::S::BtnKillTask), FooterTone::Danger, FooterIcon::Kill, false, 98.0f);
        }

        drawFooterBtn(rcBtnOpenLoc_, 14, I18n::Tr(I18n::S::BtnOpenLoc), FooterTone::Neutral, FooterIcon::Folder, false, 94.0f);

        const bool queued = !selectedGroupKey_.empty() && recorder_.HasTarget(selectedGroupKey_);
        drawFooterBtn(rcBtnRecordRow_, 26, I18n::Tr(queued ? I18n::S::RecFooterAdded : I18n::S::RecFooterBtn),
                      FooterTone::Neutral, FooterIcon::Record, queued, 94.0f);
    } else if (!settingsOpen_ && selectedRow_ >= 0 && activeTab_ == MainTab::Services &&
               static_cast<size_t>(selectedRow_) < filteredServiceIndices_.size()) {
        const auto& svc = services_[filteredServiceIndices_[selectedRow_]];
        bool running = (svc.currentState == SERVICE_RUNNING);
        drawFooterBtn(rcBtnSecAction_, 18, I18n::Tr(running ? I18n::S::BtnSvcStop : I18n::S::BtnSvcStart),
                      running ? FooterTone::Danger : FooterTone::Green,
                      running ? FooterIcon::Kill : FooterIcon::Play, false, 96.0f);
    } else if (!settingsOpen_ && selectedRow_ >= 0 && activeTab_ == MainTab::Startup &&
               static_cast<size_t>(selectedRow_) < filteredStartupIndices_.size()) {
        const auto& app = startupApps_[filteredStartupIndices_[selectedRow_]];
        drawFooterBtn(rcBtnSecAction_, 18, I18n::Tr(app.isEnabled ? I18n::S::BtnStDisable : I18n::S::BtnStEnable),
                      app.isEnabled ? FooterTone::Amber : FooterTone::Green,
                      app.isEnabled ? FooterIcon::Ban : FooterIcon::Play, false, 88.0f);
        if (!app.exePath.empty()) {
            drawFooterBtn(rcBtnOpenLoc_, 14, I18n::Tr(I18n::S::BtnOpenLoc), FooterTone::Neutral, FooterIcon::Folder, false, 94.0f);
        }
    }

    // [运行新任务] button (strip leading "+ " because we render a crisp geometric Plus icon!)
    std::wstring_view runTxt = I18n::Tr(I18n::S::BtnRunTask);
    if (runTxt.starts_with(L"+ ")) runTxt.remove_prefix(2);
    drawFooterBtn(rcBtnRunTask_, 15, runTxt, FooterTone::Neutral, FooterIcon::Plus, false, 102.0f);

    // Clickable update badge in footer when a new GitHub release is detected (if width allows)
    UpdateStatus updSt = updater_.GetStatus();
    if (updSt.phase == UpdatePhase::Available && !updSt.latestTag.empty() && (actionRight - padX) > 260.0f) {
        wchar_t updTxt[64];
        std::swprintf(updTxt, 64, I18n::Tr(I18n::S::UpdFooterBadgeFmt), updSt.latestTag.c_str());
        drawFooterBtn(rcBtnUpdateBadge_, 17, updTxt, FooterTone::Green, FooterIcon::None, false, 96.0f);
    }

    if (fmtCardSub_) {
        fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(theme_.textMuted);
        rt_->DrawTextW(leftText.c_str(), static_cast<UINT32>(leftText.size()), fmtCardSub_.Get(),
                       D2D1::RectF(padX, barTop, std::max(padX + 60.0f, actionRight - 6.0f), H), brush_.Get());
    }
}

