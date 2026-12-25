#pragma once

#include <winsock2.h>
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <cstdint>
#include <cwctype>
#include <string>
#include <string_view>
#include <vector>
#include <array>
#include <algorithm>
#include <cstdio>

// Lightweight COM smart pointer without pulling heavy WRL headers
template <typename T>
class ComPtr {
public:
    ComPtr() noexcept = default;
    ~ComPtr() noexcept { Reset(); }

    ComPtr(const ComPtr& other) noexcept : ptr_(other.ptr_) {
        if (ptr_) ptr_->AddRef();
    }
    ComPtr& operator=(const ComPtr& other) noexcept {
        if (this != &other) {
            Reset();
            ptr_ = other.ptr_;
            if (ptr_) ptr_->AddRef();
        }
        return *this;
    }
    ComPtr(ComPtr&& other) noexcept : ptr_(other.ptr_) {
        other.ptr_ = nullptr;
    }
    ComPtr& operator=(ComPtr&& other) noexcept {
        if (this != &other) {
            Reset();
            ptr_ = other.ptr_;
            other.ptr_ = nullptr;
        }
        return *this;
    }

    void Reset() noexcept {
        if (ptr_) {
            ptr_->Release();
            ptr_ = nullptr;
        }
    }

    T* Get() const noexcept { return ptr_; }
    T* operator->() const noexcept { return ptr_; }
    explicit operator bool() const noexcept { return ptr_ != nullptr; }

    T** GetAddressOf() noexcept {
        Reset();
        return &ptr_;
    }

private:
    T* ptr_ = nullptr;
};

inline D2D1_COLOR_F ColorHex(uint32_t rgb, float alpha = 1.0f) noexcept {
    return D2D1::ColorF(
        static_cast<float>((rgb >> 16) & 0xFF) / 255.0f,
        static_cast<float>((rgb >> 8) & 0xFF) / 255.0f,
        static_cast<float>(rgb & 0xFF) / 255.0f,
        alpha);
}

inline D2D1_COLOR_F BlendOpaque(const D2D1_COLOR_F& base, const D2D1_COLOR_F& tint, float t) noexcept {
    return D2D1::ColorF(
        base.r + (tint.r - base.r) * t,
        base.g + (tint.g - base.g) * t,
        base.b + (tint.b - base.b) * t,
        1.0f);
}

enum class OverlayStyle : uint8_t {
    DarkTranslucent  = 0, // 深色透明 (Smoky dark glass, unobtrusive over any window)
    UltraClearDark   = 1, // 极暗通透 (Ultra-sheer dark HUD, minimal background obstruction)
    FollowTheme      = 2, // 跟随主界面 (Classic Porcelain Light / Obsidian Dark card)
    LightTranslucent = 3  // 浅色透明 (Frosted light glass)
};

enum class OverlayLayout : uint8_t {
    StandardCard = 0, // 标准卡片 (Classic card + optional pinned apps)
    CompactBar   = 1, // 紧凑横条 (Single sleek horizontal capsule bar)
    MiniCard     = 2  // 精简卡片 (Compact narrow corner widget)
};

enum class NetUnitMode : uint8_t {
    AutoBytes = 0, // 自动 (B/s, KB/s, MB/s)
    MbpsBits  = 1, // 比特率 (Kbps, Mbps)
    FixedKB   = 2  // 固定 KB/s
};

enum class MemDisplayMode : uint8_t {
    Percent = 0, // 百分比 (62%)
    UsedGB  = 1, // 已用容量 (9.8G)
    Both    = 2  // 双显 (62%·9.8G)
};

enum class ExtraColumnMode : uint8_t {
    Threads = 0, // 线程数
    Handles = 1, // 句柄数
    Commit  = 2  // 提交内存
};

enum class MetricKind : uint8_t {
    Cpu     = 0, // 处理器 CPU
    Memory  = 1, // 物理内存
    Disk    = 2, // 硬盘吞吐
    Network = 3, // 实时网速
    Gpu     = 4  // 显卡 GPU
};

enum class AppLanguage : uint8_t {
    Auto = 0, // 跟随系统
    ZhCN = 1, // 简体中文
    ZhTW = 2, // 繁體中文
    EnUS = 3, // English
    JaJP = 4  // 日本語
};

enum class AppThemePreset : uint8_t {
    PorcelainLight = 0, // 浅瓷白
    WarmPaper      = 1, // 暖纸护眼
    MistBlue       = 2, // 雾蓝晴空
    ObsidianDark   = 3, // 曜石深灰
    MidnightNavy   = 4, // 午夜深蓝
    OledBlack      = 5  // 极夜纯黑
};

enum class AccentColorPreset : uint8_t {
    Auto     = 0, // 中性随主题
    Sapphire = 1, // 宝石蓝
    Emerald  = 2, // 翡翠绿
    Violet   = 3, // 紫罗兰
    Amber    = 4, // 琥珀橙
    Rose     = 5, // 玫瑰红
    Cyan     = 6, // 湖水青
    Custom   = 7  // 自定义色
};

enum class OverlayColorScheme : uint8_t {
    Classic    = 0, // 经典蓝绿
    Nordic     = 1, // 莫兰迪柔彩
    Neon       = 2, // 赛博霓虹
    Monochrome = 3  // 极简单色
};

struct AppSettings {
    // Theme, Language & General
    bool isDarkTheme           = false; // Synced with themePreset for backward compatibility
    AppThemePreset themePreset = AppThemePreset::PorcelainLight;
    AccentColorPreset accentPreset = AccentColorPreset::Auto;
    uint32_t customAccentRgb   = 0x2563EB; // 0xRRGGBB when accentPreset == Custom
    AppLanguage language       = AppLanguage::Auto;
    bool closeToTray           = true;  // Close button minimizes to tray instead of exiting
    bool launchAtStartup       = false; // Synced with HKCU\...\Run (launches silently in tray via --autostart)
    bool autoCheckUpdates      = true;  // Silently check GitHub Releases on startup (system proxy -> direct)
    bool mainAlwaysOnTop       = false; // Task Manager Always-on-Top
    bool flatProcessView       = false; // false = Smart Grouped Tree, true = Flat Details List
    bool compactTableRows      = false; // Compact vertical density for process/service/startup tables
    uint32_t refreshIntervalMs = 1000;
    ExtraColumnMode extraColumn = ExtraColumnMode::Threads;

