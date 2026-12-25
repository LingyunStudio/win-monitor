#include "ui/main_window/release_notes_dialog.h"
#include "ui/ui_drawing.h"
#include "core/i18n.h"
#include "core/version.h"
#include "resources/resource.h"
#include <dwrite_1.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <windowsx.h>
#include <cmath>

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWA_CAPTION_COLOR
#define DWMWA_CAPTION_COLOR 35
#endif

namespace {

constexpr wchar_t kReleaseDlgClassName[] = L"WinMonitor_ReleaseNotesDlg";

struct NoteSpan {
    UINT32 start = 0;
    UINT32 len   = 0;
    bool   isHeading = false;
    bool   isBold    = false;
    float  fontSize  = 0.0f;
};

static D2D1_COLOR_F ContrastFg(const D2D1_COLOR_F& bg) noexcept {
    float lum = 0.299f * bg.r + 0.587f * bg.g + 0.114f * bg.b;
    return (lum > 0.58f) ? ColorHex(0x111317) : ColorHex(0xFFFFFF);
}

static bool HitRectDip(const D2D1_RECT_F& r, float x, float y) noexcept {
    return r.right > r.left && r.bottom > r.top && x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

// Lightweight GitHub Release Markdown -> clean plain text + DirectWrite style spans
static void FormatReleaseNotesMarkdown(std::wstring_view raw, std::wstring& outText, std::vector<NoteSpan>& outSpans) {
    outText.clear();
    outSpans.clear();
    outText.reserve(raw.size());

    auto appendInline = [&](std::wstring_view line, bool heading, float headingSize) {
        const UINT32 lineStart = static_cast<UINT32>(outText.size());
        size_t i = 0;
        while (i < line.size()) {
            // Bold: **text**
            if (i + 1 < line.size() && line[i] == L'*' && line[i + 1] == L'*') {
                size_t end = line.find(L"**", i + 2);
                if (end != std::wstring_view::npos && end > i + 2) {
                    UINT32 spStart = static_cast<UINT32>(outText.size());
                    for (size_t k = i + 2; k < end; ++k) {
                        if (line[k] != L'`') outText.push_back(line[k]);
                    }
                    UINT32 spLen = static_cast<UINT32>(outText.size()) - spStart;
                    if (spLen > 0) outSpans.push_back({ spStart, spLen, false, true, 0.0f });
                    i = end + 2;
                    continue;
                }
            }
            // Inline code: `code`
            if (line[i] == L'`') {
                size_t end = line.find(L'`', i + 1);
                if (end != std::wstring_view::npos && end > i + 1) {
                    UINT32 spStart = static_cast<UINT32>(outText.size());
                    outText.append(line.substr(i + 1, end - (i + 1)));
                    UINT32 spLen = static_cast<UINT32>(outText.size()) - spStart;
                    if (spLen > 0) outSpans.push_back({ spStart, spLen, false, true, 0.0f });
                    i = end + 1;
                    continue;
                }
            }
            // Markdown link: [label](url) -> label
            if (line[i] == L'[') {
                size_t closeBr = line.find(L']', i + 1);
                if (closeBr != std::wstring_view::npos && closeBr + 1 < line.size() && line[closeBr + 1] == L'(') {
                    size_t closePar = line.find(L')', closeBr + 2);
                    if (closePar != std::wstring_view::npos) {
                        outText.append(line.substr(i + 1, closeBr - (i + 1)));
                        i = closePar + 1;
                        continue;
                    }
                }
            }
            outText.push_back(line[i++]);
        }
        if (heading) {
            UINT32 len = static_cast<UINT32>(outText.size()) - lineStart;
            if (len > 0) outSpans.push_back({ lineStart, len, true, true, headingSize });
        }
    };

    bool prevBlank = true;
    size_t pos = 0;
    while (pos < raw.size()) {
        size_t eol = raw.find(L'\n', pos);
        if (eol == std::wstring_view::npos) eol = raw.size();
        std::wstring_view line = raw.substr(pos, eol - pos);
        if (!line.empty() && line.back() == L'\r') line.remove_suffix(1);
        pos = (eol < raw.size()) ? (eol + 1) : raw.size();

        while (!line.empty() && (line.back() == L' ' || line.back() == L'\t')) line.remove_suffix(1);
        size_t lead = 0;
        while (lead < line.size() && (line[lead] == L' ' || line[lead] == L'\t')) ++lead;
        std::wstring_view trimmed = line.substr(lead);

        bool isHr = false;
        if (trimmed.size() >= 3) {
            wchar_t ch = trimmed[0];
            if (ch == L'-' || ch == L'*' || ch == L'_') {
                isHr = true;
                for (wchar_t c : trimmed) {
                    if (c != ch && c != L' ') { isHr = false; break; }
                }
            }
        }
        if (trimmed.empty() || isHr) {
            if (!prevBlank && !outText.empty()) {
                outText.push_back(L'\n');
                prevBlank = true;
            }
            continue;
        }

        if (!outText.empty() && outText.back() != L'\n') {
            outText.push_back(L'\n');
        }

        if (trimmed[0] == L'#') {
            size_t hLevel = 0;
            while (hLevel < trimmed.size() && hLevel < 4 && trimmed[hLevel] == L'#') ++hLevel;
            if (hLevel < trimmed.size() && trimmed[hLevel] == L' ') {
                std::wstring_view hText = trimmed.substr(hLevel + 1);
                while (!hText.empty() && hText.front() == L' ') hText.remove_prefix(1);
                if (!hText.empty()) {
                    // Skip top-level release title ("## WinMonitor v1.7.0") since the dialog header already presents it
                    if (outText.empty() && hLevel <= 2 && ContainsIgnoreCase(hText, L"WinMonitor")) {
                        continue;
                    }
                    if (!outText.empty()) {
                        UINT32 spPos = static_cast<UINT32>(outText.size());
                        outText.push_back(L'\n');
                        outSpans.push_back({ spPos, 1, false, false, 6.0f });
                    }
                    float sz = (hLevel <= 2) ? 14.0f : 13.0f;
                    appendInline(hText, true, sz);
                    prevBlank = false;
                }
                continue;
            }
        }

        if (trimmed.size() >= 2 && (trimmed[0] == L'-' || trimmed[0] == L'*') && trimmed[1] == L' ') {
            outText.append((lead >= 2) ? L"    ◦  " : L"•  ");
            appendInline(trimmed.substr(2), false, 0.0f);
            prevBlank = false;
            continue;
        }

        appendInline(trimmed, false, 0.0f);
        prevBlank = false;
    }

    while (!outText.empty() && (outText.back() == L'\n' || outText.back() == L' ')) {
        outText.pop_back();
    }
}

} // namespace

ReleaseNotesDialog::~ReleaseNotesDialog() {
    Close();
}

void ReleaseNotesDialog::Close() {
    if (hwnd_) {
        HWND h = hwnd_;
        hwnd_ = nullptr;
        DestroyWindow(h);
    }
    DiscardDeviceResources();
    notesLayout_.Reset();
    cachedRawNotes_.clear();
    cachedRawNotes_.shrink_to_fit();
}

void ReleaseNotesDialog::DiscardDeviceResources() {
    brush_.Reset();
    hwndRt_.Reset();
}

void ReleaseNotesDialog::CreateTextFormats() {
    if (!dwriteFactory_) return;
    const wchar_t* locale = I18n::GetLocaleName();
    activeLangIdx_ = I18n::ActiveLangIndex();

    auto makeFmt = [&](const wchar_t* font, DWRITE_FONT_WEIGHT weight, float sz, bool wrap, ComPtr<IDWriteTextFormat>& out) {
        out.Reset();
        dwriteFactory_->CreateTextFormat(
            font, nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
            sz, locale, out.GetAddressOf());
        if (!out) {
            dwriteFactory_->CreateTextFormat(
                L"Segoe UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                sz, locale, out.GetAddressOf());
        }
        if (out) {
            out->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
            if (!wrap) {
                DWRITE_TRIMMING trim{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
                ComPtr<IDWriteInlineObject> ellipsis;
                dwriteFactory_->CreateEllipsisTrimmingSign(out.Get(), ellipsis.GetAddressOf());
                out->SetTrimming(&trim, ellipsis.Get());
            }
        }
    };

    const wchar_t* uiFont   = UiDraw::PickUiFontFamily(dwriteFactory_, activeLangIdx_);
    const wchar_t* dispFont = UiDraw::PickDisplayFontFamily(dwriteFactory_, activeLangIdx_);

    makeFmt(dispFont, DWRITE_FONT_WEIGHT_SEMI_BOLD, 17.5f, false, fmtTitle_);
    makeFmt(uiFont,   DWRITE_FONT_WEIGHT_MEDIUM,    11.8f, false, fmtSub_);
    makeFmt(uiFont,   DWRITE_FONT_WEIGHT_NORMAL,    12.6f, true,  fmtBody_);
    makeFmt(uiFont,   DWRITE_FONT_WEIGHT_MEDIUM,    12.2f, false, fmtBtn_);
    if (fmtBody_) {
        fmtBody_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtBody_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
        fmtBody_->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_PROPORTIONAL, 1.56f, 0.80f);
    }
    notesLayout_.Reset();
}

void ReleaseNotesDialog::ApplyChrome() {
    if (!hwnd_) return;
    BOOL dark = theme_.isDark ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd_, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    DWORD corner = 2; // DWMWCP_ROUND
    DwmSetWindowAttribute(hwnd_, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
    COLORREF capCol = RGB(
        static_cast<BYTE>(std::clamp(theme_.bgWindow.r * 255.0f + 0.5f, 0.0f, 255.0f)),
        static_cast<BYTE>(std::clamp(theme_.bgWindow.g * 255.0f + 0.5f, 0.0f, 255.0f)),
        static_cast<BYTE>(std::clamp(theme_.bgWindow.b * 255.0f + 0.5f, 0.0f, 255.0f)));
    DwmSetWindowAttribute(hwnd_, DWMWA_CAPTION_COLOR, &capCol, sizeof(capCol));
}

void ReleaseNotesDialog::Show(
    HINSTANCE hInst,
    HWND ownerHwnd,
    ID2D1Factory* d2dFactory,
    IDWriteFactory* dwriteFactory,
    const ThemePalette& theme,
    const UpdateStatus& status) {

    hInst_         = hInst;
    ownerHwnd_     = ownerHwnd;
    d2dFactory_    = d2dFactory;
    dwriteFactory_ = dwriteFactory;
    theme_         = theme;
    status_        = status;

    if (!d2dFactory_ || !dwriteFactory_) return;
    if (!fmtBody_ || activeLangIdx_ != I18n::ActiveLangIndex()) {
        CreateTextFormats();
    }

    const wchar_t* tagStr = status_.latestTag.empty() ? WINMONITOR_VERSION_TAG_W : status_.latestTag.c_str();
    wchar_t titleBuf[128]{};
    std::swprintf(titleBuf, 128, I18n::Tr(I18n::S::UpdDlgTitleFmt), tagStr);

    if (hwnd_ && IsWindow(hwnd_)) {
        SetWindowTextW(hwnd_, titleBuf);
        ApplyChrome();
        scrollY_ = 0.0f;
        ShowWindow(hwnd_, SW_SHOWNORMAL);
        SetForegroundWindow(hwnd_);
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = ReleaseNotesDialog::WndProc;
    wc.hInstance     = hInst_;
    wc.hIcon         = LoadIconW(hInst_, MAKEINTRESOURCEW(IDI_APP_ICON));
    wc.hIconSm       = LoadIconW(hInst_, MAKEINTRESOURCEW(IDI_APP_ICON));
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kReleaseDlgClassName;
    RegisterClassExW(&wc);

    UINT dpi = ownerHwnd_ ? GetDpiForWindow(ownerHwnd_) : GetDpiForSystem();
    float scale = static_cast<float>(dpi) / 96.0f;
    int winW = static_cast<int>(640.0f * scale + 0.5f);
    int winH = static_cast<int>(540.0f * scale + 0.5f);

    RECT area{};
    HMONITOR hMon = ownerHwnd_ ? MonitorFromWindow(ownerHwnd_, MONITOR_DEFAULTTONEAREST) : nullptr;
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (hMon && GetMonitorInfoW(hMon, &mi)) area = mi.rcWork;
    else SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);

    int winX = area.left + ((area.right - area.left) - winW) / 2;
    int winY = area.top + ((area.bottom - area.top) - winH) / 2;
    RECT ownerRc{};
    if (ownerHwnd_ && IsWindowVisible(ownerHwnd_) && GetWindowRect(ownerHwnd_, &ownerRc)) {
        winX = ownerRc.left + ((ownerRc.right - ownerRc.left) - winW) / 2;
        winY = ownerRc.top + ((ownerRc.bottom - ownerRc.top) - winH) / 2;
    }
    winX = std::clamp<int>(winX, area.left + 8, std::max<int>(area.left + 8, area.right - winW - 8));
    winY = std::clamp<int>(winY, area.top + 8,  std::max<int>(area.top + 8,  area.bottom - winH - 8));

    scrollY_ = 0.0f;
    hoveredBtn_ = -1;
    pressedBtn_ = -1;
    draggingScrollbar_ = false;

    hwnd_ = CreateWindowExW(
        0,
        kReleaseDlgClassName,
        titleBuf,
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_CLIPCHILDREN,
        winX, winY, winW, winH,
        ownerHwnd_, nullptr, hInst_, this);

    if (!hwnd_) return;
    ApplyChrome();
    ShowWindow(hwnd_, SW_SHOWNORMAL);
    UpdateWindow(hwnd_);
}

void ReleaseNotesDialog::UpdateStatusAndRedraw(const UpdateStatus& status) {
    status_ = status;
    if (hwnd_ && IsWindow(hwnd_)) {
        const wchar_t* tagStr = status_.latestTag.empty() ? WINMONITOR_VERSION_TAG_W : status_.latestTag.c_str();
        wchar_t titleBuf[128]{};
        std::swprintf(titleBuf, 128, I18n::Tr(I18n::S::UpdDlgTitleFmt), tagStr);
        SetWindowTextW(hwnd_, titleBuf);
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void ReleaseNotesDialog::SetTheme(const ThemePalette& theme) {
    theme_ = theme;
    if (hwnd_ && IsWindow(hwnd_)) {
        if (activeLangIdx_ != I18n::ActiveLangIndex()) {
            CreateTextFormats();
        }
        ApplyChrome();
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

bool ReleaseNotesDialog::EnsureRenderTarget() {
    if (hwndRt_) return true;
    if (!hwnd_ || !d2dFactory_ || IsIconic(hwnd_)) return false;

    RECT rc{};
    GetClientRect(hwnd_, &rc);
    D2D1_SIZE_U pxSize = D2D1::SizeU(
        static_cast<UINT32>(std::max<LONG>(1, rc.right - rc.left)),
        static_cast<UINT32>(std::max<LONG>(1, rc.bottom - rc.top)));
    float dpi = static_cast<float>(GetDpiForWindow(hwnd_));

    D2D1_RENDER_TARGET_PROPERTIES rtProps = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
        dpi, dpi);
    D2D1_HWND_RENDER_TARGET_PROPERTIES hwndProps = D2D1::HwndRenderTargetProperties(
        hwnd_, pxSize, D2D1_PRESENT_OPTIONS_NONE);

    if (FAILED(d2dFactory_->CreateHwndRenderTarget(rtProps, hwndProps, hwndRt_.GetAddressOf()))) {
        return false;
    }
    hwndRt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    hwndRt_->CreateSolidColorBrush(theme_.textPrimary, brush_.GetAddressOf());
    return static_cast<bool>(brush_);
}

void ReleaseNotesDialog::EnsureNotesLayout(float textWidthDip) {
    if (!dwriteFactory_ || !fmtBody_) return;
    const std::wstring& src = status_.releaseNotes;
    const uint8_t curLang = I18n::ActiveLangIndex();
    if (notesLayout_ &&
        cachedRawNotes_ == src &&
        std::fabs(cachedLayoutW_ - textWidthDip) <= 0.5f &&
        cachedLayoutLangIdx_ == curLang) {
        return;
    }

    notesLayout_.Reset();
    cachedRawNotes_ = src;
    cachedLayoutW_ = textWidthDip;
    cachedLayoutLangIdx_ = curLang;
    notesHeightDip_ = 0.0f;

    std::wstring plain;
    std::vector<NoteSpan> spans;
    if (!src.empty()) {
        FormatReleaseNotesMarkdown(src, plain, spans);
    }
    if (plain.empty()) {
        plain = I18n::Tr(I18n::S::UpdDlgNoNotes);
    }

    ComPtr<IDWriteTextLayout> lay;
    if (SUCCEEDED(dwriteFactory_->CreateTextLayout(
            plain.c_str(), static_cast<UINT32>(plain.size()), fmtBody_.Get(),
            std::max(100.0f, textWidthDip), 8000.0f, lay.GetAddressOf())) && lay) {
        if (I18n::IsCjk() && !plain.empty()) {
            ComPtr<IDWriteTextLayout1> lay1;
            if (SUCCEEDED(lay->QueryInterface(__uuidof(IDWriteTextLayout1), reinterpret_cast<void**>(lay1.GetAddressOf()))) && lay1) {
                lay1->SetCharacterSpacing(0.0f, 0.35f, 0.0f, DWRITE_TEXT_RANGE{ 0, static_cast<UINT32>(plain.size()) });
            }
        }
        for (const auto& sp : spans) {
            DWRITE_TEXT_RANGE tr{ sp.start, sp.len };
            if (sp.isBold || sp.isHeading) {
                lay->SetFontWeight(DWRITE_FONT_WEIGHT_SEMI_BOLD, tr);
            }
            if (sp.fontSize > 0.0f) {
                lay->SetFontSize(sp.fontSize, tr);
            }
        }
        DWRITE_TEXT_METRICS tm{};
        if (SUCCEEDED(lay->GetMetrics(&tm))) {
            notesHeightDip_ = std::ceil(tm.height);
            notesLayout_ = std::move(lay);
        }
    }
}

void ReleaseNotesDialog::DrawToTarget(ID2D1RenderTarget* rt, float W, float H) {
    if (!rt || !brush_) return;
    rt->Clear(theme_.bgWindow);

    const float padX = 20.0f;
    const float headerH = 68.0f;
    const float footerH = 58.0f;

    // 1. Header: Release Title + Version Comparison Subtitle
    const wchar_t* tagStr = status_.latestTag.empty() ? WINMONITOR_VERSION_TAG_W : status_.latestTag.c_str();
    const wchar_t* curVer = status_.currentVersion.empty() ? WINMONITOR_VERSION_STR_W : status_.currentVersion.c_str();
    const wchar_t* viaTxt = I18n::Tr(status_.usedSystemProxy ? I18n::S::UpdViaProxy : I18n::S::UpdViaDirect);

    wchar_t titleBuf[96]{};
    std::swprintf(titleBuf, 96, L"WinMonitor %s", tagStr);

    wchar_t subBuf[256]{};
    bool accentSub = false;
    switch (status_.phase) {
    case UpdatePhase::Available: {
        std::wstring szStr = status_.assetSizeBytes > 0 ? FormatBytesMemory(status_.assetSizeBytes) : viaTxt;
        std::swprintf(subBuf, 256, I18n::Tr(I18n::S::UpdAvailableFmt), curVer, tagStr, szStr.c_str());
        accentSub = true;
        break;
    }
    case UpdatePhase::Downloading:
        std::swprintf(subBuf, 256, I18n::Tr(I18n::S::UpdDownloadingFmt), curVer, tagStr, status_.progressPercent);
        accentSub = true;
        break;
    case UpdatePhase::ReadyToRestart:
        wcsncpy_s(subBuf, I18n::Tr(I18n::S::UpdRestarting), _TRUNCATE);
        accentSub = true;
        break;
    case UpdatePhase::UpToDate:
        std::swprintf(subBuf, 256, I18n::Tr(I18n::S::UpdUpToDateFmt), curVer, viaTxt);
        break;
    case UpdatePhase::Failed:
        if (status_.error == UpdateError::InvalidPayload) wcsncpy_s(subBuf, I18n::Tr(I18n::S::UpdFailInvalid), _TRUNCATE);
        else if (status_.error == UpdateError::WriteFailed) wcsncpy_s(subBuf, I18n::Tr(I18n::S::UpdFailWrite), _TRUNCATE);
        else wcsncpy_s(subBuf, I18n::Tr(I18n::S::UpdFailNetwork), _TRUNCATE);
        break;
    default:
        std::swprintf(subBuf, 256, I18n::Tr(I18n::S::UpdCurVerFmt), curVer);
        break;
    }

    if (fmtTitle_) {
        fmtTitle_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtTitle_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(theme_.textPrimary);
        rt->DrawTextW(titleBuf, static_cast<UINT32>(std::wcslen(titleBuf)), fmtTitle_.Get(),
                      D2D1::RectF(padX, 12.0f, W - padX, 36.0f), brush_.Get());
    }
    if (fmtSub_) {
        fmtSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        if (accentSub && dwriteFactory_) {
            ComPtr<IDWriteTextLayout> subLay;
            float subW = 0.0f;
            if (SUCCEEDED(dwriteFactory_->CreateTextLayout(
                    subBuf, static_cast<UINT32>(std::wcslen(subBuf)), fmtSub_.Get(), W - padX * 2.0f, 24.0f, subLay.GetAddressOf())) && subLay) {
                DWRITE_TEXT_METRICS tm{};
                if (SUCCEEDED(subLay->GetMetrics(&tm))) subW = std::ceil(tm.widthIncludingTrailingWhitespace);
            }
            if (subW > 4.0f) {
                D2D1_RECT_F rcPill = D2D1::RectF(padX, 40.0f, std::min(W - padX, padX + subW + 18.0f), 60.0f);
                brush_->SetColor(theme_.accentSoft);
                rt->FillRoundedRectangle(D2D1::RoundedRect(rcPill, 5.5f, 5.5f), brush_.Get());
                brush_->SetColor(theme_.accentBorder);
                rt->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rcPill), 5.5f, 5.5f), brush_.Get(), 1.0f);
                brush_->SetColor(theme_.accent);
                rt->DrawTextW(subBuf, static_cast<UINT32>(std::wcslen(subBuf)), fmtSub_.Get(),
                              D2D1::RectF(rcPill.left + 9.0f, rcPill.top, rcPill.right - 6.0f, rcPill.bottom), brush_.Get());
            }
        } else {
            brush_->SetColor(theme_.textSecondary);
            rt->DrawTextW(subBuf, static_cast<UINT32>(std::wcslen(subBuf)), fmtSub_.Get(),
                          D2D1::RectF(padX, 38.0f, W - padX, 60.0f), brush_.Get());
        }
    }

    // 2. Scrollable Release Notes Card
    D2D1_RECT_F rcCard = D2D1::RectF(padX, headerH, W - padX, std::max(headerH + 80.0f, H - footerH));
    rcScrollViewport_ = rcCard;
    UiDraw::DrawSurfaceCard(rt, brush_.Get(), rcCard, 11.0f, theme_, true);

    const float textPadX = 20.0f;
    const float textPadY = 16.0f;
    const float scrollReserve = 14.0f;
    const float textW = std::max(100.0f, (rcCard.right - rcCard.left) - textPadX * 2.0f - scrollReserve);
    EnsureNotesLayout(textW);

    const float viewH = std::max(1.0f, (rcCard.bottom - rcCard.top) - textPadY * 2.0f);
    maxScrollY_ = std::max(0.0f, notesHeightDip_ - viewH);
    scrollY_ = std::clamp(scrollY_, 0.0f, maxScrollY_);

    D2D1_RECT_F clipRc = D2D1::RectF(rcCard.left + 1.0f, rcCard.top + 1.0f, rcCard.right - 1.0f, rcCard.bottom - 1.0f);
    rt->PushAxisAlignedClip(clipRc, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    if (notesLayout_) {
        brush_->SetColor(status_.releaseNotes.empty() ? theme_.textMuted : theme_.textPrimary);
        rt->DrawTextLayout(D2D1::Point2F(rcCard.left + textPadX, rcCard.top + textPadY - scrollY_),
                           notesLayout_.Get(), brush_.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
    rt->PopAxisAlignedClip();

    if (maxScrollY_ > 1.0f) {
        const float trackT = rcCard.top + 8.0f;
        const float trackB = rcCard.bottom - 8.0f;
        const float trackH = std::max(20.0f, trackB - trackT);
        const float totalH = std::max(1.0f, notesHeightDip_ + textPadY * 2.0f);
        const float thumbH = std::clamp((viewH / totalH) * trackH, 28.0f, trackH);
        const float thumbY = trackT + (scrollY_ / maxScrollY_) * (trackH - thumbH);
        rcScrollTrack_ = D2D1::RectF(rcCard.right - 12.0f, trackT, rcCard.right - 2.0f, trackB);
        rcScrollThumb_ = D2D1::RectF(rcCard.right - 9.0f, thumbY, rcCard.right - 4.0f, thumbY + thumbH);
        brush_->SetColor(draggingScrollbar_ ? theme_.accent : theme_.borderStrong);
        rt->FillRoundedRectangle(D2D1::RoundedRect(rcScrollThumb_, 2.5f, 2.5f), brush_.Get());
    } else {
        rcScrollTrack_ = D2D1::RectF(0, 0, 0, 0);
        rcScrollThumb_ = D2D1::RectF(0, 0, 0, 0);
    }

    // 3. Footer Action Bar + Optional Live Download Progress Bar
    const float footerTop = rcCard.bottom;
    if (status_.phase == UpdatePhase::Downloading) {
        const float barY = footerTop + 6.0f;
        const float barL = padX;
        const float barR = W - padX;
        brush_->SetColor(theme_.bgInput);
        rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(barL, barY, barR, barY + 3.0f), 1.5f, 1.5f), brush_.Get());
        float fw = (barR - barL) * std::clamp(static_cast<float>(status_.progressPercent) / 100.0f, 0.02f, 1.0f);
        brush_->SetColor(theme_.accent);
        rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(barL, barY, barL + fw, barY + 3.0f), 1.5f, 1.5f), brush_.Get());
    }

    const float btnH = 32.0f;
    const float btnY0 = footerTop + (footerH - btnH) * 0.5f + 2.0f;
    const float btnY1 = btnY0 + btnH;

    auto drawBtn = [&](const D2D1_RECT_F& r, int btnId, const wchar_t* label, bool primary) {
        bool hov = (hoveredBtn_ == btnId);
        bool prs = (pressedBtn_ == btnId);
        if (primary) {
            D2D1_COLOR_F bg = theme_.accent;
            bg.a = prs ? 0.78f : (hov ? 0.90f : 1.0f);
            brush_->SetColor(bg);
            rt->FillRoundedRectangle(D2D1::RoundedRect(r, 8.0f, 8.0f), brush_.Get());
        } else {
            if (!hov && !prs && !theme_.isDark) {
                UiDraw::DrawCardShadow(rt, brush_.Get(), r, 8.0f, false);
            }
            brush_->SetColor(prs ? theme_.bgRowSelected : (hov ? theme_.bgRowHover : theme_.bgSurface));
            rt->FillRoundedRectangle(D2D1::RoundedRect(r, 8.0f, 8.0f), brush_.Get());
            brush_->SetColor(hov ? theme_.borderStrong : theme_.borderSubtle);
            rt->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(r), 8.0f, 8.0f), brush_.Get(), 1.0f);
        }
        if (fmtBtn_) {
            fmtBtn_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtBtn_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(primary ? ContrastFg(theme_.accent) : theme_.textPrimary);
            rt->DrawTextW(label, static_cast<UINT32>(std::wcslen(label)), fmtBtn_.Get(), r, brush_.Get());
        }
    };

