#include "main_window_internal.h"

using namespace MwInternal;

void MainWindow::RenderSettingsPage(float W, float topY, float bottomY) {
    settingsHits_.clear();
    rcOpacitySlider_ = D2D1::RectF(0, 0, 0, 0);
    rcWidthSlider_   = D2D1::RectF(0, 0, 0, 0);
    rcSettingsScrollTrack_ = D2D1::RectF(0, 0, 0, 0);
    rcSettingsScrollThumb_ = D2D1::RectF(0, 0, 0, 0);
    rcSettingsPanel_ = D2D1::RectF(0.0f, topY, W, bottomY);
    const ULONGLONG nowTick = GetTickCount64();
    const bool resetPending = (resetConfirmTick_ != 0 && (nowTick - resetConfirmTick_) < 3000);
    const bool clearPinsPending = (clearPinsConfirmTick_ != 0 && (nowTick - clearPinsConfirmTick_) < 3000);
    const bool isWideLang = (I18n::ActiveLangIndex() >= 2);

    const float padX = 16.0f;
    const float railW = 180.0f;

    // Subtle horizontal separator below top toolbar
    brush_->SetColor(theme_.borderSubtle);
    rt_->DrawLine(D2D1::Point2F(padX, topY), D2D1::Point2F(W - padX, topY), brush_.Get(), 1.0f);

    // ================= Left WinUI 3 Category Navigation Rail =================
    float railX0 = padX;
    float railX1 = railX0 + railW;
    float navY = topY + 18.0f;

    const wchar_t* catLabels[3] = {
        I18n::Tr(I18n::S::SetCatOverlay),
        I18n::Tr(I18n::S::SetCatDisplay),
        I18n::Tr(I18n::S::SetCatGeneral)
    };
    for (int i = 0; i < 3; ++i) {
        D2D1_RECT_F rcItem = D2D1::RectF(railX0, navY, railX1, navY + 34.0f);
        rcSettingsCats_[i] = rcItem;
        bool active = (settingsCategory_ == i);
        bool hov = (hoveredBtnId_ == 20 + i);

        if (active) {
            brush_->SetColor(theme_.isDark ? ColorHex(0xFFFFFF, 0.07f) : ColorHex(0x000000, 0.055f));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcItem, 6.0f, 6.0f), brush_.Get());
            // Authentic WinUI 3 NavigationView 3px left accent pill
            brush_->SetColor(theme_.accent);
            rt_->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(rcItem.left + 1.0f, rcItem.top + 8.5f, rcItem.left + 4.0f, rcItem.bottom - 8.5f), 1.5f, 1.5f),
                brush_.Get());
        } else if (hov) {
            brush_->SetColor(theme_.isDark ? ColorHex(0xFFFFFF, 0.04f) : ColorHex(0x000000, 0.035f));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcItem, 6.0f, 6.0f), brush_.Get());
        }

        float icX = rcItem.left + 20.0f;
        float icY = (rcItem.top + rcItem.bottom) * 0.5f;
        D2D1_COLOR_F icCol = active ? theme_.textPrimary : theme_.textSecondary;
        if (i == 0) {
            UiDraw::DrawIconOverlayPip(rt_, brush_.Get(), icX, icY, 5.8f, 4.4f, icCol);
        } else if (i == 1) {
            UiDraw::DrawIconSliders(rt_, brush_.Get(), roundStroke_.Get(), icX, icY, 6.0f, icCol);
        } else {
            UiDraw::DrawIconSettings(rt_, d2dFactory_.Get(), brush_.Get(), roundStroke_.Get(), icX, icY, 6.0f, icCol);
        }

        if (fmtNav_) {
            fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(active ? theme_.textPrimary : theme_.textSecondary);
            rt_->DrawTextW(catLabels[i], static_cast<UINT32>(std::wcslen(catLabels[i])), fmtNav_.Get(),
                           D2D1::RectF(rcItem.left + 35.0f, rcItem.top, rcItem.right - 8.0f, rcItem.bottom), brush_.Get());
        }
        navY += 40.0f;
    }

    // Bottom rail actions: Reset Defaults & Back
    rcSettingsClose_ = D2D1::RectF(railX0, bottomY - 42.0f, railX1, bottomY - 10.0f);
    rcSettingsReset_ = D2D1::RectF(railX0, rcSettingsClose_.top - 38.0f, railX1, rcSettingsClose_.top - 6.0f);

    auto drawRailAction = [&](const D2D1_RECT_F& r, int btnId, const wchar_t* label, bool hasBackArrow, bool dangerConfirm = false) {
        bool hov = (hoveredBtnId_ == btnId);
        bool pressed = (pressedBtnId_ == btnId);
        if (dangerConfirm) {
            brush_->SetColor((hov || pressed) ? theme_.red : theme_.redSoft);
        } else {
            brush_->SetColor(pressed ? theme_.bgRowSelected : (hov ? theme_.bgRowHover : theme_.bgSurface));
        }
        rt_->FillRoundedRectangle(D2D1::RoundedRect(r, 6.0f, 6.0f), brush_.Get());
        brush_->SetColor(dangerConfirm ? theme_.red : (hov ? theme_.borderStrong : theme_.borderSubtle));
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(r, 6.0f, 6.0f), brush_.Get(), 1.0f);
        if (hasBackArrow) {
            UiDraw::DrawIconArrowLeft(rt_, brush_.Get(), roundStroke_.Get(),
                                      r.left + 20.0f, (r.top + r.bottom) * 0.5f, 4.8f, theme_.textSecondary);
        }
        if (fmtNav_) {
            fmtNav_->SetTextAlignment(hasBackArrow ? DWRITE_TEXT_ALIGNMENT_LEADING : DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(dangerConfirm ? ((hov || pressed) ? ColorHex(0xFFFFFF) : theme_.red) : (hov ? theme_.textPrimary : theme_.textSecondary));
            rt_->DrawTextW(label, static_cast<UINT32>(std::wcslen(label)), fmtNav_.Get(),
                           D2D1::RectF(hasBackArrow ? (r.left + 34.0f) : r.left, r.top, r.right, r.bottom), brush_.Get());
        }
    };
    drawRailAction(rcSettingsReset_, 24,
                   I18n::Tr(resetPending ? I18n::S::BtnClickConfirm : I18n::S::SetResetDefaults), false, resetPending);
    drawRailAction(rcSettingsClose_, 25, I18n::Tr(I18n::S::SetBackMain), true, false);

    // Subtle vertical rail divider
    brush_->SetColor(theme_.borderSubtle);
    rt_->DrawLine(D2D1::Point2F(railX1 + 14.0f, topY + 12.0f), D2D1::Point2F(railX1 + 14.0f, bottomY - 12.0f), brush_.Get(), 1.0f);

    // ================= Right Content Canvas (Grouped WinUI 3 SettingsCards) =================
    const float canvasL = railX1 + 32.0f;
    const float canvasR = W - padX;
    const float maxCardW = 760.0f;
    const float xL = canvasL;
    const float xR = std::min(canvasR - 14.0f, xL + maxCardW);

    D2D1_RECT_F clipRc = D2D1::RectF(canvasL - 6.0f, topY + 1.0f, canvasR, bottomY);
    rt_->PushAxisAlignedClip(clipRc, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    float y = topY + 18.0f - settingsScrollY_;
    const float startY = y;

    // Category Headline (calm neutral ink, no neon blue)
    if (fmtCardValue_) {
        fmtCardValue_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtCardValue_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(theme_.textPrimary);
        rt_->DrawTextW(catLabels[settingsCategory_], static_cast<UINT32>(std::wcslen(catLabels[settingsCategory_])),
                       fmtCardValue_.Get(), D2D1::RectF(xL, y, xR, y + 28.0f), brush_.Get());
    }
    y += 38.0f;

    // Helper: Quiet Group Label above SettingsCard
    auto drawGroupLabel = [&](const wchar_t* title) {
        if (fmtColHeader_) {
            fmtColHeader_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtColHeader_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textSecondary);
            rt_->DrawTextW(title, static_cast<UINT32>(std::wcslen(title)), fmtColHeader_.Get(),
                           D2D1::RectF(xL + 2.0f, y, xR, y + 20.0f), brush_.Get());
        }
        y += 24.0f;
    };

    // Helper: Draw a unified white SettingsCard container behind N rows
    auto drawCardBg = [&](float topC, float botC) {
        D2D1_RECT_F rc = D2D1::RectF(xL, topC, xR, botC);
        if (!theme_.isDark) {
            brush_->SetColor(ColorHex(0x000000, 0.03f));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rc.left + 0.5f, rc.top + 1.2f, rc.right - 0.5f, rc.bottom + 1.2f), 8.0f, 8.0f), brush_.Get());
        }
        brush_->SetColor(theme_.bgSurface);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 8.0f, 8.0f), brush_.Get());
        brush_->SetColor(theme_.borderSubtle);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(rc, 8.0f, 8.0f), brush_.Get(), 1.0f);
    };

    auto drawRowSep = [&](float sy) {
        brush_->SetColor(theme_.borderSubtle);
        rt_->DrawLine(D2D1::Point2F(xL + 16.0f, sy), D2D1::Point2F(xR - 16.0f, sy), brush_.Get(), 1.0f);
    };

    // Helper: Calm Native Segmented Control inside right side of a SettingsCard row
    auto drawRowSegment = [&](float rowTop, float rowH, const wchar_t* label, const wchar_t* sub,
                              int ctrlId, int currentVal, float segTotalW, std::initializer_list<const wchar_t*> opts) {
        float midY = rowTop + rowH * 0.5f;
        float rightCtrlL = xR - 16.0f - segTotalW;
        if (fmtNav_) {
            fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textPrimary);
            rt_->DrawTextW(label, static_cast<UINT32>(std::wcslen(label)), fmtNav_.Get(),
                           D2D1::RectF(xL + 16.0f, sub ? (rowTop + 6.0f) : rowTop, rightCtrlL - 12.0f, sub ? (rowTop + 24.0f) : (rowTop + rowH)),
                           brush_.Get());
        }
        if (sub && fmtCardSub_) {
            fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textMuted);
            rt_->DrawTextW(sub, static_cast<UINT32>(std::wcslen(sub)), fmtCardSub_.Get(),
                           D2D1::RectF(xL + 16.0f, rowTop + 24.0f, rightCtrlL - 12.0f, rowTop + rowH - 5.0f), brush_.Get());
        }

        D2D1_RECT_F track = D2D1::RectF(rightCtrlL, midY - 14.0f, xR - 16.0f, midY + 14.0f);
        brush_->SetColor(theme_.bgInput);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(track, 6.0f, 6.0f), brush_.Get());

        int count = static_cast<int>(opts.size());
        float itemW = (segTotalW - 4.0f) / static_cast<float>(count);
        int idx = 0;
        for (const wchar_t* txt : opts) {
            D2D1_RECT_F rcItem = D2D1::RectF(track.left + 2.0f + idx * itemW, track.top + 2.0f,
                                             track.left + 2.0f + (idx + 1) * itemW, track.bottom - 2.0f);
            const int hitIdx = static_cast<int>(settingsHits_.size());
            bool active = (idx == currentVal);
            bool hov = (hoveredSettingsHitIdx_ == hitIdx);
            if (active) {
                if (!theme_.isDark) {
                    brush_->SetColor(ColorHex(0x000000, 0.06f));
                    rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcItem.left, rcItem.top + 0.8f, rcItem.right, rcItem.bottom + 0.8f), 4.5f, 4.5f), brush_.Get());
                }
                brush_->SetColor(theme_.isDark ? theme_.bgElevated : theme_.bgSurface);
                rt_->FillRoundedRectangle(D2D1::RoundedRect(rcItem, 4.5f, 4.5f), brush_.Get());
                brush_->SetColor(theme_.borderSubtle);
                rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcItem, 4.5f, 4.5f), brush_.Get(), 1.0f);
            } else if (hov) {
                brush_->SetColor(theme_.isDark ? ColorHex(0xFFFFFF, 0.06f) : ColorHex(0x000000, 0.045f));
                rt_->FillRoundedRectangle(D2D1::RoundedRect(rcItem, 4.5f, 4.5f), brush_.Get());
            }
            if (fmtBadge_) {
                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor((active || hov) ? theme_.textPrimary : theme_.textSecondary);
                rt_->DrawTextW(txt, static_cast<UINT32>(std::wcslen(txt)), fmtBadge_.Get(), rcItem, brush_.Get());
            }
            settingsHits_.push_back({ ctrlId, idx, rcItem });
            ++idx;
        }
    };

    // Helper: Native Toggle Row inside SettingsCard
    auto drawRowToggle = [&](float rx0, float rx1, float rowTop, float rowH, const wchar_t* label, const wchar_t* sub, int ctrlId, bool isOn) {
        float midY = rowTop + rowH * 0.5f;
        D2D1_RECT_F rcHit = D2D1::RectF(rx0, rowTop, rx1, rowTop + rowH);
        const int hitIdx = static_cast<int>(settingsHits_.size());
        if (hoveredSettingsHitIdx_ == hitIdx) {
            brush_->SetColor(theme_.isDark ? ColorHex(0xFFFFFF, 0.035f) : ColorHex(0x000000, 0.025f));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rx0 + 4.0f, rowTop + 2.0f, rx1 - 4.0f, rowTop + rowH - 2.0f), 6.0f, 6.0f), brush_.Get());
        }
        if (fmtNav_) {
            fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textPrimary);
            rt_->DrawTextW(label, static_cast<UINT32>(std::wcslen(label)), fmtNav_.Get(),
                           D2D1::RectF(rx0 + 16.0f, sub ? (rowTop + 5.0f) : rowTop, rx1 - 66.0f, sub ? (rowTop + 25.0f) : (rowTop + rowH)),
                           brush_.Get());
        }
        if (sub && fmtCardSub_) {
            fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textMuted);
            rt_->DrawTextW(sub, static_cast<UINT32>(std::wcslen(sub)), fmtCardSub_.Get(),
                           D2D1::RectF(rx0 + 16.0f, rowTop + 25.0f, rx1 - 66.0f, rowTop + rowH - 5.0f), brush_.Get());
        }
        D2D1_RECT_F swRc = D2D1::RectF(rx1 - 54.0f, midY - 10.0f, rx1 - 16.0f, midY + 10.0f);
        UiDraw::DrawToggleSwitch(rt_, brush_.Get(), swRc, isOn, theme_);
        settingsHits_.push_back({ ctrlId, isOn ? 0 : 1, rcHit });
    };

    // Helper: Native Action Button Row inside SettingsCard
    auto drawRowActionBtn = [&](float rowTop, float rowH, const wchar_t* label, const wchar_t* sub, const wchar_t* btnTxt, int ctrlId, bool dangerConfirm = false) {
        float midY = rowTop + rowH * 0.5f;
        float btnW = dangerConfirm ? 112.0f : 92.0f;
        if (fmtNav_) {
            fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textPrimary);
            rt_->DrawTextW(label, static_cast<UINT32>(std::wcslen(label)), fmtNav_.Get(),
                           D2D1::RectF(xL + 16.0f, sub ? (rowTop + 6.0f) : rowTop, xR - btnW - 28.0f, sub ? (rowTop + 24.0f) : (rowTop + rowH)),
                           brush_.Get());
        }
        if (sub && fmtCardSub_) {
            fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textMuted);
            rt_->DrawTextW(sub, static_cast<UINT32>(std::wcslen(sub)), fmtCardSub_.Get(),
                           D2D1::RectF(xL + 16.0f, rowTop + 24.0f, xR - btnW - 28.0f, rowTop + rowH - 5.0f), brush_.Get());
        }
        const int hitIdx = static_cast<int>(settingsHits_.size());
        bool hov = (hoveredSettingsHitIdx_ == hitIdx);
        D2D1_RECT_F rcBtn = D2D1::RectF(xR - 16.0f - btnW, midY - 14.0f, xR - 16.0f, midY + 14.0f);
        if (dangerConfirm) {
            brush_->SetColor(hov ? theme_.red : theme_.redSoft);
        } else {
            brush_->SetColor(hov ? theme_.bgRowHover : theme_.bgElevated);
        }
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtn, 5.5f, 5.5f), brush_.Get());
        brush_->SetColor(dangerConfirm ? theme_.red : (hov ? theme_.accentBorder : theme_.borderStrong));
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcBtn, 5.5f, 5.5f), brush_.Get(), 1.0f);
        if (fmtBadge_) {
            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(dangerConfirm ? (hov ? ColorHex(0xFFFFFF) : theme_.red) : theme_.textPrimary);
            rt_->DrawTextW(btnTxt, static_cast<UINT32>(std::wcslen(btnTxt)), fmtBadge_.Get(), rcBtn, brush_.Get());
        }
        settingsHits_.push_back({ ctrlId, 0, rcBtn });
    };

    // Helper: Native Slider Row inside SettingsCard
    auto drawRowSlider = [&](float rowTop, float rowH, const wchar_t* label, const wchar_t* sub,
                             int curVal, int minVal, int maxVal, int defaultTickVal, D2D1_RECT_F& outSliderRc, bool sliderHovOrDrag) {
        float midS = rowTop + rowH * 0.5f;
        if (fmtNav_) {
            fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textPrimary);
            rt_->DrawTextW(label, static_cast<UINT32>(std::wcslen(label)), fmtNav_.Get(),
                           D2D1::RectF(xL + 16.0f, sub ? (rowTop + 5.0f) : rowTop, xR - 260.0f, sub ? (rowTop + 25.0f) : (rowTop + rowH)),
                           brush_.Get());
        }
        if (sub && fmtCardSub_) {
            fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textMuted);
            rt_->DrawTextW(sub, static_cast<UINT32>(std::wcslen(sub)), fmtCardSub_.Get(),
                           D2D1::RectF(xL + 16.0f, rowTop + 25.0f, xR - 260.0f, rowTop + rowH - 5.0f), brush_.Get());
        }
        wchar_t pctBuf[16];
        std::swprintf(pctBuf, 16, L"%d%%", curVal);
        if (fmtMetric_) {
            fmtMetric_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            fmtMetric_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(sliderHovOrDrag ? theme_.textPrimary : theme_.textSecondary);
            rt_->DrawTextW(pctBuf, static_cast<UINT32>(std::wcslen(pctBuf)), fmtMetric_.Get(),
                           D2D1::RectF(xR - 54.0f, rowTop, xR - 16.0f, rowTop + rowH), brush_.Get());
        }
        outSliderRc = D2D1::RectF(xR - 252.0f, midS - 12.0f, xR - 60.0f, midS + 12.0f);
        D2D1_RECT_F track = D2D1::RectF(outSliderRc.left + 4.0f, midS - 2.0f, outSliderRc.right - 4.0f, midS + 2.0f);
        brush_->SetColor(theme_.bgInput);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(track, 2.0f, 2.0f), brush_.Get());
        float span = static_cast<float>(std::max(1, maxVal - minVal));
        if (defaultTickVal > minVal && defaultTickVal < maxVal) {
            float defX = track.left + (track.right - track.left) * (static_cast<float>(defaultTickVal - minVal) / span);
            brush_->SetColor(theme_.borderStrong);
            rt_->DrawLine(D2D1::Point2F(defX, midS - 5.0f), D2D1::Point2F(defX, midS + 5.0f), brush_.Get(), 1.0f);
        }
        float ratio = std::clamp(static_cast<float>(curVal - minVal) / span, 0.0f, 1.0f);
        float knobX = track.left + (track.right - track.left) * ratio;
        brush_->SetColor(theme_.accent);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(track.left, track.top, knobX, track.bottom), 2.0f, 2.0f), brush_.Get());
        float outerR = sliderHovOrDrag ? 9.0f : 8.0f;
        float innerR = sliderHovOrDrag ? 4.8f : 4.0f;
        brush_->SetColor(theme_.bgSurface);
        rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(knobX, midS), outerR, outerR), brush_.Get());
        brush_->SetColor(sliderHovOrDrag ? theme_.accent : theme_.borderStrong);
        rt_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(knobX, midS), outerR, outerR), brush_.Get(), 1.0f);
        brush_->SetColor(theme_.accent);
        rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(knobX, midS), innerR, innerR), brush_.Get());
    };

    if (settingsCategory_ == 0) {
        // ---- Category 0: 悬浮窗 (with Live Interactive Wallpaper Preview!) ----
        const float stageH = 136.0f;
        D2D1_RECT_F rcStage = D2D1::RectF(xL, y, xR, y + stageH);

        // Split light/dark realistic desktop backdrop with crisp rounded corners on ALL 4 corners!
        float midStageX = (rcStage.left + rcStage.right) * 0.5f;
        brush_->SetColor(ColorHex(0xF6F7F9));
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcStage, 8.0f, 8.0f), brush_.Get());
        brush_->SetColor(ColorHex(0x1E232C));
        rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(midStageX, rcStage.top, rcStage.right, rcStage.bottom), 8.0f, 8.0f), brush_.Get());
        rt_->FillRectangle(D2D1::RectF(midStageX, rcStage.top, midStageX + 10.0f, rcStage.bottom), brush_.Get());

        rt_->PushAxisAlignedClip(rcStage, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        for (float ly = rcStage.top + 18.0f; ly < rcStage.bottom - 10.0f; ly += 20.0f) {
            brush_->SetColor(ColorHex(0xD4D8E0));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcStage.left + 20.0f, ly, midStageX - 24.0f, ly + 6.0f), 3.0f, 3.0f), brush_.Get());
            brush_->SetColor(ColorHex(0x303846));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(midStageX + 20.0f, ly, rcStage.right - 24.0f, ly + 6.0f), 3.0f, 3.0f), brush_.Get());
        }

        // Render ACTUAL live floating overlay centered inside the stage!
        float ovW = 0.0f, ovH = 0.0f;
        overlay_.ComputeDesiredDipSize(ovW, ovH);
        float maxW = (rcStage.right - rcStage.left) - 48.0f;
        float maxH = stageH - 18.0f;
        float sc = std::min(1.0f, std::min(maxW / std::max(1.0f, ovW), maxH / std::max(1.0f, ovH)));
        float drawW = ovW * sc;
        float drawH = ovH * sc;
        float ox = (rcStage.left + rcStage.right - drawW) * 0.5f;
        float oy = (rcStage.top + rcStage.bottom - drawH) * 0.5f;

        D2D1_MATRIX_3X2_F prevTf{};
        rt_->GetTransform(&prevTf);
        rt_->SetTransform(D2D1::Matrix3x2F::Scale(sc, sc) * D2D1::Matrix3x2F::Translation(ox, oy) * prevTf);
        overlay_.RenderPreviewAt(rt_, 0.0f, 0.0f, ovW, ovH);
        rt_->SetTransform(prevTf);

        // Quiet corner label (dynamic width for EN/JA/CN)
        if (fmtBadge_) {
            const wchar_t* pvTag = I18n::Tr(I18n::S::SetLivePreview);
            float tagW = std::max(64.0f, MeasureTextWidthDip(pvTag, fmtBadge_.Get(), 140.0f) + 16.0f);
            D2D1_RECT_F rcTag = D2D1::RectF(rcStage.left + 10.0f, rcStage.top + 8.0f, rcStage.left + 10.0f + tagW, rcStage.top + 26.0f);
            brush_->SetColor(ColorHex(0xFFFFFF, 0.90f));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcTag, 4.0f, 4.0f), brush_.Get());
            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(ColorHex(0x3F3F46));
            rt_->DrawTextW(pvTag, static_cast<UINT32>(std::wcslen(pvTag)), fmtBadge_.Get(), rcTag, brush_.Get());
        }
        rt_->PopAxisAlignedClip();

        brush_->SetColor(theme_.borderSubtle);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcStage, 8.0f, 8.0f), brush_.Get(), 1.0f);
        y += stageH + 10.0f;

        // Card 1: 外观与布局 (7 rows, taller 48px rows where subtitles exist)
        drawGroupLabel(I18n::Tr(I18n::S::SetGrpOvAppear));
        const float rH = 42.0f;
        const float rSubH = 48.0f;
        float cTop = y;
        drawCardBg(cTop, cTop + rH * 4.0f + rSubH * 3.0f);

        drawRowSegment(y, rH, I18n::Tr(I18n::S::SetOvStyle), nullptr, SET_OV_STYLE, static_cast<int>(settings_.overlayStyle), isWideLang ? 344.0f : 312.0f,
                       { I18n::Tr(I18n::S::StyleDarkGlass), I18n::Tr(I18n::S::StyleUltraClear),
                         I18n::Tr(I18n::S::StyleFollowTheme), I18n::Tr(I18n::S::StyleLightGlass) });
        y += rH; drawRowSep(y);

        drawRowSegment(y, rH, I18n::Tr(I18n::S::SetOvLayout), nullptr, SET_OV_LAYOUT, static_cast<int>(settings_.overlayLayout), isWideLang ? 286.0f : 252.0f,
                       { I18n::Tr(I18n::S::LayoutStandard), I18n::Tr(I18n::S::LayoutCompactBar), I18n::Tr(I18n::S::LayoutMiniCard) });
        y += rH; drawRowSep(y);

        // Row 3: Background Opacity Slider
        drawRowSlider(y, rH, I18n::Tr(I18n::S::SetOvOpacity), nullptr,
                      static_cast<int>(settings_.overlayOpacity), 35, 100, -1, rcOpacitySlider_,
                      hoveredOpacitySlider_ || draggingOpacitySlider_);
        y += rH; drawRowSep(y);

        // Row 4: Overlay Width Slider (70%..140%, synced with direct edge-drag resizing!)
        drawRowSlider(y, rSubH, I18n::Tr(I18n::S::SetOvWidth), I18n::Tr(I18n::S::SetOvWidthSub),
                      static_cast<int>(settings_.overlayWidthScale), 70, 140, 100, rcWidthSlider_,
                      hoveredWidthSlider_ || draggingWidthSlider_);
        y += rSubH; drawRowSep(y);

        drawRowToggle(xL, xR, y, rH, I18n::Tr(I18n::S::SetOvAutoHide), nullptr, SET_OV_AUTOHIDE, settings_.overlayAutoHideHeader);
        y += rH; drawRowSep(y);

        drawRowToggle(xL, xR, y, rSubH, I18n::Tr(I18n::S::SetOvHideFullscreen), I18n::Tr(I18n::S::SetOvHideFullscreenSub),
                      SET_OV_HIDE_FULLSCREEN, settings_.overlayHideOnFullscreen);
        y += rSubH; drawRowSep(y);

        drawRowToggle(xL, xR, y, rSubH, I18n::Tr(I18n::S::SetOvClickThrough), I18n::Tr(I18n::S::SetOvClickThroughSub), SET_OV_CLICKTHROUGH, overlay_.IsClickThrough());
        y += rSubH + 10.0f;

        // Card 2: 显示内容 (Compact 2-column grid -> 3 clean rows, fits with zero scrollbar!)
        drawGroupLabel(I18n::Tr(I18n::S::SetGrpOvContent));
        const float tH = 37.0f;
        float c2Top = y;
        drawCardBg(c2Top, c2Top + tH * 3.0f);
        float midX = (xL + xR) * 0.5f;

        drawRowToggle(xL, midX, y, tH, I18n::Tr(I18n::S::MetricCpu), nullptr, SET_OV_SHOW_CPU, settings_.ovShowCpu);
        drawRowToggle(midX, xR, y, tH, I18n::Tr(I18n::S::MetricMem), nullptr, SET_OV_SHOW_MEM, settings_.ovShowMem);
        y += tH; drawRowSep(y);

        drawRowToggle(xL, midX, y, tH, I18n::Tr(I18n::S::MetricNet), nullptr, SET_OV_SHOW_NET, settings_.ovShowNet);
        drawRowToggle(midX, xR, y, tH, I18n::Tr(I18n::S::SetOvDiskRw), nullptr, SET_OV_SHOW_DISK, settings_.ovShowDisk);
        y += tH; drawRowSep(y);

        drawRowToggle(xL, midX, y, tH, I18n::Tr(I18n::S::MetricGpu), nullptr, SET_OV_SHOW_GPU, settings_.ovShowGpu);
        drawRowToggle(midX, xR, y, tH, I18n::Tr(I18n::S::SetOvPinnedProcs), nullptr, SET_OV_SHOW_PINNED, settings_.ovShowPinned);

        brush_->SetColor(theme_.borderSubtle);
        rt_->DrawLine(D2D1::Point2F(midX, c2Top + 8.0f), D2D1::Point2F(midX, c2Top + tH * 3.0f - 8.0f), brush_.Get(), 1.0f);
        y += tH + 8.0f;

    } else if (settingsCategory_ == 1) {
        // ---- Category 1: 显示与格式 ----
        drawGroupLabel(I18n::Tr(I18n::S::SetGrpDashboard));
        const float metricCardH = 88.0f;
        float c0Top = y;
        drawCardBg(c0Top, c0Top + metricCardH);

        int selCount = 0;
        for (int b = 0; b < 5; ++b) {
            if ((metricEditMask_ & (1u << b)) != 0) ++selCount;
        }
        if (fmtNav_) {
            fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textPrimary);
            const wchar_t* pickHdr = I18n::Tr(I18n::S::SetDashPick4);
            rt_->DrawTextW(pickHdr, static_cast<UINT32>(std::wcslen(pickHdr)), fmtNav_.Get(),
                           D2D1::RectF(xL + 16.0f, y + 8.0f, xR - 180.0f, y + 30.0f), brush_.Get());
        }
        if (fmtCardSub_) {
            wchar_t cntTxt[64];
            if (selCount < 4) {
                std::swprintf(cntTxt, 64, I18n::Tr(I18n::S::SetDashPickMoreFmt), selCount, 4 - selCount);
            } else {
                wcsncpy_s(cntTxt, I18n::Tr(I18n::S::SetDashPicked4), _TRUNCATE);
            }
            fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(selCount < 4 ? theme_.amber : theme_.textMuted);
            rt_->DrawTextW(cntTxt, static_cast<UINT32>(std::wcslen(cntTxt)), fmtCardSub_.Get(),
                           D2D1::RectF(xR - 260.0f, y + 8.0f, xR - 16.0f, y + 30.0f), brush_.Get());
        }

        // 5 refined monochrome selectable metric chips (tactile Obsidian Graphite checkmarks, zero harsh blue!)
        const wchar_t* metricNames[5] = {
            I18n::Tr(I18n::S::MetricCpu),
            I18n::Tr(I18n::S::MetricMem),
            I18n::Tr(I18n::S::MetricDisk),
            I18n::Tr(I18n::S::MetricNet),
            I18n::Tr(I18n::S::MetricGpu)
        };
        float chipGap = 8.0f;
        float chipAreaL = xL + 16.0f;
        float chipAreaR = xR - 16.0f;
        float chipW = (chipAreaR - chipAreaL - chipGap * 4.0f) / 5.0f;
        float chipY0 = y + 40.0f;
        float chipY1 = y + 74.0f;

        for (int b = 0; b < 5; ++b) {
            bool on = (metricEditMask_ & (1u << b)) != 0;
            const int hitIdx = static_cast<int>(settingsHits_.size());
            bool hov = (hoveredSettingsHitIdx_ == hitIdx);
            float cx0 = chipAreaL + static_cast<float>(b) * (chipW + chipGap);
            D2D1_RECT_F rcChip = D2D1::RectF(cx0, chipY0, cx0 + chipW, chipY1);

            if (on && !theme_.isDark) {
                brush_->SetColor(ColorHex(0x000000, 0.04f));
                rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcChip.left, rcChip.top + 1.0f, rcChip.right, rcChip.bottom + 1.0f), 6.5f, 6.5f), brush_.Get());
            }
            brush_->SetColor(hov ? theme_.bgRowHover : (on ? (theme_.isDark ? theme_.bgElevated : theme_.bgSurface) : theme_.bgElevated));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcChip, 6.5f, 6.5f), brush_.Get());
            brush_->SetColor(on ? theme_.accent : (hov ? theme_.borderStrong : theme_.borderSubtle));
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcChip, 6.5f, 6.5f), brush_.Get(), on ? 1.25f : 1.0f);

            // Crisp filled Obsidian badge with vector checkmark when selected, quiet subtle ring when off
            float dotX = cx0 + 16.0f;
            float dotY = (chipY0 + chipY1) * 0.5f;
            if (on) {
                brush_->SetColor(theme_.accent);
                rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(dotX, dotY), 6.5f, 6.5f), brush_.Get());
                UiDraw::DrawIconCheck(rt_, brush_.Get(), roundStroke_.Get(), dotX, dotY, 4.4f,
                                      theme_.isDark ? ColorHex(0x111317) : ColorHex(0xFFFFFF));
            } else {
                brush_->SetColor(theme_.borderStrong);
                rt_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(dotX, dotY), 6.0f, 6.0f), brush_.Get(), 1.1f);
            }

            if (fmtBadge_) {
                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(on ? theme_.textPrimary : theme_.textMuted);
                rt_->DrawTextW(metricNames[b], static_cast<UINT32>(std::wcslen(metricNames[b])), fmtBadge_.Get(),
                               D2D1::RectF(cx0 + 28.0f, chipY0, rcChip.right - 6.0f, chipY1), brush_.Get());
            }
            settingsHits_.push_back({ SET_DASH_METRIC, b, rcChip });
        }
        y += metricCardH + 14.0f;

        drawGroupLabel(I18n::Tr(I18n::S::SetGrpFormat));
        const float rH = 48.0f;
        float c1Top = y;
        drawCardBg(c1Top, c1Top + rH * 3.0f);

        drawRowSegment(y, rH, I18n::Tr(I18n::S::SetNetUnit), nullptr, SET_FMT_NET_UNIT, static_cast<int>(settings_.netUnitMode), 240.0f,
                       { I18n::Tr(I18n::S::NetUnitAuto), L"Mbps", I18n::Tr(I18n::S::NetUnitFixedKB) });
        y += rH; drawRowSep(y);

        drawRowSegment(y, rH, I18n::Tr(I18n::S::SetOvMemMode), nullptr, SET_FMT_MEM_MODE, static_cast<int>(settings_.memDisplayMode), 240.0f,
                       { I18n::Tr(I18n::S::MemModePercent), I18n::Tr(I18n::S::MemModeUsedGB), I18n::Tr(I18n::S::MemModeBoth) });
        y += rH; drawRowSep(y);

        drawRowToggle(xL, xR, y, rH, I18n::Tr(I18n::S::SetShowDecimals), I18n::Tr(I18n::S::SetShowDecimalsSub), SET_FMT_DECIMALS, settings_.showDecimals);
        y += rH + 14.0f;

        drawGroupLabel(I18n::Tr(I18n::S::SetGrpTable));
        float c2Top = y;
        drawCardBg(c2Top, c2Top + rH * 2.0f);

        drawRowSegment(y, rH, I18n::Tr(I18n::S::SetListMode), nullptr, SET_GEN_FLAT_VIEW, settings_.flatProcessView ? 1 : 0, 210.0f,
                       { I18n::Tr(I18n::S::ListModeGroup), I18n::Tr(I18n::S::ListModeFlat) });
        y += rH; drawRowSep(y);

        drawRowSegment(y, rH, I18n::Tr(I18n::S::SetExtraCol), nullptr, SET_GEN_EXTRA_COL, static_cast<int>(settings_.extraColumn), 240.0f,
                       { I18n::Tr(I18n::S::ExtraThreads), I18n::Tr(I18n::S::ExtraHandles), I18n::Tr(I18n::S::ExtraCommit) });
        y += rH + 14.0f;

    } else {
        // ---- Category 2: 常规 (Appearance, Language, Sampling, Window & Tools) ----
        drawGroupLabel(I18n::Tr(I18n::S::SetGrpAppearLang));
        const float rH = 44.0f;
        float c1Top = y;
        drawCardBg(c1Top, c1Top + rH * 3.0f);

        drawRowSegment(y, rH, I18n::Tr(I18n::S::SetLanguage), nullptr, SET_GEN_LANGUAGE, static_cast<int>(settings_.language), 280.0f,
                       { I18n::Tr(I18n::S::LangAuto), L"简中", L"繁中", L"EN", L"日本語" });
        y += rH; drawRowSep(y);

        drawRowSegment(y, rH, I18n::Tr(I18n::S::SetTheme), nullptr, SET_GEN_THEME, settings_.isDarkTheme ? 1 : 0, 180.0f,
                       { I18n::Tr(I18n::S::ThemeLight), I18n::Tr(I18n::S::ThemeDark) });
        y += rH; drawRowSep(y);

        int rateIdx = (settings_.refreshIntervalMs == 500) ? 0 :
                      (settings_.refreshIntervalMs == 1000 ? 1 :
                      (settings_.refreshIntervalMs == 2000 ? 2 : 3));
        drawRowSegment(y, rH, I18n::Tr(I18n::S::SetRefreshRate), nullptr, SET_GEN_REFRESH, rateIdx, 240.0f,
                       { L"0.5s", L"1.0s", L"2.0s", I18n::Tr(I18n::S::RatePause) });
        y += rH + 14.0f;

        drawGroupLabel(I18n::Tr(I18n::S::SetGrpWindowTray));
        float c2Top = y;
        drawCardBg(c2Top, c2Top + rH * 2.0f);

        drawRowSegment(y, rH, I18n::Tr(I18n::S::SetCloseAction), nullptr, SET_GEN_CLOSE_TRAY, settings_.closeToTray ? 0 : 1, isWideLang ? 268.0f : 236.0f,
                       { I18n::Tr(I18n::S::CloseToTray), I18n::Tr(I18n::S::CloseExit) });
        y += rH; drawRowSep(y);

        drawRowToggle(xL, xR, y, rH, I18n::Tr(I18n::S::SetAlwaysOnTop), nullptr, SET_GEN_TOPMOST, settings_.mainAlwaysOnTop);
        y += rH + 14.0f;

        drawGroupLabel(I18n::Tr(I18n::S::SetGrpTools));
        float c3Top = y;
        drawCardBg(c3Top, c3Top + rH * 2.0f);

        drawRowActionBtn(y, rH, I18n::Tr(I18n::S::SetRunTaskLabel), I18n::Tr(I18n::S::SetRunTaskSub), I18n::Tr(I18n::S::SetRunTaskBtn), SET_ACT_RUN_TASK);
        y += rH; drawRowSep(y);

        drawRowActionBtn(y, rH, I18n::Tr(I18n::S::SetPinnedAppsLabel), I18n::Tr(I18n::S::SetPinnedAppsSub),
                         I18n::Tr(clearPinsPending ? I18n::S::BtnClickConfirm : I18n::S::SetPinnedAppsBtn), SET_ACT_CLEAR_PINS, clearPinsPending);
        y += rH + 14.0f;

        // Card 4: 软件更新 (Online GitHub Auto-Update + Direct Releases URL for manual update)
        drawGroupLabel(I18n::Tr(I18n::S::SetGrpUpdate));
        float c4Top = y;
        drawCardBg(c4Top, c4Top + rH * 3.0f);

        drawRowToggle(xL, xR, y, rH, I18n::Tr(I18n::S::SetAutoUpdateLabel), I18n::Tr(I18n::S::SetAutoUpdateSub),
                      SET_GEN_AUTO_UPDATE, settings_.autoCheckUpdates);
        y += rH; drawRowSep(y);

        {
            UpdateStatus ust = updater_.GetStatus();
            wchar_t subBuf[192]{};
            const wchar_t* btnTxt = I18n::Tr(I18n::S::UpdBtnCheck);
            const wchar_t* viaTxt = I18n::Tr(ust.usedSystemProxy ? I18n::S::UpdViaProxy : I18n::S::UpdViaDirect);

            switch (ust.phase) {
            case UpdatePhase::Idle:
                std::swprintf(subBuf, 192, I18n::Tr(I18n::S::UpdCurVerFmt), ust.currentVersion.c_str());
                btnTxt = I18n::Tr(I18n::S::UpdBtnCheck);
                break;
            case UpdatePhase::Checking:
                wcsncpy_s(subBuf, I18n::Tr(I18n::S::UpdChecking), _TRUNCATE);
                btnTxt = I18n::Tr(I18n::S::UpdBtnChecking);
                break;
            case UpdatePhase::UpToDate:
                std::swprintf(subBuf, 192, I18n::Tr(I18n::S::UpdUpToDateFmt), ust.currentVersion.c_str(), viaTxt);
                btnTxt = I18n::Tr(I18n::S::UpdBtnCheck);
                break;
            case UpdatePhase::Available: {
                std::wstring szStr = ust.assetSizeBytes > 0 ? FormatBytesMemory(ust.assetSizeBytes) : viaTxt;
                std::swprintf(subBuf, 192, I18n::Tr(I18n::S::UpdAvailableFmt), ust.latestTag.c_str(), szStr.c_str());
                btnTxt = I18n::Tr(I18n::S::UpdBtnDownload);
                break;
            }
            case UpdatePhase::Downloading:
                std::swprintf(subBuf, 192, I18n::Tr(I18n::S::UpdDownloadingFmt), ust.latestTag.c_str(), ust.progressPercent);
                btnTxt = I18n::Tr(I18n::S::UpdBtnChecking);
                break;
            case UpdatePhase::ReadyToRestart:
                wcsncpy_s(subBuf, I18n::Tr(I18n::S::UpdRestarting), _TRUNCATE);
                btnTxt = I18n::Tr(I18n::S::UpdBtnChecking);
                break;
            case UpdatePhase::Failed:
                if (ust.error == UpdateError::InvalidPayload) wcsncpy_s(subBuf, I18n::Tr(I18n::S::UpdFailInvalid), _TRUNCATE);
                else if (ust.error == UpdateError::WriteFailed) wcsncpy_s(subBuf, I18n::Tr(I18n::S::UpdFailWrite), _TRUNCATE);
                else wcsncpy_s(subBuf, I18n::Tr(I18n::S::UpdFailNetwork), _TRUNCATE);
                btnTxt = I18n::Tr(I18n::S::UpdBtnRetry);
                break;
            }

            drawRowActionBtn(y, rH, I18n::Tr(I18n::S::SetUpdateCheckLabel), subBuf, btnTxt, SET_ACT_UPDATE);

            // Subtle download progress bar along bottom edge of row when downloading
            if (ust.phase == UpdatePhase::Downloading) {
                float barL = xL + 16.0f;
                float barR = xR - 116.0f;
                float barY = y + rH - 4.0f;
                brush_->SetColor(theme_.bgInput);
                rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(barL, barY, barR, barY + 2.5f), 1.2f, 1.2f), brush_.Get());
                float fw = (barR - barL) * std::clamp(static_cast<float>(ust.progressPercent) / 100.0f, 0.02f, 1.0f);
                brush_->SetColor(theme_.accent);
                rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(barL, barY, barL + fw, barY + 2.5f), 1.2f, 1.2f), brush_.Get());
            }
        }
        y += rH; drawRowSep(y);

        // Row 3: Repository Releases URL (clickable link + Copy URL + Open Page buttons)
        {
            float midY = y + rH * 0.5f;
            const wchar_t* relTitle = I18n::Tr(I18n::S::SetUpdateReleasesLabel);
            const wchar_t* relUrl   = WINMONITOR_RELEASES_URL_W;
            const float btnsLeft    = xR - 186.0f;

            if (fmtNav_) {
                fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textPrimary);
                rt_->DrawTextW(relTitle, static_cast<UINT32>(std::wcslen(relTitle)), fmtNav_.Get(),
                               D2D1::RectF(xL + 16.0f, y + 6.0f, btnsLeft - 10.0f, y + 24.0f), brush_.Get());
            }
            const int urlHitIdx = static_cast<int>(settingsHits_.size());
            D2D1_RECT_F rcUrlHit = D2D1::RectF(xL + 16.0f, y + 23.0f, btnsLeft - 10.0f, y + rH - 4.0f);
            if (fmtCardSub_) {
                fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.chartBlue);
                rt_->DrawTextW(relUrl, static_cast<UINT32>(std::wcslen(relUrl)), fmtCardSub_.Get(), rcUrlHit, brush_.Get());
                if (hoveredSettingsHitIdx_ == urlHitIdx) {
                    float uw = MeasureTextWidthDip(relUrl, fmtCardSub_.Get(), rcUrlHit.right - rcUrlHit.left);
                    rt_->DrawLine(D2D1::Point2F(rcUrlHit.left, rcUrlHit.bottom - 1.5f),
                                  D2D1::Point2F(std::min(rcUrlHit.right, rcUrlHit.left + uw), rcUrlHit.bottom - 1.5f),
                                  brush_.Get(), 1.0f);
                }
            }
            settingsHits_.push_back({ SET_ACT_OPEN_RELEASES, 0, rcUrlHit });

            bool recentlyCopied = (releasesCopiedTick_ != 0 && (GetTickCount64() - releasesCopiedTick_) < 2200);
            const wchar_t* copyTxt = I18n::Tr(recentlyCopied ? I18n::S::UpdBtnCopied : I18n::S::UpdBtnCopyLink);
            const wchar_t* openTxt = I18n::Tr(I18n::S::UpdBtnOpenReleases);

            D2D1_RECT_F rcBtnCopy = D2D1::RectF(xR - 180.0f, midY - 14.0f, xR - 110.0f, midY + 14.0f);
            D2D1_RECT_F rcBtnOpen = D2D1::RectF(xR - 104.0f, midY - 14.0f, xR - 16.0f, midY + 14.0f);

            auto drawMiniBtn = [&](const D2D1_RECT_F& r, const wchar_t* txt, bool highlightGreen, int ctrlId) {
                const int hitIdx = static_cast<int>(settingsHits_.size());
                bool hov = (hoveredSettingsHitIdx_ == hitIdx);
                brush_->SetColor(highlightGreen ? theme_.greenSoft : (hov ? theme_.bgRowHover : theme_.bgElevated));
                rt_->FillRoundedRectangle(D2D1::RoundedRect(r, 5.5f, 5.5f), brush_.Get());
                brush_->SetColor(highlightGreen ? theme_.green : (hov ? theme_.accentBorder : theme_.borderStrong));
                rt_->DrawRoundedRectangle(D2D1::RoundedRect(r, 5.5f, 5.5f), brush_.Get(), 1.0f);
                if (fmtBadge_) {
                    fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                    fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                    brush_->SetColor(highlightGreen ? theme_.green : theme_.textPrimary);
                    rt_->DrawTextW(txt, static_cast<UINT32>(std::wcslen(txt)), fmtBadge_.Get(), r, brush_.Get());
                }
                settingsHits_.push_back({ ctrlId, 0, r });
            };
            drawMiniBtn(rcBtnCopy, copyTxt, recentlyCopied, SET_ACT_COPY_RELEASES);
            drawMiniBtn(rcBtnOpen, openTxt, false, SET_ACT_OPEN_RELEASES);
        }
        y += rH + 14.0f;
    }

    float totalContentH = (y - startY) + 12.0f;
    float viewH = clipRc.bottom - clipRc.top;
    settingsMaxScrollY_ = std::max(0.0f, totalContentH - viewH);
    if (scrollSettingsToBottom_) {
        scrollSettingsToBottom_ = false;
        if (settingsMaxScrollY_ > 1.0f && settingsScrollY_ < settingsMaxScrollY_) {
            settingsScrollY_ = settingsMaxScrollY_;
            if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
        }
    }
    settingsScrollY_ = std::clamp(settingsScrollY_, 0.0f, settingsMaxScrollY_);

    rt_->PopAxisAlignedClip();

    if (settingsMaxScrollY_ > 1.0f) {
        float trackH = viewH - 16.0f;
        float thumbH = std::clamp((viewH / totalContentH) * trackH, 28.0f, trackH);
        float thumbY = clipRc.top + 8.0f + (settingsScrollY_ / settingsMaxScrollY_) * (trackH - thumbH);
        rcSettingsScrollTrack_ = D2D1::RectF(canvasR - 10.0f, clipRc.top + 8.0f, canvasR, clipRc.bottom - 8.0f);
        rcSettingsScrollThumb_ = D2D1::RectF(canvasR - 7.0f, thumbY, canvasR - 2.0f, thumbY + thumbH);
        brush_->SetColor(draggingSettingsScrollbar_ ? theme_.accent : theme_.borderStrong);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcSettingsScrollThumb_, 2.5f, 2.5f), brush_.Get());
    }
}