    // Dashboard & Performance 4-Slot Metric Selection (choose any 4 of 5: CPU / 内存 / 硬盘 / 网络 / GPU)
    std::array<MetricKind, 4> dashboardMetrics = {
        MetricKind::Cpu, MetricKind::Memory, MetricKind::Disk, MetricKind::Network
    };

    // Overlay Appearance & Deep Customization
    OverlayStyle       overlayStyle            = OverlayStyle::DarkTranslucent;
    OverlayLayout      overlayLayout           = OverlayLayout::StandardCard;
    OverlayColorScheme overlayColorScheme      = OverlayColorScheme::Classic;
    uint8_t            overlayOpacity          = 72;  // 35..100 (%)
    uint8_t            overlayWidthScale       = 100; // 70..140 (%)
    uint8_t            overlayCornerRadius     = 8;   // 0..14 (DIP)
    uint8_t            overlayFontScale        = 100; // 85..120 (%)
    bool               overlayShowBorder       = true;
    bool               overlayUseCustomBg      = false;
    uint32_t           overlayCustomBgRgb      = 0x161B26; // 0xRRGGBB
    bool               overlayAutoHideHeader   = false;
    bool               overlayHideOnFullscreen = true;
    bool               overlayWasOpen          = false; // Remembered overlay open state restored on launch
    int32_t            overlayPosX             = INT32_MIN; // INT32_MIN = auto top-right
    int32_t            overlayPosY             = INT32_MIN;

    // Overlay Content Toggles
    bool ovShowCpu    = true;
    bool ovShowMem    = true;
    bool ovShowNet    = true;
    bool ovShowDisk   = false;
    bool ovShowGpu    = false;
    bool ovShowPinned = true;

    // Overlay / Global Data Format
    NetUnitMode    netUnitMode    = NetUnitMode::AutoBytes;
    MemDisplayMode memDisplayMode = MemDisplayMode::Percent;
    bool           showDecimals   = true;

    // Main Window Geometry & Sort Persistence
    int32_t        mainWinX       = INT32_MIN;
    int32_t        mainWinY       = INT32_MIN;
    int32_t        mainWinW       = 0;
    int32_t        mainWinH       = 0;
    uint8_t        defaultSortCol = 3; // SortColumn::Memory
    bool           defaultSortDesc = true;

    // Resource Recorder Preferences
    uint32_t       recordIntervalMs      = 1000; // 500, 1000, 2000, 5000
    uint32_t       recordDurationSec     = 0;    // 0 = manual, or 60 / 300 / 900 / 1800 / 3600
    bool           recordAutoExport      = true; // Auto-generate HTML & PNG report files when recording stops
    bool           recordShowSysBaseline = false;

    // Resizable Sidebar & Table Column Widths (DIP; 0 = default)
    uint16_t       sidebarWidthDip       = 136;  // 56 (icon-only) or 116..240
    uint16_t       procColWatchW         = 44;
    uint16_t       procColPidW           = 74;
    uint16_t       procColCpuW           = 92;
    uint16_t       procColMemW           = 130;
    uint16_t       procColDiskW          = 102;
    uint16_t       procColExtraW         = 0;    // 0 = auto (92 Commit, 72 Threads/Handles)
    uint16_t       svcColNameW           = 220;
    uint16_t       svcColPidW            = 76;
    uint16_t       svcColStatusW         = 108;
    uint16_t       stColNameW            = 220;
    uint16_t       stColScopeW           = 90;
    uint16_t       stColStatusW          = 102;
    uint16_t       recColCpuW            = 0;
    uint16_t       recColMemW            = 0;
    uint16_t       recColDeltaW          = 0;
    uint16_t       recColDiskW           = 0;
    uint16_t       recColPthW            = 0;
};

inline std::wstring GetSettingsIniPath(bool ensureDir = false) {
    wchar_t appData[MAX_PATH]{};
    DWORD len = GetEnvironmentVariableW(L"LOCALAPPDATA", appData, MAX_PATH);
    std::wstring dir;
    if (len > 0 && len < MAX_PATH) {
        dir.assign(appData, len);
        dir += L"\\WinMonitor";
    } else {
        wchar_t exePath[MAX_PATH]{};
        GetModuleFileNameW(nullptr, exePath, MAX_PATH);
        dir = exePath;
        size_t pos = dir.find_last_of(L"\\/");
        if (pos != std::wstring::npos) dir.resize(pos);
    }
    if (ensureDir && !dir.empty()) {
        CreateDirectoryW(dir.c_str(), nullptr);
    }
    return dir + L"\\settings.ini";
}

