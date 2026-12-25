#include "ui/context_menu.h"
#include "ui/ui_drawing.h"
#include "core/i18n.h"
#include <windowsx.h>
#include <algorithm>
#include <cmath>
#include <memory>

namespace {

constexpr wchar_t kMenuClassName[] = L"WinMonitor_ThemedMenuWnd";
constexpr UINT_PTR kTimerSubmenuOpen  = 101;
constexpr UINT_PTR kTimerSubmenuClose = 102;

// Crisp modern Fluent-2 / Linear compact menu density
constexpr float kShadowPad      = 10.0f;
constexpr float kCornerRadius   = 9.0f;
constexpr float kPadTop         = 4.0f;
constexpr float kPadBottom      = 4.0f;
constexpr float kItemInsetX     = 4.0f;
constexpr float kItemH          = 28.0f;
constexpr float kItemGap        = 1.0f;
constexpr float kSepH           = 7.0f;
constexpr float kIconColW       = 32.0f; // Center at cardLeft + 19.5, label starts at cardLeft + 35
constexpr float kNoIconPadL     = 12.0f;
constexpr float kLabelPadR      = 12.0f;
constexpr float kShortcutGap    = 18.0f;
constexpr float kSubArrowW      = 14.0f;
constexpr float kMinCardW       = 198.0f;
constexpr float kMaxCardW       = 400.0f;
constexpr float kLabelFontDip   = 12.6f;
constexpr float kShortFontDip   = 11.4f;

struct MenuLayoutMetrics {
    float cardW = kMinCardW;
    float cardH = 40.0f;
    bool  hasIconCol = false;
    std::vector<float> itemTops;    // Relative to card top
    std::vector<float> itemHeights;
    std::vector<float> shortcutWidths;
};

void CreateMenuTextFormats(
    IDWriteFactory* dwriteFactory,
    ComPtr<IDWriteTextFormat>& outLabel,
    ComPtr<IDWriteTextFormat>& outLabelMedium,
    ComPtr<IDWriteTextFormat>& outShortcut) {
    if (!dwriteFactory) return;
    const wchar_t* locale = I18n::GetLocaleName();

    auto makeFmt = [&](DWRITE_FONT_WEIGHT weight, float sz, ComPtr<IDWriteTextFormat>& dst) {
        dst.Reset();
        dwriteFactory->CreateTextFormat(
            L"Segoe UI Variable Text", nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
            sz, locale, dst.GetAddressOf());
        if (!dst) {
            dwriteFactory->CreateTextFormat(
                L"Segoe UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                sz, locale, dst.GetAddressOf());
        }
        if (dst) {
            dst->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            DWRITE_TRIMMING trim{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
            ComPtr<IDWriteInlineObject> ellipsis;
            dwriteFactory->CreateEllipsisTrimmingSign(dst.Get(), ellipsis.GetAddressOf());
            dst->SetTrimming(&trim, ellipsis.Get());
        }
    };

    makeFmt(DWRITE_FONT_WEIGHT_NORMAL, kLabelFontDip, outLabel);
    makeFmt(DWRITE_FONT_WEIGHT_MEDIUM, kLabelFontDip, outLabelMedium);
    makeFmt(DWRITE_FONT_WEIGHT_NORMAL, kShortFontDip, outShortcut);
}

float MeasureWidthDip(IDWriteFactory* dwriteFactory, IDWriteTextFormat* fmt, std::wstring_view text, float maxW) {
    if (!dwriteFactory || !fmt || text.empty() || maxW <= 0.0f) return 0.0f;
    ComPtr<IDWriteTextLayout> layout;
    if (FAILED(dwriteFactory->CreateTextLayout(
            text.data(), static_cast<UINT32>(text.size()), fmt, maxW, 40.0f, layout.GetAddressOf())) || !layout) {
        return static_cast<float>(text.size()) * 7.8f;
    }
    DWRITE_TEXT_METRICS tm{};
    layout->GetMetrics(&tm);
    return std::ceil(tm.widthIncludingTrailingWhitespace);
}

MenuLayoutMetrics ComputeMenuLayout(
    IDWriteFactory* dwriteFactory,
    IDWriteTextFormat* fmtLabel,
    IDWriteTextFormat* fmtShortcut,
    const std::vector<UiMenuItem>& items) {
    MenuLayoutMetrics m{};
    m.itemTops.resize(items.size(), 0.0f);
    m.itemHeights.resize(items.size(), 0.0f);
    m.shortcutWidths.resize(items.size(), 0.0f);

    for (const auto& it : items) {
        if (!it.isSeparator && (it.icon != MenuIcon::None || it.checked)) {
            m.hasIconCol = true;
            break;
        }
    }

    const float leftPad = m.hasIconCol ? (kIconColW + 3.0f) : kNoIconPadL;
    float maxRowW = kMinCardW;
    float y = kPadTop;

    for (size_t i = 0; i < items.size(); ++i) {
        const auto& it = items[i];
        if (it.isSeparator) {
            m.itemTops[i] = y;
            m.itemHeights[i] = kSepH;
            y += kSepH;
            continue;
        }

        if (i > 0 && !items[i - 1].isSeparator) {
            y += kItemGap;
        }
        m.itemTops[i] = y;
        m.itemHeights[i] = kItemH;
        y += kItemH;

        float lblW = MeasureWidthDip(dwriteFactory, fmtLabel, it.label, kMaxCardW);
        float rightW = kLabelPadR;
        if (it.IsSubmenu()) {
            rightW += kShortcutGap + kSubArrowW;
        } else if (!it.shortcut.empty()) {
            float scW = MeasureWidthDip(dwriteFactory, fmtShortcut, it.shortcut, 160.0f);
            m.shortcutWidths[i] = scW;
            rightW += kShortcutGap + scW + 10.0f;
        } else if (it.checked && it.icon != MenuIcon::None) {
            rightW += kShortcutGap + 14.0f;
        }
        maxRowW = std::max(maxRowW, leftPad + lblW + rightW);
    }

    m.cardW = std::clamp(std::ceil(maxRowW), kMinCardW, kMaxCardW);
    m.cardH = std::ceil(y + kPadBottom);
    return m;
}

void DrawMenuIconGlyph(
    ID2D1RenderTarget* rt,
    ID2D1Factory* factory,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    MenuIcon icon,
    float cx, float cy,
    const D2D1_COLOR_F& color,
    bool filledPin = false) {
    constexpr float r = 6.0f;
    switch (icon) {
    case MenuIcon::KillCircle: UiDraw::DrawIconKillCircle(rt, brush, roundStroke, cx, cy, r, color); break;
    case MenuIcon::Pause:      UiDraw::DrawIconPause(rt, brush, cx, cy, r, color); break;
    case MenuIcon::Play:       UiDraw::DrawIconPlay(rt, factory, brush, roundStroke, cx, cy, r, color); break;
    case MenuIcon::EcoLeaf:    UiDraw::DrawIconEcoLeaf(rt, factory, brush, roundStroke, cx, cy, r, color); break;
    case MenuIcon::Gauge:      UiDraw::DrawIconGauge(rt, factory, brush, roundStroke, cx, cy, r, color); break;
    case MenuIcon::Restart:    UiDraw::DrawIconRestart(rt, factory, brush, roundStroke, cx, cy, r, color); break;
    case MenuIcon::Pin:        UiDraw::DrawIconPin(rt, brush, roundStroke, cx, cy, 1.22f, filledPin, color); break;
    case MenuIcon::RecordDot:
        brush->SetColor(color);
        rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 5.4f, 5.4f), brush, 1.32f);
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 2.3f, 2.3f), brush);
        break;
    case MenuIcon::StopSquare: UiDraw::DrawIconStopSquare(rt, brush, cx, cy, 4.0f, color); break;
    case MenuIcon::Expand:     UiDraw::DrawIconChevron(rt, brush, roundStroke, cx, cy, 3.8f, false, color); break;
    case MenuIcon::Collapse:   UiDraw::DrawIconChevron(rt, brush, roundStroke, cx, cy, 3.8f, true, color); break;
    case MenuIcon::Folder:     UiDraw::DrawIconFolder(rt, factory, brush, roundStroke, cx, cy, r, color); break;
    case MenuIcon::Copy:       UiDraw::DrawIconCopy(rt, brush, roundStroke, cx, cy, r, color); break;
    case MenuIcon::Info:       UiDraw::DrawIconInfo(rt, brush, roundStroke, cx, cy, r, color); break;
    case MenuIcon::OverlayPip: UiDraw::DrawIconOverlayPip(rt, brush, cx, cy, 5.9f, 4.4f, color); break;
    case MenuIcon::Lock:       UiDraw::DrawIconLock(rt, factory, brush, roundStroke, cx, cy, true, color); break;
    case MenuIcon::Unlock:     UiDraw::DrawIconLock(rt, factory, brush, roundStroke, cx, cy, false, color); break;
    case MenuIcon::Settings:   UiDraw::DrawIconSettings(rt, factory, brush, roundStroke, cx, cy, 5.9f, color); break;
    case MenuIcon::Style:      UiDraw::DrawIconGlassStyle(rt, brush, cx, cy, 5.0f, color); break;
    case MenuIcon::Layout:     UiDraw::DrawIconLayout(rt, brush, cx, cy, r, color); break;
    case MenuIcon::Power:      UiDraw::DrawIconPower(rt, factory, brush, roundStroke, cx, cy, r, color); break;
    case MenuIcon::Ban:        UiDraw::DrawIconBan(rt, brush, roundStroke, cx, cy, r, color); break;
    case MenuIcon::None:
    default:
        break;
    }
}