void MainWindow::UpdateOpacityFromMouseX(float mx) {
    float trackL = rcOpacitySlider_.left + 4.0f;
    float trackR = rcOpacitySlider_.right - 4.0f;
    if (trackR <= trackL) return;
    float ratio = std::clamp((mx - trackL) / (trackR - trackL), 0.0f, 1.0f);
    uint8_t newOp = static_cast<uint8_t>(35 + static_cast<int>(ratio * 65.0f + 0.5f));
    if (newOp != settings_.overlayOpacity) {
        settings_.overlayOpacity = newOp;
        overlay_.ApplySettings(settings_);
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void MainWindow::UpdateWidthScaleFromMouseX(float mx) {
    float trackL = rcWidthSlider_.left + 4.0f;
    float trackR = rcWidthSlider_.right - 4.0f;
    if (trackR <= trackL) return;
    float ratio = std::clamp((mx - trackL) / (trackR - trackL), 0.0f, 1.0f);
    uint8_t newScale = static_cast<uint8_t>(70 + static_cast<int>(ratio * 70.0f + 0.5f));
    if (newScale != settings_.overlayWidthScale) {
        settings_.overlayWidthScale = newScale;
        overlay_.ApplySettings(settings_);
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

bool MainWindow::IsMetricSelected(MetricKind kind) const noexcept {
    return (metricEditMask_ & static_cast<uint8_t>(1u << static_cast<uint8_t>(kind))) != 0;
}

void MainWindow::ToggleDashboardMetric(MetricKind kind) {
    const uint8_t bit = static_cast<uint8_t>(1u << static_cast<uint8_t>(kind));
    int count = 0;
    for (int b = 0; b < 5; ++b) {
        if ((metricEditMask_ & (1u << b)) != 0) ++count;
    }

    if ((metricEditMask_ & bit) != 0) {
        // Allow unchecking down to 3 (or lower while user picks replacements), keeping at least 1 selected
        if (count > 1) {
            metricEditMask_ &= static_cast<uint8_t>(~bit);
        }
    } else {
        if (count >= 4) {
            // 1-click smart swap: replace the 4th active slot with the newly clicked metric!
            uint8_t dropBit = static_cast<uint8_t>(1u << static_cast<uint8_t>(settings_.dashboardMetrics[3]));
            metricEditMask_ &= static_cast<uint8_t>(~dropBit);
        }
        metricEditMask_ |= bit;
    }

    // Re-count; if exactly 4 metrics are selected, apply immediately in clean canonical order!
    int newCount = 0;
    std::array<MetricKind, 4> next{};
    for (int b = 0; b < 5; ++b) {
        if ((metricEditMask_ & (1u << b)) != 0) {
            if (newCount < 4) next[newCount] = static_cast<MetricKind>(b);
            ++newCount;
        }
    }
    if (newCount == 4) {
        settings_.dashboardMetrics = next;
        ApplySettingsToAll(true);
    } else {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void MainWindow::FinalizeDashboardMetricSelection() {
    int count = 0;
    for (int b = 0; b < 5; ++b) {
        if ((metricEditMask_ & (1u << b)) != 0) ++count;
    }
    if (count != 4) {
        // Restore mask cleanly from last valid 4-slot settings_
        metricEditMask_ = 0;
        for (MetricKind mk : settings_.dashboardMetrics) {
            metricEditMask_ |= static_cast<uint8_t>(1u << static_cast<uint8_t>(mk));
        }
    }
}

bool MainWindow::HandleSettingsMouseDown(float mx, float my) {
    if (!HitRect(rcSettingsPanel_, mx, my)) {
        return false; // Let top toolbar buttons/tabs handle clicks seamlessly!
    }
    for (int i = 0; i < 3; ++i) {
        if (HitRect(rcSettingsCats_[i], mx, my)) {
            if (settingsCategory_ != i) {
                FinalizeDashboardMetricSelection();
                settingsCategory_ = i;
                settingsScrollY_ = 0.0f;
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return true;
        }
    }
    if (HitRect(rcSettingsClose_, mx, my)) {
        FinalizeDashboardMetricSelection();
        settingsOpen_ = false;
        InvalidateRect(hwnd_, nullptr, FALSE);
        return true;
    }
    if (HitRect(rcSettingsReset_, mx, my)) {
        ULONGLONG now = GetTickCount64();
        if (resetConfirmTick_ != 0 && (now - resetConfirmTick_) < 3000) {
            resetConfirmTick_ = 0;
            settings_ = AppSettings{};
            metricEditMask_ = 0x0F;
            overlay_.SetClickThrough(false);
            ApplySettingsToAll(true);
        } else {
            resetConfirmTick_ = now;
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return true;
    }
    if (HitRect(rcSettingsScrollThumb_, mx, my)) {
        draggingSettingsScrollbar_ = true;
        settingsScrollDragStartMouseY_ = my;
        settingsScrollDragStartY_ = settingsScrollY_;
        SetCapture(hwnd_);
        InvalidateRect(hwnd_, nullptr, FALSE);
        return true;
    }
    if (HitRect(rcSettingsScrollTrack_, mx, my) && settingsMaxScrollY_ > 0.0f) {
        float ratio = (my - rcSettingsScrollTrack_.top) / std::max(1.0f, rcSettingsScrollTrack_.bottom - rcSettingsScrollTrack_.top);
        settingsScrollY_ = std::clamp(ratio * settingsMaxScrollY_, 0.0f, settingsMaxScrollY_);
        InvalidateRect(hwnd_, nullptr, FALSE);
        return true;
    }
    if (HitRect(rcOpacitySlider_, mx, my)) {
        draggingOpacitySlider_ = true;
        SetCapture(hwnd_);
        UpdateOpacityFromMouseX(mx);
        return true;
    }
    if (HitRect(rcWidthSlider_, mx, my)) {
        draggingWidthSlider_ = true;
        SetCapture(hwnd_);
        UpdateWidthScaleFromMouseX(mx);
        return true;
    }

    for (const auto& item : settingsHits_) {
        if (!HitRect(item.rect, mx, my)) continue;
        switch (item.id) {
        case SET_OV_STYLE:        settings_.overlayStyle = static_cast<OverlayStyle>(item.value); break;
        case SET_OV_LAYOUT:       settings_.overlayLayout = static_cast<OverlayLayout>(item.value); break;
        case SET_OV_AUTOHIDE:     settings_.overlayAutoHideHeader = (item.value != 0); break;
        case SET_OV_HIDE_FULLSCREEN: settings_.overlayHideOnFullscreen = (item.value != 0); break;
        case SET_OV_CLICKTHROUGH: overlay_.SetClickThrough(item.value != 0); InvalidateRect(hwnd_, nullptr, FALSE); return true;
        case SET_OV_SHOW_CPU:     settings_.ovShowCpu = (item.value != 0); break;
        case SET_OV_SHOW_MEM:     settings_.ovShowMem = (item.value != 0); break;
        case SET_OV_SHOW_NET:     settings_.ovShowNet = (item.value != 0); break;
        case SET_OV_SHOW_DISK:    settings_.ovShowDisk = (item.value != 0); break;
        case SET_OV_SHOW_GPU:     settings_.ovShowGpu = (item.value != 0); break;
        case SET_OV_SHOW_PINNED:  settings_.ovShowPinned = (item.value != 0); break;
        case SET_DASH_METRIC:     ToggleDashboardMetric(static_cast<MetricKind>(item.value)); return true;
        case SET_FMT_NET_UNIT:    settings_.netUnitMode = static_cast<NetUnitMode>(item.value); break;
        case SET_FMT_MEM_MODE:    settings_.memDisplayMode = static_cast<MemDisplayMode>(item.value); break;
        case SET_FMT_DECIMALS:    settings_.showDecimals = (item.value != 0); break;
        case SET_GEN_THEME:       settings_.isDarkTheme = (item.value != 0); break;
        case SET_GEN_LANGUAGE:    settings_.language = static_cast<AppLanguage>(std::clamp(item.value, 0, 4)); break;
        case SET_GEN_CLOSE_TRAY:  settings_.closeToTray = (item.value == 0); break;
        case SET_GEN_TOPMOST:     settings_.mainAlwaysOnTop = (item.value != 0); break;
        case SET_GEN_FLAT_VIEW:   settings_.flatProcessView = (item.value != 0); break;
        case SET_GEN_EXTRA_COL:   settings_.extraColumn = static_cast<ExtraColumnMode>(item.value); break;
        case SET_GEN_REFRESH:
            settings_.refreshIntervalMs = (item.value == 0) ? 500 : (item.value == 1 ? 1000 : (item.value == 2 ? 2000 : 0));
            break;
        case SET_GEN_AUTO_UPDATE: settings_.autoCheckUpdates = (item.value != 0); break;
        case SET_ACT_RUN_TASK:    RunNewTaskDialog(); return true;
        case SET_ACT_CLEAR_PINS: {
            ULONGLONG now = GetTickCount64();
            if (clearPinsConfirmTick_ != 0 && (now - clearPinsConfirmTick_) < 3000) {
                clearPinsConfirmTick_ = 0;
                grouper_.ClearWatchedGroups();
                grouper_.CollectWatchedSnapshots(watchedSnapshots_);
                overlay_.UpdateData(sysSnap_, watchedSnapshots_);
                RebuildRowsOnly();
            } else {
                clearPinsConfirmTick_ = now;
            }
            InvalidateRect(hwnd_, nullptr, FALSE);
            return true;
        }
        case SET_ACT_UPDATE: {
            UpdateStatus ust = updater_.GetStatus();
            if (ust.phase == UpdatePhase::Available) {
                updater_.DownloadAndApplyAsync([this]() {
                    if (hwnd_) PostMessageW(hwnd_, kWmUpdateExit, 0, 0);
                });
            } else if (ust.phase != UpdatePhase::Checking &&
                       ust.phase != UpdatePhase::Downloading &&
                       ust.phase != UpdatePhase::ReadyToRestart) {
                updater_.CheckForUpdatesAsync(false);
            }
            InvalidateRect(hwnd_, nullptr, FALSE);
            return true;
        }
        case SET_ACT_OPEN_RELEASES:
            ShellExecuteW(hwnd_, L"open", WINMONITOR_RELEASES_URL_W, nullptr, nullptr, SW_SHOWNORMAL);
            return true;
        case SET_ACT_COPY_RELEASES:
            CopyTextToClipboard(hwnd_, WINMONITOR_RELEASES_URL_W);
            releasesCopiedTick_ = GetTickCount64();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return true;
        }
        ApplySettingsToAll(true);
        return true;
    }
    return true;
}