inline void LoadAppSettings(AppSettings& s) {
    std::wstring path = GetSettingsIniPath(false);
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
        return; // Keep clean defaults
    }
    auto getInt = [&](const wchar_t* sec, const wchar_t* key, int defVal) -> int {
        return static_cast<int>(GetPrivateProfileIntW(sec, key, defVal, path.c_str()));
    };

    s.isDarkTheme           = getInt(L"General", L"DarkTheme", 0) != 0;
    int rawPreset           = getInt(L"General", L"ThemePreset", -1);
    if (rawPreset >= 0 && rawPreset <= 5) {
        s.themePreset = static_cast<AppThemePreset>(rawPreset);
    } else {
        s.themePreset = s.isDarkTheme ? AppThemePreset::ObsidianDark : AppThemePreset::PorcelainLight;
    }
    s.isDarkTheme           = (static_cast<uint8_t>(s.themePreset) >= 3);
    s.accentPreset          = static_cast<AccentColorPreset>(std::clamp(getInt(L"General", L"AccentPreset", 0), 0, 7));
    s.customAccentRgb       = static_cast<uint32_t>(getInt(L"General", L"CustomAccentRgb", 0x2563EB)) & 0xFFFFFFu;
    s.language              = static_cast<AppLanguage>(std::clamp(getInt(L"General", L"Language", 0), 0, 4));
    s.closeToTray           = getInt(L"General", L"CloseToTray", 1) != 0;
    s.autoCheckUpdates      = getInt(L"General", L"AutoCheckUpdates", 1) != 0;
    s.mainAlwaysOnTop       = getInt(L"General", L"AlwaysOnTop", 0) != 0;
    s.flatProcessView       = getInt(L"General", L"FlatProcessView", 0) != 0;
    s.compactTableRows      = getInt(L"General", L"CompactRows", 0) != 0;
    int rate                = getInt(L"General", L"RefreshMs", 1000);
    s.refreshIntervalMs     = (rate == 0 || rate == 500 || rate == 1000 || rate == 2000)
                                ? static_cast<uint32_t>(rate) : 1000;
    s.extraColumn           = static_cast<ExtraColumnMode>(std::clamp(getInt(L"General", L"ExtraColumn", 0), 0, 2));

    s.overlayStyle          = static_cast<OverlayStyle>(std::clamp(getInt(L"Overlay", L"Style", 0), 0, 3));
    s.overlayLayout         = static_cast<OverlayLayout>(std::clamp(getInt(L"Overlay", L"Layout", 0), 0, 2));
    s.overlayColorScheme    = static_cast<OverlayColorScheme>(std::clamp(getInt(L"Overlay", L"ColorScheme", 0), 0, 3));
    s.overlayOpacity        = static_cast<uint8_t>(std::clamp(getInt(L"Overlay", L"Opacity", 72), 35, 100));
    s.overlayWidthScale     = static_cast<uint8_t>(std::clamp(getInt(L"Overlay", L"WidthScale", 100), 70, 140));
    s.overlayCornerRadius   = static_cast<uint8_t>(std::clamp(getInt(L"Overlay", L"CornerRadius", 8), 0, 14));
    s.overlayFontScale      = static_cast<uint8_t>(std::clamp(getInt(L"Overlay", L"FontScale", 100), 85, 120));
    s.overlayShowBorder     = getInt(L"Overlay", L"ShowBorder", 1) != 0;
    s.overlayUseCustomBg    = getInt(L"Overlay", L"UseCustomBg", 0) != 0;
    s.overlayCustomBgRgb    = static_cast<uint32_t>(getInt(L"Overlay", L"CustomBgRgb", 0x161B26)) & 0xFFFFFFu;
    s.overlayAutoHideHeader = getInt(L"Overlay", L"AutoHideHeader", 0) != 0;
    s.overlayHideOnFullscreen = getInt(L"Overlay", L"HideOnFullscreen", 1) != 0;
    s.overlayWasOpen        = getInt(L"Overlay", L"WasOpen", 0) != 0;
    s.overlayPosX           = getInt(L"Overlay", L"PosX", INT32_MIN);
    s.overlayPosY           = getInt(L"Overlay", L"PosY", INT32_MIN);
    s.ovShowCpu             = getInt(L"Overlay", L"ShowCpu", 1) != 0;
    s.ovShowMem             = getInt(L"Overlay", L"ShowMem", 1) != 0;
    s.ovShowNet             = getInt(L"Overlay", L"ShowNet", 1) != 0;
    s.ovShowDisk            = getInt(L"Overlay", L"ShowDisk", 0) != 0;
    s.ovShowGpu             = getInt(L"Overlay", L"ShowGpu", 0) != 0;
    s.ovShowPinned          = getInt(L"Overlay", L"ShowPinned", 1) != 0;

    s.netUnitMode           = static_cast<NetUnitMode>(std::clamp(getInt(L"Format", L"NetUnit", 0), 0, 2));
    s.memDisplayMode        = static_cast<MemDisplayMode>(std::clamp(getInt(L"Format", L"MemMode", 0), 0, 2));
    s.showDecimals          = getInt(L"Format", L"ShowDecimals", 1) != 0;

    s.mainWinX              = getInt(L"Window", L"PosX", INT32_MIN);
    s.mainWinY              = getInt(L"Window", L"PosY", INT32_MIN);
    s.mainWinW              = std::clamp(getInt(L"Window", L"Width", 0), 0, 7680);
    s.mainWinH              = std::clamp(getInt(L"Window", L"Height", 0), 0, 4320);
    s.defaultSortCol        = static_cast<uint8_t>(std::clamp(getInt(L"Window", L"SortCol", 3), 0, 7));
    s.defaultSortDesc       = getInt(L"Window", L"SortDesc", 1) != 0;

    {
        int rInt = getInt(L"Recorder", L"IntervalMs", 1000);
        s.recordIntervalMs = (rInt == 500 || rInt == 1000 || rInt == 2000 || rInt == 5000)
            ? static_cast<uint32_t>(rInt) : 1000u;
        int rDur = getInt(L"Recorder", L"DurationSec", 0);
        s.recordDurationSec = (rDur == 0 || rDur == 60 || rDur == 300 || rDur == 900 || rDur == 1800 || rDur == 3600)
            ? static_cast<uint32_t>(rDur) : 0u;
        s.recordAutoExport      = getInt(L"Recorder", L"AutoExport", 1) != 0;
        s.recordShowSysBaseline = getInt(L"Recorder", L"ShowSysBaseline", 0) != 0;
    }

    {
        int sbW = getInt(L"Layout", L"SidebarW", 136);
        s.sidebarWidthDip = (sbW <= 85) ? 56u : static_cast<uint16_t>(std::clamp(sbW, 116, 240));
        s.procColWatchW   = static_cast<uint16_t>(std::clamp(getInt(L"Layout", L"ProcWatchW", 44),  36, 84));
        s.procColPidW     = static_cast<uint16_t>(std::clamp(getInt(L"Layout", L"ProcPidW",   74),  52, 200));
        s.procColCpuW     = static_cast<uint16_t>(std::clamp(getInt(L"Layout", L"ProcCpuW",   92),  64, 240));
        s.procColMemW     = static_cast<uint16_t>(std::clamp(getInt(L"Layout", L"ProcMemW",   130), 86, 300));
        s.procColDiskW    = static_cast<uint16_t>(std::clamp(getInt(L"Layout", L"ProcDiskW",  102), 72, 240));
        int exW           = getInt(L"Layout", L"ProcExtraW", 0);
        s.procColExtraW   = (exW <= 0) ? 0u : static_cast<uint16_t>(std::clamp(exW, 60, 240));
        s.svcColNameW     = static_cast<uint16_t>(std::clamp(getInt(L"Layout", L"SvcNameW",   220), 100, 460));
        s.svcColPidW      = static_cast<uint16_t>(std::clamp(getInt(L"Layout", L"SvcPidW",    76),  52, 180));
        s.svcColStatusW   = static_cast<uint16_t>(std::clamp(getInt(L"Layout", L"SvcStatusW", 108), 76, 220));
        s.stColNameW      = static_cast<uint16_t>(std::clamp(getInt(L"Layout", L"StNameW",    220), 100, 460));
        s.stColScopeW     = static_cast<uint16_t>(std::clamp(getInt(L"Layout", L"StScopeW",   90),  64, 200));
        s.stColStatusW    = static_cast<uint16_t>(std::clamp(getInt(L"Layout", L"StStatusW",  102), 74, 220));
        auto loadOptCol = [&](const wchar_t* k, int lo, int hi) -> uint16_t {
            int v = getInt(L"Layout", k, 0);
            return (v <= 0) ? 0u : static_cast<uint16_t>(std::clamp(v, lo, hi));
        };
        s.recColCpuW      = loadOptCol(L"RecCpuW",   84, 260);
        s.recColMemW      = loadOptCol(L"RecMemW",   100, 300);
        s.recColDeltaW    = loadOptCol(L"RecDeltaW", 72, 220);
        s.recColDiskW     = loadOptCol(L"RecDiskW",  96, 280);
        s.recColPthW      = loadOptCol(L"RecPthW",   88, 260);
    }

    {
        std::array<MetricKind, 4> loaded{};
        bool seen[5]{};
        bool valid = true;
        const wchar_t* slotKeys[4] = { L"Slot0", L"Slot1", L"Slot2", L"Slot3" };
        for (int i = 0; i < 4; ++i) {
            int v = getInt(L"Dashboard", slotKeys[i], i);
            if (v < 0 || v > 4 || seen[v]) { valid = false; break; }
            seen[v] = true;
            loaded[i] = static_cast<MetricKind>(v);
        }
        if (valid) s.dashboardMetrics = loaded;
    }
}

