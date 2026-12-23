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

void MainWindow::RenderSidebar(float railW, float topY, float H, bool compact) {
    const float padL = 10.0f;
    const float padR = 2.0f;
    const float itemL = padL;
    const float itemR = railW - padR;
    const float itemH = 34.0f;
    const float itemGap = 3.0f;

    const wchar_t* tabLabels[5] = {
        I18n::Tr(I18n::S::TabProcesses),
        I18n::Tr(I18n::S::TabPerformance),
        I18n::Tr(I18n::S::TabServices),
        I18n::Tr(I18n::S::TabStartup),
        I18n::Tr(I18n::S::TabRecorder)
    };
    const int ids[5] = { 1, 2, 11, 12, 27 };
    D2D1_RECT_F* tabs[5] = { &rcTabProc_, &rcTabPerf_, &rcTabSvc_, &rcTabStartup_, &rcTabRecorder_ };

    float y = topY;
    for (int i = 0; i < 5; ++i) {
        const auto tab = static_cast<MainTab>(i);
        const bool active = !settingsOpen_ && (tab == activeTab_);
        const bool hov = (hoveredBtnId_ == ids[i]);
        const bool prs = (pressedBtnId_ == ids[i]);
        const bool recording = (tab == MainTab::Recorder && recorder_.IsActive());

        const D2D1_RECT_F rc = D2D1::RectF(itemL, y, itemR, y + itemH);
        *tabs[i] = rc;
        const float midY = (rc.top + rc.bottom) * 0.5f;

        if (active) {
            brush_->SetColor(theme_.accentSoft);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 8.0f, 8.0f), brush_.Get());
            brush_->SetColor(theme_.accent);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(
                D2D1::RectF(rc.left + 1.5f, rc.top + 8.0f, rc.left + 4.5f, rc.bottom - 8.0f), 1.5f, 1.5f), brush_.Get());
        } else if (prs) {
            brush_->SetColor(theme_.bgRowSelected);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 8.0f, 8.0f), brush_.Get());
        } else if (hov) {
            brush_->SetColor(theme_.bgSurface);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 8.0f, 8.0f), brush_.Get());
        }

        const D2D1_COLOR_F fg = active ? theme_.accent : ((hov || prs) ? theme_.textPrimary : theme_.textSecondary);
        const float iconX = compact ? ((rc.left + rc.right) * 0.5f) : (rc.left + 19.0f);
        brush_->SetColor(fg);
        DrawTabIcon(rt_, brush_.Get(), roundStroke_.Get(), tab, iconX, midY);

        if (recording) {
            const D2D1_POINT_2F dotC = compact
                ? D2D1::Point2F(rc.right - 8.5f, rc.top + 8.5f)
                : D2D1::Point2F(rc.right - 13.0f, midY);
            brush_->SetColor(recorder_.IsPaused() ? theme_.amber : theme_.red);
            rt_->FillEllipse(D2D1::Ellipse(dotC, 3.2f, 3.2f), brush_.Get());
        }

        if (!compact && fmtNav_) {
            fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(fg);
            rt_->DrawTextW(tabLabels[i], static_cast<UINT32>(std::wcslen(tabLabels[i])), fmtNav_.Get(),
                           D2D1::RectF(rc.left + 35.0f, rc.top, rc.right - (recording ? 20.0f : 8.0f), rc.bottom), brush_.Get());
        }

        y += itemH + itemGap;
    }

    // Bottom-left corner: Theme & Accent Switcher + Settings
    const float botItemH = 34.0f;
    rcBtnSettings_ = D2D1::RectF(itemL, H - 8.0f - botItemH, itemR, H - 8.0f);
    rcBtnTheme_    = D2D1::RectF(itemL, rcBtnSettings_.top - 3.0f - botItemH, itemR, rcBtnSettings_.top - 3.0f);

    // 1. Theme & Accent Row (shows current theme preset name + live accent swatch dot; click toggles light/dark)
    {
        const bool hov = (hoveredBtnId_ == 7);
        const bool prs = (pressedBtnId_ == 7);
        if (prs) {
            brush_->SetColor(theme_.bgRowSelected);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtnTheme_, 8.0f, 8.0f), brush_.Get());
        } else if (hov) {
            brush_->SetColor(theme_.bgSurface);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtnTheme_, 8.0f, 8.0f), brush_.Get());
        }
        const float midY = (rcBtnTheme_.top + rcBtnTheme_.bottom) * 0.5f;
        const D2D1_COLOR_F fg = (hov || prs) ? theme_.textPrimary : theme_.textSecondary;
        const float iconX = compact ? ((rcBtnTheme_.left + rcBtnTheme_.right) * 0.5f) : (rcBtnTheme_.left + 19.0f);
        UiDraw::DrawIconTheme(rt_, d2dFactory_.Get(), brush_.Get(), roundStroke_.Get(), iconX, midY, theme_.isDark, fg);

        if (compact) {
            brush_->SetColor(theme_.accent);
            rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rcBtnTheme_.right - 8.5f, rcBtnTheme_.bottom - 8.5f), 2.9f, 2.9f), brush_.Get());
        } else {
            static constexpr I18n::S kPresetKeys[6] = {
                I18n::S::ThemePresetPorcelain, I18n::S::ThemePresetWarmPaper, I18n::S::ThemePresetMistBlue,
                I18n::S::ThemePresetObsidian,  I18n::S::ThemePresetMidnight,  I18n::S::ThemePresetOled
            };
            const wchar_t* themeTxt = I18n::Tr(kPresetKeys[std::clamp<int>(static_cast<int>(settings_.themePreset), 0, 5)]);
            if (fmtNav_) {
                fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(fg);
                rt_->DrawTextW(themeTxt, static_cast<UINT32>(std::wcslen(themeTxt)), fmtNav_.Get(),
                               D2D1::RectF(rcBtnTheme_.left + 35.0f, rcBtnTheme_.top, rcBtnTheme_.right - 20.0f, rcBtnTheme_.bottom), brush_.Get());
            }
            // Live accent color swatch indicator
            brush_->SetColor(theme_.accent);
            rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rcBtnTheme_.right - 11.5f, midY), 4.2f, 4.2f), brush_.Get());
        }
    }

    // 2. Settings Row (anchored at bottom-left corner)
    {
        const bool active = settingsOpen_;
        const bool hov = (hoveredBtnId_ == 10);
        const bool prs = (pressedBtnId_ == 10);
        if (active) {
            brush_->SetColor(theme_.accentSoft);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtnSettings_, 8.0f, 8.0f), brush_.Get());
            brush_->SetColor(theme_.accent);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(
                D2D1::RectF(rcBtnSettings_.left + 1.5f, rcBtnSettings_.top + 8.0f, rcBtnSettings_.left + 4.5f, rcBtnSettings_.bottom - 8.0f), 1.5f, 1.5f), brush_.Get());
        } else if (prs) {
            brush_->SetColor(theme_.bgRowSelected);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtnSettings_, 8.0f, 8.0f), brush_.Get());
        } else if (hov) {
            brush_->SetColor(theme_.bgSurface);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtnSettings_, 8.0f, 8.0f), brush_.Get());
        }

        const float midY = (rcBtnSettings_.top + rcBtnSettings_.bottom) * 0.5f;
        const D2D1_COLOR_F fg = active ? theme_.accent : ((hov || prs) ? theme_.textPrimary : theme_.textSecondary);
        const float iconX = compact ? ((rcBtnSettings_.left + rcBtnSettings_.right) * 0.5f) : (rcBtnSettings_.left + 19.0f);
        UiDraw::DrawIconSettings(rt_, d2dFactory_.Get(), brush_.Get(), roundStroke_.Get(), iconX, midY, 6.2f, fg);

        const bool hasUpdate = (updater_.GetStatus().phase == UpdatePhase::Available);
        if (!compact && fmtNav_) {
            const wchar_t* setTxt = I18n::Tr(I18n::S::TipSettings);
            fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(fg);
            rt_->DrawTextW(setTxt, static_cast<UINT32>(std::wcslen(setTxt)), fmtNav_.Get(),
                           D2D1::RectF(rcBtnSettings_.left + 35.0f, rcBtnSettings_.top, rcBtnSettings_.right - (hasUpdate ? 20.0f : 8.0f), rcBtnSettings_.bottom), brush_.Get());
        }
        if (hasUpdate) {
            const D2D1_POINT_2F dotC = compact
                ? D2D1::Point2F(rcBtnSettings_.right - 8.5f, rcBtnSettings_.top + 8.5f)
                : D2D1::Point2F(rcBtnSettings_.right - 11.5f, midY);
            brush_->SetColor(theme_.green);
            rt_->FillEllipse(D2D1::Ellipse(dotC, 3.2f, 3.2f), brush_.Get());
        }
    }

    // Invisible at rest; reveals crisp subtle vertical handle on hover or drag to resize sidebar!
    rcSidebarSplitter_ = D2D1::RectF(railW - 2.0f, topY, railW + 7.0f, H - 6.0f);
    if (hoveredSidebarSplitter_ || draggingSidebarSplitter_) {
        const float gx = railW + 2.5f;
        D2D1_COLOR_F col = draggingSidebarSplitter_ ? theme_.accent : theme_.borderStrong;
        if (!draggingSidebarSplitter_) col.a = theme_.isDark ? 0.45f : 0.40f;
        brush_->SetColor(col);
        const float barTop = topY + 6.0f;
        const float barBot = H - 10.0f;
        rt_->FillRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(gx - 1.25f, barTop, gx + 1.25f, barBot), 1.25f, 1.25f),
            brush_.Get());
    }
}

