#include "ui/ui_drawing.h"

namespace UiDraw {

void DrawCardShadow(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    const D2D1_RECT_F& rc,
    float radius,
    bool isDark) {
    if (isDark) return;
    brush->SetColor(ColorHex(0x0F172A, 0.022f));
    rt->FillRoundedRectangle(
        D2D1::RoundedRect(D2D1::RectF(rc.left - 0.5f, rc.top + 2.0f, rc.right + 0.5f, rc.bottom + 2.5f),
                          radius + 0.5f, radius + 0.5f),
        brush);
    brush->SetColor(ColorHex(0x0F172A, 0.028f));
    rt->FillRoundedRectangle(
        D2D1::RoundedRect(D2D1::RectF(rc.left + 0.5f, rc.top + 1.0f, rc.right - 0.5f, rc.bottom + 1.2f),
                          radius, radius),
        brush);
}

void DrawSurfaceCard(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    const D2D1_RECT_F& rc,
    float radius,
    const ThemePalette& theme,
    bool withShadow) {
    if (withShadow) {
        DrawCardShadow(rt, brush, rc, radius, theme.isDark);
    }
    brush->SetColor(theme.bgSurface);
    rt->FillRoundedRectangle(D2D1::RoundedRect(rc, radius, radius), brush);
    brush->SetColor(theme.borderSubtle);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(SnapStrokeRect(rc), radius, radius), brush, 1.0f);
}

bool HasSystemFont(IDWriteFactory* factory, const wchar_t* familyName) noexcept {
    if (!factory || !familyName) return false;
    ComPtr<IDWriteFontCollection> sysFonts;
    if (FAILED(factory->GetSystemFontCollection(sysFonts.GetAddressOf())) || !sysFonts) return false;
    UINT32 idx = 0;
    BOOL exists = FALSE;
    return SUCCEEDED(sysFonts->FindFamilyName(familyName, &idx, &exists)) && exists;
}

const wchar_t* PickUiFontFamily(IDWriteFactory* factory, uint8_t langIdx) noexcept {
    switch (langIdx) {
    case 0: return L"Microsoft YaHei UI";
    case 1: return L"Microsoft JhengHei UI";
    case 3: return L"Yu Gothic UI";
    default:
        return HasSystemFont(factory, L"Segoe UI Variable Text") ? L"Segoe UI Variable Text" : L"Segoe UI";
    }
}

const wchar_t* PickDisplayFontFamily(IDWriteFactory* factory, uint8_t langIdx) noexcept {
    if (langIdx != 2) {
        return PickUiFontFamily(factory, langIdx);
    }
    return HasSystemFont(factory, L"Segoe UI Variable Display") ? L"Segoe UI Variable Display" : L"Segoe UI";
}

const wchar_t* PickMetricFontFamily(IDWriteFactory* factory) noexcept {
    return HasSystemFont(factory, L"Segoe UI Variable Text") ? L"Segoe UI Variable Text" : L"Segoe UI";
}

const wchar_t* PickMetricDisplayFontFamily(IDWriteFactory* factory) noexcept {
    return HasSystemFont(factory, L"Segoe UI Variable Display") ? L"Segoe UI Variable Display" : L"Segoe UI";
}

void AddSmoothMonotoneBezier(
    ID2D1GeometrySink* sink,
    const D2D1_POINT_2F* pts,
    size_t n,
    float minY,
    float maxY,
    ID2D1GeometrySink* secondSink) {
    if (!sink || !pts || n < 2) return;
    if (n == 2) {
        sink->AddLine(pts[1]);
        if (secondSink) secondSink->AddLine(pts[1]);
        return;
    }

    constexpr size_t kStackCap = 320;
    float dStack[kStackCap];
    float mStack[kStackCap];
    std::vector<float> heapBuf;
    float* d = dStack;
    float* m = mStack;
    if (n > kStackCap) {
        heapBuf.resize(n * 2);
        d = heapBuf.data();
        m = heapBuf.data() + n;
    }

    for (size_t i = 0; i + 1 < n; ++i) {
        float dx = pts[i + 1].x - pts[i].x;
        d[i] = (dx > 1e-4f) ? ((pts[i + 1].y - pts[i].y) / dx) : 0.0f;
    }
    m[0] = d[0];
    m[n - 1] = d[n - 2];
    for (size_t i = 1; i + 1 < n; ++i) {
        m[i] = (d[i - 1] * d[i] <= 0.0f) ? 0.0f : (0.5f * (d[i - 1] + d[i]));
    }
    for (size_t i = 0; i + 1 < n; ++i) {
        if (std::abs(d[i]) < 1e-6f) {
            m[i] = 0.0f;
            m[i + 1] = 0.0f;
        } else {
            float a = m[i] / d[i];
            float b = m[i + 1] / d[i];
            float h2 = a * a + b * b;
            if (h2 > 9.0f) {
                float tau = 3.0f / std::sqrt(h2);
                m[i] = tau * a * d[i];
                m[i + 1] = tau * b * d[i];
            }
        }
    }
    for (size_t i = 0; i + 1 < n; ++i) {
        float dx = pts[i + 1].x - pts[i].x;
        if (dx <= 1e-4f) {
            sink->AddLine(pts[i + 1]);
            if (secondSink) secondSink->AddLine(pts[i + 1]);
            continue;
        }
        float third = dx * (1.0f / 3.0f);
        float c1y = std::clamp(pts[i].y + m[i] * third, minY, maxY);
        float c2y = std::clamp(pts[i + 1].y - m[i + 1] * third, minY, maxY);
        D2D1_BEZIER_SEGMENT seg = D2D1::BezierSegment(
            D2D1::Point2F(pts[i].x + third, c1y),
            D2D1::Point2F(pts[i + 1].x - third, c2y),
            pts[i + 1]);
        sink->AddBezier(seg);
        if (secondSink) secondSink->AddBezier(seg);
    }
}

