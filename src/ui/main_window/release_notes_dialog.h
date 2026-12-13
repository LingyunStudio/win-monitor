#pragma once

#include "core/common.h"
#include "core/updater.h"
#include <functional>

class ReleaseNotesDialog {
public:
    ReleaseNotesDialog() = default;
    ~ReleaseNotesDialog();

    ReleaseNotesDialog(const ReleaseNotesDialog&) = delete;
    ReleaseNotesDialog& operator=(const ReleaseNotesDialog&) = delete;

    // Opens (or focuses & refreshes) the native Release Notes & Update dialog. Never auto-invoked.
    void Show(
        HINSTANCE hInst,
        HWND ownerHwnd,
        ID2D1Factory* d2dFactory,
        IDWriteFactory* dwriteFactory,
        const ThemePalette& theme,
        const UpdateStatus& status);

    void Close();
    bool IsOpen() const noexcept { return hwnd_ != nullptr && IsWindow(hwnd_); }

    void UpdateStatusAndRedraw(const UpdateStatus& status);
    void SetTheme(const ThemePalette& theme);

    // Offline preview helper used by --preview to inspect the rendered dialog pixels
    void RenderPreview(
        ID2D1RenderTarget* externalRt,
        IDWriteFactory* dwriteFactory,
        const ThemePalette& theme,
        const UpdateStatus& status,
        float W, float H);

    std::function<void()> onRequestDownload;
    std::function<void()> onRequestCheck;

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    void ApplyChrome();
    bool EnsureRenderTarget();
    void DiscardDeviceResources();
    void CreateTextFormats();
    void EnsureNotesLayout(float textWidthDip);
    void Render();
    void DrawToTarget(ID2D1RenderTarget* rt, float W, float H);

    HINSTANCE hInst_ = nullptr;
    HWND hwnd_ = nullptr;
    HWND ownerHwnd_ = nullptr;

    ID2D1Factory* d2dFactory_ = nullptr;
    IDWriteFactory* dwriteFactory_ = nullptr;
    ComPtr<ID2D1HwndRenderTarget> hwndRt_;
    ComPtr<ID2D1SolidColorBrush> brush_;

    ComPtr<IDWriteTextFormat> fmtTitle_;
    ComPtr<IDWriteTextFormat> fmtSub_;
    ComPtr<IDWriteTextFormat> fmtBody_;
    ComPtr<IDWriteTextFormat> fmtBtn_;
    uint8_t activeLangIdx_ = 0xFF;

    ThemePalette theme_ = ThemePalette::Light();
    UpdateStatus status_{};

    // Cached Markdown layout
    std::wstring cachedRawNotes_;
    float cachedLayoutW_ = 0.0f;
    uint8_t cachedLayoutLangIdx_ = 0xFF;
    ComPtr<IDWriteTextLayout> notesLayout_;
    float notesHeightDip_ = 0.0f;

    // Scroll & button interaction state
    float scrollY_ = 0.0f;
    float maxScrollY_ = 0.0f;
    bool draggingScrollbar_ = false;
    float dragStartMouseY_ = 0.0f;
    float dragStartScrollY_ = 0.0f;
    int hoveredBtn_ = -1; // 0: GitHub, 1: Primary (Download/Retry), 2: Close
    int pressedBtn_ = -1;

    D2D1_RECT_F rcScrollViewport_{};
    D2D1_RECT_F rcScrollTrack_{};
    D2D1_RECT_F rcScrollThumb_{};
    D2D1_RECT_F rcBtnGitHub_{};
    D2D1_RECT_F rcBtnPrimary_{};
    D2D1_RECT_F rcBtnClose_{};
};
