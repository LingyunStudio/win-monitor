#pragma once

#include "core/common.h"
#include <unordered_map>

// Ultra-lightweight PE icon extractor -> Direct2D bitmap cache.
// Avoids SHGetFileInfo / Shell namespace extensions so Private Working Set stays tiny!
class IconBitmapCache {
public:
    explicit IconBitmapCache(size_t maxEntries = 72) noexcept : maxEntries_(maxEntries) {}

    void SetMaxEntries(size_t maxEntries) noexcept { maxEntries_ = maxEntries; }

    // Must be called when Direct2D RenderTarget is recreated or destroyed
    void ClearRenderTargetBitmaps();

    // Returns a crisp ID2D1Bitmap* for fullExePath, or nullptr if unavailable.
    ID2D1Bitmap* GetOrLoadIcon(ID2D1RenderTarget* rt, const std::wstring& fullExePath, uint32_t iconPx = 24);

private:
    struct CachedIcon {
        ComPtr<ID2D1Bitmap> bitmap;
        std::vector<uint32_t> pixels; // Compact BGRA pixels retained across RT recreates for instant tray restore
        uint32_t pixelSize = 0;
        uint32_t lastUse = 0;
        bool attempted = false;
    };
    std::unordered_map<std::wstring, CachedIcon> cache_;
    std::wstring lookupKeyScratch_;
    std::vector<uint32_t> scratchPixels_;
    ID2D1RenderTarget* boundRt_ = nullptr;
    size_t maxEntries_ = 72;
    uint32_t useCounter_ = 0;
};
