#include "core/common.h"
#include <cstddef>
#include <cstdlib>

namespace {

constexpr const wchar_t* kStartupRunKeyPath =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr const wchar_t* kStartupApprovedRunKeyPath =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
constexpr const wchar_t* kStartupValueName = L"WinMonitor";

enum IniSec : uint8_t {
    SEC_GENERAL   = 0,
    SEC_OVERLAY   = 1,
    SEC_FORMAT    = 2,
    SEC_WINDOW    = 3,
    SEC_RECORDER  = 4,
    SEC_LAYOUT    = 5,
    SEC_DASHBOARD = 6,
    SEC_COUNT     = 7
};

constexpr const char* kIniSectionNames[SEC_COUNT] = {
    "General", "Overlay", "Format", "Window", "Recorder", "Layout", "Dashboard"
};

enum FieldType : uint8_t {
    FT_BOOL    = 0, // bool (0 or 1)
    FT_U8      = 1, // uint8_t / enum8 clamped [minV..maxV]
    FT_U16     = 2, // uint16_t clamped [minV..maxV]
    FT_U16_OPT = 3, // uint16_t: <= 0 -> 0, else clamped [minV..maxV]
    FT_I32     = 4, // int32_t clamped [minV..maxV] (or unclamped if minV > maxV)
    FT_RGB24   = 5  // uint32_t & 0xFFFFFFu
};

struct SettingSpec {
    uint8_t     sec;
    uint8_t     type;
    uint16_t    offset;
    const char* key;
    int32_t     defVal;
    int32_t     minVal;
    int32_t     maxVal;
};

#define SPEC_ITEM(sec, type, field, key, defV, minV, maxV) \
    { sec, type, static_cast<uint16_t>(offsetof(AppSettings, field)), key, defV, minV, maxV }

constexpr SettingSpec kSettingSpecs[] = {
    // [General]
    SPEC_ITEM(SEC_GENERAL, FT_BOOL,  isDarkTheme,      "DarkTheme",        0, 0, 1),
    SPEC_ITEM(SEC_GENERAL, FT_U8,    accentPreset,     "AccentPreset",     0, 0, 7),
    SPEC_ITEM(SEC_GENERAL, FT_RGB24, customAccentRgb,  "CustomAccentRgb",  0x2563EB, 0, 0),
    SPEC_ITEM(SEC_GENERAL, FT_U8,    language,         "Language",         0, 0, 4),
    SPEC_ITEM(SEC_GENERAL, FT_BOOL,  closeToTray,      "CloseToTray",      1, 0, 1),
    SPEC_ITEM(SEC_GENERAL, FT_BOOL,  autoCheckUpdates, "AutoCheckUpdates", 1, 0, 1),
    SPEC_ITEM(SEC_GENERAL, FT_BOOL,  mainAlwaysOnTop,  "AlwaysOnTop",      0, 0, 1),
    SPEC_ITEM(SEC_GENERAL, FT_BOOL,  flatProcessView,  "FlatProcessView",  0, 0, 1),
    SPEC_ITEM(SEC_GENERAL, FT_BOOL,  compactTableRows, "CompactRows",      0, 0, 1),
    SPEC_ITEM(SEC_GENERAL, FT_U8,    extraColumn,      "ExtraColumn",      0, 0, 2),

    // [Overlay]
    SPEC_ITEM(SEC_OVERLAY, FT_U8,    overlayStyle,            "Style",            0,   0,  3),
    SPEC_ITEM(SEC_OVERLAY, FT_U8,    overlayLayout,           "Layout",           0,   0,  2),
    SPEC_ITEM(SEC_OVERLAY, FT_U8,    overlayColorScheme,      "ColorScheme",      0,   0,  3),
    SPEC_ITEM(SEC_OVERLAY, FT_U8,    overlayOpacity,          "Opacity",          72,  35, 100),
    SPEC_ITEM(SEC_OVERLAY, FT_U8,    overlayWidthScale,       "WidthScale",       100, 70, 140),
    SPEC_ITEM(SEC_OVERLAY, FT_U8,    overlayCornerRadius,     "CornerRadius",     8,   0,  14),
    SPEC_ITEM(SEC_OVERLAY, FT_U8,    overlayFontScale,        "FontScale",        100, 85, 120),
    SPEC_ITEM(SEC_OVERLAY, FT_BOOL,  overlayShowBorder,       "ShowBorder",       1,   0,  1),
    SPEC_ITEM(SEC_OVERLAY, FT_BOOL,  overlayUseCustomBg,      "UseCustomBg",      0,   0,  1),
    SPEC_ITEM(SEC_OVERLAY, FT_RGB24, overlayCustomBgRgb,      "CustomBgRgb",      0x161B26, 0, 0),
    SPEC_ITEM(SEC_OVERLAY, FT_BOOL,  overlayAutoHideHeader,   "AutoHideHeader",   0,   0,  1),
    SPEC_ITEM(SEC_OVERLAY, FT_BOOL,  overlayHideOnFullscreen, "HideOnFullscreen", 1,   0,  1),
    SPEC_ITEM(SEC_OVERLAY, FT_BOOL,  overlayWasOpen,          "WasOpen",          0,   0,  1),
    SPEC_ITEM(SEC_OVERLAY, FT_BOOL,  ovShowCpu,               "ShowCpu",          1,   0,  1),
    SPEC_ITEM(SEC_OVERLAY, FT_BOOL,  ovShowMem,               "ShowMem",          1,   0,  1),
    SPEC_ITEM(SEC_OVERLAY, FT_BOOL,  ovShowNet,               "ShowNet",          1,   0,  1),
    SPEC_ITEM(SEC_OVERLAY, FT_BOOL,  ovShowDisk,              "ShowDisk",         0,   0,  1),
    SPEC_ITEM(SEC_OVERLAY, FT_BOOL,  ovShowGpu,               "ShowGpu",          0,   0,  1),
    SPEC_ITEM(SEC_OVERLAY, FT_BOOL,  ovShowPinned,            "ShowPinned",       1,   0,  1),

    // [Format]
    SPEC_ITEM(SEC_FORMAT, FT_U8,   netUnitMode,    "NetUnit",      0, 0, 2),
    SPEC_ITEM(SEC_FORMAT, FT_U8,   memDisplayMode, "MemMode",      0, 0, 2),
    SPEC_ITEM(SEC_FORMAT, FT_BOOL, showDecimals,   "ShowDecimals", 1, 0, 1),

    // [Window]
    SPEC_ITEM(SEC_WINDOW, FT_U8,   defaultSortCol,  "SortCol",  3, 0, 7),
    SPEC_ITEM(SEC_WINDOW, FT_BOOL, defaultSortDesc, "SortDesc", 1, 0, 1),

    // [Recorder]
    SPEC_ITEM(SEC_RECORDER, FT_BOOL, recordAutoExport,      "AutoExport",      1, 0, 1),
    SPEC_ITEM(SEC_RECORDER, FT_BOOL, recordShowSysBaseline, "ShowSysBaseline", 0, 0, 1),

    // [Layout]
    SPEC_ITEM(SEC_LAYOUT, FT_U16,     procColWatchW, "ProcWatchW", 44,  36,  84),
    SPEC_ITEM(SEC_LAYOUT, FT_U16,     procColPidW,   "ProcPidW",   74,  52,  4096),
    SPEC_ITEM(SEC_LAYOUT, FT_U16,     procColCpuW,   "ProcCpuW",   92,  64,  4096),
    SPEC_ITEM(SEC_LAYOUT, FT_U16,     procColMemW,   "ProcMemW",   130, 86,  4096),
    SPEC_ITEM(SEC_LAYOUT, FT_U16,     procColDiskW,  "ProcDiskW",  102, 72,  4096),
    SPEC_ITEM(SEC_LAYOUT, FT_U16_OPT, procColExtraW, "ProcExtraW", 0,   60,  4096),
    SPEC_ITEM(SEC_LAYOUT, FT_U16,     svcColNameW,   "SvcNameW",   220, 100, 4096),
    SPEC_ITEM(SEC_LAYOUT, FT_U16,     svcColPidW,    "SvcPidW",    76,  52,  4096),
    SPEC_ITEM(SEC_LAYOUT, FT_U16,     svcColStatusW, "SvcStatusW", 108, 76,  4096),
    SPEC_ITEM(SEC_LAYOUT, FT_U16,     stColNameW,    "StNameW",    220, 100, 4096),
    SPEC_ITEM(SEC_LAYOUT, FT_U16,     stColScopeW,   "StScopeW",   90,  64,  4096),
    SPEC_ITEM(SEC_LAYOUT, FT_U16,     stColStatusW,  "StStatusW",  102, 74,  4096),
    SPEC_ITEM(SEC_LAYOUT, FT_U16,     netColNameW,   "NetNameW",   186, 100, 4096),
    SPEC_ITEM(SEC_LAYOUT, FT_U16,     netColPidW,    "NetPidW",    72,  52,  4096),
    SPEC_ITEM(SEC_LAYOUT, FT_U16,     netColProtoW,  "NetProtoW",  76,  56,  4096),
    SPEC_ITEM(SEC_LAYOUT, FT_U16,     netColLocalW,  "NetLocalW",  196, 110, 4096),
    SPEC_ITEM(SEC_LAYOUT, FT_U16,     netColStateW,  "NetStateW",  114, 80,  4096),
    SPEC_ITEM(SEC_LAYOUT, FT_U16_OPT, recColCpuW,    "RecCpuW",    0,   84,  4096),
    SPEC_ITEM(SEC_LAYOUT, FT_U16_OPT, recColMemW,    "RecMemW",    0,   100, 4096),
    SPEC_ITEM(SEC_LAYOUT, FT_U16_OPT, recColDeltaW,  "RecDeltaW",  0,   72,  4096),
    SPEC_ITEM(SEC_LAYOUT, FT_U16_OPT, recColDiskW,   "RecDiskW",   0,   96,  4096),
    SPEC_ITEM(SEC_LAYOUT, FT_U16_OPT, recColPthW,    "RecPthW",    0,   88,  4096),
};

#undef SPEC_ITEM

bool AsciiEqNoCase(std::string_view a, const char* b) noexcept {
    size_t i = 0;
    for (; i < a.size() && b[i] != '\0'; ++i) {
        unsigned char ca = static_cast<unsigned char>(a[i]);
        unsigned char cb = static_cast<unsigned char>(b[i]);
        if (ca >= 'A' && ca <= 'Z') ca |= 0x20;
        if (cb >= 'A' && cb <= 'Z') cb |= 0x20;
        if (ca != cb) return false;
    }
    return i == a.size() && b[i] == '\0';
}

struct ParsedIniEntry {
    uint8_t          sec;
    std::string_view key;
    int32_t          val;
};

} // namespace

