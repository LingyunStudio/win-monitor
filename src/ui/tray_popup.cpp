#include "ui/tray_popup.h"
#include "ui/ui_drawing.h"
#include "core/i18n.h"
#include <algorithm>
#include <cmath>
#include <cwchar>

namespace {

constexpr wchar_t  kTrayPopupClassName[] = L"WinMonitor_TrayPopupWnd";
constexpr UINT_PTR kTimerTrayFade        = 201;
constexpr DWORD    kFadeDurationMs       = 100;

constexpr float kShadowPad    = 12.0f;
constexpr float kCornerRadius = 10.5f;
constexpr float kCardW        = 244.0f;
constexpr float kCardH        = 144.0f;
constexpr float kPadX         = 15.0f;
constexpr float kRowH         = 24.0f;

bool HasFontFamily(IDWriteFactory* factory, const wchar_t* familyName) noexcept {
    if (!factory || !familyName) return false;
    ComPtr<IDWriteFontCollection> sysFonts;
    if (FAILED(factory->GetSystemFontCollection(sysFonts.GetAddressOf())) || !sysFonts) return false;
    UINT32 idx = 0;
    BOOL exists = FALSE;
    return SUCCEEDED(sysFonts->FindFamilyName(familyName, &idx, &exists)) && exists;
}

const wchar_t* PickUiFont(IDWriteFactory* factory, uint8_t langIdx) noexcept {
    switch (langIdx) {
    case 0: return L"Microsoft YaHei UI";
    case 1: return L"Microsoft JhengHei UI";
    case 3: return L"Yu Gothic UI";
    default:
        return HasFontFamily(factory, L"Segoe UI Variable Text") ? L"Segoe UI Variable Text" : L"Segoe UI";
    }
}

const wchar_t* PickMetricFont(IDWriteFactory* factory) noexcept {
    return HasFontFamily(factory, L"Segoe UI Variable Text") ? L"Segoe UI Variable Text" : L"Segoe UI";
}

struct PopupFonts {
    ComPtr<IDWriteTextFormat> title;
    ComPtr<IDWriteTextFormat> label;
    ComPtr<IDWriteTextFormat> value;
    ComPtr<IDWriteTextFormat> detail;
};

void BuildPopupFonts(IDWriteFactory* factory, PopupFonts& out) {
    if (!factory) return;
    const wchar_t* locale   = I18n::GetLocaleName();
    const uint8_t  langIdx  = I18n::ActiveLangIndex();
    const wchar_t* uiFont     = PickUiFont(factory, langIdx);
    const wchar_t* metricFont = PickMetricFont(factory);

    auto makeFmt = [&](const wchar_t* family, DWRITE_FONT_WEIGHT weight, float sz, ComPtr<IDWriteTextFormat>& dst) {
        dst.Reset();
        factory->CreateTextFormat(family, nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
                                  DWRITE_FONT_STRETCH_NORMAL, sz, locale, dst.GetAddressOf());
        if (!dst) {
            factory->CreateTextFormat(L"Segoe UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
                                      DWRITE_FONT_STRETCH_NORMAL, sz, locale, dst.GetAddressOf());
        }
        if (dst) {
            dst->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            DWRITE_TRIMMING trim{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
            ComPtr<IDWriteInlineObject> ellipsis;
            factory->CreateEllipsisTrimmingSign(dst.Get(), ellipsis.GetAddressOf());
            dst->SetTrimming(&trim, ellipsis.Get());
        }
    };

    makeFmt(uiFont,     DWRITE_FONT_WEIGHT_SEMI_BOLD, 12.6f, out.title);
    makeFmt(uiFont,     DWRITE_FONT_WEIGHT_NORMAL,    12.2f, out.label);
    makeFmt(metricFont, DWRITE_FONT_WEIGHT_SEMI_BOLD, 12.6f, out.value);
    makeFmt(metricFont, DWRITE_FONT_WEIGHT_NORMAL,    11.4f, out.detail);
}

float MeasureDipW(IDWriteFactory* factory, IDWriteTextFormat* fmt, std::wstring_view text, float maxW) {
    if (!factory || !fmt || text.empty() || maxW <= 0.0f) return 0.0f;
    ComPtr<IDWriteTextLayout> layout;
    if (FAILED(factory->CreateTextLayout(
            text.data(), static_cast<UINT32>(text.size()), fmt, maxW, 28.0f, layout.GetAddressOf())) || !layout) {
        return static_cast<float>(text.size()) * 6.5f;
    }
    DWRITE_TEXT_METRICS tm{};
    layout->GetMetrics(&tm);
    return std::ceil(tm.widthIncludingTrailingWhitespace);
}

void DrawSimpleTrayTooltip(
    ID2D1RenderTarget* rt,
    IDWriteFactory* dwriteFactory,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    const PopupFonts& f,
    const ThemePalette& theme,
    const TrayPopupData& data,
    float cardL,
    float cardT) {

    const D2D1_RECT_F rcCard = D2D1::RectF(cardL, cardT, cardL + kCardW, cardT + kCardH);

    // 1. Subtle ambient elevation shadow (matches UiContextMenu softness)
    struct ShadowPass { float spread; float dy; float lightA; float darkA; };
    constexpr ShadowPass kPasses[3] = {
        { 7.0f, 3.4f, 0.025f, 0.14f },
        { 3.8f, 1.8f, 0.036f, 0.20f },
        { 1.3f, 0.6f, 0.046f, 0.24f }
    };
    for (const auto& sp : kPasses) {
        brush->SetColor(ColorHex(0x0F172A, theme.isDark ? sp.darkA : sp.lightA));
        D2D1_RECT_F sr = D2D1::RectF(
            rcCard.left - sp.spread, rcCard.top - sp.spread * 0.70f + sp.dy,
            rcCard.right + sp.spread, rcCard.bottom + sp.spread * 0.88f + sp.dy);
        rt->FillRoundedRectangle(
            D2D1::RoundedRect(sr, kCornerRadius + sp.spread * 0.45f, kCornerRadius + sp.spread * 0.45f),
            brush);
    }

    // 2. Crisp opaque themed surface + delicate 1px hairline border
    brush->SetColor(theme.bgSurface);
    rt->FillRoundedRectangle(D2D1::RoundedRect(rcCard, kCornerRadius, kCornerRadius), brush);
    D2D1_COLOR_F cardBrd = theme.isDark ? theme.borderStrong : theme.borderSubtle;
    if (!theme.isDark) cardBrd.a = std::max(cardBrd.a, 0.105f);
    brush->SetColor(cardBrd);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rcCard), kCornerRadius, kCornerRadius), brush, 1.0f);

    auto drawText = [&](IDWriteTextFormat* fmt, std::wstring_view txt, const D2D1_RECT_F& rc,
                        const D2D1_COLOR_F& col, DWRITE_TEXT_ALIGNMENT align) {
        if (!fmt || txt.empty()) return;
        fmt->SetTextAlignment(align);
        fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush->SetColor(col);
        rt->DrawTextW(txt.data(), static_cast<UINT32>(txt.size()), fmt, rc, brush);
    };

    const float xL = cardL + kPadX;
    const float xR = rcCard.right - kPadX;
    const float iconCX = xL + 4.5f;
    const float labelX = xL + 16.0f;
    float y = cardT + 9.0f;

    // 3. Title: signature live status dot + WinMonitor + subtle divider
    brush->SetColor(theme.green);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(iconCX, y + 10.0f), 2.8f, 2.8f), brush);
    drawText(f.title.Get(), L"WinMonitor", D2D1::RectF(labelX, y, xR, y + 20.0f),
             theme.textPrimary, DWRITE_TEXT_ALIGNMENT_LEADING);
    y += 25.0f;
    const float sepY = std::floor(y) + 0.5f;
    brush->SetColor(theme.borderSubtle);
    rt->DrawLine(D2D1::Point2F(xL, sepY), D2D1::Point2F(xR, sepY), brush, 1.0f);
    y += 6.0f;

    // 4. Four crisp, laser-aligned rows (unified indicator column + right-aligned tabular values)
    // Row 1: CPU
    {
        const float cy = y + kRowH * 0.5f;
        brush->SetColor(theme.chartBlue);
        rt->FillRoundedRectangle(D2D1::RoundedRect(
            D2D1::RectF(iconCX - 1.5f, cy - 5.0f, iconCX + 1.5f, cy + 5.0f), 1.5f, 1.5f), brush);
        drawText(f.label.Get(), L"CPU", D2D1::RectF(labelX, y, labelX + 64.0f, y + kRowH),
                 theme.textSecondary, DWRITE_TEXT_ALIGNMENT_LEADING);
        std::wstring cpuStr = FormatPercent(data.sys.totalCpuPercent, data.showDecimals);
        D2D1_COLOR_F cpuCol = (data.sys.totalCpuPercent >= 85.0) ? theme.red : theme.textPrimary;
        drawText(f.value.Get(), cpuStr, D2D1::RectF(labelX + 64.0f, y, xR, y + kRowH),
                 cpuCol, DWRITE_TEXT_ALIGNMENT_TRAILING);
        y += kRowH;
    }

    // Row 2: Memory (muted GB capacity on the left, bold percentage aligned on the right edge)
    {
        const float cy = y + kRowH * 0.5f;
        brush->SetColor(theme.purple);
        rt->FillRoundedRectangle(D2D1::RoundedRect(
            D2D1::RectF(iconCX - 1.5f, cy - 5.0f, iconCX + 1.5f, cy + 5.0f), 1.5f, 1.5f), brush);
        const wchar_t* memLbl = I18n::Tr(I18n::S::OvMemShort);
        drawText(f.label.Get(), memLbl, D2D1::RectF(labelX, y, labelX + 44.0f, y + kRowH),
                 theme.textSecondary, DWRITE_TEXT_ALIGNMENT_LEADING);

        std::wstring memPct = FormatPercent(data.sys.memUsagePercent, data.showDecimals);
        D2D1_COLOR_F memCol = (data.sys.memUsagePercent >= 88.0) ? theme.red : theme.textPrimary;

        if (data.sys.memTotalBytes > 0) {
            const float pctW = MeasureDipW(dwriteFactory, f.value.Get(), memPct, 72.0f);
            drawText(f.value.Get(), memPct, D2D1::RectF(xR - pctW - 2.0f, y, xR, y + kRowH),
                     memCol, DWRITE_TEXT_ALIGNMENT_TRAILING);

            wchar_t gbBuf[48]{};
            double usedGb  = static_cast<double>(data.sys.memUsedBytes)  / (1024.0 * 1024.0 * 1024.0);
            double totalGb = static_cast<double>(data.sys.memTotalBytes) / (1024.0 * 1024.0 * 1024.0);
            std::swprintf(gbBuf, 48, L"%.1f/%.1f GB", usedGb, totalGb);
            drawText(f.detail.Get(), gbBuf, D2D1::RectF(labelX + 44.0f, y + 0.5f, xR - pctW - 10.0f, y + kRowH + 0.5f),
                     theme.textMuted, DWRITE_TEXT_ALIGNMENT_TRAILING);
        } else {
            drawText(f.value.Get(), memPct, D2D1::RectF(labelX + 44.0f, y, xR, y + kRowH),
                     memCol, DWRITE_TEXT_ALIGNMENT_TRAILING);
        }
        y += kRowH;
    }

    // Row 3: Download
    {
        const float cy = y + kRowH * 0.5f;
        UiDraw::DrawIconArrowVertical(rt, brush, roundStroke, iconCX, cy, 4.2f, true, theme.green);
        drawText(f.label.Get(), I18n::Tr(I18n::S::OvDown), D2D1::RectF(labelX, y, labelX + 76.0f, y + kRowH),
                 theme.textSecondary, DWRITE_TEXT_ALIGNMENT_LEADING);
        std::wstring dnStr = FormatCompactRate(data.sys.netRecvBytesPerSec, data.netUnitMode);
        drawText(f.value.Get(), dnStr, D2D1::RectF(labelX + 76.0f, y, xR, y + kRowH),
                 theme.textPrimary, DWRITE_TEXT_ALIGNMENT_TRAILING);
        y += kRowH;
    }

    // Row 4: Upload
    {
        const float cy = y + kRowH * 0.5f;
        UiDraw::DrawIconArrowVertical(rt, brush, roundStroke, iconCX, cy, 4.2f, false, theme.amber);
        drawText(f.label.Get(), I18n::Tr(I18n::S::OvUp), D2D1::RectF(labelX, y, labelX + 76.0f, y + kRowH),
                 theme.textSecondary, DWRITE_TEXT_ALIGNMENT_LEADING);
        std::wstring upStr = FormatCompactRate(data.sys.netSendBytesPerSec, data.netUnitMode);
        drawText(f.value.Get(), upStr, D2D1::RectF(labelX + 76.0f, y, xR, y + kRowH),
                 theme.textPrimary, DWRITE_TEXT_ALIGNMENT_TRAILING);
    }
}

} // namespace

