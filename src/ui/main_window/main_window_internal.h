#pragma once

#include "ui/main_window/main_window.h"
#include "ui/ui_drawing.h"
#include "ui/context_menu.h"
#include "core/i18n.h"
#include "core/version.h"
#include "resources/resource.h"
#include <cmath>

namespace MwInternal {

inline D2D1_COLOR_F AccentContrastFg(const D2D1_COLOR_F& bg) noexcept {
    float lum = 0.299f * bg.r + 0.587f * bg.g + 0.114f * bg.b;
    return (lum > 0.58f) ? ColorHex(0x111317) : ColorHex(0xFFFFFF);
}

constexpr wchar_t kMainClassName[] = L"WinMonitor_MainWnd";
constexpr UINT_PTR kTimerRefresh    = 1;
constexpr UINT_PTR kTimerCaret      = 2;
constexpr UINT_PTR kTimerAutoUpdate = 3;
constexpr UINT_PTR kTimerTooltip    = 4;
constexpr UINT_PTR kTimerTrayTip    = 5;
constexpr UINT_PTR kTimerTrayRetry  = 6;
constexpr UINT_PTR kTimerRestoreWarmup = 7;
constexpr UINT_PTR kTimerUiFeedback = 8;
constexpr UINT     kWmTrayIcon      = WM_APP + 10;
constexpr UINT     kWmUpdateNotify  = WM_APP + 20;
constexpr UINT     kWmUpdateExit    = WM_APP + 21;
constexpr UINT     kWmAsyncRestartDone = WM_APP + 22;
constexpr int      kHotkeyOverlay  = 0x7001;
constexpr int      kHotkeyUnlock   = 0x7002;

// Registered message broadcast by Explorer whenever the taskbar is (re)created.
inline UINT TaskbarCreatedMessage() {
    static const UINT msg = RegisterWindowMessageW(L"TaskbarCreated");
    return msg;
}

// Registered message sent by a second WinMonitor instance to restore the existing window cleanly.
inline UINT RestoreMainMessage() {
    static const UINT msg = RegisterWindowMessageW(L"WinMonitor_RestoreMain");
    return msg;
}

constexpr float kGroupRowH = 36.0f;
constexpr float kChildRowH = 29.0f;
constexpr float kSecRowH   = 34.0f;

enum MenuCmd : UINT {
    CMD_TOGGLE_WATCH = 1001,
    CMD_OPEN_OVERLAY,
    CMD_CLEAR_WATCH,
    CMD_TOGGLE_RECORD_TARGET,
    CMD_QUICK_RECORD_APP,
    CMD_TOGGLE_EXPAND,
    CMD_OPEN_LOCATION,
    CMD_FILE_PROPERTIES,
    CMD_COPY_INFO,
    CMD_COPY_NAME,
    CMD_COPY_PID,
    CMD_COPY_PATH,
    CMD_COPY_CMDLINE,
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
    CMD_RESTART_PROC,
    CMD_KILL_SINGLE,
    CMD_KILL_GROUP_TREE,
    CMD_INSPECT_MODULES,
    CMD_INSPECT_THREADS,
    CMD_INSPECT_HANDLES,
    CMD_INSPECT_NETWORK,

    CMD_NET_LOCATE_PROC = 1401,
    CMD_NET_INSPECT_PROC,
    CMD_NET_COPY_LOCAL,
    CMD_NET_COPY_REMOTE,
    CMD_NET_COPY_ROW,
    CMD_NET_OPEN_LOC,
    CMD_NET_KILL_PROC,
    CMD_NET_REFRESH,

