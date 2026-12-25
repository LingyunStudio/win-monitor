#include "main_window_internal.h"

using namespace MwInternal;

namespace {
I18n::S TabLabel(MainTab tab) {
    static constexpr I18n::S labels[] = {
        I18n::S::TabProcesses, I18n::S::TabPerformance, I18n::S::TabNetwork,
        I18n::S::TabServices,  I18n::S::TabStartup,     I18n::S::TabRecorder
    };
    return labels[static_cast<size_t>(tab)];
}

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
    case MainTab::Network:
        rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x, y), 6.0f, 6.0f), brush, 1.35f);
        rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x, y), 2.7f, 6.0f), brush, 1.2f);
        line(-5.7f, 0.0f, 5.7f, 0.0f);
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

void MainWindow::RenderSidebar(float railW, float topY, float H, bool compact) {
    const float itemL = compact ? 8.0f : 9.0f;
    const float itemR = compact ? (railW - 8.0f) : (railW - 3.0f);
    const float itemH = 34.0f;
    const float itemGap = 3.0f;
    const float brandH = 34.0f;

    auto drawNavItemShell = [&](const D2D1_RECT_F& rc, bool active, bool hov, bool prs) {
        if (active) {
            if (!theme_.isDark) {
                UiDraw::DrawCardShadow(rt_, brush_.Get(), rc, 8.0f, false);
            }
            brush_->SetColor(theme_.isDark ? theme_.bgElevated : theme_.bgSurface);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 8.0f, 8.0f), brush_.Get());
            brush_->SetColor(theme_.borderSubtle);
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rc), 8.0f, 8.0f), brush_.Get(), 1.0f);
            brush_->SetColor(theme_.accent);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(
                D2D1::RectF(rc.left + 3.0f, rc.top + 9.5f, rc.left + 5.5f, rc.bottom - 9.5f), 1.25f, 1.25f), brush_.Get());
        } else if (prs) {
            brush_->SetColor(theme_.bgRowSelected);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 8.0f, 8.0f), brush_.Get());
        } else if (hov) {
            brush_->SetColor(theme_.isDark ? ColorHex(0xFFFFFF, 0.048f) : ColorHex(0x0F172A, 0.042f));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 8.0f, 8.0f), brush_.Get());
        }
    };

    // 0. Win11-style Sidebar Collapse/Expand Hamburger Button (replaces duplicate "WinMonitor" title!)
    {
        rcBtnSidebarToggle_ = compact
            ? D2D1::RectF(itemL, topY, itemR, topY + brandH)
            : D2D1::RectF(itemL, topY, itemL + 37.0f, topY + brandH);
        const bool hov = (hoveredBtnId_ == 28);
        const bool prs = (pressedBtnId_ == 28);
        if (prs) {
            brush_->SetColor(theme_.bgRowSelected);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtnSidebarToggle_, 8.0f, 8.0f), brush_.Get());
        } else if (hov) {
            brush_->SetColor(theme_.isDark ? ColorHex(0xFFFFFF, 0.055f) : ColorHex(0x0F172A, 0.048f));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtnSidebarToggle_, 8.0f, 8.0f), brush_.Get());
        }
        const float hcx = compact ? ((itemL + itemR) * 0.5f) : (itemL + 18.5f);
        const float hcy = topY + brandH * 0.5f;
        brush_->SetColor((hov || prs) ? theme_.textPrimary : theme_.textSecondary);
        for (float dy : { -4.5f, 0.0f, 4.5f }) {
            const float ly = UiDraw::SnapPx(hcy + dy);
            rt_->DrawLine(D2D1::Point2F(hcx - 6.5f, ly), D2D1::Point2F(hcx + 6.5f, ly),
                          brush_.Get(), 1.4f, roundStroke_.Get());
        }
    }

    const int ids[6] = { 1, 2, 29, 11, 12, 27 };
    D2D1_RECT_F* tabs[6] = { &rcTabProc_, &rcTabPerf_, &rcTabNet_, &rcTabSvc_, &rcTabStartup_, &rcTabRecorder_ };

    // Navigation items start cleanly aligned with contentTop (topY + 34 + 12)
    float y = topY + brandH + 12.0f;
    for (int i = 0; i < 6; ++i) {
        const auto tab = static_cast<MainTab>(i);
        const bool active = !settingsOpen_ && (tab == activeTab_);
        const bool hov = (hoveredBtnId_ == ids[i]);
        const bool prs = (pressedBtnId_ == ids[i]);
        const bool recording = (tab == MainTab::Recorder && recorder_.IsActive());

        const D2D1_RECT_F rc = D2D1::RectF(itemL, y, itemR, y + itemH);
        *tabs[i] = rc;
        const float midY = (rc.top + rc.bottom) * 0.5f;

        drawNavItemShell(rc, active, hov, prs);

        const D2D1_COLOR_F icCol = active ? theme_.accent : ((hov || prs) ? theme_.textPrimary : theme_.textSecondary);
        const D2D1_COLOR_F txtCol = (active || hov || prs) ? theme_.textPrimary : theme_.textSecondary;
        const float iconX = compact ? ((rc.left + rc.right) * 0.5f) : (rc.left + 18.5f);
        brush_->SetColor(icCol);
        DrawTabIcon(rt_, brush_.Get(), roundStroke_.Get(), tab, iconX, midY);

        if (recording) {
            const D2D1_POINT_2F dotC = compact
                ? D2D1::Point2F(rc.right - 7.5f, rc.top + 8.0f)
                : D2D1::Point2F(rc.right - 12.0f, midY);
            D2D1_COLOR_F rCol = recorder_.IsPaused() ? theme_.amber : theme_.red;
            D2D1_COLOR_F halo = rCol; halo.a = 0.25f;
            brush_->SetColor(halo);
            rt_->FillEllipse(D2D1::Ellipse(dotC, 5.0f, 5.0f), brush_.Get());
            brush_->SetColor(rCol);
            rt_->FillEllipse(D2D1::Ellipse(dotC, 2.8f, 2.8f), brush_.Get());
        }

        IDWriteTextFormat* lblFmt = active ? fmtGroupName_.Get() : fmtNav_.Get();
        if (!compact && lblFmt) {
            lblFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            lblFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(txtCol);
            const auto label = I18n::Tr(TabLabel(tab));
            rt_->DrawTextW(label, static_cast<UINT32>(std::wcslen(label)), lblFmt,
                           D2D1::RectF(rc.left + 34.0f, rc.top, rc.right - (recording ? 20.0f : 8.0f), rc.bottom), brush_.Get());
        }

        y += itemH + itemGap;
    }

    // Bottom-left corner: Theme & Accent Switcher + Settings
    const float botItemH = 34.0f;
    rcBtnSettings_ = D2D1::RectF(itemL, H - 10.0f - botItemH, itemR, H - 10.0f);
    rcBtnTheme_    = D2D1::RectF(itemL, rcBtnSettings_.top - 3.0f - botItemH, itemR, rcBtnSettings_.top - 3.0f);

    UiDraw::DrawHairlineH(rt_, brush_.Get(), itemL + 6.0f, itemR - 6.0f, rcBtnTheme_.top - 7.0f, theme_.borderSubtle);

    // 1. Theme Row (shows current theme preset name cleanly without unread-badge-style accent dot)
    {
        const bool hov = (hoveredBtnId_ == 7);
        const bool prs = (pressedBtnId_ == 7);
        drawNavItemShell(rcBtnTheme_, false, hov, prs);

        const float midY = (rcBtnTheme_.top + rcBtnTheme_.bottom) * 0.5f;
        const D2D1_COLOR_F fg = (hov || prs) ? theme_.textPrimary : theme_.textSecondary;
        const float iconX = compact ? ((rcBtnTheme_.left + rcBtnTheme_.right) * 0.5f) : (rcBtnTheme_.left + 18.5f);
        UiDraw::DrawIconTheme(rt_, d2dFactory_.Get(), brush_.Get(), roundStroke_.Get(), iconX, midY, theme_.isDark, fg);

        if (!compact && fmtNav_) {
            static constexpr I18n::S kPresetKeys[6] = {
                I18n::S::ThemePresetPorcelain, I18n::S::ThemePresetWarmPaper, I18n::S::ThemePresetMistBlue,
                I18n::S::ThemePresetObsidian,  I18n::S::ThemePresetMidnight,  I18n::S::ThemePresetOled
            };
            const wchar_t* themeTxt = I18n::Tr(kPresetKeys[std::clamp<int>(static_cast<int>(settings_.themePreset), 0, 5)]);
            fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(fg);
            rt_->DrawTextW(themeTxt, static_cast<UINT32>(std::wcslen(themeTxt)), fmtNav_.Get(),
                           D2D1::RectF(rcBtnTheme_.left + 34.0f, rcBtnTheme_.top, rcBtnTheme_.right - 8.0f, rcBtnTheme_.bottom), brush_.Get());
        }
    }

    // 2. Settings Row (anchored at bottom-left corner)
    {
        const bool active = settingsOpen_;
        const bool hov = (hoveredBtnId_ == 10);
        const bool prs = (pressedBtnId_ == 10);
        drawNavItemShell(rcBtnSettings_, active, hov, prs);

        const float midY = (rcBtnSettings_.top + rcBtnSettings_.bottom) * 0.5f;
        const D2D1_COLOR_F icCol = active ? theme_.accent : ((hov || prs) ? theme_.textPrimary : theme_.textSecondary);
        const D2D1_COLOR_F txtCol = (active || hov || prs) ? theme_.textPrimary : theme_.textSecondary;
        const float iconX = compact ? ((rcBtnSettings_.left + rcBtnSettings_.right) * 0.5f) : (rcBtnSettings_.left + 18.5f);
        UiDraw::DrawIconSettings(rt_, d2dFactory_.Get(), brush_.Get(), roundStroke_.Get(), iconX, midY, 6.0f, icCol);

        const bool hasUpdate = (updater_.GetStatus().phase == UpdatePhase::Available);
        IDWriteTextFormat* lblFmt = active ? fmtGroupName_.Get() : fmtNav_.Get();
        if (!compact && lblFmt) {
            const wchar_t* setTxt = I18n::Tr(I18n::S::TipSettings);
            lblFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            lblFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(txtCol);
            rt_->DrawTextW(setTxt, static_cast<UINT32>(std::wcslen(setTxt)), lblFmt,
                           D2D1::RectF(rcBtnSettings_.left + 34.0f, rcBtnSettings_.top, rcBtnSettings_.right - (hasUpdate ? 20.0f : 8.0f), rcBtnSettings_.bottom), brush_.Get());
        }
        if (hasUpdate) {
            const D2D1_POINT_2F dotC = compact
                ? D2D1::Point2F(rcBtnSettings_.right - 7.5f, rcBtnSettings_.top + 8.0f)
                : D2D1::Point2F(rcBtnSettings_.right - 11.5f, midY);
            brush_->SetColor(theme_.green);
            rt_->FillEllipse(D2D1::Ellipse(dotC, 3.0f, 3.0f), brush_.Get());
        }
    }

    // Invisible at rest; reveals crisp subtle vertical handle on hover or drag to resize sidebar!
    rcSidebarSplitter_ = D2D1::RectF(railW - 2.0f, topY, railW + 8.0f, H - 6.0f);
    if (hoveredSidebarSplitter_ || draggingSidebarSplitter_) {
        const float gx = railW + 3.0f;
        D2D1_COLOR_F col = draggingSidebarSplitter_ ? theme_.accent : theme_.borderStrong;
        if (!draggingSidebarSplitter_) col.a = theme_.isDark ? 0.50f : 0.45f;
        brush_->SetColor(col);
        const float barTop = topY + brandH + 14.0f;
        const float barBot = H - 14.0f;
        rt_->FillRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(gx - 1.25f, barTop, gx + 1.25f, barBot), 1.25f, 1.25f),
            brush_.Get());
    }
}

