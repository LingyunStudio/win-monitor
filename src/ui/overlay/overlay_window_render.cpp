#include "overlay_window_internal.h"

using namespace OvInternal;

OverlayWindow::OverlayColors OverlayWindow::ResolveColors() const noexcept {
    OverlayColors c{};
    const float op = std::clamp(static_cast<float>(settings_.overlayOpacity) / 100.0f, 0.35f, 1.0f);

    if (settings_.overlayStyle == OverlayStyle::DarkTranslucent) {
        // Unified single-surface smoky charcoal glass: crisp WCAG AAA contrast even over pure white!
        c.isDarkGlass    = true;
        c.useNestedCards = false;
        c.bgShell        = ColorHex(0x11151D, op);
        c.bgCard         = ColorHex(0x000000, 0.0f);
        c.bgRowAlt       = ColorHex(0xFFFFFF, 0.035f);
        c.bgHover        = ColorHex(0xFFFFFF, 0.12f);
        c.bgTrack        = ColorHex(0xFFFFFF, 0.18f);
        c.borderOuter    = ColorHex(0xFFFFFF, 0.18f);
        c.borderInner    = ColorHex(0xFFFFFF, 0.11f);
        c.textPrimary    = ColorHex(0xFFFFFF, 1.0f);
        c.textSecondary  = ColorHex(0xE6ECF4, 0.96f);
        c.textMuted      = ColorHex(0xC8D2E0, 0.92f);
        c.accent         = ColorHex(0x7DD3FC, 1.0f); // High-luminance ice-sky (zero chromatic fuzz!)
        c.accentSoft     = ColorHex(0x7DD3FC, 0.20f);
        c.purple         = ColorHex(0xC4B5FD, 1.0f);
        c.green          = ColorHex(0x6EE7B7, 1.0f);
        c.amber          = ColorHex(0xFDE047, 1.0f);
        c.red            = ColorHex(0xFDA4AF, 1.0f);
        c.redSoft        = ColorHex(0xFB7185, 0.26f);
        c.cyan           = ColorHex(0x67E8F9, 1.0f);
        return c;
    }

    if (settings_.overlayStyle == OverlayStyle::UltraClearDark) {
        // Ultra-sheer clean dark HUD with calibrated darkness floor (never washes into muddy mid-gray)
        float sheer = std::clamp(op * 0.72f, 0.44f, 0.80f);
        c.isDarkGlass    = true;
        c.useNestedCards = false;
        c.bgShell        = ColorHex(0x090C12, sheer);
        c.bgCard         = ColorHex(0x000000, 0.0f);
        c.bgRowAlt       = ColorHex(0x000000, 0.0f);
        c.bgHover        = ColorHex(0xFFFFFF, 0.14f);
        c.bgTrack        = ColorHex(0xFFFFFF, 0.22f);
        c.borderOuter    = ColorHex(0xFFFFFF, 0.22f);
        c.borderInner    = ColorHex(0xFFFFFF, 0.12f);
        c.textPrimary    = ColorHex(0xFFFFFF, 1.0f);
        c.textSecondary  = ColorHex(0xF1F5F9, 0.98f);
        c.textMuted      = ColorHex(0xDCE4EF, 0.94f);
        c.accent         = ColorHex(0x93C5FD, 1.0f);
        c.accentSoft     = ColorHex(0x93C5FD, 0.22f);
        c.purple         = ColorHex(0xDDD6FE, 1.0f);
        c.green          = ColorHex(0x86EFAC, 1.0f);
        c.amber          = ColorHex(0xFEF08A, 1.0f);
        c.red            = ColorHex(0xFDA4AF, 1.0f);
        c.redSoft        = ColorHex(0xFB7185, 0.28f);
        c.cyan           = ColorHex(0xA5F3FC, 1.0f);
        return c;
    }

    if (settings_.overlayStyle == OverlayStyle::LightTranslucent) {
        // Clean frosted white glass with deep ink typography (crisp on dark & light backgrounds!)
        float lightOp = std::clamp(op + 0.14f, 0.72f, 0.96f);
        c.isDarkGlass    = false;
        c.useNestedCards = false;
        c.bgShell        = ColorHex(0xFFFFFF, lightOp);
        c.bgCard         = ColorHex(0x000000, 0.0f);
        c.bgRowAlt       = ColorHex(0x000000, 0.025f);
        c.bgHover        = ColorHex(0x000000, 0.06f);
        c.bgTrack        = ColorHex(0x000000, 0.10f);
        c.borderOuter    = ColorHex(0x000000, 0.14f);
        c.borderInner    = ColorHex(0x000000, 0.085f);
        c.textPrimary    = ColorHex(0x111827, 1.0f);
        c.textSecondary  = ColorHex(0x374151, 1.0f);
        c.textMuted      = ColorHex(0x4B5563, 0.96f);
        c.accent         = ColorHex(0x0067C0, 1.0f);
        c.accentSoft     = ColorHex(0x0067C0, 0.12f);
        c.purple         = ColorHex(0x6D28D9, 1.0f);
        c.green          = ColorHex(0x047857, 1.0f);
        c.amber          = ColorHex(0xB45309, 1.0f);
        c.red            = ColorHex(0xC42B1C, 1.0f);
        c.redSoft        = ColorHex(0xC42B1C, 0.12f);
        c.cyan           = ColorHex(0x0E7490, 1.0f);
        return c;
    }

    // FollowTheme (crisp high-opacity card matching MainWindow Light/Dark palette)
    float solidOp = std::max(0.95f, op);
    c.isDarkGlass    = mainTheme_.isDark;
    c.useNestedCards = true;
    c.bgShell        = mainTheme_.bgWindow;   c.bgShell.a  = solidOp;
    c.bgCard         = mainTheme_.bgSurface;  c.bgCard.a   = solidOp;
    c.bgRowAlt       = mainTheme_.bgRowAlt;   c.bgRowAlt.a = solidOp;
    c.bgHover        = mainTheme_.bgRowHover;
    c.bgTrack        = mainTheme_.bgInput;
    c.borderOuter    = mainTheme_.borderStrong;
    c.borderInner    = mainTheme_.borderSubtle;
    c.textPrimary    = mainTheme_.textPrimary;
    c.textSecondary  = mainTheme_.textSecondary;
    c.textMuted      = mainTheme_.textMuted;
    c.accent         = mainTheme_.chartBlue;
    c.accentSoft     = mainTheme_.accentSoft;
    c.purple         = mainTheme_.purple;
    c.green          = mainTheme_.green;
    c.amber          = mainTheme_.amber;
    c.red            = mainTheme_.red;
    c.redSoft        = mainTheme_.redSoft;
    c.cyan           = mainTheme_.cyan;
    return c;
}

void OverlayWindow::DrawCrispText(
    ID2D1RenderTarget* rt,
    const wchar_t* text, UINT32 len,
    IDWriteTextFormat* fmt,
    const D2D1_RECT_F& rc,
    const D2D1_COLOR_F& color) {
    if (!fmt || len == 0) return;
    brush_->SetColor(color);
    rt->DrawTextW(text, len, fmt, rc, brush_.Get());
}

void OverlayWindow::Render() {
    if (!hwnd_ || !IsWindowVisible(hwnd_)) return; // Also skips while fullscreen-suppressed

    UINT dpi = GetDpiForWindow(hwnd_);
    float scale = static_cast<float>(dpi) / 96.0f;
    float dipW = 0.0f, dipH = 0.0f;
    ComputeDesiredDipSize(dipW, dipH);
    uint32_t pxW = static_cast<uint32_t>(std::max<int>(1, static_cast<int>(dipW * scale + 0.5f)));
    uint32_t pxH = static_cast<uint32_t>(std::max<int>(1, static_cast<int>(dipH * scale + 0.5f)));

    if (!EnsureLayeredSurface(pxW, pxH, static_cast<float>(dpi))) return;

    RECT bindRc{ 0, 0, static_cast<LONG>(pxW), static_cast<LONG>(pxH) };
    if (FAILED(dcRt_->BindDC(memDc_, &bindRc))) return;

    dcRt_->BeginDraw();
    dcRt_->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));
    RenderToExternalTarget(dcRt_.Get());
    HRESULT hr = dcRt_->EndDraw();
    if (hr == D2DERR_RECREATE_TARGET) {
        DiscardDeviceResources();
        return;
    }

    RECT wndRc{};
    GetWindowRect(hwnd_, &wndRc);
    POINT ptDst{ wndRc.left, wndRc.top };
    SIZE  szWnd{ static_cast<LONG>(pxW), static_cast<LONG>(pxH) };
    POINT ptSrc{ 0, 0 };
    BLENDFUNCTION bf{};
    bf.BlendOp             = AC_SRC_OVER;
    bf.BlendFlags          = 0;
    bf.SourceConstantAlpha = 255;
    bf.AlphaFormat         = AC_SRC_ALPHA;

    UpdateLayeredWindow(hwnd_, nullptr, &ptDst, &szWnd, memDc_, &ptSrc, 0, &bf, ULW_ALPHA);
}

