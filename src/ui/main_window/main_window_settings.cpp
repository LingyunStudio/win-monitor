#include "main_window_internal.h"

using namespace MwInternal;

static D2D1_COLOR_F AccentContrastFg(const D2D1_COLOR_F& bg) noexcept {
    float lum = 0.299f * bg.r + 0.587f * bg.g + 0.114f * bg.b;
    return (lum > 0.58f) ? ColorHex(0x111317) : ColorHex(0xFFFFFF);
}

static D2D1_RECT_F ClipHitToViewport(const D2D1_RECT_F& rc, const D2D1_RECT_F& clip) noexcept {
    return IntersectRectF(rc, clip);
}

static D2D1_RECT_F ClipSliderToViewport(const D2D1_RECT_F& rc, const D2D1_RECT_F& clip) noexcept {
    float t = std::max(rc.top, clip.top);
    float b = std::min(rc.bottom, clip.bottom);
    if (b <= t || rc.right <= rc.left) return D2D1::RectF(0, 0, 0, 0);
    return D2D1::RectF(rc.left, t, rc.right, b);
}

void MainWindow::RenderSettingsPage(float W, float topY, float bottomY) {
    settingsHits_.clear();
    rcOpacitySlider_       = D2D1::RectF(0, 0, 0, 0);
    rcWidthSlider_         = D2D1::RectF(0, 0, 0, 0);
    rcCornerSlider_        = D2D1::RectF(0, 0, 0, 0);
    rcFontScaleSlider_     = D2D1::RectF(0, 0, 0, 0);
    rcSettingsScrollTrack_ = D2D1::RectF(0, 0, 0, 0);
    rcSettingsScrollThumb_ = D2D1::RectF(0, 0, 0, 0);
    rcSettingsPanel_       = D2D1::RectF(0.0f, topY, W, bottomY);

    settingsCategory_ = std::clamp(settingsCategory_, 0, 3);
    const ULONGLONG nowTick = GetTickCount64();
    const bool resetPending     = (resetConfirmTick_ != 0 && (nowTick - resetConfirmTick_) < 3000);
    const bool clearPinsPending = (clearPinsConfirmTick_ != 0 && (nowTick - clearPinsConfirmTick_) < 3000);
    const bool isWideLang       = (I18n::ActiveLangIndex() >= 2);

    const float padX  = 16.0f;
    const float railW = 180.0f;

    // Subtle horizontal separator below top toolbar
    brush_->SetColor(theme_.borderSubtle);
    rt_->DrawLine(D2D1::Point2F(padX, topY), D2D1::Point2F(W - padX, topY), brush_.Get(), 1.0f);

    // ================= Left WinUI 3 Category Navigation Rail =================
    float railX0 = padX;
    float railX1 = railX0 + railW;
    float navY = topY + 18.0f;

    const wchar_t* catLabels[4] = {
        I18n::Tr(I18n::S::SetCatTheme),
        I18n::Tr(I18n::S::SetCatOverlay),
        I18n::Tr(I18n::S::SetCatDisplay),
        I18n::Tr(I18n::S::SetCatGeneral)
    };
    for (int i = 0; i < 4; ++i) {
        D2D1_RECT_F rcItem = D2D1::RectF(railX0, navY, railX1, navY + 34.0f);
        rcSettingsCats_[i] = rcItem;
        bool active = (settingsCategory_ == i);
        bool hov    = (hoveredBtnId_ == 20 + i);

        if (active) {
            brush_->SetColor(theme_.isDark ? ColorHex(0xFFFFFF, 0.07f) : ColorHex(0x000000, 0.055f));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcItem, 6.0f, 6.0f), brush_.Get());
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
        D2D1_COLOR_F icCol = active ? theme_.accent : theme_.textSecondary;
        if (i == 0) {
            UiDraw::DrawIconGlassStyle(rt_, brush_.Get(), icX, icY, 5.4f, icCol);
        } else if (i == 1) {
            UiDraw::DrawIconOverlayPip(rt_, brush_.Get(), icX, icY, 5.8f, 4.4f, icCol);
        } else if (i == 2) {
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
        bool hov     = (hoveredBtnId_ == btnId);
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

    // ================= Right Content Canvas (Self-Measuring SettingsCards) =================
    const float canvasL  = railX1 + 32.0f;
    const float canvasR  = W - padX;
    const float maxCardW = 760.0f;
    const float xL       = canvasL;
    const float xR       = std::min(canvasR - 14.0f, xL + maxCardW);

    D2D1_RECT_F clipRc = D2D1::RectF(canvasL - 6.0f, topY + 1.0f, canvasR, bottomY);
    rt_->PushAxisAlignedClip(clipRc, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    float y = topY + 18.0f - settingsScrollY_;
    const float startY = y;

    if (fmtCardValue_) {
        fmtCardValue_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtCardValue_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(theme_.textPrimary);
        rt_->DrawTextW(catLabels[settingsCategory_], static_cast<UINT32>(std::wcslen(catLabels[settingsCategory_])),
                       fmtCardValue_.Get(), D2D1::RectF(xL, y, xR, y + 28.0f), brush_.Get());
    }
    y += 38.0f;

    auto pushHit = [&](int ctrlId, int value, const D2D1_RECT_F& rc) -> int {
        int idx = static_cast<int>(settingsHits_.size());
        settingsHits_.push_back({ ctrlId, value, ClipHitToViewport(rc, clipRc) });
        return idx;
    };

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

    // Self-measuring card helper: pass exact row heights list so card height never drifts!
    auto beginCard = [&](std::initializer_list<float> rowHeights) -> float {
        float sum = 0.0f;
        for (float h : rowHeights) sum += h;
        drawCardBg(y, y + sum);
        return y + sum;
    };

    auto drawRowSep = [&](float sy) {
        brush_->SetColor(theme_.borderSubtle);
        rt_->DrawLine(D2D1::Point2F(xL + 16.0f, sy), D2D1::Point2F(xR - 16.0f, sy), brush_.Get(), 1.0f);
    };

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
            const int hitIdx = pushHit(ctrlId, idx, rcItem);
            bool active = (idx == currentVal);
            bool hov    = (hoveredSettingsHitIdx_ == hitIdx);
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
            ++idx;
        }
    };

    auto drawRowToggle = [&](float rx0, float rx1, float rowTop, float rowH, const wchar_t* label, const wchar_t* sub, int ctrlId, bool isOn) {
        float midY = rowTop + rowH * 0.5f;
        D2D1_RECT_F rcHit = D2D1::RectF(rx0, rowTop, rx1, rowTop + rowH);
        const int hitIdx = pushHit(ctrlId, isOn ? 0 : 1, rcHit);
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
    };

    auto drawRowActionBtn = [&](float rowTop, float rowH, const wchar_t* label, const wchar_t* sub, const wchar_t* btnTxt, int ctrlId, bool dangerConfirm = false, bool primaryAccent = false) {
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
            brush_->SetColor(primaryAccent ? theme_.accent : theme_.textMuted);
            rt_->DrawTextW(sub, static_cast<UINT32>(std::wcslen(sub)), fmtCardSub_.Get(),
                           D2D1::RectF(xL + 16.0f, rowTop + 24.0f, xR - btnW - 28.0f, rowTop + rowH - 5.0f), brush_.Get());
        }
        D2D1_RECT_F rcBtn = D2D1::RectF(xR - 16.0f - btnW, midY - 14.0f, xR - 16.0f, midY + 14.0f);
        const int hitIdx = pushHit(ctrlId, 0, rcBtn);
        bool hov = (hoveredSettingsHitIdx_ == hitIdx);
        if (dangerConfirm) {
            brush_->SetColor(hov ? theme_.red : theme_.redSoft);
        } else if (primaryAccent) {
            D2D1_COLOR_F ac = theme_.accent;
            ac.a = hov ? 0.88f : 1.0f;
            brush_->SetColor(ac);
        } else {
            brush_->SetColor(hov ? theme_.bgRowHover : theme_.bgElevated);
        }
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtn, 5.5f, 5.5f), brush_.Get());
        brush_->SetColor(dangerConfirm ? theme_.red : (primaryAccent ? theme_.accent : (hov ? theme_.accentBorder : theme_.borderStrong)));
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcBtn, 5.5f, 5.5f), brush_.Get(), 1.0f);
        if (fmtBadge_) {
            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(dangerConfirm ? (hov ? ColorHex(0xFFFFFF) : theme_.red)
                             : (primaryAccent ? AccentContrastFg(theme_.accent) : theme_.textPrimary));
            rt_->DrawTextW(btnTxt, static_cast<UINT32>(std::wcslen(btnTxt)), fmtBadge_.Get(), rcBtn, brush_.Get());
        }
    };

    auto drawRowSlider = [&](float rowTop, float rowH, const wchar_t* label, const wchar_t* sub,
                             int curVal, int minVal, int maxVal, int defaultTickVal,
                             const wchar_t* unitSuffix, D2D1_RECT_F& outSliderRc, bool sliderHovOrDrag) {
        float midS = rowTop + rowH * 0.5f;
        if (fmtNav_) {
            fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textPrimary);
            rt_->DrawTextW(label, static_cast<UINT32>(std::wcslen(label)), fmtNav_.Get(),
                           D2D1::RectF(xL + 16.0f, sub ? (rowTop + 5.0f) : rowTop, xR - 266.0f, sub ? (rowTop + 25.0f) : (rowTop + rowH)),
                           brush_.Get());
        }
        if (sub && fmtCardSub_) {
            fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textMuted);
            rt_->DrawTextW(sub, static_cast<UINT32>(std::wcslen(sub)), fmtCardSub_.Get(),
                           D2D1::RectF(xL + 16.0f, rowTop + 25.0f, xR - 266.0f, rowTop + rowH - 5.0f), brush_.Get());
        }
        wchar_t valBuf[24];
        std::swprintf(valBuf, 24, L"%d%s", curVal, unitSuffix ? unitSuffix : L"");
        if (fmtMetric_) {
            fmtMetric_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            fmtMetric_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(sliderHovOrDrag ? theme_.textPrimary : theme_.textSecondary);
            rt_->DrawTextW(valBuf, static_cast<UINT32>(std::wcslen(valBuf)), fmtMetric_.Get(),
                           D2D1::RectF(xR - 64.0f, rowTop, xR - 16.0f, rowTop + rowH), brush_.Get());
        }
        D2D1_RECT_F rawRc = D2D1::RectF(xR - 258.0f, midS - 12.0f, xR - 68.0f, midS + 12.0f);
        outSliderRc = ClipSliderToViewport(rawRc, clipRc);

        D2D1_RECT_F track = D2D1::RectF(rawRc.left + 4.0f, midS - 2.0f, rawRc.right - 4.0f, midS + 2.0f);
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

    float updateCardRelTopY = -1.0f;

    if (settingsCategory_ == 0) {
        // ==================== Category 0: 外观与主题 ====================
        drawGroupLabel(I18n::Tr(I18n::S::SetGrpThemePresets));

        const float padIn   = 14.0f;
        const float gridGap = 12.0f;
        const float tileH   = 96.0f;
        const float gridCardH = padIn * 2.0f + tileH * 2.0f + gridGap;
        beginCard({ gridCardH });

        const wchar_t* presetNames[6] = {
            I18n::Tr(I18n::S::ThemePresetPorcelain),
            I18n::Tr(I18n::S::ThemePresetWarmPaper),
            I18n::Tr(I18n::S::ThemePresetMistBlue),
            I18n::Tr(I18n::S::ThemePresetObsidian),
            I18n::Tr(I18n::S::ThemePresetMidnight),
            I18n::Tr(I18n::S::ThemePresetOled)
        };

        const float tileW = (xR - xL - padIn * 2.0f - gridGap * 2.0f) / 3.0f;
        for (int idx = 0; idx < 6; ++idx) {
            int row = idx / 3;
            int col = idx % 3;
            float tx0 = xL + padIn + static_cast<float>(col) * (tileW + gridGap);
            float ty0 = y  + padIn + static_cast<float>(row) * (tileH + gridGap);
            D2D1_RECT_F rcTile = D2D1::RectF(tx0, ty0, tx0 + tileW, ty0 + tileH);

            const int hitIdx = pushHit(SET_THEME_PRESET, idx, rcTile);
            bool active = (static_cast<int>(settings_.themePreset) == idx);
            bool hov    = (hoveredSettingsHitIdx_ == hitIdx);

            AppThemePreset pr = static_cast<AppThemePreset>(idx);
            ThemePalette tp = ThemePalette::FromPreset(pr, settings_.accentPreset, settings_.customAccentRgb);

            // Outer tile shell
            brush_->SetColor(active ? theme_.accentSoft : (hov ? theme_.bgRowHover : theme_.bgElevated));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcTile, 8.0f, 8.0f), brush_.Get());

            // Miniature window preview inside upper portion of tile
            D2D1_RECT_F rcMini = D2D1::RectF(tx0 + 8.0f, ty0 + 8.0f, rcTile.right - 8.0f, ty0 + 66.0f);
            brush_->SetColor(tp.bgWindow);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcMini, 5.5f, 5.5f), brush_.Get());

            // Mini top nav bar
            float mW = rcMini.right - rcMini.left;
            brush_->SetColor(tp.bgInput);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcMini.left + 6.0f, rcMini.top + 6.0f, rcMini.left + 6.0f + mW * 0.34f, rcMini.top + 13.0f), 2.5f, 2.5f), brush_.Get());
            brush_->SetColor(tp.accent);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcMini.right - 22.0f, rcMini.top + 6.0f, rcMini.right - 6.0f, rcMini.top + 13.0f), 2.5f, 2.5f), brush_.Get());

            // Mini 2 metric cards
            float mcY0 = rcMini.top + 17.0f;
            float mcY1 = rcMini.top + 31.0f;
            float mcW  = (mW - 16.0f) * 0.5f;
            brush_->SetColor(tp.bgSurface);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcMini.left + 6.0f, mcY0, rcMini.left + 6.0f + mcW, mcY1), 3.0f, 3.0f), brush_.Get());
            rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcMini.left + 10.0f + mcW, mcY0, rcMini.right - 6.0f, mcY1), 3.0f, 3.0f), brush_.Get());
            // Tiny metric bars inside mini cards
            brush_->SetColor(tp.chartBlue);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcMini.left + 10.0f, mcY0 + 4.5f, rcMini.left + 10.0f + mcW * 0.48f, mcY0 + 8.5f), 1.5f, 1.5f), brush_.Get());
            brush_->SetColor(tp.purple);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcMini.left + 14.0f + mcW, mcY0 + 4.5f, rcMini.left + 14.0f + mcW * 1.44f, mcY0 + 8.5f), 1.5f, 1.5f), brush_.Get());

            // Mini process list surface
            D2D1_RECT_F rcList = D2D1::RectF(rcMini.left + 6.0f, rcMini.top + 35.0f, rcMini.right - 6.0f, rcMini.bottom - 5.0f);
            brush_->SetColor(tp.bgSurface);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcList, 3.0f, 3.0f), brush_.Get());
            brush_->SetColor(tp.textPrimary);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcList.left + 5.0f, rcList.top + 4.5f, rcList.left + mW * 0.32f, rcList.top + 7.5f), 1.2f, 1.2f), brush_.Get());
            brush_->SetColor(tp.textMuted);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcList.left + 5.0f, rcList.top + 10.5f, rcList.left + mW * 0.24f, rcList.top + 13.0f), 1.2f, 1.2f), brush_.Get());

            brush_->SetColor(tp.borderStrong);
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcMini, 5.5f, 5.5f), brush_.Get(), 1.0f);

            // Tile label
            if (fmtBadge_) {
                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(active ? theme_.textPrimary : theme_.textSecondary);
                rt_->DrawTextW(presetNames[idx], static_cast<UINT32>(std::wcslen(presetNames[idx])), fmtBadge_.Get(),
                               D2D1::RectF(tx0 + 10.0f, ty0 + 68.0f, rcTile.right - 26.0f, rcTile.bottom - 3.0f), brush_.Get());
            }

            // Active checkmark indicator
            if (active) {
                float cx = rcTile.right - 16.0f;
                float cy = ty0 + 80.5f;
                brush_->SetColor(theme_.accent);
                rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 6.5f, 6.5f), brush_.Get());
                UiDraw::DrawIconCheck(rt_, brush_.Get(), roundStroke_.Get(), cx, cy, 4.2f,
                                      AccentContrastFg(theme_.accent));
            }

            brush_->SetColor(active ? theme_.accent : (hov ? theme_.borderStrong : theme_.borderSubtle));
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcTile, 8.0f, 8.0f), brush_.Get(), active ? 1.75f : 1.0f);
        }
        y += gridCardH + 14.0f;

        // Card 2: 强调色、语言与密度
        drawGroupLabel(I18n::Tr(I18n::S::SetGrpAppearLang));
        const float rAccent = 56.0f;
        const float rStd    = 46.0f;
        beginCard({ rAccent, rStd, rStd });

        // Row 1: Accent Swatches + Custom Color Picker
        {
            float rowTop = y;
            float midY   = rowTop + rAccent * 0.5f;
            const wchar_t* accLabel = I18n::Tr(I18n::S::SetThemeAccent);
            const wchar_t* accSub   = I18n::Tr(I18n::S::SetThemeAccentSub);

            const float customBtnW = 86.0f;
            const float swatchR    = 9.5f;
            const float swatchStep = 26.0f;
            const float customL    = xR - 16.0f - customBtnW;
            const float swatchesL  = customL - 12.0f - 7.0f * swatchStep + (swatchStep - swatchR * 2.0f);

            if (fmtNav_) {
                fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textPrimary);
                rt_->DrawTextW(accLabel, static_cast<UINT32>(std::wcslen(accLabel)), fmtNav_.Get(),
                               D2D1::RectF(xL + 16.0f, rowTop + 7.0f, swatchesL - 10.0f, rowTop + 28.0f), brush_.Get());
            }
            if (fmtCardSub_) {
                fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textMuted);
                rt_->DrawTextW(accSub, static_cast<UINT32>(std::wcslen(accSub)), fmtCardSub_.Get(),
                               D2D1::RectF(xL + 16.0f, rowTop + 28.0f, swatchesL - 10.0f, rowTop + rAccent - 6.0f), brush_.Get());
            }

            const uint32_t swatchHex[7] = {
                theme_.isDark ? 0xD4D8DFu : 0x262A31u, // Auto
                theme_.isDark ? 0x60A5FAu : 0x2563EBu, // Sapphire
                theme_.isDark ? 0x34D399u : 0x059669u, // Emerald
                theme_.isDark ? 0xA78BFAu : 0x7C3AEDu, // Violet
                theme_.isDark ? 0xFBBF24u : 0xD97706u, // Amber
                theme_.isDark ? 0xFB7185u : 0xE11D48u, // Rose
                theme_.isDark ? 0x22D3EEu : 0x0891B2u  // Cyan
            };
            for (int s = 0; s < 7; ++s) {
                float cx = swatchesL + swatchR + static_cast<float>(s) * swatchStep;
                D2D1_RECT_F hitRc = D2D1::RectF(cx - 12.0f, midY - 12.0f, cx + 12.0f, midY + 12.0f);
                const int hitIdx = pushHit(SET_ACCENT_PRESET, s, hitRc);
                bool active = (static_cast<int>(settings_.accentPreset) == s);
                bool hov    = (hoveredSettingsHitIdx_ == hitIdx);

                if (active || hov) {
                    brush_->SetColor(active ? ColorHex(swatchHex[s], 0.90f) : theme_.borderStrong);
                    rt_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, midY), swatchR + 3.0f, swatchR + 3.0f), brush_.Get(), active ? 1.6f : 1.1f);
                }
                brush_->SetColor(ColorHex(swatchHex[s], 1.0f));
                rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, midY), swatchR, swatchR), brush_.Get());
                if (active) {
                    UiDraw::DrawIconCheck(rt_, brush_.Get(), roundStroke_.Get(), cx, midY, 4.2f,
                                          AccentContrastFg(ColorHex(swatchHex[s], 1.0f)));
                }
            }

            // Custom Color Picker Pill
            D2D1_RECT_F rcCustom = D2D1::RectF(customL, midY - 14.0f, xR - 16.0f, midY + 14.0f);
            const int customHit = pushHit(SET_ACCENT_CUSTOM, 0, rcCustom);
            bool customAct = (settings_.accentPreset == AccentColorPreset::Custom);
            bool customHov = (hoveredSettingsHitIdx_ == customHit);
            brush_->SetColor(customAct ? theme_.accentSoft : (customHov ? theme_.bgRowHover : theme_.bgElevated));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcCustom, 6.0f, 6.0f), brush_.Get());
            brush_->SetColor(customAct ? theme_.accent : (customHov ? theme_.borderStrong : theme_.borderSubtle));
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcCustom, 6.0f, 6.0f), brush_.Get(), customAct ? 1.3f : 1.0f);

            brush_->SetColor(ColorHex(settings_.customAccentRgb, 1.0f));
            rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rcCustom.left + 13.0f, midY), 5.5f, 5.5f), brush_.Get());
            brush_->SetColor(theme_.borderStrong);
            rt_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(rcCustom.left + 13.0f, midY), 5.5f, 5.5f), brush_.Get(), 0.8f);

            if (fmtBadge_) {
                const wchar_t* cTxt = I18n::Tr(I18n::S::AccentCustomPick);
                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textPrimary);
                rt_->DrawTextW(cTxt, static_cast<UINT32>(std::wcslen(cTxt)), fmtBadge_.Get(),
                               D2D1::RectF(rcCustom.left + 23.0f, rcCustom.top, rcCustom.right - 4.0f, rcCustom.bottom), brush_.Get());
            }
        }
        y += rAccent; drawRowSep(y);

        // Row 2: Language
        drawRowSegment(y, rStd, I18n::Tr(I18n::S::SetLanguage), nullptr, SET_GEN_LANGUAGE,
                       static_cast<int>(settings_.language), 286.0f,
                       { I18n::Tr(I18n::S::LangAuto), L"简中", L"繁中", L"EN", L"日本語" });
        y += rStd; drawRowSep(y);

        // Row 3: Table Row Density
        drawRowSegment(y, rStd, I18n::Tr(I18n::S::SetTableDensity), nullptr, SET_GEN_COMPACT_ROWS,
                       settings_.compactTableRows ? 1 : 0, 196.0f,
                       { I18n::Tr(I18n::S::DensityStandard), I18n::Tr(I18n::S::DensityCompact) });
        y += rStd + 14.0f;

    } else if (settingsCategory_ == 1) {
        // ==================== Category 1: 悬浮窗 ====================
        const float stageH = 136.0f;
        D2D1_RECT_F rcStage = D2D1::RectF(xL, y, xR, y + stageH);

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

        float ovW = 0.0f, ovH = 0.0f;
        overlay_.ComputeDesiredDipSize(ovW, ovH);
        float maxW = (rcStage.right - rcStage.left) - 48.0f;
        float maxH = stageH - 18.0f;
        float sc   = std::min(1.0f, std::min(maxW / std::max(1.0f, ovW), maxH / std::max(1.0f, ovH)));
        float ox   = (rcStage.left + rcStage.right - ovW * sc) * 0.5f;
        float oy   = (rcStage.top + rcStage.bottom - ovH * sc) * 0.5f;

        D2D1_MATRIX_3X2_F prevTf{};
        rt_->GetTransform(&prevTf);
        rt_->SetTransform(D2D1::Matrix3x2F::Scale(sc, sc) * D2D1::Matrix3x2F::Translation(ox, oy) * prevTf);
        overlay_.RenderPreviewAt(rt_, 0.0f, 0.0f, ovW, ovH);
        rt_->SetTransform(prevTf);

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
        y += stageH + 12.0f;

        // Card 1: 外观与自定义 (Self-measured!)
        drawGroupLabel(I18n::Tr(I18n::S::SetGrpOvAppear));
        const float rH    = 42.0f;
        const float rSubH = 48.0f;
        beginCard({ rH, rH, rH, rSubH, rH, rSubH, rH, rH, rH });

        drawRowSegment(y, rH, I18n::Tr(I18n::S::SetOvStyle), nullptr, SET_OV_STYLE,
                       static_cast<int>(settings_.overlayStyle), isWideLang ? 344.0f : 312.0f,
                       { I18n::Tr(I18n::S::StyleDarkGlass), I18n::Tr(I18n::S::StyleUltraClear),
                         I18n::Tr(I18n::S::StyleFollowTheme), I18n::Tr(I18n::S::StyleLightGlass) });
        y += rH; drawRowSep(y);

        drawRowSegment(y, rH, I18n::Tr(I18n::S::SetOvLayout), nullptr, SET_OV_LAYOUT,
                       static_cast<int>(settings_.overlayLayout), isWideLang ? 286.0f : 252.0f,
                       { I18n::Tr(I18n::S::LayoutStandard), I18n::Tr(I18n::S::LayoutCompactBar), I18n::Tr(I18n::S::LayoutMiniCard) });
        y += rH; drawRowSep(y);

        drawRowSegment(y, rH, I18n::Tr(I18n::S::SetOvColorScheme), nullptr, SET_OV_COLOR_SCHEME,
                       static_cast<int>(settings_.overlayColorScheme), isWideLang ? 316.0f : 284.0f,
                       { I18n::Tr(I18n::S::OvSchemeClassic), I18n::Tr(I18n::S::OvSchemeNordic),
                         I18n::Tr(I18n::S::OvSchemeNeon), I18n::Tr(I18n::S::OvSchemeMono) });
        y += rH; drawRowSep(y);

        // Custom Overlay Background Color Row (Pick color pill + Toggle)
        {
            float rowTop = y;
            float midY   = rowTop + rSubH * 0.5f;
            D2D1_RECT_F swRc = D2D1::RectF(xR - 54.0f, midY - 10.0f, xR - 16.0f, midY + 10.0f);
            D2D1_RECT_F rcPick = D2D1::RectF(swRc.left - 96.0f, midY - 13.0f, swRc.left - 12.0f, midY + 13.0f);

            if (fmtNav_) {
                fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textPrimary);
                const wchar_t* lbl = I18n::Tr(I18n::S::SetOvCustomBg);
                rt_->DrawTextW(lbl, static_cast<UINT32>(std::wcslen(lbl)), fmtNav_.Get(),
                               D2D1::RectF(xL + 16.0f, rowTop + 5.0f, rcPick.left - 10.0f, rowTop + 25.0f), brush_.Get());
            }
            if (fmtCardSub_) {
                fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textMuted);
                const wchar_t* sub = I18n::Tr(I18n::S::SetOvCustomBgSub);
                rt_->DrawTextW(sub, static_cast<UINT32>(std::wcslen(sub)), fmtCardSub_.Get(),
                               D2D1::RectF(xL + 16.0f, rowTop + 25.0f, rcPick.left - 10.0f, rowTop + rSubH - 5.0f), brush_.Get());
            }

            const int pickHit = pushHit(SET_OV_CUSTOM_BG_PICK, 0, rcPick);
            bool pickHov = (hoveredSettingsHitIdx_ == pickHit);
            brush_->SetColor(pickHov ? theme_.bgRowHover : theme_.bgElevated);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcPick, 5.5f, 5.5f), brush_.Get());
            brush_->SetColor(settings_.overlayUseCustomBg ? theme_.accent : (pickHov ? theme_.borderStrong : theme_.borderSubtle));
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcPick, 5.5f, 5.5f), brush_.Get(), 1.0f);

            brush_->SetColor(ColorHex(settings_.overlayCustomBgRgb, 1.0f));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcPick.left + 7.0f, midY - 6.0f, rcPick.left + 19.0f, midY + 6.0f), 3.0f, 3.0f), brush_.Get());
            brush_->SetColor(theme_.borderStrong);
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcPick.left + 7.0f, midY - 6.0f, rcPick.left + 19.0f, midY + 6.0f), 3.0f, 3.0f), brush_.Get(), 0.8f);
            if (fmtBadge_) {
                const wchar_t* pTxt = I18n::Tr(I18n::S::SetOvCustomBgPick);
                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textPrimary);
                rt_->DrawTextW(pTxt, static_cast<UINT32>(std::wcslen(pTxt)), fmtBadge_.Get(),
                               D2D1::RectF(rcPick.left + 24.0f, rcPick.top, rcPick.right - 4.0f, rcPick.bottom), brush_.Get());
            }

            pushHit(SET_OV_CUSTOM_BG_TOGGLE, settings_.overlayUseCustomBg ? 0 : 1,
                    D2D1::RectF(swRc.left - 4.0f, rowTop + 4.0f, xR - 8.0f, rowTop + rSubH - 4.0f));
            UiDraw::DrawToggleSwitch(rt_, brush_.Get(), swRc, settings_.overlayUseCustomBg, theme_);
        }
        y += rSubH; drawRowSep(y);

        drawRowSlider(y, rH, I18n::Tr(I18n::S::SetOvOpacity), nullptr,
                      static_cast<int>(settings_.overlayOpacity), 35, 100, 72, L"%", rcOpacitySlider_,
                      hoveredOpacitySlider_ || draggingOpacitySlider_);
        y += rH; drawRowSep(y);

        drawRowSlider(y, rSubH, I18n::Tr(I18n::S::SetOvWidth), I18n::Tr(I18n::S::SetOvWidthSub),
                      static_cast<int>(settings_.overlayWidthScale), 70, 140, 100, L"%", rcWidthSlider_,
                      hoveredWidthSlider_ || draggingWidthSlider_);
        y += rSubH; drawRowSep(y);

        drawRowSlider(y, rH, I18n::Tr(I18n::S::SetOvCornerRadius), nullptr,
                      static_cast<int>(settings_.overlayCornerRadius), 0, 14, 8, L" px", rcCornerSlider_,
                      hoveredCornerSlider_ || draggingCornerSlider_);
        y += rH; drawRowSep(y);

        drawRowSlider(y, rH, I18n::Tr(I18n::S::SetOvFontScale), nullptr,
                      static_cast<int>(settings_.overlayFontScale), 85, 120, 100, L"%", rcFontScaleSlider_,
                      hoveredFontScaleSlider_ || draggingFontScaleSlider_);
        y += rH; drawRowSep(y);

        drawRowToggle(xL, xR, y, rH, I18n::Tr(I18n::S::SetOvShowBorder), nullptr,
                      SET_OV_SHOW_BORDER, settings_.overlayShowBorder);
        y += rH + 12.0f;

        // Card 2: 交互与行为
        drawGroupLabel(I18n::Tr(I18n::S::SetGrpOvBehavior));
        beginCard({ rH, rSubH, rSubH });

        drawRowToggle(xL, xR, y, rH, I18n::Tr(I18n::S::SetOvAutoHide), nullptr,
                      SET_OV_AUTOHIDE, settings_.overlayAutoHideHeader);
        y += rH; drawRowSep(y);

        drawRowToggle(xL, xR, y, rSubH, I18n::Tr(I18n::S::SetOvHideFullscreen), I18n::Tr(I18n::S::SetOvHideFullscreenSub),
                      SET_OV_HIDE_FULLSCREEN, settings_.overlayHideOnFullscreen);
        y += rSubH; drawRowSep(y);

        drawRowToggle(xL, xR, y, rSubH, I18n::Tr(I18n::S::SetOvClickThrough), I18n::Tr(I18n::S::SetOvClickThroughSub),
                      SET_OV_CLICKTHROUGH, overlay_.IsClickThrough());
        y += rSubH + 12.0f;

        // Card 3: 显示内容 (2-column grid)
        drawGroupLabel(I18n::Tr(I18n::S::SetGrpOvContent));
        const float tH = 38.0f;
        float c3Top = y;
        beginCard({ tH, tH, tH });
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
        rt_->DrawLine(D2D1::Point2F(midX, c3Top + 8.0f), D2D1::Point2F(midX, c3Top + tH * 3.0f - 8.0f), brush_.Get(), 1.0f);
        y += tH + 10.0f;

    } else if (settingsCategory_ == 2) {
        // ==================== Category 2: 监控与表格 ====================
        drawGroupLabel(I18n::Tr(I18n::S::SetGrpDashboard));
        const float metricCardH = 88.0f;
        beginCard({ metricCardH });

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

        const wchar_t* metricNames[5] = {
            I18n::Tr(I18n::S::MetricCpu),
            I18n::Tr(I18n::S::MetricMem),
            I18n::Tr(I18n::S::MetricDisk),
            I18n::Tr(I18n::S::MetricNet),
            I18n::Tr(I18n::S::MetricGpu)
        };
        float chipGap   = 8.0f;
        float chipAreaL = xL + 16.0f;
        float chipAreaR = xR - 16.0f;
        float chipW     = (chipAreaR - chipAreaL - chipGap * 4.0f) / 5.0f;
        float chipY0    = y + 40.0f;
        float chipY1    = y + 74.0f;

        for (int b = 0; b < 5; ++b) {
            bool on = (metricEditMask_ & (1u << b)) != 0;
            float cx0 = chipAreaL + static_cast<float>(b) * (chipW + chipGap);
            D2D1_RECT_F rcChip = D2D1::RectF(cx0, chipY0, cx0 + chipW, chipY1);
            const int hitIdx = pushHit(SET_DASH_METRIC, b, rcChip);
            bool hov = (hoveredSettingsHitIdx_ == hitIdx);

            if (on && !theme_.isDark) {
                brush_->SetColor(ColorHex(0x000000, 0.04f));
                rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcChip.left, rcChip.top + 1.0f, rcChip.right, rcChip.bottom + 1.0f), 6.5f, 6.5f), brush_.Get());
            }
            brush_->SetColor(hov ? theme_.bgRowHover : (on ? (theme_.isDark ? theme_.bgElevated : theme_.bgSurface) : theme_.bgElevated));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcChip, 6.5f, 6.5f), brush_.Get());
            brush_->SetColor(on ? theme_.accent : (hov ? theme_.borderStrong : theme_.borderSubtle));
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcChip, 6.5f, 6.5f), brush_.Get(), on ? 1.25f : 1.0f);

            float dotX = cx0 + 16.0f;
            float dotY = (chipY0 + chipY1) * 0.5f;
            if (on) {
                brush_->SetColor(theme_.accent);
                rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(dotX, dotY), 6.5f, 6.5f), brush_.Get());
                UiDraw::DrawIconCheck(rt_, brush_.Get(), roundStroke_.Get(), dotX, dotY, 4.4f,
                                      AccentContrastFg(theme_.accent));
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
        }
        y += metricCardH + 14.0f;

        drawGroupLabel(I18n::Tr(I18n::S::SetGrpFormat));
        const float rH    = 44.0f;
        const float rSubH = 48.0f;
        beginCard({ rH, rH, rH, rSubH });

        int rateIdx = (settings_.refreshIntervalMs == 500) ? 0 :
                      (settings_.refreshIntervalMs == 1000 ? 1 :
                      (settings_.refreshIntervalMs == 2000 ? 2 : 3));
        drawRowSegment(y, rH, I18n::Tr(I18n::S::SetRefreshRate), nullptr, SET_GEN_REFRESH, rateIdx, 240.0f,
                       { L"0.5s", L"1.0s", L"2.0s", I18n::Tr(I18n::S::RatePause) });
        y += rH; drawRowSep(y);

        drawRowSegment(y, rH, I18n::Tr(I18n::S::SetNetUnit), nullptr, SET_FMT_NET_UNIT,
                       static_cast<int>(settings_.netUnitMode), 240.0f,
                       { I18n::Tr(I18n::S::NetUnitAuto), L"Mbps", I18n::Tr(I18n::S::NetUnitFixedKB) });
        y += rH; drawRowSep(y);

        drawRowSegment(y, rH, I18n::Tr(I18n::S::SetOvMemMode), nullptr, SET_FMT_MEM_MODE,
                       static_cast<int>(settings_.memDisplayMode), 240.0f,
                       { I18n::Tr(I18n::S::MemModePercent), I18n::Tr(I18n::S::MemModeUsedGB), I18n::Tr(I18n::S::MemModeBoth) });
        y += rH; drawRowSep(y);

        drawRowToggle(xL, xR, y, rSubH, I18n::Tr(I18n::S::SetShowDecimals), I18n::Tr(I18n::S::SetShowDecimalsSub),
                      SET_FMT_DECIMALS, settings_.showDecimals);
        y += rSubH + 14.0f;

        drawGroupLabel(I18n::Tr(I18n::S::SetGrpTable));
        beginCard({ rH, rH });

        drawRowSegment(y, rH, I18n::Tr(I18n::S::SetListMode), nullptr, SET_GEN_FLAT_VIEW,
                       settings_.flatProcessView ? 1 : 0, 210.0f,
                       { I18n::Tr(I18n::S::ListModeGroup), I18n::Tr(I18n::S::ListModeFlat) });
        y += rH; drawRowSep(y);

        drawRowSegment(y, rH, I18n::Tr(I18n::S::SetExtraCol), nullptr, SET_GEN_EXTRA_COL,
                       static_cast<int>(settings_.extraColumn), 240.0f,
                       { I18n::Tr(I18n::S::ExtraThreads), I18n::Tr(I18n::S::ExtraHandles), I18n::Tr(I18n::S::ExtraCommit) });
        y += rH + 14.0f;

    } else {
        // ==================== Category 3: 常规与更新 ====================
        const float rH    = 44.0f;
        const float rSubH = 48.0f;

        drawGroupLabel(I18n::Tr(I18n::S::SetGrpWindowTray));
        beginCard({ rSubH, rH, rH });

        drawRowToggle(xL, xR, y, rSubH, I18n::Tr(I18n::S::SetLaunchAtStartupLabel), I18n::Tr(I18n::S::SetLaunchAtStartupSub),
                      SET_GEN_AUTOSTART, settings_.launchAtStartup);
        y += rSubH; drawRowSep(y);

        drawRowSegment(y, rH, I18n::Tr(I18n::S::SetCloseAction), nullptr, SET_GEN_CLOSE_TRAY,
                       settings_.closeToTray ? 0 : 1, isWideLang ? 268.0f : 236.0f,
                       { I18n::Tr(I18n::S::CloseToTray), I18n::Tr(I18n::S::CloseExit) });
        y += rH; drawRowSep(y);

        drawRowToggle(xL, xR, y, rH, I18n::Tr(I18n::S::SetAlwaysOnTop), nullptr,
                      SET_GEN_TOPMOST, settings_.mainAlwaysOnTop);
        y += rH + 14.0f;

        drawGroupLabel(I18n::Tr(I18n::S::SetGrpTools));
        beginCard({ rSubH, rSubH });

        drawRowActionBtn(y, rSubH, I18n::Tr(I18n::S::SetRunTaskLabel), I18n::Tr(I18n::S::SetRunTaskSub),
                         I18n::Tr(I18n::S::SetRunTaskBtn), SET_ACT_RUN_TASK);
        y += rSubH; drawRowSep(y);

        drawRowActionBtn(y, rSubH, I18n::Tr(I18n::S::SetPinnedAppsLabel), I18n::Tr(I18n::S::SetPinnedAppsSub),
                         I18n::Tr(clearPinsPending ? I18n::S::BtnClickConfirm : I18n::S::SetPinnedAppsBtn),
                         SET_ACT_CLEAR_PINS, clearPinsPending);
        y += rSubH + 14.0f;

        // Software Update Section (compact card: always shows current version + Release Notes popup button)
        updateCardRelTopY = (y - startY);
        UpdateStatus ust = updater_.GetStatus();
        {
            const float lblTop = y;
            drawGroupLabel(I18n::Tr(I18n::S::SetGrpUpdate));
            if (fmtCardSub_) {
                wchar_t curVerHdr[64]{};
                std::swprintf(curVerHdr, 64, I18n::Tr(I18n::S::UpdHeaderCurVerFmt),
                              ust.currentVersion.empty() ? WINMONITOR_VERSION_STR_W : ust.currentVersion.c_str());
                fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textMuted);
                rt_->DrawTextW(curVerHdr, static_cast<UINT32>(std::wcslen(curVerHdr)), fmtCardSub_.Get(),
                               D2D1::RectF(xL + 140.0f, lblTop, xR - 2.0f, lblTop + 20.0f), brush_.Get());
            }
        }

        beginCard({ rSubH, rSubH, rSubH });

        drawRowToggle(xL, xR, y, rSubH, I18n::Tr(I18n::S::SetAutoUpdateLabel), I18n::Tr(I18n::S::SetAutoUpdateSub),
                      SET_GEN_AUTO_UPDATE, settings_.autoCheckUpdates);
        y += rSubH; drawRowSep(y);

        {
            wchar_t subBuf[256]{};
            const wchar_t* btnTxt = I18n::Tr(I18n::S::UpdBtnCheck);
            const wchar_t* viaTxt = I18n::Tr(ust.usedSystemProxy ? I18n::S::UpdViaProxy : I18n::S::UpdViaDirect);
            const wchar_t* curVer = ust.currentVersion.empty() ? WINMONITOR_VERSION_STR_W : ust.currentVersion.c_str();
            bool primaryAction = false;

            switch (ust.phase) {
            case UpdatePhase::Idle:
                std::swprintf(subBuf, 256, I18n::Tr(I18n::S::UpdCurVerFmt), curVer);
                btnTxt = I18n::Tr(I18n::S::UpdBtnCheck);
                break;
            case UpdatePhase::Checking:
                wcsncpy_s(subBuf, I18n::Tr(I18n::S::UpdChecking), _TRUNCATE);
                btnTxt = I18n::Tr(I18n::S::UpdBtnChecking);
                break;
            case UpdatePhase::UpToDate:
                std::swprintf(subBuf, 256, I18n::Tr(I18n::S::UpdUpToDateFmt), curVer, viaTxt);
                btnTxt = I18n::Tr(I18n::S::UpdBtnCheck);
                break;
            case UpdatePhase::Available: {
                std::wstring szStr = ust.assetSizeBytes > 0 ? FormatBytesMemory(ust.assetSizeBytes) : viaTxt;
                std::swprintf(subBuf, 256, I18n::Tr(I18n::S::UpdAvailableFmt), curVer, ust.latestTag.c_str(), szStr.c_str());
                btnTxt = I18n::Tr(I18n::S::UpdBtnDownload);
                primaryAction = true;
                break;
            }
            case UpdatePhase::Downloading:
                std::swprintf(subBuf, 256, I18n::Tr(I18n::S::UpdDownloadingFmt), curVer, ust.latestTag.c_str(), ust.progressPercent);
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

            const bool showNotesBtn = !ust.releaseNotes.empty() &&
                                      (ust.phase == UpdatePhase::Available ||
                                       ust.phase == UpdatePhase::Downloading ||
                                       ust.phase == UpdatePhase::ReadyToRestart ||
                                       ust.phase == UpdatePhase::UpToDate);
            const float midY = y + rSubH * 0.5f;
            const float mainBtnW = 92.0f;
            const float notesBtnW = showNotesBtn ? (isWideLang ? 94.0f : 78.0f) : 0.0f;
            const float btnsLeft = xR - 16.0f - mainBtnW - (showNotesBtn ? (notesBtnW + 8.0f) : 0.0f);

            if (fmtNav_) {
                fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textPrimary);
                const wchar_t* chkLbl = I18n::Tr(I18n::S::SetUpdateCheckLabel);
                rt_->DrawTextW(chkLbl, static_cast<UINT32>(std::wcslen(chkLbl)), fmtNav_.Get(),
                               D2D1::RectF(xL + 16.0f, y + 6.0f, btnsLeft - 12.0f, y + 24.0f), brush_.Get());
            }
            if (fmtCardSub_) {
                fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(primaryAction ? theme_.accent : theme_.textMuted);
                rt_->DrawTextW(subBuf, static_cast<UINT32>(std::wcslen(subBuf)), fmtCardSub_.Get(),
                               D2D1::RectF(xL + 16.0f, y + 24.0f, btnsLeft - 12.0f, y + rSubH - 5.0f), brush_.Get());
            }

            if (showNotesBtn) {
                D2D1_RECT_F rcNotesBtn = D2D1::RectF(btnsLeft, midY - 14.0f, btnsLeft + notesBtnW, midY + 14.0f);
                const int nHit = pushHit(SET_ACT_VIEW_NOTES, 0, rcNotesBtn);
                bool nHov = (hoveredSettingsHitIdx_ == nHit);
                brush_->SetColor(nHov ? theme_.bgRowHover : theme_.bgElevated);
                rt_->FillRoundedRectangle(D2D1::RoundedRect(rcNotesBtn, 5.5f, 5.5f), brush_.Get());
                brush_->SetColor(nHov ? theme_.accentBorder : theme_.borderStrong);
                rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcNotesBtn, 5.5f, 5.5f), brush_.Get(), 1.0f);
                if (fmtBadge_) {
                    const wchar_t* nTxt = I18n::Tr(I18n::S::UpdBtnReleaseNotes);
                    fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                    fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                    brush_->SetColor(theme_.textPrimary);
                    rt_->DrawTextW(nTxt, static_cast<UINT32>(std::wcslen(nTxt)), fmtBadge_.Get(), rcNotesBtn, brush_.Get());
                }
            }

            D2D1_RECT_F rcMainBtn = D2D1::RectF(xR - 16.0f - mainBtnW, midY - 14.0f, xR - 16.0f, midY + 14.0f);
            const int mHit = pushHit(SET_ACT_UPDATE, 0, rcMainBtn);
            bool mHov = (hoveredSettingsHitIdx_ == mHit);
            if (primaryAction) {
                D2D1_COLOR_F ac = theme_.accent;
                ac.a = mHov ? 0.88f : 1.0f;
                brush_->SetColor(ac);
            } else {
                brush_->SetColor(mHov ? theme_.bgRowHover : theme_.bgElevated);
            }
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcMainBtn, 5.5f, 5.5f), brush_.Get());
            brush_->SetColor(primaryAction ? theme_.accent : (mHov ? theme_.accentBorder : theme_.borderStrong));
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcMainBtn, 5.5f, 5.5f), brush_.Get(), 1.0f);
            if (fmtBadge_) {
                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(primaryAction ? AccentContrastFg(theme_.accent) : theme_.textPrimary);
                rt_->DrawTextW(btnTxt, static_cast<UINT32>(std::wcslen(btnTxt)), fmtBadge_.Get(), rcMainBtn, brush_.Get());
            }

            if (ust.phase == UpdatePhase::Downloading) {
                float barL = xL + 16.0f;
                float barR = btnsLeft - 12.0f;
                float barY = y + rSubH - 4.0f;
                brush_->SetColor(theme_.bgInput);
                rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(barL, barY, barR, barY + 2.5f), 1.2f, 1.2f), brush_.Get());
                float fw = (barR - barL) * std::clamp(static_cast<float>(ust.progressPercent) / 100.0f, 0.02f, 1.0f);
                brush_->SetColor(theme_.accent);
                rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(barL, barY, barL + fw, barY + 2.5f), 1.2f, 1.2f), brush_.Get());
            }
        }
        y += rSubH; drawRowSep(y);

        {
            float midY = y + rSubH * 0.5f;
            const wchar_t* relTitle = I18n::Tr(I18n::S::SetUpdateReleasesLabel);
            const wchar_t* relUrl   = !ust.releaseHtmlUrl.empty() ? ust.releaseHtmlUrl.c_str() : WINMONITOR_RELEASES_URL_W;
            const float btnsLeft    = xR - 186.0f;

            if (fmtNav_) {
                fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textPrimary);
                rt_->DrawTextW(relTitle, static_cast<UINT32>(std::wcslen(relTitle)), fmtNav_.Get(),
                               D2D1::RectF(xL + 16.0f, y + 6.0f, btnsLeft - 10.0f, y + 25.0f), brush_.Get());
            }
            D2D1_RECT_F rcUrlHit = D2D1::RectF(xL + 16.0f, y + 25.0f, btnsLeft - 10.0f, y + rSubH - 4.0f);
            const int urlHitIdx = pushHit(SET_ACT_OPEN_RELEASES, 0, rcUrlHit);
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

            bool recentlyCopied = (releasesCopiedTick_ != 0 && (nowTick - releasesCopiedTick_) < 2200);
            const wchar_t* copyTxt = I18n::Tr(recentlyCopied ? I18n::S::UpdBtnCopied : I18n::S::UpdBtnCopyLink);
            const wchar_t* openTxt = I18n::Tr(I18n::S::UpdBtnOpenReleases);

            D2D1_RECT_F rcBtnCopy = D2D1::RectF(xR - 180.0f, midY - 14.0f, xR - 110.0f, midY + 14.0f);
            D2D1_RECT_F rcBtnOpen = D2D1::RectF(xR - 104.0f, midY - 14.0f, xR - 16.0f, midY + 14.0f);

            auto drawMiniBtn = [&](const D2D1_RECT_F& r, const wchar_t* txt, bool highlightGreen, int ctrlId) {
                const int hitIdx = pushHit(ctrlId, 0, r);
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
            };
            drawMiniBtn(rcBtnCopy, copyTxt, recentlyCopied, SET_ACT_COPY_RELEASES);
            drawMiniBtn(rcBtnOpen, openTxt, false, SET_ACT_OPEN_RELEASES);
        }
        y += rSubH + 14.0f;
    }

    float totalContentH = (y - startY) + 12.0f;
    float viewH = clipRc.bottom - clipRc.top;
    settingsMaxScrollY_ = std::max(0.0f, totalContentH - viewH);
    if (scrollSettingsToBottom_) {
        scrollSettingsToBottom_ = false;
        float targetY = (updateCardRelTopY >= 0.0f)
            ? std::clamp(updateCardRelTopY - 8.0f, 0.0f, settingsMaxScrollY_)
            : settingsMaxScrollY_;
        if (std::fabs(settingsScrollY_ - targetY) > 1.0f) {
            settingsScrollY_ = targetY;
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

void MainWindow::UpdateCornerRadiusFromMouseX(float mx) {
    float trackL = rcCornerSlider_.left + 4.0f;
    float trackR = rcCornerSlider_.right - 4.0f;
    if (trackR <= trackL) return;
    float ratio = std::clamp((mx - trackL) / (trackR - trackL), 0.0f, 1.0f);
    uint8_t newRad = static_cast<uint8_t>(static_cast<int>(ratio * 14.0f + 0.5f));
    if (newRad != settings_.overlayCornerRadius) {
        settings_.overlayCornerRadius = newRad;
        overlay_.ApplySettings(settings_);
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void MainWindow::UpdateFontScaleFromMouseX(float mx) {
    float trackL = rcFontScaleSlider_.left + 4.0f;
    float trackR = rcFontScaleSlider_.right - 4.0f;
    if (trackR <= trackL) return;
    float ratio = std::clamp((mx - trackL) / (trackR - trackL), 0.0f, 1.0f);
    uint8_t newScale = static_cast<uint8_t>(85 + static_cast<int>(ratio * 35.0f + 0.5f));
    if (newScale != settings_.overlayFontScale) {
        settings_.overlayFontScale = newScale;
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
        if (count > 1) {
            metricEditMask_ &= static_cast<uint8_t>(~bit);
        }
    } else {
        if (count >= 4) {
            uint8_t dropBit = static_cast<uint8_t>(1u << static_cast<uint8_t>(settings_.dashboardMetrics[3]));
            metricEditMask_ &= static_cast<uint8_t>(~dropBit);
        }
        metricEditMask_ |= bit;
    }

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
        metricEditMask_ = 0;
        for (MetricKind mk : settings_.dashboardMetrics) {
            metricEditMask_ |= static_cast<uint8_t>(1u << static_cast<uint8_t>(mk));
        }
    }
}

bool MainWindow::HandleSettingsMouseDown(float mx, float my) {
    if (!HitRect(rcSettingsPanel_, mx, my)) {
        return false;
    }
    for (int i = 0; i < 4; ++i) {
        if (HitRect(rcSettingsCats_[i], mx, my)) {
            if (settingsCategory_ != i) {
                FinalizeDashboardMetricSelection();
                settingsCategory_ = i;
                settingsScrollY_ = 0.0f;
                hoveredSettingsHitIdx_ = -1;
                hoveredOpacitySlider_ = false;
                hoveredWidthSlider_ = false;
                hoveredCornerSlider_ = false;
                hoveredFontScaleSlider_ = false;
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return true;
        }
    }
    if (HitRect(rcSettingsClose_, mx, my)) {
        CloseSettingsPage();
        return true;
    }
    if (HitRect(rcSettingsReset_, mx, my)) {
        ULONGLONG now = GetTickCount64();
        if (resetConfirmTick_ != 0 && (now - resetConfirmTick_) < 3000) {
            resetConfirmTick_ = 0;
            SetLaunchAtStartup(false);
            settings_ = AppSettings{};
            settings_.launchAtStartup = IsLaunchAtStartupEnabled();
            settings_.overlayWasOpen = overlay_.IsVisible();
            metricEditMask_ = 0x0F;
            overlay_.SetClickThrough(false);
            ApplySettingsToAll(true);
        } else {
            resetConfirmTick_ = now;
            SetTimer(hwnd_, kTimerUiFeedback, 400, nullptr);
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
    if (HitRect(rcCornerSlider_, mx, my)) {
        draggingCornerSlider_ = true;
        SetCapture(hwnd_);
        UpdateCornerRadiusFromMouseX(mx);
        return true;
    }
    if (HitRect(rcFontScaleSlider_, mx, my)) {
        draggingFontScaleSlider_ = true;
        SetCapture(hwnd_);
        UpdateFontScaleFromMouseX(mx);
        return true;
    }

    for (const auto& item : settingsHits_) {
        if (!HitRect(item.rect, mx, my)) continue;
        switch (item.id) {
        case SET_THEME_PRESET:
            settings_.themePreset = static_cast<AppThemePreset>(std::clamp(item.value, 0, 5));
            settings_.isDarkTheme = (static_cast<uint8_t>(settings_.themePreset) >= 3);
            break;
        case SET_ACCENT_PRESET:
            settings_.accentPreset = static_cast<AccentColorPreset>(std::clamp(item.value, 0, 6));
            break;
        case SET_ACCENT_CUSTOM: {
            pressedBtnId_ = -1;
            uint32_t rgb = settings_.customAccentRgb;
            if (PickColorDialog(hwnd_, rgb)) {
                settings_.customAccentRgb = rgb;
                settings_.accentPreset = AccentColorPreset::Custom;
                ApplySettingsToAll(true);
            }
            return true;
        }
        case SET_GEN_COMPACT_ROWS:
            settings_.compactTableRows = (item.value != 0);
            break;
        case SET_OV_STYLE:
            settings_.overlayStyle = static_cast<OverlayStyle>(item.value);
            settings_.overlayUseCustomBg = false;
            break;
        case SET_OV_LAYOUT:           settings_.overlayLayout = static_cast<OverlayLayout>(item.value); break;
        case SET_OV_COLOR_SCHEME:     settings_.overlayColorScheme = static_cast<OverlayColorScheme>(std::clamp(item.value, 0, 3)); break;
        case SET_OV_SHOW_BORDER:      settings_.overlayShowBorder = (item.value != 0); break;
        case SET_OV_CUSTOM_BG_TOGGLE: settings_.overlayUseCustomBg = (item.value != 0); break;
        case SET_OV_CUSTOM_BG_PICK: {
            pressedBtnId_ = -1;
            uint32_t rgb = settings_.overlayCustomBgRgb;
            if (PickColorDialog(hwnd_, rgb)) {
                settings_.overlayCustomBgRgb = rgb;
                settings_.overlayUseCustomBg = true;
                ApplySettingsToAll(true);
            }
            return true;
        }
        case SET_OV_AUTOHIDE:         settings_.overlayAutoHideHeader = (item.value != 0); break;
        case SET_OV_HIDE_FULLSCREEN:  settings_.overlayHideOnFullscreen = (item.value != 0); break;
        case SET_OV_CLICKTHROUGH:     overlay_.SetClickThrough(item.value != 0); InvalidateRect(hwnd_, nullptr, FALSE); return true;
        case SET_OV_SHOW_CPU:         settings_.ovShowCpu = (item.value != 0); break;
        case SET_OV_SHOW_MEM:         settings_.ovShowMem = (item.value != 0); break;
        case SET_OV_SHOW_NET:         settings_.ovShowNet = (item.value != 0); break;
        case SET_OV_SHOW_DISK:        settings_.ovShowDisk = (item.value != 0); break;
        case SET_OV_SHOW_GPU:         settings_.ovShowGpu = (item.value != 0); break;
        case SET_OV_SHOW_PINNED:      settings_.ovShowPinned = (item.value != 0); break;
        case SET_DASH_METRIC:         ToggleDashboardMetric(static_cast<MetricKind>(item.value)); return true;
        case SET_FMT_NET_UNIT:        settings_.netUnitMode = static_cast<NetUnitMode>(item.value); break;
        case SET_FMT_MEM_MODE:        settings_.memDisplayMode = static_cast<MemDisplayMode>(item.value); break;
        case SET_FMT_DECIMALS:        settings_.showDecimals = (item.value != 0); break;
        case SET_GEN_THEME:
            settings_.isDarkTheme = (item.value != 0);
            settings_.themePreset = settings_.isDarkTheme ? AppThemePreset::ObsidianDark : AppThemePreset::PorcelainLight;
            break;
        case SET_GEN_LANGUAGE:        settings_.language = static_cast<AppLanguage>(std::clamp(item.value, 0, 4)); break;
        case SET_GEN_CLOSE_TRAY:      settings_.closeToTray = (item.value == 0); break;
        case SET_GEN_AUTOSTART:
            SetLaunchAtStartup(item.value != 0);
            settings_.launchAtStartup = IsLaunchAtStartupEnabled();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return true;
        case SET_GEN_TOPMOST:         settings_.mainAlwaysOnTop = (item.value != 0); break;
        case SET_GEN_FLAT_VIEW:       settings_.flatProcessView = (item.value != 0); break;
        case SET_GEN_EXTRA_COL:       settings_.extraColumn = static_cast<ExtraColumnMode>(item.value); break;
        case SET_GEN_REFRESH:
            settings_.refreshIntervalMs = (item.value == 0) ? 500 : (item.value == 1 ? 1000 : (item.value == 2 ? 2000 : 0));
            break;
        case SET_GEN_AUTO_UPDATE:     settings_.autoCheckUpdates = (item.value != 0); break;
        case SET_ACT_RUN_TASK:        pressedBtnId_ = -1; RunNewTaskDialog(); return true;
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
                SetTimer(hwnd_, kTimerUiFeedback, 400, nullptr);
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
        case SET_ACT_VIEW_NOTES:
            OpenReleaseNotesDialog();
            return true;
        case SET_ACT_OPEN_RELEASES: {
            UpdateStatus ust = updater_.GetStatus();
            const wchar_t* url = !ust.releaseHtmlUrl.empty() ? ust.releaseHtmlUrl.c_str() : WINMONITOR_RELEASES_URL_W;
            ShellExecuteW(hwnd_, L"open", url, nullptr, nullptr, SW_SHOWNORMAL);
            return true;
        }
        case SET_ACT_COPY_RELEASES: {
            UpdateStatus ust = updater_.GetStatus();
            const wchar_t* url = !ust.releaseHtmlUrl.empty() ? ust.releaseHtmlUrl.c_str() : WINMONITOR_RELEASES_URL_W;
            CopyTextToClipboard(hwnd_, url);
            releasesCopiedTick_ = GetTickCount64();
            SetTimer(hwnd_, kTimerUiFeedback, 400, nullptr);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return true;
        }
        }
        ApplySettingsToAll(true);
        return true;
    }
    return true;
}