void MainWindow::RenderNavToolbar(float contentL, float W, float barY, float barH) {
    const float padR = 12.0f;
    const float y0 = barY;
    const float y1 = barY + barH;
    const float midY = (y0 + y1) * 0.5f;
    const float btnSz = barH; // 34x34 square icon buttons aligned with search box & sidebar items
    const float btnGap = 5.0f;
    const uint8_t langIdx = I18n::ActiveLangIndex();
    float rx = W - padR;

    // 1. Far-right global utility cluster: [Overlay] [Unlock?] [Pinned] [Refresh Rate]
    float rateW = (settings_.refreshIntervalMs == 0 && langIdx == 3) ? 66.0f : 58.0f;
    rcBtnRefreshRate_ = D2D1::RectF(rx - rateW, y0, rx, y1);
    rx = rcBtnRefreshRate_.left - btnGap;

    const size_t watchedCount = grouper_.GetWatchedCount();
    wchar_t watchCountBuf[16]{};
    float watchBtnW = btnSz;
    if (watchedCount > 0) {
        std::swprintf(watchCountBuf, 16, L"%zu", watchedCount);
        watchBtnW = std::max(46.0f, std::ceil(MeasureTextWidthDip(watchCountBuf, fmtBadge_.Get(), 40.0f)) + 32.0f);
    }
    rcBtnOnlyWatched_ = D2D1::RectF(rx - watchBtnW, y0, rx, y1);
    rx = rcBtnOnlyWatched_.left - btnGap;

    if (overlay_.IsVisible() && overlay_.IsClickThrough()) {
        rcBtnUnlockOverlay_ = D2D1::RectF(rx - btnSz, y0, rx, y1);
        rx = rcBtnUnlockOverlay_.left - btnGap;
    } else {
        rcBtnUnlockOverlay_ = D2D1::RectF(0, 0, 0, 0);
    }

    rcBtnOverlay_ = D2D1::RectF(rx - btnSz, y0, rx, y1);

    // Subtle hairline separator between Task Actions and Global Utilities
    const float divX = std::floor(rcBtnOverlay_.left - 7.0f) + 0.5f;
    brush_->SetColor(theme_.borderSubtle);
    rt_->DrawLine(D2D1::Point2F(divX, midY - 8.0f), D2D1::Point2F(divX, midY + 8.0f), brush_.Get(), 1.0f);
    rx = divX - 7.5f;

    // 2. Task & Row Action icon-only cluster (moved from bottom-right for clean top-level rhythm)
    rcBtnRestart_   = D2D1::RectF(0, 0, 0, 0);
    rcBtnKill_      = D2D1::RectF(0, 0, 0, 0);
    rcBtnOpenLoc_   = D2D1::RectF(0, 0, 0, 0);
    rcBtnRecordRow_ = D2D1::RectF(0, 0, 0, 0);
    rcBtnSecAction_ = D2D1::RectF(0, 0, 0, 0);
    rcBtnRunTask_   = D2D1::RectF(0, 0, 0, 0);

    enum class ActionTone : uint8_t { Neutral, Danger, Accent, Green, Amber };
    enum class ActionIcon : uint8_t { Kill, Restart, Folder, Record, Plus, Play, Ban };

    auto drawActionIconBtn = [&](D2D1_RECT_F& outRc, int btnId, ActionTone tone, ActionIcon icon, bool activeToggle = false) {
        outRc = D2D1::RectF(rx - btnSz, y0, rx, y1);
        rx = outRc.left - btnGap;

        const bool hov = (hoveredBtnId_ == btnId);
        const bool prs = (pressedBtnId_ == btnId);
        const bool hot = hov || prs;

        D2D1_COLOR_F bg = theme_.bgSurface;
        D2D1_COLOR_F fg = hot ? theme_.textPrimary : theme_.textSecondary;

        if (tone == ActionTone::Danger) {
            bg = hot ? theme_.red : theme_.redSoft;
            fg = hot ? ColorHex(0xFFFFFF) : theme_.red;
        } else if (tone == ActionTone::Accent) {
            bg = hot ? theme_.accent : theme_.accentSoft;
            fg = hot ? AccentContrastFg(theme_.accent) : theme_.accent;
        } else if (tone == ActionTone::Green) {
            bg = hot ? theme_.green : theme_.greenSoft;
            fg = hot ? ColorHex(0xFFFFFF) : theme_.green;
        } else if (tone == ActionTone::Amber) {
            bg = hot ? theme_.amber : theme_.amberSoft;
            fg = hot ? ColorHex(0xFFFFFF) : theme_.amber;
        } else if (activeToggle) {
            bg = theme_.accentSoft;
            fg = theme_.accent;
        } else if (prs) {
            bg = theme_.bgRowSelected;
        } else if (hov) {
            bg = theme_.bgRowHover;
        }

        brush_->SetColor(bg);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(outRc, 8.0f, 8.0f), brush_.Get());

        const float cx = (outRc.left + outRc.right) * 0.5f;
        switch (icon) {
        case ActionIcon::Kill:
            UiDraw::DrawIconKillCircle(rt_, brush_.Get(), roundStroke_.Get(), cx, midY, 6.2f, fg);
            break;
        case ActionIcon::Restart:
            UiDraw::DrawIconRestart(rt_, d2dFactory_.Get(), brush_.Get(), roundStroke_.Get(), cx, midY, 6.0f, fg);
            break;
        case ActionIcon::Folder:
            UiDraw::DrawIconFolder(rt_, d2dFactory_.Get(), brush_.Get(), roundStroke_.Get(), cx, midY, 6.2f, fg);
            break;
        case ActionIcon::Record: {
            const D2D1_COLOR_F ringCol = activeToggle ? theme_.accent : fg;
            const D2D1_COLOR_F dotCol  = activeToggle ? theme_.accent : theme_.red;
            brush_->SetColor(ringCol);
            rt_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, midY), 5.8f, 5.8f), brush_.Get(), 1.35f);
            brush_->SetColor(dotCol);
            rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, midY), 2.5f, 2.5f), brush_.Get());
            break;
        }
        case ActionIcon::Plus:
            UiDraw::DrawIconPlus(rt_, brush_.Get(), roundStroke_.Get(), cx, midY, 5.2f, fg);
            break;
        case ActionIcon::Play:
            UiDraw::DrawIconPlay(rt_, d2dFactory_.Get(), brush_.Get(), roundStroke_.Get(), cx, midY, 5.8f, fg);
            break;
        case ActionIcon::Ban:
            UiDraw::DrawIconBan(rt_, brush_.Get(), roundStroke_.Get(), cx, midY, 6.0f, fg);
            break;
        }
    };

    if (!settingsOpen_ && selectedRow_ >= 0 && activeTab_ == MainTab::Processes &&
        static_cast<size_t>(selectedRow_) < flatRows_.size()) {
        if (IsSelectedRowExplorer()) {
            drawActionIconBtn(rcBtnRestart_, 19, ActionTone::Accent, ActionIcon::Restart);
        } else {
            drawActionIconBtn(rcBtnKill_, 8, ActionTone::Danger, ActionIcon::Kill);
        }
        drawActionIconBtn(rcBtnOpenLoc_, 14, ActionTone::Neutral, ActionIcon::Folder);
        const bool queued = !selectedGroupKey_.empty() && recorder_.HasTarget(selectedGroupKey_);
        drawActionIconBtn(rcBtnRecordRow_, 26, ActionTone::Neutral, ActionIcon::Record, queued);
    } else if (!settingsOpen_ && selectedRow_ >= 0 && activeTab_ == MainTab::Services &&
               static_cast<size_t>(selectedRow_) < filteredServiceIndices_.size()) {
        const bool running = (services_[filteredServiceIndices_[selectedRow_]].currentState == SERVICE_RUNNING);
        drawActionIconBtn(rcBtnSecAction_, 18,
                          running ? ActionTone::Danger : ActionTone::Green,
                          running ? ActionIcon::Kill : ActionIcon::Play);
    } else if (!settingsOpen_ && selectedRow_ >= 0 && activeTab_ == MainTab::Startup &&
               static_cast<size_t>(selectedRow_) < filteredStartupIndices_.size()) {
        const auto& app = startupApps_[filteredStartupIndices_[selectedRow_]];
        drawActionIconBtn(rcBtnSecAction_, 18,
                          app.isEnabled ? ActionTone::Amber : ActionTone::Green,
                          app.isEnabled ? ActionIcon::Ban : ActionIcon::Play);
        if (!app.exePath.empty()) {
            drawActionIconBtn(rcBtnOpenLoc_, 14, ActionTone::Neutral, ActionIcon::Folder);
        }
    }
    drawActionIconBtn(rcBtnRunTask_, 15, ActionTone::Neutral, ActionIcon::Plus);

    // 3. Left search box aligned cleanly with cards & table below
    const float searchMaxRight = rx - 5.0f;
    const float searchW = std::min(430.0f, std::max(140.0f, searchMaxRight - contentL));
    rcSearchBox_ = D2D1::RectF(contentL, y0, contentL + searchW, y1);

    brush_->SetColor(theme_.bgSurface);
    rt_->FillRoundedRectangle(D2D1::RoundedRect(rcSearchBox_, 8.0f, 8.0f), brush_.Get());
    if (searchFocused_) {
        brush_->SetColor(theme_.accent);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(
            D2D1::RectF(rcSearchBox_.left + 12.0f, rcSearchBox_.bottom - 2.2f, rcSearchBox_.right - 12.0f, rcSearchBox_.bottom),
            1.1f, 1.1f), brush_.Get());
    }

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

    auto drawIconBtnBg = [&](int id, const D2D1_RECT_F& rc, bool active, bool amberTone = false, bool idleFill = true) {
        if (rc.right <= rc.left) return;
        bool pressed = (pressedBtnId_ == id);
        bool hovered = (hoveredBtnId_ == id);
        if (active) {
            brush_->SetColor(amberTone ? theme_.amberSoft : theme_.accentSoft);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 8.0f, 8.0f), brush_.Get());
        } else if (pressed) {
            brush_->SetColor(theme_.bgRowSelected);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 8.0f, 8.0f), brush_.Get());
        } else if (hovered) {
            brush_->SetColor(theme_.bgRowHover);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 8.0f, 8.0f), brush_.Get());
        } else if (idleFill) {
            brush_->SetColor(theme_.bgSurface);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 8.0f, 8.0f), brush_.Get());
        }
    };

    // Desktop Overlay Icon Button (borderless)
    {
        bool ovActive = overlay_.IsVisible();
        drawIconBtnBg(4, rcBtnOverlay_, ovActive, false, true);
        D2D1_COLOR_F fg = ovActive ? theme_.accent : ((hoveredBtnId_ == 4 || pressedBtnId_ == 4) ? theme_.textPrimary : theme_.textSecondary);
        UiDraw::DrawIconOverlayPip(rt_, brush_.Get(),
                                   (rcBtnOverlay_.left + rcBtnOverlay_.right) * 0.5f, midY, 7.2f, 5.4f, fg);
    }

    // Contextual Unlock Click-Through Icon Button (borderless amber pill)
    if (rcBtnUnlockOverlay_.right > rcBtnUnlockOverlay_.left) {
        drawIconBtnBg(9, rcBtnUnlockOverlay_, true, true, true);
        UiDraw::DrawIconLock(rt_, d2dFactory_.Get(), brush_.Get(), roundStroke_.Get(),
                             (rcBtnUnlockOverlay_.left + rcBtnUnlockOverlay_.right) * 0.5f, midY, false, theme_.amber);
    }

    // Pinned Filter Icon Button (pure icon when 0; compact icon + count when > 0, borderless)
    {
        drawIconBtnBg(3, rcBtnOnlyWatched_, onlyWatchedFilter_, false, true);
        D2D1_COLOR_F fg = onlyWatchedFilter_ ? theme_.accent :
                          ((hoveredBtnId_ == 3 || pressedBtnId_ == 3) ? theme_.textPrimary : theme_.textSecondary);
        if (watchedCount == 0) {
            UiDraw::DrawIconPin(rt_, brush_.Get(), roundStroke_.Get(),
                                (rcBtnOnlyWatched_.left + rcBtnOnlyWatched_.right) * 0.5f, midY, 1.25f, onlyWatchedFilter_, fg);
        } else {
            UiDraw::DrawIconPin(rt_, brush_.Get(), roundStroke_.Get(),
                                rcBtnOnlyWatched_.left + 15.0f, midY, 1.18f, onlyWatchedFilter_, fg);
            if (fmtBadge_) {
                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(fg);
                rt_->DrawTextW(watchCountBuf, static_cast<UINT32>(std::wcslen(watchCountBuf)), fmtBadge_.Get(),
                               D2D1::RectF(rcBtnOnlyWatched_.left + 25.0f, y0, rcBtnOnlyWatched_.right - 4.0f, y1), brush_.Get());
            }
        }
    }

    // Refresh Rate Pill (borderless)
    {
        const bool paused = (settings_.refreshIntervalMs == 0);
        const wchar_t* rateStr = paused ? I18n::Tr(I18n::S::BtnPaused) :
                                 (settings_.refreshIntervalMs == 500 ? L"0.5s" :
                                 (settings_.refreshIntervalMs == 1000 ? L"1.0s" : L"2.0s"));
        drawIconBtnBg(6, rcBtnRefreshRate_, paused, true, true);
        if (fmtNav_) {
            fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            D2D1_COLOR_F fg = paused ? theme_.amber : ((hoveredBtnId_ == 6 || pressedBtnId_ == 6) ? theme_.textPrimary : theme_.textSecondary);
            brush_->SetColor(fg);
            auto labelRc = rcBtnRefreshRate_;
            if (!paused) {
                const float cx = rcBtnRefreshRate_.left + 13.0f;
                rt_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, midY), 5.0f, 5.0f), brush_.Get(), 1.3f);
                rt_->DrawLine(D2D1::Point2F(cx, midY - 3.0f), D2D1::Point2F(cx, midY), brush_.Get(), 1.3f);
                rt_->DrawLine(D2D1::Point2F(cx, midY), D2D1::Point2F(cx + 2.0f, midY + 1.0f), brush_.Get(), 1.3f);
                labelRc.left += 15.0f;
            }
            rt_->DrawTextW(rateStr, static_cast<UINT32>(std::wcslen(rateStr)), fmtNav_.Get(), labelRc, brush_.Get());
        }
    }
}