    const bool isWideLang = (I18n::ActiveLangIndex() >= 2);
    rcBtnGitHub_ = D2D1::RectF(padX, btnY0, padX + (isWideLang ? 124.0f : 110.0f), btnY1);
    drawBtn(rcBtnGitHub_, 0, I18n::Tr(I18n::S::UpdDlgOpenGitHub), false);

    const float closeW = 84.0f;
    rcBtnClose_ = D2D1::RectF(W - padX - closeW, btnY0, W - padX, btnY1);
    drawBtn(rcBtnClose_, 2, I18n::Tr(I18n::S::UpdDlgClose), false);

    if (status_.phase == UpdatePhase::Available) {
        const float priW = isWideLang ? 116.0f : 108.0f;
        rcBtnPrimary_ = D2D1::RectF(rcBtnClose_.left - 10.0f - priW, btnY0, rcBtnClose_.left - 10.0f, btnY1);
        drawBtn(rcBtnPrimary_, 1, I18n::Tr(I18n::S::UpdBtnDownload), true);
    } else if (status_.phase == UpdatePhase::Failed) {
        const float priW = 92.0f;
        rcBtnPrimary_ = D2D1::RectF(rcBtnClose_.left - 10.0f - priW, btnY0, rcBtnClose_.left - 10.0f, btnY1);
        drawBtn(rcBtnPrimary_, 1, I18n::Tr(I18n::S::UpdBtnRetry), false);
    } else {
        rcBtnPrimary_ = D2D1::RectF(0, 0, 0, 0);
    }
}

