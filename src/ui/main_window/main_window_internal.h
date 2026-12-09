#pragma once

#include "ui/main_window/main_window.h"
#include "ui/ui_drawing.h"
#include "core/i18n.h"
#include "core/version.h"
#include "resources/resource.h"
#include <cmath>

namespace MwInternal {


constexpr wchar_t kMainClassName[] = L"WinMonitor_MainWnd";
constexpr UINT_PTR kTimerRefresh    = 1;
constexpr UINT_PTR kTimerCaret      = 2;
constexpr UINT_PTR kTimerAutoUpdate = 3;
constexpr UINT_PTR kTimerTooltip    = 4;
constexpr UINT     kWmTrayIcon      = WM_APP + 10;
constexpr UINT     kWmUpdateNotify  = WM_APP + 20;
constexpr UINT     kWmUpdateExit    = WM_APP + 21;
constexpr int      kHotkeyOverlay  = 0x7001;
constexpr int      kHotkeyUnlock   = 0x7002;

// Registered message broadcast by Explorer whenever the taskbar is (re)created.
inline UINT TaskbarCreatedMessage() {
    static const UINT msg = RegisterWindowMessageW(L"TaskbarCreated");
    return msg;
}

constexpr float kGroupRowH = 36.0f;
constexpr float kChildRowH = 29.0f;
constexpr float kSecRowH   = 34.0f;

enum MenuCmd : UINT {
    CMD_TOGGLE_WATCH = 1001,
    CMD_OPEN_OVERLAY,
    CMD_CLEAR_WATCH,
    CMD_TOGGLE_EXPAND,
    CMD_OPEN_LOCATION,
    CMD_FILE_PROPERTIES,
    CMD_COPY_INFO,
    CMD_RUN_NEW_TASK,
    CMD_PRIO_REALTIME,
    CMD_PRIO_HIGH,
    CMD_PRIO_ABOVE,
    CMD_PRIO_NORMAL,
    CMD_PRIO_BELOW,
    CMD_PRIO_IDLE,
    CMD_ECO_ENABLE,
    CMD_ECO_DISABLE,
    CMD_SUSPEND_PROC,
    CMD_RESUME_PROC,
    CMD_KILL_SINGLE,
    CMD_KILL_GROUP_TREE,

    CMD_SVC_START = 1501,
    CMD_SVC_STOP,
    CMD_SVC_RESTART,
    CMD_SVC_COPY,
    CMD_SVC_REFRESH,

    CMD_ST_TOGGLE = 1601,
    CMD_ST_OPEN_LOC,
    CMD_ST_COPY,
    CMD_ST_REFRESH,

    CMD_TRAY_SHOW_MAIN = 2001,
    CMD_TRAY_TOGGLE_OVERLAY,
    CMD_TRAY_UNLOCK_OVERLAY,
    CMD_TRAY_LOCK_OVERLAY,
    CMD_TRAY_STYLE_DARK_GLASS,
    CMD_TRAY_STYLE_ULTRA_CLEAR,
    CMD_TRAY_STYLE_FOLLOW_THEME,
    CMD_TRAY_STYLE_LIGHT_GLASS,
    CMD_TRAY_LAYOUT_STANDARD,
    CMD_TRAY_LAYOUT_COMPACT_BAR,
    CMD_TRAY_LAYOUT_MINI_CARD,
    CMD_TRAY_SETTINGS,
    CMD_TRAY_EXIT
};

enum SettingsCtrlId : int {
    SET_OV_STYLE = 1,
    SET_OV_LAYOUT = 2,
    SET_OV_AUTOHIDE = 3,
    SET_OV_CLICKTHROUGH = 4,
    SET_OV_SHOW_CPU = 5,
    SET_OV_SHOW_MEM = 6,
    SET_OV_SHOW_NET = 7,
    SET_OV_SHOW_DISK = 8,
    SET_OV_SHOW_GPU = 21,
    SET_OV_SHOW_PINNED = 9,
    SET_DASH_METRIC = 22,
    SET_FMT_NET_UNIT = 10,
    SET_FMT_MEM_MODE = 11,
    SET_FMT_DECIMALS = 12,
    SET_GEN_THEME = 13,
    SET_GEN_LANGUAGE = 23,
    SET_GEN_CLOSE_TRAY = 14,
    SET_GEN_TOPMOST = 15,
    SET_GEN_FLAT_VIEW = 16,
    SET_GEN_EXTRA_COL = 17,
    SET_GEN_REFRESH = 20,
    SET_GEN_AUTO_UPDATE = 24,
    SET_ACT_RUN_TASK = 18,
    SET_ACT_CLEAR_PINS = 19,
    SET_ACT_UPDATE = 25,
    SET_ACT_OPEN_RELEASES = 26,
    SET_ACT_COPY_RELEASES = 27,
    SET_OV_HIDE_FULLSCREEN = 28
};

inline bool HitRect(const D2D1_RECT_F& r, float x, float y) noexcept {
    return r.right > r.left && x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}


inline void ComputeBoundedRtSpec(HWND hwnd, D2D1_SIZE_U& outSize, float& outDpiX, float& outDpiY) {
    RECT rc{};
    GetClientRect(hwnd, &rc);
    uint32_t w = static_cast<uint32_t>(std::max<LONG>(1, rc.right - rc.left));
    uint32_t h = static_cast<uint32_t>(std::max<LONG>(1, rc.bottom - rc.top));
    float dpi = static_cast<float>(GetDpiForWindow(hwnd));

    constexpr double kMaxBackbufferPixels = 2100000.0;
    double curPixels = static_cast<double>(w) * static_cast<double>(h);
    if (curPixels > kMaxBackbufferPixels) {
        double ratio = std::sqrt(kMaxBackbufferPixels / curPixels);
        w = std::max<uint32_t>(1, static_cast<uint32_t>(w * ratio));
        h = std::max<uint32_t>(1, static_cast<uint32_t>(h * ratio));
        dpi = static_cast<float>(dpi * ratio);
    }

    outSize = D2D1::SizeU(w, h);
    outDpiX = dpi;
    outDpiY = dpi;
}


inline bool IsSafeExistingFilePath(const std::wstring& path) noexcept {
    if (path.empty() || path.size() > 1024) return false;
    if (path.find(L'"') != std::wstring::npos || path.find(L'\r') != std::wstring::npos || path.find(L'\n') != std::wstring::npos) {
        return false;
    }
    DWORD attr = GetFileAttributesW(path.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES);
}


inline void CopyTextToClipboard(HWND hwnd, const wchar_t* text) {
    if (!text || !OpenClipboard(hwnd)) return;
    EmptyClipboard();
    size_t bytes = (std::wcslen(text) + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (hMem) {
        void* dst = GlobalLock(hMem);
        if (dst) {
            std::memcpy(dst, text, bytes);
            GlobalUnlock(hMem);
            SetClipboardData(CF_UNICODETEXT, hMem);
        }
    }
    CloseClipboard();
}


} // namespace MwInternal