inline void SaveAppSettings(const AppSettings& s) {
    std::wstring path = GetSettingsIniPath(true);
    auto setInt = [&](const wchar_t* sec, const wchar_t* key, int val) {
        wchar_t buf[24];
        std::swprintf(buf, 24, L"%d", val);
        WritePrivateProfileStringW(sec, key, buf, path.c_str());
    };

    setInt(L"General", L"DarkTheme", (static_cast<uint8_t>(s.themePreset) >= 3) ? 1 : 0);
    setInt(L"General", L"ThemePreset", static_cast<int>(s.themePreset));
    setInt(L"General", L"AccentPreset", static_cast<int>(s.accentPreset));
    setInt(L"General", L"CustomAccentRgb", static_cast<int>(s.customAccentRgb & 0xFFFFFFu));
    setInt(L"General", L"Language", static_cast<int>(s.language));
    setInt(L"General", L"CloseToTray", s.closeToTray ? 1 : 0);
    setInt(L"General", L"AutoCheckUpdates", s.autoCheckUpdates ? 1 : 0);
    setInt(L"General", L"AlwaysOnTop", s.mainAlwaysOnTop ? 1 : 0);
    setInt(L"General", L"FlatProcessView", s.flatProcessView ? 1 : 0);
    setInt(L"General", L"CompactRows", s.compactTableRows ? 1 : 0);
    setInt(L"General", L"RefreshMs", static_cast<int>(s.refreshIntervalMs));
    setInt(L"General", L"ExtraColumn", static_cast<int>(s.extraColumn));

    setInt(L"Overlay", L"Style", static_cast<int>(s.overlayStyle));
    setInt(L"Overlay", L"Layout", static_cast<int>(s.overlayLayout));
    setInt(L"Overlay", L"ColorScheme", static_cast<int>(s.overlayColorScheme));
    setInt(L"Overlay", L"Opacity", static_cast<int>(s.overlayOpacity));
    setInt(L"Overlay", L"WidthScale", static_cast<int>(s.overlayWidthScale));
    setInt(L"Overlay", L"CornerRadius", static_cast<int>(s.overlayCornerRadius));
    setInt(L"Overlay", L"FontScale", static_cast<int>(s.overlayFontScale));
    setInt(L"Overlay", L"ShowBorder", s.overlayShowBorder ? 1 : 0);
    setInt(L"Overlay", L"UseCustomBg", s.overlayUseCustomBg ? 1 : 0);
    setInt(L"Overlay", L"CustomBgRgb", static_cast<int>(s.overlayCustomBgRgb & 0xFFFFFFu));
    setInt(L"Overlay", L"AutoHideHeader", s.overlayAutoHideHeader ? 1 : 0);
    setInt(L"Overlay", L"HideOnFullscreen", s.overlayHideOnFullscreen ? 1 : 0);
    setInt(L"Overlay", L"WasOpen", s.overlayWasOpen ? 1 : 0);
    if (s.overlayPosX != INT32_MIN && s.overlayPosY != INT32_MIN) {
        setInt(L"Overlay", L"PosX", s.overlayPosX);
        setInt(L"Overlay", L"PosY", s.overlayPosY);
    }
    setInt(L"Overlay", L"ShowCpu", s.ovShowCpu ? 1 : 0);
    setInt(L"Overlay", L"ShowMem", s.ovShowMem ? 1 : 0);
    setInt(L"Overlay", L"ShowNet", s.ovShowNet ? 1 : 0);
    setInt(L"Overlay", L"ShowDisk", s.ovShowDisk ? 1 : 0);
    setInt(L"Overlay", L"ShowGpu", s.ovShowGpu ? 1 : 0);
    setInt(L"Overlay", L"ShowPinned", s.ovShowPinned ? 1 : 0);

    setInt(L"Format", L"NetUnit", static_cast<int>(s.netUnitMode));
    setInt(L"Format", L"MemMode", static_cast<int>(s.memDisplayMode));
    setInt(L"Format", L"ShowDecimals", s.showDecimals ? 1 : 0);

    if (s.mainWinX != INT32_MIN && s.mainWinY != INT32_MIN && s.mainWinW >= 400 && s.mainWinH >= 300) {
        setInt(L"Window", L"PosX", s.mainWinX);
        setInt(L"Window", L"PosY", s.mainWinY);
        setInt(L"Window", L"Width", s.mainWinW);
        setInt(L"Window", L"Height", s.mainWinH);
    }
    setInt(L"Window", L"SortCol", static_cast<int>(s.defaultSortCol));
    setInt(L"Window", L"SortDesc", s.defaultSortDesc ? 1 : 0);

    setInt(L"Recorder", L"IntervalMs", static_cast<int>(s.recordIntervalMs));
    setInt(L"Recorder", L"DurationSec", static_cast<int>(s.recordDurationSec));
    setInt(L"Recorder", L"AutoExport", s.recordAutoExport ? 1 : 0);
    setInt(L"Recorder", L"ShowSysBaseline", s.recordShowSysBaseline ? 1 : 0);

    setInt(L"Layout", L"SidebarW",   static_cast<int>(s.sidebarWidthDip));
    setInt(L"Layout", L"ProcWatchW", static_cast<int>(s.procColWatchW));
    setInt(L"Layout", L"ProcPidW",   static_cast<int>(s.procColPidW));
    setInt(L"Layout", L"ProcCpuW",   static_cast<int>(s.procColCpuW));
    setInt(L"Layout", L"ProcMemW",   static_cast<int>(s.procColMemW));
    setInt(L"Layout", L"ProcDiskW",  static_cast<int>(s.procColDiskW));
    setInt(L"Layout", L"ProcExtraW", static_cast<int>(s.procColExtraW));
    setInt(L"Layout", L"SvcNameW",   static_cast<int>(s.svcColNameW));
    setInt(L"Layout", L"SvcPidW",    static_cast<int>(s.svcColPidW));
    setInt(L"Layout", L"SvcStatusW", static_cast<int>(s.svcColStatusW));
    setInt(L"Layout", L"StNameW",    static_cast<int>(s.stColNameW));
    setInt(L"Layout", L"StScopeW",   static_cast<int>(s.stColScopeW));
    setInt(L"Layout", L"StStatusW",  static_cast<int>(s.stColStatusW));
    setInt(L"Layout", L"RecCpuW",    static_cast<int>(s.recColCpuW));
    setInt(L"Layout", L"RecMemW",    static_cast<int>(s.recColMemW));
    setInt(L"Layout", L"RecDeltaW",  static_cast<int>(s.recColDeltaW));
    setInt(L"Layout", L"RecDiskW",   static_cast<int>(s.recColDiskW));
    setInt(L"Layout", L"RecPthW",    static_cast<int>(s.recColPthW));

    const wchar_t* slotKeys[4] = { L"Slot0", L"Slot1", L"Slot2", L"Slot3" };
    for (int i = 0; i < 4; ++i) {
        setInt(L"Dashboard", slotKeys[i], static_cast<int>(s.dashboardMetrics[i]));
    }
}

