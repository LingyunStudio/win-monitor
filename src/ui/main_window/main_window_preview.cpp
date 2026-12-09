#include "main_window_internal.h"

using namespace MwInternal;

static bool SaveDcRenderToBmp(
    ID2D1Factory* factory,
    uint32_t w, uint32_t h,
    const std::wstring& outFile,
    const std::function<void(ID2D1DCRenderTarget*)>& drawFn) {
    D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        96.0f, 96.0f);
    ComPtr<ID2D1DCRenderTarget> dcRt;
    if (FAILED(factory->CreateDCRenderTarget(&props, dcRt.GetAddressOf()))) return false;
    dcRt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);

    HDC scr = GetDC(nullptr);
    HDC memDc = CreateCompatibleDC(scr);
    ReleaseDC(nullptr, scr);

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth       = static_cast<LONG>(w);
    bmi.bmiHeader.biHeight      = -static_cast<LONG>(h);
    bmi.bmiHeader.biPlanes      = 1;
    bmi.bmiHeader.biBitCount    = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP hBmp = CreateDIBSection(memDc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!hBmp || !bits) {
        DeleteDC(memDc);
        return false;
    }
    HGDIOBJ oldObj = SelectObject(memDc, hBmp);

    RECT bindRc{ 0, 0, static_cast<LONG>(w), static_cast<LONG>(h) };
    dcRt->BindDC(memDc, &bindRc);
    dcRt->BeginDraw();
    drawFn(dcRt.Get());
    dcRt->EndDraw();

    BITMAPFILEHEADER bfh{};
    DWORD imgBytes = w * h * 4;
    bfh.bfType    = 0x4D42;
    bfh.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    bfh.bfSize    = bfh.bfOffBits + imgBytes;

    BITMAPINFOHEADER outHdr = bmi.bmiHeader;
    outHdr.biHeight = static_cast<LONG>(h);

    HANDLE hFile = CreateFileW(outFile.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(hFile, &bfh, sizeof(bfh), &written, nullptr);
        WriteFile(hFile, &outHdr, sizeof(outHdr), &written, nullptr);
        const auto* srcBytes = static_cast<const uint8_t*>(bits);
        for (int row = static_cast<int>(h) - 1; row >= 0; --row) {
            WriteFile(hFile, srcBytes + static_cast<size_t>(row) * w * 4, w * 4, &written, nullptr);
        }
        CloseHandle(hFile);
    }

    SelectObject(memDc, oldObj);
    DeleteObject(hBmp);
    DeleteDC(memDc);
    return true;
}