void DrawMenuCardToTarget(
    ID2D1RenderTarget* rt,
    ID2D1Factory* d2dFactory,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    IDWriteTextFormat* fmtLabel,
    IDWriteTextFormat* fmtLabelMed,
    IDWriteTextFormat* fmtShortcut,
    const ThemePalette& theme,
    const std::vector<UiMenuItem>& items,
    const MenuLayoutMetrics& lay,
    float cardL, float cardT,
    int hoveredIdx,
    int openSubIdx) {

    const D2D1_RECT_F rcCard = D2D1::RectF(cardL, cardT, cardL + lay.cardW, cardT + lay.cardH);

    // 1. Soft multi-pass elevation drop shadow (defines borderless floating card on all 4 sides)
    struct ShadowPass { float spread; float dy; float lightA; float darkA; };
    constexpr ShadowPass kPasses[3] = {
        { 6.0f, 3.2f, 0.036f, 0.16f },
        { 3.2f, 1.8f, 0.056f, 0.22f },
        { 1.2f, 0.6f, 0.072f, 0.26f }
    };
    for (const auto& sp : kPasses) {
        brush->SetColor(ColorHex(0x000000, theme.isDark ? sp.darkA : sp.lightA));
        D2D1_RECT_F sr = D2D1::RectF(
            rcCard.left - sp.spread, rcCard.top - sp.spread * 0.72f + sp.dy,
            rcCard.right + sp.spread, rcCard.bottom + sp.spread * 0.88f + sp.dy);
        rt->FillRoundedRectangle(D2D1::RoundedRect(sr, kCornerRadius + sp.spread * 0.45f, kCornerRadius + sp.spread * 0.45f), brush);
    }

    // 2. Crisp opaque themed card surface + subtle hairline border
    brush->SetColor(theme.bgSurface);
    rt->FillRoundedRectangle(D2D1::RoundedRect(rcCard, kCornerRadius, kCornerRadius), brush);
    D2D1_COLOR_F cardBrd = theme.borderStrong;
    cardBrd.a *= theme.isDark ? 0.78f : 0.72f;
    brush->SetColor(cardBrd);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(
        D2D1::RectF(rcCard.left + 0.5f, rcCard.top + 0.5f, rcCard.right - 0.5f, rcCard.bottom - 0.5f),
        kCornerRadius, kCornerRadius), brush, 1.0f);

    // 3. Menu items & separators
    const float iconCenterX = cardL + 19.5f;
    const float labelL = cardL + (lay.hasIconCol ? (kIconColW + 3.0f) : kNoIconPadL);
    const float rightLimit = rcCard.right - kLabelPadR;

    for (size_t i = 0; i < items.size(); ++i) {
        const auto& it = items[i];
        const float y0 = cardT + lay.itemTops[i];
        const float y1 = y0 + lay.itemHeights[i];
        const float midY = (y0 + y1) * 0.5f;

        if (it.isSeparator) {
            float sy = std::floor(midY) + 0.5f;
            brush->SetColor(theme.borderSubtle);
            rt->DrawLine(D2D1::Point2F(rcCard.left + 8.0f, sy), D2D1::Point2F(rcCard.right - 8.0f, sy), brush, 1.0f);
            continue;
        }

        const bool isHov = (static_cast<int>(i) == hoveredIdx) && it.enabled;
        const bool isSubOpen = (static_cast<int>(i) == openSubIdx) && it.enabled;
        const D2D1_RECT_F rcItem = D2D1::RectF(rcCard.left + kItemInsetX, y0, rcCard.right - kItemInsetX, y1);

        if (isHov || isSubOpen) {
            if (it.destructive) {
                brush->SetColor(theme.redSoft);
            } else {
                brush->SetColor(theme.bgRowHover);
            }
            rt->FillRoundedRectangle(D2D1::RoundedRect(rcItem, 5.5f, 5.5f), brush);
        }

        D2D1_COLOR_F fg = theme.textPrimary;
        D2D1_COLOR_F icCol = theme.textSecondary;
        if (!it.enabled) {
            fg = theme.textMuted;
            fg.a = 0.48f;
            icCol = fg;
        } else if (it.destructive) {
            fg = theme.red;
            icCol = theme.red;
        } else if (it.accentActive) {
            fg = theme.accent;
            icCol = theme.accent;
        } else if (isHov || isSubOpen) {
            icCol = theme.textPrimary;
        }

        // Left icon or checkmark column
        if (lay.hasIconCol) {
            if (it.icon != MenuIcon::None) {
                DrawMenuIconGlyph(rt, d2dFactory, brush, roundStroke, it.icon, iconCenterX, midY, icCol, it.accentActive || it.checked);
            } else if (it.checked) {
                D2D1_COLOR_F chkCol = it.enabled ? theme.accent : fg;
                UiDraw::DrawIconCheck(rt, brush, roundStroke, iconCenterX, midY, 5.2f, chkCol);
            }
        }

        // Right accessory: submenu chevron, shortcut hint, or right-side active checkmark
        float labelR = rightLimit;
        if (it.IsSubmenu()) {
            UiDraw::DrawIconChevron(rt, brush, roundStroke, rightLimit - 4.0f, midY, 3.8f, false,
                                    !it.enabled ? fg : (isHov || isSubOpen ? theme.textPrimary : theme.textMuted));
            labelR = rightLimit - kSubArrowW - 6.0f;
        } else if (!it.shortcut.empty() && fmtShortcut) {
            const float scW = lay.shortcutWidths[i];
            const float capW = scW + 10.0f;
            const D2D1_RECT_F rcCap = D2D1::RectF(
                std::max(labelL + 24.0f, rightLimit - capW), midY - 9.0f, rightLimit, midY + 9.0f);
            brush->SetColor(theme.isDark ? ColorHex(0xFFFFFF, 0.06f) : theme.bgElevated);
            rt->FillRoundedRectangle(D2D1::RoundedRect(rcCap, 4.0f, 4.0f), brush);
            brush->SetColor(theme.borderSubtle);
            rt->DrawRoundedRectangle(D2D1::RoundedRect(
                D2D1::RectF(rcCap.left + 0.5f, rcCap.top + 0.5f, rcCap.right - 0.5f, rcCap.bottom - 0.5f), 4.0f, 4.0f), brush, 1.0f);
            fmtShortcut->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtShortcut->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            D2D1_COLOR_F scCol = theme.textMuted;
            if (!it.enabled) scCol.a = 0.45f;
            brush->SetColor(scCol);
            rt->DrawTextW(it.shortcut.c_str(), static_cast<UINT32>(it.shortcut.size()), fmtShortcut, rcCap, brush);
            labelR = rcCap.left - 10.0f;
        } else if (it.checked && it.icon != MenuIcon::None) {
            D2D1_COLOR_F chkCol = it.enabled ? theme.accent : fg;
            UiDraw::DrawIconCheck(rt, brush, roundStroke, rightLimit - 5.0f, midY, 4.8f, chkCol);
            labelR = rightLimit - 18.0f;
        }

        // Label text
        IDWriteTextFormat* useFmt = (it.destructive || it.accentActive) ? fmtLabelMed : fmtLabel;
        if (useFmt) {
            useFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            useFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush->SetColor(fg);
            rt->DrawTextW(it.label.c_str(), static_cast<UINT32>(it.label.size()), useFmt,
                          D2D1::RectF(labelL, y0, std::max(labelL + 20.0f, labelR), y1), brush);
        }
    }
}