void OverlayWindow::RenderToExternalTarget(ID2D1RenderTarget* externalRt) {
    if (!externalRt) return;
    D2D1_SIZE_F sz = externalRt->GetSize();
    RenderPreviewAt(externalRt, 0.0f, 0.0f, sz.width, sz.height);
}

void OverlayWindow::RenderPreviewAt(ID2D1RenderTarget* externalRt, float originX, float originY, float W, float H) {
    if (!externalRt || W <= 1.0f || H <= 1.0f) return;
    if (!brush_) {
        externalRt->CreateSolidColorBrush(ColorHex(0xFFFFFF), brush_.GetAddressOf());
    }
    ComPtr<ID2D1SolidColorBrush> savedBrush = brush_;
    if (externalRt != dcRt_.Get()) {
        brush_.Reset();
        externalRt->CreateSolidColorBrush(ColorHex(0xFFFFFF), brush_.GetAddressOf());
    }
    if (!brush_) {
        brush_ = savedBrush;
        return;
    }

    D2D1_MATRIX_3X2_F savedTransform{};
    externalRt->GetTransform(&savedTransform);
    if (originX != 0.0f || originY != 0.0f) {
        externalRt->SetTransform(D2D1::Matrix3x2F::Translation(originX, originY) * savedTransform);
    }

    OverlayColors oc = ResolveColors();

    rcBtnStyle_    = D2D1::RectF(0, 0, 0, 0);
    rcBtnSettings_ = D2D1::RectF(0, 0, 0, 0);
    rcBtnLock_     = D2D1::RectF(0, 0, 0, 0);
    rcBtnMain_     = D2D1::RectF(0, 0, 0, 0);
    rcBtnClose_    = D2D1::RectF(0, 0, 0, 0);
    rowRemoveRects_.clear();

    if (settings_.overlayLayout == OverlayLayout::CompactBar) {
        RenderCompactBarLayout(externalRt, W, H, oc);
    } else if (settings_.overlayLayout == OverlayLayout::MiniCard) {
        RenderMiniCardLayout(externalRt, W, H, oc);
    } else {
        RenderCardLayout(externalRt, W, H, oc);
    }

    if (originX != 0.0f || originY != 0.0f) {
        externalRt->SetTransform(savedTransform);
    }
    if (externalRt != dcRt_.Get()) {
        brush_ = savedBrush;
    }
}