void DrawBrandMark(
    ID2D1RenderTarget* rt,
    ID2D1Factory* factory,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float halfSz,
    const ThemePalette& theme) {
    D2D1_RECT_F tile = D2D1::RectF(cx - halfSz, cy - halfSz, cx + halfSz, cy + halfSz);
    const float rad = std::max(4.5f, halfSz * 0.56f);
    brush->SetColor(theme.accentSoft);
    rt->FillRoundedRectangle(D2D1::RoundedRect(tile, rad, rad), brush);
    brush->SetColor(theme.accentBorder);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(SnapStrokeRect(tile), rad, rad), brush, 1.0f);

    brush->SetColor(theme.accent);
    const float s = halfSz * 0.62f;
    if (factory) {
        ComPtr<ID2D1PathGeometry> wave;
        if (SUCCEEDED(factory->CreatePathGeometry(wave.GetAddressOf()))) {
            ComPtr<ID2D1GeometrySink> sink;
            if (SUCCEEDED(wave->Open(sink.GetAddressOf()))) {
                sink->BeginFigure(D2D1::Point2F(cx - s, cy + s * 0.12f), D2D1_FIGURE_BEGIN_HOLLOW);
                sink->AddLine(D2D1::Point2F(cx - s * 0.45f, cy + s * 0.12f));
                sink->AddLine(D2D1::Point2F(cx - s * 0.16f, cy - s * 0.72f));
                sink->AddLine(D2D1::Point2F(cx + s * 0.18f, cy + s * 0.70f));
                sink->AddLine(D2D1::Point2F(cx + s * 0.46f, cy - s * 0.08f));
                sink->AddLine(D2D1::Point2F(cx + s, cy - s * 0.08f));
                sink->EndFigure(D2D1_FIGURE_END_OPEN);
                sink->Close();
                rt->DrawGeometry(wave.Get(), brush, 1.55f, roundStroke);
                return;
            }
        }
    }
    rt->DrawLine(D2D1::Point2F(cx - s, cy), D2D1::Point2F(cx + s, cy), brush, 1.5f, roundStroke);
}

ComPtr<ID2D1StrokeStyle> CreateRoundStrokeStyle(ID2D1Factory* factory) {
    ComPtr<ID2D1StrokeStyle> style;
    if (factory) {
        D2D1_STROKE_STYLE_PROPERTIES props = D2D1::StrokeStyleProperties(
            D2D1_CAP_STYLE_ROUND,
            D2D1_CAP_STYLE_ROUND,
            D2D1_CAP_STYLE_ROUND,
            D2D1_LINE_JOIN_ROUND,
            2.0f,
            D2D1_DASH_STYLE_SOLID,
            0.0f);
        factory->CreateStrokeStyle(props, nullptr, 0, style.GetAddressOf());
    }
    return style;
}

void DrawIconSearch(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float radius,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    float r = radius * 0.68f;
    D2D1_POINT_2F circleCenter = D2D1::Point2F(cx - radius * 0.14f, cy - radius * 0.14f);
    rt->DrawEllipse(D2D1::Ellipse(circleCenter, r, r), brush, 1.5f, roundStroke);
    float startOff = r * 0.72f;
    float endOff   = radius * 0.88f;
    rt->DrawLine(
        D2D1::Point2F(circleCenter.x + startOff, circleCenter.y + startOff),
        D2D1::Point2F(cx + endOff * 0.85f, cy + endOff * 0.85f),
        brush, 1.6f, roundStroke);
}

void DrawIconClose(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float halfSize,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    rt->DrawLine(D2D1::Point2F(cx - halfSize, cy - halfSize),
                 D2D1::Point2F(cx + halfSize, cy + halfSize), brush, 1.5f, roundStroke);
    rt->DrawLine(D2D1::Point2F(cx + halfSize, cy - halfSize),
                 D2D1::Point2F(cx - halfSize, cy + halfSize), brush, 1.5f, roundStroke);
}