TrayPopupWindow::~TrayPopupWindow() {
    Destroy();
}

void TrayPopupWindow::ComputeCardDipSize(float& outCardW, float& outCardH) noexcept {
    outCardW = kCardW;
    outCardH = kCardH;
}

bool TrayPopupWindow::Init(HINSTANCE hInst, ID2D1Factory* d2dFactory, IDWriteFactory* dwriteFactory) {
    hInst_         = hInst;
    d2dFactory_    = d2dFactory;
    dwriteFactory_ = dwriteFactory;
    roundStroke_   = UiDraw::CreateRoundStrokeStyle(d2dFactory_);

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = TrayPopupWindow::WndProc;
    wc.hInstance     = hInst;
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kTrayPopupClassName;
    RegisterClassExW(&wc);
    return true;
}

void TrayPopupWindow::Destroy() {
    Hide();
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
    fmtTitle_.Reset();
    fmtLabel_.Reset();
    fmtValue_.Reset();
    fmtDetail_.Reset();
    roundStroke_.Reset();
}

bool TrayPopupWindow::EnsureWindow() {
    if (hwnd_) return true;
    if (!hInst_) return false;
    hwnd_ = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
        kTrayPopupClassName,
        L"",
        WS_POPUP,
        0, 0, 1, 1,
        nullptr, nullptr, hInst_, this);
    return hwnd_ != nullptr;
}

