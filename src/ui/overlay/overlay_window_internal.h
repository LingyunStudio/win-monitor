#pragma once

#include "ui/overlay/overlay_window.h"
#include "ui/ui_drawing.h"
#include "core/i18n.h"

namespace OvInternal {
constexpr wchar_t kOverlayClassName[] = L"WinMonitor_FloatingOverlayWnd";
constexpr float kStandardWidthDip     = 312.0f;
constexpr float kMiniWidthDip         = 236.0f;
constexpr float kHeaderHeightDip      = 28.0f;
constexpr float kGaugeRowH            = 38.0f;
constexpr float kGpuRowH              = 34.0f;
constexpr float kNetRowH              = 30.0f;
constexpr float kDiskRowH             = 28.0f;
constexpr float kWatchHdrHeightDip    = 22.0f;
constexpr float kRowHeightDip         = 31.0f;
constexpr float kFooterHeightDip      = 25.0f;
constexpr float kCompactBarH          = 34.0f;
constexpr int   kMaxVisibleRows       = 8;

enum OvMenuCmd : UINT {
    OV_CMD_STYLE_DARK_GLASS = 3101,
    OV_CMD_STYLE_ULTRA_CLEAR,
    OV_CMD_STYLE_FOLLOW_THEME,
    OV_CMD_STYLE_LIGHT_GLASS,
    OV_CMD_LAYOUT_STANDARD,
    OV_CMD_LAYOUT_COMPACT_BAR,
    OV_CMD_LAYOUT_MINI_CARD,
    OV_CMD_TOGGLE_LOCK,
    OV_CMD_OPEN_SETTINGS,
    OV_CMD_OPEN_MAIN,
    OV_CMD_HIDE
};
} // namespace OvInternal
