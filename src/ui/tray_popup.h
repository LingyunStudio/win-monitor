#pragma once

#include "core/common.h"
#include "telemetry/nt_queries.h"

struct TrayPopupData {
    OverlaySystemMetrics sys{};
    NetUnitMode          netUnitMode  = NetUnitMode::AutoBytes;
    bool                 showDecimals = true;
};

class TrayPopupWindow {
public:
    TrayPopupWindow() = default;
    ~TrayPopupWindow();

    bool Init(HINSTANCE hInst, ID2D1Factory* d2dFactory, IDWriteFactory* dwriteFactory);
    void Destroy();

    void ShowOrUpdate(
        const RECT& iconRect,
        bool hasIconRect,
        POINT fallbackCursor,
        const ThemePalette& theme,
        const TrayPopupData& data);

    void UpdateIfVisible(const ThemePalette& theme, const TrayPopupData& data);
    void Hide();
    bool IsVisible() const noexcept { return visible_ && hwnd_ != nullptr; }

    static void ComputeCardDipSize(float& outCardW, float& outCardH) noexcept;
    static void RenderPreview(
        ID2D1RenderTarget* rt,
        ID2D1Factory* d2dFactory,
        IDWriteFactory* dwriteFactory,
        const ThemePalette& theme,
        const TrayPopupData& data,
        float originX,
        float originY);

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    bool EnsureWindow();
    bool EnsureLayeredSurface(uint32_t pxW, uint32_t pxH, float dpi);
    void CreateTextFormats();
    void DiscardDeviceResources();
    void RenderAndPresent(BYTE alpha);
    void PresentCurrentBuffer(BYTE alpha);
    void PositionNearAnchor(const RECT& iconRect, bool hasIconRect, POINT fallbackCursor, uint32_t& outPxW, uint32_t& outPxH, float& outDpi);

    HINSTANCE       hInst_         = nullptr;
    ID2D1Factory*   d2dFactory_    = nullptr;
    IDWriteFactory* dwriteFactory_ = nullptr;
    HWND            hwnd_          = nullptr;
    bool            visible_       = false;
    uint8_t         activeLangIdx_ = 0xFF;

    ComPtr<ID2D1DCRenderTarget>  dcRt_;
    ComPtr<ID2D1SolidColorBrush> brush_;
    ComPtr<ID2D1StrokeStyle>     roundStroke_;
    HDC                          memDc_   = nullptr;
    HBITMAP                      hBmp_    = nullptr;
    HGDIOBJ                      oldBmp_  = nullptr;
    uint32_t                     surfW_   = 0;
    uint32_t                     surfH_   = 0;
    float                        surfDpi_ = 96.0f;

    ComPtr<IDWriteTextFormat> fmtTitle_;
    ComPtr<IDWriteTextFormat> fmtLabel_;
    ComPtr<IDWriteTextFormat> fmtValue_;
    ComPtr<IDWriteTextFormat> fmtDetail_;

    ThemePalette  theme_         = ThemePalette::Light();
    TrayPopupData data_{};
    POINT         winPos_{ 0, 0 };
    ULONGLONG     fadeStartTick_ = 0;
    bool          fadingIn_      = false;
    BYTE          currentAlpha_  = 255;
};