void ReleaseNotesDialog::Render() {
    if (!EnsureRenderTarget()) return;
    D2D1_SIZE_F sz = hwndRt_->GetSize();
    hwndRt_->BeginDraw();
    DrawToTarget(hwndRt_.Get(), sz.width, sz.height);
    HRESULT hr = hwndRt_->EndDraw();
    if (hr == D2DERR_RECREATE_TARGET) {
        DiscardDeviceResources();
    }
}

void ReleaseNotesDialog::RenderPreview(
    ID2D1RenderTarget* externalRt,
    IDWriteFactory* dwriteFactory,
    const ThemePalette& theme,
    const UpdateStatus& status,
    float W, float H) {

    if (!externalRt || !dwriteFactory) return;
    dwriteFactory_ = dwriteFactory;
    theme_ = theme;
    status_ = status;
    scrollY_ = 0.0f;
    hoveredBtn_ = -1;
    pressedBtn_ = -1;
    CreateTextFormats();
    brush_.Reset();
    externalRt->CreateSolidColorBrush(theme_.textPrimary, brush_.GetAddressOf());
    DrawToTarget(externalRt, W, H);
    brush_.Reset();
}

LRESULT CALLBACK ReleaseNotesDialog::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    ReleaseNotesDialog* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<ReleaseNotesDialog*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<ReleaseNotesDialog*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->HandleMessage(msg, wParam, lParam);
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT ReleaseNotesDialog::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;

    case WM_GETMINMAXINFO: {
        auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
        float scale = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
        mmi->ptMinTrackSize.x = static_cast<LONG>(480.0f * scale);
        mmi->ptMinTrackSize.y = static_cast<LONG>(360.0f * scale);
        return 0;
    }

    case WM_SIZE:
        if (hwndRt_ && wParam != SIZE_MINIMIZED) {
            hwndRt_->Resize(D2D1::SizeU(
                std::max<UINT32>(1, LOWORD(lParam)),
                std::max<UINT32>(1, HIWORD(lParam))));
        }
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;

    case WM_DPICHANGED: {
        DiscardDeviceResources();
        const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
        if (suggested) {
            SetWindowPos(hwnd_, nullptr, suggested->left, suggested->top,
                         suggested->right - suggested->left, suggested->bottom - suggested->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
        }
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps{};
        BeginPaint(hwnd_, &ps);
        Render();
        EndPaint(hwnd_, &ps);
        return 0;
    }

    case WM_MOUSEWHEEL: {
        if (maxScrollY_ > 0.0f) {
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            scrollY_ = std::clamp(scrollY_ - (static_cast<float>(delta) / 120.0f) * 48.0f, 0.0f, maxScrollY_);
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return 0;
    }

    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) {
            Close();
            return 0;
        }
        if (maxScrollY_ > 0.0f) {
            const float pageH = std::max(80.0f, (rcScrollViewport_.bottom - rcScrollViewport_.top) - 48.0f);
            float next = scrollY_;
            if (wParam == VK_DOWN)      next += 36.0f;
            else if (wParam == VK_UP)   next -= 36.0f;
            else if (wParam == VK_NEXT) next += pageH;
            else if (wParam == VK_PRIOR) next -= pageH;
            else if (wParam == VK_HOME) next = 0.0f;
            else if (wParam == VK_END)  next = maxScrollY_;
            next = std::clamp(next, 0.0f, maxScrollY_);
            if (next != scrollY_) {
                scrollY_ = next;
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
        }
        return 0;

    case WM_MOUSEMOVE: {
        float scale = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
        float mx = static_cast<float>(GET_X_LPARAM(lParam)) / scale;
        float my = static_cast<float>(GET_Y_LPARAM(lParam)) / scale;

        if (draggingScrollbar_ && maxScrollY_ > 0.0f) {
            float trackH = std::max(1.0f, (rcScrollTrack_.bottom - rcScrollTrack_.top) -
                                          (rcScrollThumb_.bottom - rcScrollThumb_.top));
            float dy = my - dragStartMouseY_;
            scrollY_ = std::clamp(dragStartScrollY_ + (dy / trackH) * maxScrollY_, 0.0f, maxScrollY_);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd_, 0 };
        TrackMouseEvent(&tme);

        int nextHov = -1;
        if (HitRectDip(rcBtnGitHub_, mx, my)) nextHov = 0;
        else if (HitRectDip(rcBtnPrimary_, mx, my)) nextHov = 1;
        else if (HitRectDip(rcBtnClose_, mx, my)) nextHov = 2;
        if (nextHov != hoveredBtn_) {
            hoveredBtn_ = nextHov;
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return 0;
    }

    case WM_MOUSELEAVE:
        if (hoveredBtn_ != -1) {
            hoveredBtn_ = -1;
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return 0;

    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT && hoveredBtn_ != -1) {
            SetCursor(LoadCursorW(nullptr, IDC_HAND));
            return TRUE;
        }
        break;

    case WM_LBUTTONDOWN: {
        float scale = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
        float mx = static_cast<float>(GET_X_LPARAM(lParam)) / scale;
        float my = static_cast<float>(GET_Y_LPARAM(lParam)) / scale;

        if (HitRectDip(rcScrollThumb_, mx, my)) {
            draggingScrollbar_ = true;
            dragStartMouseY_ = my;
            dragStartScrollY_ = scrollY_;
            SetCapture(hwnd_);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        if (HitRectDip(rcScrollTrack_, mx, my) && maxScrollY_ > 0.0f) {
            float ratio = (my - rcScrollTrack_.top) / std::max(1.0f, rcScrollTrack_.bottom - rcScrollTrack_.top);
            scrollY_ = std::clamp(ratio * maxScrollY_, 0.0f, maxScrollY_);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        pressedBtn_ = -1;
        if (HitRectDip(rcBtnGitHub_, mx, my)) pressedBtn_ = 0;
        else if (HitRectDip(rcBtnPrimary_, mx, my)) pressedBtn_ = 1;
        else if (HitRectDip(rcBtnClose_, mx, my)) pressedBtn_ = 2;
        if (pressedBtn_ != -1) {
            SetCapture(hwnd_);
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return 0;
    }

    case WM_LBUTTONUP: {
        if (draggingScrollbar_) {
            draggingScrollbar_ = false;
            if (GetCapture() == hwnd_) ReleaseCapture();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        int active = pressedBtn_;
        pressedBtn_ = -1;
        if (GetCapture() == hwnd_) ReleaseCapture();

        float scale = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
        float mx = static_cast<float>(GET_X_LPARAM(lParam)) / scale;
        float my = static_cast<float>(GET_Y_LPARAM(lParam)) / scale;

        if (active == 0 && HitRectDip(rcBtnGitHub_, mx, my)) {
            const wchar_t* url = !status_.releaseHtmlUrl.empty() ? status_.releaseHtmlUrl.c_str() : WINMONITOR_RELEASES_URL_W;
            ShellExecuteW(hwnd_, L"open", url, nullptr, nullptr, SW_SHOWNORMAL);
            return 0;
        }
        if (active == 1 && HitRectDip(rcBtnPrimary_, mx, my)) {
            if (status_.phase == UpdatePhase::Available && onRequestDownload) {
                onRequestDownload();
            } else if (status_.phase == UpdatePhase::Failed && onRequestCheck) {
                onRequestCheck();
            }
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        if (active == 2 && HitRectDip(rcBtnClose_, mx, my)) {
            Close();
            return 0;
        }
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    }

    case WM_CAPTURECHANGED:
        draggingScrollbar_ = false;
        pressedBtn_ = -1;
        return 0;

    case WM_CLOSE:
        Close();
        return 0;

    case WM_DESTROY:
        DiscardDeviceResources();
        notesLayout_.Reset();
        cachedRawNotes_.clear();
        cachedRawNotes_.shrink_to_fit();
        hwnd_ = nullptr;
        return 0;
    }

    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}