void DrawIconChevron(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float sz,
    bool expanded,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    if (expanded) {
        rt->DrawLine(D2D1::Point2F(cx - sz, cy - sz * 0.45f), D2D1::Point2F(cx, cy + sz * 0.55f), brush, 1.5f, roundStroke);
        rt->DrawLine(D2D1::Point2F(cx, cy + sz * 0.55f), D2D1::Point2F(cx + sz, cy - sz * 0.45f), brush, 1.5f, roundStroke);
    } else {
        rt->DrawLine(D2D1::Point2F(cx - sz * 0.45f, cy - sz), D2D1::Point2F(cx + sz * 0.55f, cy), brush, 1.5f, roundStroke);
        rt->DrawLine(D2D1::Point2F(cx + sz * 0.55f, cy), D2D1::Point2F(cx - sz * 0.45f, cy + sz), brush, 1.5f, roundStroke);
    }
}

void DrawIconOverlayPip(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    float cx, float cy, float halfW, float halfH,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    D2D1_RECT_F outer = D2D1::RectF(cx - halfW, cy - halfH, cx + halfW, cy + halfH);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(outer, 2.2f, 2.2f), brush, 1.4f);
    D2D1_RECT_F inner = D2D1::RectF(cx - 0.3f, cy - halfH + 2.2f, cx + halfW - 2.0f, cy + 0.8f);
    rt->FillRoundedRectangle(D2D1::RoundedRect(inner, 1.2f, 1.2f), brush);
}

void DrawIconPin(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float s,
    bool filled,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    rt->DrawLine(D2D1::Point2F(cx + 0.4f * s, cy - 4.4f * s),
                 D2D1::Point2F(cx + 4.4f * s, cy - 0.4f * s), brush, filled ? 2.2f : 1.5f, roundStroke);
    rt->DrawLine(D2D1::Point2F(cx + 2.2f * s, cy - 2.2f * s),
                 D2D1::Point2F(cx - 0.4f * s, cy + 0.4f * s), brush, filled ? 3.2f : 1.6f, roundStroke);
    rt->DrawLine(D2D1::Point2F(cx - 2.6f * s, cy - 1.4f * s),
                 D2D1::Point2F(cx + 1.4f * s, cy + 2.6f * s), brush, 1.55f, roundStroke);
    rt->DrawLine(D2D1::Point2F(cx - 0.6f * s, cy + 0.6f * s),
                 D2D1::Point2F(cx - 4.2f * s, cy + 4.2f * s), brush, 1.4f, roundStroke);
}

void DrawPinToggle(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy,
    bool pinned, bool hovered,
    const ThemePalette& theme) {
    D2D1_RECT_F box = D2D1::RectF(cx - 10.0f, cy - 10.0f, cx + 10.0f, cy + 10.0f);
    if (pinned) {
        brush->SetColor(theme.accentSoft);
        rt->FillRoundedRectangle(D2D1::RoundedRect(box, 5.5f, 5.5f), brush);
        brush->SetColor(theme.accentBorder);
        rt->DrawRoundedRectangle(D2D1::RoundedRect(SnapStrokeRect(box), 5.5f, 5.5f), brush, 1.0f);
        DrawIconPin(rt, brush, roundStroke, cx, cy, 1.02f, true, theme.accent);
    } else if (hovered) {
        brush->SetColor(theme.bgElevated);
        rt->FillRoundedRectangle(D2D1::RoundedRect(box, 5.5f, 5.5f), brush);
        brush->SetColor(theme.borderSubtle);
        rt->DrawRoundedRectangle(D2D1::RoundedRect(SnapStrokeRect(box), 5.5f, 5.5f), brush, 1.0f);
        DrawIconPin(rt, brush, roundStroke, cx, cy, 0.96f, false, theme.textSecondary);
    } else {
        D2D1_COLOR_F subtle = theme.textMuted;
        subtle.a = 0.32f;
        DrawIconPin(rt, brush, roundStroke, cx, cy, 0.90f, false, subtle);
    }
}

void DrawIconSettings(
    ID2D1RenderTarget* rt,
    ID2D1Factory* factory,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float radius,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    if (factory) {
        ComPtr<ID2D1PathGeometry> gear;
        if (SUCCEEDED(factory->CreatePathGeometry(gear.GetAddressOf()))) {
            ComPtr<ID2D1GeometrySink> sink;
            if (SUCCEEDED(gear->Open(sink.GetAddressOf()))) {
                constexpr int kTeeth = 6;
                constexpr float kStep = 6.283185307f / static_cast<float>(kTeeth);
                const float rOut = radius * 1.02f;
                const float rIn  = radius * 0.72f;
                auto ptAt = [&](float ang, float rad) {
                    return D2D1::Point2F(cx + std::cos(ang) * rad, cy + std::sin(ang) * rad);
                };
                for (int i = 0; i < kTeeth; ++i) {
                    float base = static_cast<float>(i) * kStep - 1.5707963f;
                    D2D1_POINT_2F p0 = ptAt(base - kStep * 0.24f, rIn);
                    D2D1_POINT_2F p1 = ptAt(base - kStep * 0.14f, rOut);
                    D2D1_POINT_2F p2 = ptAt(base + kStep * 0.14f, rOut);
                    D2D1_POINT_2F p3 = ptAt(base + kStep * 0.24f, rIn);
                    if (i == 0) sink->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
                    else        sink->AddLine(p0);
                    sink->AddLine(p1);
                    sink->AddLine(p2);
                    sink->AddLine(p3);
                }
                sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                sink->Close();
                rt->DrawGeometry(gear.Get(), brush, 1.38f, roundStroke);
            }
        }
    }
    float holeR = radius * 0.34f;
    rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), holeR, holeR), brush, 1.35f);
}