void TrayPopupWindow::CreateTextFormats() {
    if (!dwriteFactory_) return;
    activeLangIdx_ = I18n::ActiveLangIndex();
    PopupFonts f{};
    BuildPopupFonts(dwriteFactory_, f);
    fmtTitle_  = f.title;
    fmtLabel_  = f.label;
    fmtValue_  = f.value;
    fmtDetail_ = f.detail;
}

bool TrayPopupWindow::EnsureLayeredSurface(uint32_t pxW, uint32_t pxH, float dpi) {
    if (pxW == 0 || pxH == 0 || !d2dFactory_) return false;
    if (dcRt_ && hBmp_ && memDc_ && surfW_ == pxW && surfH_ == pxH && std::abs(surfDpi_ - dpi) < 0.1f) {
        return true;
    }
    DiscardDeviceResources();

    D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        dpi, dpi);
    if (FAILED(d2dFactory_->CreateDCRenderTarget(&props, dcRt_.GetAddressOf())) || !dcRt_) {
        return false;
    }
    dcRt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    dcRt_->CreateSolidColorBrush(ColorHex(0xFFFFFF), brush_.GetAddressOf());

    HDC scr = GetDC(nullptr);
    memDc_ = CreateCompatibleDC(scr);
    ReleaseDC(nullptr, scr);
    if (!memDc_) {
        DiscardDeviceResources();
        return false;
    }

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth       = static_cast<LONG>(pxW);
    bmi.bmiHeader.biHeight      = -static_cast<LONG>(pxH);
    bmi.bmiHeader.biPlanes      = 1;
    bmi.bmiHeader.biBitCount    = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    hBmp_ = CreateDIBSection(memDc_, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!hBmp_) {
        DiscardDeviceResources();
        return false;
    }
    oldBmp_  = SelectObject(memDc_, hBmp_);
    surfW_   = pxW;
    surfH_   = pxH;
    surfDpi_ = dpi;
    return static_cast<bool>(brush_);
}