void OverlayWindow::RenderCompactBarLayout(ID2D1RenderTarget* rt, float W, float H, const OverlayColors& oc) {
    const float cornerR = 10.0f;
    D2D1_RECT_F rcShell = D2D1::RectF(0.5f, 0.5f, W - 0.5f, H - 0.5f);
    brush_->SetColor(oc.bgShell);
    rt->FillRoundedRectangle(D2D1::RoundedRect(rcShell, cornerR, cornerR), brush_.Get());

    const float barH = kCompactBarH;
    const float cy = barH * 0.5f;
    const bool showPinned = settings_.ovShowPinned && !items_.empty();
    const CompactBarSpec sp = BuildCompactBarSpec(settings_, clickThrough_, showPinned, settings_.overlayWidthScale);
    const float availW = std::max(40.0f, W - sp.startX - sp.rightReserve);
    const float fit = (sp.contentW > 1.0f) ? std::min(1.0f, availW / sp.contentW) : 1.0f;
    const float sepW = sp.sepGap * fit;

    // Crisp minimal indicator dot
    D2D1_COLOR_F dotCol = clickThrough_ ? oc.amber : oc.green;
    if (clickThrough_) dotCol.a *= 0.78f;
    brush_->SetColor(dotCol);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(sp.dotX, cy), 2.5f, 2.5f), brush_.Get());

    float x = sp.startX;
    auto drawSep = [&]() {
        float sx = x + sepW * 0.35f;
        brush_->SetColor(oc.borderInner);
        rt->DrawLine(D2D1::Point2F(sx, 9.0f), D2D1::Point2F(sx, barH - 9.0f), brush_.Get(), 1.0f);
        x += sepW;
    };

    bool anyShown = false;

    if (sp.showCpu && fmtCaption_ && fmtNetVal_) {
        float segW = sp.cpuW * fit;
        float lblW = std::min(25.0f, segW * 0.40f);
        fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        DrawCrispText(rt, L"CPU", 3, fmtCaption_.Get(), D2D1::RectF(x, 0.0f, x + lblW, barH), oc.textMuted);
        std::wstring s = FormatPercent(sys_.totalCpuPercent, settings_.showDecimals);
        fmtNetVal_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtNetVal_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        DrawCrispText(rt, s.c_str(), static_cast<UINT32>(s.size()), fmtNetVal_.Get(),
                      D2D1::RectF(x + lblW, 0.0f, x + segW, barH), sys_.totalCpuPercent >= 85.0 ? oc.red : oc.accent);
        x += segW;
        anyShown = true;
    }

    if (sp.showMem && fmtCaption_ && fmtNetVal_) {
        if (anyShown) drawSep();
        float segW = sp.memW * fit;
        float lblW = sp.memLblW * fit;
        fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        const wchar_t* memLbl = I18n::Tr(I18n::S::OvMemShort);
        DrawCrispText(rt, memLbl, static_cast<UINT32>(std::wcslen(memLbl)), fmtCaption_.Get(), D2D1::RectF(x, 0.0f, x + lblW, barH), oc.textMuted);
        std::wstring s = FormatMemoryMetric(sys_.memUsagePercent, sys_.memUsedBytes, settings_.memDisplayMode, settings_.showDecimals);
        fmtNetVal_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtNetVal_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        DrawCrispText(rt, s.c_str(), static_cast<UINT32>(s.size()), fmtNetVal_.Get(),
                      D2D1::RectF(x + lblW, 0.0f, x + segW, barH), sys_.memUsagePercent >= 88.0 ? oc.red : oc.purple);
        x += segW;
        anyShown = true;
    }

    if (sp.showGpu && fmtCaption_ && fmtNetVal_) {
        if (anyShown) drawSep();
        float segW = sp.gpuW * fit;
        float lblW = std::min(25.0f, segW * 0.40f);
        fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        DrawCrispText(rt, L"GPU", 3, fmtCaption_.Get(), D2D1::RectF(x, 0.0f, x + lblW, barH), oc.textMuted);
        std::wstring s = sys_.gpuAvailable ? FormatPercent(sys_.gpuUsagePercent, settings_.showDecimals) : L"-";
        fmtNetVal_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtNetVal_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        DrawCrispText(rt, s.c_str(), static_cast<UINT32>(s.size()), fmtNetVal_.Get(),
                      D2D1::RectF(x + lblW, 0.0f, x + segW, barH), sys_.gpuUsagePercent >= 85.0 ? oc.red : oc.cyan);
        x += segW;
        anyShown = true;
    }

    if (sp.showNet && fmtNetVal_) {
        if (anyShown) drawSep();
        float halfW = sp.netHalfW * fit;
        float arrowOff = (halfW < 64.0f) ? 3.2f : 4.0f;
        float textOff  = (halfW < 64.0f) ? 9.0f : 11.0f;
        UiDraw::DrawIconArrowVertical(rt, brush_.Get(), roundStroke_.Get(), x + arrowOff, cy, 4.0f, true, oc.green);
        std::wstring dn = FormatCompactRate(sys_.netRecvBytesPerSec, settings_.netUnitMode);
        fmtNetVal_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtNetVal_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        DrawCrispText(rt, dn.c_str(), static_cast<UINT32>(dn.size()), fmtNetVal_.Get(),
                      D2D1::RectF(x + textOff, 0.0f, x + halfW - 1.0f, barH), oc.textPrimary);
        x += halfW;
        UiDraw::DrawIconArrowVertical(rt, brush_.Get(), roundStroke_.Get(), x + arrowOff, cy, 4.0f, false, oc.amber);
        std::wstring up = FormatCompactRate(sys_.netSendBytesPerSec, settings_.netUnitMode);
        DrawCrispText(rt, up.c_str(), static_cast<UINT32>(up.size()), fmtNetVal_.Get(),
                      D2D1::RectF(x + textOff, 0.0f, x + halfW, barH), oc.textPrimary);
        x += halfW;
        anyShown = true;
    }

    if (sp.showDisk && fmtCaption_ && fmtNetVal_) {
        if (anyShown) drawSep();
        float segW = sp.diskW * fit;
        float lblW = sp.diskLblW * fit;
        fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        const wchar_t* dLbl = I18n::Tr(I18n::S::OvDiskShort);
        DrawCrispText(rt, dLbl, static_cast<UINT32>(std::wcslen(dLbl)), fmtCaption_.Get(), D2D1::RectF(x, 0.0f, x + lblW, barH), oc.textMuted);
        std::wstring d = FormatCompactRate(sys_.diskReadBytesPerSec + sys_.diskWriteBytesPerSec, NetUnitMode::AutoBytes);
        fmtNetVal_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtNetVal_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        DrawCrispText(rt, d.c_str(), static_cast<UINT32>(d.size()), fmtNetVal_.Get(),
                      D2D1::RectF(x + lblW, 0.0f, x + segW, barH), oc.green);
        x += segW;
    }

    if (!clickThrough_) {
        const float bw = 20.0f, bh = 20.0f, by = (barH - bh) * 0.5f;
        rcBtnClose_    = D2D1::RectF(W - 8.0f - bw, by, W - 8.0f, by + bh);
        rcBtnSettings_ = D2D1::RectF(rcBtnClose_.left - 3.0f - bw, by, rcBtnClose_.left - 3.0f, by + bh);
        rcBtnStyle_    = D2D1::RectF(rcBtnSettings_.left - 3.0f - bw, by, rcBtnSettings_.left - 3.0f, by + bh);

        float alpha = mouseInside_ ? 0.96f : 0.62f;
        auto drawBtn = [&](int id, const D2D1_RECT_F& r) -> D2D1_COLOR_F {
            if (hoverBtn_ == id) {
                brush_->SetColor(id == 4 ? oc.redSoft : oc.bgHover);
                rt->FillRoundedRectangle(D2D1::RoundedRect(r, 4.0f, 4.0f), brush_.Get());
            }
            D2D1_COLOR_F c = (id == 4 && hoverBtn_ == 4) ? oc.red : oc.textSecondary;
            c.a *= alpha;
            return c;
        };

        UiDraw::DrawIconGlassStyle(rt, brush_.Get(),
                                   (rcBtnStyle_.left + rcBtnStyle_.right) * 0.5f, cy, 4.4f, drawBtn(0, rcBtnStyle_));
        UiDraw::DrawIconSettings(rt, d2dFactory_, brush_.Get(), roundStroke_.Get(),
                                 (rcBtnSettings_.left + rcBtnSettings_.right) * 0.5f, cy, 5.2f, drawBtn(1, rcBtnSettings_));
        UiDraw::DrawIconClose(rt, brush_.Get(), roundStroke_.Get(),
                              (rcBtnClose_.left + rcBtnClose_.right) * 0.5f, cy, 3.3f, drawBtn(4, rcBtnClose_));
    }

    if (settings_.ovShowPinned && !items_.empty()) {
        brush_->SetColor(oc.borderInner);
        rt->DrawLine(D2D1::Point2F(10.0f, barH), D2D1::Point2F(W - 10.0f, barH), brush_.Get(), 1.0f);
        int visCount = std::min<int>(static_cast<int>(items_.size()) - scrollOffset_, 5);
        rowRemoveRects_.assign(items_.size(), D2D1::RectF(0, 0, 0, 0));
        float y = barH + 3.0f;
        for (int v = 0; v < visCount; ++v) {
            size_t idx = static_cast<size_t>(scrollOffset_ + v);
            const auto& item = items_[idx];
            float my = y + 14.0f;

            D2D1_RECT_F rcIcon = D2D1::RectF(10.0f, my - 7.5f, 25.0f, my + 7.5f);
            ID2D1Bitmap* bmp = iconCache_.GetOrLoadIcon(rt, item.iconExePath, 20);
            if (bmp) {
                rt->DrawBitmap(bmp, rcIcon, item.isRunning ? 1.0f : 0.45f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            }
            const float rightPad = clickThrough_ ? 10.0f : 24.0f;
            const float memColW  = (W < 250.0f) ? 54.0f : 64.0f;
            const float cpuColW  = (W < 250.0f) ? 38.0f : 46.0f;
            const float memRight = W - rightPad;
            const float memLeft  = memRight - memColW;
            const float cpuRight = memLeft - 4.0f;
            const float cpuLeft  = cpuRight - cpuColW;

            if (fmtRowName_) {
                fmtRowName_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtRowName_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                DrawCrispText(rt, item.displayName.c_str(), static_cast<UINT32>(item.displayName.size()),
                              fmtRowName_.Get(), D2D1::RectF(30.0f, y, cpuLeft - 4.0f, y + 28.0f),
                              item.isRunning ? oc.textPrimary : oc.textMuted);
            }
            if (fmtRowMetric_) {
                fmtRowMetric_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                fmtRowMetric_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                std::wstring cs = item.isRunning ? FormatPercent(item.cpuPercent, settings_.showDecimals) : L"-";
                DrawCrispText(rt, cs.c_str(), static_cast<UINT32>(cs.size()),
                              fmtRowMetric_.Get(), D2D1::RectF(cpuLeft, y, cpuRight, y + 28.0f),
                              item.cpuPercent >= 35.0 ? oc.red : oc.textPrimary);
                std::wstring ms = item.isRunning ? FormatBytesMemory(item.privateWorkingSet) : L"0 KB";
                DrawCrispText(rt, ms.c_str(), static_cast<UINT32>(ms.size()),
                              fmtRowMetric_.Get(), D2D1::RectF(memLeft, y, memRight, y + 28.0f), oc.accent);
            }
            if (!clickThrough_) {
                D2D1_RECT_F rcRm = D2D1::RectF(W - 22.0f, my - 7.0f, W - 8.0f, my + 7.0f);
                rowRemoveRects_[idx] = rcRm;
                if (mouseInside_ || hoverRemoveRow_ == static_cast<int>(idx)) {
                    UiDraw::DrawIconClose(rt, brush_.Get(), roundStroke_.Get(),
                                          (rcRm.left + rcRm.right) * 0.5f, my, 2.8f,
                                          hoverRemoveRow_ == static_cast<int>(idx) ? oc.red : oc.textMuted);
                }
            }
            y += 28.0f;
        }
        if (static_cast<int>(items_.size()) > 5) {
            float listTop = barH + 5.0f;
            float listBot = H - 5.0f;
            float trackH  = std::max(12.0f, listBot - listTop);
            float thumbH  = std::max(12.0f, trackH * (5.0f / static_cast<float>(items_.size())));
            int maxScr    = std::max(1, static_cast<int>(items_.size()) - 5);
            float thumbY  = listTop + (static_cast<float>(scrollOffset_) / static_cast<float>(maxScr)) * (trackH - thumbH);
            brush_->SetColor(oc.borderOuter);
            rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(W - 4.2f, thumbY, W - 1.8f, thumbY + thumbH), 1.2f, 1.2f), brush_.Get());
        }
    }

    brush_->SetColor(oc.borderOuter);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(rcShell, cornerR, cornerR), brush_.Get(), 1.0f);
}