void DrawIconTheme(
    ID2D1RenderTarget* rt,
    ID2D1Factory* factory,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy,
    bool isDarkTheme,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    if (isDarkTheme) {
        float r = 3.6f;
        rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), brush, 1.4f);
        for (int i = 0; i < 8; ++i) {
            float ang = static_cast<float>(i) * 0.78539816f;
            float c = std::cos(ang), s = std::sin(ang);
            rt->DrawLine(D2D1::Point2F(cx + c * 5.4f, cy + s * 5.4f),
                         D2D1::Point2F(cx + c * 7.2f, cy + s * 7.2f), brush, 1.3f, roundStroke);
        }
    } else if (factory) {
        ComPtr<ID2D1PathGeometry> geo;
        if (SUCCEEDED(factory->CreatePathGeometry(geo.GetAddressOf()))) {
            ComPtr<ID2D1GeometrySink> sink;
            if (SUCCEEDED(geo->Open(sink.GetAddressOf()))) {
                const float r = 6.2f;
                D2D1_POINT_2F pTop = D2D1::Point2F(cx + 1.2f, cy - r);
                D2D1_POINT_2F pBot = D2D1::Point2F(cx + 4.8f, cy + r * 0.75f);
                sink->BeginFigure(pTop, D2D1_FIGURE_BEGIN_FILLED);
                sink->AddArc(D2D1::ArcSegment(pBot, D2D1::SizeF(r, r), 0.0f,
                             D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE, D2D1_ARC_SIZE_LARGE));
                sink->AddArc(D2D1::ArcSegment(pTop, D2D1::SizeF(r * 0.82f, r * 0.82f), 0.0f,
                             D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL));
                sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                sink->Close();
                rt->DrawGeometry(geo.Get(), brush, 1.4f, roundStroke);
            }
        }
    }
}

void DrawIconGlassStyle(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color) {
    D2D1_COLOR_F back = color;
    back.a *= 0.45f;
    brush->SetColor(back);
    rt->FillRoundedRectangle(
        D2D1::RoundedRect(D2D1::RectF(cx - r, cy - r, cx + r * 0.35f, cy + r * 0.35f), 1.8f, 1.8f), brush);
    brush->SetColor(color);
    rt->DrawRoundedRectangle(
        D2D1::RoundedRect(D2D1::RectF(cx - r * 0.35f, cy - r * 0.35f, cx + r, cy + r), 1.8f, 1.8f), brush, 1.35f);
}

void DrawIconLock(
    ID2D1RenderTarget* rt,
    ID2D1Factory* factory,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy,
    bool locked,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    D2D1_RECT_F body = D2D1::RectF(cx - 4.5f, cy - 0.5f, cx + 4.5f, cy + 5.5f);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(body, 1.5f, 1.5f), brush, 1.3f);
    if (factory) {
        ComPtr<ID2D1PathGeometry> shackle;
        if (SUCCEEDED(factory->CreatePathGeometry(shackle.GetAddressOf()))) {
            ComPtr<ID2D1GeometrySink> sink;
            if (SUCCEEDED(shackle->Open(sink.GetAddressOf()))) {
                float sx0 = cx - 2.6f, sx1 = cx + 2.6f;
                sink->BeginFigure(D2D1::Point2F(sx0, cy - 0.5f), D2D1_FIGURE_BEGIN_HOLLOW);
                sink->AddLine(D2D1::Point2F(sx0, cy - 3.0f));
                sink->AddArc(D2D1::ArcSegment(D2D1::Point2F(sx1, cy - 3.0f), D2D1::SizeF(2.6f, 2.6f), 0.0f,
                             D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL));
                if (locked) {
                    sink->AddLine(D2D1::Point2F(sx1, cy - 0.5f));
                }
                sink->EndFigure(D2D1_FIGURE_END_OPEN);
                sink->Close();
                rt->DrawGeometry(shackle.Get(), brush, 1.3f, roundStroke);
            }
        }
    }
}