bool MainWindow::GeneratePreviewBitmaps(const std::wstring& outDir) {
    if (!InitDirect2D()) return false;
    settings_ = AppSettings{};
    I18n::SetLanguage(AppLanguage::ZhCN);
    theme_ = ThemePalette::Light();
    overlay_.Create(GetModuleHandleW(nullptr), d2dFactory_.Get(), dwriteFactory_.Get());
    overlay_.SetTheme(theme_);
    overlay_.ApplySettings(settings_);

    for (int s = 0; s < 8; ++s) {
        RefreshTelemetry();
        Sleep(70);
    }

    RebuildRowsOnly();
    const auto& groups = grouper_.GetFullGroups();
    for (const auto& r : flatRows_) {
        if (r.isGroupHeader && r.totalMemberCount >= 3 && r.totalMemberCount <= 10 && r.groupIndex < groups.size()) {
            grouper_.ToggleExpandGroup(groups[r.groupIndex].groupKey);
            break;
        }
    }
    int pinned = 0;
    for (const auto& r : flatRows_) {
        if (r.isGroupHeader && r.groupIndex < groups.size()) {
            grouper_.AddWatchGroup(groups[r.groupIndex].groupKey);
            if (++pinned >= 3) break;
        }
    }
    RebuildRowsOnly();
    if (!flatRows_.empty() && flatRows_[0].groupIndex < groups.size()) {
        selectedRow_ = 0;
        selectedGroupKey_ = groups[flatRows_[0].groupIndex].groupKey;
    }

    auto renderMainTo = [&](const std::wstring& fileName) {
        SaveDcRenderToBmp(d2dFactory_.Get(), 1120, 730, outDir + L"\\" + fileName, [&](ID2D1DCRenderTarget* dcRt) {
            rt_ = dcRt;
            iconCache_.ClearRenderTargetBitmaps();
            brush_.Reset();
            dcRt->CreateSolidColorBrush(theme_.textPrimary, brush_.GetAddressOf());
            DrawAllToCurrentTarget();
            rt_ = nullptr;
        });
    };

    // 1. Default Light Mode Main Window (Processes)
    grouper_.CollectWatchedSnapshots(watchedSnapshots_);
    overlay_.UpdateData(sysSnap_, watchedSnapshots_);
    activeTab_ = MainTab::Processes;
    settingsOpen_ = false;
    renderMainTo(L"main_light.bmp");

    // 2. Native Fluent Settings Pages (4 Categories)
    settingsOpen_ = true;
    settingsCategory_ = 0; // Appearance & Themes
    renderMainTo(L"main_light_settings_theme.bmp");

    // 2a. Category 1: Overlay with Live Preview
    settingsCategory_ = 1;
    renderMainTo(L"main_light_settings.bmp");

    // 2b. Category 2: Monitor & Table
    settingsCategory_ = 2;
    renderMainTo(L"main_light_settings_display.bmp");

    // 2c. Category 3: General & Update
    settingsCategory_ = 3;
    renderMainTo(L"main_light_settings_gen.bmp");

    // 2d. Midnight Navy + Violet Accent Theme Preview
    settings_.themePreset = AppThemePreset::MidnightNavy;
    settings_.isDarkTheme = true;
    settings_.accentPreset = AccentColorPreset::Violet;
    theme_ = ThemePalette::Resolve(settings_);
    settingsCategory_ = 0;
    renderMainTo(L"main_midnight_settings_theme.bmp");
    settingsOpen_ = false;
    activeTab_ = MainTab::Processes;
    renderMainTo(L"main_midnight_procs.bmp");

    // Restore default Porcelain Light for remaining renders
    settings_.themePreset = AppThemePreset::PorcelainLight;
    settings_.isDarkTheme = false;
    settings_.accentPreset = AccentColorPreset::Auto;
    theme_ = ThemePalette::Resolve(settings_);
    settingsCategory_ = 0;

    // 3. Light Mode Performance View (with GPU enabled in slot 4 + multi-drive breakdown!)
    settings_.dashboardMetrics = { MetricKind::Cpu, MetricKind::Memory, MetricKind::Disk, MetricKind::Gpu };
    activeTab_ = MainTab::Performance;
    renderMainTo(L"main_light_perf.bmp");

    // 3b. Main Light Mode with GPU card + Search Box Selected Text Demo
    activeTab_ = MainTab::Processes;
    searchText_ = L"chrome, edge";
    searchFocused_ = true;
    searchSelAnchor_ = 0;
    searchCaret_ = 6; // Select "chrome" to visually verify native selection highlight + caret!
    caretVisible_ = true;
    RebuildRowsOnly();
    renderMainTo(L"main_light_search_sel.bmp");
    searchText_.clear();
    searchFocused_ = false;
    searchSelAnchor_ = 0;
    searchCaret_ = 0;
    settings_.dashboardMetrics = { MetricKind::Cpu, MetricKind::Memory, MetricKind::Disk, MetricKind::Network };
    RebuildRowsOnly();

    // 3c. English & Japanese Live i18n Preview Verification!
    I18n::SetLanguage(AppLanguage::EnUS);
    settings_.language = AppLanguage::EnUS;
    settingsOpen_ = true;
    settingsCategory_ = 2;
    renderMainTo(L"main_en_settings_display.bmp");
    settingsOpen_ = false;
    activeTab_ = MainTab::Processes;
    renderMainTo(L"main_en_procs.bmp");

    I18n::SetLanguage(AppLanguage::JaJP);
    settings_.language = AppLanguage::JaJP;
    activeTab_ = MainTab::Processes;
    renderMainTo(L"main_ja_procs.bmp");

    I18n::SetLanguage(AppLanguage::ZhCN);
    settings_.language = AppLanguage::ZhCN;

    // 4. All 4 Overlay Styles over PURE WHITE (#FFFFFF) worst-case background to verify readability!
    grouper_.CollectWatchedSnapshots(watchedSnapshots_);
    auto renderOverlayStylePreview = [&](OverlayStyle st, OverlayLayout lay, const std::wstring& fileName, bool withPinned) {
        settings_.overlayStyle = st;
        settings_.overlayLayout = lay;
        settings_.overlayOpacity = 72;
        overlay_.ApplySettings(settings_);
        std::vector<WatchedAppItem> emptyW;
        overlay_.UpdateData(sysSnap_, withPinned ? watchedSnapshots_ : emptyW);
        float ow = 0, oh = 0;
        overlay_.ComputeDesiredDipSize(ow, oh);
        SaveDcRenderToBmp(d2dFactory_.Get(), static_cast<uint32_t>(ow + 20), static_cast<uint32_t>(oh + 20),
                          outDir + L"\\" + fileName, [&](ID2D1DCRenderTarget* dcRt) {
            dcRt->Clear(ColorHex(0xFFFFFF)); // Pure white worst-case backdrop!
            overlay_.RenderPreviewAt(dcRt, 10.0f, 10.0f, ow, oh);
        });
    };

    renderOverlayStylePreview(OverlayStyle::DarkTranslucent,  OverlayLayout::StandardCard, L"overlay_dark_glass.bmp",   true);
    renderOverlayStylePreview(OverlayStyle::UltraClearDark,   OverlayLayout::StandardCard, L"overlay_ultra_clear.bmp",  true);
    renderOverlayStylePreview(OverlayStyle::LightTranslucent, OverlayLayout::StandardCard, L"overlay_light_glass.bmp",  true);
    renderOverlayStylePreview(OverlayStyle::FollowTheme,      OverlayLayout::StandardCard, L"overlay_follow_theme.bmp", true);
    renderOverlayStylePreview(OverlayStyle::DarkTranslucent,  OverlayLayout::CompactBar,   L"overlay_compact_bar.bmp",  false);

    // 5. Verify new sleek vertical MiniCard, locked StandardCard, and narrow widths (70%)!
    renderOverlayStylePreview(OverlayStyle::DarkTranslucent,  OverlayLayout::MiniCard,     L"overlay_mini_clean.bmp",      false);
    renderOverlayStylePreview(OverlayStyle::DarkTranslucent,  OverlayLayout::MiniCard,     L"overlay_mini_pinned.bmp",     true);
    overlay_.SetClickThrough(true);
    renderOverlayStylePreview(OverlayStyle::DarkTranslucent,  OverlayLayout::StandardCard, L"overlay_standard_locked.bmp", true);
    overlay_.SetClickThrough(false);
    settings_.overlayWidthScale = 70;
    renderOverlayStylePreview(OverlayStyle::DarkTranslucent,  OverlayLayout::StandardCard, L"overlay_standard_narrow.bmp", true);
    renderOverlayStylePreview(OverlayStyle::DarkTranslucent,  OverlayLayout::MiniCard,     L"overlay_mini_narrow.bmp",     true);
    renderOverlayStylePreview(OverlayStyle::DarkTranslucent,  OverlayLayout::CompactBar,   L"overlay_compact_narrow.bmp",  false);
    settings_.overlayWidthScale = 100;

    return true;
}