void MainWindow::RenderNavToolbar(float contentL, float W, float barY, float barH) {
    using S = I18n::S;
    const float padR = 14.0f;
    const float midY = barY + barH * 0.5f;
    const float btnY0 = midY - 16.0f;
    const float btnY1 = midY + 16.0f;
    const auto title = I18n::Tr(settingsOpen_ ? S::TipSettings : TabLabel(activeTab_));
    const float titleR = contentL + std::ceil(MeasureTextWidthDip(title, fmtPageTitle_.Get(), 240)) + 4;
    fmtPageTitle_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    fmtPageTitle_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    brush_->SetColor(theme_.textPrimary);
    rt_->DrawTextW(title, static_cast<UINT32>(std::wcslen(title)), fmtPageTitle_.Get(),
                   D2D1::RectF(contentL, barY, titleR, barY + barH), brush_.Get());

    rcBtnRunTask_ = rcBtnRefreshRate_ = rcBtnUnlockOverlay_ = rcBtnOverlay_ = {};
    rcSearchBox_ = rcSearchClear_ = {};
    if (settingsOpen_) return;

    float rx = W - padR;
    auto button = [&](D2D1_RECT_F& rc, int id, float width, bool active = false, bool amber = false) {
        rc = D2D1::RectF(rx - width, btnY0, rx, btnY1);
        rx = rc.left - 6.0f;
        const bool hot = hoveredBtnId_ == id || pressedBtnId_ == id;
        if (!active && !hot && !theme_.isDark) {
            UiDraw::DrawCardShadow(rt_, brush_.Get(), rc, 8.0f, false);
        }
        brush_->SetColor(active ? (amber ? theme_.amberSoft : theme_.accentSoft) :
            (pressedBtnId_ == id ? theme_.bgRowSelected : (hot ? theme_.bgRowHover : theme_.bgSurface)));
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 8.0f, 8.0f), brush_.Get());
        D2D1_COLOR_F brd = active ? (amber ? theme_.amber : theme_.accentBorder) : (hot ? theme_.borderStrong : theme_.borderSubtle);
        if (active && amber) brd.a = 0.36f;
        brush_->SetColor(brd);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rc), 8.0f, 8.0f), brush_.Get(), 1.0f);
        return active ? (amber ? theme_.amber : theme_.accent) : (hot ? theme_.textPrimary : theme_.textSecondary);
    };
    auto text = [&](D2D1_RECT_F rc, const wchar_t* label, D2D1_COLOR_F fg, float inset) {
        rc.left += inset;
        rc.right -= 6.0f;
        brush_->SetColor(fg);
        fmtChildName_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        fmtChildName_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        rt_->DrawTextW(label, static_cast<UINT32>(std::wcslen(label)), fmtChildName_.Get(), rc, brush_.Get());
    };
    auto width = [&](const wchar_t* label) {
        return std::ceil(MeasureTextWidthDip(label, fmtChildName_.Get(), 200));
    };

    // The recorder owns its sampling interval. Avoid showing two different clocks.
    if (activeTab_ != MainTab::Recorder) {
        const bool paused = settings_.refreshIntervalMs == 0;
        const auto rate = paused ? I18n::Tr(S::BtnPaused) : settings_.refreshIntervalMs == 500 ? L"0.5 s" :
                          settings_.refreshIntervalMs == 1000 ? L"1.0 s" : L"2.0 s";
        const auto fg = button(rcBtnRefreshRate_, 6, std::max(64.0f, width(rate) + (paused ? 22 : 36)), paused, true);
        if (!paused) {
            const float cx = rcBtnRefreshRate_.left + 15.0f;
            brush_->SetColor(fg);
            rt_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, midY), 5.2f, 5.2f), brush_.Get(), 1.25f);
            rt_->DrawLine(D2D1::Point2F(cx, midY - 2.8f), D2D1::Point2F(cx, midY), brush_.Get(), 1.25f, roundStroke_.Get());
            rt_->DrawLine(D2D1::Point2F(cx, midY), D2D1::Point2F(cx + 2.3f, midY + 1.0f), brush_.Get(), 1.25f, roundStroke_.Get());
        }
        text(rcBtnRefreshRate_, rate, fg, paused ? 6.0f : 22.0f);
    }
    if (overlay_.IsVisible() && overlay_.IsClickThrough()) {
        const auto fg = button(rcBtnUnlockOverlay_, 9, 32.0f, true, true);
        UiDraw::DrawIconLock(rt_, d2dFactory_.Get(), brush_.Get(), roundStroke_.Get(),
                             rcBtnUnlockOverlay_.left + 16.0f, midY, false, fg);
    }
    const auto overlayLabel = I18n::Tr(S::SetCatOverlay);
    const auto overlayFg = button(rcBtnOverlay_, 4, width(overlayLabel) + 40.0f, overlay_.IsVisible());
    UiDraw::DrawIconOverlayPip(rt_, brush_.Get(), rcBtnOverlay_.left + 16.5f, midY, 6.8f, 5.1f, overlayFg);
    text(rcBtnOverlay_, overlayLabel, overlayFg, 24.0f);

    if (activeTab_ == MainTab::Processes) {
        const auto run = I18n::Tr(S::SetRunTaskLabel);
        const auto fg = button(rcBtnRunTask_, 15, width(run) + 40.0f);
        UiDraw::DrawIconPlus(rt_, brush_.Get(), roundStroke_.Get(), rcBtnRunTask_.left + 16.0f, midY, 4.8f, fg);
        text(rcBtnRunTask_, run, fg, 24.0f);
    }
    if (activeTab_ != MainTab::Performance) {
        const float left = titleR + 16.0f;
        const float reserve = activeTab_ == MainTab::Recorder ? 216.0f : 12.0f;
        RenderSearchBox(D2D1::RectF(left, btnY0, std::min(left + 340.0f, rx - reserve), btnY1));
    }
}