struct MenuSession;

struct MenuPopup {
    MenuSession* session = nullptr;
    MenuPopup* parent = nullptr;
    std::unique_ptr<MenuPopup> child;
    const std::vector<UiMenuItem>* items = nullptr;
    MenuLayoutMetrics lay{};

    HWND hwnd = nullptr;
    float dpi = 96.0f;
    uint32_t surfW = 0;
    uint32_t surfH = 0;
    ComPtr<ID2D1DCRenderTarget> dcRt;
    ComPtr<ID2D1SolidColorBrush> brush;
    HDC memDc = nullptr;
    HBITMAP hBmp = nullptr;
    HGDIOBJ oldBmp = nullptr;

    int hoveredIdx = -1;
    int pressedIdx = -1;
    int openSubIdx = -1;
    int pendingSubIdx = -1;
    bool mouseInside = false;

    ~MenuPopup() { Destroy(); }

    void DiscardSurface() {
        brush.Reset();
        dcRt.Reset();
        if (memDc) {
            if (oldBmp) { SelectObject(memDc, oldBmp); oldBmp = nullptr; }
            if (hBmp)   { DeleteObject(hBmp); hBmp = nullptr; }
            DeleteDC(memDc);
            memDc = nullptr;
        }
        surfW = 0;
        surfH = 0;
    }

