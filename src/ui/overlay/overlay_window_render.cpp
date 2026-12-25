#include "overlay_window_internal.h"

using namespace OvInternal;

OverlayWindow::OverlayColors OverlayWindow::ResolveColors() const noexcept {
    OverlayColors c{};
    const float op = std::clamp(static_cast<float>(settings_.overlayOpacity) / 100.0f, 0.35f, 1.0f);

    if (settings_.overlayUseCustomBg) {
        uint32_t rgb = settings_.overlayCustomBgRgb & 0xFFFFFFu;
        float r = static_cast<float>((rgb >> 16) & 0xFF) / 255.0f;
        float g = static_cast<float>((rgb >> 8)  & 0xFF) / 255.0f;
        float b = static_cast<float>(rgb & 0xFF) / 255.0f;
        float luma = 0.2126f * r + 0.7152f * g + 0.0722f * b;
        c.isDarkGlass    = (luma < 0.52f);
        c.useNestedCards = false;
        c.bgShell        = ColorHex(rgb, std::clamp(op + (c.isDarkGlass ? 0.06f : 0.14f), 0.42f, 1.0f));
        c.bgCard         = c.isDarkGlass ? ColorHex(0xFFFFFF, 0.065f) : ColorHex(0x000000, 0.035f);
        c.bgRowAlt       = c.isDarkGlass ? ColorHex(0xFFFFFF, 0.05f)  : ColorHex(0x000000, 0.035f);
        c.bgHover        = c.isDarkGlass ? ColorHex(0xFFFFFF, 0.14f)  : ColorHex(0x000000, 0.07f);
        c.bgTrack        = c.isDarkGlass ? ColorHex(0xFFFFFF, 0.18f)  : ColorHex(0x000000, 0.11f);
        c.borderOuter    = c.isDarkGlass ? ColorHex(0xFFFFFF, 0.18f)  : ColorHex(0x000000, 0.15f);
        c.borderInner    = c.isDarkGlass ? ColorHex(0xFFFFFF, 0.11f)  : ColorHex(0x000000, 0.09f);
        c.textPrimary    = c.isDarkGlass ? ColorHex(0xFFFFFF, 1.0f)   : ColorHex(0x111827, 1.0f);
        c.textSecondary  = c.isDarkGlass ? ColorHex(0xE6ECF4, 0.96f)  : ColorHex(0x374151, 1.0f);
        c.textMuted      = c.isDarkGlass ? ColorHex(0xC2CDD9, 0.90f)  : ColorHex(0x4B5563, 0.96f);
        c.accent         = c.isDarkGlass ? ColorHex(0x5CC8FF, 1.0f)   : ColorHex(0x0067C0, 1.0f);
        c.accentSoft     = c.isDarkGlass ? ColorHex(0x5CC8FF, 0.20f)  : ColorHex(0x0067C0, 0.12f);
        c.purple         = c.isDarkGlass ? ColorHex(0xC4B5FD, 1.0f)   : ColorHex(0x6D28D9, 1.0f);
        c.green          = c.isDarkGlass ? ColorHex(0x6EE7B7, 1.0f)   : ColorHex(0x047857, 1.0f);
        c.amber          = c.isDarkGlass ? ColorHex(0xFDE047, 1.0f)   : ColorHex(0xB45309, 1.0f);
        c.red            = c.isDarkGlass ? ColorHex(0xFDA4AF, 1.0f)   : ColorHex(0xC42B1C, 1.0f);
        c.redSoft        = c.isDarkGlass ? ColorHex(0xFB7185, 0.26f)  : ColorHex(0xC42B1C, 0.12f);
        c.cyan           = c.isDarkGlass ? ColorHex(0x67E8F9, 1.0f)   : ColorHex(0x0E7490, 1.0f);
    } else if (settings_.overlayStyle == OverlayStyle::DarkTranslucent) {
        c.isDarkGlass    = true;
        c.useNestedCards = false;
        c.bgShell        = ColorHex(0x0B0F17, std::clamp(op + 0.06f, 0.42f, 1.0f));
        c.bgCard         = ColorHex(0xFFFFFF, 0.065f);
        c.bgRowAlt       = ColorHex(0xFFFFFF, 0.045f);
        c.bgHover        = ColorHex(0xFFFFFF, 0.13f);
        c.bgTrack        = ColorHex(0xFFFFFF, 0.16f);
        c.borderOuter    = ColorHex(0xFFFFFF, 0.16f);
        c.borderInner    = ColorHex(0xFFFFFF, 0.10f);
        c.textPrimary    = ColorHex(0xFFFFFF, 1.0f);
        c.textSecondary  = ColorHex(0xE6ECF4, 0.96f);
        c.textMuted      = ColorHex(0xB8C4D4, 0.90f);
        c.accent         = ColorHex(0x5CC8FF, 1.0f);
        c.accentSoft     = ColorHex(0x5CC8FF, 0.20f);
        c.purple         = ColorHex(0xC4B5FD, 1.0f);
        c.green          = ColorHex(0x6EE7B7, 1.0f);
        c.amber          = ColorHex(0xFDE047, 1.0f);
        c.red            = ColorHex(0xFDA4AF, 1.0f);
        c.redSoft        = ColorHex(0xFB7185, 0.26f);
        c.cyan           = ColorHex(0x67E8F9, 1.0f);
    } else if (settings_.overlayStyle == OverlayStyle::UltraClearDark) {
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
    } else if (settings_.overlayStyle == OverlayStyle::LightTranslucent) {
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
    } else {
        float solidOp = std::max(0.94f, op);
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
    }

    // Apply user-chosen Overlay Metric Color Scheme
    switch (settings_.overlayColorScheme) {
    case OverlayColorScheme::Nordic:
        c.accent = c.isDarkGlass ? ColorHex(0x88C0D0) : ColorHex(0x3B6E8C);
        c.purple = c.isDarkGlass ? ColorHex(0xA3BE8C) : ColorHex(0x4C7A57);
        c.cyan   = c.isDarkGlass ? ColorHex(0xB48EAD) : ColorHex(0x7A5778);
        c.green  = c.isDarkGlass ? ColorHex(0xA3BE8C) : ColorHex(0x4C7A57);
        c.amber  = c.isDarkGlass ? ColorHex(0xEBCB8B) : ColorHex(0xB4782A);
        break;
    case OverlayColorScheme::Neon:
        c.accent = c.isDarkGlass ? ColorHex(0x00E5FF) : ColorHex(0x0088AA);
        c.purple = c.isDarkGlass ? ColorHex(0xFF4FD8) : ColorHex(0xC026D3);
        c.cyan   = c.isDarkGlass ? ColorHex(0xA3FF12) : ColorHex(0x4D7C0F);
        c.green  = c.isDarkGlass ? ColorHex(0x2EFF9A) : ColorHex(0x059669);
        c.amber  = c.isDarkGlass ? ColorHex(0xFFB800) : ColorHex(0xD97706);
        break;
    case OverlayColorScheme::Monochrome:
        c.accent = c.textPrimary;
        c.purple = c.textSecondary;
        c.cyan   = c.textSecondary;
        c.green  = c.textPrimary;
        c.amber  = c.textMuted;
        break;
    case OverlayColorScheme::Classic:
    default:
        break;
    }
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

void OverlayWindow::RenderPreviewAt(ID2D1RenderTarget* externalRt, float originX, float originY, float W, float H, bool forceHoverBar) {
    if (!externalRt || W <= 1.0f || H <= 1.0f) return;
    const uint8_t targetFontScale = std::clamp<uint8_t>(settings_.overlayFontScale, 85, 120);
    if (!fmtHeader_ || I18n::ActiveLangIndex() != activeFontLangIdx_ || targetFontScale != activeFontScale_) {
        CreateTextFormats();
    }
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

    const bool isExternalPreview = (externalRt != dcRt_.Get());
    const bool savedMouseInside = mouseInside_;
    const D2D1_RECT_F savedBtnRecord   = rcBtnRecord_;
    const D2D1_RECT_F savedBtnStyle    = rcBtnStyle_;
    const D2D1_RECT_F savedBtnSettings = rcBtnSettings_;
    const D2D1_RECT_F savedBtnLock     = rcBtnLock_;
    const D2D1_RECT_F savedBtnMain     = rcBtnMain_;
    const D2D1_RECT_F savedBtnClose    = rcBtnClose_;
    std::vector<D2D1_RECT_F> savedRemoveRects;
    if (isExternalPreview) {
        savedRemoveRects = rowRemoveRects_;
        mouseInside_ = forceHoverBar; // Never leak live hover state into Settings preview unless explicitly requested
    }

    OverlayColors oc = ResolveColors();

    rcBtnRecord_   = D2D1::RectF(0, 0, 0, 0);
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

    if (isExternalPreview) {
        mouseInside_    = savedMouseInside;
        rcBtnRecord_    = savedBtnRecord;
        rcBtnStyle_     = savedBtnStyle;
        rcBtnSettings_  = savedBtnSettings;
        rcBtnLock_      = savedBtnLock;
        rcBtnMain_      = savedBtnMain;
        rcBtnClose_     = savedBtnClose;
        rowRemoveRects_ = std::move(savedRemoveRects);
    }

    if (originX != 0.0f || originY != 0.0f) {
        externalRt->SetTransform(savedTransform);
    }
    if (isExternalPreview) {
        brush_ = savedBrush;
    }
}

void OverlayWindow::RenderCompactBarLayout(ID2D1RenderTarget* rt, float W, float H, const OverlayColors& oc) {
    const float cornerR = std::min(static_cast<float>(std::clamp<uint8_t>(settings_.overlayCornerRadius, 0, 14)), std::min(W, H) * 0.48f);
    D2D1_RECT_F rcShell = D2D1::RectF(0.5f, 0.5f, W - 0.5f, H - 0.5f);
    const bool showPinned = settings_.ovShowPinned && !items_.empty();
    const bool showHoverBar = (!clickThrough_ && mouseInside_);

    ComPtr<ID2D1RoundedRectangleGeometry> clipGeo;
    bool pushedClip = false;
    if (showHoverBar && cornerR > 0.5f && d2dFactory_ && SUCCEEDED(d2dFactory_->CreateRoundedRectangleGeometry(
            D2D1::RoundedRect(rcShell, cornerR, cornerR), clipGeo.GetAddressOf()))) {
        D2D1_LAYER_PARAMETERS lp = D2D1::LayerParameters(
            rcShell, clipGeo.Get(), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
            D2D1::IdentityMatrix(), 1.0f, nullptr, D2D1_LAYER_OPTIONS_NONE);
        rt->PushLayer(lp, nullptr);
        pushedClip = true;
    }

    brush_->SetColor(oc.bgShell);
    if (pushedClip) {
        rt->FillRectangle(rcShell, brush_.Get());
    } else {
        rt->FillRoundedRectangle(D2D1::RoundedRect(rcShell, cornerR, cornerR), brush_.Get());
    }

    float topY = 0.0f;
    if (showHoverBar) {
        // Non-overlapping slim hover toolbar strip along top edge (same zero-clutter strategy as MiniCard!)
        D2D1_COLOR_F barBg = oc.isDarkGlass ? ColorHex(0x090C12, 0.56f) : ColorHex(0x000000, 0.045f);
        brush_->SetColor(barBg);
        rt->FillRectangle(D2D1::RectF(0.0f, 0.0f, W, kMiniHoverBarH), brush_.Get());

        const float btnW = 22.0f;
        const float btnH = 18.0f;
        const float gap  = 3.0f;
        const float totalBtnsW = btnW * 5.0f + gap * 4.0f;
        const float bx0 = (W - totalBtnsW) * 0.5f;
        const float by0 = (kMiniHoverBarH - btnH) * 0.5f;
        const float midY = kMiniHoverBarH * 0.5f;

        rcBtnRecord_   = D2D1::RectF(bx0,                     by0, bx0 + btnW,                 by0 + btnH);
        rcBtnStyle_    = D2D1::RectF(bx0 + (btnW + gap),      by0, bx0 + btnW * 2.0f + gap,    by0 + btnH);
        rcBtnSettings_ = D2D1::RectF(bx0 + (btnW + gap) * 2,  by0, bx0 + btnW * 3.0f + gap*2,  by0 + btnH);
        rcBtnLock_     = D2D1::RectF(bx0 + (btnW + gap) * 3,  by0, bx0 + btnW * 4.0f + gap*3,  by0 + btnH);
        rcBtnClose_    = D2D1::RectF(bx0 + (btnW + gap) * 4,  by0, bx0 + btnW * 5.0f + gap*4,  by0 + btnH);

        auto drawHoverBtn = [&](int id, const D2D1_RECT_F& r) -> D2D1_COLOR_F {
            if (hoverBtn_ == id) {
                brush_->SetColor(id == 4 ? oc.redSoft : oc.bgHover);
                rt->FillRoundedRectangle(D2D1::RoundedRect(r, 4.0f, 4.0f), brush_.Get());
            }
            return (id == 4 && hoverBtn_ == 4) ? oc.red : oc.textSecondary;
        };

        {
            const bool recOn = (isRecording_ || isRecordingPaused_);
            float rcx = (rcBtnRecord_.left + rcBtnRecord_.right) * 0.5f;
            if (recOn || hoverBtn_ == 5) {
                brush_->SetColor(oc.redSoft);
                rt->FillRoundedRectangle(D2D1::RoundedRect(rcBtnRecord_, 4.0f, 4.0f), brush_.Get());
            }
            if (recOn) {
                UiDraw::DrawIconStopSquare(rt, brush_.Get(), rcx, midY, 3.2f, isRecordingPaused_ ? oc.amber : oc.red);
            } else {
                brush_->SetColor(hoverBtn_ == 5 ? oc.red : oc.textSecondary);
                rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(rcx, midY), 4.7f, 4.7f), brush_.Get(), 1.25f);
                brush_->SetColor(oc.red);
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rcx, midY), 2.2f, 2.2f), brush_.Get());
            }
        }
        UiDraw::DrawIconGlassStyle(rt, brush_.Get(), (rcBtnStyle_.left + rcBtnStyle_.right) * 0.5f, midY, 4.0f, drawHoverBtn(0, rcBtnStyle_));
        UiDraw::DrawIconSettings(rt, d2dFactory_, brush_.Get(), roundStroke_.Get(), (rcBtnSettings_.left + rcBtnSettings_.right) * 0.5f, midY, 4.6f, drawHoverBtn(1, rcBtnSettings_));
        UiDraw::DrawIconLock(rt, d2dFactory_, brush_.Get(), roundStroke_.Get(), (rcBtnLock_.left + rcBtnLock_.right) * 0.5f, midY, false, drawHoverBtn(2, rcBtnLock_));
        UiDraw::DrawIconClose(rt, brush_.Get(), roundStroke_.Get(), (rcBtnClose_.left + rcBtnClose_.right) * 0.5f, midY, 3.0f, drawHoverBtn(4, rcBtnClose_));

        UiDraw::DrawHairlineH(rt, brush_.Get(), 0.0f, W, kMiniHoverBarH, oc.borderInner);
        topY = kMiniHoverBarH;
    }

    const float barH = kCompactBarH;
    const float barBot = topY + barH;
    const float cy = topY + barH * 0.5f;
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
        UiDraw::DrawHairlineV(rt, brush_.Get(), sx, topY + 9.0f, barBot - 9.0f, oc.borderInner);
        x += sepW;
    };

    bool anyShown = false;

    if (sp.showCpu && fmtCaption_ && fmtNetVal_) {
        float segW = sp.cpuW * fit;
        float lblW = std::min(25.0f, segW * 0.40f);
        fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        DrawCrispText(rt, L"CPU", 3, fmtCaption_.Get(), D2D1::RectF(x, topY, x + lblW, barBot), oc.textMuted);
        std::wstring s = FormatPercent(sys_.totalCpuPercent, settings_.showDecimals);
        fmtNetVal_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtNetVal_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        DrawCrispText(rt, s.c_str(), static_cast<UINT32>(s.size()), fmtNetVal_.Get(),
                      D2D1::RectF(x + lblW, topY, x + segW, barBot), sys_.totalCpuPercent >= 85.0 ? oc.red : oc.accent);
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
        DrawCrispText(rt, memLbl, static_cast<UINT32>(std::wcslen(memLbl)), fmtCaption_.Get(), D2D1::RectF(x, topY, x + lblW, barBot), oc.textMuted);
        std::wstring s = FormatMemoryMetric(sys_.memUsagePercent, sys_.memUsedBytes, settings_.memDisplayMode, settings_.showDecimals);
        fmtNetVal_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtNetVal_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        DrawCrispText(rt, s.c_str(), static_cast<UINT32>(s.size()), fmtNetVal_.Get(),
                      D2D1::RectF(x + lblW, topY, x + segW, barBot), sys_.memUsagePercent >= 88.0 ? oc.red : oc.purple);
        x += segW;
        anyShown = true;
    }

    if (sp.showGpu && fmtCaption_ && fmtNetVal_) {
        if (anyShown) drawSep();
        float segW = sp.gpuW * fit;
        float lblW = std::min(25.0f, segW * 0.40f);
        fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        DrawCrispText(rt, L"GPU", 3, fmtCaption_.Get(), D2D1::RectF(x, topY, x + lblW, barBot), oc.textMuted);
        std::wstring s = sys_.gpuAvailable ? FormatPercent(sys_.gpuUsagePercent, settings_.showDecimals) : L"-";
        fmtNetVal_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtNetVal_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        DrawCrispText(rt, s.c_str(), static_cast<UINT32>(s.size()), fmtNetVal_.Get(),
                      D2D1::RectF(x + lblW, topY, x + segW, barBot), sys_.gpuUsagePercent >= 85.0 ? oc.red : oc.cyan);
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
                      D2D1::RectF(x + textOff, topY, x + halfW - 1.0f, barBot), oc.textPrimary);
        x += halfW;
        UiDraw::DrawIconArrowVertical(rt, brush_.Get(), roundStroke_.Get(), x + arrowOff, cy, 4.0f, false, oc.amber);
        std::wstring up = FormatCompactRate(sys_.netSendBytesPerSec, settings_.netUnitMode);
        DrawCrispText(rt, up.c_str(), static_cast<UINT32>(up.size()), fmtNetVal_.Get(),
                      D2D1::RectF(x + textOff, topY, x + halfW, barBot), oc.textPrimary);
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
        DrawCrispText(rt, dLbl, static_cast<UINT32>(std::wcslen(dLbl)), fmtCaption_.Get(), D2D1::RectF(x, topY, x + lblW, barBot), oc.textMuted);
        std::wstring d = FormatCompactRate(sys_.diskReadBytesPerSec + sys_.diskWriteBytesPerSec, NetUnitMode::AutoBytes);
        fmtNetVal_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtNetVal_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        DrawCrispText(rt, d.c_str(), static_cast<UINT32>(d.size()), fmtNetVal_.Get(),
                      D2D1::RectF(x + lblW, topY, x + segW, barBot), oc.green);
        x += segW;
    }

    if (showPinned) {
        UiDraw::DrawHairlineH(rt, brush_.Get(), 10.0f, W - 10.0f, barBot, oc.borderInner);
        int visCount = std::min<int>(static_cast<int>(items_.size()) - scrollOffset_, 5);
        rowRemoveRects_.assign(items_.size(), D2D1::RectF(0, 0, 0, 0));
        float y = barBot + 3.0f;
        for (int v = 0; v < visCount; ++v) {
            size_t idx = static_cast<size_t>(scrollOffset_ + v);
            const auto& item = items_[idx];
            float my = y + 14.0f;

            const bool isItemRec = (isRecording_ || isRecordingPaused_) && recordedGroupKeys_.contains(item.groupKey);
            float iconLeft = 10.0f;
            if (isItemRec) {
                D2D1_COLOR_F rcCol = isRecordingPaused_ ? oc.amber : oc.red;
                D2D1_COLOR_F halo = rcCol; halo.a = 0.28f;
                brush_->SetColor(halo);
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(11.5f, my), 3.9f, 3.9f), brush_.Get());
                brush_->SetColor(rcCol);
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(11.5f, my), 2.3f, 2.3f), brush_.Get());
                iconLeft = 18.5f;
            }

            D2D1_RECT_F rcIcon = D2D1::RectF(iconLeft, my - 7.5f, iconLeft + 15.0f, my + 7.5f);
            ID2D1Bitmap* bmp = iconCache_.GetOrLoadIcon(rt, item.iconExePath, 20);
            if (bmp) {
                rt->DrawBitmap(bmp, rcIcon, item.isRunning ? 1.0f : 0.45f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            }
            const float rightPad = (clickThrough_ || !mouseInside_) ? 10.0f : 24.0f;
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
                              fmtRowName_.Get(), D2D1::RectF(iconLeft + 20.0f, y, cpuLeft - 4.0f, y + 28.0f),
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
                              fmtRowMetric_.Get(), D2D1::RectF(memLeft, y, memRight, y + 28.0f),
                              item.isRunning ? oc.textSecondary : oc.textMuted);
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
            float listTop = barBot + 5.0f;
            float listBot = H - 5.0f;
            float trackH  = std::max(12.0f, listBot - listTop);
            float thumbH  = std::max(12.0f, trackH * (5.0f / static_cast<float>(items_.size())));
            int maxScr    = std::max(1, static_cast<int>(items_.size()) - 5);
            float thumbY  = listTop + (static_cast<float>(scrollOffset_) / static_cast<float>(maxScr)) * (trackH - thumbH);
            brush_->SetColor(oc.borderOuter);
            rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(W - 4.2f, thumbY, W - 1.8f, thumbY + thumbH), 1.2f, 1.2f), brush_.Get());
        }
    }

    if (pushedClip) rt->PopLayer();

    if (settings_.overlayShowBorder) {
        brush_->SetColor(oc.borderOuter);
        rt->DrawRoundedRectangle(D2D1::RoundedRect(rcShell, cornerR, cornerR), brush_.Get(), 1.0f);
    }
}