void OverlayWindow::RenderMiniCardLayout(ID2D1RenderTarget* rt, float W, float H, const OverlayColors& oc) {
    const float cornerR = 10.0f;
    D2D1_RECT_F rcShell = D2D1::RectF(0.5f, 0.5f, W - 0.5f, H - 0.5f);
    brush_->SetColor(oc.bgShell);
    rt->FillRoundedRectangle(D2D1::RoundedRect(rcShell, cornerR, cornerR), brush_.Get());

    const float padX = (W < 134.0f) ? 8.0f : 10.0f;
    const bool showMiniBar = (!clickThrough_ && mouseInside_);
    float y = 7.0f;
    bool hasPrev = false;

    if (showMiniBar) {
        // Dedicated non-overlapping hover action bar along top edge (never covers Row 1!)
        const float pillH = 20.0f;
        const float pillW = std::min(W - padX * 2.0f, 96.0f);
        const float pillL = (W - pillW) * 0.5f;
        D2D1_RECT_F rcPill = D2D1::RectF(pillL, 5.0f, pillL + pillW, 5.0f + pillH);
        D2D1_COLOR_F pillBg = oc.isDarkGlass ? ColorHex(0xFFFFFF, 0.08f) : ColorHex(0x000000, 0.05f);
        brush_->SetColor(pillBg);
        rt->FillRoundedRectangle(D2D1::RoundedRect(rcPill, 5.5f, 5.5f), brush_.Get());

        const float slotW = (pillW - 6.0f) / 4.0f;
        const float by0 = rcPill.top + 1.5f;
        const float by1 = rcPill.bottom - 1.5f;
        const float midY = (by0 + by1) * 0.5f;
        rcBtnStyle_    = D2D1::RectF(pillL + 3.0f,            by0, pillL + 3.0f + slotW,        by1);
        rcBtnSettings_ = D2D1::RectF(pillL + 3.0f + slotW,    by0, pillL + 3.0f + slotW * 2.0f, by1);
        rcBtnLock_     = D2D1::RectF(pillL + 3.0f + slotW*2,  by0, pillL + 3.0f + slotW * 3.0f, by1);
        rcBtnClose_    = D2D1::RectF(pillL + 3.0f + slotW*3,  by0, pillL + 3.0f + slotW * 4.0f, by1);

        auto drawHoverBtn = [&](int id, const D2D1_RECT_F& r) -> D2D1_COLOR_F {
            if (hoverBtn_ == id) {
                brush_->SetColor(id == 4 ? oc.redSoft : oc.bgHover);
                rt->FillRoundedRectangle(D2D1::RoundedRect(r, 4.0f, 4.0f), brush_.Get());
            }
            return (id == 4 && hoverBtn_ == 4) ? oc.red : oc.textSecondary;
        };

        UiDraw::DrawIconGlassStyle(rt, brush_.Get(),
                                   (rcBtnStyle_.left + rcBtnStyle_.right) * 0.5f, midY, 4.0f, drawHoverBtn(0, rcBtnStyle_));
        UiDraw::DrawIconSettings(rt, d2dFactory_, brush_.Get(), roundStroke_.Get(),
                                 (rcBtnSettings_.left + rcBtnSettings_.right) * 0.5f, midY, 4.6f, drawHoverBtn(1, rcBtnSettings_));
        UiDraw::DrawIconLock(rt, d2dFactory_, brush_.Get(), roundStroke_.Get(),
                             (rcBtnLock_.left + rcBtnLock_.right) * 0.5f, midY, false, drawHoverBtn(2, rcBtnLock_));
        UiDraw::DrawIconClose(rt, brush_.Get(), roundStroke_.Get(),
                              (rcBtnClose_.left + rcBtnClose_.right) * 0.5f, midY, 3.0f, drawHoverBtn(4, rcBtnClose_));

        brush_->SetColor(oc.borderInner);
        rt->DrawLine(D2D1::Point2F(padX, 27.5f), D2D1::Point2F(W - padX, 27.5f), brush_.Get(), 1.0f);
        y = 30.0f;
    }

    auto drawDivider = [&]() {
        brush_->SetColor(oc.borderInner);
        rt->DrawLine(D2D1::Point2F(padX, y + 3.0f), D2D1::Point2F(W - padX, y + 3.0f), brush_.Get(), 1.0f);
        y += 7.0f;
    };

    auto drawMiniMeter = [&](const wchar_t* label, const std::wstring& valStr, double pct,
                             const D2D1_COLOR_F& valCol, const D2D1_COLOR_F& barCol) {
        if (hasPrev) y += 3.0f;
        const float lblW = (W < 136.0f) ? 28.0f : (I18n::IsCjk() ? 34.0f : 31.0f);
        if (fmtCaption_) {
            fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            DrawCrispText(rt, label, static_cast<UINT32>(std::wcslen(label)), fmtCaption_.Get(),
                          D2D1::RectF(padX, y, padX + lblW, y + 18.0f), oc.textMuted);
        }
        IDWriteTextFormat* vFmt = ((W < 146.0f && valStr.size() >= 6) || valStr.size() >= 8) ? fmtCaption_.Get() : fmtNetVal_.Get();
        if (vFmt) {
            vFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            vFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            DrawCrispText(rt, valStr.c_str(), static_cast<UINT32>(valStr.size()), vFmt,
                          D2D1::RectF(padX + lblW + 2.0f, y, W - padX, y + 18.0f), valCol);
        }
        D2D1_RECT_F track = D2D1::RectF(padX, y + 20.5f, W - padX, y + 23.0f);
        brush_->SetColor(oc.bgTrack);
        rt->FillRoundedRectangle(D2D1::RoundedRect(track, 1.3f, 1.3f), brush_.Get());
        float ratio = std::clamp(static_cast<float>(pct / 100.0), 0.02f, 1.0f);
        brush_->SetColor(barCol);
        rt->FillRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(track.left, track.top, track.left + (track.right - track.left) * ratio, track.bottom), 1.3f, 1.3f),
            brush_.Get());
        y += 26.0f;
        hasPrev = true;
    };

    const bool showCpu = settings_.ovShowCpu ||
        (!settings_.ovShowMem && !settings_.ovShowGpu && !settings_.ovShowNet && !settings_.ovShowDisk);

    if (showCpu) {
        std::wstring s = FormatPercent(sys_.totalCpuPercent, settings_.showDecimals);
        D2D1_COLOR_F col = (sys_.totalCpuPercent >= 85.0) ? oc.red : oc.accent;
        drawMiniMeter(L"CPU", s, sys_.totalCpuPercent, col, col);
    }

    if (settings_.ovShowMem) {
        std::wstring s = FormatMemoryMetric(sys_.memUsagePercent, sys_.memUsedBytes, settings_.memDisplayMode, settings_.showDecimals);
        D2D1_COLOR_F col = (sys_.memUsagePercent >= 88.0) ? oc.red : oc.purple;
        drawMiniMeter(I18n::Tr(I18n::S::OvMemShort), s, sys_.memUsagePercent, col, col);
    }

    if (settings_.ovShowGpu) {
        std::wstring s = sys_.gpuAvailable ? FormatPercent(sys_.gpuUsagePercent, settings_.showDecimals) : L"-";
        D2D1_COLOR_F col = (sys_.gpuUsagePercent >= 85.0) ? oc.red : oc.cyan;
        drawMiniMeter(L"GPU", s, sys_.gpuAvailable ? sys_.gpuUsagePercent : 0.0, col, col);
    }

    if (settings_.ovShowNet) {
        if (hasPrev) drawDivider();
        auto drawNetLine = [&](float ly, bool isDown, double rate) {
            float cy = ly + 9.0f;
            UiDraw::DrawIconArrowVertical(rt, brush_.Get(), roundStroke_.Get(),
                                          padX + 4.0f, cy, 3.8f, isDown, isDown ? oc.green : oc.amber);
            if (fmtNetVal_) {
                fmtNetVal_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                fmtNetVal_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                std::wstring s = FormatCompactRate(rate, settings_.netUnitMode);
                DrawCrispText(rt, s.c_str(), static_cast<UINT32>(s.size()), fmtNetVal_.Get(),
                              D2D1::RectF(padX + 12.0f, ly, W - padX, ly + 18.0f),
                              rate >= 1024.0 ? oc.textPrimary : oc.textSecondary);
            }
        };
        drawNetLine(y, true, sys_.netRecvBytesPerSec);
        drawNetLine(y + 18.0f, false, sys_.netSendBytesPerSec);
        y += 36.0f;
        hasPrev = true;
    }

    if (settings_.ovShowDisk) {
        if (hasPrev) drawDivider();
        auto drawDiskLine = [&](float ly, const wchar_t* tag, double rate, const D2D1_COLOR_F& tagCol) {
            if (fmtCaption_) {
                fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                DrawCrispText(rt, tag, static_cast<UINT32>(std::wcslen(tag)), fmtCaption_.Get(),
                              D2D1::RectF(padX, ly, padX + 24.0f, ly + 17.0f), tagCol);
            }
            if (fmtNetVal_) {
                fmtNetVal_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                fmtNetVal_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                std::wstring s = FormatCompactRate(rate, NetUnitMode::AutoBytes);
                DrawCrispText(rt, s.c_str(), static_cast<UINT32>(s.size()), fmtNetVal_.Get(),
                              D2D1::RectF(padX + 20.0f, ly, W - padX, ly + 17.0f),
                              rate >= 1024.0 ? oc.textPrimary : oc.textSecondary);
            }
        };
        drawDiskLine(y, I18n::Tr(I18n::S::OvReadShort), sys_.diskReadBytesPerSec, oc.green);
        drawDiskLine(y + 17.0f, I18n::Tr(I18n::S::OvWriteShort), sys_.diskWriteBytesPerSec, oc.cyan);
        y += 34.0f;
        hasPrev = true;
    }

    // Ultra-minimal pinned app rows (no section header or footer text!)
    if (settings_.ovShowPinned && !items_.empty()) {
        if (hasPrev) drawDivider();
        int visCount = std::min<int>(static_cast<int>(items_.size()) - scrollOffset_, 5);
        rowRemoveRects_.assign(items_.size(), D2D1::RectF(0, 0, 0, 0));

        const bool showRowCpu = (W >= 184.0f);
        const float memColW = (W < 134.0f) ? 48.0f : 54.0f;
        const float cpuColW = showRowCpu ? 38.0f : 0.0f;

        for (int v = 0; v < visCount; ++v) {
            size_t idx = static_cast<size_t>(scrollOffset_ + v);
            const auto& item = items_[idx];
            const bool isRowHover = (!clickThrough_ && hoverRemoveRow_ == static_cast<int>(idx));
            float midY = y + 12.0f;

            if (isRowHover) {
                brush_->SetColor(oc.bgHover);
                rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(padX - 3.0f, y + 1.0f, W - padX + 3.0f, y + 23.0f), 4.0f, 4.0f), brush_.Get());
            }

            D2D1_RECT_F rcIcon = D2D1::RectF(padX, midY - 6.5f, padX + 13.0f, midY + 6.5f);
            ID2D1Bitmap* bmp = iconCache_.GetOrLoadIcon(rt, item.iconExePath, 16);
            if (bmp) {
                rt->DrawBitmap(bmp, rcIcon, item.isRunning ? 1.0f : 0.45f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            } else {
                bool isSys = item.groupKey.starts_with(L"HOST:") || item.groupKey.starts_with(L"KERNEL:");
                ThemePalette fallbackPal = oc.isDarkGlass ? ThemePalette::Dark() : ThemePalette::Light();
                UiDraw::DrawFallbackProcessIcon(rt, brush_.Get(), fmtCaption_.Get(), rcIcon,
                                                item.displayName, isSys, fallbackPal);
            }

            const float rmSpace  = (!clickThrough_ && mouseInside_) ? 14.0f : 0.0f;
            const float memRight = W - padX - rmSpace;
            const float memLeft  = memRight - memColW;
            const float cpuRight = memLeft - 2.0f;
            const float cpuLeft  = showRowCpu ? (cpuRight - cpuColW) : memLeft;
            const float nameRight = (showRowCpu ? cpuLeft : memLeft) - 3.0f;

            if (fmtCaption_ && nameRight > padX + 20.0f) {
                fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                DrawCrispText(rt, item.displayName.c_str(), static_cast<UINT32>(item.displayName.size()),
                              fmtCaption_.Get(), D2D1::RectF(padX + 17.0f, y, nameRight, y + 24.0f),
                              item.isRunning ? oc.textPrimary : oc.textMuted);
            }
            if (fmtCaption_) {
                fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                if (showRowCpu) {
                    std::wstring cs = item.isRunning ? FormatPercent(item.cpuPercent, settings_.showDecimals) : L"-";
                    DrawCrispText(rt, cs.c_str(), static_cast<UINT32>(cs.size()), fmtCaption_.Get(),
                                  D2D1::RectF(cpuLeft, y, cpuRight, y + 24.0f),
                                  item.cpuPercent >= 35.0 ? oc.red : oc.textSecondary);
                }
                std::wstring ms = item.isRunning ? FormatBytesMemory(item.privateWorkingSet) : L"0 KB";
                DrawCrispText(rt, ms.c_str(), static_cast<UINT32>(ms.size()), fmtCaption_.Get(),
                              D2D1::RectF(memLeft, y, memRight, y + 24.0f),
                              item.isRunning ? oc.accent : oc.textMuted);
            }
            if (!clickThrough_) {
                D2D1_RECT_F rcRm = D2D1::RectF(W - padX - 12.0f, midY - 6.0f, W - padX + 2.0f, midY + 6.0f);
                rowRemoveRects_[idx] = rcRm;
                if (mouseInside_ || isRowHover) {
                    UiDraw::DrawIconClose(rt, brush_.Get(), roundStroke_.Get(),
                                          (rcRm.left + rcRm.right) * 0.5f, midY, 2.5f,
                                          isRowHover ? oc.red : oc.textMuted);
                }
            }
            y += 24.0f;
        }
        if (static_cast<int>(items_.size()) > 5) {
            float listTop = y - static_cast<float>(visCount) * 24.0f + 2.0f;
            float listBot = y - 2.0f;
            float trackH  = std::max(12.0f, listBot - listTop);
            float thumbH  = std::max(12.0f, trackH * (5.0f / static_cast<float>(items_.size())));
            int maxScr    = std::max(1, static_cast<int>(items_.size()) - 5);
            float thumbY  = listTop + (static_cast<float>(scrollOffset_) / static_cast<float>(maxScr)) * (trackH - thumbH);
            brush_->SetColor(oc.borderOuter);
            rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(W - 4.0f, thumbY, W - 1.8f, thumbY + thumbH), 1.1f, 1.1f), brush_.Get());
        }
    }

    // Whisper-subtle top-right indicator dot when locked (zero text clutter!)
    if (clickThrough_) {
        D2D1_COLOR_F dotCol = oc.amber;
        dotCol.a *= 0.72f;
        brush_->SetColor(dotCol);
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(W - 6.5f, 6.5f), 1.8f, 1.8f), brush_.Get());
    }

    brush_->SetColor(oc.borderOuter);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(rcShell, cornerR, cornerR), brush_.Get(), 1.0f);
}