    void CloseChild() {
        if (child) {
            child->Destroy();
            child.reset();
        }
        if (openSubIdx != -1) {
            openSubIdx = -1;
            if (hwnd) Render();
        }
    }

    void Destroy() {
        CloseChild();
        if (hwnd) {
            KillTimer(hwnd, kTimerSubmenuOpen);
            KillTimer(hwnd, kTimerSubmenuClose);
            HWND h = hwnd;
            hwnd = nullptr;
            SetWindowLongPtrW(h, GWLP_USERDATA, 0);
            DestroyWindow(h);
        }
        DiscardSurface();
    }

    bool ContainsHwnd(HWND target) const noexcept {
        if (!target) return false;
        if (hwnd == target) return true;
        return child ? child->ContainsHwnd(target) : false;
    }

    MenuPopup* DeepestPopup() noexcept {
        return child ? child->DeepestPopup() : this;
    }

    int HitTestItemDip(float dipX, float dipY) const noexcept {
        const float cardL = kShadowPad;
        const float cardT = kShadowPad;
        if (dipX < cardL + kItemInsetX || dipX > cardL + lay.cardW - kItemInsetX) return -1;
        if (dipY < cardT + kPadTop || dipY > cardT + lay.cardH - kPadBottom) return -1;
        for (size_t i = 0; i < items->size(); ++i) {
            if ((*items)[i].isSeparator) continue;
            float y0 = cardT + lay.itemTops[i];
            float y1 = y0 + lay.itemHeights[i];
            if (dipY >= y0 && dipY <= y1) return static_cast<int>(i);
        }
        return -1;
    }

    int NextSelectable(int fromIdx, int step) const noexcept {
        const int n = static_cast<int>(items->size());
        if (n <= 0) return -1;
        int cur = fromIdx;
        for (int tries = 0; tries < n; ++tries) {
            if (cur < 0) cur = (step > 0) ? 0 : (n - 1);
            else cur = (cur + step + n) % n;
            const auto& it = (*items)[static_cast<size_t>(cur)];
            if (!it.isSeparator && it.enabled) return cur;
        }
        return -1;
    }

    bool CreateAt(int screenX, int screenY, bool isRoot, const RECT* parentItemRectPx = nullptr);
    void Render();
    void OpenSubmenuFor(int idx, bool selectFirstChild);
    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);
};

struct MenuSession {
    HINSTANCE hInst = nullptr;
    HWND ownerHwnd = nullptr;
    ID2D1Factory* d2dFactory = nullptr;
    IDWriteFactory* dwriteFactory = nullptr;
    ThemePalette theme{};
    ComPtr<ID2D1StrokeStyle> roundStroke;
    ComPtr<IDWriteTextFormat> fmtLabel;
    ComPtr<IDWriteTextFormat> fmtLabelMed;
    ComPtr<IDWriteTextFormat> fmtShortcut;