void DrawIconArrowVertical(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float halfH,
    bool down,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    float w = halfH * 0.72f;
    rt->DrawLine(D2D1::Point2F(cx, cy - halfH), D2D1::Point2F(cx, cy + halfH), brush, 1.4f, roundStroke);
    if (down) {
        rt->DrawLine(D2D1::Point2F(cx - w, cy + halfH - w), D2D1::Point2F(cx, cy + halfH), brush, 1.4f, roundStroke);
        rt->DrawLine(D2D1::Point2F(cx + w, cy + halfH - w), D2D1::Point2F(cx, cy + halfH), brush, 1.4f, roundStroke);
    } else {
        rt->DrawLine(D2D1::Point2F(cx - w, cy - halfH + w), D2D1::Point2F(cx, cy - halfH), brush, 1.4f, roundStroke);
        rt->DrawLine(D2D1::Point2F(cx + w, cy - halfH + w), D2D1::Point2F(cx, cy - halfH), brush, 1.4f, roundStroke);
    }
}

void DrawMetricIcon(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* stroke,
    MetricKind kind,
    float x, float y,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    auto line = [&](float x0, float y0, float x1, float y1) {
        rt->DrawLine(D2D1::Point2F(x + x0, y + y0), D2D1::Point2F(x + x1, y + y1), brush, 1.4f, stroke);
    };
    auto box = [&](float w, float h) {
        rt->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x - w, y - h, x + w, y + h), 1.5f, 1.5f), brush, 1.4f);
    };
    switch (kind) {
    case MetricKind::Cpu:
        box(5, 5);
        box(2, 2);
        for (float d : { -2.5f, 2.5f }) {
            line(d, -7, d, -5);
            line(d, 5, d, 7);
            line(-7, d, -5, d);
            line(5, d, 7, d);
        }
        break;
    case MetricKind::Memory:
        box(7, 4);
        for (float d : { -4.0f, 0.0f, 4.0f }) {
            line(d, -1.5f, d, 1);
            line(d, 4, d, 5.5f);
        }
        break;
    case MetricKind::Disk:
        box(6, 5.5f);
        line(-6, 0, 6, 0);
        line(2, 2.75f, 3.5f, 2.75f);
        break;
    case MetricKind::Network:
        DrawIconArrowVertical(rt, brush, stroke, x - 3.5f, y, 5.5f, true, color);
        DrawIconArrowVertical(rt, brush, stroke, x + 3.5f, y, 5.5f, false, color);
        break;
    case MetricKind::Gpu:
        box(7, 4.5f);
        rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x - 2.5f, y), 2.1f, 2.1f), brush, 1.3f);
        line(3, -1.5f, 3, 1.5f);
        line(-4, 6.5f, 2, 6.5f);
        break;
    }
}

void DrawToggleSwitch(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    const D2D1_RECT_F& rc,
    bool on,
    const ThemePalette& theme) {
    float h = rc.bottom - rc.top;
    float r = h * 0.5f;
    if (on) {
        brush->SetColor(theme.accent);
        rt->FillRoundedRectangle(D2D1::RoundedRect(rc, r, r), brush);
        float lum = 0.299f * theme.accent.r + 0.587f * theme.accent.g + 0.114f * theme.accent.b;
        brush->SetColor(lum > 0.58f ? ColorHex(0x111317) : ColorHex(0xFFFFFF));
        float kr = r - 3.6f;
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rc.right - r, rc.top + r), kr, kr), brush);
    } else {
        brush->SetColor(theme.bgInput);
        rt->FillRoundedRectangle(D2D1::RoundedRect(rc, r, r), brush);
        brush->SetColor(theme.borderStrong);
        rt->DrawRoundedRectangle(D2D1::RoundedRect(SnapStrokeRect(rc), r, r), brush, 1.0f);
        brush->SetColor(theme.isDark ? ColorHex(0x9CA3AF) : ColorHex(0x64748B));
        float kr = r - 4.0f;
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rc.left + r, rc.top + r), kr, kr), brush);
    }
}

void DrawIconCheck(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float size,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    rt->DrawLine(D2D1::Point2F(cx - size * 0.62f, cy + size * 0.05f),
                 D2D1::Point2F(cx - size * 0.12f, cy + size * 0.52f), brush, 1.55f, roundStroke);
    rt->DrawLine(D2D1::Point2F(cx - size * 0.12f, cy + size * 0.52f),
                 D2D1::Point2F(cx + size * 0.68f, cy - size * 0.48f), brush, 1.55f, roundStroke);
}

void DrawIconArrowLeft(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float halfW,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    rt->DrawLine(D2D1::Point2F(cx - halfW, cy), D2D1::Point2F(cx + halfW, cy), brush, 1.45f, roundStroke);
    rt->DrawLine(D2D1::Point2F(cx - halfW, cy), D2D1::Point2F(cx - halfW + 3.6f, cy - 3.6f), brush, 1.45f, roundStroke);
    rt->DrawLine(D2D1::Point2F(cx - halfW, cy), D2D1::Point2F(cx - halfW + 3.6f, cy + 3.6f), brush, 1.45f, roundStroke);
}

void DrawIconSliders(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    float y0 = cy - r * 0.52f;
    float y1 = cy + r * 0.52f;
    rt->DrawLine(D2D1::Point2F(cx - r, y0), D2D1::Point2F(cx + r, y0), brush, 1.3f, roundStroke);
    rt->DrawLine(D2D1::Point2F(cx - r, y1), D2D1::Point2F(cx + r, y1), brush, 1.3f, roundStroke);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx - r * 0.35f, y0), 2.2f, 2.2f), brush);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx + r * 0.35f, y1), 2.2f, 2.2f), brush);
}

