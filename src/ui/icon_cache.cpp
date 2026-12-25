#include "ui/icon_cache.h"

namespace {

using FnPrivateExtractIconsW = UINT(WINAPI*)(
    LPCWSTR szFileName,
    int nIconIndex,
    int cxIcon,
    int cyIcon,
    HICON* phicon,
    UINT* piconid,
    UINT nIcons,
    UINT flags);

bool ExtractIconPixelsBGRA(std::wstring_view exePath, uint32_t sz, std::vector<uint32_t>& outPixels) {
    if (exePath.empty() || exePath.size() >= 1024 || sz == 0 || sz > 64) return false;

    static FnPrivateExtractIconsW s_PrivateExtractIconsW = nullptr;
    if (!s_PrivateExtractIconsW) {
        if (HMODULE hUser32 = GetModuleHandleW(L"user32.dll")) {
            s_PrivateExtractIconsW = reinterpret_cast<FnPrivateExtractIconsW>(
                GetProcAddress(hUser32, "PrivateExtractIconsW"));
        }
    }

    wchar_t pathBuf[1024];
    std::memcpy(pathBuf, exePath.data(), exePath.size() * sizeof(wchar_t));
    pathBuf[exePath.size()] = L'\0';

    HICON hIcon = nullptr;
    if (s_PrivateExtractIconsW) {
        UINT iconId = 0;
        UINT extracted = s_PrivateExtractIconsW(
            pathBuf, 0, static_cast<int>(sz), static_cast<int>(sz), &hIcon, &iconId, 1, 0);
        if (extracted == 0 || extracted == 0xFFFFFFFFU) {
            hIcon = nullptr;
        }
    }
    if (!hIcon) return false;

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth       = static_cast<LONG>(sz);
    bmi.bmiHeader.biHeight      = -static_cast<LONG>(sz); // Top-down DIB
    bmi.bmiHeader.biPlanes      = 1;
    bmi.bmiHeader.biBitCount    = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* dibBits = nullptr;
    HDC hdcScreen = GetDC(nullptr);
    HDC hdcMem    = CreateCompatibleDC(hdcScreen);
    HBITMAP hBmp  = CreateDIBSection(hdcMem, &bmi, DIB_RGB_COLORS, &dibBits, nullptr, 0);

    bool ok = false;
    if (hBmp && dibBits) {
        HGDIOBJ oldObj = SelectObject(hdcMem, hBmp);
        std::memset(dibBits, 0, sz * sz * sizeof(uint32_t));
        if (DrawIconEx(hdcMem, 0, 0, hIcon, static_cast<int>(sz), static_cast<int>(sz), 0, nullptr, DI_NORMAL)) {
            outPixels.resize(sz * sz);
            const auto* src = static_cast<const uint32_t*>(dibBits);

            bool hasAlpha = false;
            for (uint32_t i = 0; i < sz * sz; ++i) {
                if ((src[i] & 0xFF000000U) != 0) {
                    hasAlpha = true;
                    break;
                }
            }

            // Convert straight BGRA to premultiplied BGRA for Direct2D D2D1_ALPHA_MODE_PREMULTIPLIED
            for (uint32_t i = 0; i < sz * sz; ++i) {
                uint32_t px = src[i];
                uint32_t a  = (px >> 24) & 0xFF;
                uint32_t r  = (px >> 16) & 0xFF;
                uint32_t g  = (px >> 8)  & 0xFF;
                uint32_t b  = px & 0xFF;
                if (!hasAlpha) {
                    a = (r == 0 && g == 0 && b == 0) ? 0 : 255;
                }
                r = (r * a + 127) / 255;
                g = (g * a + 127) / 255;
                b = (b * a + 127) / 255;
                outPixels[i] = (a << 24) | (r << 16) | (g << 8) | b;
            }
            ok = true;
        }
        SelectObject(hdcMem, oldObj);
    }

    if (hBmp) DeleteObject(hBmp);
    if (hdcMem) DeleteDC(hdcMem);
    if (hdcScreen) ReleaseDC(nullptr, hdcScreen);
    DestroyIcon(hIcon);
    return ok;
}

} // namespace

