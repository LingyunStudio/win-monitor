#pragma once

#include "core/common.h"
#include <cmath>

// Crisp Direct2D geometric vector icons & modern UI primitives (zero Emoji glyphs, zero external assets!)
namespace UiDraw {

inline float SnapPx(float v) noexcept {
    return std::floor(v) + 0.5f;
}

inline D2D1_RECT_F SnapStrokeRect(const D2D1_RECT_F& r) noexcept {
    return D2D1::RectF(
        std::round(r.left) + 0.5f,
        std::round(r.top) + 0.5f,
        std::round(r.right) - 0.5f,
        std::round(r.bottom) - 0.5f);
}

inline void DrawHairlineH(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    float x0, float x1, float y,
    const D2D1_COLOR_F& col) {
    const float sy = std::floor(y) + 0.5f;
    brush->SetColor(col);
    rt->DrawLine(D2D1::Point2F(x0, sy), D2D1::Point2F(x1, sy), brush, 1.0f);
}

inline void DrawHairlineV(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    float x, float y0, float y1,
    const D2D1_COLOR_F& col) {
    const float sx = std::floor(x) + 0.5f;
    brush->SetColor(col);
    rt->DrawLine(D2D1::Point2F(sx, y0), D2D1::Point2F(sx, y1), brush, 1.0f);
}

void DrawCardShadow(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    const D2D1_RECT_F& rc,
    float radius,
    bool isDark);

void DrawSurfaceCard(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    const D2D1_RECT_F& rc,
    float radius,
    const ThemePalette& theme,
    bool withShadow = true);

bool HasSystemFont(IDWriteFactory* factory, const wchar_t* familyName) noexcept;
const wchar_t* PickUiFontFamily(IDWriteFactory* factory, uint8_t langIdx) noexcept;
const wchar_t* PickDisplayFontFamily(IDWriteFactory* factory, uint8_t langIdx) noexcept;
const wchar_t* PickMetricFontFamily(IDWriteFactory* factory) noexcept;
const wchar_t* PickMetricDisplayFontFamily(IDWriteFactory* factory) noexcept;

// Fritsch-Carlson monotone cubic Bezier spline (stack fast-path, zero heap allocation for <= 320 pts,
// optionally feeds both fillSink and lineSink in one pass!)
void AddSmoothMonotoneBezier(
    ID2D1GeometrySink* sink,
    const D2D1_POINT_2F* pts,
    size_t n,
    float minY,
    float maxY,
    ID2D1GeometrySink* secondSink = nullptr);

void DrawBrandMark(
    ID2D1RenderTarget* rt,
    ID2D1Factory* factory,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float halfSz,
    const ThemePalette& theme);

ComPtr<ID2D1StrokeStyle> CreateRoundStrokeStyle(ID2D1Factory* factory);

void DrawIconSearch(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float radius,
    const D2D1_COLOR_F& color);

void DrawIconClose(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float halfSize,
    const D2D1_COLOR_F& color);

void DrawIconChevron(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float sz,
    bool expanded,
    const D2D1_COLOR_F& color);

void DrawIconOverlayPip(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    float cx, float cy, float halfW, float halfH,
    const D2D1_COLOR_F& color);

void DrawIconPin(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float scale,
    bool filled,
    const D2D1_COLOR_F& color);

void DrawPinToggle(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy,
    bool pinned, bool hovered,
    const ThemePalette& theme);

void DrawIconSettings(
    ID2D1RenderTarget* rt,
    ID2D1Factory* factory,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float radius,
    const D2D1_COLOR_F& color);

void DrawIconTheme(
    ID2D1RenderTarget* rt,
    ID2D1Factory* factory,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy,
    bool isDarkTheme,
    const D2D1_COLOR_F& color);

void DrawIconGlassStyle(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color);

void DrawIconLock(
    ID2D1RenderTarget* rt,
    ID2D1Factory* factory,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy,
    bool locked,
    const D2D1_COLOR_F& color);

void DrawIconArrowVertical(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float halfH,
    bool down,
    const D2D1_COLOR_F& color);

void DrawMetricIcon(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* stroke,
    MetricKind kind,
    float x, float y,
    const D2D1_COLOR_F& color);

void DrawToggleSwitch(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    const D2D1_RECT_F& rc,
    bool on,
    const ThemePalette& theme);

void DrawIconCheck(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float size,
    const D2D1_COLOR_F& color);

void DrawIconArrowLeft(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float halfW,
    const D2D1_COLOR_F& color);

void DrawIconSliders(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color);

void DrawFallbackProcessIcon(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    IDWriteTextFormat* fmtSmall,
    const D2D1_RECT_F& rc,
    std::wstring_view displayName,
    bool isSystemOrService,
    const ThemePalette& theme);

void DrawIconRecordDot(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color);

void DrawIconStopSquare(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    float cx, float cy, float halfSize,
    const D2D1_COLOR_F& color);

void DrawIconKillCircle(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color);

void DrawIconPause(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color);

void DrawIconPlay(
    ID2D1RenderTarget* rt,
    ID2D1Factory* factory,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color);

void DrawIconEcoLeaf(
    ID2D1RenderTarget* rt,
    ID2D1Factory* factory,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color);

void DrawIconGauge(
    ID2D1RenderTarget* rt,
    ID2D1Factory* factory,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color);

void DrawIconRestart(
    ID2D1RenderTarget* rt,
    ID2D1Factory* factory,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color);

void DrawIconFolder(
    ID2D1RenderTarget* rt,
    ID2D1Factory* factory,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color);

void DrawIconCopy(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color);

void DrawIconInfo(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color);

void DrawIconPlus(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float halfSize,
    const D2D1_COLOR_F& color);

void DrawIconPower(
    ID2D1RenderTarget* rt,
    ID2D1Factory* factory,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color);

void DrawIconBan(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color);

void DrawIconLayout(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color);

} // namespace UiDraw