void OverlayWindow::RenderCardLayout(ID2D1RenderTarget* rt, float W, float H, const OverlayColors& oc) {
    const float cornerR = 10.0f;
    D2D1_RECT_F rcShell = D2D1::RectF(0.5f, 0.5f, W - 0.5f, H - 0.5f);
    brush_->SetColor(oc.bgShell);
    rt->FillRoundedRectangle(D2D1::RoundedRect(rcShell, cornerR, cornerR), brush_.Get());

    const bool showHeader = !settings_.overlayAutoHideHeader || mouseInside_ || clickThrough_;
    const bool tightW = (W < 268.0f);
    const bool ultraTightW = (W < 210.0f);
    float curY = 6.0f;

    // 1. Clean Micro Header Bar
    if (showHeader) {
        const float midH = kHeaderHeightDip * 0.5f;
        const float dotX = ultraTightW ? 11.0f : 14.0f;
        D2D1_COLOR_F dotCol = clickThrough_ ? oc.amber : oc.green;
        if (clickThrough_) dotCol.a *= 0.78f;
        brush_->SetColor(dotCol);
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(dotX, midH), 2.5f, 2.5f), brush_.Get());

        float titleRight = W - 115.0f;
        if (!clickThrough_) {
            const float btnW = ultraTightW ? 17.0f : (tightW ? 18.5f : 20.0f);
            const float btnH = 19.0f;
            const float btnGap = ultraTightW ? 1.0f : 2.0f;
            const float rightPad = ultraTightW ? 6.0f : 8.0f;
            const float btnY = (kHeaderHeightDip - btnH) * 0.5f;
            rcBtnClose_    = D2D1::RectF(W - rightPad - btnW, btnY, W - rightPad, btnY + btnH);
            rcBtnMain_     = D2D1::RectF(rcBtnClose_.left - btnGap - btnW, btnY, rcBtnClose_.left - btnGap, btnY + btnH);
            rcBtnLock_     = D2D1::RectF(rcBtnMain_.left - btnGap - btnW, btnY, rcBtnMain_.left - btnGap, btnY + btnH);
            rcBtnSettings_ = D2D1::RectF(rcBtnLock_.left - btnGap - btnW, btnY, rcBtnLock_.left - btnGap, btnY + btnH);
            rcBtnStyle_    = D2D1::RectF(rcBtnSettings_.left - btnGap - btnW, btnY, rcBtnSettings_.left - btnGap, btnY + btnH);
            titleRight     = rcBtnStyle_.left - 3.0f;

            float iconAlpha = mouseInside_ ? 1.0f : 0.65f;
            auto btnCol = [&](int id, const D2D1_RECT_F& r) -> D2D1_COLOR_F {
                if (hoverBtn_ == id) {
                    brush_->SetColor(id == 4 ? oc.redSoft : oc.bgHover);
                    rt->FillRoundedRectangle(D2D1::RoundedRect(r, 4.0f, 4.0f), brush_.Get());
                }
                D2D1_COLOR_F c = (id == 4 && hoverBtn_ == 4) ? oc.red : oc.textSecondary;
                c.a *= iconAlpha;
                return c;
            };

            UiDraw::DrawIconGlassStyle(rt, brush_.Get(),
                                       (rcBtnStyle_.left + rcBtnStyle_.right) * 0.5f, midH, 4.3f,
                                       btnCol(0, rcBtnStyle_));
            UiDraw::DrawIconSettings(rt, d2dFactory_, brush_.Get(), roundStroke_.Get(),
                                     (rcBtnSettings_.left + rcBtnSettings_.right) * 0.5f, midH, 5.0f,
                                     btnCol(1, rcBtnSettings_));
            UiDraw::DrawIconLock(rt, d2dFactory_, brush_.Get(), roundStroke_.Get(),
                                 (rcBtnLock_.left + rcBtnLock_.right) * 0.5f, midH, false,
                                 btnCol(2, rcBtnLock_));
            UiDraw::DrawIconOverlayPip(rt, brush_.Get(),
                                       (rcBtnMain_.left + rcBtnMain_.right) * 0.5f, midH, 4.8f, 3.8f,
                                       btnCol(3, rcBtnMain_));
            UiDraw::DrawIconClose(rt, brush_.Get(), roundStroke_.Get(),
                                  (rcBtnClose_.left + rcBtnClose_.right) * 0.5f, midH, 3.2f,
                                  btnCol(4, rcBtnClose_));
        } else if (fmtCaption_) {
            // Subtle, low-contrast lock icon + shortcut hint (calm and unobtrusive!)
            D2D1_COLOR_F hintCol = oc.textMuted;
            hintCol.a *= 0.58f;
            const wchar_t* keyHint = L"Ctrl+Alt+U";
            const float txtRight = W - 10.0f;
            const float txtLeft  = std::max(dotX + 66.0f, txtRight - 68.0f);
            const float lockCx   = txtLeft - 7.5f;
            titleRight = lockCx - 7.0f;

            UiDraw::DrawIconLock(rt, d2dFactory_, brush_.Get(), roundStroke_.Get(),
                                 lockCx, midH - 0.5f, true, hintCol);
            fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            DrawCrispText(rt, keyHint, static_cast<UINT32>(std::wcslen(keyHint)), fmtCaption_.Get(),
                          D2D1::RectF(txtLeft, 0.0f, txtRight, kHeaderHeightDip), hintCol);
        }

        IDWriteTextFormat* hdrFmt = ultraTightW ? fmtCaption_.Get() : fmtHeader_.Get();
        if (hdrFmt) {
            hdrFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            hdrFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            const wchar_t* title = L"WinMonitor";
            DrawCrispText(rt, title, static_cast<UINT32>(std::wcslen(title)), hdrFmt,
                          D2D1::RectF(dotX + 8.0f, 0.0f, std::max(dotX + 20.0f, titleRight), kHeaderHeightDip), oc.textSecondary);
        }

        curY = kHeaderHeightDip;
        if (!oc.useNestedCards) {
            brush_->SetColor(oc.borderInner);
            rt->DrawLine(D2D1::Point2F(10.0f, curY), D2D1::Point2F(W - 10.0f, curY), brush_.Get(), 1.0f);
        }
    }

    // 2. Core System Telemetry Block (Unified surface on glass modes, elevated card on solid theme mode!)
    const bool anyGauge = settings_.ovShowCpu || settings_.ovShowMem || (!settings_.ovShowNet && !settings_.ovShowDisk && !settings_.ovShowGpu);
    float gaugeSecH = anyGauge ? kGaugeRowH : 0.0f;
    float gpuSecH   = settings_.ovShowGpu ? kGpuRowH : 0.0f;
    float netSecH   = settings_.ovShowNet ? kNetRowH : 0.0f;
    float diskSecH  = settings_.ovShowDisk ? kDiskRowH : 0.0f;
    float cardH     = gaugeSecH + gpuSecH + netSecH + diskSecH;

    if (cardH > 0.0f) {
        const float insetX = oc.useNestedCards ? 8.0f : 4.0f;
        D2D1_RECT_F rcSys = D2D1::RectF(insetX, curY, W - insetX, curY + cardH);
        if (oc.useNestedCards) {
            brush_->SetColor(oc.bgCard);
            rt->FillRoundedRectangle(D2D1::RoundedRect(rcSys, 8.0f, 8.0f), brush_.Get());
            brush_->SetColor(oc.borderInner);
            rt->DrawRoundedRectangle(D2D1::RoundedRect(rcSys, 8.0f, 8.0f), brush_.Get(), 1.0f);
        }

        float secY = rcSys.top;
        const float midX = W * 0.5f;

        if (anyGauge) {
            bool showCpu = settings_.ovShowCpu || (!settings_.ovShowMem && !settings_.ovShowNet && !settings_.ovShowDisk && !settings_.ovShowGpu);
            bool showMem = settings_.ovShowMem;

            auto drawGaugeCell = [&](float x0, float x1, float y0, float h, const wchar_t* label,
                                     const std::wstring& valStr, double pct, const D2D1_COLOR_F& barColor) {
                float cellW = x1 - x0;
                float padX  = (cellW < 124.0f) ? 7.0f : 10.0f;
                if (fmtCaption_) {
                    fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                    fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                    DrawCrispText(rt, label, static_cast<UINT32>(std::wcslen(label)), fmtCaption_.Get(),
                                  D2D1::RectF(x0 + padX, y0 + 3.0f, x0 + padX + 36.0f, y0 + h - 12.0f), oc.textMuted);
                }
                IDWriteTextFormat* valFmt = (cellW < 126.0f && valStr.size() >= 6) ? fmtNetVal_.Get() : fmtBigVal_.Get();
                if (valFmt) {
                    valFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                    valFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                    DrawCrispText(rt, valStr.c_str(), static_cast<UINT32>(valStr.size()), valFmt,
                                  D2D1::RectF(x0 + padX + 26.0f, y0 + 2.0f, x1 - padX, y0 + h - 11.0f),
                                  pct >= 85.0 ? oc.red : oc.textPrimary);
                }
                D2D1_RECT_F track = D2D1::RectF(x0 + padX, y0 + h - 8.5f, x1 - padX, y0 + h - 5.0f);
                brush_->SetColor(oc.bgTrack);
                rt->FillRoundedRectangle(D2D1::RoundedRect(track, 1.8f, 1.8f), brush_.Get());
                float ratio = std::clamp(static_cast<float>(pct / 100.0), 0.02f, 1.0f);
                float fw = (track.right - track.left) * ratio;
                brush_->SetColor(pct >= 85.0 ? oc.red : barColor);
                rt->FillRoundedRectangle(
                    D2D1::RoundedRect(D2D1::RectF(track.left, track.top, track.left + fw, track.bottom), 1.8f, 1.8f),
                    brush_.Get());
            };

            std::wstring cpuStr = FormatPercent(sys_.totalCpuPercent, settings_.showDecimals);
            std::wstring memStr = FormatMemoryMetric(sys_.memUsagePercent, sys_.memUsedBytes, settings_.memDisplayMode, settings_.showDecimals);

            if (showCpu && showMem) {
                drawGaugeCell(rcSys.left, midX, secY, kGaugeRowH, L"CPU", cpuStr, sys_.totalCpuPercent, oc.accent);
                drawGaugeCell(midX, rcSys.right, secY, kGaugeRowH, I18n::Tr(I18n::S::OvMemShort), memStr, sys_.memUsagePercent, oc.purple);
                brush_->SetColor(oc.borderInner);
                rt->DrawLine(D2D1::Point2F(midX, secY + 7.0f), D2D1::Point2F(midX, secY + kGaugeRowH - 5.0f), brush_.Get(), 1.0f);
            } else if (showCpu) {
                drawGaugeCell(rcSys.left, rcSys.right, secY, kGaugeRowH, I18n::Tr(I18n::S::MetricCpu), cpuStr, sys_.totalCpuPercent, oc.accent);
            } else {
                drawGaugeCell(rcSys.left, rcSys.right, secY, kGaugeRowH, I18n::Tr(I18n::S::MetricMem), memStr, sys_.memUsagePercent, oc.purple);
            }
            secY += gaugeSecH;
        }

        if (settings_.ovShowGpu) {
            if (secY > rcSys.top) {
                brush_->SetColor(oc.borderInner);
                rt->DrawLine(D2D1::Point2F(rcSys.left + 10.0f, secY), D2D1::Point2F(rcSys.right - 10.0f, secY), brush_.Get(), 1.0f);
            }
            if (fmtCaption_) {
                fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                wchar_t gpuLbl[64];
                if (sys_.gpuVramTotalBytes > 0) {
                    std::swprintf(gpuLbl, 64, I18n::Tr(I18n::S::OvGpuVramFmt),
                                  static_cast<double>(sys_.gpuVramUsedBytes) / (1024.0 * 1024.0 * 1024.0),
                                  static_cast<double>(sys_.gpuVramTotalBytes) / (1024.0 * 1024.0 * 1024.0));
                } else {
                    wcsncpy_s(gpuLbl, I18n::Tr(I18n::S::MetricGpu), _TRUNCATE);
                }
                DrawCrispText(rt, gpuLbl, static_cast<UINT32>(std::wcslen(gpuLbl)), fmtCaption_.Get(),
                              D2D1::RectF(rcSys.left + 10.0f, secY + 2.0f, rcSys.right - 68.0f, secY + kGpuRowH - 10.0f), oc.textMuted);
            }
            if (fmtBigVal_) {
                fmtBigVal_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                fmtBigVal_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                std::wstring gpuVal = sys_.gpuAvailable ? FormatPercent(sys_.gpuUsagePercent, settings_.showDecimals) : L"-";
                DrawCrispText(rt, gpuVal.c_str(), static_cast<UINT32>(gpuVal.size()), fmtBigVal_.Get(),
                              D2D1::RectF(rcSys.right - 76.0f, secY + 1.0f, rcSys.right - 10.0f, secY + kGpuRowH - 9.0f),
                              sys_.gpuUsagePercent >= 85.0 ? oc.red : oc.textPrimary);
            }
            D2D1_RECT_F track = D2D1::RectF(rcSys.left + 10.0f, secY + kGpuRowH - 8.0f, rcSys.right - 10.0f, secY + kGpuRowH - 4.5f);
            brush_->SetColor(oc.bgTrack);
            rt->FillRoundedRectangle(D2D1::RoundedRect(track, 1.8f, 1.8f), brush_.Get());
            float ratio = std::clamp(static_cast<float>(sys_.gpuUsagePercent / 100.0), 0.02f, 1.0f);
            brush_->SetColor(sys_.gpuUsagePercent >= 85.0 ? oc.red : oc.cyan);
            rt->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(track.left, track.top, track.left + (track.right - track.left) * ratio, track.bottom), 1.8f, 1.8f),
                brush_.Get());
            secY += kGpuRowH;
        }

        if (settings_.ovShowNet) {
            if (secY > rcSys.top) {
                brush_->SetColor(oc.borderInner);
                rt->DrawLine(D2D1::Point2F(rcSys.left + 10.0f, secY), D2D1::Point2F(rcSys.right - 10.0f, secY), brush_.Get(), 1.0f);
            }
            brush_->SetColor(oc.borderInner);
            rt->DrawLine(D2D1::Point2F(midX, secY + 6.0f), D2D1::Point2F(midX, secY + kNetRowH - 6.0f), brush_.Get(), 1.0f);

            const bool compactNet = tightW;
            auto drawNetHalf = [&](float x0, float x1, bool isDown, double rate) {
                float cy = secY + kNetRowH * 0.5f;
                float arrowX = ultraTightW ? (x0 + 9.0f) : (x0 + 13.0f);
                UiDraw::DrawIconArrowVertical(rt, brush_.Get(), roundStroke_.Get(), arrowX, cy, 4.2f, isDown, isDown ? oc.green : oc.amber);
                if (!compactNet && fmtCaption_) {
                    fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                    fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                    const wchar_t* tag = I18n::Tr(isDown ? I18n::S::OvDown : I18n::S::OvUp);
                    DrawCrispText(rt, tag, static_cast<UINT32>(std::wcslen(tag)), fmtCaption_.Get(), D2D1::RectF(x0 + 21.0f, secY, x0 + 54.0f, secY + kNetRowH), oc.textMuted);
                }
                if (fmtNetVal_) {
                    fmtNetVal_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                    fmtNetVal_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                    std::wstring s = FormatCompactRate(rate, settings_.netUnitMode);
                    float valLeft = compactNet ? (arrowX + 6.0f) : (x0 + 50.0f);
                    float valRight = x1 - (ultraTightW ? 6.0f : 9.0f);
                    DrawCrispText(rt, s.c_str(), static_cast<UINT32>(s.size()), fmtNetVal_.Get(),
                                  D2D1::RectF(valLeft, secY, valRight, secY + kNetRowH),
                                  rate >= 1024.0 ? oc.textPrimary : oc.textSecondary);
                }
            };
            drawNetHalf(rcSys.left, midX, true, sys_.netRecvBytesPerSec);
            drawNetHalf(midX, rcSys.right, false, sys_.netSendBytesPerSec);
            secY += kNetRowH;
        }

        if (settings_.ovShowDisk) {
            if (secY > rcSys.top) {
                brush_->SetColor(oc.borderInner);
                rt->DrawLine(D2D1::Point2F(rcSys.left + 10.0f, secY), D2D1::Point2F(rcSys.right - 10.0f, secY), brush_.Get(), 1.0f);
            }
            brush_->SetColor(oc.borderInner);
            rt->DrawLine(D2D1::Point2F(midX, secY + 5.0f), D2D1::Point2F(midX, secY + kDiskRowH - 5.0f), brush_.Get(), 1.0f);

            const bool compactDisk = tightW;
            auto drawDiskHalf = [&](float x0, float x1, const wchar_t* tag, double rate, const D2D1_COLOR_F& tagCol) {
                float pad = ultraTightW ? 7.0f : 10.0f;
                if (fmtCaption_) {
                    fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                    fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                    DrawCrispText(rt, tag, static_cast<UINT32>(std::wcslen(tag)), fmtCaption_.Get(),
                                  D2D1::RectF(x0 + pad, secY, x0 + (compactDisk ? 26.0f : 48.0f), secY + kDiskRowH), tagCol);
                }
                if (fmtNetVal_) {
                    fmtNetVal_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                    fmtNetVal_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                    std::wstring s = FormatCompactRate(rate, NetUnitMode::AutoBytes);
                    DrawCrispText(rt, s.c_str(), static_cast<UINT32>(s.size()), fmtNetVal_.Get(),
                                  D2D1::RectF(x0 + (compactDisk ? 22.0f : 42.0f), secY, x1 - (ultraTightW ? 6.0f : 9.0f), secY + kDiskRowH),
                                  rate >= 1024.0 ? oc.textPrimary : oc.textSecondary);
                }
            };
            drawDiskHalf(rcSys.left, midX, I18n::Tr(compactDisk ? I18n::S::OvReadShort : I18n::S::OvDiskRead), sys_.diskReadBytesPerSec, oc.green);
            drawDiskHalf(midX, rcSys.right, I18n::Tr(compactDisk ? I18n::S::OvWriteShort : I18n::S::OvDiskWrite), sys_.diskWriteBytesPerSec, oc.cyan);
        }

        curY = rcSys.bottom + 3.0f;
    }

    // 3. Optional Pinned ("钉选") Multi-Process Section (Unified clean rows — zero muddy nested boxes!)
    if (settings_.ovShowPinned && !items_.empty()) {
        if (!oc.useNestedCards && cardH > 0.0f) {
            brush_->SetColor(oc.borderInner);
            rt->DrawLine(D2D1::Point2F(10.0f, curY), D2D1::Point2F(W - 10.0f, curY), brush_.Get(), 1.0f);
            curY += 2.0f;
        }
        float y = curY;

        const bool compactPinned = (W < 256.0f);
        const float rightPad = clickThrough_ ? (ultraTightW ? 8.0f : 12.0f) : (ultraTightW ? 21.0f : 26.0f);
        const float memW     = ultraTightW ? 54.0f : (compactPinned ? 56.0f : 68.0f);
        const float cpuW     = ultraTightW ? 36.0f : (compactPinned ? 40.0f : 48.0f);

        if (fmtCaption_) {
            wchar_t secHdr[80];
            if (static_cast<int>(items_.size()) > kMaxVisibleRows) {
                wchar_t moreBuf[32];
                std::swprintf(moreBuf, 32, I18n::Tr(I18n::S::OvScrollMoreFmt),
                              static_cast<int>(items_.size()) - kMaxVisibleRows);
                wchar_t baseBuf[48];
                std::swprintf(baseBuf, 48, I18n::Tr(I18n::S::OvPinnedHdrFmt), items_.size());
                std::swprintf(secHdr, 80, L"%s · %s", baseBuf, moreBuf);
            } else {
                std::swprintf(secHdr, 80, I18n::Tr(I18n::S::OvPinnedHdrFmt), items_.size());
            }
            fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            DrawCrispText(rt, secHdr, static_cast<UINT32>(std::wcslen(secHdr)), fmtCaption_.Get(),
                          D2D1::RectF(12.0f, y, std::max(72.0f, W - rightPad - memW - cpuW - 8.0f), y + kWatchHdrHeightDip), oc.textMuted);

            fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            DrawCrispText(rt, L"CPU", 3, fmtCaption_.Get(),
                          D2D1::RectF(W - rightPad - memW - cpuW - 4.0f, y, W - rightPad - memW - 4.0f, y + kWatchHdrHeightDip),
                          oc.textMuted);
            const wchar_t* memCol = I18n::Tr(I18n::S::OvMemShort);
            DrawCrispText(rt, memCol, static_cast<UINT32>(std::wcslen(memCol)), fmtCaption_.Get(),
                          D2D1::RectF(W - rightPad - memW, y, W - rightPad, y + kWatchHdrHeightDip), oc.textMuted);
        }
        y += kWatchHdrHeightDip;

        int visCount = std::min<int>(static_cast<int>(items_.size()) - scrollOffset_, kMaxVisibleRows);
        rowRemoveRects_.assign(items_.size(), D2D1::RectF(0, 0, 0, 0));

        const float memRight  = W - rightPad;
        const float memLeft   = memRight - memW;
        const float cpuRight  = memLeft - 4.0f;
        const float cpuLeft   = cpuRight - cpuW;
        const float nameRight = cpuLeft - 4.0f;

        for (int v = 0; v < visCount; ++v) {
            size_t idx = static_cast<size_t>(scrollOffset_ + v);
            const auto& item = items_[idx];

            D2D1_RECT_F rcRow = D2D1::RectF(8.0f, y + 1.0f, W - 8.0f, y + kRowHeightDip - 1.0f);
            if (oc.useNestedCards) {
                brush_->SetColor(v % 2 == 0 ? oc.bgCard : oc.bgRowAlt);
                rt->FillRoundedRectangle(D2D1::RoundedRect(rcRow, 6.0f, 6.0f), brush_.Get());
            } else if (hoverRemoveRow_ == static_cast<int>(idx)) {
                brush_->SetColor(oc.bgHover);
                rt->FillRoundedRectangle(D2D1::RoundedRect(rcRow, 5.0f, 5.0f), brush_.Get());
            } else if (v % 2 == 1 && oc.bgRowAlt.a > 0.005f) {
                brush_->SetColor(oc.bgRowAlt);
                rt->FillRoundedRectangle(D2D1::RoundedRect(rcRow, 5.0f, 5.0f), brush_.Get());
            }

            float midY = y + kRowHeightDip * 0.5f;
            D2D1_RECT_F rcIcon = D2D1::RectF(12.0f, midY - 8.0f, 28.0f, midY + 8.0f);
            ID2D1Bitmap* bmp = iconCache_.GetOrLoadIcon(rt, item.iconExePath, 20);
            if (bmp) {
                rt->DrawBitmap(bmp, rcIcon, item.isRunning ? 1.0f : 0.45f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            } else {
                bool isSys = item.groupKey.starts_with(L"HOST:") || item.groupKey.starts_with(L"KERNEL:");
                ThemePalette fallbackPal = oc.isDarkGlass ? ThemePalette::Dark() : ThemePalette::Light();
                UiDraw::DrawFallbackProcessIcon(rt, brush_.Get(), fmtCaption_.Get(), rcIcon,
                                                item.displayName, isSys, fallbackPal);
            }

            std::wstring title = item.displayName;
            if (item.isRunning && item.processCount > 1) {
                wchar_t cntBuf[24];
                std::swprintf(cntBuf, 24, L" · %u", item.processCount);
                title += cntBuf;
            } else if (!item.isRunning) {
                title += I18n::Tr(I18n::S::OvExitedTag);
            }

            if (fmtRowName_) {
                fmtRowName_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtRowName_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                DrawCrispText(rt, title.c_str(), static_cast<UINT32>(title.size()), fmtRowName_.Get(),
                              D2D1::RectF(33.0f, y, nameRight, y + kRowHeightDip),
                              item.isRunning ? oc.textPrimary : oc.textMuted);
            }

            if (fmtRowMetric_) {
                fmtRowMetric_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                fmtRowMetric_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

                std::wstring cpuStr = item.isRunning ? FormatPercent(item.cpuPercent, settings_.showDecimals) : L"-";
                D2D1_COLOR_F cpuCol = !item.isRunning ? oc.textMuted :
                    (item.cpuPercent >= 40.0 ? oc.red :
                     (item.cpuPercent >= 12.0 ? oc.amber : oc.textPrimary));
                DrawCrispText(rt, cpuStr.c_str(), static_cast<UINT32>(cpuStr.size()), fmtRowMetric_.Get(),
                              D2D1::RectF(cpuLeft, y, cpuRight, y + kRowHeightDip), cpuCol);

                std::wstring itemMemStr = item.isRunning ? FormatBytesMemory(item.privateWorkingSet) : L"0 KB";
                DrawCrispText(rt, itemMemStr.c_str(), static_cast<UINT32>(itemMemStr.size()), fmtRowMetric_.Get(),
                              D2D1::RectF(memLeft, y, memRight, y + kRowHeightDip),
                              item.isRunning ? oc.accent : oc.textMuted);
            }

            if (!clickThrough_) {
                D2D1_RECT_F rcRm = D2D1::RectF(W - 23.0f, midY - 7.5f, W - 8.0f, midY + 7.5f);
                rowRemoveRects_[idx] = rcRm;
                if (hoverRemoveRow_ == static_cast<int>(idx)) {
                    brush_->SetColor(oc.redSoft);
                    rt->FillRoundedRectangle(D2D1::RoundedRect(rcRm, 4.0f, 4.0f), brush_.Get());
                }
                if (mouseInside_ || hoverRemoveRow_ == static_cast<int>(idx)) {
                    UiDraw::DrawIconClose(rt, brush_.Get(), roundStroke_.Get(),
                                          (rcRm.left + rcRm.right) * 0.5f, midY, 2.9f,
                                          hoverRemoveRow_ == static_cast<int>(idx) ? oc.red : oc.textMuted);
                }
            }

            y += kRowHeightDip;
        }

        if (static_cast<int>(items_.size()) > kMaxVisibleRows) {
            float listTop = y - static_cast<float>(visCount) * kRowHeightDip + 2.0f;
            float listBot = y - 2.0f;
            float trackH  = std::max(16.0f, listBot - listTop);
            float thumbH  = std::max(14.0f, trackH * (static_cast<float>(kMaxVisibleRows) / static_cast<float>(items_.size())));
            int maxScr    = std::max(1, static_cast<int>(items_.size()) - kMaxVisibleRows);
            float thumbY  = listTop + (static_cast<float>(scrollOffset_) / static_cast<float>(maxScr)) * (trackH - thumbH);
            brush_->SetColor(oc.borderOuter);
            rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(W - 4.5f, thumbY, W - 2.0f, thumbY + thumbH), 1.25f, 1.25f), brush_.Get());
        }

        if (items_.size() >= 2) {
            double sumCpu = 0.0;
            uint64_t sumMem = 0;
            uint32_t sumProcs = 0;
            for (const auto& it : items_) {
                if (it.isRunning) {
                    sumCpu += it.cpuPercent;
                    sumMem += it.privateWorkingSet;
                    sumProcs += it.processCount;
                }
            }

            brush_->SetColor(oc.borderInner);
            rt->DrawLine(D2D1::Point2F(12.0f, y + 2.0f), D2D1::Point2F(W - 12.0f, y + 2.0f), brush_.Get(), 1.0f);

            if (fmtCaption_) {
                wchar_t sumLabel[64];
                std::swprintf(sumLabel, 64, I18n::Tr(I18n::S::OvPinnedSumFmt), sumProcs);
                fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                DrawCrispText(rt, sumLabel, static_cast<UINT32>(std::wcslen(sumLabel)), fmtCaption_.Get(),
                              D2D1::RectF(12.0f, y + 3.0f, cpuLeft - 4.0f, y + kFooterHeightDip), oc.textSecondary);
            }

            if (fmtRowMetric_) {
                fmtRowMetric_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                fmtRowMetric_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                std::wstring sumCpuStr = FormatPercent(sumCpu, settings_.showDecimals);
                std::wstring sumMemStr = FormatBytesMemory(sumMem);
                DrawCrispText(rt, sumCpuStr.c_str(), static_cast<UINT32>(sumCpuStr.size()), fmtRowMetric_.Get(),
                              D2D1::RectF(cpuLeft, y + 3.0f, cpuRight, y + kFooterHeightDip), oc.green);
                DrawCrispText(rt, sumMemStr.c_str(), static_cast<UINT32>(sumMemStr.size()), fmtRowMetric_.Get(),
                              D2D1::RectF(memLeft, y + 3.0f, memRight, y + kFooterHeightDip), oc.accent);
            }
        }
    }

    brush_->SetColor(oc.borderOuter);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(rcShell, cornerR, cornerR), brush_.Get(), 1.0f);
}