void OverlayWindow::RenderMiniCardLayout(ID2D1RenderTarget* rt, float W, float H, const OverlayColors& oc) {
    // Ultra-compact horizontal split color-tile strip (~194x42 DIP), inspired by TrafficMonitor
    // with modern rounded glass corners, crisp live fill bars, and zero permanent header clutter.
    const float cornerR = std::min(static_cast<float>(std::clamp<uint8_t>(settings_.overlayCornerRadius, 0, 14)), std::min(W, H) * 0.48f);
    D2D1_RECT_F rcShell = D2D1::RectF(0.5f, 0.5f, W - 0.5f, H - 0.5f);
    const bool showPinned = settings_.ovShowPinned && !items_.empty();
    const bool showMiniBar = (!clickThrough_ && mouseInside_);
    const float op = std::clamp(static_cast<float>(settings_.overlayOpacity) / 100.0f, 0.35f, 1.0f);

    // Clip all interior color blocks cleanly to the outer rounded rectangle
    ComPtr<ID2D1RoundedRectangleGeometry> clipGeo;
    bool pushedClip = false;
    if (cornerR > 0.5f && d2dFactory_ && SUCCEEDED(d2dFactory_->CreateRoundedRectangleGeometry(
            D2D1::RoundedRect(rcShell, cornerR, cornerR), clipGeo.GetAddressOf()))) {
        D2D1_LAYER_PARAMETERS lp = D2D1::LayerParameters(
            rcShell, clipGeo.Get(), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
            D2D1::IdentityMatrix(), 1.0f, nullptr, D2D1_LAYER_OPTIONS_NONE);
        rt->PushLayer(lp, nullptr);
        pushedClip = true;
    }

    // Base glass backdrop (deep slate for dark styles, crisp porcelain for light styles, or custom bg)
    D2D1_COLOR_F baseBg = oc.bgShell;
    if (!settings_.overlayUseCustomBg) {
        if (settings_.overlayStyle == OverlayStyle::DarkTranslucent) {
            baseBg = ColorHex(0x232B36, std::clamp(op + 0.14f, 0.55f, 0.96f));
        } else if (settings_.overlayStyle == OverlayStyle::UltraClearDark) {
            baseBg = ColorHex(0x161D26, std::clamp(op * 0.80f, 0.48f, 0.86f));
        }
    }
    brush_->SetColor(baseBg);
    rt->FillRectangle(rcShell, brush_.Get());

    float topY = 0.0f;
    if (showMiniBar) {
        // Non-overlapping slim hover toolbar strip along top edge
        D2D1_COLOR_F barBg = oc.isDarkGlass ? ColorHex(0x090C12, 0.72f) : ColorHex(0x000000, 0.04f);
        brush_->SetColor(barBg);
        rt->FillRectangle(D2D1::RectF(0.0f, 0.0f, W, kMiniHoverBarH), brush_.Get());

        const float btnW = 22.0f;
        const float btnH = 18.0f;
        const float gap  = 3.0f;
        const float totalBtnsW = btnW * 5.0f + gap * 4.0f;
        const float bx0 = (W - totalBtnsW) * 0.5f;
        const float by0 = (kMiniHoverBarH - btnH) * 0.5f;
        const float midY = kMiniHoverBarH * 0.5f;

        rcBtnRecord_   = D2D1::RectF(bx0,                     by0, bx0 + btnW,                 by0 + btnH);
        rcBtnStyle_    = D2D1::RectF(bx0 + (btnW + gap),      by0, bx0 + btnW * 2.0f + gap,    by0 + btnH);
        rcBtnSettings_ = D2D1::RectF(bx0 + (btnW + gap) * 2,  by0, bx0 + btnW * 3.0f + gap*2,  by0 + btnH);
        rcBtnLock_     = D2D1::RectF(bx0 + (btnW + gap) * 3,  by0, bx0 + btnW * 4.0f + gap*3,  by0 + btnH);
        rcBtnClose_    = D2D1::RectF(bx0 + (btnW + gap) * 4,  by0, bx0 + btnW * 5.0f + gap*4,  by0 + btnH);

        auto drawHoverBtn = [&](int id, const D2D1_RECT_F& r) -> D2D1_COLOR_F {
            if (hoverBtn_ == id) {
                brush_->SetColor(id == 4 ? oc.redSoft : oc.bgHover);
                rt->FillRoundedRectangle(D2D1::RoundedRect(r, 4.0f, 4.0f), brush_.Get());
            }
            return (id == 4 && hoverBtn_ == 4) ? oc.red : oc.textSecondary;
        };

        // Record / Stop icon button in MiniCard hover toolbar
        {
            const bool recOn = (isRecording_ || isRecordingPaused_);
            float rcx = (rcBtnRecord_.left + rcBtnRecord_.right) * 0.5f;
            if (recOn || hoverBtn_ == 5) {
                brush_->SetColor(oc.redSoft);
                rt->FillRoundedRectangle(D2D1::RoundedRect(rcBtnRecord_, 4.0f, 4.0f), brush_.Get());
            }
            if (recOn) {
                UiDraw::DrawIconStopSquare(rt, brush_.Get(), rcx, midY, 3.2f, isRecordingPaused_ ? oc.amber : oc.red);
            } else {
                brush_->SetColor(hoverBtn_ == 5 ? oc.red : oc.textSecondary);
                rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(rcx, midY), 4.7f, 4.7f), brush_.Get(), 1.25f);
                brush_->SetColor(oc.red);
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rcx, midY), 2.2f, 2.2f), brush_.Get());
            }
        }
        UiDraw::DrawIconGlassStyle(rt, brush_.Get(), (rcBtnStyle_.left + rcBtnStyle_.right) * 0.5f, midY, 4.0f, drawHoverBtn(0, rcBtnStyle_));
        UiDraw::DrawIconSettings(rt, d2dFactory_, brush_.Get(), roundStroke_.Get(), (rcBtnSettings_.left + rcBtnSettings_.right) * 0.5f, midY, 4.6f, drawHoverBtn(1, rcBtnSettings_));
        UiDraw::DrawIconLock(rt, d2dFactory_, brush_.Get(), roundStroke_.Get(), (rcBtnLock_.left + rcBtnLock_.right) * 0.5f, midY, false, drawHoverBtn(2, rcBtnLock_));
        UiDraw::DrawIconClose(rt, brush_.Get(), roundStroke_.Get(), (rcBtnClose_.left + rcBtnClose_.right) * 0.5f, midY, 3.0f, drawHoverBtn(4, rcBtnClose_));

        brush_->SetColor(oc.borderInner);
        rt->DrawLine(D2D1::Point2F(0.0f, kMiniHoverBarH), D2D1::Point2F(W, kMiniHoverBarH), brush_.Get(), 1.0f);
        topY = kMiniHoverBarH;
    }

    const MiniTileSpec sp = BuildMiniTileSpec(settings_, showPinned, settings_.overlayWidthScale);
    const float rawSum = std::max(1.0f, sp.netW + sp.diskW + sp.cpuW + sp.memW + sp.gpuW);
    const float kX = W / rawSum; // Scale segments cleanly to exact W (handles pinned minFloor!)
    const float botY = topY + kMiniTileH;
    float x = 0.0f;

    // 1. Left Speed Zone: Net (2 stacked lines: Upload top, Download bottom)
    if (sp.showNet) {
        const float segW = sp.netW * kX;
        const float padL = (segW < 84.0f) ? 6.0f : 8.0f;
        const float padR = (segW < 84.0f) ? 6.0f : 8.0f;
        const float rowH = kMiniTileH * 0.5f;

        auto drawSpeedLine = [&](float ly, bool isDown, double rate) {
            float cy = ly + rowH * 0.5f;
            UiDraw::DrawIconArrowVertical(rt, brush_.Get(), roundStroke_.Get(),
                                          x + padL + 3.5f, cy, 3.8f, isDown, isDown ? oc.green : oc.amber);
            IDWriteTextFormat* vf = (segW < 86.0f) ? fmtCaption_.Get() : fmtNetVal_.Get();
            if (vf) {
                vf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                vf->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                std::wstring s = FormatCompactRate(rate, settings_.netUnitMode);
                DrawCrispText(rt, s.c_str(), static_cast<UINT32>(s.size()), vf,
                              D2D1::RectF(x + padL + 10.0f, ly, x + segW - padR, ly + rowH),
                              rate >= 1024.0 ? oc.textPrimary : oc.textSecondary);
            }
        };
        drawSpeedLine(topY + 1.0f, false, sys_.netSendBytesPerSec);
        drawSpeedLine(topY + rowH - 1.0f, true, sys_.netRecvBytesPerSec);
        x += segW;
    }

    // 2. Optional Disk Speed Zone (2 stacked lines: Read top, Write bottom)
    if (sp.showDisk) {
        if (x > 0.5f) {
            brush_->SetColor(oc.borderInner);
            rt->DrawLine(D2D1::Point2F(x, topY + 6.0f), D2D1::Point2F(x, botY - 6.0f), brush_.Get(), 1.0f);
        }
        const float segW = sp.diskW * kX;
        const float pad = (segW < 76.0f) ? 5.0f : 7.0f;
        const float rowH = kMiniTileH * 0.5f;

        auto drawDiskLine = [&](float ly, const wchar_t* tag, double rate, const D2D1_COLOR_F& tagCol) {
            if (fmtCaption_) {
                fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                DrawCrispText(rt, tag, static_cast<UINT32>(std::wcslen(tag)), fmtCaption_.Get(),
                              D2D1::RectF(x + pad, ly, x + pad + 16.0f, ly + rowH), tagCol);
            }
            IDWriteTextFormat* vf = (segW < 80.0f) ? fmtCaption_.Get() : fmtNetVal_.Get();
            if (vf) {
                vf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                vf->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                std::wstring s = FormatCompactRate(rate, NetUnitMode::AutoBytes);
                DrawCrispText(rt, s.c_str(), static_cast<UINT32>(s.size()), vf,
                              D2D1::RectF(x + pad + 14.0f, ly, x + segW - pad, ly + rowH),
                              rate >= 1024.0 ? oc.textPrimary : oc.textSecondary);
            }
        };
        drawDiskLine(topY + 1.0f, I18n::Tr(I18n::S::OvReadShort), sys_.diskReadBytesPerSec, oc.green);
        drawDiskLine(topY + rowH - 1.0f, I18n::Tr(I18n::S::OvWriteShort), sys_.diskWriteBytesPerSec, oc.cyan);
        x += segW;
    }

    // 3. Right Color-Coded Vertical Metric Tiles (CPU / Memory / GPU)
    const bool lightTileMode = !oc.isDarkGlass;
    const float tileAlpha = (settings_.overlayStyle == OverlayStyle::UltraClearDark)
        ? std::clamp(op * 0.78f, 0.50f, 0.86f)
        : std::clamp(op + 0.18f, 0.72f, 0.98f);

    auto drawColorTile = [&](float segW, const wchar_t* label, const std::wstring& valStr,
                             double pct, bool isHot,
                             uint32_t darkHex, uint32_t lightBgHex, uint32_t lightTextHex) {
        D2D1_RECT_F rcT = D2D1::RectF(x, topY, x + segW, botY);
        if (lightTileMode) {
            D2D1_COLOR_F bg = ColorHex(isHot ? 0xFEE2E2 : lightBgHex, std::clamp(op + 0.22f, 0.82f, 0.98f));
            brush_->SetColor(bg);
            rt->FillRectangle(rcT, brush_.Get());

            // Crisp flush bottom live progress bar (never slices horizontally across the digits)
            float ratio = std::clamp(static_cast<float>(pct / 100.0), 0.04f, 1.0f);
            float trackW = std::max(8.0f, segW - 10.0f);
            brush_->SetColor(ColorHex(isHot ? 0xEF4444 : lightTextHex, 0.16f));
            rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcT.left + 5.0f, botY - 4.0f, rcT.right - 5.0f, botY - 1.5f), 1.25f, 1.25f), brush_.Get());
            brush_->SetColor(ColorHex(isHot ? 0xDC2626 : lightTextHex, 0.86f));
            rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcT.left + 5.0f, botY - 4.0f, rcT.left + 5.0f + trackW * ratio, botY - 1.5f), 1.25f, 1.25f), brush_.Get());

            brush_->SetColor(ColorHex(0x000000, 0.07f));
            rt->DrawLine(D2D1::Point2F(x, topY), D2D1::Point2F(x, botY), brush_.Get(), 1.0f);
        } else {
            D2D1_COLOR_F bg = ColorHex(isHot ? 0xC9363F : darkHex, tileAlpha);
            brush_->SetColor(bg);
            rt->FillRectangle(rcT, brush_.Get());

            // Crisp flush bottom live progress bar inside the color tile
            float ratio = std::clamp(static_cast<float>(pct / 100.0), 0.04f, 1.0f);
            float trackW = std::max(8.0f, segW - 10.0f);
            brush_->SetColor(ColorHex(0x000000, 0.20f));
            rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcT.left + 5.0f, botY - 4.0f, rcT.right - 5.0f, botY - 1.5f), 1.25f, 1.25f), brush_.Get());
            brush_->SetColor(ColorHex(0xFFFFFF, 0.86f));
            rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcT.left + 5.0f, botY - 4.0f, rcT.left + 5.0f + trackW * ratio, botY - 1.5f), 1.25f, 1.25f), brush_.Get());

            // Crisp subtle divider between adjacent color blocks
            brush_->SetColor(ColorHex(0x000000, 0.16f));
            rt->DrawLine(D2D1::Point2F(x, topY), D2D1::Point2F(x, botY), brush_.Get(), 1.0f);
        }

        D2D1_COLOR_F lblCol = lightTileMode
            ? ColorHex(isHot ? 0x991B1B : lightTextHex, 0.84f)
            : ColorHex(0xFFFFFF, 0.88f);
        D2D1_COLOR_F valCol = lightTileMode
            ? ColorHex(isHot ? 0xB91C1C : lightTextHex, 1.0f)
            : ColorHex(0xFFFFFF, 1.0f);

        if (fmtCaption_) {
            fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            DrawCrispText(rt, label, static_cast<UINT32>(std::wcslen(label)), fmtCaption_.Get(),
                          D2D1::RectF(x + 2.0f, topY + 2.0f, x + segW - 2.0f, topY + 18.0f), lblCol);
        }
        IDWriteTextFormat* vf = (valStr.size() >= 6 || segW < 48.0f) ? fmtCaption_.Get() : fmtNetVal_.Get();
        if (vf) {
            vf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            vf->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            DrawCrispText(rt, valStr.c_str(), static_cast<UINT32>(valStr.size()), vf,
                          D2D1::RectF(x + 2.0f, topY + 17.0f, x + segW - 2.0f, botY - 5.0f), valCol);
        }
        x += segW;
    };

    uint32_t cpuDark = 0x2E8ED6, cpuLightBg = 0xE0F2FE, cpuLightTxt = 0x0369A1;
    uint32_t memDark = 0x6AA82E, memLightBg = 0xDCFCE7, memLightTxt = 0x15803D;
    uint32_t gpuDark = 0x6C5CE7, gpuLightBg = 0xEDE9FE, gpuLightTxt = 0x5B21B6;
    if (settings_.overlayColorScheme == OverlayColorScheme::Nordic) {
        cpuDark = 0x4C7796; cpuLightBg = 0xE3EEF5; cpuLightTxt = 0x2D526B;
        memDark = 0x5A8567; memLightBg = 0xE4F0E8; memLightTxt = 0x2E583B;
        gpuDark = 0x7A627C; gpuLightBg = 0xEFEAF0; gpuLightTxt = 0x563F58;
    } else if (settings_.overlayColorScheme == OverlayColorScheme::Neon) {
        cpuDark = 0x0099C6; cpuLightBg = 0xCFFAFE; cpuLightTxt = 0x0E7490;
        memDark = 0xB8249A; memLightBg = 0xFAE8FF; memLightTxt = 0xA21CAF;
        gpuDark = 0x529900; gpuLightBg = 0xECFCCB; gpuLightTxt = 0x4D7C0F;
    } else if (settings_.overlayColorScheme == OverlayColorScheme::Monochrome) {
        cpuDark = 0x3A414E; cpuLightBg = 0xECEEF2; cpuLightTxt = 0x1F2937;
        memDark = 0x2F3642; memLightBg = 0xE2E5EC; memLightTxt = 0x111827;
        gpuDark = 0x454D5C; gpuLightBg = 0xF1F3F6; gpuLightTxt = 0x374151;
    }

    if (sp.showCpu) {
        std::wstring s = FormatPercent(sys_.totalCpuPercent, settings_.showDecimals);
        drawColorTile(sp.cpuW * kX, L"CPU", s, sys_.totalCpuPercent, sys_.totalCpuPercent >= 85.0,
                      cpuDark, cpuLightBg, cpuLightTxt);
    }
    if (sp.showMem) {
        std::wstring s = FormatMemoryMetric(sys_.memUsagePercent, sys_.memUsedBytes, settings_.memDisplayMode, settings_.showDecimals);
        drawColorTile(sp.memW * kX, I18n::Tr(I18n::S::OvMemShort), s, sys_.memUsagePercent, sys_.memUsagePercent >= 88.0,
                      memDark, memLightBg, memLightTxt);
    }
    if (sp.showGpu) {
        std::wstring s = sys_.gpuAvailable ? FormatPercent(sys_.gpuUsagePercent, settings_.showDecimals) : L"-";
        drawColorTile(sp.gpuW * kX, L"GPU", s, sys_.gpuAvailable ? sys_.gpuUsagePercent : 0.0, sys_.gpuUsagePercent >= 85.0,
                      gpuDark, gpuLightBg, gpuLightTxt);
    }

    // 4. Optional Compact Pinned Rows tucked cleanly beneath the color strip
    if (showPinned) {
        float y = botY;
        brush_->SetColor(oc.borderInner);
        rt->DrawLine(D2D1::Point2F(0.0f, y), D2D1::Point2F(W, y), brush_.Get(), 1.0f);
        y += 3.0f;

        const float padX = 8.0f;
        int visCount = std::min<int>(static_cast<int>(items_.size()) - scrollOffset_, 5);
        rowRemoveRects_.assign(items_.size(), D2D1::RectF(0, 0, 0, 0));

        const bool showRowCpu = (W >= 200.0f);
        const float memColW = 54.0f;
        const float cpuColW = showRowCpu ? 38.0f : 0.0f;

        for (int v = 0; v < visCount; ++v) {
            size_t idx = static_cast<size_t>(scrollOffset_ + v);
            const auto& item = items_[idx];
            const bool isRowHover = (!clickThrough_ && hoverRemoveRow_ == static_cast<int>(idx));
            float midY = y + 11.0f;

            if (isRowHover) {
                brush_->SetColor(oc.bgHover);
                rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(4.0f, y + 1.0f, W - 4.0f, y + 21.0f), 4.0f, 4.0f), brush_.Get());
            }

            const bool isItemRec = (isRecording_ || isRecordingPaused_) && recordedGroupKeys_.contains(item.groupKey);
            float iconLeft = padX;
            if (isItemRec) {
                D2D1_COLOR_F rcCol = isRecordingPaused_ ? oc.amber : oc.red;
                D2D1_COLOR_F halo = rcCol; halo.a = 0.28f;
                brush_->SetColor(halo);
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(padX + 2.2f, midY), 3.6f, 3.6f), brush_.Get());
                brush_->SetColor(rcCol);
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(padX + 2.2f, midY), 2.1f, 2.1f), brush_.Get());
                iconLeft = padX + 8.5f;
            }

            D2D1_RECT_F rcIcon = D2D1::RectF(iconLeft, midY - 6.5f, iconLeft + 13.0f, midY + 6.5f);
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
            const float cpuRight = memLeft - 3.0f;
            const float cpuLeft  = showRowCpu ? (cpuRight - cpuColW) : memLeft;
            const float nameRight = (showRowCpu ? cpuLeft : memLeft) - 4.0f;

            if (fmtCaption_ && nameRight > iconLeft + 20.0f) {
                fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                DrawCrispText(rt, item.displayName.c_str(), static_cast<UINT32>(item.displayName.size()),
                              fmtCaption_.Get(), D2D1::RectF(iconLeft + 17.0f, y, nameRight, y + 22.0f),
                              item.isRunning ? oc.textPrimary : oc.textMuted);
            }
            if (fmtCaption_) {
                fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                if (showRowCpu) {
                    std::wstring cs = item.isRunning ? FormatPercent(item.cpuPercent, settings_.showDecimals) : L"-";
                    DrawCrispText(rt, cs.c_str(), static_cast<UINT32>(cs.size()), fmtCaption_.Get(),
                                  D2D1::RectF(cpuLeft, y, cpuRight, y + 22.0f),
                                  item.cpuPercent >= 35.0 ? oc.red : oc.textSecondary);
                }
                std::wstring ms = item.isRunning ? FormatBytesMemory(item.privateWorkingSet) : L"0 KB";
                DrawCrispText(rt, ms.c_str(), static_cast<UINT32>(ms.size()), fmtCaption_.Get(),
                              D2D1::RectF(memLeft, y, memRight, y + 22.0f),
                              item.isRunning ? oc.textSecondary : oc.textMuted);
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
            y += 22.0f;
        }
        if (static_cast<int>(items_.size()) > 5) {
            float listTop = botY + 4.0f;
            float listBot = H - 4.0f;
            float trackH  = std::max(12.0f, listBot - listTop);
            float thumbH  = std::max(12.0f, trackH * (5.0f / static_cast<float>(items_.size())));
            int maxScr    = std::max(1, static_cast<int>(items_.size()) - 5);
            float thumbY  = listTop + (static_cast<float>(scrollOffset_) / static_cast<float>(maxScr)) * (trackH - thumbH);
            brush_->SetColor(oc.borderOuter);
            rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(W - 4.0f, thumbY, W - 1.8f, thumbY + thumbH), 1.1f, 1.1f), brush_.Get());
        }
    }

    // Whisper-subtle lock indicator dot (zero text clutter!)
    if (clickThrough_) {
        D2D1_COLOR_F dotCol = oc.amber;
        dotCol.a = 0.85f;
        brush_->SetColor(dotCol);
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(5.5f, topY + 5.5f), 2.0f, 2.0f), brush_.Get());
    }

    if (pushedClip) rt->PopLayer();

    if (settings_.overlayShowBorder) {
        brush_->SetColor(oc.borderOuter);
        rt->DrawRoundedRectangle(D2D1::RoundedRect(rcShell, cornerR, cornerR), brush_.Get(), 1.0f);
    }
}