// Per-user Windows autostart (HKCU\...\Run + StartupApproved), no UAC required.
inline constexpr const wchar_t* kStartupRunKeyPath =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
inline constexpr const wchar_t* kStartupApprovedRunKeyPath =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
inline constexpr const wchar_t* kStartupValueName = L"WinMonitor";

inline std::wstring BuildAutostartCommandLine() {
    wchar_t exeBuf[MAX_PATH]{};
    DWORD len = GetModuleFileNameW(nullptr, exeBuf, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return {};
    return std::wstring(L"\"") + std::wstring(exeBuf, len) + L"\" --autostart";
}

inline bool IsLaunchAtStartupEnabled() noexcept {
    HKEY hRun = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kStartupRunKeyPath, 0, KEY_READ, &hRun) != ERROR_SUCCESS) {
        return false;
    }
    DWORD type = 0;
    wchar_t buf[1024]{};
    DWORD cb = sizeof(buf) - sizeof(wchar_t);
    LONG rc = RegQueryValueExW(hRun, kStartupValueName, nullptr, &type, reinterpret_cast<BYTE*>(buf), &cb);
    RegCloseKey(hRun);
    if (rc != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ) || buf[0] == L'\0') {
        return false;
    }

    // Honor Task Manager / Startup tab disable override in StartupApproved\Run
    HKEY hApp = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kStartupApprovedRunKeyPath, 0, KEY_READ, &hApp) == ERROR_SUCCESS) {
        BYTE data[16]{};
        DWORD dataCb = sizeof(data);
        DWORD dataType = 0;
        bool approved = true;
        if (RegQueryValueExW(hApp, kStartupValueName, nullptr, &dataType, data, &dataCb) == ERROR_SUCCESS && dataCb >= 1) {
            approved = ((data[0] & 0x01) == 0);
        }
        RegCloseKey(hApp);
        if (!approved) return false;
    }
    return true;
}

inline bool SetLaunchAtStartup(bool enable) noexcept {
    if (enable) {
        std::wstring cmd = BuildAutostartCommandLine();
        if (cmd.empty()) return false;
        HKEY hRun = nullptr;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, kStartupRunKeyPath, 0, nullptr, 0,
                            KEY_SET_VALUE, nullptr, &hRun, nullptr) != ERROR_SUCCESS) {
            return false;
        }
        const DWORD bytes = static_cast<DWORD>((cmd.size() + 1) * sizeof(wchar_t));
        LONG rc = RegSetValueExW(hRun, kStartupValueName, 0, REG_SZ,
                                 reinterpret_cast<const BYTE*>(cmd.c_str()), bytes);
        RegCloseKey(hRun);
        if (rc != ERROR_SUCCESS) return false;

        // Clear any previous Task Manager disable flag in StartupApproved\Run so Windows executes it.
        HKEY hApp = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, kStartupApprovedRunKeyPath, 0, KEY_SET_VALUE, &hApp) == ERROR_SUCCESS) {
            RegDeleteValueW(hApp, kStartupValueName);
            RegCloseKey(hApp);
        }
        return true;
    }

    bool ok = true;
    HKEY hRun = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kStartupRunKeyPath, 0, KEY_SET_VALUE, &hRun) == ERROR_SUCCESS) {
        LONG rc = RegDeleteValueW(hRun, kStartupValueName);
        if (rc != ERROR_SUCCESS && rc != ERROR_FILE_NOT_FOUND) ok = false;
        RegCloseKey(hRun);
    }
    HKEY hApp = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kStartupApprovedRunKeyPath, 0, KEY_SET_VALUE, &hApp) == ERROR_SUCCESS) {
        RegDeleteValueW(hApp, kStartupValueName);
        RegCloseKey(hApp);
    }
    return ok;
}