    std::unique_ptr<MenuPopup> root;
    UINT chosenCmd = 0;
    bool done = false;

    void Finish(UINT cmd) noexcept {
        chosenCmd = cmd;
        done = true;
    }
};

LRESULT CALLBACK MenuWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    MenuPopup* self = nullptr;
    if (msg == WM_NCCREATE) {
        const auto* cs = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        self = static_cast<MenuPopup*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        if (self) self->hwnd = hwnd;
    } else {
        self = reinterpret_cast<MenuPopup*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->HandleMessage(msg, wParam, lParam) : DefWindowProcW(hwnd, msg, wParam, lParam);
}

bool MenuPopup::CreateAt(int screenX, int screenY, bool isRoot, const RECT* parentItemRectPx) {
    if (!session || !items || items->empty()) return false;

    // Resolve monitor work area and DPI at anchor point
    POINT anchorPt{ screenX, screenY };
    HMONITOR hMon = MonitorFromPoint(anchorPt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    RECT workArea{};
    if (hMon && GetMonitorInfoW(hMon, &mi)) {
        workArea = mi.rcWork;
    } else {
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
    }

    UINT winDpi = (session->ownerHwnd && IsWindow(session->ownerHwnd))
        ? GetDpiForWindow(session->ownerHwnd)
        : GetDpiForSystem();
    if (winDpi == 0) winDpi = 96;
    dpi = static_cast<float>(winDpi);
    float scale = dpi / 96.0f;

    lay = ComputeMenuLayout(session->dwriteFactory, session->fmtLabel.Get(), session->fmtShortcut.Get(), *items);
    const float totalDipW = lay.cardW + kShadowPad * 2.0f;
    const float totalDipH = lay.cardH + kShadowPad * 2.0f;
    const int pxW = std::max(1, static_cast<int>(std::ceil(totalDipW * scale)));
    const int pxH = std::max(1, static_cast<int>(std::ceil(totalDipH * scale)));
    const int padPx = static_cast<int>(std::round(kShadowPad * scale));
    const int cardPxW = static_cast<int>(std::round(lay.cardW * scale));
    const int cardPxH = static_cast<int>(std::round(lay.cardH * scale));

    int cardX = screenX;
    int cardY = screenY;

    if (parentItemRectPx) {
        // Cascading submenu: align top of first item with parent item, spawn right (or flip left)
        const int overlap = static_cast<int>(std::round(4.0f * scale));
        const int padTopPx = static_cast<int>(std::round(kPadTop * scale));
        cardX = parentItemRectPx->right - overlap;
        if (cardX + cardPxW > workArea.right) {
            cardX = parentItemRectPx->left - cardPxW + overlap;
        }
        cardY = parentItemRectPx->top - padTopPx;
        if (cardY + cardPxH > workArea.bottom) {
            cardY = workArea.bottom - cardPxH;
        }
    } else {
        if (cardX + cardPxW > workArea.right) {
            cardX = screenX - cardPxW;
        }
        if (cardY + cardPxH > workArea.bottom) {
            cardY = screenY - cardPxH;
        }
    }

    cardX = std::clamp<int>(cardX, workArea.left + 4, std::max<int>(workArea.left + 4, workArea.right - cardPxW - 4));
    cardY = std::clamp<int>(cardY, workArea.top + 4,  std::max<int>(workArea.top + 4,  workArea.bottom - cardPxH - 4));

    const int winX = cardX - padPx;
    const int winY = cardY - padPx;

    DWORD exStyle = WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED;
    if (!isRoot) {
        exStyle |= WS_EX_NOACTIVATE;
    }

    hwnd = CreateWindowExW(
        exStyle,
        kMenuClassName,
        L"",
        WS_POPUP,
        winX, winY, pxW, pxH,
        isRoot ? session->ownerHwnd : parent->hwnd,
        nullptr,
        session->hInst,
        this);

    if (!hwnd) return false;

    // Re-check actual per-monitor DPI after creation in case anchor is on another monitor
    UINT actualDpi = GetDpiForWindow(hwnd);
    if (actualDpi != 0 && actualDpi != winDpi) {
        dpi = static_cast<float>(actualDpi);
        scale = dpi / 96.0f;
        const int newPxW = std::max(1, static_cast<int>(std::ceil(totalDipW * scale)));
        const int newPxH = std::max(1, static_cast<int>(std::ceil(totalDipH * scale)));
        const int newPadPx = static_cast<int>(std::round(kShadowPad * scale));
        const int newCardPxW = static_cast<int>(std::round(lay.cardW * scale));
        const int newCardPxH = static_cast<int>(std::round(lay.cardH * scale));
        cardX = std::clamp<int>(cardX, workArea.left + 4, std::max<int>(workArea.left + 4, workArea.right - newCardPxW - 4));
        cardY = std::clamp<int>(cardY, workArea.top + 4,  std::max<int>(workArea.top + 4,  workArea.bottom - newCardPxH - 4));
        SetWindowPos(hwnd, HWND_TOPMOST, cardX - newPadPx, cardY - newPadPx, newPxW, newPxH, SWP_NOACTIVATE);
    }

    Render();
    ShowWindow(hwnd, isRoot ? SW_SHOW : SW_SHOWNOACTIVATE);
    if (isRoot) {
        SetForegroundWindow(hwnd);
        SetFocus(hwnd);
    }
    return true;
}

void MenuPopup::Render() {
    if (!hwnd || !session || !session->d2dFactory) return;

    RECT rc{};
    GetClientRect(hwnd, &rc);
    const uint32_t pxW = static_cast<uint32_t>(std::max<LONG>(1, rc.right - rc.left));
    const uint32_t pxH = static_cast<uint32_t>(std::max<LONG>(1, rc.bottom - rc.top));

    if (!dcRt || !hBmp || !memDc || surfW != pxW || surfH != pxH) {
        DiscardSurface();
        D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_SOFTWARE,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
            dpi, dpi);
        if (FAILED(session->d2dFactory->CreateDCRenderTarget(&props, dcRt.GetAddressOf()))) {
            return;
        }
        dcRt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        dcRt->CreateSolidColorBrush(session->theme.textPrimary, brush.GetAddressOf());

        HDC scr = GetDC(nullptr);
        memDc = CreateCompatibleDC(scr);
        ReleaseDC(nullptr, scr);

        BITMAPINFO bmi{};
        bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth       = static_cast<LONG>(pxW);
        bmi.bmiHeader.biHeight      = -static_cast<LONG>(pxH);
        bmi.bmiHeader.biPlanes      = 1;
        bmi.bmiHeader.biBitCount    = 32;
        bmi.bmiHeader.biCompression = BI_RGB;

        void* bits = nullptr;
        hBmp = CreateDIBSection(memDc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!hBmp || !brush) {
            DiscardSurface();
            return;
        }
        oldBmp = SelectObject(memDc, hBmp);
        surfW = pxW;
        surfH = pxH;
    }

    RECT bindRc{ 0, 0, static_cast<LONG>(pxW), static_cast<LONG>(pxH) };
    if (FAILED(dcRt->BindDC(memDc, &bindRc))) return;

    dcRt->BeginDraw();
    dcRt->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));
    DrawMenuCardToTarget(
        dcRt.Get(),
        session->d2dFactory,
        brush.Get(),
        session->roundStroke.Get(),
        session->fmtLabel.Get(),
        session->fmtLabelMed.Get(),
        session->fmtShortcut.Get(),
        session->theme,
        *items,
        lay,
        kShadowPad,
        kShadowPad,
        hoveredIdx,
        openSubIdx);
    dcRt->EndDraw();

    POINT ptSrc{ 0, 0 };
    SIZE szWnd{ static_cast<LONG>(pxW), static_cast<LONG>(pxH) };
    BLENDFUNCTION bf{};
    bf.BlendOp             = AC_SRC_OVER;
    bf.SourceConstantAlpha = 255;
    bf.AlphaFormat         = AC_SRC_ALPHA;
    UpdateLayeredWindow(hwnd, nullptr, nullptr, &szWnd, memDc, &ptSrc, 0, &bf, ULW_ALPHA);
}