void TrayPopupWindow::DiscardDeviceResources() {
    brush_.Reset();
    dcRt_.Reset();
    if (memDc_) {
        if (oldBmp_) {
            SelectObject(memDc_, oldBmp_);
            oldBmp_ = nullptr;
        }
        if (hBmp_) {
            DeleteObject(hBmp_);
            hBmp_ = nullptr;
        }
        DeleteDC(memDc_);
        memDc_ = nullptr;
    }
    surfW_   = 0;
    surfH_   = 0;
    surfDpi_ = 96.0f;
}

void TrayPopupWindow::PositionNearAnchor(
    const RECT& iconRect,
    bool hasIconRect,
    POINT fallbackCursor,
    uint32_t& outPxW,
    uint32_t& outPxH,
    float& outDpi) {

    POINT anchorPt = fallbackCursor;
    if (hasIconRect && iconRect.right > iconRect.left && iconRect.bottom > iconRect.top) {
        anchorPt.x = (iconRect.left + iconRect.right) / 2;
        anchorPt.y = (iconRect.top + iconRect.bottom) / 2;
    }

    SetWindowPos(hwnd_, HWND_TOPMOST, anchorPt.x, anchorPt.y, 0, 0,
                 SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOREDRAW);
    UINT dpi = GetDpiForWindow(hwnd_);
    if (dpi < 96) dpi = GetDpiForSystem();
    outDpi = static_cast<float>(dpi);
    const float scale = outDpi / 96.0f;

    const float totalDipW = kCardW + kShadowPad * 2.0f;
    const float totalDipH = kCardH + kShadowPad * 2.0f;
    outPxW = static_cast<uint32_t>(std::max<int>(1, static_cast<int>(totalDipW * scale + 0.5f)));
    outPxH = static_cast<uint32_t>(std::max<int>(1, static_cast<int>(totalDipH * scale + 0.5f)));

    const int padPx   = static_cast<int>(kShadowPad * scale + 0.5f);
    const int cardPxW = static_cast<int>(outPxW) - padPx * 2;
    const int cardPxH = static_cast<int>(outPxH) - padPx * 2;
    const int gapPx   = static_cast<int>(8.0f * scale + 0.5f);
    const int edgePx  = static_cast<int>(8.0f * scale + 0.5f);

    HMONITOR hMon = MonitorFromPoint(anchorPt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    RECT monRc{}, workRc{};
    if (hMon && GetMonitorInfoW(hMon, &mi)) {
        monRc  = mi.rcMonitor;
        workRc = mi.rcWork;
    } else {
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &workRc, 0);
        monRc = workRc;
    }

    int cardX = anchorPt.x - cardPxW / 2;
    int cardY = 0;

    if (hasIconRect && iconRect.right > iconRect.left && iconRect.bottom > iconRect.top) {
        const bool taskbarAtLeft   = (workRc.left > monRc.left && iconRect.right <= workRc.left + 8);
        const bool taskbarAtRight  = (workRc.right < monRc.right && iconRect.left >= workRc.right - 8);
        const bool taskbarAtTop    = (workRc.top > monRc.top && iconRect.bottom <= workRc.top + 8);
        const bool taskbarAtBottom = (workRc.bottom < monRc.bottom && iconRect.top >= workRc.bottom - 8);

        if (taskbarAtBottom) {
            cardY = std::min<int>(iconRect.top, workRc.bottom) - gapPx - cardPxH;
        } else if (taskbarAtTop) {
            cardY = std::max<int>(iconRect.bottom, workRc.top) + gapPx;
        } else if (taskbarAtLeft) {
            cardX = std::max<int>(iconRect.right, workRc.left) + gapPx;
            cardY = anchorPt.y - cardPxH / 2;
        } else if (taskbarAtRight) {
            cardX = std::min<int>(iconRect.left, workRc.right) - gapPx - cardPxW;
            cardY = anchorPt.y - cardPxH / 2;
        } else {
            if (iconRect.top - gapPx - cardPxH >= monRc.top + edgePx) {
                cardY = iconRect.top - gapPx - cardPxH;
            } else {
                cardY = iconRect.bottom + gapPx;
            }
        }
    } else {
        if (anchorPt.y - gapPx - cardPxH >= workRc.top + edgePx) {
            cardY = anchorPt.y - gapPx - cardPxH;
        } else {
            cardY = anchorPt.y + gapPx + 12;
        }
    }

    const int minCardX = monRc.left + edgePx;
    const int maxCardX = std::max<int>(minCardX, monRc.right - edgePx - cardPxW);
    const int minCardY = monRc.top + edgePx;
    const int maxCardY = std::max<int>(minCardY, monRc.bottom - edgePx - cardPxH);
    cardX = std::clamp<int>(cardX, minCardX, maxCardX);
    cardY = std::clamp<int>(cardY, minCardY, maxCardY);

    winPos_.x = cardX - padPx;
    winPos_.y = cardY - padPx;
}