inline void SyncLaunchAtStartupPathIfEnabled() noexcept {
    if (!IsLaunchAtStartupEnabled()) return;
    std::wstring expected = BuildAutostartCommandLine();
    if (expected.empty()) return;

    HKEY hRun = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kStartupRunKeyPath, 0, KEY_READ | KEY_SET_VALUE, &hRun) != ERROR_SUCCESS) {
        return;
    }
    wchar_t buf[1024]{};
    DWORD cb = sizeof(buf) - sizeof(wchar_t);
    DWORD type = 0;
    if (RegQueryValueExW(hRun, kStartupValueName, nullptr, &type, reinterpret_cast<BYTE*>(buf), &cb) == ERROR_SUCCESS &&
        (type == REG_SZ || type == REG_EXPAND_SZ)) {
        std::wstring current(buf, wcsnlen(buf, cb / sizeof(wchar_t)));
        if (_wcsicmp(current.c_str(), expected.c_str()) != 0) {
            const DWORD bytes = static_cast<DWORD>((expected.size() + 1) * sizeof(wchar_t));
            RegSetValueExW(hRun, kStartupValueName, 0, REG_SZ,
                           reinterpret_cast<const BYTE*>(expected.c_str()), bytes);
        }
    }
    RegCloseKey(hRun);
}

struct ThemePalette {
    bool isDark = false;
    D2D1_COLOR_F bgWindow;
    D2D1_COLOR_F bgSurface;
    D2D1_COLOR_F bgElevated;
    D2D1_COLOR_F bgRowAlt;
    D2D1_COLOR_F bgRowHover;
    D2D1_COLOR_F bgRowSelected;
    D2D1_COLOR_F bgInput;
    D2D1_COLOR_F borderSubtle;
    D2D1_COLOR_F borderStrong;
    D2D1_COLOR_F textPrimary;
    D2D1_COLOR_F textSecondary;
    D2D1_COLOR_F textMuted;
    D2D1_COLOR_F accent;
    D2D1_COLOR_F accentSoft;
    D2D1_COLOR_F accentBorder;
    D2D1_COLOR_F chartBlue;
    D2D1_COLOR_F green;
    D2D1_COLOR_F greenSoft;
    D2D1_COLOR_F amber;
    D2D1_COLOR_F amberSoft;
    D2D1_COLOR_F red;
    D2D1_COLOR_F redSoft;
    D2D1_COLOR_F purple;
    D2D1_COLOR_F purpleSoft;
    D2D1_COLOR_F cyan;

    static ThemePalette Dark() noexcept {
        ThemePalette p{};
        p.isDark        = true;
        p.bgWindow      = ColorHex(0x111317);
        p.bgSurface     = ColorHex(0x181B21);
        p.bgElevated    = ColorHex(0x1F232B);
        p.bgRowAlt      = ColorHex(0x15181E);
        p.bgRowHover    = ColorHex(0x232832);
        p.bgInput       = ColorHex(0x0E1014);
        p.borderSubtle  = ColorHex(0xFFFFFF, 0.075f);
        p.borderStrong  = ColorHex(0xFFFFFF, 0.145f);
        p.textPrimary   = ColorHex(0xF3F4F7);
        p.textSecondary = ColorHex(0xA1A8B6);
        p.textMuted     = ColorHex(0x707887);
        p.accent        = ColorHex(0x60A5FA);
        p.accentSoft    = ColorHex(0x60A5FA, 0.14f);
        p.accentBorder  = ColorHex(0x60A5FA, 0.32f);
        p.bgRowSelected = BlendOpaque(p.bgSurface, p.accent, 0.14f);
        p.chartBlue     = ColorHex(0x38BDF8);
        p.green         = ColorHex(0x34D399);
        p.greenSoft     = ColorHex(0x34D399, 0.13f);
        p.amber         = ColorHex(0xFBBF24);
        p.amberSoft     = ColorHex(0xFBBF24, 0.13f);
        p.red           = ColorHex(0xF87171);
        p.redSoft       = ColorHex(0xF87171, 0.14f);
        p.purple        = ColorHex(0xA78BFA);
        p.purpleSoft    = ColorHex(0xA78BFA, 0.13f);
        p.cyan          = ColorHex(0x22D3EE);
        return p;
    }

    static ThemePalette Light() noexcept {
        ThemePalette p{};
        p.isDark        = false;
        p.bgWindow      = ColorHex(0xF4F5F8);
        p.bgSurface     = ColorHex(0xFFFFFF);
        p.bgElevated    = ColorHex(0xF9FAFC);
        p.bgRowAlt      = ColorHex(0xFAFAFC);
        p.bgRowHover    = ColorHex(0xF1F3F7);
        p.bgInput       = ColorHex(0xEEF0F4);
        p.borderSubtle  = ColorHex(0x0F172A, 0.076f);
        p.borderStrong  = ColorHex(0x0F172A, 0.148f);
        p.textPrimary   = ColorHex(0x14171F);
        p.textSecondary = ColorHex(0x4E5565);
        p.textMuted     = ColorHex(0x7C8496);
        p.accent        = ColorHex(0x2563EB);
        p.accentSoft    = ColorHex(0x2563EB, 0.085f);
        p.accentBorder  = ColorHex(0x2563EB, 0.25f);
        p.bgRowSelected = BlendOpaque(p.bgSurface, p.accent, 0.078f);
        p.chartBlue     = ColorHex(0x2563EB);
        p.green         = ColorHex(0x059669);
        p.greenSoft     = ColorHex(0x059669, 0.095f);
        p.amber         = ColorHex(0xD97706);
        p.amberSoft     = ColorHex(0xD97706, 0.095f);
        p.red           = ColorHex(0xDC2626);
        p.redSoft       = ColorHex(0xDC2626, 0.090f);
        p.purple        = ColorHex(0x7C3AED);
        p.purpleSoft    = ColorHex(0x7C3AED, 0.095f);
        p.cyan          = ColorHex(0x0891B2);
        return p;
    }

