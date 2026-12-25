#pragma once

#include "ui/overlay/overlay_window.h"
#include "ui/ui_drawing.h"
#include "core/i18n.h"

namespace OvInternal {
constexpr wchar_t kOverlayClassName[] = L"WinMonitor_FloatingOverlayWnd";
constexpr float kStandardWidthDip     = 236.0f;
constexpr float kMiniWidthDip         = 194.0f;
constexpr float kHeaderHeightDip      = 22.0f;
constexpr float kGaugeRowH            = 34.0f;
constexpr float kNetRowH              = 22.0f;
constexpr float kDiskRowH             = 21.0f;
constexpr float kWatchHdrHeightDip    = 19.0f;
constexpr float kRowHeightDip         = 25.0f;
constexpr float kFooterHeightDip      = 21.0f;
constexpr float kCompactBarH          = 34.0f;
constexpr float kMiniTileH            = 42.0f;
constexpr float kMiniHoverBarH        = 22.0f;
constexpr int   kMaxVisibleRows       = 8;
constexpr float kResizeEdgeDip        = 6.0f;
constexpr UINT_PTR kTimerFullscreenCheck = 0x4F01;
constexpr UINT     kFullscreenCheckMs    = 700;
constexpr UINT_PTR kTimerOvTooltip       = 0x4F02;
constexpr wchar_t  kOvTooltipClassName[] = L"WinMonitor_OvTooltipWnd";

struct CompactBarSpec {
    float dotX = 13.0f;
    float startX = 23.0f;
    float sepGap = 8.0f;
    float rightReserve = 74.0f;
    float cpuW = 0.0f;
    float memW = 0.0f;
    float memLblW = 28.0f;
    float gpuW = 0.0f;
    float netHalfW = 0.0f;
    float diskW = 0.0f;
    float diskLblW = 28.0f;
    float contentW = 0.0f;
    float totalW = 0.0f;
    bool  showCpu = false;
    bool  showMem = false;
    bool  showGpu = false;
    bool  showNet = false;
    bool  showDisk = false;
};

inline CompactBarSpec BuildCompactBarSpec(const AppSettings& s, bool clickThrough, bool showPinned, uint8_t widthScalePct) noexcept {
    CompactBarSpec sp{};
    const float sc = std::clamp(static_cast<float>(widthScalePct) / 100.0f, 0.70f, 1.40f);
    auto lerpSeg = [&](float minW, float baseW) -> float {
        if (sc <= 1.0f) {
            float t = (sc - 0.70f) / 0.30f;
            return minW + (baseW - minW) * t;
        }
        return baseW * sc;
    };

    sp.dotX         = lerpSeg(10.0f, 13.0f);
    sp.startX       = lerpSeg(18.0f, 23.0f);
    sp.sepGap       = lerpSeg(5.0f, 8.0f);
    sp.rightReserve = lerpSeg(10.0f, 14.0f); // Zero permanent button bloat: actions reveal cleanly on hover like MiniCard
    (void)clickThrough;

    sp.showCpu  = s.ovShowCpu || (!s.ovShowMem && !s.ovShowNet && !s.ovShowDisk && !s.ovShowGpu);
    sp.showMem  = s.ovShowMem;
    sp.showGpu  = s.ovShowGpu;
    sp.showNet  = s.ovShowNet;
    sp.showDisk = s.ovShowDisk;

    int segCount = 0;
    auto addSeg = [&](float w) {
        if (segCount > 0) sp.contentW += sp.sepGap;
        sp.contentW += w;
        ++segCount;
    };

    if (sp.showCpu) {
        sp.cpuW = lerpSeg(60.0f, 72.0f);
        addSeg(sp.cpuW);
    }
    if (sp.showMem) {
        sp.memLblW = I18n::IsCjk() ? lerpSeg(24.0f, 28.0f) : lerpSeg(28.0f, 31.0f);
        float valMin  = (s.memDisplayMode == MemDisplayMode::Both) ? 66.0f : 38.0f;
        float valBase = (s.memDisplayMode == MemDisplayMode::Both) ? 80.0f : 48.0f;
        sp.memW = sp.memLblW + lerpSeg(valMin, valBase);
        addSeg(sp.memW);
    }
    if (sp.showGpu) {
        sp.gpuW = lerpSeg(60.0f, 72.0f);
        addSeg(sp.gpuW);
    }
    if (sp.showNet) {
        sp.netHalfW = lerpSeg(60.0f, 74.0f);
        addSeg(sp.netHalfW * 2.0f);
    }
    if (sp.showDisk) {
        sp.diskLblW = I18n::IsCjk() ? lerpSeg(24.0f, 28.0f) : lerpSeg(29.0f, 33.0f);
        sp.diskW = sp.diskLblW + lerpSeg(58.0f, 72.0f);
        addSeg(sp.diskW);
    }

    float rawW = sp.startX + sp.contentW + sp.rightReserve;
    float minFloor = showPinned ? 204.0f : 86.0f;
    sp.totalW = std::clamp(rawW, minFloor, 840.0f);
    return sp;
}

// Horizontal split color-tile specification for the redesigned ultra-compact MiniCard
struct MiniTileSpec {
    bool  showNet  = false;
    bool  showDisk = false;
    bool  showCpu  = false;
    bool  showMem  = false;
    bool  showGpu  = false;
    float netW     = 0.0f;
    float diskW    = 0.0f;
    float cpuW     = 0.0f;
    float memW     = 0.0f;
    float gpuW     = 0.0f;
    float totalW   = 0.0f;
};

inline MiniTileSpec BuildMiniTileSpec(const AppSettings& s, bool showPinned, uint8_t widthScalePct) noexcept {
    MiniTileSpec sp{};
    const float sc = std::clamp(static_cast<float>(widthScalePct) / 100.0f, 0.70f, 1.40f);
    auto scaled = [&](float minW, float baseW) -> float {
        if (sc <= 1.0f) {
            float t = (sc - 0.70f) / 0.30f;
            return minW + (baseW - minW) * t;
        }
        return baseW * sc;
    };

    sp.showNet  = s.ovShowNet;
    sp.showDisk = s.ovShowDisk;
    sp.showCpu  = s.ovShowCpu || (!s.ovShowMem && !s.ovShowGpu && !s.ovShowNet && !s.ovShowDisk);
    sp.showMem  = s.ovShowMem;
    sp.showGpu  = s.ovShowGpu;

    if (sp.showNet)  sp.netW  = scaled(78.0f, 92.0f);
    if (sp.showDisk) sp.diskW = scaled(70.0f, 84.0f);
    if (sp.showCpu)  sp.cpuW  = scaled(44.0f, 52.0f);
    if (sp.showMem) {
        bool wideMem = (s.memDisplayMode == MemDisplayMode::Both);
        sp.memW = scaled(wideMem ? 60.0f : 44.0f, wideMem ? 72.0f : 52.0f);
    }
    if (sp.showGpu)  sp.gpuW  = scaled(44.0f, 52.0f);

    float rawW = sp.netW + sp.diskW + sp.cpuW + sp.memW + sp.gpuW;
    float minFloor = showPinned ? 186.0f : 96.0f;
    sp.totalW = std::clamp(std::round(rawW), minFloor, 460.0f);
    return sp;
}

enum OvMenuCmd : UINT {
    OV_CMD_TOGGLE_RECORD = 3100,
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