void MainWindow::RenderSearchBox(const D2D1_RECT_F& box) {
    rcSearchBox_ = box;
    const float y0 = box.top, y1 = box.bottom, midY = (y0 + y1) * 0.5f;
    if (searchFocused_) {
        D2D1_RECT_F halo = D2D1::RectF(box.left - 1.5f, box.top - 1.5f, box.right + 1.5f, box.bottom + 1.5f);
        brush_->SetColor(theme_.accentSoft);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(halo, 9.5f, 9.5f), brush_.Get());
    } else if (!theme_.isDark) {
        UiDraw::DrawCardShadow(rt_, brush_.Get(), rcSearchBox_, 8.0f, false);
    }
    brush_->SetColor(theme_.bgSurface);
    rt_->FillRoundedRectangle(D2D1::RoundedRect(rcSearchBox_, 8.0f, 8.0f), brush_.Get());
    brush_->SetColor(searchFocused_ ? theme_.accentBorder : theme_.borderSubtle);
    rt_->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rcSearchBox_), 8.0f, 8.0f),
                              brush_.Get(), 1.0f);

    UiDraw::DrawIconSearch(rt_, brush_.Get(), roundStroke_.Get(),
                           rcSearchBox_.left + 14.0f, midY, 5.4f,
                           searchFocused_ ? theme_.accent : theme_.textMuted);

    D2D1_RECT_F rcTextArea = GetSearchTextRect();
    if (!searchText_.empty()) {
        rcSearchClear_ = D2D1::RectF(rcSearchBox_.right - 24.0f, y0 + 5.0f, rcSearchBox_.right - 4.0f, y1 - 5.0f);
    } else {
        rcSearchClear_ = D2D1::RectF(0, 0, 0, 0);
    }

    if (fmtChildName_) {
        rt_->PushAxisAlignedClip(rcTextArea, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        if (searchText_.empty()) {
            fmtChildName_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtChildName_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textMuted);
            const wchar_t* ph = (activeTab_ == MainTab::Network)
                ? I18n::Tr(I18n::S::SearchNetwork)
                : (activeTab_ == MainTab::Services
                    ? I18n::Tr(I18n::S::SearchServices)
                    : (activeTab_ == MainTab::Startup
                        ? I18n::Tr(I18n::S::SearchStartup)
                        : (activeTab_ == MainTab::Recorder
                            ? I18n::Tr(I18n::S::SearchRecorder)
                            : I18n::Tr(I18n::S::SearchProcesses))));
            const float space = rcTextArea.right - rcTextArea.left;
            float hintWidth = MeasureTextWidthDip(ph, fmtChildName_.Get(), 512);
            if (hintWidth > space) {
                ph = I18n::Tr(I18n::S::SearchCompact);
                hintWidth = MeasureTextWidthDip(ph, fmtChildName_.Get(), 512);
            }
            rt_->DrawTextW(ph, static_cast<UINT32>(std::wcslen(ph)), fmtChildName_.Get(), rcTextArea, brush_.Get());

            if (!searchFocused_ && fmtBadge_ && space >= hintWidth + 54) {
                const auto key = D2D1::RectF(rcTextArea.right - 42.0f, midY - 9.0f, rcTextArea.right, midY + 9.0f);
                brush_->SetColor(theme_.bgElevated);
                rt_->FillRoundedRectangle(D2D1::RoundedRect(key, 4.5f, 4.5f), brush_.Get());
                brush_->SetColor(theme_.borderSubtle);
                rt_->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(key), 4.5f, 4.5f), brush_.Get(), 1.0f);
                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textMuted);
                rt_->DrawTextW(L"Ctrl+F", 6, fmtBadge_.Get(), key, brush_.Get());
            }
            if (searchFocused_ && caretVisible_) {
                float cx = UiDraw::SnapPx(rcTextArea.left + 1.0f);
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
                        selection.a = theme_.isDark ? 0.26f : 0.16f;
                        brush_->SetColor(selection);
                        for (UINT32 k = 0; k < actualCount; ++k) {
                            D2D1_RECT_F selRc = D2D1::RectF(
                                htm[k].left, y0 + 5.5f, htm[k].left + htm[k].width, y1 - 5.5f);
                            rt_->FillRoundedRectangle(D2D1::RoundedRect(selRc, 3.0f, 3.0f), brush_.Get());
                        }
                    }
                }

                brush_->SetColor(theme_.textPrimary);
                rt_->DrawTextLayout(D2D1::Point2F(drawX, textTop), layout.Get(), brush_.Get());

                if (searchFocused_ && caretVisible_) {
                    FLOAT ptX = 0.0f, ptY = 0.0f;
                    DWRITE_HIT_TEST_METRICS caretMetrics{};
                    if (SUCCEEDED(layout->HitTestTextPosition(
                            static_cast<UINT32>(std::min(searchCaret_, searchText_.size())),
                            FALSE, &ptX, &ptY, &caretMetrics))) {
                        float cx = UiDraw::SnapPx(drawX + ptX);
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
                rt_->FillRoundedRectangle(D2D1::RoundedRect(rcSearchClear_, 4.5f, 4.5f), brush_.Get());
            }
            UiDraw::DrawIconClose(rt_, brush_.Get(), roundStroke_.Get(),
                                  (rcSearchClear_.left + rcSearchClear_.right) * 0.5f,
                                  midY, 3.4f,
                                  hoveredBtnId_ == 16 ? theme_.textPrimary : theme_.textSecondary);
        }
    }
}