std::wstring GetSettingsIniPath(bool ensureDir) {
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
    dir += L"\\settings.ini";
    return dir;
}

void LoadAppSettings(AppSettings& s) {
    const std::wstring path = GetSettingsIniPath(false);
    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        return;
    }

    uint8_t rawBuf[8192];
    DWORD bytesRead = 0;
    const BOOL ok = ReadFile(hFile, rawBuf, sizeof(rawBuf) - 2, &bytesRead, nullptr);
    CloseHandle(hFile);
    if (!ok || bytesRead == 0) return;

    // Normalize UTF-16LE (with or without BOM) or UTF-8 BOM into plain ASCII in-place
    char asciiBuf[8192];
    size_t asciiLen = 0;
    if ((bytesRead >= 2 && rawBuf[0] == 0xFF && rawBuf[1] == 0xFE) ||
        (bytesRead >= 4 && rawBuf[1] == 0 && rawBuf[3] == 0)) {
        size_t start = (rawBuf[0] == 0xFF && rawBuf[1] == 0xFE) ? 2 : 0;
        for (size_t i = start; i + 1 < bytesRead; i += 2) {
            uint16_t wc = static_cast<uint16_t>(rawBuf[i] | (static_cast<uint16_t>(rawBuf[i + 1]) << 8));
            asciiBuf[asciiLen++] = (wc < 0x80) ? static_cast<char>(wc) : '?';
        }
    } else {
        size_t start = (bytesRead >= 3 && rawBuf[0] == 0xEF && rawBuf[1] == 0xBB && rawBuf[2] == 0xBF) ? 3 : 0;
        asciiLen = bytesRead - start;
        std::memcpy(asciiBuf, rawBuf + start, asciiLen);
    }

    ParsedIniEntry entries[128];
    size_t entryCount = 0;
    uint8_t curSec = 0xFF;

    size_t pos = 0;
    while (pos < asciiLen && entryCount < std::size(entries)) {
        size_t eol = pos;
        while (eol < asciiLen && asciiBuf[eol] != '\r' && asciiBuf[eol] != '\n') ++eol;
        std::string_view line(asciiBuf + pos, eol - pos);
        pos = eol;
        while (pos < asciiLen && (asciiBuf[pos] == '\r' || asciiBuf[pos] == '\n')) ++pos;

        while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) line.remove_prefix(1);
        while (!line.empty() && (line.back() == ' ' || line.back() == '\t')) line.remove_suffix(1);
        if (line.empty() || line.front() == ';' || line.front() == '#') continue;

        if (line.front() == '[' && line.back() == ']') {
            std::string_view secName = line.substr(1, line.size() - 2);
            curSec = 0xFF;
            for (uint8_t si = 0; si < SEC_COUNT; ++si) {
                if (AsciiEqNoCase(secName, kIniSectionNames[si])) {
                    curSec = si;
                    break;
                }
            }
            continue;
        }
        if (curSec == 0xFF) continue;

        size_t eq = line.find('=');
        if (eq == std::string_view::npos || eq == 0) continue;
        std::string_view key = line.substr(0, eq);
        std::string_view valSv = line.substr(eq + 1);
        while (!key.empty() && (key.back() == ' ' || key.back() == '\t')) key.remove_suffix(1);
        while (!valSv.empty() && (valSv.front() == ' ' || valSv.front() == '\t')) valSv.remove_prefix(1);
        if (key.empty() || valSv.empty()) continue;

        char numTmp[32]{};
        size_t nCopy = std::min<size_t>(valSv.size(), sizeof(numTmp) - 1);
        std::memcpy(numTmp, valSv.data(), nCopy);
        char* endPtr = nullptr;
        long parsed = std::strtol(numTmp, &endPtr, 10);
        if (endPtr != numTmp) {
            entries[entryCount++] = { curSec, key, static_cast<int32_t>(parsed) };
        }
    }

    auto getInt = [&](uint8_t sec, const char* key, int32_t defVal) noexcept -> int32_t {
        int32_t res = defVal;
        for (size_t i = 0; i < entryCount; ++i) {
            if (entries[i].sec == sec && AsciiEqNoCase(entries[i].key, key)) {
                res = entries[i].val;
            }
        }
        return res;
    };

    auto* base = reinterpret_cast<uint8_t*>(&s);
    for (const auto& sp : kSettingSpecs) {
        int32_t v = getInt(sp.sec, sp.key, sp.defVal);
        void* dst = base + sp.offset;
        switch (sp.type) {
        case FT_BOOL:
            *static_cast<bool*>(dst) = (v != 0);
            break;
        case FT_U8:
            *static_cast<uint8_t*>(dst) = static_cast<uint8_t>(std::clamp(v, sp.minVal, sp.maxVal));
            break;
        case FT_U16:
            *static_cast<uint16_t*>(dst) = static_cast<uint16_t>(std::clamp(v, sp.minVal, sp.maxVal));
            break;
        case FT_U16_OPT:
            *static_cast<uint16_t*>(dst) = (v <= 0) ? 0u : static_cast<uint16_t>(std::clamp(v, sp.minVal, sp.maxVal));
            break;
        case FT_I32:
            *static_cast<int32_t*>(dst) = (sp.minVal <= sp.maxVal) ? std::clamp(v, sp.minVal, sp.maxVal) : v;
            break;
        case FT_RGB24:
            *static_cast<uint32_t*>(dst) = static_cast<uint32_t>(v) & 0xFFFFFFu;
            break;
        }
    }

    // Special validation fields
    int32_t rawPreset = getInt(SEC_GENERAL, "ThemePreset", -1);
    if (rawPreset >= 0 && rawPreset <= 5) {
        s.themePreset = static_cast<AppThemePreset>(rawPreset);
    } else {
        s.themePreset = s.isDarkTheme ? AppThemePreset::ObsidianDark : AppThemePreset::PorcelainLight;
    }
    s.isDarkTheme = (static_cast<uint8_t>(s.themePreset) >= 3);

    int32_t rate = getInt(SEC_GENERAL, "RefreshMs", 1000);
    s.refreshIntervalMs = (rate == 0 || rate == 500 || rate == 1000 || rate == 2000)
        ? static_cast<uint32_t>(rate) : 1000u;

    s.overlayPosX = getInt(SEC_OVERLAY, "PosX", INT32_MIN);
    s.overlayPosY = getInt(SEC_OVERLAY, "PosY", INT32_MIN);

    s.mainWinX = getInt(SEC_WINDOW, "PosX", INT32_MIN);
    s.mainWinY = getInt(SEC_WINDOW, "PosY", INT32_MIN);
    s.mainWinW = std::clamp(getInt(SEC_WINDOW, "Width", 0), 0, 7680);
    s.mainWinH = std::clamp(getInt(SEC_WINDOW, "Height", 0), 0, 4320);

    int32_t rInt = getInt(SEC_RECORDER, "IntervalMs", 1000);
    s.recordIntervalMs = (rInt == 500 || rInt == 1000 || rInt == 2000 || rInt == 5000)
        ? static_cast<uint32_t>(rInt) : 1000u;
    int32_t rDur = getInt(SEC_RECORDER, "DurationSec", 0);
    s.recordDurationSec = (rDur == 0 || rDur == 60 || rDur == 300 || rDur == 900 || rDur == 1800 || rDur == 3600)
        ? static_cast<uint32_t>(rDur) : 0u;

    int32_t sbW = getInt(SEC_LAYOUT, "SidebarW", 150);
    s.sidebarWidthDip = (sbW <= 85) ? 56u : static_cast<uint16_t>(std::clamp(sbW, 142, 240));

    std::array<MetricKind, 4> loaded{};
    bool seen[5]{};
    bool valid = true;
    const char* slotKeys[4] = { "Slot0", "Slot1", "Slot2", "Slot3" };
    for (int i = 0; i < 4; ++i) {
        int32_t v = getInt(SEC_DASHBOARD, slotKeys[i], i);
        if (v < 0 || v > 4 || seen[v]) { valid = false; break; }
        seen[v] = true;
        loaded[i] = static_cast<MetricKind>(v);
    }
    if (valid) s.dashboardMetrics = loaded;
}