void DrawFallbackProcessIcon(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    IDWriteTextFormat* fmtSmall,
    const D2D1_RECT_F& rc,
    std::wstring_view displayName,
    bool isSystemOrService,
    const ThemePalette& theme) {
    float cx = (rc.left + rc.right) * 0.5f;
    float cy = (rc.top + rc.bottom) * 0.5f;

    if (isSystemOrService) {
        brush->SetColor(theme.purpleSoft);
        rt->FillRoundedRectangle(D2D1::RoundedRect(rc, 4.5f, 4.5f), brush);
        brush->SetColor(theme.purple);
        D2D1_RECT_F chip = D2D1::RectF(cx - 4.2f, cy - 4.2f, cx + 4.2f, cy + 4.2f);
        rt->DrawRoundedRectangle(D2D1::RoundedRect(chip, 1.4f, 1.4f), brush, 1.2f);
        for (float d : { -2.2f, 2.2f }) {
            rt->DrawLine(D2D1::Point2F(cx + d, cy - 6.4f), D2D1::Point2F(cx + d, cy - 4.2f), brush, 1.1f);
            rt->DrawLine(D2D1::Point2F(cx + d, cy + 4.2f), D2D1::Point2F(cx + d, cy + 6.4f), brush, 1.1f);
            rt->DrawLine(D2D1::Point2F(cx - 6.4f, cy + d), D2D1::Point2F(cx - 4.2f, cy + d), brush, 1.1f);
            rt->DrawLine(D2D1::Point2F(cx + 4.2f, cy + d), D2D1::Point2F(cx + 6.4f, cy + d), brush, 1.1f);
        }
    } else {
        brush->SetColor(theme.accentSoft);
        rt->FillRoundedRectangle(D2D1::RoundedRect(rc, 4.5f, 4.5f), brush);
        if (fmtSmall && !displayName.empty()) {
            wchar_t ch = static_cast<wchar_t>(std::towupper(displayName[0]));
            fmtSmall->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtSmall->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush->SetColor(theme.accent);
            rt->DrawTextW(&ch, 1, fmtSmall, rc, brush);
        }
    }
}

void DrawIconRecordDot(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color) {
    D2D1_COLOR_F ring = color;
    ring.a *= 0.35f;
    brush->SetColor(ring);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r + 2.2f, r + 2.2f), brush);
    brush->SetColor(color);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), brush);
}

void DrawIconStopSquare(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    float cx, float cy, float halfSize,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    D2D1_RECT_F sq = D2D1::RectF(cx - halfSize, cy - halfSize, cx + halfSize, cy + halfSize);
    rt->FillRoundedRectangle(D2D1::RoundedRect(sq, 1.8f, 1.8f), brush);
}

void DrawIconKillCircle(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), brush, 1.4f);
    float d = r * 0.42f;
    rt->DrawLine(D2D1::Point2F(cx - d, cy - d), D2D1::Point2F(cx + d, cy + d), brush, 1.4f, roundStroke);
    rt->DrawLine(D2D1::Point2F(cx + d, cy - d), D2D1::Point2F(cx - d, cy + d), brush, 1.4f, roundStroke);
}

void DrawIconPause(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    float bw = std::max(2.2f, r * 0.34f);
    float gap = std::max(2.0f, r * 0.32f);
    float h = r * 0.88f;
    rt->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx - gap * 0.5f - bw, cy - h, cx - gap * 0.5f, cy + h), 1.0f, 1.0f), brush, 1.35f);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx + gap * 0.5f, cy - h, cx + gap * 0.5f + bw, cy + h), 1.0f, 1.0f), brush, 1.35f);
}

void DrawIconPlay(
    ID2D1RenderTarget* rt,
    ID2D1Factory* factory,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    if (factory) {
        ComPtr<ID2D1PathGeometry> geo;
        if (SUCCEEDED(factory->CreatePathGeometry(geo.GetAddressOf()))) {
            ComPtr<ID2D1GeometrySink> sink;
            if (SUCCEEDED(geo->Open(sink.GetAddressOf()))) {
                sink->BeginFigure(D2D1::Point2F(cx - r * 0.52f, cy - r * 0.78f), D2D1_FIGURE_BEGIN_HOLLOW);
                sink->AddLine(D2D1::Point2F(cx + r * 0.76f, cy));
                sink->AddLine(D2D1::Point2F(cx - r * 0.52f, cy + r * 0.78f));
                sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                sink->Close();
                rt->DrawGeometry(geo.Get(), brush, 1.4f, roundStroke);
                return;
            }
        }
    }
    rt->DrawLine(D2D1::Point2F(cx - r * 0.45f, cy - r * 0.65f), D2D1::Point2F(cx + r * 0.65f, cy), brush, 1.4f, roundStroke);
    rt->DrawLine(D2D1::Point2F(cx + r * 0.65f, cy), D2D1::Point2F(cx - r * 0.45f, cy + r * 0.65f), brush, 1.4f, roundStroke);
    rt->DrawLine(D2D1::Point2F(cx - r * 0.45f, cy + r * 0.65f), D2D1::Point2F(cx - r * 0.45f, cy - r * 0.65f), brush, 1.4f, roundStroke);
}

