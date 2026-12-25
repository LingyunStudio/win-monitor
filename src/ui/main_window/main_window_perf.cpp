#include "main_window_internal.h"

using namespace MwInternal;

namespace {

std::wstring FormatCacheSize(uint64_t bytes) {
    if (bytes == 0) return L"-";
    wchar_t buf[32]{};
    if (bytes >= 1024ULL * 1024ULL) {
        double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
        if (std::fabs(mb - std::round(mb)) < 0.05) {
            std::swprintf(buf, 32, L"%.0f MB", mb);
        } else {
            std::swprintf(buf, 32, L"%.1f MB", mb);
        }
    } else {
        std::swprintf(buf, 32, L"%llu KB", static_cast<unsigned long long>(bytes / 1024ULL));
    }
    return buf;
}

std::wstring FormatDiskCapacity(uint64_t bytes) {
    if (bytes == 0) return L"-";
    wchar_t buf[32]{};
    const double gb = static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0);
    if (gb >= 1000.0) {
        std::swprintf(buf, 32, L"%.2f TB", gb / 1024.0);
    } else if (gb >= 100.0) {
        std::swprintf(buf, 32, L"%.0f GB", gb);
    } else {
        std::swprintf(buf, 32, L"%.1f GB", gb);
    }
    return buf;
}

std::wstring FormatLinkSpeed(uint64_t bps) {
    if (bps == 0 || bps == UINT64_MAX) return L"-";
    wchar_t buf[32]{};
    if (bps >= 1000000000ULL) {
        double g = static_cast<double>(bps) / 1000000000.0;
        if (std::fabs(g - std::round(g)) < 0.05) std::swprintf(buf, 32, L"%.0f Gbps", g);
        else std::swprintf(buf, 32, L"%.1f Gbps", g);
    } else if (bps >= 1000000ULL) {
        std::swprintf(buf, 32, L"%llu Mbps", static_cast<unsigned long long>(bps / 1000000ULL));
    } else {
        std::swprintf(buf, 32, L"%llu Kbps", static_cast<unsigned long long>(bps / 1000ULL));
    }
    return buf;
}

std::wstring FormatUptimeDdHhMmSs(uint64_t totalSec) {
    uint64_t days = totalSec / 86400ULL;
    uint64_t hrs  = (totalSec % 86400ULL) / 3600ULL;
    uint64_t mins = (totalSec % 3600ULL) / 60ULL;
    uint64_t secs = totalSec % 60ULL;
    wchar_t buf[48]{};
    std::swprintf(buf, 48, L"%llu:%02llu:%02llu:%02llu",
                  static_cast<unsigned long long>(days),
                  static_cast<unsigned long long>(hrs),
                  static_cast<unsigned long long>(mins),
                  static_cast<unsigned long long>(secs));
    return buf;
}

void ComputeCoreGridDims(uint32_t cores, uint32_t& outRows, uint32_t& outCols) noexcept {
    if (cores <= 1)       { outRows = 1; outCols = 1; }
    else if (cores == 2)  { outRows = 1; outCols = 2; }
    else if (cores <= 4)  { outRows = 2; outCols = 2; }
    else if (cores <= 6)  { outRows = 2; outCols = 3; }
    else if (cores <= 8)  { outRows = 2; outCols = 4; }
    else if (cores <= 12) { outRows = 3; outCols = 4; }
    else if (cores <= 16) { outRows = 4; outCols = 4; }
    else if (cores <= 20) { outRows = 4; outCols = 5; }
    else if (cores <= 24) { outRows = 4; outCols = 6; }
    else if (cores <= 32) { outRows = 4; outCols = 8; }
    else {
        outCols = static_cast<uint32_t>(std::ceil(std::sqrt(static_cast<double>(cores) * 1.6)));
        outRows = (cores + outCols - 1) / outCols;
    }
}

void DrawCleanHistoryCurve(
    ID2D1Factory* factory,
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* stroke,
    const D2D1_RECT_F& rc,
    const std::array<float, 60>& history,
    size_t headIdx,
    uint32_t tickCount,
    float maxScale,
    const D2D1_COLOR_F& color,
    float fillAlpha,
    float strokeWidth = 1.45f) {
    const float w = rc.right - rc.left;
    const float h = rc.bottom - rc.top;
    if (tickCount == 0 || w < 6.0f || h < 6.0f || !factory || !rt || !brush) return;

    float peak = maxScale;
    if (peak <= 0.0f) {
        peak = 0.25f;
        for (float v : history) {
            if (v > peak) peak = v;
        }
        peak *= 1.18f;
    }

    const size_t N = history.size();
    const size_t first = N - std::min<size_t>(tickCount, N);
    std::array<D2D1_POINT_2F, 60> pts{};
    size_t ptCount = 0;
    for (size_t i = first; i < N; ++i) {
        float val = history[(headIdx + i) % N];
        float norm = std::clamp(val / peak, 0.0f, 1.0f);
        float px = rc.left + (static_cast<float>(i) / static_cast<float>(N - 1)) * w;
        float py = rc.bottom - norm * (h - 2.0f) - 0.5f;
        pts[ptCount++] = D2D1::Point2F(px, py);
    }
    if (ptCount < 2) return;

    ComPtr<ID2D1PathGeometry> linePath;
    ComPtr<ID2D1GeometrySink> lineSink;
    if (FAILED(factory->CreatePathGeometry(linePath.GetAddressOf())) ||
        FAILED(linePath->Open(lineSink.GetAddressOf()))) {
        return;
    }

    const bool doFill = (fillAlpha > 0.005f);
    ComPtr<ID2D1PathGeometry> fillPath;
    ComPtr<ID2D1GeometrySink> fillSink;
    if (doFill) {
        if (SUCCEEDED(factory->CreatePathGeometry(fillPath.GetAddressOf())) &&
            SUCCEEDED(fillPath->Open(fillSink.GetAddressOf()))) {
            fillSink->BeginFigure(D2D1::Point2F(pts[0].x, rc.bottom), D2D1_FIGURE_BEGIN_FILLED);
            fillSink->AddLine(pts[0]);
        }
    }

    lineSink->BeginFigure(pts[0], D2D1_FIGURE_BEGIN_HOLLOW);
    UiDraw::AddSmoothMonotoneBezier(
        lineSink.Get(), pts.data(), ptCount, rc.top + 0.5f, rc.bottom,
        fillSink ? fillSink.Get() : nullptr);
    lineSink->EndFigure(D2D1_FIGURE_END_OPEN);
    lineSink->Close();

    if (fillSink) {
        fillSink->AddLine(D2D1::Point2F(pts[ptCount - 1].x, rc.bottom));
        fillSink->EndFigure(D2D1_FIGURE_END_CLOSED);
        fillSink->Close();
        D2D1_COLOR_F fc = color;
        fc.a = fillAlpha;
        brush->SetColor(fc);
        rt->FillGeometry(fillPath.Get(), brush);
    }
    brush->SetColor(color);
    rt->DrawGeometry(linePath.Get(), brush, strokeWidth, stroke);
}

} // namespace