void SaveAppSettings(const AppSettings& s) {
    const std::wstring path = GetSettingsIniPath(true);

    char out[3072];
    size_t len = 0;
    auto appendLine = [&](const char* fmt, auto... args) {
        if (len + 96 >= sizeof(out)) return;
        int n = std::snprintf(out + len, sizeof(out) - len, fmt, args...);
        if (n > 0) len += static_cast<size_t>(n);
    };

    const auto* base = reinterpret_cast<const uint8_t*>(&s);
    auto emitSectionSpecs = [&](uint8_t sec) {
        for (const auto& sp : kSettingSpecs) {
            if (sp.sec != sec) continue;
            const void* src = base + sp.offset;
            int val = 0;
            switch (sp.type) {
            case FT_BOOL:    val = *static_cast<const bool*>(src) ? 1 : 0; break;
            case FT_U8:      val = static_cast<int>(*static_cast<const uint8_t*>(src)); break;
            case FT_U16:
            case FT_U16_OPT: val = static_cast<int>(*static_cast<const uint16_t*>(src)); break;
            case FT_I32:     val = static_cast<int>(*static_cast<const int32_t*>(src)); break;
            case FT_RGB24:   val = static_cast<int>(*static_cast<const uint32_t*>(src) & 0xFFFFFFu); break;
            }
            if (sp.sec == SEC_GENERAL && AsciiEqNoCase(sp.key, "DarkTheme")) {
                val = (static_cast<uint8_t>(s.themePreset) >= 3) ? 1 : 0;
            }
            appendLine("%s=%d\r\n", sp.key, val);
        }
    };

    appendLine("[General]\r\nThemePreset=%d\r\nRefreshMs=%d\r\n",
               static_cast<int>(s.themePreset), static_cast<int>(s.refreshIntervalMs));
    emitSectionSpecs(SEC_GENERAL);

    appendLine("\r\n[Overlay]\r\n");
    emitSectionSpecs(SEC_OVERLAY);
    if (s.overlayPosX != INT32_MIN && s.overlayPosY != INT32_MIN) {
        appendLine("PosX=%d\r\nPosY=%d\r\n", s.overlayPosX, s.overlayPosY);
    }

    appendLine("\r\n[Format]\r\n");
    emitSectionSpecs(SEC_FORMAT);

    appendLine("\r\n[Window]\r\n");
    if (s.mainWinX != INT32_MIN && s.mainWinY != INT32_MIN && s.mainWinW >= 400 && s.mainWinH >= 300) {
        appendLine("PosX=%d\r\nPosY=%d\r\nWidth=%d\r\nHeight=%d\r\n",
                   s.mainWinX, s.mainWinY, s.mainWinW, s.mainWinH);
    }
    emitSectionSpecs(SEC_WINDOW);

    appendLine("\r\n[Recorder]\r\nIntervalMs=%d\r\nDurationSec=%d\r\n",
               static_cast<int>(s.recordIntervalMs), static_cast<int>(s.recordDurationSec));
    emitSectionSpecs(SEC_RECORDER);

    appendLine("\r\n[Layout]\r\nSidebarW=%d\r\n", static_cast<int>(s.sidebarWidthDip));
    emitSectionSpecs(SEC_LAYOUT);

    appendLine("\r\n[Dashboard]\r\nSlot0=%d\r\nSlot1=%d\r\nSlot2=%d\r\nSlot3=%d\r\n",
               static_cast<int>(s.dashboardMetrics[0]),
               static_cast<int>(s.dashboardMetrics[1]),
               static_cast<int>(s.dashboardMetrics[2]),
               static_cast<int>(s.dashboardMetrics[3]));

    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(hFile, out, static_cast<DWORD>(len), &written, nullptr);
        CloseHandle(hFile);
    }
}