void IconBitmapCache::ClearRenderTargetBitmaps() {
    // Release Direct2D GPU/RT bitmaps while retaining up to 48 most-recent compact BGRA icon pixels (~110 KB)
    // so reopening from tray skips disk PE icon extraction (PrivateExtractIconsW) and paints instantaneously!
    constexpr size_t kMaxRetainedPixelIcons = 48;
    if (cache_.size() > kMaxRetainedPixelIcons) {
        std::vector<uint32_t> ages;
        ages.reserve(cache_.size());
        for (const auto& [k, v] : cache_) {
            ages.push_back(v.lastUse);
        }
        std::nth_element(ages.begin(), ages.end() - kMaxRetainedPixelIcons, ages.end());
        uint32_t cutoff = *(ages.end() - kMaxRetainedPixelIcons);
        for (auto it = cache_.begin(); it != cache_.end();) {
            if (it->second.lastUse < cutoff) {
                it = cache_.erase(it);
            } else {
                it->second.bitmap.Reset();
                ++it;
            }
        }
    } else {
        for (auto& [k, v] : cache_) {
            v.bitmap.Reset();
        }
    }
    lookupKeyScratch_.clear();
    lookupKeyScratch_.shrink_to_fit();
    scratchPixels_.clear();
    scratchPixels_.shrink_to_fit();
    boundRt_ = nullptr;
}

ID2D1Bitmap* IconBitmapCache::GetOrLoadIcon(
    ID2D1RenderTarget* rt,
    std::wstring_view fullExePath,
    uint32_t iconPx) {
    if (!rt || fullExePath.empty()) return nullptr;
    if (boundRt_ != rt) {
        for (auto& [k, v] : cache_) {
            v.bitmap.Reset();
        }
        boundRt_ = rt;
    }

    lookupKeyScratch_.resize(fullExePath.size());
    for (size_t i = 0; i < fullExePath.size(); ++i) {
        lookupKeyScratch_[i] = FastLowerW(fullExePath[i]);
    }
    auto it = cache_.find(lookupKeyScratch_);
    if (it != cache_.end()) {
        it->second.lastUse = ++useCounter_;
        if (it->second.bitmap) {
            return it->second.bitmap.Get();
        }
        // Recreate D2D bitmap instantaneously from warm in-memory BGRA pixels (zero disk I/O!)
        if (!it->second.pixels.empty() && it->second.pixelSize == iconPx) {
            D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties(
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
                96.0f, 96.0f);
            rt->CreateBitmap(
                D2D1::SizeU(iconPx, iconPx),
                it->second.pixels.data(),
                iconPx * sizeof(uint32_t),
                &props,
                it->second.bitmap.GetAddressOf());
            return it->second.bitmap.Get();
        }
        if (it->second.attempted && it->second.pixelSize == iconPx) {
            return nullptr;
        }
    }

    // Evict only the oldest ~30% of entries instead of nuking the entire cache (prevents scroll thrashing!)
    if (cache_.size() >= maxEntries_) {
        const size_t evictCount = std::max<size_t>(1, maxEntries_ / 3);
        uint32_t threshold = (useCounter_ > evictCount) ? (useCounter_ - static_cast<uint32_t>(cache_.size() - evictCount)) : 0;
        size_t removed = 0;
        for (auto eit = cache_.begin(); eit != cache_.end() && removed < evictCount;) {
            if (eit->second.lastUse <= threshold) {
                eit = cache_.erase(eit);
                ++removed;
            } else {
                ++eit;
            }
        }
        if (cache_.size() >= maxEntries_) {
            cache_.clear();
        }
    }

    CachedIcon entry{};
    entry.attempted = true;
    entry.pixelSize = iconPx;
    entry.lastUse = ++useCounter_;

    if (ExtractIconPixelsBGRA(fullExePath, iconPx, scratchPixels_)) {
        D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties(
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
            96.0f, 96.0f);
        if (SUCCEEDED(rt->CreateBitmap(
                D2D1::SizeU(iconPx, iconPx),
                scratchPixels_.data(),
                iconPx * sizeof(uint32_t),
                &props,
                entry.bitmap.GetAddressOf()))) {
            entry.pixels = scratchPixels_;
            entry.pixels.shrink_to_fit();
        }
    }

    ID2D1Bitmap* result = entry.bitmap.Get();
    cache_[lookupKeyScratch_] = std::move(entry);
    return result;
}