    CMD_COL_THREADS = 1451,
    CMD_COL_HANDLES,
    CMD_COL_COMMIT,
    CMD_COL_RESET_WIDTHS,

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
    CMD_TRAY_STOP_RECORD,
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
    SET_OV_HIDE_FULLSCREEN = 28,
    SET_THEME_PRESET = 29,
    SET_ACCENT_PRESET = 30,
    SET_ACCENT_CUSTOM = 31,
    SET_GEN_COMPACT_ROWS = 32,
    SET_OV_COLOR_SCHEME = 33,
    SET_OV_SHOW_BORDER = 34,
    SET_OV_CUSTOM_BG_TOGGLE = 35,
    SET_OV_CUSTOM_BG_PICK = 36,
    SET_GEN_AUTOSTART = 37,
    SET_ACT_VIEW_NOTES = 38
};

inline bool HitRect(const D2D1_RECT_F& r, float x, float y) noexcept {
    return r.right > r.left && r.bottom > r.top && x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

inline D2D1_RECT_F IntersectRectF(const D2D1_RECT_F& a, const D2D1_RECT_F& b) noexcept {
    float l = std::max(a.left, b.left);
    float t = std::max(a.top, b.top);
    float r = std::min(a.right, b.right);
    float bt = std::min(a.bottom, b.bottom);
    if (r <= l || bt <= t) return D2D1::RectF(0, 0, 0, 0);
    return D2D1::RectF(l, t, r, bt);
}

inline bool PickColorDialog(HWND owner, uint32_t& inOutRgb) {
    struct LocalChooseColorW {
        DWORD    lStructSize;
        HWND     hwndOwner;
        HWND     hInstance;
        COLORREF rgbResult;
        COLORREF* lpCustColors;
        DWORD    Flags;
        LPARAM   lCustData;
        void*    lpfnHook;
        LPCWSTR  lpTemplateName;
    };
    using FnChooseColorW = BOOL(WINAPI*)(LocalChooseColorW*);
    HMODULE hDlg = LoadLibraryW(L"comdlg32.dll");
    if (!hDlg) return false;
    auto fn = reinterpret_cast<FnChooseColorW>(GetProcAddress(hDlg, "ChooseColorW"));
    if (!fn) {
        FreeLibrary(hDlg);
        return false;
    }

    static COLORREF custColors[16] = {
        RGB(0x25, 0x63, 0xEB), RGB(0x05, 0x96, 0x69), RGB(0x7C, 0x3A, 0xED), RGB(0xD9, 0x77, 0x06),
        RGB(0xE1, 0x1D, 0x48), RGB(0x08, 0x91, 0xB2), RGB(0x16, 0x1B, 0x26), RGB(0x1F, 0x23, 0x29),
        RGB(0x60, 0xA5, 0xFA), RGB(0x34, 0xD3, 0x99), RGB(0xA7, 0x8B, 0xFA), RGB(0xFB, 0xBF, 0x24),
        RGB(0xFB, 0x71, 0x85), RGB(0x22, 0xD3, 0xEE), RGB(0x0F, 0x17, 0x2A), RGB(0xF4, 0xEF, 0xE6)
    };

    LocalChooseColorW cc{};
    cc.lStructSize  = sizeof(cc);
    cc.hwndOwner    = owner;
    cc.rgbResult    = RGB((inOutRgb >> 16) & 0xFF, (inOutRgb >> 8) & 0xFF, inOutRgb & 0xFF);
    cc.lpCustColors = custColors;
    cc.Flags        = 0x00000001u | 0x00000002u; // CC_RGBINIT | CC_FULLOPEN
    bool ok = (fn(&cc) != FALSE);
    if (ok) {
        inOutRgb = (static_cast<uint32_t>(GetRValue(cc.rgbResult)) << 16) |
                   (static_cast<uint32_t>(GetGValue(cc.rgbResult)) << 8)  |
                    static_cast<uint32_t>(GetBValue(cc.rgbResult));
    }
    FreeLibrary(hDlg);
    return ok;
}

inline bool PickSaveFileDialog(
    HWND owner,
    const wchar_t* filterDoubleNull,
    const wchar_t* defExt,
    const std::wstring& initialDir,
    std::wstring& inOutPath) {
    struct LocalOpenFileNameW {
        DWORD         lStructSize;
        HWND          hwndOwner;
        HINSTANCE     hInstance;
        LPCWSTR       lpstrFilter;
        LPWSTR        lpstrCustomFilter;
        DWORD         nMaxCustFilter;
        DWORD         nFilterIndex;
        LPWSTR        lpstrFile;
        DWORD         nMaxFile;
        LPWSTR        lpstrFileTitle;
        DWORD         nMaxFileTitle;
        LPCWSTR       lpstrInitialDir;
        LPCWSTR       lpstrTitle;
        DWORD         Flags;
        WORD          nFileOffset;
        WORD          nFileExtension;
        LPCWSTR       lpstrDefExt;
        LPARAM        lCustData;
        void*         lpfnHook;
        LPCWSTR       lpTemplateName;
        void*         pvReserved;
        DWORD         dwReserved;
        DWORD         FlagsEx;
    };
    using FnGetSaveFileNameW = BOOL(WINAPI*)(LocalOpenFileNameW*);
    HMODULE hDlg = LoadLibraryW(L"comdlg32.dll");
    if (!hDlg) return false;
    auto fn = reinterpret_cast<FnGetSaveFileNameW>(GetProcAddress(hDlg, "GetSaveFileNameW"));
    if (!fn) {
        FreeLibrary(hDlg);
        return false;
    }

    wchar_t fileBuf[MAX_PATH * 2]{};
    wcsncpy_s(fileBuf, inOutPath.c_str(), _TRUNCATE);

    LocalOpenFileNameW ofn{};
    ofn.lStructSize     = sizeof(ofn);
    ofn.hwndOwner       = owner;
    ofn.lpstrFilter     = filterDoubleNull;
    ofn.nFilterIndex    = 1;
    ofn.lpstrFile       = fileBuf;
    ofn.nMaxFile        = static_cast<DWORD>(std::size(fileBuf));
    ofn.lpstrInitialDir = initialDir.empty() ? nullptr : initialDir.c_str();
    ofn.lpstrDefExt     = defExt;
    ofn.Flags           = 0x00000002u | 0x00000800u | 0x00000008u; // OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR

    bool ok = (fn(&ofn) != FALSE);
    if (ok) {
        inOutPath = fileBuf;
    }
    FreeLibrary(hDlg);
    return ok;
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
            if (!SetClipboardData(CF_UNICODETEXT, hMem)) {
                GlobalFree(hMem);
            }
        } else {
            GlobalFree(hMem);
        }
    }
    CloseClipboard();
}


} // namespace MwInternal