void DrawIconEcoLeaf(
    ID2D1RenderTarget* rt,
    ID2D1Factory* factory,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    if (factory) {
        ComPtr<ID2D1PathGeometry> geo;
        if (SUCCEEDED(factory->CreatePathGeometry(geo.GetAddressOf()))) {
            ComPtr<ID2D1GeometrySink> sink;
            if (SUCCEEDED(geo->Open(sink.GetAddressOf()))) {
                D2D1_POINT_2F tip  = D2D1::Point2F(cx + r * 0.85f, cy - r * 0.82f);
                D2D1_POINT_2F base = D2D1::Point2F(cx - r * 0.62f, cy + r * 0.62f);
                sink->BeginFigure(base, D2D1_FIGURE_BEGIN_HOLLOW);
                sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(
                    D2D1::Point2F(cx - r * 0.85f, cy - r * 0.78f), tip));
                sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(
                    D2D1::Point2F(cx + r * 0.78f, cy + r * 0.85f), base));
                sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                sink->Close();
                rt->DrawGeometry(geo.Get(), brush, 1.38f, roundStroke);
            }
        }
    }
    rt->DrawLine(D2D1::Point2F(cx - r * 0.92f, cy + r * 0.92f),
                 D2D1::Point2F(cx + r * 0.30f, cy - r * 0.30f), brush, 1.35f, roundStroke);
}

void DrawIconGauge(
    ID2D1RenderTarget* rt,
    ID2D1Factory* factory,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    float ay = cy + r * 0.25f;
    if (factory) {
        ComPtr<ID2D1PathGeometry> arc;
        if (SUCCEEDED(factory->CreatePathGeometry(arc.GetAddressOf()))) {
            ComPtr<ID2D1GeometrySink> sink;
            if (SUCCEEDED(arc->Open(sink.GetAddressOf()))) {
                sink->BeginFigure(D2D1::Point2F(cx - r * 0.92f, ay + r * 0.28f), D2D1_FIGURE_BEGIN_HOLLOW);
                sink->AddArc(D2D1::ArcSegment(
                    D2D1::Point2F(cx + r * 0.92f, ay + r * 0.28f),
                    D2D1::SizeF(r * 0.96f, r * 0.96f), 0.0f,
                    D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_LARGE));
                sink->EndFigure(D2D1_FIGURE_END_OPEN);
                sink->Close();
                rt->DrawGeometry(arc.Get(), brush, 1.4f, roundStroke);
            }
        }
    }
    rt->DrawLine(D2D1::Point2F(cx, ay + r * 0.08f),
                 D2D1::Point2F(cx + r * 0.45f, ay - r * 0.48f), brush, 1.45f, roundStroke);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, ay + r * 0.12f), 1.45f, 1.45f), brush);
}

void DrawIconRestart(
    ID2D1RenderTarget* rt,
    ID2D1Factory* factory,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    if (factory) {
        ComPtr<ID2D1PathGeometry> arc;
        if (SUCCEEDED(factory->CreatePathGeometry(arc.GetAddressOf()))) {
            ComPtr<ID2D1GeometrySink> sink;
            if (SUCCEEDED(arc->Open(sink.GetAddressOf()))) {
                D2D1_POINT_2F pStart = D2D1::Point2F(cx + r * 0.72f, cy - r * 0.52f);
                D2D1_POINT_2F pEnd   = D2D1::Point2F(cx + r * 0.85f, cy + r * 0.22f);
                sink->BeginFigure(pEnd, D2D1_FIGURE_BEGIN_HOLLOW);
                sink->AddArc(D2D1::ArcSegment(
                    pStart, D2D1::SizeF(r * 0.88f, r * 0.88f), 0.0f,
                    D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_LARGE));
                sink->EndFigure(D2D1_FIGURE_END_OPEN);
                sink->Close();
                rt->DrawGeometry(arc.Get(), brush, 1.4f, roundStroke);
            }
        }
    }
    D2D1_POINT_2F tip = D2D1::Point2F(cx + r * 0.78f, cy - r * 0.46f);
    rt->DrawLine(tip, D2D1::Point2F(tip.x - r * 0.04f, tip.y - r * 0.46f), brush, 1.4f, roundStroke);
    rt->DrawLine(tip, D2D1::Point2F(tip.x - r * 0.48f, tip.y + r * 0.06f), brush, 1.4f, roundStroke);
}