void MainWindow::RenderListActions(const D2D1_RECT_F& bar) {
    using S = I18n::S;
    const float midY = (bar.top + bar.bottom) * 0.5f;
    brush_->SetColor(theme_.bgSurface);
    rt_->FillRoundedRectangle(D2D1::RoundedRect(bar, 11.0f, 11.0f), brush_.Get());
    rt_->FillRectangle(D2D1::RectF(bar.left, midY, bar.right, bar.bottom), brush_.Get());

    float rx = bar.right - 10.0f;
    const float gap = (bar.right - bar.left < 840.0f) ? 3.0f : 6.0f;
    auto divider = [&] {
        UiDraw::DrawHairlineV(rt_, brush_.Get(), rx - 4.0f, midY - 8.0f, midY + 8.0f, theme_.borderSubtle);
        rx -= 8.0f + gap;
    };
    enum class Icon { View, Pin, Kill, Restart, Folder, Record, Play, Ban, Inspect, Locate, None };
    auto action = [&](D2D1_RECT_F& rc, int id, const wchar_t* label, Icon icon, bool active = false, bool framed = false) {
        const float iconW = (icon == Icon::None) ? 0.0f : ((icon == Icon::View) ? 14.0f : 20.0f);
        const float w = std::ceil(MeasureTextWidthDip(label, fmtChildName_.Get(), 220)) + iconW + (icon == Icon::None ? 20.0f : 16.0f);
        rc = D2D1::RectF(rx - w, midY - 14.0f, rx, midY + 14.0f);
        rx = rc.left - gap;
        const bool hot = hoveredBtnId_ == id || pressedBtnId_ == id;
        const bool danger = icon == Icon::Kill;

        D2D1_COLOR_F fg = danger
            ? (hot ? theme_.red : D2D1::ColorF(theme_.red.r, theme_.red.g, theme_.red.b, 0.88f))
            : (active ? theme_.accent : (hot ? theme_.textPrimary : theme_.textSecondary));

        if (hot || active) {
            brush_->SetColor(danger ? theme_.redSoft : (active ? theme_.accentSoft : theme_.bgRowHover));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 6.5f, 6.5f), brush_.Get());
            D2D1_COLOR_F b = danger ? theme_.red : (active ? theme_.accentBorder : theme_.borderSubtle);
            if (danger) b.a = theme_.isDark ? 0.36f : 0.26f;
            brush_->SetColor(b);
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rc), 6.5f, 6.5f), brush_.Get(), 1.0f);
        } else if (framed) {
            brush_->SetColor(theme_.bgElevated);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 6.5f, 6.5f), brush_.Get());
            brush_->SetColor(theme_.borderSubtle);
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rc), 6.5f, 6.5f), brush_.Get(), 1.0f);
        }

        fmtChildName_->SetTextAlignment(icon == Icon::None ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtChildName_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(fg);
        const float txtL = rc.left + (icon == Icon::None ? 4.0f : (icon == Icon::View ? 10.0f : (8.0f + iconW)));
        const float txtR = rc.right - (icon == Icon::None ? 4.0f : (icon == Icon::View ? 16.0f : 6.0f));
        rt_->DrawTextW(label, static_cast<UINT32>(std::wcslen(label)), fmtChildName_.Get(),
                       D2D1::RectF(txtL, rc.top, txtR, rc.bottom), brush_.Get());
        const float cx = rc.left + 15.0f;
        switch (icon) {
        case Icon::None:
            break;
        case Icon::View:
            UiDraw::DrawIconChevron(rt_, brush_.Get(), roundStroke_.Get(), rc.right - 12.0f, midY, 3.3f, true, fg);
            break;
        case Icon::Pin:
            UiDraw::DrawIconPin(rt_, brush_.Get(), roundStroke_.Get(), cx, midY, 1.05f, active, fg);
            break;
        case Icon::Kill:
            UiDraw::DrawIconKillCircle(rt_, brush_.Get(), roundStroke_.Get(), cx, midY, 5.8f, fg);
            break;
        case Icon::Restart:
            UiDraw::DrawIconRestart(rt_, d2dFactory_.Get(), brush_.Get(), roundStroke_.Get(), cx, midY, 5.6f, fg);
            break;
        case Icon::Folder:
            UiDraw::DrawIconFolder(rt_, d2dFactory_.Get(), brush_.Get(), roundStroke_.Get(), cx, midY, 5.8f, fg);
            break;
        case Icon::Record:
            UiDraw::DrawIconRecordDot(rt_, brush_.Get(), cx, midY, 3.3f, active ? theme_.accent : theme_.red);
            break;
        case Icon::Play:
            UiDraw::DrawIconPlay(rt_, d2dFactory_.Get(), brush_.Get(), roundStroke_.Get(), cx, midY, 5.5f, fg);
            break;
        case Icon::Ban:
            UiDraw::DrawIconBan(rt_, brush_.Get(), roundStroke_.Get(), cx, midY, 5.6f, fg);
            break;
        case Icon::Inspect:
            brush_->SetColor(fg);
            rt_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, midY), 5.4f, 5.4f), brush_.Get(), 1.3f);
            rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, midY - 2.3f), 0.95f, 0.95f), brush_.Get());
            rt_->DrawLine(D2D1::Point2F(cx, midY - 0.3f), D2D1::Point2F(cx, midY + 2.9f), brush_.Get(), 1.35f, roundStroke_.Get());
            break;
        case Icon::Locate:
            brush_->SetColor(fg);
            rt_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, midY), 4.6f, 4.6f), brush_.Get(), 1.3f);
            rt_->DrawLine(D2D1::Point2F(cx - 6.2f, midY), D2D1::Point2F(cx - 3.2f, midY), brush_.Get(), 1.25f, roundStroke_.Get());
            rt_->DrawLine(D2D1::Point2F(cx + 3.2f, midY), D2D1::Point2F(cx + 6.2f, midY), brush_.Get(), 1.25f, roundStroke_.Get());
            rt_->DrawLine(D2D1::Point2F(cx, midY - 6.2f), D2D1::Point2F(cx, midY - 3.2f), brush_.Get(), 1.25f, roundStroke_.Get());
            rt_->DrawLine(D2D1::Point2F(cx, midY + 3.2f), D2D1::Point2F(cx, midY + 6.2f), brush_.Get(), 1.25f, roundStroke_.Get());
            break;
        }
    };

    std::wstring_view target;
    std::wstring targetMeta;
    std::wstring targetMetaShort;
    std::wstring targetIconPath;
    bool hasTargetIcon = false;
    bool isTargetSys = false;
    int serviceStateDot = 0; // 1 = running, 2 = stopped
    const size_t selected = static_cast<size_t>(selectedRow_);
    size_t items = 0;

    if (activeTab_ == MainTab::Processes) {
        items = flatRows_.size();
        action(rcBtnViewMode_, 13, I18n::Tr(settings_.flatProcessView ? S::PillFlatView : S::PillGroupView),
               Icon::View, false, true);
        wchar_t pinned[48]{};
        std::swprintf(pinned, 48, I18n::Tr(S::BtnPinnedOnlyFmt), grouper_.GetWatchedCount());
        action(rcBtnOnlyWatched_, 3, pinned, Icon::Pin, onlyWatchedFilter_, !onlyWatchedFilter_);

        const auto& groups = grouper_.GetFullGroups();
        if (selected < items && flatRows_[selected].groupIndex < groups.size()) {
            const auto& row = flatRows_[selected];
            const auto& group = groups[row.groupIndex];
            target = group.displayName;
            targetIconPath = group.iconExePath;
            hasTargetIcon = true;
            isTargetSys = group.isBlacklistedHost || group.groupKey.starts_with(L"KERNEL:");
            wchar_t metaFull[96]{}, metaShort[64]{};
            if (!row.isGroupHeader && row.memberIndex < group.members.size()) {
                const auto& mem = group.members[row.memberIndex];
                target = mem.imageName;
                if (!mem.FullPath().empty()) targetIconPath.assign(mem.FullPath());
                std::swprintf(metaFull, 96, I18n::Tr(S::ProcToolbarMetaFmt),
                              mem.pid, FormatBytesMemory(mem.privateWorkingSet).c_str(),
                              mem.threadCount, mem.handleCount);
                std::swprintf(metaShort, 64, L"PID %u  ·  %s", mem.pid, FormatBytesMemory(mem.privateWorkingSet).c_str());
            } else {
                std::swprintf(metaFull, 96, I18n::Tr(S::ProcToolbarMetaFmt),
                              group.representativePid, FormatBytesMemory(group.totalPrivateWorkingSet).c_str(),
                              group.totalThreads, group.totalHandles);
                std::swprintf(metaShort, 64, L"PID %u  ·  %s", group.representativePid, FormatBytesMemory(group.totalPrivateWorkingSet).c_str());
            }
            targetMeta = metaFull;
            targetMetaShort = metaShort;

            divider();
            if (IsSelectedRowExplorer())
                action(rcBtnRestart_, 19, I18n::Tr(S::BtnRestartTask), Icon::Restart);
            else
                action(rcBtnKill_, 8, I18n::Tr(S::BtnKillTask), Icon::Kill);
            action(rcBtnOpenLoc_, 14, I18n::Tr(S::BtnOpenLoc), Icon::Folder);
            action(rcBtnInspect_, 36, I18n::Tr(S::BtnInspect), Icon::Inspect);
            const bool queued = recorder_.HasTarget(group.groupKey);
            action(rcBtnRecordRow_, 26, I18n::Tr(queued ? S::RecFooterAdded : S::TabRecorder), Icon::Record, queued);
        }
    } else if (activeTab_ == MainTab::Network) {
        items = filteredConnIndices_.size();
        const wchar_t* fltLabels[5] = {
            I18n::Tr(S::NetFilterAll), I18n::Tr(S::NetFilterEstab),
            I18n::Tr(S::NetFilterListen), L"TCP", L"UDP"
        };
        for (int f = 4; f >= 0; --f) {
            const bool act = (static_cast<int>(netFilterMode_) == f);
            action(rcNetFilterPills_[static_cast<size_t>(f)], 30 + f, fltLabels[f], Icon::None, act, !act);
        }
        if (selected < items) {
            const auto& conn = connections_[filteredConnIndices_[selected]];
            target = conn.processName;
            targetIconPath = conn.iconPath;
            hasTargetIcon = true;
            isTargetSys = (conn.pid <= 4);
            wchar_t metaBuf[128]{};
            std::swprintf(metaBuf, 128, L"PID %u  ·  %s → %s",
                          conn.pid, conn.localEndpoint.c_str(), conn.remoteEndpoint.c_str());
            targetMeta = metaBuf;
            if (conn.pid > 4) {
                divider();
                action(rcBtnInspect_, 36, I18n::Tr(S::BtnInspect), Icon::Inspect);
                action(rcBtnLocateProc_, 35, I18n::Tr(S::NetBtnLocateProc), Icon::Locate);
            }
        }
    } else if (activeTab_ == MainTab::Services) {
        items = filteredServiceIndices_.size();
        if (selected < items) {
            const auto& svc = services_[filteredServiceIndices_[selected]];
            target = svc.serviceName;
            const bool running = svc.currentState == SERVICE_RUNNING;
            serviceStateDot = running ? 1 : 2;
            if (!svc.displayName.empty()) targetMeta = svc.displayName;
            action(rcBtnSecAction_, 18, I18n::Tr(running ? S::BtnSvcStop : S::BtnSvcStart),
                   running ? Icon::Kill : Icon::Play, false, !running);
        }
    } else {
        items = filteredStartupIndices_.size();
        if (selected < items) {
            const auto& app = startupApps_[filteredStartupIndices_[selected]];
            target = app.name;
            targetIconPath = app.exePath;
            hasTargetIcon = true;
            targetMeta = I18n::Tr(app.isEnabled ? S::StEnabled : S::StDisabled);
            action(rcBtnSecAction_, 18, I18n::Tr(app.isEnabled ? S::BtnStDisable : S::BtnStEnable),
                   app.isEnabled ? Icon::Ban : Icon::Play, false, true);
            if (!app.exePath.empty()) action(rcBtnOpenLoc_, 14, I18n::Tr(S::BtnOpenLoc), Icon::Folder);
        }
    }

    float lx = bar.left + 14.0f;
    const float maxL = rx - 10.0f;
    if (!target.empty() && lx + 40.0f < maxL) {
        if (hasTargetIcon) {
            D2D1_RECT_F rcIc = D2D1::RectF(lx, midY - 8.5f, lx + 17.0f, midY + 8.5f);
            ID2D1Bitmap* bmp = !targetIconPath.empty() ? iconCache_.GetOrLoadIcon(rt_, targetIconPath, 24) : nullptr;
            if (bmp) {
                rt_->DrawBitmap(bmp, rcIc, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            } else {
                UiDraw::DrawFallbackProcessIcon(rt_, brush_.Get(), fmtBadge_.Get(), rcIc, target, isTargetSys, theme_);
            }
            lx += 24.0f;
        } else if (serviceStateDot != 0) {
            brush_->SetColor(serviceStateDot == 1 ? theme_.green : theme_.textMuted);
            rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx + 3.5f, midY), 3.2f, 3.2f), brush_.Get());
            lx += 13.0f;
        }

        const float availName = std::max(20.0f, maxL - lx);
        const float tw = std::min(availName, std::ceil(MeasureTextWidthDip(target, fmtGroupName_.Get(), availName)));
        fmtGroupName_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtGroupName_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(theme_.textPrimary);
        rt_->DrawTextW(target.data(), static_cast<UINT32>(target.size()), fmtGroupName_.Get(),
                       D2D1::RectF(lx, bar.top, lx + tw + 2.0f, bar.bottom), brush_.Get());
        lx += tw + 10.0f;

        if (!targetMeta.empty() && fmtCardSub_ && lx + 48.0f < maxL) {
            const std::wstring* chosenMeta = &targetMeta;
            if (!targetMetaShort.empty() &&
                MeasureTextWidthDip(targetMeta, fmtCardSub_.Get(), 640.0f) > (maxL - lx - 4.0f)) {
                chosenMeta = &targetMetaShort;
            }
            fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textMuted);
            rt_->DrawTextW(chosenMeta->c_str(), static_cast<UINT32>(chosenMeta->size()), fmtCardSub_.Get(),
                           D2D1::RectF(lx, bar.top + 0.5f, maxL, bar.bottom), brush_.Get());
        }
    } else {
        wchar_t count[64]{};
        std::swprintf(count, 64, I18n::Tr(S::ListCountFmt), items);
        fmtChildName_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtChildName_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(theme_.textSecondary);
        rt_->DrawTextW(count, static_cast<UINT32>(std::wcslen(count)), fmtChildName_.Get(),
                       D2D1::RectF(lx, bar.top, std::max(lx + 20.0f, maxL), bar.bottom), brush_.Get());
    }
}