void TrayPopupWindow::PresentCurrentBuffer(BYTE alpha) {
    if (!hwnd_ || !memDc_ || surfW_ == 0 || surfH_ == 0) return;
    currentAlpha_ = alpha;
    POINT ptDst{ winPos_.x, winPos_.y };
    SIZE  szWnd{ static_cast<LONG>(surfW_), static_cast<LONG>(surfH_) };
    POINT ptSrc{ 0, 0 };
    BLENDFUNCTION bf{};
    bf.BlendOp             = AC_SRC_OVER;
    bf.BlendFlags          = 0;
    bf.SourceConstantAlpha = alpha;
    bf.AlphaFormat         = AC_SRC_ALPHA;
    UpdateLayeredWindow(hwnd_, nullptr, &ptDst, &szWnd, memDc_, &ptSrc, 0, &bf, ULW_ALPHA);
}

void TrayPopupWindow::RenderAndPresent(BYTE alpha) {
    if (!hwnd_ || !dcRt_ || !brush_ || !memDc_) return;
    if (activeLangIdx_ != I18n::ActiveLangIndex() || !fmtTitle_) {
        CreateTextFormats();
    }

    RECT bindRc{ 0, 0, static_cast<LONG>(surfW_), static_cast<LONG>(surfH_) };
    if (FAILED(dcRt_->BindDC(memDc_, &bindRc))) return;

    dcRt_->BeginDraw();
    dcRt_->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));
    PopupFonts f{ fmtTitle_, fmtLabel_, fmtValue_, fmtDetail_ };
    DrawSimpleTrayTooltip(dcRt_.Get(), dwriteFactory_, brush_.Get(), roundStroke_.Get(),
                          f, theme_, data_, kShadowPad, kShadowPad);
    HRESULT hr = dcRt_->EndDraw();
    if (hr == D2DERR_RECREATE_TARGET) {
        DiscardDeviceResources();
        return;
    }

    PresentCurrentBuffer(alpha);
}