    static ThemePalette FromPreset(AppThemePreset preset, AccentColorPreset accent = AccentColorPreset::Auto, uint32_t customRgb = 0x2563EB) noexcept {
        ThemePalette p{};
        switch (preset) {
        case AppThemePreset::PorcelainLight:
            p = Light();
            break;
        case AppThemePreset::WarmPaper:
            p = Light();
            p.bgWindow      = ColorHex(0xF5F1E8);
            p.bgSurface     = ColorHex(0xFDFBF6);
            p.bgElevated    = ColorHex(0xF8F4EC);
            p.bgRowAlt      = ColorHex(0xFAF7F0);
            p.bgRowHover    = ColorHex(0xEFEAE0);
            p.bgInput       = ColorHex(0xEBE5D8);
            p.borderSubtle  = ColorHex(0x3B2F20, 0.085f);
            p.borderStrong  = ColorHex(0x3B2F20, 0.165f);
            p.textPrimary   = ColorHex(0x26201A);
            p.textSecondary = ColorHex(0x5C5145);
            p.textMuted     = ColorHex(0x847666);
            p.accent        = ColorHex(0x8C4F1E);
            p.accentSoft    = ColorHex(0x8C4F1E, 0.09f);
            p.accentBorder  = ColorHex(0x8C4F1E, 0.26f);
            p.bgRowSelected = BlendOpaque(p.bgSurface, p.accent, 0.085f);
            break;
        case AppThemePreset::MistBlue:
            p = Light();
            p.bgWindow      = ColorHex(0xEDF2F8);
            p.bgSurface     = ColorHex(0xFAFDFE);
            p.bgElevated    = ColorHex(0xF3F7FC);
            p.bgRowAlt      = ColorHex(0xF6F9FD);
            p.bgRowHover    = ColorHex(0xE8F0F9);
            p.bgInput       = ColorHex(0xE3ECF5);
            p.borderSubtle  = ColorHex(0x1E3A5F, 0.088f);
            p.borderStrong  = ColorHex(0x1E3A5F, 0.17f);
            p.textPrimary   = ColorHex(0x0F172A);
            p.textSecondary = ColorHex(0x475569);
            p.textMuted     = ColorHex(0x64748B);
            p.accent        = ColorHex(0x1D4ED8);
            p.accentSoft    = ColorHex(0x1D4ED8, 0.085f);
            p.accentBorder  = ColorHex(0x1D4ED8, 0.25f);
            p.bgRowSelected = BlendOpaque(p.bgSurface, p.accent, 0.08f);
            break;
        case AppThemePreset::ObsidianDark:
            p = Dark();
            break;
        case AppThemePreset::MidnightNavy:
            p = Dark();
            p.bgWindow      = ColorHex(0x0D1424);
            p.bgSurface     = ColorHex(0x141F33);
            p.bgElevated    = ColorHex(0x1B2942);
            p.bgRowAlt      = ColorHex(0x111A2C);
            p.bgRowHover    = ColorHex(0x213250);
            p.bgInput       = ColorHex(0x0A101D);
            p.borderSubtle  = ColorHex(0x93C5FD, 0.09f);
            p.borderStrong  = ColorHex(0x93C5FD, 0.175f);
            p.textPrimary   = ColorHex(0xF1F5F9);
            p.textSecondary = ColorHex(0xA6B7D0);
            p.textMuted     = ColorHex(0x768BA8);
            p.accent        = ColorHex(0x60A5FA);
            p.accentSoft    = ColorHex(0x60A5FA, 0.14f);
            p.accentBorder  = ColorHex(0x60A5FA, 0.32f);
            p.bgRowSelected = BlendOpaque(p.bgSurface, p.accent, 0.15f);
            break;
        case AppThemePreset::OledBlack:
            p = Dark();
            p.bgWindow      = ColorHex(0x070709);
            p.bgSurface     = ColorHex(0x111216);
            p.bgElevated    = ColorHex(0x191B21);
            p.bgRowAlt      = ColorHex(0x0C0D10);
            p.bgRowHover    = ColorHex(0x1F222A);
            p.bgInput       = ColorHex(0x040406);
            p.borderSubtle  = ColorHex(0xFFFFFF, 0.08f);
            p.borderStrong  = ColorHex(0xFFFFFF, 0.155f);
            p.bgRowSelected = BlendOpaque(p.bgSurface, p.accent, 0.13f);
            break;
        }

        if (accent != AccentColorPreset::Auto) {
            uint32_t hex = customRgb & 0xFFFFFFu;
            switch (accent) {
            case AccentColorPreset::Sapphire: hex = p.isDark ? 0x60A5FA : 0x2563EB; break;
            case AccentColorPreset::Emerald:  hex = p.isDark ? 0x34D399 : 0x059669; break;
            case AccentColorPreset::Violet:   hex = p.isDark ? 0xA78BFA : 0x7C3AED; break;
            case AccentColorPreset::Amber:    hex = p.isDark ? 0xFBBF24 : 0xD97706; break;
            case AccentColorPreset::Rose:     hex = p.isDark ? 0xFB7185 : 0xE11D48; break;
            case AccentColorPreset::Cyan:     hex = p.isDark ? 0x22D3EE : 0x0891B2; break;
            case AccentColorPreset::Custom:   hex = customRgb & 0xFFFFFFu; break;
            default: break;
            }
            p.accent        = ColorHex(hex, 1.0f);
            p.accentSoft    = ColorHex(hex, p.isDark ? 0.145f : 0.088f);
            p.accentBorder  = ColorHex(hex, p.isDark ? 0.34f : 0.26f);
            p.bgRowSelected = BlendOpaque(p.bgSurface, p.accent, p.isDark ? 0.145f : 0.080f);
        }
        return p;
    }