void MainWindow::RenderTopCards(float contentL, float W, float topY, float cardH) {
    const float padR = 14.0f;
    const float cardGap = 10.0f;
    const float cardW = (W - contentL - padR - cardGap * 3.0f) / 4.0f;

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

    auto label = [&](std::wstring_view text, IDWriteTextFormat* fmt, float left, float right,
                     float center, const D2D1_COLOR_F& color) {
        if (!fmt || text.empty() || right <= left) return;
        fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(color);
        rt_->DrawTextW(text.data(), static_cast<UINT32>(text.size()), fmt,
                       D2D1::RectF(left, center - 15.0f, right, center + 15.0f), brush_.Get());
    };

    constexpr float kCardRad = 11.0f;
    for (int i = 0; i < 4; ++i) {
        const auto& spec = specs[i];
        const float x = contentL + static_cast<float>(i) * (cardW + cardGap);
        const auto rc = D2D1::RectF(x, topY, x + cardW, topY + cardH);
        rcCards_[i] = rc;
        cardDetails_[i] = spec.subVal;

        UiDraw::DrawCardShadow(rt_, brush_.Get(), rc, kCardRad, theme_.isDark);
        brush_->SetColor(hoveredCard_ == i ? theme_.bgElevated : theme_.bgSurface);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, kCardRad, kCardRad), brush_.Get());

        D2D1_COLOR_F brd = theme_.borderSubtle;
        if (spec.isActiveSort) {
            brd = spec.color;
            brd.a = theme_.isDark ? 0.42f : 0.30f;
        } else if (hoveredCard_ == i) {
            brd = theme_.borderStrong;
        }
        brush_->SetColor(brd);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rc), kCardRad, kCardRad), brush_.Get(), 1.0f);

        if (spec.isActiveSort) {
            D2D1_COLOR_F pillCol = spec.color;
            pillCol.a = theme_.isDark ? 0.85f : 0.80f;
            brush_->SetColor(pillCol);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(
                D2D1::RectF(rc.left + 14.0f, rc.bottom - 2.6f, rc.left + 38.0f, rc.bottom - 0.6f), 1.0f, 1.0f), brush_.Get());
        }

        const float inset = cardW < 210.0f ? 12.0f : 15.0f;
        const float left = x + inset;
        const float right = rc.right - inset;
        const float cy = topY + cardH * 0.5f;
        const float titleY = cy - 14.0f;

        // Subtle semantic status dot + quiet label
        brush_->SetColor(spec.color);
        rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(left + 3.0f, titleY), 2.7f, 2.7f), brush_.Get());
        const float titleL = left + 10.5f;
        label(spec.title, fmtCardSub_.Get(), titleL, right, titleY,
              spec.isActiveSort ? theme_.textPrimary : theme_.textSecondary);

        float titleEnd = titleL + MeasureTextWidthDip(spec.title, fmtCardSub_.Get(), cardW);
        if (spec.isActiveSort) {
            UiDraw::DrawIconArrowVertical(rt_, brush_.Get(), roundStroke_.Get(),
                                          titleEnd + 8.0f, titleY, 3.5f, sortDesc_, spec.color);
            titleEnd += 14.0f;
        }

        const std::wstring_view value(spec.mainVal);
        const size_t split = value.find_first_of(L" %");
        const auto number = value.substr(0, split);
        auto unit = value.substr(number.size());
        if (unit.starts_with(L' ')) unit.remove_prefix(1);
        const float numberW = MeasureTextWidthDip(number, fmtCardValue_.Get(), cardW);
        const float unitGap = (unit == L"%") ? 1.5f : 3.5f;
        const float unitX = left + numberW + unitGap;
        label(number, fmtCardValue_.Get(), left, right, cy + 9.0f, theme_.textPrimary);
        label(unit, fmtCardSub_.Get(), unitX, right, cy + 11.8f, theme_.textMuted);

        const float valueEnd = unitX + MeasureTextWidthDip(unit, fmtCardSub_.Get(), cardW);
        const float chartLeft = std::max({ x + cardW * 0.50f, titleEnd + 10.0f, valueEnd + 10.0f });
        if (right - chartLeft >= 34.0f) {
            DrawSparkline(D2D1::RectF(chartLeft, cy - 15.0f, right - 2.0f, cy + 16.5f),
                          *spec.hist, histHead_, spec.fixedScale, spec.color, 0.17f);
        }
    }
}