void TrayPopupWindow::ShowOrUpdate(
    const RECT& iconRect,
    bool hasIconRect,
    POINT fallbackCursor,
    const ThemePalette& theme,
    const TrayPopupData& data) {
    if (!d2dFactory_ || !dwriteFactory_ || !EnsureWindow()) return;

    const bool wasVisible = visible_;
    theme_ = theme;
    data_  = data;

    uint32_t pxW = 0, pxH = 0;
    float dpi = 96.0f;
    PositionNearAnchor(iconRect, hasIconRect, fallbackCursor, pxW, pxH, dpi);
    if (!EnsureLayeredSurface(pxW, pxH, dpi)) return;

    if (!wasVisible) {
        visible_       = true;
        fadingIn_      = true;
        fadeStartTick_ = GetTickCount64();
        RenderAndPresent(80);
        ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
        SetWindowPos(hwnd_, HWND_TOPMOST, winPos_.x, winPos_.y,
                     static_cast<int>(pxW), static_cast<int>(pxH),
                     SWP_NOACTIVATE | SWP_SHOWWINDOW);
        SetTimer(hwnd_, kTimerTrayFade, 16, nullptr);
    } else {
        RenderAndPresent(fadingIn_ ? currentAlpha_ : 255);
        SetWindowPos(hwnd_, HWND_TOPMOST, winPos_.x, winPos_.y,
                     static_cast<int>(pxW), static_cast<int>(pxH),
                     SWP_NOACTIVATE);
    }
}

