#pragma once

#include <winsock2.h>
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <cstdint>
#include <cstring>
#include <cwctype>
#include <string>
#include <string_view>
#include <vector>
#include <array>
#include <algorithm>
#include <cstdio>
#include <type_traits>
#include <utility>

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

// Zero-allocation, vtable-free 16-byte callback replacing 64-byte std::function
template <typename Sig>
class LightCallback;

template <typename R, typename... Args>
class LightCallback<R(Args...)> {
public:
    constexpr LightCallback() noexcept = default;
    constexpr LightCallback(std::nullptr_t) noexcept {}

    template <typename F>
        requires (!std::is_same_v<std::decay_t<F>, LightCallback> &&
                  !std::is_same_v<std::decay_t<F>, std::nullptr_t> &&
                  std::is_trivially_copyable_v<std::decay_t<F>> &&
                  sizeof(std::decay_t<F>) <= sizeof(void*) &&
                  alignof(std::decay_t<F>) <= alignof(void*))
    LightCallback(F&& f) noexcept {
        using DF = std::decay_t<F>;
        ctx_ = nullptr;
        std::memcpy(&ctx_, &f, sizeof(DF));
        fn_ = [](void* raw, Args... args) -> R {
            return (*reinterpret_cast<DF*>(&raw))(std::forward<Args>(args)...);
        };
    }

    LightCallback& operator=(std::nullptr_t) noexcept {
        ctx_ = nullptr;
        fn_  = nullptr;
        return *this;
    }

    explicit operator bool() const noexcept { return fn_ != nullptr; }

    R operator()(Args... args) const {
        return fn_(ctx_, std::forward<Args>(args)...);
    }

private:
    void* ctx_ = nullptr;
    R (*fn_)(void*, Args...) = nullptr;
};

inline D2D1_COLOR_F ColorHex(uint32_t rgb, float alpha = 1.0f) noexcept {
    return D2D1::ColorF(
        static_cast<float>((rgb >> 16) & 0xFF) * (1.0f / 255.0f),
        static_cast<float>((rgb >> 8) & 0xFF) * (1.0f / 255.0f),
        static_cast<float>(rgb & 0xFF) * (1.0f / 255.0f),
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
    DarkTranslucent  = 0,
    UltraClearDark   = 1,
    FollowTheme      = 2,
    LightTranslucent = 3
};

enum class OverlayLayout : uint8_t {
    StandardCard = 0,
    CompactBar   = 1,
    MiniCard     = 2
};

enum class NetUnitMode : uint8_t {
    AutoBytes = 0,
    MbpsBits  = 1,
    FixedKB   = 2
};

enum class MemDisplayMode : uint8_t {
    Percent = 0,
    UsedGB  = 1,
    Both    = 2
};

enum class ExtraColumnMode : uint8_t {
    Threads = 0,
    Handles = 1,
    Commit  = 2
};

enum class MetricKind : uint8_t {
    Cpu     = 0,
    Memory  = 1,
    Disk    = 2,
    Network = 3,
    Gpu     = 4
};

enum class AppLanguage : uint8_t {
    Auto = 0,
    ZhCN = 1,
    ZhTW = 2,
    EnUS = 3,
    JaJP = 4
};

enum class AppThemePreset : uint8_t {
    PorcelainLight = 0,
    WarmPaper      = 1,
    MistBlue       = 2,
    ObsidianDark   = 3,
    MidnightNavy   = 4,
    OledBlack      = 5
};

enum class AccentColorPreset : uint8_t {
    Auto     = 0,
    Sapphire = 1,
    Emerald  = 2,
    Violet   = 3,
    Amber    = 4,
    Rose     = 5,
    Cyan     = 6,
    Custom   = 7
};

enum class OverlayColorScheme : uint8_t {
    Classic    = 0,
    Nordic     = 1,
    Neon       = 2,
    Monochrome = 3
};

struct AppSettings {
    // Theme, Language & General
    bool isDarkTheme           = false;
    AppThemePreset themePreset = AppThemePreset::PorcelainLight;
    AccentColorPreset accentPreset = AccentColorPreset::Auto;
    uint32_t customAccentRgb   = 0x2563EB;
    AppLanguage language       = AppLanguage::Auto;
    bool closeToTray           = true;
    bool launchAtStartup       = false;
    bool autoCheckUpdates      = true;
    bool mainAlwaysOnTop       = false;
    bool flatProcessView       = false;
    bool compactTableRows      = false;
    uint32_t refreshIntervalMs = 1000;
    ExtraColumnMode extraColumn = ExtraColumnMode::Threads;

    // Dashboard & Performance 4-Slot Metric Selection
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
    uint32_t           overlayCustomBgRgb      = 0x161B26;
    bool               overlayAutoHideHeader   = false;
    bool               overlayHideOnFullscreen = true;
    bool               overlayWasOpen          = false;
    int32_t            overlayPosX             = INT32_MIN;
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
    uint32_t       recordIntervalMs      = 1000;
    uint32_t       recordDurationSec     = 0;
    bool           recordAutoExport      = true;
    bool           recordShowSysBaseline = false;

    // Resizable Sidebar & Table Column Widths (DIP; 0 = default)
    uint16_t       sidebarWidthDip       = 150;
    uint16_t       procColWatchW         = 44;
    uint16_t       procColPidW           = 74;
    uint16_t       procColCpuW           = 92;
    uint16_t       procColMemW           = 130;
    uint16_t       procColDiskW          = 102;
    uint16_t       procColExtraW         = 0;
    uint16_t       svcColNameW           = 220;
    uint16_t       svcColPidW            = 76;
    uint16_t       svcColStatusW         = 108;
    uint16_t       stColNameW            = 220;
    uint16_t       stColScopeW           = 90;
    uint16_t       stColStatusW          = 102;
    uint16_t       netColNameW           = 186;
    uint16_t       netColPidW            = 72;
    uint16_t       netColProtoW          = 76;
    uint16_t       netColLocalW          = 196;
    uint16_t       netColStateW          = 114;
    uint16_t       recColCpuW            = 0;
    uint16_t       recColMemW            = 0;
    uint16_t       recColDeltaW          = 0;
    uint16_t       recColDiskW           = 0;
    uint16_t       recColPthW            = 0;
};

std::wstring GetSettingsIniPath(bool ensureDir = false);
void LoadAppSettings(AppSettings& s);
void SaveAppSettings(const AppSettings& s);

std::wstring BuildAutostartCommandLine();
bool IsLaunchAtStartupEnabled() noexcept;
bool SetLaunchAtStartup(bool enable) noexcept;
void SyncLaunchAtStartupPathIfEnabled() noexcept;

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

    static ThemePalette Dark() noexcept;
    static ThemePalette Light() noexcept;
    static ThemePalette FromPreset(
        AppThemePreset preset,
        AccentColorPreset accent = AccentColorPreset::Auto,
        uint32_t customRgb = 0x2563EB) noexcept;
    static ThemePalette Resolve(const AppSettings& s) noexcept {
        return FromPreset(s.themePreset, s.accentPreset, s.customAccentRgb);
    }
};