void MainWindow::RenderPerformanceView(float contentL, float W, float viewTop, float viewBottom) {
    using S = I18n::S;
    const float padR = 14.0f;
    const float splitGap = 10.0f;
    const float totalW = std::max(400.0f, W - contentL - padR);
    const float railW = std::clamp(std::round(totalW * 0.235f), 202.0f, 244.0f);

    D2D1_RECT_F rcRail = D2D1::RectF(contentL, viewTop, contentL + railW, viewBottom);
    D2D1_RECT_F rcDetail = D2D1::RectF(rcRail.right + splitGap, viewTop, W - padR, viewBottom);

    UiDraw::DrawSurfaceCard(rt_, brush_.Get(), rcRail, 11.0f, theme_, true);
    UiDraw::DrawSurfaceCard(rt_, brush_.Get(), rcDetail, 11.0f, theme_, true);

    rcPerfCpuModeBtns_ = {};
    perfRailHits_.clear();

    // Build ordered hardware device list for left selector rail
    struct RailEntry {
        PerfDeviceKind kind = PerfDeviceKind::Cpu;
        uint32_t       index = 0;
        uint64_t       luid = 0;
        std::wstring   title;
        std::wstring   sub1;
        std::wstring   sub2;
        D2D1_COLOR_F   color{};
        const std::array<float, 60>* histA = nullptr;
        const std::array<float, 60>* histB = nullptr;
        float          maxScale = 100.0f;
    };
    std::vector<RailEntry> entries;
    entries.reserve(2 + sysSnap_.disks.size() + std::max<size_t>(1, sysSnap_.netAdapters.size()) + sysSnap_.gpus.size());

    // 1. CPU
    {
        RailEntry e{};
        e.kind = PerfDeviceKind::Cpu;
        e.title = L"CPU";
        wchar_t s1[64]{};
        if (sysSnap_.cpuCurrentGhz > 0.05) {
            std::swprintf(s1, 64, L"%s  %.2f GHz",
                          FormatPercent(sysSnap_.totalCpuPercent, false).c_str(),
                          sysSnap_.cpuCurrentGhz);
        } else {
            std::swprintf(s1, 64, L"%s", FormatPercent(sysSnap_.totalCpuPercent, settings_.showDecimals).c_str());
        }
        e.sub1 = s1;
        e.color = theme_.chartBlue;
        e.histA = &histCpu_;
        e.maxScale = 100.0f;
        entries.push_back(std::move(e));
    }

    // 2. Memory
    {
        RailEntry e{};
        e.kind = PerfDeviceKind::Memory;
        e.title = I18n::Tr(S::OvMemShort);
        wchar_t s1[64]{};
        const double usedGb  = static_cast<double>(sysSnap_.memUsedBytes) / (1024.0 * 1024.0 * 1024.0);
        const double totalGb = static_cast<double>(sysSnap_.memTotalBytes) / (1024.0 * 1024.0 * 1024.0);
        std::swprintf(s1, 64, L"%.1f/%.1f GB (%.0f%%)", usedGb, totalGb, sysSnap_.memUsagePercent);
        e.sub1 = s1;
        e.color = theme_.purple;
        e.histA = &histMem_;
        e.maxScale = 100.0f;
        entries.push_back(std::move(e));
    }

    // 3. Each Physical Disk
    for (const auto& d : sysSnap_.disks) {
        RailEntry e{};
        e.kind  = PerfDeviceKind::Disk;
        e.index = d.driveIndex;
        wchar_t tBuf[96]{};
        if (!d.driveLetters.empty()) {
            std::swprintf(tBuf, 96, I18n::Tr(S::PerfRailDiskFmt), d.driveIndex, d.driveLetters.c_str());
        } else {
            std::swprintf(tBuf, 96, I18n::Tr(S::PerfRailDiskNoLFmt), d.driveIndex);
        }
        e.title = tBuf;
        e.sub1  = d.mediaTypeTag.empty() ? d.modelName : d.mediaTypeTag;
        e.sub2  = FormatPercent(d.activePercent, false);
        e.color = theme_.green;
        e.maxScale = 100.0f;
        for (const auto& hd : histDisks_) {
            if (hd.driveIndex == d.driveIndex) {
                e.histA = &hd.active;
                break;
            }
        }
        entries.push_back(std::move(e));
    }

    // 4. Each Active Network Adapter (fallback to aggregate if none enumerated)
    if (!sysSnap_.netAdapters.empty()) {
        for (size_t ni = 0; ni < sysSnap_.netAdapters.size(); ++ni) {
            const auto& nic = sysSnap_.netAdapters[ni];
            RailEntry e{};
            e.kind  = PerfDeviceKind::Network;
            e.index = static_cast<uint32_t>(ni);
            e.luid  = nic.luid;
            e.title = nic.friendlyName.empty()
                ? I18n::Tr(nic.isWifi ? S::PerfNetWifi : S::PerfNetEthernet)
                : nic.friendlyName;
            e.sub1  = nic.description.empty() ? e.title : nic.description;
            wchar_t s2[96]{};
            std::swprintf(s2, 96, L"↑ %s  ↓ %s",
                          FormatCompactRate(nic.sendBytesPerSec, settings_.netUnitMode).c_str(),
                          FormatCompactRate(nic.recvBytesPerSec, settings_.netUnitMode).c_str());
            e.sub2  = s2;
            e.color = theme_.amber;
            e.maxScale = 0.0f;
            for (const auto& hn : histNics_) {
                if (hn.luid == nic.luid) {
                    e.histA = &hn.recvMb;
                    e.histB = &hn.sendMb;
                    break;
                }
            }
            entries.push_back(std::move(e));
        }
    } else {
        RailEntry e{};
        e.kind  = PerfDeviceKind::Network;
        e.title = I18n::Tr(S::PerfNetEthernet);
        wchar_t s1[96]{};
        std::swprintf(s1, 96, L"↑ %s  ↓ %s",
                      FormatCompactRate(sysSnap_.netSendBytesPerSec, settings_.netUnitMode).c_str(),
                      FormatCompactRate(sysSnap_.netRecvBytesPerSec, settings_.netUnitMode).c_str());
        e.sub1  = s1;
        e.color = theme_.amber;
        e.histA = &histNetDown_;
        e.histB = &histNetUp_;
        e.maxScale = 0.0f;
        entries.push_back(std::move(e));
    }

    // 5. Each Hardware GPU
    for (const auto& g : sysSnap_.gpus) {
        RailEntry e{};
        e.kind  = PerfDeviceKind::Gpu;
        e.index = g.adapterIndex;
        wchar_t tBuf[32]{};
        std::swprintf(tBuf, 32, L"GPU %u", g.adapterIndex);
        e.title = tBuf;
        e.sub1  = g.name;
        e.sub2  = FormatPercent(g.usagePercent, false);
        e.color = theme_.cyan;
        e.maxScale = 100.0f;
        for (const auto& hg : histGpus_) {
            if (hg.adapterIndex == g.adapterIndex) {
                e.histA = &hg.usage;
                break;
            }
        }
        entries.push_back(std::move(e));
    }

    // Validate current selection exists in entries
    int activeEntryIdx = -1;
    for (size_t i = 0; i < entries.size(); ++i) {
        const auto& e = entries[i];
        if (e.kind != perfSelKind_) continue;
        if (e.kind == PerfDeviceKind::Cpu || e.kind == PerfDeviceKind::Memory) {
            activeEntryIdx = static_cast<int>(i);
            break;
        }
        if (e.kind == PerfDeviceKind::Network) {
            if ((perfSelNetLuid_ != 0 && e.luid == perfSelNetLuid_) ||
                (perfSelNetLuid_ == 0 && e.index == perfSelIndex_)) {
                activeEntryIdx = static_cast<int>(i);
                break;
            }
        } else if (e.index == perfSelIndex_) {
            activeEntryIdx = static_cast<int>(i);
            break;
        }
    }
    if (activeEntryIdx < 0) {
        activeEntryIdx = 0;
        perfSelKind_   = PerfDeviceKind::Cpu;
        perfSelIndex_  = 0;
        perfSelNetLuid_ = 0;
    }

    // ==================== Render Left Selector Rail ====================
    rcPerfRailViewport_ = D2D1::RectF(rcRail.left + 2.0f, rcRail.top + 6.0f, rcRail.right - 2.0f, rcRail.bottom - 6.0f);
    const float itemH = 58.0f;
    const float itemGap = 3.0f;
    const float railContentH = static_cast<float>(entries.size()) * itemH +
                               static_cast<float>(entries.empty() ? 0 : entries.size() - 1) * itemGap + 8.0f;
    const float railViewH = std::max(1.0f, rcPerfRailViewport_.bottom - rcPerfRailViewport_.top);
    perfRailMaxScrollY_ = std::max(0.0f, railContentH - railViewH);
    perfRailScrollY_    = std::clamp(perfRailScrollY_, 0.0f, perfRailMaxScrollY_);

    rt_->PushAxisAlignedClip(rcPerfRailViewport_, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    float ry = rcPerfRailViewport_.top + 4.0f - perfRailScrollY_;
    const float rPadX = 6.0f;
    const float rRightPad = (perfRailMaxScrollY_ > 1.0f) ? 10.0f : 6.0f;

    for (size_t i = 0; i < entries.size(); ++i) {
        const auto& e = entries[i];
        D2D1_RECT_F rcItem = D2D1::RectF(rcRail.left + rPadX, ry, rcRail.right - rRightPad, ry + itemH);
        perfRailHits_.push_back({ e.kind, e.index, e.luid, IntersectRectF(rcItem, rcPerfRailViewport_) });

        if (rcItem.bottom >= rcPerfRailViewport_.top && rcItem.top <= rcPerfRailViewport_.bottom) {
            const bool isSel = (static_cast<int>(i) == activeEntryIdx);
            const bool isHov = (static_cast<int>(i) == perfHoveredRailIdx_);

            if (isSel) {
                brush_->SetColor(theme_.bgRowSelected);
                rt_->FillRoundedRectangle(D2D1::RoundedRect(rcItem, 7.5f, 7.5f), brush_.Get());
                D2D1_COLOR_F sb = e.color;
                sb.a = theme_.isDark ? 0.34f : 0.22f;
                brush_->SetColor(sb);
                rt_->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rcItem), 7.5f, 7.5f), brush_.Get(), 1.0f);
                brush_->SetColor(e.color);
                rt_->FillRoundedRectangle(D2D1::RoundedRect(
                    D2D1::RectF(rcItem.left + 2.5f, rcItem.top + 13.0f, rcItem.left + 5.0f, rcItem.bottom - 13.0f),
                    1.25f, 1.25f), brush_.Get());
            } else if (isHov) {
                brush_->SetColor(theme_.bgRowHover);
                rt_->FillRoundedRectangle(D2D1::RoundedRect(rcItem, 7.5f, 7.5f), brush_.Get());
            }

            // Mini 60s sparkline thumbnail box (56x38 DIP)
            D2D1_RECT_F rcThumb = D2D1::RectF(rcItem.left + 9.0f, ry + 10.0f, rcItem.left + 65.0f, ry + 48.0f);
            D2D1_COLOR_F thumbBg = theme_.isDark ? ColorHex(0xFFFFFF, 0.025f) : ColorHex(0x0F172A, 0.020f);
            brush_->SetColor(thumbBg);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcThumb, 3.5f, 3.5f), brush_.Get());

            UiDraw::DrawHairlineH(rt_, brush_.Get(), rcThumb.left + 1.0f, rcThumb.right - 1.0f,
                                  (rcThumb.top + rcThumb.bottom) * 0.5f, theme_.borderSubtle);

            if (e.histA) {
                rt_->PushAxisAlignedClip(rcThumb, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
                float dynMax = e.maxScale;
                if (dynMax <= 0.0f && e.histB) {
                    dynMax = 0.25f;
                    for (float v : *e.histA) if (v > dynMax) dynMax = v;
                    for (float v : *e.histB) if (v > dynMax) dynMax = v;
                    dynMax *= 1.18f;
                }
                DrawCleanHistoryCurve(d2dFactory_.Get(), rt_, brush_.Get(), roundStroke_.Get(),
                                      rcThumb, *e.histA, histHead_, tickCounter_, dynMax, e.color, 0.20f, 1.25f);
                if (e.histB) {
                    D2D1_COLOR_F secCol = e.color;
                    secCol.a = 0.65f;
                    DrawCleanHistoryCurve(d2dFactory_.Get(), rt_, brush_.Get(), roundStroke_.Get(),
                                          rcThumb, *e.histB, histHead_, tickCounter_, dynMax, secCol, 0.08f, 1.1f);
                }
                rt_->PopAxisAlignedClip();
            }

            D2D1_COLOR_F tBrd = isSel ? e.color : theme_.borderStrong;
            if (isSel) tBrd.a = theme_.isDark ? 0.55f : 0.45f;
            brush_->SetColor(tBrd);
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rcThumb), 3.5f, 3.5f), brush_.Get(), 1.0f);

            // Title + 1 or 2 subtitle lines
            const float txL = rcThumb.right + 9.0f;
            const float txR = rcItem.right - 6.0f;
            const bool twoSubs = !e.sub2.empty();
            if (fmtGroupName_ && txR > txL + 16.0f) {
                fmtGroupName_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtGroupName_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textPrimary);
                rt_->DrawTextW(e.title.c_str(), static_cast<UINT32>(e.title.size()), fmtGroupName_.Get(),
                               D2D1::RectF(txL, twoSubs ? (ry + 6.0f) : (ry + 11.0f), txR, twoSubs ? (ry + 24.0f) : (ry + 30.0f)),
                               brush_.Get());
            }
            if (fmtCardSub_ && txR > txL + 16.0f) {
                fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textSecondary);
                rt_->DrawTextW(e.sub1.c_str(), static_cast<UINT32>(e.sub1.size()), fmtCardSub_.Get(),
                               D2D1::RectF(txL, twoSubs ? (ry + 23.5f) : (ry + 30.0f), txR, twoSubs ? (ry + 38.5f) : (ry + 48.0f)),
                               brush_.Get());
                if (twoSubs) {
                    brush_->SetColor(theme_.textMuted);
                    rt_->DrawTextW(e.sub2.c_str(), static_cast<UINT32>(e.sub2.size()), fmtCardSub_.Get(),
                                   D2D1::RectF(txL, ry + 38.0f, txR, ry + 53.0f), brush_.Get());
                }
            }
        }
        ry += itemH + itemGap;
    }
    rt_->PopAxisAlignedClip();

    if (perfRailMaxScrollY_ > 1.0f) {
        float trackTop = rcPerfRailViewport_.top + 4.0f;
        float trackBot = rcPerfRailViewport_.bottom - 4.0f;
        float trackH   = std::max(16.0f, trackBot - trackTop);
        float thumbH   = std::clamp((railViewH / railContentH) * trackH, 24.0f, trackH);
        float thumbY   = trackTop + (perfRailScrollY_ / perfRailMaxScrollY_) * (trackH - thumbH);
        brush_->SetColor(theme_.borderStrong);
        rt_->FillRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(rcRail.right - 5.5f, thumbY, rcRail.right - 2.5f, thumbY + thumbH), 1.5f, 1.5f),
            brush_.Get());
    }

    // ==================== Render Right Detail Pane ====================
    ID2D1StrokeStyle* dashStroke = dashStroke_.Get();

    const float dxL = rcDetail.left + 18.0f;
    const float dxR = rcDetail.right - 18.0f;
    const float detailH = rcDetail.bottom - rcDetail.top;
    const bool compactH = (detailH < 470.0f);
    const float bottomZoneH = compactH ? 148.0f : 174.0f;
    const float chartTop = rcDetail.top + 68.0f;
    const float chartBot = std::max(chartTop + 96.0f, rcDetail.bottom - bottomZoneH);

    auto drawHeader = [&](const std::wstring& bigTitle, const std::wstring& modelRight) {
        if (fmtCardValue_) {
            fmtCardValue_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtCardValue_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textPrimary);
            rt_->DrawTextW(bigTitle.c_str(), static_cast<UINT32>(bigTitle.size()), fmtCardValue_.Get(),
                           D2D1::RectF(dxL, rcDetail.top + 10.0f, dxL + 280.0f, rcDetail.top + 42.0f), brush_.Get());
        }
        if (fmtGroupName_ && !modelRight.empty()) {
            fmtGroupName_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            fmtGroupName_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textSecondary);
            rt_->DrawTextW(modelRight.c_str(), static_cast<UINT32>(modelRight.size()), fmtGroupName_.Get(),
                           D2D1::RectF(dxL + 160.0f, rcDetail.top + 12.0f, dxR, rcDetail.top + 42.0f), brush_.Get());
        }
    };

    auto drawOscilloscopeWell = [&](const D2D1_RECT_F& rc, const D2D1_COLOR_F& tintCol, int hDivs = 4, int vDivs = 6) {
        D2D1_COLOR_F wellBg = theme_.isDark ? ColorHex(0xFFFFFF, 0.020f) : ColorHex(0x0F172A, 0.015f);
        brush_->SetColor(wellBg);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 4.5f, 4.5f), brush_.Get());

        for (int g = 1; g < hDivs; ++g) {
            float gy = UiDraw::SnapPx(rc.top + (rc.bottom - rc.top) * (static_cast<float>(g) / static_cast<float>(hDivs)));
            D2D1_COLOR_F gc = theme_.borderSubtle;
            gc.a *= 0.80f;
            brush_->SetColor(gc);
            rt_->DrawLine(D2D1::Point2F(rc.left + 1.0f, gy), D2D1::Point2F(rc.right - 1.0f, gy),
                          brush_.Get(), 1.0f, dashStroke);
        }
        for (int g = 1; g < vDivs; ++g) {
            float gx = UiDraw::SnapPx(rc.left + (rc.right - rc.left) * (static_cast<float>(g) / static_cast<float>(vDivs)));
            D2D1_COLOR_F gc = theme_.borderSubtle;
            gc.a *= 0.50f;
            brush_->SetColor(gc);
            rt_->DrawLine(D2D1::Point2F(gx, rc.top + 1.0f), D2D1::Point2F(gx, rc.bottom - 1.0f), brush_.Get(), 1.0f);
        }

        D2D1_COLOR_F brd = tintCol;
        brd.a = theme_.isDark ? 0.28f : 0.22f;
        brush_->SetColor(brd);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rc), 4.5f, 4.5f), brush_.Get(), 1.0f);
    };

    auto drawSubCaptionRow = [&](float y0, const wchar_t* leftCap, const std::wstring& rightScale, float rightOffset = 0.0f) {
        if (fmtCardSub_) {
            fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textMuted);
            rt_->DrawTextW(leftCap, static_cast<UINT32>(std::wcslen(leftCap)), fmtCardSub_.Get(),
                           D2D1::RectF(dxL, y0, dxR - 100.0f, y0 + 18.0f), brush_.Get());
            if (!rightScale.empty()) {
                fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                rt_->DrawTextW(rightScale.c_str(), static_cast<UINT32>(rightScale.size()), fmtCardSub_.Get(),
                               D2D1::RectF(dxL + 100.0f, y0, dxR - rightOffset, y0 + 18.0f), brush_.Get());
            }
        }
    };

    // Helpers for Win11 bottom 2-zone metrics (Left: Live KPI blocks, Right: Static hardware key-value specs)
    const float botTop = chartBot + (compactH ? 10.0f : 14.0f);
    const float splitX = dxL + (dxR - dxL) * 0.52f;

    auto drawKpiBlock = [&](float x, float y, float w, const wchar_t* label, const std::wstring& val, bool large) {
        if (fmtCardSub_) {
            fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
            brush_->SetColor(theme_.textMuted);
            rt_->DrawTextW(label, static_cast<UINT32>(std::wcslen(label)), fmtCardSub_.Get(),
                           D2D1::RectF(x, y, x + w, y + 16.0f), brush_.Get());
        }
        IDWriteTextFormat* vf = large ? fmtCardValue_.Get() : fmtPageTitle_.Get();
        if (vf && !large && MeasureTextWidthDip(val, vf, w + 120.0f) > std::max(24.0f, w - 4.0f)) {
            vf = fmtGroupName_.Get();
        }
        if (vf) {
            vf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            vf->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
            brush_->SetColor(theme_.textPrimary);
            rt_->DrawTextW(val.c_str(), static_cast<UINT32>(val.size()), vf,
                           D2D1::RectF(x, y + (large ? 16.0f : (vf == fmtGroupName_.Get() ? 18.5f : 15.0f)),
                                       x + w, y + (large ? 46.0f : 40.0f)), brush_.Get());
        }
    };

    struct SpecPair {
        const wchar_t* key;
        std::wstring   val;
    };
    auto drawSpecTable = [&](std::initializer_list<SpecPair> rows) {
        const float keyL = splitX + 12.0f;
        const float keyR = keyL + (I18n::ActiveLangIndex() == 2 ? 124.0f : 112.0f);
        const float valL = keyR + 6.0f;
        const float rowStep = compactH ? 17.0f : 19.2f;
        float sy = botTop;
        for (const auto& r : rows) {
            if (r.val.empty() || sy + 15.0f > rcDetail.bottom - 4.0f) continue;
            if (fmtCardSub_) {
                fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textMuted);
                std::wstring kCol = std::wstring(r.key) + L":";
                rt_->DrawTextW(kCol.c_str(), static_cast<UINT32>(kCol.size()), fmtCardSub_.Get(),
                               D2D1::RectF(keyL, sy, keyR, sy + 17.0f), brush_.Get());
            }
            if (fmtChildName_) {
                fmtChildName_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtChildName_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textPrimary);
                rt_->DrawTextW(r.val.c_str(), static_cast<UINT32>(r.val.size()), fmtChildName_.Get(),
                               D2D1::RectF(valL, sy, dxR, sy + 17.0f), brush_.Get());
            }
            sy += rowStep;
        }
    };

    // ==================== 1. CPU Detail View ====================
    if (perfSelKind_ == PerfDeviceKind::Cpu) {
        drawHeader(L"CPU", collector_.GetCpuBrandString());

        // CPU Graph Mode Segmented Toggle: [ 逻辑处理器 | 总体利用率 ]
        float toggleReserve = 0.0f;
        if (sysSnap_.logicalCoreCount > 1 && fmtBadge_) {
            const wchar_t* m0 = I18n::Tr(S::PerfViewCores);
            const wchar_t* m1 = I18n::Tr(S::PerfViewOverall);
            const float w0 = std::ceil(MeasureTextWidthDip(m0, fmtBadge_.Get(), 120.0f)) + 16.0f;
            const float w1 = std::ceil(MeasureTextWidthDip(m1, fmtBadge_.Get(), 120.0f)) + 16.0f;
            const float trackW = w0 + w1 + 4.0f;
            D2D1_RECT_F rcTrack = D2D1::RectF(dxR - 44.0f - trackW, rcDetail.top + 45.0f, dxR - 44.0f, rcDetail.top + 65.0f);
            toggleReserve = trackW + 52.0f;

            brush_->SetColor(theme_.bgInput);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcTrack, 5.5f, 5.5f), brush_.Get());
            brush_->SetColor(theme_.borderSubtle);
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rcTrack), 5.5f, 5.5f), brush_.Get(), 1.0f);

            rcPerfCpuModeBtns_[0] = D2D1::RectF(rcTrack.left + 2.0f, rcTrack.top + 1.5f, rcTrack.left + 2.0f + w0, rcTrack.bottom - 1.5f);
            rcPerfCpuModeBtns_[1] = D2D1::RectF(rcPerfCpuModeBtns_[0].right, rcTrack.top + 1.5f, rcTrack.right - 2.0f, rcTrack.bottom - 1.5f);
            const wchar_t* lbls[2] = { m0, m1 };
            for (int b = 0; b < 2; ++b) {
                const bool act = (b == 0) ? perfCpuPerCoreGrid_ : !perfCpuPerCoreGrid_;
                const bool hov = (perfHoveredModeBtn_ == b);
                if (act) {
                    brush_->SetColor(theme_.isDark ? theme_.bgElevated : theme_.bgSurface);
                    rt_->FillRoundedRectangle(D2D1::RoundedRect(rcPerfCpuModeBtns_[b], 4.0f, 4.0f), brush_.Get());
                    brush_->SetColor(theme_.borderSubtle);
                    rt_->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rcPerfCpuModeBtns_[b]), 4.0f, 4.0f), brush_.Get(), 1.0f);
                } else if (hov) {
                    brush_->SetColor(theme_.bgRowHover);
                    rt_->FillRoundedRectangle(D2D1::RoundedRect(rcPerfCpuModeBtns_[b], 4.0f, 4.0f), brush_.Get());
                }
                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(act ? theme_.textPrimary : theme_.textSecondary);
                rt_->DrawTextW(lbls[b], static_cast<UINT32>(std::wcslen(lbls[b])), fmtBadge_.Get(), rcPerfCpuModeBtns_[b], brush_.Get());
            }
        }
        (void)toggleReserve;
        drawSubCaptionRow(rcDetail.top + 46.0f, I18n::Tr(S::Perf60SecUtil), L"100%");

        if (perfCpuPerCoreGrid_ && sysSnap_.logicalCoreCount > 1 && !histCores_.empty()) {
            const uint32_t cores = std::min<uint32_t>(sysSnap_.logicalCoreCount, static_cast<uint32_t>(histCores_.size()));
            uint32_t rows = 1, cols = 1;
            ComputeCoreGridDims(cores, rows, cols);

            const float gap = (cores > 16) ? 4.0f : 6.0f;
            const float gridW = dxR - dxL;
            const float gridH = chartBot - chartTop;
            const float cellW = std::max(16.0f, (gridW - gap * static_cast<float>(cols - 1)) / static_cast<float>(cols));
            const float cellH = std::max(16.0f, (gridH - gap * static_cast<float>(rows - 1)) / static_cast<float>(rows));

            for (uint32_t c = 0; c < cores; ++c) {
                uint32_t rIdx = c / cols;
                uint32_t cIdx = c % cols;
                float cx0 = dxL + static_cast<float>(cIdx) * (cellW + gap);
                float cy0 = chartTop + static_cast<float>(rIdx) * (cellH + gap);
                D2D1_RECT_F rcCell = D2D1::RectF(cx0, cy0, cx0 + cellW, cy0 + cellH);

                drawOscilloscopeWell(rcCell, theme_.chartBlue, (cellH >= 52.0f) ? 4 : 2, (cellW >= 90.0f) ? 4 : 2);
                rt_->PushAxisAlignedClip(rcCell, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
                DrawCleanHistoryCurve(d2dFactory_.Get(), rt_, brush_.Get(), roundStroke_.Get(),
                                      rcCell, histCores_[c], histHead_, tickCounter_, 100.0f,
                                      theme_.chartBlue, 0.18f, 1.35f);
                rt_->PopAxisAlignedClip();

                if (fmtBadge_ && cellH >= 38.0f && cellW >= 58.0f) {
                    const double pct = (c < sysSnap_.perCoreCpuPercent.size()) ? sysSnap_.perCoreCpuPercent[c] : 0.0;
                    wchar_t cTag[24]{};
                    std::swprintf(cTag, 24, L"CPU %u", c);
                    fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                    fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
                    D2D1_COLOR_F tagCol = theme_.textMuted;
                    tagCol.a = 0.72f;
                    brush_->SetColor(tagCol);
                    rt_->DrawTextW(cTag, static_cast<UINT32>(std::wcslen(cTag)), fmtBadge_.Get(),
                                   D2D1::RectF(cx0 + 5.0f, cy0 + 3.0f, cx0 + cellW * 0.58f, cy0 + 18.0f), brush_.Get());

                    if (cellW >= 82.0f) {
                        std::wstring pStr = FormatPercent(pct, false);
                        fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                        D2D1_COLOR_F pCol = (pct >= 85.0) ? theme_.red : theme_.textSecondary;
                        pCol.a = 0.85f;
                        brush_->SetColor(pCol);
                        rt_->DrawTextW(pStr.c_str(), static_cast<UINT32>(pStr.size()), fmtBadge_.Get(),
                                       D2D1::RectF(cx0 + cellW * 0.52f, cy0 + 3.0f, rcCell.right - 5.0f, cy0 + 18.0f), brush_.Get());
                    }
                }
            }
        } else {
            D2D1_RECT_F rcPlot = D2D1::RectF(dxL, chartTop, dxR, chartBot);
            drawOscilloscopeWell(rcPlot, theme_.chartBlue, 4, 6);
            DrawSparkline(rcPlot, histCpu_, histHead_, 100.0f, theme_.chartBlue, 0.18f);
            D2D1_COLOR_F kCol = theme_.chartBlue;
            kCol.a = 0.55f;
            DrawCleanHistoryCurve(d2dFactory_.Get(), rt_, brush_.Get(), roundStroke_.Get(),
                                  rcPlot, histCpuKernel_, histHead_, tickCounter_, 100.0f, kCol, 0.10f, 1.2f);
        }

        // Bottom Left KPIs (Utilization, Speed, Processes, Threads, Handles, Up time)
        const float leftW = splitX - dxL;
        const float col3W = leftW / 3.0f;
        wchar_t spdBuf[32]{};
        std::swprintf(spdBuf, 32, L"%.2f GHz", sysSnap_.cpuCurrentGhz);
        drawKpiBlock(dxL,               botTop, 118.0f, I18n::Tr(S::PerfLblUtilization), FormatPercent(sysSnap_.totalCpuPercent, false), true);
        drawKpiBlock(dxL + col3W * 1.1f, botTop, 150.0f, I18n::Tr(S::PerfLblSpeed), spdBuf, true);

        const float r2Y = botTop + (compactH ? 46.0f : 52.0f);
        drawKpiBlock(dxL,               r2Y, col3W - 4.0f, I18n::Tr(S::PerfLblProcesses), std::to_wstring(sysSnap_.totalProcesses), false);
        drawKpiBlock(dxL + col3W,       r2Y, col3W - 4.0f, I18n::Tr(S::PerfLblThreads),   std::to_wstring(sysSnap_.totalThreads),   false);
        drawKpiBlock(dxL + col3W * 2.0f, r2Y, col3W,        I18n::Tr(S::PerfLblHandles),   std::to_wstring(sysSnap_.totalHandles),   false);

        const float r3Y = r2Y + (compactH ? 42.0f : 48.0f);
        drawKpiBlock(dxL, r3Y, leftW, I18n::Tr(S::PerfLblUptime), FormatUptimeDdHhMmSs(sysSnap_.uptimeSeconds), false);

        // Bottom Right Static Hardware Spec Table
        const auto& cs = collector_.GetCpuSpecs();
        wchar_t baseBuf[32]{};
        if (cs.baseSpeedMhz > 0) {
            std::swprintf(baseBuf, 32, L"%.2f GHz", static_cast<double>(cs.baseSpeedMhz) / 1000.0);
        }
        drawSpecTable({
            { I18n::Tr(S::PerfSpecBaseSpeed), baseBuf },
            { I18n::Tr(S::PerfSpecSockets),   std::to_wstring(cs.sockets) },
            { I18n::Tr(S::PerfSpecCores),     std::to_wstring(cs.physicalCores) },
            { I18n::Tr(S::PerfSpecLogical),   std::to_wstring(sysSnap_.logicalCoreCount > 0 ? sysSnap_.logicalCoreCount : cs.logicalProcessors) },
            { I18n::Tr(S::PerfSpecVirt),      I18n::Tr(cs.virtualizationEnabled ? S::StEnabled : S::StDisabled) },
            { I18n::Tr(S::PerfSpecL1),        FormatCacheSize(cs.l1CacheBytes) },
            { I18n::Tr(S::PerfSpecL2),        FormatCacheSize(cs.l2CacheBytes) },
            { I18n::Tr(S::PerfSpecL3),        FormatCacheSize(cs.l3CacheBytes) }
        });
        return;
    }

    // ==================== 2. Memory Detail View ====================
    if (perfSelKind_ == PerfDeviceKind::Memory) {
        const std::wstring totalMemStr = FormatBytesMemory(sysSnap_.memTotalBytes);
        drawHeader(I18n::Tr(S::MetricMem), totalMemStr);
        drawSubCaptionRow(rcDetail.top + 46.0f, I18n::Tr(S::Perf60SecMem), totalMemStr);

        const float compReserve = 46.0f;
        D2D1_RECT_F rcPlot = D2D1::RectF(dxL, chartTop, dxR, std::max(chartTop + 60.0f, chartBot - compReserve));
        drawOscilloscopeWell(rcPlot, theme_.purple, 4, 6);
        DrawSparkline(rcPlot, histMem_, histHead_, 100.0f, theme_.purple, 0.20f);

        // Memory Composition Bar
        const float compLblY = rcPlot.bottom + 6.0f;
        if (fmtCardSub_) {
            fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textMuted);
            const wchar_t* cCap = I18n::Tr(S::PerfMemComposition);
            rt_->DrawTextW(cCap, static_cast<UINT32>(std::wcslen(cCap)), fmtCardSub_.Get(),
                           D2D1::RectF(dxL, compLblY, dxL + 160.0f, compLblY + 16.0f), brush_.Get());
        }
        D2D1_RECT_F rcBar = D2D1::RectF(dxL, compLblY + 18.0f, dxR, compLblY + 36.0f);
        brush_->SetColor(theme_.bgInput);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBar, 4.0f, 4.0f), brush_.Get());
        if (sysSnap_.memTotalBytes > 0) {
            const float bw = rcBar.right - rcBar.left;
            const double tot = static_cast<double>(sysSnap_.memTotalBytes);
            const float usedW = static_cast<float>(std::clamp(static_cast<double>(sysSnap_.memUsedBytes) / tot, 0.0, 1.0)) * bw;
            const float cacheW = static_cast<float>(std::clamp(static_cast<double>(sysSnap_.cachedBytes) / tot, 0.0, 1.0 - (usedW / std::max(1.0f, bw)))) * bw;
            rt_->PushAxisAlignedClip(rcBar, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            if (usedW > 1.0f) {
                brush_->SetColor(theme_.purple);
                rt_->FillRectangle(D2D1::RectF(rcBar.left, rcBar.top, rcBar.left + usedW, rcBar.bottom), brush_.Get());
            }
            if (cacheW > 1.0f) {
                D2D1_COLOR_F cc = theme_.purple;
                cc.a = theme_.isDark ? 0.34f : 0.25f;
                brush_->SetColor(cc);
                rt_->FillRectangle(D2D1::RectF(rcBar.left + usedW, rcBar.top, rcBar.left + usedW + cacheW, rcBar.bottom), brush_.Get());
                UiDraw::DrawHairlineV(rt_, brush_.Get(), rcBar.left + usedW, rcBar.top, rcBar.bottom, theme_.bgSurface);
            }
            rt_->PopAxisAlignedClip();
        }
        D2D1_COLOR_F mBrd = theme_.purple;
        mBrd.a = theme_.isDark ? 0.32f : 0.24f;
        brush_->SetColor(mBrd);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rcBar), 4.0f, 4.0f), brush_.Get(), 1.0f);

        const float leftW = splitX - dxL;
        const float col1W = leftW * 0.58f;
        const float col2W = leftW - col1W;
        drawKpiBlock(dxL,         botTop, col1W - 6.0f, I18n::Tr(S::PerfLblInUse),     FormatBytesMemory(sysSnap_.memUsedBytes),  true);
        drawKpiBlock(dxL + col1W, botTop, col2W,        I18n::Tr(S::PerfLblAvailable), FormatBytesMemory(sysSnap_.memAvailBytes), true);

        const float r2Y = botTop + (compactH ? 46.0f : 52.0f);
        std::wstring commitVal = FormatBytesMemory(sysSnap_.commitTotalBytes) + L" / " + FormatBytesMemory(sysSnap_.commitLimitBytes);
        drawKpiBlock(dxL,         r2Y, col1W - 6.0f, I18n::Tr(S::PerfLblCommitted), commitVal, false);
        drawKpiBlock(dxL + col1W, r2Y, col2W,        I18n::Tr(S::PerfLblCached),    FormatBytesMemory(sysSnap_.cachedBytes), false);

        const float r3Y = r2Y + (compactH ? 42.0f : 48.0f);
        drawKpiBlock(dxL,         r3Y, col1W - 6.0f, I18n::Tr(S::PerfLblPagedPool),    FormatBytesMemory(sysSnap_.pagedPoolBytes),    false);
        drawKpiBlock(dxL + col1W, r3Y, col2W,        I18n::Tr(S::PerfLblNonPagedPool), FormatBytesMemory(sysSnap_.nonPagedPoolBytes), false);

        const auto& ms = collector_.GetMemorySpecs();
        wchar_t spdStr[32]{};
        if (ms.speedMts > 0) std::swprintf(spdStr, 32, L"%u MT/s", ms.speedMts);
        wchar_t slotStr[32]{};
        if (ms.slotsTotal > 0) std::swprintf(slotStr, 32, L"%u / %u", ms.slotsUsed, ms.slotsTotal);
        drawSpecTable({
            { I18n::Tr(S::PerfLblSpeed),       spdStr },
            { I18n::Tr(S::PerfSpecSlotsUsed),  slotStr },
            { I18n::Tr(S::PerfSpecFormFactor), ms.formFactor },
            { I18n::Tr(S::PerfSpecHwReserved), ms.hardwareReservedBytes > 0 ? FormatBytesMemory(ms.hardwareReservedBytes) : L"" }
        });
        return;
    }

    // ==================== 3. Physical Disk Detail View ====================
    if (perfSelKind_ == PerfDeviceKind::Disk) {
        const DiskDriveSnapshot* drv = nullptr;
        for (const auto& d : sysSnap_.disks) {
            if (d.driveIndex == perfSelIndex_) { drv = &d; break; }
        }
        if (!drv && !sysSnap_.disks.empty()) drv = &sysSnap_.disks[0];
        if (!drv) return;

        const DiskHistRing* ring = nullptr;
        for (const auto& hd : histDisks_) {
            if (hd.driveIndex == drv->driveIndex) { ring = &hd; break; }
        }

        wchar_t titleBuf[96]{};
        if (!drv->driveLetters.empty()) {
            std::swprintf(titleBuf, 96, I18n::Tr(S::PerfRailDiskFmt), drv->driveIndex, drv->driveLetters.c_str());
        } else {
            std::swprintf(titleBuf, 96, I18n::Tr(S::PerfRailDiskNoLFmt), drv->driveIndex);
        }
        drawHeader(titleBuf, drv->modelName);
        drawSubCaptionRow(rcDetail.top + 46.0f, I18n::Tr(S::Perf60SecActive), L"100%");

        const float totalPlotH = chartBot - chartTop;
        const float topPlotH   = std::max(54.0f, totalPlotH * 0.56f - 14.0f);
        D2D1_RECT_F rcAct = D2D1::RectF(dxL, chartTop, dxR, chartTop + topPlotH);
        drawOscilloscopeWell(rcAct, theme_.green, 4, 6);
        if (ring) {
            DrawSparkline(rcAct, ring->active, histHead_, 100.0f, theme_.green, 0.18f);
        }

        const float sub2Y = rcAct.bottom + 6.0f;
        D2D1_RECT_F rcRw = D2D1::RectF(dxL, sub2Y + 18.0f, dxR, std::max(sub2Y + 52.0f, chartBot));
        drawOscilloscopeWell(rcRw, theme_.green, 2, 6);
        float peakMb = 0.5f;
        if (ring) {
            peakMb = DrawDualSparkline(rcRw, ring->readMb, ring->writeMb, histHead_, theme_.green, theme_.cyan);
        }
        drawSubCaptionRow(sub2Y, I18n::Tr(S::Perf60SecTransfer),
                          FormatCompactRate(static_cast<double>(std::max(0.1f, peakMb)) * 1024.0 * 1024.0, NetUnitMode::AutoBytes));

        const float leftW = splitX - dxL;
        const float halfW = leftW * 0.5f;
        wchar_t respBuf[32]{};
        std::swprintf(respBuf, 32, L"%.1f ms", drv->avgResponseMs);
        drawKpiBlock(dxL,         botTop, halfW - 6.0f, I18n::Tr(S::PerfLblActiveTime), FormatPercent(drv->activePercent, false), true);
        drawKpiBlock(dxL + halfW, botTop, halfW,        I18n::Tr(S::PerfLblRespTime),   respBuf, true);

        const float r2Y = botTop + (compactH ? 48.0f : 56.0f);
        drawKpiBlock(dxL,         r2Y, halfW - 6.0f, I18n::Tr(S::PerfLblReadSpeed),  FormatBytesRate(drv->readBytesPerSec),  false);
        drawKpiBlock(dxL + halfW, r2Y, halfW,        I18n::Tr(S::PerfLblWriteSpeed), FormatBytesRate(drv->writeBytesPerSec), false);

        drawSpecTable({
            { I18n::Tr(S::PerfSpecCapacity),  FormatDiskCapacity(drv->capacityBytes) },
            { I18n::Tr(S::PerfSpecFormatted), FormatDiskCapacity(drv->formattedBytes) },
            { I18n::Tr(S::PerfSpecSysDisk),   I18n::Tr(drv->isSystemDisk ? S::PerfValYes : S::PerfValNo) },
            { I18n::Tr(S::PerfSpecPageFile),  I18n::Tr(drv->hasPageFile ? S::PerfValYes : S::PerfValNo) },
            { I18n::Tr(S::PerfSpecType),      drv->mediaTypeTag }
        });
        return;
    }

    // ==================== 4. Network Adapter Detail View ====================
    if (perfSelKind_ == PerfDeviceKind::Network) {
        const NetAdapterSnapshot* nic = nullptr;
        for (const auto& n : sysSnap_.netAdapters) {
            if (n.luid == perfSelNetLuid_) { nic = &n; break; }
        }
        if (!nic && perfSelIndex_ < sysSnap_.netAdapters.size()) {
            nic = &sysSnap_.netAdapters[perfSelIndex_];
        }
        if (!nic && !sysSnap_.netAdapters.empty()) {
            nic = &sysSnap_.netAdapters[0];
        }

        const std::wstring title = nic
            ? (nic->friendlyName.empty() ? I18n::Tr(nic->isWifi ? S::PerfNetWifi : S::PerfNetEthernet) : nic->friendlyName)
            : std::wstring(I18n::Tr(S::PerfNetEthernet));
        const std::wstring model = nic ? nic->description : L"";
        drawHeader(title, model);

        D2D1_RECT_F rcPlot = D2D1::RectF(dxL, chartTop, dxR, chartBot);
        drawOscilloscopeWell(rcPlot, theme_.amber, 4, 6);

        float peakMb = 0.5f;
        const NicHistRing* ring = nullptr;
        if (nic) {
            for (const auto& hn : histNics_) {
                if (hn.luid == nic->luid) { ring = &hn; break; }
            }
        }
        if (ring) {
            peakMb = DrawDualSparkline(rcPlot, ring->recvMb, ring->sendMb, histHead_, theme_.amber, theme_.green);
        } else {
            peakMb = DrawDualSparkline(rcPlot, histNetDown_, histNetUp_, histHead_, theme_.amber, theme_.green);
        }
        drawSubCaptionRow(rcDetail.top + 46.0f, I18n::Tr(S::Perf60SecThroughput),
                          FormatCompactRate(static_cast<double>(std::max(0.1f, peakMb)) * 1024.0 * 1024.0, settings_.netUnitMode));

        const double sendRate = nic ? nic->sendBytesPerSec : sysSnap_.netSendBytesPerSec;
        const double recvRate = nic ? nic->recvBytesPerSec : sysSnap_.netRecvBytesPerSec;
        const float leftW = splitX - dxL;
        const float halfW = leftW * 0.5f;
        drawKpiBlock(dxL,         botTop, halfW - 6.0f, I18n::Tr(S::PerfLblSend),    FormatCompactRate(sendRate, settings_.netUnitMode), true);
        drawKpiBlock(dxL + halfW, botTop, halfW,        I18n::Tr(S::PerfLblReceive), FormatCompactRate(recvRate, settings_.netUnitMode), true);

        if (nic) {
            const float r2Y = botTop + (compactH ? 48.0f : 56.0f);
            drawKpiBlock(dxL,         r2Y, halfW - 6.0f, I18n::Tr(S::PerfSpecLinkSpeed), FormatLinkSpeed(nic->linkSpeedBps), false);
            drawKpiBlock(dxL + halfW, r2Y, halfW,        I18n::Tr(S::PerfSpecConnType),  I18n::Tr(nic->isWifi ? S::PerfNetWifi : S::PerfNetEthernet), false);

            drawSpecTable({
                { I18n::Tr(S::PerfSpecAdapterName), nic->friendlyName },
                { I18n::Tr(S::PerfSpecIpv4),        nic->ipv4Address.empty() ? L"-" : nic->ipv4Address },
                { I18n::Tr(S::PerfSpecIpv6),        nic->ipv6Address.empty() ? L"-" : nic->ipv6Address },
                { I18n::Tr(S::PerfSpecMac),         nic->macAddress }
            });
        }
        return;
    }

    // ==================== 5. GPU Detail View ====================
    {
        const GpuAdapterSnapshot* gpu = nullptr;
        for (const auto& g : sysSnap_.gpus) {
            if (g.adapterIndex == perfSelIndex_) { gpu = &g; break; }
        }
        if (!gpu && !sysSnap_.gpus.empty()) gpu = &sysSnap_.gpus[0];
        if (!gpu) return;

        const GpuHistRing* ring = nullptr;
        for (const auto& hg : histGpus_) {
            if (hg.adapterIndex == gpu->adapterIndex) { ring = &hg; break; }
        }

        wchar_t titleBuf[32]{};
        std::swprintf(titleBuf, 32, L"GPU %u", gpu->adapterIndex);
        drawHeader(titleBuf, gpu->name);
        drawSubCaptionRow(rcDetail.top + 46.0f, I18n::Tr(S::Perf60SecUtil), L"100%");

        const float totalPlotH = chartBot - chartTop;
        const float topPlotH   = std::max(54.0f, totalPlotH * 0.58f - 14.0f);
        D2D1_RECT_F rcUtil = D2D1::RectF(dxL, chartTop, dxR, chartTop + topPlotH);
        drawOscilloscopeWell(rcUtil, theme_.cyan, 4, 6);
        if (ring) {
            DrawSparkline(rcUtil, ring->usage, histHead_, 100.0f, theme_.cyan, 0.18f);
        } else {
            DrawSparkline(rcUtil, histGpu_, histHead_, 100.0f, theme_.cyan, 0.18f);
        }

        const float sub2Y = rcUtil.bottom + 6.0f;
        const bool showDedicated = (gpu->dedicatedTotalBytes >= 256ULL * 1024ULL * 1024ULL);
        const uint64_t vramCap = showDedicated ? gpu->dedicatedTotalBytes : (gpu->dedicatedTotalBytes + gpu->sharedTotalBytes);
        drawSubCaptionRow(sub2Y, I18n::Tr(showDedicated ? S::Perf60SecGpuVram : S::Perf60SecGpuShared), FormatBytesMemory(vramCap));
        D2D1_RECT_F rcVram = D2D1::RectF(dxL, sub2Y + 18.0f, dxR, std::max(sub2Y + 52.0f, chartBot));
        drawOscilloscopeWell(rcVram, theme_.purple, 2, 6);
        if (ring) {
            DrawSparkline(rcVram, ring->vramPct, histHead_, 100.0f, theme_.purple, 0.16f);
        }

        const float leftW = splitX - dxL;
        const float halfW = leftW * 0.5f;
        auto fmtPairGb = [](uint64_t used, uint64_t tot) {
            wchar_t b[48]{};
            std::swprintf(b, 48, L"%.1f / %.1f GB",
                          static_cast<double>(used) / (1024.0 * 1024.0 * 1024.0),
                          static_cast<double>(tot) / (1024.0 * 1024.0 * 1024.0));
            return std::wstring(b);
        };
        drawKpiBlock(dxL,         botTop, halfW - 6.0f, I18n::Tr(S::PerfLblUtilization), FormatPercent(gpu->usagePercent, settings_.showDecimals), true);
        drawKpiBlock(dxL + halfW, botTop, halfW,        I18n::Tr(S::PerfLblDedicatedGpuMem), fmtPairGb(gpu->dedicatedUsedBytes, gpu->dedicatedTotalBytes), false);

        const float r2Y = botTop + (compactH ? 48.0f : 56.0f);
        drawKpiBlock(dxL,         r2Y, halfW - 6.0f, I18n::Tr(S::PerfLblSharedGpuMem), fmtPairGb(gpu->sharedUsedBytes, gpu->sharedTotalBytes), false);
        drawKpiBlock(dxL + halfW, r2Y, halfW,        I18n::Tr(S::PerfLblTotalGpuMem),
                     fmtPairGb(gpu->dedicatedUsedBytes + gpu->sharedUsedBytes, gpu->dedicatedTotalBytes + gpu->sharedTotalBytes), false);

        drawSpecTable({
            { I18n::Tr(S::PerfSpecType),      I18n::Tr(gpu->isDiscrete ? S::PerfGpuDedicatedType : S::PerfGpuIntegratedType) },
            { I18n::Tr(S::PerfSpecDriverVer), gpu->driverVersion.empty() ? L"WDDM" : gpu->driverVersion },
            { I18n::Tr(S::PerfSpecDirectX),   L"12" },
            { I18n::Tr(S::PerfSpecEngines),   gpu->engineCount > 0 ? std::to_wstring(gpu->engineCount) : L"" }
        });
    }
}