void TrayPopupWindow::UpdateIfVisible(const ThemePalette& theme, const TrayPopupData& data) {
    if (!visible_ || !hwnd_) return;
    theme_ = theme;
    data_  = data;
    RenderAndPresent(fadingIn_ ? currentAlpha_ : 255);
}

void TrayPopupWindow::Hide() {
    if (hwnd_) {
        if (fadingIn_) {
            KillTimer(hwnd_, kTimerTrayFade);
            fadingIn_ = false;
        }
        if (visible_ || IsWindowVisible(hwnd_)) {
            ShowWindow(hwnd_, SW_HIDE);
        }
    }
    visible_      = false;
    currentAlpha_ = 255;
    DiscardDeviceResources();
}

LRESULT CALLBACK TrayPopupWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    TrayPopupWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        const auto* cs = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        self = static_cast<TrayPopupWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<TrayPopupWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->HandleMessage(msg, wParam, lParam) : DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT TrayPopupWindow::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_TIMER && wParam == kTimerTrayFade) {
        if (!visible_ || !fadingIn_) {
            KillTimer(hwnd_, kTimerTrayFade);
            fadingIn_ = false;
            return 0;
        }
        ULONGLONG elapsed = GetTickCount64() - fadeStartTick_;
        float t = std::clamp(static_cast<float>(elapsed) / static_cast<float>(kFadeDurationMs), 0.0f, 1.0f);
        float ease = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
        BYTE alpha = static_cast<BYTE>(80.0f + ease * 175.0f + 0.5f);
        if (t >= 1.0f) {
            alpha = 255;
            fadingIn_ = false;
            KillTimer(hwnd_, kTimerTrayFade);
        }
        PresentCurrentBuffer(alpha);
        return 0;
    }
    if (msg == WM_MOUSEACTIVATE) {
        return MA_NOACTIVATE;
    }
    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}

void TrayPopupWindow::RenderPreview(
    ID2D1RenderTarget* rt,
    ID2D1Factory* d2dFactory,
    IDWriteFactory* dwriteFactory,
    const ThemePalette& theme,
    const TrayPopupData& data,
    float originX,
    float originY) {
    if (!rt || !d2dFactory || !dwriteFactory) return;
    ComPtr<ID2D1SolidColorBrush> brush;
    rt->CreateSolidColorBrush(theme.textPrimary, brush.GetAddressOf());
    if (!brush) return;
    ComPtr<ID2D1StrokeStyle> roundStroke = UiDraw::CreateRoundStrokeStyle(d2dFactory);
    PopupFonts f{};
    BuildPopupFonts(dwriteFactory, f);
    DrawSimpleTrayTooltip(rt, dwriteFactory, brush.Get(), roundStroke.Get(), f, theme, data, originX, originY);
}