void OverlayWindow::RenderCardLayout(ID2D1RenderTarget* rt, float W, float H, const OverlayColors& oc) {
    // Redesigned Compact Bento HUD Card (~236x68 DIP locked, ~50% smaller than legacy card)
    const float cornerR = std::min(static_cast<float>(std::clamp<uint8_t>(settings_.overlayCornerRadius, 0, 14)), std::min(W, H) * 0.48f);
    D2D1_RECT_F rcShell = D2D1::RectF(0.5f, 0.5f, W - 0.5f, H - 0.5f);
    brush_->SetColor(oc.bgShell);
    rt->FillRoundedRectangle(D2D1::RoundedRect(rcShell, cornerR, cornerR), brush_.Get());

    const bool showHeader = !clickThrough_ && (!settings_.overlayAutoHideHeader || mouseInside_);
    const bool tightW = (W < 216.0f);
    const float padX = tightW ? 6.0f : 8.0f;
    float curY = 7.0f;

    // 1. Optional Ultra-Slim Micro Header (NEVER shown when click-through is locked!)
    if (showHeader) {
        const float midH = kHeaderHeightDip * 0.5f + 1.0f;
        const float dotX = 11.0f;
        brush_->SetColor(oc.green);
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(dotX, midH), 2.2f, 2.2f), brush_.Get());

        const float btnW = tightW ? 16.0f : 18.0f;
        const float btnH = 17.0f;
        const float btnGap = 1.5f;
        const float btnY = midH - btnH * 0.5f;
        rcBtnClose_    = D2D1::RectF(W - padX - btnW, btnY, W - padX, btnY + btnH);
        rcBtnMain_     = D2D1::RectF(rcBtnClose_.left - btnGap - btnW, btnY, rcBtnClose_.left - btnGap, btnY + btnH);
        rcBtnLock_     = D2D1::RectF(rcBtnMain_.left - btnGap - btnW, btnY, rcBtnMain_.left - btnGap, btnY + btnH);
        rcBtnSettings_ = D2D1::RectF(rcBtnLock_.left - btnGap - btnW, btnY, rcBtnLock_.left - btnGap, btnY + btnH);
        rcBtnStyle_    = D2D1::RectF(rcBtnSettings_.left - btnGap - btnW, btnY, rcBtnSettings_.left - btnGap, btnY + btnH);
        rcBtnRecord_   = D2D1::RectF(rcBtnStyle_.left - btnGap - btnW, btnY, rcBtnStyle_.left - btnGap, btnY + btnH);
        float titleRight = rcBtnRecord_.left - 3.0f;

        float iconAlpha = mouseInside_ ? 0.98f : 0.62f;
        auto btnCol = [&](int id, const D2D1_RECT_F& r) -> D2D1_COLOR_F {
            if (hoverBtn_ == id) {
                brush_->SetColor(id == 4 ? oc.redSoft : oc.bgHover);
                rt->FillRoundedRectangle(D2D1::RoundedRect(r, 3.5f, 3.5f), brush_.Get());
            }
            D2D1_COLOR_F c = (id == 4 && hoverBtn_ == 4) ? oc.red : oc.textSecondary;
            c.a *= iconAlpha;
            return c;
        };

        // Record / Stop button in StandardCard header
        {
            const bool recOn = (isRecording_ || isRecordingPaused_);
            float rcx = (rcBtnRecord_.left + rcBtnRecord_.right) * 0.5f;
            if (recOn || hoverBtn_ == 5) {
                brush_->SetColor(oc.redSoft);
                rt->FillRoundedRectangle(D2D1::RoundedRect(rcBtnRecord_, 3.5f, 3.5f), brush_.Get());
            }
            if (recOn) {
                UiDraw::DrawIconStopSquare(rt, brush_.Get(), rcx, midH, 3.0f, isRecordingPaused_ ? oc.amber : oc.red);
            } else {
                D2D1_COLOR_F ringCol = oc.textSecondary; ringCol.a *= iconAlpha;
                brush_->SetColor(hoverBtn_ == 5 ? oc.red : ringCol);
                rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(rcx, midH), 4.4f, 4.4f), brush_.Get(), 1.2f);
                D2D1_COLOR_F dotCol = oc.red; dotCol.a *= (hoverBtn_ == 5 ? 1.0f : std::max(0.75f, iconAlpha));
                brush_->SetColor(dotCol);
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rcx, midH), 2.0f, 2.0f), brush_.Get());
            }
        }
        UiDraw::DrawIconGlassStyle(rt, brush_.Get(), (rcBtnStyle_.left + rcBtnStyle_.right) * 0.5f, midH, 3.9f, btnCol(0, rcBtnStyle_));
        UiDraw::DrawIconSettings(rt, d2dFactory_, brush_.Get(), roundStroke_.Get(), (rcBtnSettings_.left + rcBtnSettings_.right) * 0.5f, midH, 4.5f, btnCol(1, rcBtnSettings_));
        UiDraw::DrawIconLock(rt, d2dFactory_, brush_.Get(), roundStroke_.Get(), (rcBtnLock_.left + rcBtnLock_.right) * 0.5f, midH, false, btnCol(2, rcBtnLock_));
        UiDraw::DrawIconOverlayPip(rt, brush_.Get(), (rcBtnMain_.left + rcBtnMain_.right) * 0.5f, midH, 4.4f, 3.4f, btnCol(3, rcBtnMain_));
        UiDraw::DrawIconClose(rt, brush_.Get(), roundStroke_.Get(), (rcBtnClose_.left + rcBtnClose_.right) * 0.5f, midH, 2.9f, btnCol(4, rcBtnClose_));

        if (fmtCaption_ && titleRight > dotX + 24.0f) {
            fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            const wchar_t* title = titleRight - dotX < 6.5f + fmtCaption_->GetFontSize() * 5.8f ? L"WM" : L"WinMonitor";
            DrawCrispText(rt, title, static_cast<UINT32>(std::wcslen(title)), fmtCaption_.Get(),
                          D2D1::RectF(dotX + 6.5f, 1.0f, titleRight, kHeaderHeightDip + 1.0f), oc.textMuted);
        }
        curY = kHeaderHeightDip + 4.0f;
    }

    // 2. Bento Row 1: Tinted Micro-Tiles for CPU / Memory / GPU (all side-by-side!)
    const bool showCpu = settings_.ovShowCpu ||
        (!settings_.ovShowMem && !settings_.ovShowGpu && !settings_.ovShowNet && !settings_.ovShowDisk);
    const bool showMem = settings_.ovShowMem;
    const bool showGpu = settings_.ovShowGpu;
    const int gaugeCount = (showCpu ? 1 : 0) + (showMem ? 1 : 0) + (showGpu ? 1 : 0);

    bool hasAbove = false;
    if (gaugeCount > 0) {
        const float tileGap = 4.0f;
        const float availW = W - padX * 2.0f;
        const float tileW = (availW - tileGap * static_cast<float>(gaugeCount - 1)) / static_cast<float>(gaugeCount);
        const bool stackedTile = (tileW < 92.0f);

        int idx = 0;
        auto drawBentoTile = [&](MetricKind kind, const wchar_t* label, const std::wstring& valStr, double pct,
                                 bool isHot, const D2D1_COLOR_F& accentCol) {
            float tx0 = padX + static_cast<float>(idx) * (tileW + tileGap);
            D2D1_RECT_F rcT = D2D1::RectF(tx0, curY, tx0 + tileW, curY + kGaugeRowH);

            // Subtle semantic tinted glass tile
            D2D1_COLOR_F tintBg = isHot ? oc.redSoft : accentCol;
            tintBg.a = oc.isDarkGlass ? (isHot ? 0.20f : 0.10f) : (isHot ? 0.12f : 0.068f);
            brush_->SetColor(tintBg);
            rt->FillRoundedRectangle(D2D1::RoundedRect(rcT, 6.5f, 6.5f), brush_.Get());

            D2D1_COLOR_F tintBrd = isHot ? oc.red : accentCol;
            tintBrd.a = oc.isDarkGlass ? 0.18f : 0.15f;
            brush_->SetColor(tintBrd);
            rt->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rcT), 6.5f, 6.5f), brush_.Get(), 1.0f);

            const float inPad = (tileW < 88.0f) ? 5.0f : 7.0f;
            if (stackedTile) {
                if (fmtCaption_) {
                    fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                    fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                    DrawCrispText(rt, label, static_cast<UINT32>(std::wcslen(label)), fmtCaption_.Get(),
                                  D2D1::RectF(tx0 + 2.0f, curY + 2.0f, tx0 + tileW - 2.0f, curY + 14.0f), oc.textMuted);
                }
                IDWriteTextFormat* vf = (valStr.size() >= 6) ? fmtCaption_.Get() : fmtNetVal_.Get();
                if (vf) {
                    vf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                    vf->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                    DrawCrispText(rt, valStr.c_str(), static_cast<UINT32>(valStr.size()), vf,
                                  D2D1::RectF(tx0 + 2.0f, curY + 13.0f, tx0 + tileW - 2.0f, curY + kGaugeRowH - 6.0f),
                                  isHot ? oc.red : oc.textPrimary);
                }
            } else {
                const bool showIcon = tileW >= (I18n::ActiveLangIndex() == 0 ? 110.0f : 122.0f) &&
                                      settings_.overlayFontScale <= 100 && settings_.memDisplayMode == MemDisplayMode::Percent;
                const float labelX = tx0 + inPad + (showIcon ? 19.0f : 0.0f);
                if (showIcon) {
                    UiDraw::DrawMetricIcon(rt, brush_.Get(), roundStroke_.Get(), kind,
                                           tx0 + inPad + 7, curY + kGaugeRowH * 0.5f - 3, isHot ? oc.red : accentCol);
                }
                if (fmtCaption_) {
                    fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                    fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                    DrawCrispText(rt, label, static_cast<UINT32>(std::wcslen(label)), fmtCaption_.Get(),
                                  D2D1::RectF(labelX, curY + 3.0f, labelX + 36.0f, curY + kGaugeRowH - 9.0f), oc.textSecondary);
                }
                IDWriteTextFormat* vf = (tileW < 114.0f && valStr.size() >= 6) ? fmtNetVal_.Get() : fmtBigVal_.Get();
                if (vf) {
                    vf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                    vf->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                    DrawCrispText(rt, valStr.c_str(), static_cast<UINT32>(valStr.size()), vf,
                                  D2D1::RectF(labelX + 24.0f, curY + 2.0f, tx0 + tileW - inPad, curY + kGaugeRowH - 8.0f),
                                  isHot ? oc.red : oc.textPrimary);
                }
            }

            // Sleek flush bottom progress accent bar
            D2D1_RECT_F track = D2D1::RectF(tx0 + inPad, curY + kGaugeRowH - 5.5f, tx0 + tileW - inPad, curY + kGaugeRowH - 3.0f);
            brush_->SetColor(oc.bgTrack);
            rt->FillRoundedRectangle(D2D1::RoundedRect(track, 1.25f, 1.25f), brush_.Get());
            float ratio = std::clamp(static_cast<float>(pct / 100.0), 0.03f, 1.0f);
            brush_->SetColor(isHot ? oc.red : accentCol);
            rt->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(track.left, track.top, track.left + (track.right - track.left) * ratio, track.bottom), 1.25f, 1.25f),
                brush_.Get());
            ++idx;
        };

        if (showCpu) {
            drawBentoTile(MetricKind::Cpu, L"CPU", FormatPercent(sys_.totalCpuPercent, settings_.showDecimals),
                          sys_.totalCpuPercent, sys_.totalCpuPercent >= 85.0, oc.accent);
        }
        if (showMem) {
            drawBentoTile(MetricKind::Memory, I18n::Tr(I18n::S::OvMemShort),
                          FormatMemoryMetric(sys_.memUsagePercent, sys_.memUsedBytes, settings_.memDisplayMode, settings_.showDecimals),
                          sys_.memUsagePercent, sys_.memUsagePercent >= 88.0, oc.purple);
        }
        if (showGpu) {
            drawBentoTile(MetricKind::Gpu, L"GPU", sys_.gpuAvailable ? FormatPercent(sys_.gpuUsagePercent, settings_.showDecimals) : L"-",
                          sys_.gpuAvailable ? sys_.gpuUsagePercent : 0.0, sys_.gpuUsagePercent >= 85.0, oc.cyan);
        }

        curY += kGaugeRowH;
        hasAbove = true;
    }

    // 3. Bento Row 2: Compact Network Strip (tight arrow + speed, zero dead air!)
    if (settings_.ovShowNet) {
        if (hasAbove) curY += 4.0f;
        D2D1_RECT_F rcStrip = D2D1::RectF(padX, curY, W - padX, curY + kNetRowH);
        brush_->SetColor(oc.bgRowAlt.a > 0.005f ? oc.bgRowAlt : (oc.isDarkGlass ? ColorHex(0xFFFFFF, 0.05f) : ColorHex(0x000000, 0.035f)));
        rt->FillRoundedRectangle(D2D1::RoundedRect(rcStrip, 5.0f, 5.0f), brush_.Get());

        const float midX = W * 0.5f;
        UiDraw::DrawHairlineV(rt, brush_.Get(), midX, curY + 5.0f, curY + kNetRowH - 5.0f, oc.borderInner);

        auto drawNetCell = [&](float x0, float x1, bool isDown, double rate) {
            float cy = curY + kNetRowH * 0.5f;
            float pL = tightW ? 6.0f : 9.0f;
            UiDraw::DrawIconArrowVertical(rt, brush_.Get(), roundStroke_.Get(), x0 + pL + 3.0f, cy, 3.8f, isDown, isDown ? oc.green : oc.amber);
            IDWriteTextFormat* vf = tightW ? fmtCaption_.Get() : fmtNetVal_.Get();
            if (vf) {
                vf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                vf->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                std::wstring s = FormatCompactRate(rate, settings_.netUnitMode);
                DrawCrispText(rt, s.c_str(), static_cast<UINT32>(s.size()), vf,
                              D2D1::RectF(x0 + pL + 10.0f, curY, x1 - 4.0f, curY + kNetRowH),
                              rate >= 1024.0 ? oc.textPrimary : oc.textSecondary);
            }
        };
        drawNetCell(rcStrip.left, midX, true, sys_.netRecvBytesPerSec);
        drawNetCell(midX, rcStrip.right, false, sys_.netSendBytesPerSec);
        curY += kNetRowH;
        hasAbove = true;
    }

    // 4. Optional Compact Disk Strip
    if (settings_.ovShowDisk) {
        if (hasAbove) curY += 3.0f;
        D2D1_RECT_F rcStrip = D2D1::RectF(padX, curY, W - padX, curY + kDiskRowH);
        brush_->SetColor(oc.bgRowAlt.a > 0.005f ? oc.bgRowAlt : (oc.isDarkGlass ? ColorHex(0xFFFFFF, 0.05f) : ColorHex(0x000000, 0.035f)));
        rt->FillRoundedRectangle(D2D1::RoundedRect(rcStrip, 5.0f, 5.0f), brush_.Get());

        const float midX = W * 0.5f;
        brush_->SetColor(oc.borderInner);
        rt->DrawLine(D2D1::Point2F(midX, curY + 4.5f), D2D1::Point2F(midX, curY + kDiskRowH - 4.5f), brush_.Get(), 1.0f);

        auto drawDiskCell = [&](float x0, float x1, const wchar_t* tag, double rate, const D2D1_COLOR_F& tagCol) {
            float pL = tightW ? 6.0f : 9.0f;
            if (fmtCaption_) {
                fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                DrawCrispText(rt, tag, static_cast<UINT32>(std::wcslen(tag)), fmtCaption_.Get(),
                              D2D1::RectF(x0 + pL, curY, x0 + pL + 16.0f, curY + kDiskRowH), tagCol);
            }
            IDWriteTextFormat* vf = tightW ? fmtCaption_.Get() : fmtNetVal_.Get();
            if (vf) {
                vf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                vf->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                std::wstring s = FormatCompactRate(rate, NetUnitMode::AutoBytes);
                DrawCrispText(rt, s.c_str(), static_cast<UINT32>(s.size()), vf,
                              D2D1::RectF(x0 + pL + 15.0f, curY, x1 - 4.0f, curY + kDiskRowH),
                              rate >= 1024.0 ? oc.textPrimary : oc.textSecondary);
            }
        };
        drawDiskCell(rcStrip.left, midX, I18n::Tr(I18n::S::OvReadShort), sys_.diskReadBytesPerSec, oc.green);
        drawDiskCell(midX, rcStrip.right, I18n::Tr(I18n::S::OvWriteShort), sys_.diskWriteBytesPerSec, oc.cyan);
        curY += kDiskRowH;
        hasAbove = true;
    }

    if (hasAbove) curY += 6.0f;

    // 5. Optional Compact Pinned Multi-Process Section
    if (settings_.ovShowPinned && !items_.empty()) {
        if (hasAbove) {
            UiDraw::DrawHairlineH(rt, brush_.Get(), padX + 2.0f, W - padX - 2.0f, curY - 2.0f, oc.borderInner);
        }
        float y = curY;
        const bool compactPinned = (W < 230.0f);
        const float rightPad = clickThrough_ ? 8.0f : 21.0f;
        const float memW     = compactPinned ? 52.0f : 60.0f;
        const float cpuW     = compactPinned ? 36.0f : 42.0f;

        if (fmtCaption_) {
            wchar_t secHdr[80];
            if (compactPinned) {
                UiDraw::DrawIconPin(rt, brush_.Get(), roundStroke_.Get(), padX + 9, y + kWatchHdrHeightDip * 0.5f,
                                    1.05f, true, oc.textSecondary);
                std::swprintf(secHdr, 80, L"%zu", items_.size());
            } else if (static_cast<int>(items_.size()) > kMaxVisibleRows) {
                wchar_t moreBuf[32], baseBuf[48];
                std::swprintf(moreBuf, 32, I18n::Tr(I18n::S::OvScrollMoreFmt), static_cast<int>(items_.size()) - kMaxVisibleRows);
                std::swprintf(baseBuf, 48, I18n::Tr(I18n::S::OvPinnedHdrFmt), items_.size());
                std::swprintf(secHdr, 80, L"%s · %s", baseBuf, moreBuf);
            } else {
                std::swprintf(secHdr, 80, I18n::Tr(I18n::S::OvPinnedHdrFmt), items_.size());
            }
            fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            DrawCrispText(rt, secHdr, static_cast<UINT32>(std::wcslen(secHdr)), fmtCaption_.Get(),
                          D2D1::RectF(padX + (compactPinned ? 19.0f : 3.0f), y, std::max(64.0f, W - rightPad - memW - cpuW - 6.0f), y + kWatchHdrHeightDip), oc.textMuted);

            fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            DrawCrispText(rt, L"CPU", 3, fmtCaption_.Get(),
                          D2D1::RectF(W - rightPad - memW - cpuW - 3.0f, y, W - rightPad - memW - 3.0f, y + kWatchHdrHeightDip), oc.textMuted);
            const wchar_t* memCol = I18n::Tr(I18n::S::OvMemShort);
            DrawCrispText(rt, memCol, static_cast<UINT32>(std::wcslen(memCol)), fmtCaption_.Get(),
                          D2D1::RectF(W - rightPad - memW, y, W - rightPad, y + kWatchHdrHeightDip), oc.textMuted);
        }
        y += kWatchHdrHeightDip;

        int visCount = std::min<int>(static_cast<int>(items_.size()) - scrollOffset_, kMaxVisibleRows);
        rowRemoveRects_.assign(items_.size(), D2D1::RectF(0, 0, 0, 0));

        const float memRight  = W - rightPad;
        const float memLeft   = memRight - memW;
        const float cpuRight  = memLeft - 3.0f;
        const float cpuLeft   = cpuRight - cpuW;
        const float nameRight = cpuLeft - 3.0f;

        for (int v = 0; v < visCount; ++v) {
            size_t idx = static_cast<size_t>(scrollOffset_ + v);
            const auto& item = items_[idx];

            D2D1_RECT_F rcRow = D2D1::RectF(padX, y + 1.0f, W - padX, y + kRowHeightDip - 1.0f);
            if (hoverRemoveRow_ == static_cast<int>(idx)) {
                brush_->SetColor(oc.bgHover);
                rt->FillRoundedRectangle(D2D1::RoundedRect(rcRow, 4.5f, 4.5f), brush_.Get());
            } else if (v % 2 == 1 && oc.bgRowAlt.a > 0.005f) {
                brush_->SetColor(oc.bgRowAlt);
                rt->FillRoundedRectangle(D2D1::RoundedRect(rcRow, 4.5f, 4.5f), brush_.Get());
            }

            float midY = y + kRowHeightDip * 0.5f;
            const bool isItemRec = (isRecording_ || isRecordingPaused_) && recordedGroupKeys_.contains(item.groupKey);
            float iconLeft = padX + 3.0f;
            if (isItemRec) {
                D2D1_COLOR_F rcCol = isRecordingPaused_ ? oc.amber : oc.red;
                D2D1_COLOR_F halo = rcCol; halo.a = 0.28f;
                brush_->SetColor(halo);
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(padX + 5.2f, midY), 3.6f, 3.6f), brush_.Get());
                brush_->SetColor(rcCol);
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(padX + 5.2f, midY), 2.1f, 2.1f), brush_.Get());
                iconLeft = padX + 11.5f;
            }
            D2D1_RECT_F rcIcon = D2D1::RectF(iconLeft, midY - 7.0f, iconLeft + 14.0f, midY + 7.0f);
            ID2D1Bitmap* bmp = iconCache_.GetOrLoadIcon(rt, item.iconExePath, 16);
            if (bmp) {
                rt->DrawBitmap(bmp, rcIcon, item.isRunning ? 1.0f : 0.45f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            } else {
                bool isSys = item.groupKey.starts_with(L"HOST:") || item.groupKey.starts_with(L"KERNEL:");
                ThemePalette fallbackPal = oc.isDarkGlass ? ThemePalette::Dark() : ThemePalette::Light();
                UiDraw::DrawFallbackProcessIcon(rt, brush_.Get(), fmtCaption_.Get(), rcIcon, item.displayName, isSys, fallbackPal);
            }

            std::wstring title = item.displayName;
            IDWriteTextFormat* nameFmt = compactPinned ? fmtCaption_.Get() : fmtRowName_.Get();
            const float availNameW = std::max(24.0f, nameRight - (iconLeft + 18.0f));
            if (item.isRunning && item.processCount > 1 && !compactPinned) {
                wchar_t cntBuf[24];
                std::swprintf(cntBuf, 24, L" · %u", item.processCount);
                std::wstring candidate = title + cntBuf;
                // Only append process count suffix if it actually fits cleanly without dangling "·..."
                ComPtr<IDWriteTextLayout> tl;
                bool fits = false;
                if (dwriteFactory_ && nameFmt && SUCCEEDED(dwriteFactory_->CreateTextLayout(
                        candidate.c_str(), static_cast<UINT32>(candidate.size()), nameFmt, 400.0f, 24.0f, tl.GetAddressOf())) && tl) {
                    DWRITE_TEXT_METRICS tm{};
                    if (SUCCEEDED(tl->GetMetrics(&tm))) {
                        fits = (tm.widthIncludingTrailingWhitespace <= availNameW - 2.0f);
                    }
                }
                if (fits) title = std::move(candidate);
            } else if (!item.isRunning) {
                title += I18n::Tr(I18n::S::OvExitedTag);
            }

            if (nameFmt) {
                nameFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                nameFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                DrawCrispText(rt, title.c_str(), static_cast<UINT32>(title.size()), nameFmt,
                              D2D1::RectF(iconLeft + 18.0f, y, nameRight, y + kRowHeightDip),
                              item.isRunning ? oc.textPrimary : oc.textMuted);
            }

            IDWriteTextFormat* metFmt = compactPinned ? fmtCaption_.Get() : fmtRowMetric_.Get();
            if (metFmt) {
                metFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                metFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

                std::wstring cpuStr = item.isRunning ? FormatPercent(item.cpuPercent, settings_.showDecimals) : L"-";
                D2D1_COLOR_F cpuCol = !item.isRunning ? oc.textMuted :
                    (item.cpuPercent >= 40.0 ? oc.red : (item.cpuPercent >= 12.0 ? oc.amber : (item.cpuPercent >= 0.1 ? oc.textPrimary : oc.textMuted)));
                DrawCrispText(rt, cpuStr.c_str(), static_cast<UINT32>(cpuStr.size()), metFmt,
                              D2D1::RectF(cpuLeft, y, cpuRight, y + kRowHeightDip), cpuCol);

                std::wstring itemMemStr = item.isRunning ? FormatBytesMemory(item.privateWorkingSet) : L"0 KB";
                DrawCrispText(rt, itemMemStr.c_str(), static_cast<UINT32>(itemMemStr.size()), metFmt,
                              D2D1::RectF(memLeft, y, memRight, y + kRowHeightDip),
                              item.isRunning ? oc.textSecondary : oc.textMuted);
            }

            if (!clickThrough_) {
                D2D1_RECT_F rcRm = D2D1::RectF(W - 19.0f, midY - 6.5f, W - 6.0f, midY + 6.5f);
                rowRemoveRects_[idx] = rcRm;
                if (hoverRemoveRow_ == static_cast<int>(idx)) {
                    brush_->SetColor(oc.redSoft);
                    rt->FillRoundedRectangle(D2D1::RoundedRect(rcRm, 3.5f, 3.5f), brush_.Get());
                }
                if (mouseInside_ || hoverRemoveRow_ == static_cast<int>(idx)) {
                    UiDraw::DrawIconClose(rt, brush_.Get(), roundStroke_.Get(),
                                          (rcRm.left + rcRm.right) * 0.5f, midY, 2.6f,
                                          hoverRemoveRow_ == static_cast<int>(idx) ? oc.red : oc.textMuted);
                }
            }
            y += kRowHeightDip;
        }

        if (static_cast<int>(items_.size()) > kMaxVisibleRows) {
            float listTop = y - static_cast<float>(visCount) * kRowHeightDip + 2.0f;
            float listBot = y - 2.0f;
            float trackH  = std::max(14.0f, listBot - listTop);
            float thumbH  = std::max(12.0f, trackH * (static_cast<float>(kMaxVisibleRows) / static_cast<float>(items_.size())));
            int maxScr    = std::max(1, static_cast<int>(items_.size()) - kMaxVisibleRows);
            float thumbY  = listTop + (static_cast<float>(scrollOffset_) / static_cast<float>(maxScr)) * (trackH - thumbH);
            brush_->SetColor(oc.borderOuter);
            rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(W - 4.0f, thumbY, W - 1.8f, thumbY + thumbH), 1.1f, 1.1f), brush_.Get());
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

            UiDraw::DrawHairlineH(rt, brush_.Get(), padX + 2.0f, W - padX - 2.0f, y + 1.0f, oc.borderInner);

            if (fmtCaption_) {
                wchar_t sumLabel[64];
                std::swprintf(sumLabel, 64, compactPinned ? L"Σ  %u" : I18n::Tr(I18n::S::OvPinnedSumFmt), sumProcs);
                fmtCaption_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtCaption_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                DrawCrispText(rt, sumLabel, static_cast<UINT32>(std::wcslen(sumLabel)), fmtCaption_.Get(),
                              D2D1::RectF(padX + 3.0f, y + 2.0f, cpuLeft - 3.0f, y + kFooterHeightDip), oc.textMuted);
            }

            IDWriteTextFormat* metFmt = compactPinned ? fmtCaption_.Get() : fmtRowMetric_.Get();
            if (metFmt) {
                metFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                metFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                std::wstring sumCpuStr = FormatPercent(sumCpu, settings_.showDecimals);
                std::wstring sumMemStr = FormatBytesMemory(sumMem);
                DrawCrispText(rt, sumCpuStr.c_str(), static_cast<UINT32>(sumCpuStr.size()), metFmt,
                              D2D1::RectF(cpuLeft, y + 2.0f, cpuRight, y + kFooterHeightDip), oc.textPrimary);
                DrawCrispText(rt, sumMemStr.c_str(), static_cast<UINT32>(sumMemStr.size()), metFmt,
                              D2D1::RectF(memLeft, y + 2.0f, memRight, y + kFooterHeightDip), oc.textPrimary);
            }
        }
    }

    // Whisper-subtle lock dot when click-through is active (no 28px banner waste!)
    if (clickThrough_) {
        D2D1_COLOR_F dotCol = oc.amber;
        dotCol.a = 0.88f;
        brush_->SetColor(dotCol);
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(W - 4.5f, 4.5f), 1.6f, 1.6f), brush_.Get());
    }

    if (settings_.overlayShowBorder) {
        brush_->SetColor(oc.borderOuter);
        rt->DrawRoundedRectangle(D2D1::RoundedRect(rcShell, cornerR, cornerR), brush_.Get(), 1.0f);
    }
}