// Fast ASCII-first Unicode lowercase helper (skips CRT locale lock for 99.9% of chars: ASCII & CJK)
inline wchar_t FastLowerW(wchar_t ch) noexcept {
    if (ch < 0x80) {
        return (ch >= L'A' && ch <= L'Z') ? static_cast<wchar_t>(ch | 0x20) : ch;
    }
    if (ch >= 0x3000 && ch <= 0x9FFF) {
        return ch; // CJK Unified Ideographs & punctuation are caseless
    }
    return static_cast<wchar_t>(std::towlower(ch));
}

std::wstring ToLowerW(std::wstring_view sv);
bool EqualsIgnoreCase(std::wstring_view a, std::wstring_view b) noexcept;
bool ContainsIgnoreCase(std::wstring_view haystack, std::wstring_view needle) noexcept;
std::wstring ExtractFileName(std::wstring_view path);

// Zero-allocation stack buffer formatters (return character count written, NUL-terminated)
size_t FormatBytesMemoryBuf(uint64_t bytes, wchar_t* buf, size_t cap) noexcept;
size_t FormatBytesRateBuf(double bytesPerSec, wchar_t* buf, size_t cap) noexcept;
size_t FormatCompactRateBuf(double bytesPerSec, NetUnitMode mode, wchar_t* buf, size_t cap) noexcept;
size_t FormatPercentBuf(double pct, bool decimals, wchar_t* buf, size_t cap) noexcept;
size_t FormatMemoryMetricBuf(double pct, uint64_t usedBytes, MemDisplayMode mode, bool decimals, wchar_t* buf, size_t cap) noexcept;

std::wstring FormatBytesMemory(uint64_t bytes);
std::wstring FormatBytesRate(double bytesPerSec);
std::wstring FormatCompactRate(double bytesPerSec, NetUnitMode mode = NetUnitMode::AutoBytes);
std::wstring FormatPercent(double pct, bool decimals = true);
std::wstring FormatMemoryMetric(double pct, uint64_t usedBytes, MemDisplayMode mode, bool decimals = false);
