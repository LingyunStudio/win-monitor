#pragma once

#include "core/common.h"
#include "telemetry/process_grouper.h"
#include "ui/icon_cache.h"
#include <functional>

class OverlayWindow {
public:
    OverlayWindow() : iconCache_(16) {}
    ~OverlayWindow();

    bool Create(HINSTANCE hInst, ID2D1Factory* d2dFactory, IDWriteFactory* dwriteFactory);
    void Destroy();

    void Show(bool explicitUserAction = true);
    void Hide();
    void Toggle();
    bool IsVisible() const noexcept;
    bool IsPhysicallyVisible() const noexcept { return hwnd_ && IsWindowVisible(hwnd_); }
    bool IsFullscreenSuppressed() const noexcept { return fullscreenSuppressed_; }

    bool IsClickThrough() const noexcept { return clickThrough_; }
    void SetClickThrough(bool enable);

    void SetTheme(const ThemePalette& palette);
    void ApplySettings(const AppSettings& settings);
    void UpdateData(const SystemSnapshot& sys, const std::vector<WatchedAppItem>& watchedItems);
    void SetRecordingState(bool isRecording, bool isPaused, const std::unordered_set<std::wstring>& recordedGroupKeys);
    void RenderToExternalTarget(ID2D1RenderTarget* externalRt);
    void RenderPreviewAt(ID2D1RenderTarget* externalRt, float originX, float originY, float width, float height, bool forceHoverBar = false);

    // Computes ideal DIP size for current settings & pinned item count
    void ComputeDesiredDipSize(float& outW, float& outH) const noexcept;
    bool GetCurrentWindowPos(int& outX, int& outY) const noexcept;

    std::function<void()> onRequestShowMain;
    std::function<void()> onRequestOpenSettings;
    std::function<void()> onRequestToggleRecord;
    std::function<void(const std::wstring& groupKey)> onRequestRemoveWatch;
    std::function<void(const AppSettings& updated)> onSettingsChangedByOverlay;
    std::function<void()> onStateChanged;

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    bool EnsureLayeredSurface(uint32_t pxW, uint32_t pxH, float dpi);
    void CreateTextFormats();
    void DiscardDeviceResources();
    void UpdateWindowSizeToFit();
    void Render();
    void ShowContextMenu(int screenX, int screenY);
    void ShowOverlayTooltip(int btnId);
    void HideOverlayTooltip();
    static LRESULT CALLBACK TooltipWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    // Fullscreen auto-hide: physically hides the window while another app is fullscreen
    // on the same monitor, without changing the user-facing visible state.
    void UpdateFullscreenWatch();
    void CheckFullscreenState();
    HWND FindForeignFullscreenWindow() const noexcept;
    void ShowPhysically();

    struct OverlayColors {
        bool isDarkGlass = true;
        bool useNestedCards = false; // False on translucent styles to avoid muddy box-in-box banding!
        D2D1_COLOR_F bgShell;
        D2D1_COLOR_F bgCard;
        D2D1_COLOR_F bgRowAlt;
        D2D1_COLOR_F bgHover;
        D2D1_COLOR_F bgTrack;
        D2D1_COLOR_F borderOuter;
        D2D1_COLOR_F borderInner;
        D2D1_COLOR_F textPrimary;
        D2D1_COLOR_F textSecondary;
        D2D1_COLOR_F textMuted;
        D2D1_COLOR_F accent;
        D2D1_COLOR_F accentSoft;
        D2D1_COLOR_F purple;
        D2D1_COLOR_F green;
        D2D1_COLOR_F amber;
        D2D1_COLOR_F red;
        D2D1_COLOR_F redSoft;
        D2D1_COLOR_F cyan;
    };
    OverlayColors ResolveColors() const noexcept;

    void ClampPositionToMonitor(int& x, int& y, int w, int h) const noexcept;
    uint8_t WidthScaleFromTargetDipWidth(float targetDipW) const noexcept;
    void DrawCrispText(
        ID2D1RenderTarget* rt,
        const wchar_t* text, UINT32 len,
        IDWriteTextFormat* fmt,
        const D2D1_RECT_F& rc,
        const D2D1_COLOR_F& color);

    void RenderCompactBarLayout(ID2D1RenderTarget* rt, float W, float H, const OverlayColors& oc);
    void RenderMiniCardLayout(ID2D1RenderTarget* rt, float W, float H, const OverlayColors& oc);
    void RenderCardLayout(ID2D1RenderTarget* rt, float W, float H, const OverlayColors& oc);

private:
    HWND hwnd_ = nullptr;
    HWND tipHwnd_ = nullptr;
    HINSTANCE hInst_ = nullptr;
    std::wstring tipText_;
    bool tipDark_ = true;
    int tipPendingBtn_ = -1;
    uint8_t activeFontLangIdx_ = 0xFF;
    uint8_t activeFontScale_ = 0;
    ID2D1Factory* d2dFactory_ = nullptr;
    IDWriteFactory* dwriteFactory_ = nullptr;

    // Lightweight per-pixel alpha DIB + DC RenderTarget (much lower RAM than HwndRenderTarget!)
    ComPtr<ID2D1DCRenderTarget> dcRt_;
    HDC     memDc_ = nullptr;
    HBITMAP hBmp_  = nullptr;
    HGDIOBJ oldBmp_= nullptr;
    uint32_t surfW_ = 0;
    uint32_t surfH_ = 0;
    float    surfDpi_ = 96.0f;

    ComPtr<ID2D1SolidColorBrush> brush_;
    ComPtr<ID2D1StrokeStyle> roundStroke_;

    ComPtr<IDWriteTextFormat> fmtHeader_;
    ComPtr<IDWriteTextFormat> fmtBigVal_;
    ComPtr<IDWriteTextFormat> fmtNetVal_;
    ComPtr<IDWriteTextFormat> fmtRowName_;
    ComPtr<IDWriteTextFormat> fmtRowMetric_;
    ComPtr<IDWriteTextFormat> fmtCaption_;

    IconBitmapCache iconCache_;
    ThemePalette mainTheme_ = ThemePalette::Light();
    AppSettings settings_{};

    SystemSnapshot sys_{};
    std::vector<WatchedAppItem> items_;

    bool clickThrough_ = false;
    bool userVisible_ = false;          // What the user asked for (Show/Hide/Toggle)
    bool fullscreenSuppressed_ = false; // Temporarily hidden because another app went fullscreen
    bool fullscreenTimerOn_ = false;
    HWND fullscreenOverrideWnd_ = nullptr; // User re-showed the overlay over this fullscreen window
    bool mouseInside_ = false;
    int scrollOffset_ = 0;
    int hoverBtn_ = -1;
    int hoverRemoveRow_ = -1;

    enum class ResizeEdge : uint8_t { None = 0, Left = 1, Right = 2 };
    ResizeEdge resizeEdge_ = ResizeEdge::None;
    int resizeStartCursorX_ = 0;
    RECT resizeStartRect_{};

    bool isRecording_ = false;
    bool isRecordingPaused_ = false;
    std::unordered_set<std::wstring> recordedGroupKeys_;

    D2D1_RECT_F rcBtnRecord_{};
    D2D1_RECT_F rcBtnStyle_{};
    D2D1_RECT_F rcBtnSettings_{};
    D2D1_RECT_F rcBtnLock_{};
    D2D1_RECT_F rcBtnMain_{};
    D2D1_RECT_F rcBtnClose_{};
    std::vector<D2D1_RECT_F> rowRemoveRects_;
};