bool MainWindow::HandlePerformanceMouseDown(float mx, float my) {
    for (int b = 0; b < 2; ++b) {
        if (HitRect(rcPerfCpuModeBtns_[b], mx, my)) {
            bool wantCores = (b == 0);
            if (perfCpuPerCoreGrid_ != wantCores) {
                perfCpuPerCoreGrid_ = wantCores;
                if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return true;
        }
    }
    for (const auto& h : perfRailHits_) {
        if (HitRect(h.rect, mx, my)) {
            if (perfSelKind_ != h.kind || perfSelIndex_ != h.index || perfSelNetLuid_ != h.luid) {
                perfSelKind_    = h.kind;
                perfSelIndex_   = h.index;
                perfSelNetLuid_ = h.luid;
                if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return true;
        }
    }
    return false;
}

bool MainWindow::HandlePerformanceMouseMove(float mx, float my) {
    int newRail = -1;
    for (size_t i = 0; i < perfRailHits_.size(); ++i) {
        if (HitRect(perfRailHits_[i].rect, mx, my)) {
            newRail = static_cast<int>(i);
            break;
        }
    }
    int newMode = -1;
    for (int b = 0; b < 2; ++b) {
        if (HitRect(rcPerfCpuModeBtns_[b], mx, my)) {
            newMode = b;
            break;
        }
    }
    if (newRail != perfHoveredRailIdx_ || newMode != perfHoveredModeBtn_) {
        perfHoveredRailIdx_ = newRail;
        perfHoveredModeBtn_ = newMode;
        if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
        return true;
    }
    return false;
}

bool MainWindow::HandlePerformanceMouseWheel(int delta, float mx, float my) {
    if (HitRect(rcPerfRailViewport_, mx, my) && perfRailMaxScrollY_ > 0.0f) {
        perfRailScrollY_ = std::clamp(perfRailScrollY_ - (static_cast<float>(delta) / 120.0f) * 44.0f,
                                      0.0f, perfRailMaxScrollY_);
        perfHoveredRailIdx_ = -1;
        if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
        return true;
    }
    return false;
}