std::wstring BuildAutostartCommandLine() {
    wchar_t exeBuf[MAX_PATH]{};
    DWORD len = GetModuleFileNameW(nullptr, exeBuf, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return {};
    std::wstring cmd;
    cmd.reserve(len + 15);
    cmd.push_back(L'"');
    cmd.append(exeBuf, len);
    cmd.append(L"\" --autostart");
    return cmd;
}

bool IsLaunchAtStartupEnabled() noexcept {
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

bool SetLaunchAtStartup(bool enable) noexcept {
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

void SyncLaunchAtStartupPathIfEnabled() noexcept {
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
        std::wstring_view current(buf, wcsnlen(buf, cb / sizeof(wchar_t)));
        if (!EqualsIgnoreCase(current, expected)) {
            const DWORD bytes = static_cast<DWORD>((expected.size() + 1) * sizeof(wchar_t));
            RegSetValueExW(hRun, kStartupValueName, 0, REG_SZ,
                           reinterpret_cast<const BYTE*>(expected.c_str()), bytes);
        }
    }
    RegCloseKey(hRun);
}

ThemePalette ThemePalette::Dark() noexcept {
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

ThemePalette ThemePalette::Light() noexcept {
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

ThemePalette ThemePalette::FromPreset(AppThemePreset preset, AccentColorPreset accent, uint32_t customRgb) noexcept {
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

std::wstring ToLowerW(std::wstring_view sv) {
    std::wstring out(sv.size(), L'\0');
    for (size_t i = 0; i < sv.size(); ++i) {
        out[i] = FastLowerW(sv[i]);
    }
    return out;
}

bool EqualsIgnoreCase(std::wstring_view a, std::wstring_view b) noexcept {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i] != b[i] && FastLowerW(a[i]) != FastLowerW(b[i])) return false;
    }
    return true;
}

bool ContainsIgnoreCase(std::wstring_view haystack, std::wstring_view needle) noexcept {
    if (needle.empty()) return true;
    if (haystack.size() < needle.size()) return false;
    const wchar_t n0 = FastLowerW(needle[0]);
    const size_t limit = haystack.size() - needle.size();
    for (size_t i = 0; i <= limit; ++i) {
        if (FastLowerW(haystack[i]) != n0) continue;
        bool match = true;
        for (size_t j = 1; j < needle.size(); ++j) {
            if (haystack[i + j] != needle[j] &&
                FastLowerW(haystack[i + j]) != FastLowerW(needle[j])) {
                match = false;
                break;
            }
        }
        if (match) return true;
    }
    return false;
}

std::wstring ExtractFileName(std::wstring_view path) {
    size_t pos = path.find_last_of(L"\\/");
    if (pos == std::wstring_view::npos) return std::wstring(path);
    return std::wstring(path.substr(pos + 1));
}

size_t FormatBytesMemoryBuf(uint64_t bytes, wchar_t* buf, size_t cap) noexcept {
    if (!buf || cap == 0) return 0;
    const double mb = static_cast<double>(bytes) * (1.0 / (1024.0 * 1024.0));
    int n = 0;
    if (mb >= 1024.0) {
        n = std::swprintf(buf, cap, L"%.2f GB", mb * (1.0 / 1024.0));
    } else if (mb >= 0.1) {
        n = std::swprintf(buf, cap, L"%.1f MB", mb);
    } else {
        n = std::swprintf(buf, cap, L"%llu KB", static_cast<unsigned long long>(bytes >> 10));
    }
    return (n > 0) ? static_cast<size_t>(n) : 0;
}

size_t FormatBytesRateBuf(double bytesPerSec, wchar_t* buf, size_t cap) noexcept {
    if (!buf || cap == 0) return 0;
    if (bytesPerSec < 512.0) {
        wcsncpy_s(buf, cap, L"0 KB/s", _TRUNCATE);
        return std::wcslen(buf);
    }
    const double kb = bytesPerSec * (1.0 / 1024.0);
    int n = 0;
    if (kb < 1000.0) {
        n = std::swprintf(buf, cap, (kb >= 100.0) ? L"%.0f KB/s" : L"%.1f KB/s", kb);
    } else {
        const double mb = kb * (1.0 / 1024.0);
        if (mb < 1000.0) {
            n = std::swprintf(buf, cap, L"%.2f MB/s", mb);
        } else {
            n = std::swprintf(buf, cap, L"%.2f GB/s", mb * (1.0 / 1024.0));
        }
    }
    return (n > 0) ? static_cast<size_t>(n) : 0;
}

size_t FormatCompactRateBuf(double bytesPerSec, NetUnitMode mode, wchar_t* buf, size_t cap) noexcept {
    if (!buf || cap == 0) return 0;
    int n = 0;
    if (mode == NetUnitMode::MbpsBits) {
        const double bps = bytesPerSec * 8.0;
        if (bps < 1000.0) {
            wcsncpy_s(buf, cap, L"0 Kbps", _TRUNCATE);
            return std::wcslen(buf);
        }
        const double kbps = bps * 0.001;
        if (kbps < 1000.0) {
            n = std::swprintf(buf, cap, (kbps >= 100.0) ? L"%.0f Kbps" : L"%.1f Kbps", kbps);
        } else {
            const double mbps = kbps * 0.001;
            n = std::swprintf(buf, cap, (mbps >= 100.0) ? L"%.1f Mbps" : L"%.2f Mbps", mbps);
        }
        return (n > 0) ? static_cast<size_t>(n) : 0;
    }
    if (mode == NetUnitMode::FixedKB) {
        const double kb = bytesPerSec * (1.0 / 1024.0);
        if (kb < 0.1) {
            wcsncpy_s(buf, cap, L"0 KB/s", _TRUNCATE);
            return std::wcslen(buf);
        }
        n = std::swprintf(buf, cap, (kb >= 100.0) ? L"%.0f KB/s" : L"%.1f KB/s", kb);
        return (n > 0) ? static_cast<size_t>(n) : 0;
    }

    if (bytesPerSec < 100.0) {
        wcsncpy_s(buf, cap, L"0 B/s", _TRUNCATE);
        return std::wcslen(buf);
    }
    if (bytesPerSec < 1024.0) {
        n = std::swprintf(buf, cap, L"%.0f B/s", bytesPerSec);
        return (n > 0) ? static_cast<size_t>(n) : 0;
    }
    const double kb = bytesPerSec * (1.0 / 1024.0);
    if (kb < 1000.0) {
        n = std::swprintf(buf, cap, (kb >= 100.0) ? L"%.0f KB/s" : L"%.1f KB/s", kb);
        return (n > 0) ? static_cast<size_t>(n) : 0;
    }
    const double mb = kb * (1.0 / 1024.0);
    n = std::swprintf(buf, cap, (mb >= 100.0) ? L"%.1f MB/s" : L"%.2f MB/s", mb);
    return (n > 0) ? static_cast<size_t>(n) : 0;
}

size_t FormatPercentBuf(double pct, bool decimals, wchar_t* buf, size_t cap) noexcept {
    if (!buf || cap == 0) return 0;
    if (!decimals) {
        int n = std::swprintf(buf, cap, L"%.0f%%", std::max(0.0, pct));
        return (n > 0) ? static_cast<size_t>(n) : 0;
    }
    if (pct < 0.05) {
        wcsncpy_s(buf, cap, L"0.0%", _TRUNCATE);
        return std::wcslen(buf);
    }
    int n = std::swprintf(buf, cap, L"%.1f%%", pct);
    return (n > 0) ? static_cast<size_t>(n) : 0;
}

size_t FormatMemoryMetricBuf(double pct, uint64_t usedBytes, MemDisplayMode mode, bool decimals, wchar_t* buf, size_t cap) noexcept {
    if (!buf || cap == 0) return 0;
    const double usedGb = static_cast<double>(usedBytes) * (1.0 / (1024.0 * 1024.0 * 1024.0));
    int n = 0;
    if (mode == MemDisplayMode::UsedGB) {
        n = std::swprintf(buf, cap, L"%.1f GB", usedGb);
    } else if (mode == MemDisplayMode::Both) {
        n = std::swprintf(buf, cap, L"%.0f%% · %.1fG", pct, usedGb);
    } else {
        n = std::swprintf(buf, cap, decimals ? L"%.1f%%" : L"%.0f%%", pct);
    }
    return (n > 0) ? static_cast<size_t>(n) : 0;
}

std::wstring FormatBytesMemory(uint64_t bytes) {
    wchar_t buf[48];
    return std::wstring(buf, FormatBytesMemoryBuf(bytes, buf, std::size(buf)));
}

std::wstring FormatBytesRate(double bytesPerSec) {
    wchar_t buf[48];
    return std::wstring(buf, FormatBytesRateBuf(bytesPerSec, buf, std::size(buf)));
}

std::wstring FormatCompactRate(double bytesPerSec, NetUnitMode mode) {
    wchar_t buf[48];
    return std::wstring(buf, FormatCompactRateBuf(bytesPerSec, mode, buf, std::size(buf)));
}

std::wstring FormatPercent(double pct, bool decimals) {
    wchar_t buf[32];
    return std::wstring(buf, FormatPercentBuf(pct, decimals, buf, std::size(buf)));
}

std::wstring FormatMemoryMetric(double pct, uint64_t usedBytes, MemDisplayMode mode, bool decimals) {
    wchar_t buf[48];
    return std::wstring(buf, FormatMemoryMetricBuf(pct, usedBytes, mode, decimals, buf, std::size(buf)));
}