void MenuPopup::OpenSubmenuFor(int idx, bool selectFirstChild) {
    if (idx < 0 || static_cast<size_t>(idx) >= items->size()) return;
    const auto& it = (*items)[static_cast<size_t>(idx)];
    if (!it.IsSubmenu() || !it.enabled) return;

    if (openSubIdx == idx && child) {
        if (selectFirstChild) {
            child->hoveredIdx = child->NextSelectable(-1, +1);
            child->Render();
        }
        return;
    }

    CloseChild();

    RECT wndRc{};
    GetWindowRect(hwnd, &wndRc);
    const float scale = dpi / 96.0f;
    const int padPx = static_cast<int>(std::round(kShadowPad * scale));
    const int cardL = wndRc.left + padPx;
    const int cardR = cardL + static_cast<int>(std::round(lay.cardW * scale));
    const int itemT = wndRc.top + padPx + static_cast<int>(std::round(lay.itemTops[static_cast<size_t>(idx)] * scale));
    const int itemB = itemT + static_cast<int>(std::round(lay.itemHeights[static_cast<size_t>(idx)] * scale));
    RECT parentItemPx{ cardL, itemT, cardR, itemB };

    auto sub = std::make_unique<MenuPopup>();
    sub->session = session;
    sub->parent = this;
    sub->items = &it.children;
    if (sub->CreateAt(cardR, itemT, false, &parentItemPx)) {
        openSubIdx = idx;
        child = std::move(sub);
        if (selectFirstChild) {
            child->hoveredIdx = child->NextSelectable(-1, +1);
            child->Render();
        }
        Render();
    }
}