void MainWindow::RenderTopCards(float contentL, float W, float topY, float cardH) {
    const float padR = 12.0f;
    const float cardW = (W - contentL - padR) / 4.0f;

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

    const auto band = D2D1::RoundedRect(D2D1::RectF(contentL, topY, W - padR, topY + cardH), 10, 10);
    brush_->SetColor(theme_.bgSurface);
    rt_->FillRoundedRectangle(band, brush_.Get());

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
        const float x = contentL + static_cast<float>(i) * cardW;
        const auto rc = D2D1::RectF(x, topY, x + cardW, topY + cardH);
        rcCards_[i] = rc;
        if (i > 0) {
            brush_->SetColor(theme_.borderSubtle);
            rt_->DrawLine(D2D1::Point2F(x, rc.top + 12), D2D1::Point2F(x, rc.bottom - 12), brush_.Get());
        }
        if (hoveredCard_ == i || spec.isActiveSort) {
            auto tint = spec.color;
            tint.a = (theme_.isDark ? 0.09f : 0.045f) + (hoveredCard_ == i ? 0.055f : 0.0f);
            brush_->SetColor(tint);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(
                D2D1::RectF(rc.left + 4, rc.top + 4, rc.right - 4, rc.bottom - 4), 7, 7), brush_.Get());
        }
        const float inset = cardW < 230 ? 12.0f : 16.0f;
        const float left = x + inset;
        const float right = rc.right - inset;
        const float cy = topY + cardH * 0.5f;
        const float titleY = topY + (cardH < 82 ? 15.0f : 18.0f);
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
        label(spec.subVal, fmtCardSub_.Get(), left, right, rc.bottom - (cardH < 82 ? 13.0f : 15.0f), theme_.textMuted);

        const float valueEnd = unitX + MeasureTextWidthDip(unit, fmtGroupName_.Get(), cardW);
        const float chartLeft = std::max({ x + cardW * 0.48f, titleEnd + 10, valueEnd + 10 });
        if (right - chartLeft >= 34) {
            DrawSparkline(D2D1::RectF(chartLeft, titleY - 2, right - 4, rc.bottom - 26),
                          *spec.hist, histHead_, spec.fixedScale, spec.color, 0.24f);
        }
    }
}

void MainWindow::RenderStatusBar(float contentL, float W, float barTop, float H) {
    const float padR = 12.0f;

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