    static ThemePalette Resolve(const AppSettings& s) noexcept {
        return FromPreset(s.themePreset, s.accentPreset, s.customAccentRgb);
    }
};

// Case-insensitive ASCII/Unicode helpers
inline std::wstring ToLowerW(std::wstring_view sv) {
    std::wstring out;
    out.reserve(sv.size());
    for (wchar_t ch : sv) {
        out.push_back(static_cast<wchar_t>(std::towlower(ch)));
    }
    return out;
}

inline bool EqualsIgnoreCase(std::wstring_view a, std::wstring_view b) noexcept {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::towlower(a[i]) != std::towlower(b[i])) return false;
    }
    return true;
}

inline bool ContainsIgnoreCase(std::wstring_view haystack, std::wstring_view needle) noexcept {
    if (needle.empty()) return true;
    if (haystack.size() < needle.size()) return false;
    const size_t limit = haystack.size() - needle.size();
    for (size_t i = 0; i <= limit; ++i) {
        bool match = true;
        for (size_t j = 0; j < needle.size(); ++j) {
            if (std::towlower(haystack[i + j]) != std::towlower(needle[j])) {
                match = false;
                break;
            }
        }
        if (match) return true;
    }
    return false;
}

inline std::wstring ExtractFileName(std::wstring_view path) {
    size_t pos = path.find_last_of(L"\\/");
    if (pos == std::wstring_view::npos) return std::wstring(path);
    return std::wstring(path.substr(pos + 1));
}

inline std::wstring FormatBytesMemory(uint64_t bytes) {
    wchar_t buf[64];
    const double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
    if (mb >= 1024.0) {
        std::swprintf(buf, 64, L"%.2f GB", mb / 1024.0);
    } else if (mb >= 0.1) {
        std::swprintf(buf, 64, L"%.1f MB", mb);
    } else {
        std::swprintf(buf, 64, L"%llu KB", static_cast<unsigned long long>(bytes / 1024));
    }
    return buf;
}

inline std::wstring FormatBytesRate(double bytesPerSec) {
    wchar_t buf[64];
    if (bytesPerSec < 512.0) {
        return L"0 KB/s";
    }
    const double kb = bytesPerSec / 1024.0;
    if (kb < 1000.0) {
        if (kb >= 100.0) std::swprintf(buf, 64, L"%.0f KB/s", kb);
        else std::swprintf(buf, 64, L"%.1f KB/s", kb);
    } else {
        const double mb = kb / 1024.0;
        if (mb < 1000.0) {
            std::swprintf(buf, 64, L"%.2f MB/s", mb);
        } else {
            std::swprintf(buf, 64, L"%.2f GB/s", mb / 1024.0);
        }
    }
    return buf;
}

// Compact rate formatter for sleek overlay widget (supports AutoBytes, MbpsBits, FixedKB)
inline std::wstring FormatCompactRate(double bytesPerSec, NetUnitMode mode = NetUnitMode::AutoBytes) {
    wchar_t buf[48];
    if (mode == NetUnitMode::MbpsBits) {
        const double bps = bytesPerSec * 8.0;
        if (bps < 1000.0) return L"0 Kbps";
        const double kbps = bps / 1000.0;
        if (kbps < 1000.0) {
            if (kbps >= 100.0) std::swprintf(buf, 48, L"%.0f Kbps", kbps);
            else std::swprintf(buf, 48, L"%.1f Kbps", kbps);
            return buf;
        }
        const double mbps = kbps / 1000.0;
        if (mbps >= 100.0) std::swprintf(buf, 48, L"%.1f Mbps", mbps);
        else std::swprintf(buf, 48, L"%.2f Mbps", mbps);
        return buf;
    }
    if (mode == NetUnitMode::FixedKB) {
        const double kb = bytesPerSec / 1024.0;
        if (kb < 0.1) return L"0 KB/s";
        if (kb >= 100.0) std::swprintf(buf, 48, L"%.0f KB/s", kb);
        else std::swprintf(buf, 48, L"%.1f KB/s", kb);
        return buf;
    }

    if (bytesPerSec < 100.0) {
        return L"0 B/s";
    }
    if (bytesPerSec < 1024.0) {
        std::swprintf(buf, 48, L"%.0f B/s", bytesPerSec);
        return buf;
    }
    const double kb = bytesPerSec / 1024.0;
    if (kb < 1000.0) {
        if (kb >= 100.0) std::swprintf(buf, 48, L"%.0f KB/s", kb);
        else std::swprintf(buf, 48, L"%.1f KB/s", kb);
        return buf;
    }
    const double mb = kb / 1024.0;
    if (mb >= 100.0) std::swprintf(buf, 48, L"%.1f MB/s", mb);
    else std::swprintf(buf, 48, L"%.2f MB/s", mb);
    return buf;
}

inline std::wstring FormatPercent(double pct, bool decimals = true) {
    wchar_t buf[32];
    if (!decimals) {
        std::swprintf(buf, 32, L"%.0f%%", std::max(0.0, pct));
        return buf;
    }
    if (pct < 0.05) {
        return L"0.0%";
    }
    std::swprintf(buf, 32, L"%.1f%%", pct);
    return buf;
}

inline std::wstring FormatMemoryMetric(double pct, uint64_t usedBytes, MemDisplayMode mode, bool decimals = false) {
    wchar_t buf[48];
    const double usedGb = static_cast<double>(usedBytes) / (1024.0 * 1024.0 * 1024.0);
    if (mode == MemDisplayMode::UsedGB) {
        std::swprintf(buf, 48, L"%.1f GB", usedGb);
        return buf;
    }
    if (mode == MemDisplayMode::Both) {
        std::swprintf(buf, 48, L"%.0f%% · %.1fG", pct, usedGb);
        return buf;
    }
    if (decimals) {
        std::swprintf(buf, 48, L"%.1f%%", pct);
    } else {
        std::swprintf(buf, 48, L"%.0f%%", pct);
    }
    return buf;
}