LRESULT MenuPopup::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    if (!session) return DefWindowProcW(hwnd, msg, wParam, lParam);

    switch (msg) {
    case WM_ERASEBKGND:
        return 1;

    case WM_MOUSEACTIVATE:
        return (parent != nullptr) ? MA_NOACTIVATE : MA_ACTIVATE;

    case WM_ACTIVATE:
        if (parent == nullptr && LOWORD(wParam) == WA_INACTIVE) {
            HWND other = reinterpret_cast<HWND>(lParam);
            if (!ContainsHwnd(other)) {
                session->Finish(0);
            }
        }
        return 0;

    case WM_CANCELMODE:
        session->Finish(0);
        return 0;

    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT) {
            SetCursor(LoadCursorW(nullptr, (hoveredIdx >= 0 && (*items)[static_cast<size_t>(hoveredIdx)].enabled) ? IDC_HAND : IDC_ARROW));
            return TRUE;
        }
        break;

    case WM_MOUSEMOVE: {
        if (!mouseInside) {
            mouseInside = true;
            TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
        }
        // Moving into a child popup cancels any pending close timer on parent
        if (parent && parent->hwnd) {
            KillTimer(parent->hwnd, kTimerSubmenuClose);
        }

        const float scale = dpi / 96.0f;
        const float mx = static_cast<float>(GET_X_LPARAM(lParam)) / scale;
        const float my = static_cast<float>(GET_Y_LPARAM(lParam)) / scale;
        int hit = HitTestItemDip(mx, my);

        if (hit != hoveredIdx) {
            hoveredIdx = hit;
            Render();

            KillTimer(hwnd, kTimerSubmenuOpen);
            KillTimer(hwnd, kTimerSubmenuClose);

            if (hit >= 0 && (*items)[static_cast<size_t>(hit)].IsSubmenu() && (*items)[static_cast<size_t>(hit)].enabled) {
                if (openSubIdx != hit) {
                    pendingSubIdx = hit;
                    SetTimer(hwnd, kTimerSubmenuOpen, 130, nullptr);
                }
            } else if (openSubIdx != -1) {
                SetTimer(hwnd, kTimerSubmenuClose, 180, nullptr);
            }
        }
        return 0;
    }

    case WM_MOUSELEAVE:
        mouseInside = false;
        KillTimer(hwnd, kTimerSubmenuOpen);
        if (hoveredIdx != -1) {
            // Keep parent submenu trigger visibly active if pointer entered child popup
            hoveredIdx = -1;
            Render();
        }
        return 0;

    case WM_TIMER:
        if (wParam == kTimerSubmenuOpen) {
            KillTimer(hwnd, kTimerSubmenuOpen);
            if (pendingSubIdx >= 0 && pendingSubIdx == hoveredIdx) {
                OpenSubmenuFor(pendingSubIdx, false);
            }
            pendingSubIdx = -1;
            return 0;
        }
        if (wParam == kTimerSubmenuClose) {
            KillTimer(hwnd, kTimerSubmenuClose);
            if (child && !child->mouseInside && hoveredIdx != openSubIdx) {
                CloseChild();
            }
            return 0;
        }
        break;

    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN: {
        const float scale = dpi / 96.0f;
        const float mx = static_cast<float>(GET_X_LPARAM(lParam)) / scale;
        const float my = static_cast<float>(GET_Y_LPARAM(lParam)) / scale;
        int hit = HitTestItemDip(mx, my);
        if (hit < 0) {
            // Clicked on transparent shadow margin outside card -> dismiss
            session->Finish(0);
            return 0;
        }
        pressedIdx = hit;
        const auto& it = (*items)[static_cast<size_t>(hit)];
        if (it.IsSubmenu() && it.enabled) {
            KillTimer(hwnd, kTimerSubmenuOpen);
            OpenSubmenuFor(hit, false);
        }
        return 0;
    }

    case WM_LBUTTONUP:
    case WM_RBUTTONUP: {
        const float scale = dpi / 96.0f;
        const float mx = static_cast<float>(GET_X_LPARAM(lParam)) / scale;
        const float my = static_cast<float>(GET_Y_LPARAM(lParam)) / scale;
        int hit = HitTestItemDip(mx, my);
        int wasPressed = pressedIdx;
        pressedIdx = -1;
        if (hit >= 0 && hit == wasPressed && static_cast<size_t>(hit) < items->size()) {
            const auto& it = (*items)[static_cast<size_t>(hit)];
            if (!it.isSeparator && it.enabled && !it.IsSubmenu() && it.id != 0) {
                session->Finish(it.id);
            }
        }
        return 0;
    }

    case WM_KEYDOWN: {
        MenuPopup* active = DeepestPopup();
        if (wParam == VK_ESCAPE) {
            if (active->parent) {
                MenuPopup* p = active->parent;
                int prevIdx = p->openSubIdx;
                p->CloseChild();
                p->hoveredIdx = prevIdx;
                p->Render();
            } else {
                session->Finish(0);
            }
            return 0;
        }
        if (wParam == VK_DOWN || wParam == VK_UP) {
            int next = active->NextSelectable(active->hoveredIdx, wParam == VK_DOWN ? +1 : -1);
            if (next >= 0) {
                active->hoveredIdx = next;
                active->Render();
            }
            return 0;
        }
        if (wParam == VK_RIGHT) {
            if (active->hoveredIdx >= 0 && static_cast<size_t>(active->hoveredIdx) < active->items->size()) {
                const auto& it = (*active->items)[static_cast<size_t>(active->hoveredIdx)];
                if (it.IsSubmenu() && it.enabled) {
                    active->OpenSubmenuFor(active->hoveredIdx, true);
                }
            }
            return 0;
        }
        if (wParam == VK_LEFT) {
            if (active->parent) {
                MenuPopup* p = active->parent;
                int prevIdx = p->openSubIdx;
                p->CloseChild();
                p->hoveredIdx = prevIdx;
                p->Render();
            }
            return 0;
        }
        if (wParam == VK_RETURN || wParam == VK_SPACE) {
            if (active->hoveredIdx >= 0 && static_cast<size_t>(active->hoveredIdx) < active->items->size()) {
                const auto& it = (*active->items)[static_cast<size_t>(active->hoveredIdx)];
                if (it.enabled) {
                    if (it.IsSubmenu()) {
                        active->OpenSubmenuFor(active->hoveredIdx, true);
                    } else if (it.id != 0) {
                        session->Finish(it.id);
                    }
                }
            }
            return 0;
        }
        return 0;
    }
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void EnsureMenuWindowClass(HINSTANCE hInst) {
    static bool registered = false;
    if (registered) return;
    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = MenuWndProc;
    wc.hInstance     = hInst;
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kMenuClassName;
    if (RegisterClassExW(&wc) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS) {
        registered = true;
    }
}

} // namespace