void MainWindow::RenderStatusBar(float contentL, float W, float barTop, float H) {
    const float padR = 14.0f;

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
        } else if (activeTab_ == MainTab::Network && static_cast<size_t>(hoveredRow_) < filteredConnIndices_.size()) {
            const auto& conn = connections_[filteredConnIndices_[hoveredRow_]];
            if (!conn.iconPath.empty()) {
                leftText = std::wstring(I18n::Tr(I18n::S::StatusPathPrefix)) + conn.iconPath;
                showingHoverPath = true;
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
        } else if (activeTab_ == MainTab::Network) {
            std::swprintf(leftBuf, 192, I18n::Tr(I18n::S::StatusNetFmt),
                          connections_.size(), netTotalEstab_, netTotalListen_, filteredConnIndices_.size());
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

    // Slim bottom status line: only shows a compact update badge on the far right when available
    float rightLimit = W - padR;
    rcBtnUpdateBadge_ = D2D1::RectF(0, 0, 0, 0);

    UpdateStatus updSt = updater_.GetStatus();
    if (updSt.phase == UpdatePhase::Available && !updSt.latestTag.empty() && (rightLimit - contentL) > 220.0f) {
        wchar_t updTxt[64];
        std::swprintf(updTxt, 64, I18n::Tr(I18n::S::UpdFooterBadgeFmt), updSt.latestTag.c_str());
        const float pillW = std::max(76.0f, std::ceil(MeasureTextWidthDip(updTxt, fmtBadge_.Get(), 140.0f)) + 16.0f);
        rcBtnUpdateBadge_ = D2D1::RectF(rightLimit - pillW, barTop + 3.0f, rightLimit, H - 4.0f);
        rightLimit = rcBtnUpdateBadge_.left - 8.0f;

        const bool hot = (hoveredBtnId_ == 17 || pressedBtnId_ == 17);
        brush_->SetColor(hot ? theme_.green : theme_.greenSoft);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtnUpdateBadge_, 6.0f, 6.0f), brush_.Get());
        if (fmtBadge_) {
            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(hot ? ColorHex(0xFFFFFF) : theme_.green);
            rt_->DrawTextW(updTxt, static_cast<UINT32>(std::wcslen(updTxt)), fmtBadge_.Get(), rcBtnUpdateBadge_, brush_.Get());
        }
    }

    if (fmtCardSub_) {
        fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(theme_.textMuted);
        rt_->DrawTextW(leftText.c_str(), static_cast<UINT32>(leftText.size()), fmtCardSub_.Get(),
                       D2D1::RectF(contentL + 2.0f, barTop + 1.0f, std::max(contentL + 60.0f, rightLimit), H - 2.0f), brush_.Get());
    }
}

