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
            rcBtnRestart_ = D2D1::RectF(actionRight - 72.0f, midY - 12.0f, actionRight, midY + 12.0f);
            actionRight = rcBtnRestart_.left - 6.0f;
            bool activeHov = (hoveredBtnId_ == 19 || pressedBtnId_ == 19);
            brush_->SetColor(activeHov ? theme_.accent : theme_.accentSoft);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtnRestart_, 5.0f, 5.0f), brush_.Get());
            brush_->SetColor(activeHov ? theme_.accent : theme_.accentBorder);
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcBtnRestart_, 5.0f, 5.0f), brush_.Get(), 1.0f);
            if (fmtBadge_) {
                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(activeHov ? AccentContrastFg(theme_.accent) : theme_.accent);
                rt_->DrawTextW(rstTxt, static_cast<UINT32>(std::wcslen(rstTxt)), fmtBadge_.Get(), rcBtnRestart_, brush_.Get());
            }
        } else {
            const wchar_t* killTxt = I18n::Tr(I18n::S::BtnKillTask);
            rcBtnKill_ = D2D1::RectF(actionRight - 72.0f, midY - 12.0f, actionRight, midY + 12.0f);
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
        rcBtnOpenLoc_ = D2D1::RectF(actionRight - 70.0f, midY - 12.0f, actionRight, midY + 12.0f);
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
            rcBtnRecordRow_ = D2D1::RectF(actionRight - 70.0f, midY - 12.0f, actionRight, midY + 12.0f);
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
        rcBtnSecAction_ = D2D1::RectF(actionRight - 72.0f, midY - 12.0f, actionRight, midY + 12.0f);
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
        rcBtnSecAction_ = D2D1::RectF(actionRight - 64.0f, midY - 12.0f, actionRight, midY + 12.0f);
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
            rcBtnOpenLoc_ = D2D1::RectF(actionRight - 70.0f, midY - 12.0f, actionRight, midY + 12.0f);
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
    rcBtnRunTask_ = D2D1::RectF(actionRight - 92.0f, midY - 12.0f, actionRight, midY + 12.0f);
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
        rcBtnUpdateBadge_ = D2D1::RectF(actionRight - 96.0f, midY - 12.0f, actionRight, midY + 12.0f);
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