UINT UiContextMenu::Show(
    HINSTANCE hInst,
    HWND ownerHwnd,
    ID2D1Factory* d2dFactory,
    IDWriteFactory* dwriteFactory,
    const ThemePalette& theme,
    const std::vector<UiMenuItem>& items,
    int screenX,
    int screenY) {

    if (!d2dFactory || !dwriteFactory || items.empty()) return 0;
    EnsureMenuWindowClass(hInst ? hInst : GetModuleHandleW(nullptr));

    MenuSession session{};
    session.hInst         = hInst ? hInst : GetModuleHandleW(nullptr);
    session.ownerHwnd     = ownerHwnd;
    session.d2dFactory    = d2dFactory;
    session.dwriteFactory = dwriteFactory;
    session.theme         = theme;
    session.roundStroke   = UiDraw::CreateRoundStrokeStyle(d2dFactory);
    CreateMenuTextFormats(dwriteFactory, session.fmtLabel, session.fmtLabelMed, session.fmtShortcut);

    session.root = std::make_unique<MenuPopup>();
    session.root->session = &session;
    session.root->items   = &items;

    const bool ownerWasVisible = (ownerHwnd && IsWindowVisible(ownerHwnd) && !IsIconic(ownerHwnd));
    if (!session.root->CreateAt(screenX, screenY, true, nullptr)) {
        return 0;
    }

    MSG msg{};
    while (!session.done) {
        BOOL ret = GetMessageW(&msg, nullptr, 0, 0);
        if (ret <= 0) {
            if (ret == 0) {
                PostQuitMessage(static_cast<int>(msg.wParam));
            }
            break;
        }

        // Dismiss immediately if the user clicks or scrolls on any non-menu window of our app.
        // Destroy popup windows BEFORE dispatching the click so no ghost menu stays behind dialogs.
        if ((msg.message == WM_LBUTTONDOWN || msg.message == WM_RBUTTONDOWN ||
             msg.message == WM_MBUTTONDOWN || msg.message == WM_NCLBUTTONDOWN ||
             msg.message == WM_NCRBUTTONDOWN || msg.message == WM_MOUSEWHEEL) &&
            !session.root->ContainsHwnd(msg.hwnd)) {
            session.Finish(0);
            session.root.reset();
            if (msg.message != WM_MOUSEWHEEL) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            break;
        }

        TranslateMessage(&msg);
        DispatchMessageW(&msg);

        if (!session.root || !session.root->hwnd || !IsWindow(session.root->hwnd)) {
            break;
        }
    }

    UINT result = session.chosenCmd;
    session.root.reset(); // Immediately destroys all menu HWNDs & releases D2D/GDI surfaces!

    if (ownerWasVisible && ownerHwnd && IsWindow(ownerHwnd)) {
        SetFocus(ownerHwnd);
    }
    return result;
}

void UiContextMenu::MeasureCardDip(
    IDWriteFactory* dwriteFactory,
    const std::vector<UiMenuItem>& items,
    float& outCardW,
    float& outCardH) {
    ComPtr<IDWriteTextFormat> fmtL, fmtM, fmtS;
    CreateMenuTextFormats(dwriteFactory, fmtL, fmtM, fmtS);
    MenuLayoutMetrics lay = ComputeMenuLayout(dwriteFactory, fmtL.Get(), fmtS.Get(), items);
    outCardW = lay.cardW;
    outCardH = lay.cardH;
}

void UiContextMenu::RenderPreview(
    ID2D1RenderTarget* rt,
    ID2D1Factory* d2dFactory,
    IDWriteFactory* dwriteFactory,
    const ThemePalette& theme,
    const std::vector<UiMenuItem>& items,
    float originX,
    float originY,
    int hoveredIdx) {
    if (!rt || !d2dFactory || !dwriteFactory || items.empty()) return;
    ComPtr<IDWriteTextFormat> fmtL, fmtM, fmtS;
    CreateMenuTextFormats(dwriteFactory, fmtL, fmtM, fmtS);
    ComPtr<ID2D1StrokeStyle> stroke = UiDraw::CreateRoundStrokeStyle(d2dFactory);
    ComPtr<ID2D1SolidColorBrush> brush;
    if (FAILED(rt->CreateSolidColorBrush(theme.textPrimary, brush.GetAddressOf())) || !brush) return;

    MenuLayoutMetrics lay = ComputeMenuLayout(dwriteFactory, fmtL.Get(), fmtS.Get(), items);
    DrawMenuCardToTarget(
        rt, d2dFactory, brush.Get(), stroke.Get(),
        fmtL.Get(), fmtM.Get(), fmtS.Get(),
        theme, items, lay,
        originX + kShadowPad, originY + kShadowPad,
        hoveredIdx, -1);
}