void DrawIconFolder(
    ID2D1RenderTarget* rt,
    ID2D1Factory* factory,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    if (factory) {
        ComPtr<ID2D1PathGeometry> geo;
        if (SUCCEEDED(factory->CreatePathGeometry(geo.GetAddressOf()))) {
            ComPtr<ID2D1GeometrySink> sink;
            if (SUCCEEDED(geo->Open(sink.GetAddressOf()))) {
                float x0 = cx - r * 0.92f, x1 = cx + r * 0.92f;
                float y0 = cy - r * 0.72f, y1 = cy + r * 0.72f;
                float tabY = cy - r * 0.34f;
                sink->BeginFigure(D2D1::Point2F(x0, y0), D2D1_FIGURE_BEGIN_HOLLOW);
                sink->AddLine(D2D1::Point2F(x0 + r * 0.64f, y0));
                sink->AddLine(D2D1::Point2F(x0 + r * 0.90f, tabY));
                sink->AddLine(D2D1::Point2F(x1, tabY));
                sink->AddLine(D2D1::Point2F(x1, y1));
                sink->AddLine(D2D1::Point2F(x0, y1));
                sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                sink->Close();
                rt->DrawGeometry(geo.Get(), brush, 1.38f, roundStroke);
                return;
            }
        }
    }
    rt->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx - r * 0.9f, cy - r * 0.55f, cx + r * 0.9f, cy + r * 0.7f), 1.5f, 1.5f), brush, 1.35f);
}

void DrawIconCopy(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    D2D1_RECT_F front = D2D1::RectF(cx - r * 0.36f, cy - r * 0.32f, cx + r * 0.84f, cy + r * 0.88f);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(front, 1.6f, 1.6f), brush, 1.35f);
    float bx0 = cx - r * 0.84f, by0 = cy - r * 0.86f;
    float bx1 = cx + r * 0.32f, by1 = cy + r * 0.32f;
    rt->DrawLine(D2D1::Point2F(bx0, by1), D2D1::Point2F(bx0, by0 + 1.4f), brush, 1.35f, roundStroke);
    rt->DrawLine(D2D1::Point2F(bx0 + 1.4f, by0), D2D1::Point2F(bx1, by0), brush, 1.35f, roundStroke);
}

void DrawIconInfo(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), brush, 1.38f);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy - r * 0.38f), 1.1f, 1.1f), brush);
    rt->DrawLine(D2D1::Point2F(cx, cy - r * 0.05f), D2D1::Point2F(cx, cy + r * 0.48f), brush, 1.45f, roundStroke);
}

void DrawIconPlus(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float halfSize,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    rt->DrawLine(D2D1::Point2F(cx - halfSize, cy), D2D1::Point2F(cx + halfSize, cy), brush, 1.5f, roundStroke);
    rt->DrawLine(D2D1::Point2F(cx, cy - halfSize), D2D1::Point2F(cx, cy + halfSize), brush, 1.5f, roundStroke);
}

void DrawIconPower(
    ID2D1RenderTarget* rt,
    ID2D1Factory* factory,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    if (factory) {
        ComPtr<ID2D1PathGeometry> arc;
        if (SUCCEEDED(factory->CreatePathGeometry(arc.GetAddressOf()))) {
            ComPtr<ID2D1GeometrySink> sink;
            if (SUCCEEDED(arc->Open(sink.GetAddressOf()))) {
                sink->BeginFigure(D2D1::Point2F(cx + r * 0.56f, cy - r * 0.62f), D2D1_FIGURE_BEGIN_HOLLOW);
                sink->AddArc(D2D1::ArcSegment(
                    D2D1::Point2F(cx - r * 0.56f, cy - r * 0.62f),
                    D2D1::SizeF(r * 0.88f, r * 0.88f), 0.0f,
                    D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_LARGE));
                sink->EndFigure(D2D1_FIGURE_END_OPEN);
                sink->Close();
                rt->DrawGeometry(arc.Get(), brush, 1.4f, roundStroke);
            }
        }
    }
    rt->DrawLine(D2D1::Point2F(cx, cy - r * 0.92f), D2D1::Point2F(cx, cy - r * 0.05f), brush, 1.45f, roundStroke);
}

void DrawIconBan(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* roundStroke,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), brush, 1.38f);
    float d = r * 0.68f;
    rt->DrawLine(D2D1::Point2F(cx - d, cy - d), D2D1::Point2F(cx + d, cy + d), brush, 1.38f, roundStroke);
}

void DrawIconLayout(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    float cx, float cy, float r,
    const D2D1_COLOR_F& color) {
    brush->SetColor(color);
    D2D1_RECT_F outer = D2D1::RectF(cx - r * 0.88f, cy - r * 0.78f, cx + r * 0.88f, cy + r * 0.78f);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(outer, 1.8f, 1.8f), brush, 1.35f);
    rt->DrawLine(D2D1::Point2F(outer.left, cy - r * 0.16f), D2D1::Point2F(outer.right, cy - r * 0.16f), brush, 1.25f);
    rt->DrawLine(D2D1::Point2F(cx - r * 0.12f, cy - r * 0.16f), D2D1::Point2F(cx - r * 0.12f, outer.bottom), brush, 1.25f);
}

} // namespace UiDraw
