#include "main_window_internal.h"

using namespace MwInternal;

void MainWindow::RenderPerformanceView(float contentL, float W, float viewTop, float viewBottom) {
    const float padR = 14.0f;
    const float gap = 10.0f;
    const float cellW = (W - contentL - padR - gap) * 0.5f;
    const float cellH = (viewBottom - viewTop - gap) * 0.5f;

    ComPtr<ID2D1StrokeStyle> dashStroke;
    if (d2dFactory_) {
        float dashes[2] = { 3.0f, 3.0f };
        D2D1_STROKE_STYLE_PROPERTIES dp = D2D1::StrokeStyleProperties(
            D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT,
            D2D1_LINE_JOIN_MITER, 2.0f, D2D1_DASH_STYLE_CUSTOM, 0.0f);
        d2dFactory_->CreateStrokeStyle(dp, dashes, 2, dashStroke.GetAddressOf());
    }

    auto drawPanelFrame = [&](float x, float y, const wchar_t* title, const std::wstring& rightStat,
                              const D2D1_COLOR_F& col, D2D1_RECT_F& outChartRc, float bottomReserve,
                              std::wstring_view secondaryStat = {}) -> D2D1_RECT_F {
        D2D1_RECT_F rc = D2D1::RectF(x, y, x + cellW, y + cellH);
        UiDraw::DrawSurfaceCard(rt_, brush_.Get(), rc, 11.0f, theme_, true);
        brush_->SetColor(col);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(
            D2D1::RectF(rc.left + 14.0f, rc.top + 14.5f, rc.left + 17.0f, rc.top + 26.5f), 1.5f, 1.5f), brush_.Get());

        // Leave enough room for long localized headings and memory capacities.
        auto* valueFmt = fmtPageTitle_.Get();
        const float titleWidth = MeasureTextWidthDip(title, fmtGroupName_.Get(), cellW);
        float statWidth = std::ceil(MeasureTextWidthDip(rightStat, valueFmt, cellW));
        float secWidth = secondaryStat.empty() ? 0.0f
            : (std::ceil(MeasureTextWidthDip(secondaryStat, fmtChildName_.Get(), cellW * 0.45f)) + 10.0f);
        if (statWidth + secWidth + titleWidth + 52 > cellW) {
            valueFmt = fmtMetric_.Get();
            statWidth = std::ceil(MeasureTextWidthDip(rightStat, valueFmt, cellW));
        }
        const float statLeft = rc.right - 15.0f - statWidth;
        const float secLeft  = statLeft - secWidth;
        const float titleMaxR = (secWidth > 0.0f ? secLeft : statLeft) - 8.0f;
        if (fmtGroupName_) {
            fmtGroupName_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtGroupName_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textPrimary);
            rt_->DrawTextW(title, static_cast<UINT32>(std::wcslen(title)), fmtGroupName_.Get(),
                           D2D1::RectF(rc.left + 24.0f, rc.top + 8.0f, std::max(rc.left + 64.0f, titleMaxR), rc.top + 33.0f), brush_.Get());
        }
        if (!secondaryStat.empty() && fmtChildName_ && secLeft > rc.left + 24.0f + titleWidth + 8.0f) {
            fmtChildName_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            fmtChildName_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textMuted);
            rt_->DrawTextW(secondaryStat.data(), static_cast<UINT32>(secondaryStat.size()), fmtChildName_.Get(),
                           D2D1::RectF(secLeft, rc.top + 7.5f, statLeft - 10.0f, rc.top + 34.5f), brush_.Get());
        }
        valueFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
        valueFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(col);
        rt_->DrawTextW(rightStat.c_str(), static_cast<UINT32>(rightStat.size()), valueFmt,
                       D2D1::RectF(statLeft - 4.0f, rc.top + 4.5f, rc.right - 15.0f, rc.top + 36.5f), brush_.Get());

        outChartRc = D2D1::RectF(rc.left + 15.0f, rc.top + 42.0f, rc.right - 15.0f, rc.bottom - bottomReserve);
        D2D1_COLOR_F wellBg = theme_.isDark ? ColorHex(0xFFFFFF, 0.022f) : ColorHex(0x0F172A, 0.017f);
        brush_->SetColor(wellBg);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(outChartRc, 6.0f, 6.0f), brush_.Get());

        for (int g = 1; g <= 3; ++g) {
            float gy = UiDraw::SnapPx(outChartRc.top + (outChartRc.bottom - outChartRc.top) * (static_cast<float>(g) * 0.25f));
            D2D1_COLOR_F hCol = theme_.borderSubtle;
            hCol.a *= 0.88f;
            brush_->SetColor(hCol);
            rt_->DrawLine(D2D1::Point2F(outChartRc.left + 2.0f, gy), D2D1::Point2F(outChartRc.right - 2.0f, gy),
                          brush_.Get(), 1.0f, dashStroke.Get());
        }
        for (int g = 1; g < 6; ++g) {
            float gx = UiDraw::SnapPx(outChartRc.left + (outChartRc.right - outChartRc.left) * (static_cast<float>(g) / 6.0f));
            D2D1_COLOR_F vCol = theme_.borderSubtle;
            vCol.a *= 0.50f;
            brush_->SetColor(vCol);
            rt_->DrawLine(D2D1::Point2F(gx, outChartRc.top + 2.0f), D2D1::Point2F(gx, outChartRc.bottom - 2.0f), brush_.Get(), 1.0f);
        }
        return rc;
    };

    auto renderMetricPanel = [&](MetricKind kind, float px, float py) {
        if (kind == MetricKind::Cpu) {
            D2D1_RECT_F rcChart{};
            D2D1_RECT_F rc = drawPanelFrame(px, py, I18n::Tr(I18n::S::PerfCpuTitle),
                                            FormatPercent(sysSnap_.totalCpuPercent, settings_.showDecimals),
                                            theme_.chartBlue, rcChart, 62.0f);
            DrawSparkline(rcChart, histCpu_, histHead_, 100.0f, theme_.chartBlue, 0.20f);

            if (!sysSnap_.perCoreCpuPercent.empty()) {
                size_t cores = sysSnap_.perCoreCpuPercent.size();
                float barAreaL = rc.left + 14.0f;
                float barAreaR = rc.right - 14.0f;
                float availW   = std::max(20.0f, barAreaR - barAreaL);
                float barTop   = rcChart.bottom + 8.0f;
                float barBot   = rc.bottom - 29.0f;
                float totalH   = std::max(8.0f, barBot - barTop);

                size_t rows = (cores > 32 && availW < static_cast<float>(cores) * 4.5f) ? 2 : 1;
                size_t cols = (cores + rows - 1) / rows;
                float gapC  = cols > 24 ? 1.5f : (cols > 16 ? 2.5f : 4.0f);
                float bw    = std::max(1.5f, (availW - gapC * static_cast<float>(cols - 1)) / static_cast<float>(cols));
                float rowGap = (rows > 1) ? 3.0f : 0.0f;
                float barH  = std::max(4.0f, (totalH - rowGap * static_cast<float>(rows - 1)) / static_cast<float>(rows));
                float barR  = std::min(2.5f, bw * 0.35f);

                for (size_t c = 0; c < cores; ++c) {
                    size_t rIdx = c / cols;
                    size_t cIdx = c % cols;
                    float bx = barAreaL + static_cast<float>(cIdx) * (bw + gapC);
                    float by0 = barTop + static_cast<float>(rIdx) * (barH + rowGap);
                    float by1 = by0 + barH;
                    if (bx + bw > barAreaR + 0.5f) continue;
                    D2D1_RECT_F bg = D2D1::RectF(bx, by0, bx + bw, by1);
                    brush_->SetColor(theme_.bgInput);
                    rt_->FillRoundedRectangle(D2D1::RoundedRect(bg, barR, barR), brush_.Get());

                    float ratio = std::clamp(static_cast<float>(sysSnap_.perCoreCpuPercent[c] / 100.0), 0.08f, 1.0f);
                    float fh = barH * ratio;
                    brush_->SetColor(sysSnap_.perCoreCpuPercent[c] >= 80.0 ? theme_.red :
                                     (sysSnap_.perCoreCpuPercent[c] >= 45.0 ? theme_.amber : theme_.chartBlue));
                    rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bx, by1 - fh, bx + bw, by1), barR, barR), brush_.Get());
                }
            }

            uint64_t upH = sysSnap_.uptimeSeconds / 3600;
            uint64_t upM = (sysSnap_.uptimeSeconds % 3600) / 60;
            uint64_t upS = sysSnap_.uptimeSeconds % 60;
            wchar_t cpuFoot[256];
            std::swprintf(cpuFoot, 256, I18n::Tr(I18n::S::PerfCpuFootFmt),
                          collector_.GetCpuBrandString().c_str(), sysSnap_.totalHandles,
                          static_cast<unsigned long long>(upH), static_cast<unsigned long long>(upM), static_cast<unsigned long long>(upS));
            if (fmtCardSub_) {
                fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textSecondary);
                rt_->DrawTextW(cpuFoot, static_cast<UINT32>(std::wcslen(cpuFoot)), fmtCardSub_.Get(),
                               D2D1::RectF(rc.left + 14.0f, rc.bottom - 26.0f, rc.right - 14.0f, rc.bottom - 5.0f), brush_.Get());
            }
            return;
        }

        if (kind == MetricKind::Memory) {
            D2D1_RECT_F rcChart{};
            const std::wstring capText = FormatBytesMemory(sysSnap_.memUsedBytes) + L" / " + FormatBytesMemory(sysSnap_.memTotalBytes);
            D2D1_RECT_F rc = drawPanelFrame(px, py, I18n::Tr(I18n::S::PerfMemTitle),
                                            FormatPercent(sysSnap_.memUsagePercent, settings_.showDecimals),
                                            theme_.purple, rcChart, 62.0f, capText);
            DrawSparkline(rcChart, histMem_, histHead_, 100.0f, theme_.purple, 0.20f);

            if (sysSnap_.memTotalBytes > 0) {
                const wchar_t* lblUsed = I18n::Tr(I18n::S::PerfLegendUsed);
                const wchar_t* lblCache = I18n::Tr(I18n::S::PerfLegendCached);
                float legW = fmtBadge_ ? (MeasureTextWidthDip(lblUsed, fmtBadge_.Get(), 70.0f) +
                                          MeasureTextWidthDip(lblCache, fmtBadge_.Get(), 70.0f) + 36.0f) : 0.0f;
                float barL = rc.left + 15.0f;
                float barR = std::max(barL + 60.0f, rc.right - 15.0f - legW - 8.0f);
                float barW = barR - barL;
                float barY = rcChart.bottom + 12.5f;
                D2D1_RECT_F track = D2D1::RectF(barL, barY, barR, barY + 8.0f);
                brush_->SetColor(theme_.bgInput);
                rt_->FillRoundedRectangle(D2D1::RoundedRect(track, 4.0f, 4.0f), brush_.Get());

                double total = static_cast<double>(sysSnap_.memTotalBytes);
                float usedW = static_cast<float>(std::clamp(static_cast<double>(sysSnap_.memUsedBytes) / total, 0.0, 1.0)) * barW;
                float cacheW = static_cast<float>(std::clamp(static_cast<double>(sysSnap_.cachedBytes) / total, 0.0, 1.0 - (usedW / std::max(1.0f, barW)))) * barW;

                if (usedW > 2.0f) {
                    brush_->SetColor(theme_.purple);
                    rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(barL, barY, barL + usedW, barY + 8.0f), 4.0f, 4.0f), brush_.Get());
                }
                if (cacheW > 2.0f) {
                    brush_->SetColor(theme_.cyan);
                    rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(barL + usedW + 2.0f, barY, std::min(barR, barL + usedW + cacheW), barY + 8.0f), 3.0f, 3.0f), brush_.Get());
                }

                if (fmtBadge_ && legW > 0.0f) {
                    float lx = barR + 10.0f;
                    float cy = barY + 4.0f;
                    fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                    fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                    brush_->SetColor(theme_.purple);
                    rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx + 3.0f, cy), 3.0f, 3.0f), brush_.Get());
                    float w1 = MeasureTextWidthDip(lblUsed, fmtBadge_.Get(), 70.0f);
                    brush_->SetColor(theme_.textMuted);
                    rt_->DrawTextW(lblUsed, static_cast<UINT32>(std::wcslen(lblUsed)), fmtBadge_.Get(),
                                   D2D1::RectF(lx + 9.0f, barY - 3.0f, lx + 12.0f + w1, barY + 14.0f), brush_.Get());
                    lx += 18.0f + w1;
                    brush_->SetColor(theme_.cyan);
                    rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx + 3.0f, cy), 3.0f, 3.0f), brush_.Get());
                    brush_->SetColor(theme_.textMuted);
                    rt_->DrawTextW(lblCache, static_cast<UINT32>(std::wcslen(lblCache)), fmtBadge_.Get(),
                                   D2D1::RectF(lx + 9.0f, barY - 3.0f, rc.right - 12.0f, barY + 14.0f), brush_.Get());
                }
            }

            wchar_t memFoot[256];
            std::swprintf(memFoot, 256, I18n::Tr(I18n::S::PerfMemFootFmt),
                          FormatBytesMemory(sysSnap_.commitTotalBytes).c_str(),
                          FormatBytesMemory(sysSnap_.commitLimitBytes).c_str(),
                          FormatBytesMemory(sysSnap_.cachedBytes).c_str(),
                          FormatBytesMemory(sysSnap_.pagedPoolBytes).c_str(),
                          FormatBytesMemory(sysSnap_.nonPagedPoolBytes).c_str());
            if (fmtCardSub_) {
                fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textSecondary);
                rt_->DrawTextW(memFoot, static_cast<UINT32>(std::wcslen(memFoot)), fmtCardSub_.Get(),
                               D2D1::RectF(rc.left + 14.0f, rc.bottom - 26.0f, rc.right - 14.0f, rc.bottom - 5.0f), brush_.Get());
            }
            return;
        }

        if (kind == MetricKind::Disk) {
            const size_t driveCount = sysSnap_.disks.size();
            const size_t shownDrives = std::min<size_t>(driveCount, 4);
            const size_t rows = (shownDrives <= 2) ? (shownDrives > 0 ? 1 : 0) : 2;
            const float driveStripH = rows == 0 ? 0.0f : (rows == 1 ? 30.0f : 62.0f);
            const float reserveH = 32.0f + (rows > 0 ? (driveStripH + 8.0f) : 0.0f);

            D2D1_RECT_F rcChart{};
            D2D1_RECT_F rc = drawPanelFrame(px, py, I18n::Tr(I18n::S::PerfDiskTitle),
                                            FormatBytesRate(sysSnap_.diskReadBytesPerSec + sysSnap_.diskWriteBytesPerSec),
                                            theme_.green, rcChart, reserveH);
            float diskPeakMb = DrawDualSparkline(rcChart, histDiskRead_, histDiskWrite_, histHead_, theme_.green, theme_.cyan);
            if (fmtBadge_) {
                wchar_t peakBuf[64];
                std::swprintf(peakBuf, 64, I18n::Tr(I18n::S::PerfPeakFmt),
                              FormatCompactRate(static_cast<double>(diskPeakMb) * 1024.0 * 1024.0, NetUnitMode::AutoBytes).c_str());
                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
                D2D1_COLOR_F pkCol = theme_.textMuted;
                pkCol.a = 0.85f;
                brush_->SetColor(pkCol);
                rt_->DrawTextW(peakBuf, static_cast<UINT32>(std::wcslen(peakBuf)), fmtBadge_.Get(),
                               D2D1::RectF(rcChart.left + 6.0f, rcChart.top + 3.0f, rcChart.right - 6.0f, rcChart.top + 18.0f), brush_.Get());
            }

            // Multi-drive live breakdown cards (up to 4 physical drives)
            if (shownDrives > 0) {
                float stripL = rc.left + 14.0f;
                float stripR = rc.right - 14.0f;
                float stripTop = rcChart.bottom + 7.0f;
                size_t cols = (shownDrives == 1) ? 1 : 2;
                float cellGap = 8.0f;
                float itemW = (stripR - stripL - (cols > 1 ? cellGap : 0.0f)) / static_cast<float>(cols);
                float itemH = 27.0f;

                for (size_t d = 0; d < shownDrives; ++d) {
                    const auto& drv = sysSnap_.disks[d];
                    size_t col = d % cols;
                    size_t row = d / cols;
                    float dx0 = stripL + static_cast<float>(col) * (itemW + cellGap);
                    float dy0 = stripTop + static_cast<float>(row) * (itemH + 5.0f);
                    D2D1_RECT_F dRc = D2D1::RectF(dx0, dy0, dx0 + itemW, dy0 + itemH);

                    brush_->SetColor(theme_.bgElevated);
                    rt_->FillRoundedRectangle(D2D1::RoundedRect(dRc, 6.0f, 6.0f), brush_.Get());
                    brush_->SetColor(theme_.borderSubtle);
                    rt_->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(dRc), 6.0f, 6.0f), brush_.Get(), 1.0f);

                    if (drv.activePercent > 0.5) {
                        float fw = std::max(4.0f, (itemW - 10.0f) * static_cast<float>(std::clamp(drv.activePercent / 100.0, 0.0, 1.0)));
                        brush_->SetColor(drv.activePercent >= 80.0 ? theme_.amber : theme_.green);
                        rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(dx0 + 5.0f, dRc.bottom - 3.2f, dx0 + 5.0f + fw, dRc.bottom - 1.2f), 1.0f, 1.0f), brush_.Get());
                    }

                    wchar_t drvTag[96];
                    if (!drv.driveLetters.empty()) {
                        std::swprintf(drvTag, 96, I18n::Tr(I18n::S::PerfDiskDriveFmt), drv.driveIndex, drv.driveLetters.c_str());
                    } else {
                        std::swprintf(drvTag, 96, I18n::Tr(I18n::S::PerfDiskDriveNoLFmt), drv.driveIndex);
                    }
                    wchar_t drvRate[96];
                    std::swprintf(drvRate, 96, I18n::Tr(I18n::S::PerfDiskRateFmt),
                                  FormatCompactRate(drv.readBytesPerSec).c_str(),
                                  FormatCompactRate(drv.writeBytesPerSec).c_str());

                    if (fmtBadge_) {
                        const float textBot = (drv.activePercent > 0.5) ? (dy0 + itemH - 4.0f) : (dy0 + itemH - 1.0f);
                        const float rateW = std::ceil(MeasureTextWidthDip(drvRate, fmtBadge_.Get(), itemW * 0.62f));
                        const float rateL = std::max(dx0 + 76.0f, dRc.right - 7.0f - rateW - 2.0f);
                        const float tagR  = std::max(dx0 + 36.0f, rateL - 6.0f);

                        fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                        fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                        brush_->SetColor(theme_.textPrimary);
                        rt_->DrawTextW(drvTag, static_cast<UINT32>(std::wcslen(drvTag)), fmtBadge_.Get(),
                                       D2D1::RectF(dx0 + 7.0f, dy0, tagR, textBot), brush_.Get());

                        fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                        brush_->SetColor((drv.readBytesPerSec + drv.writeBytesPerSec) >= 1024.0 ? theme_.green : theme_.textMuted);
                        rt_->DrawTextW(drvRate, static_cast<UINT32>(std::wcslen(drvRate)), fmtBadge_.Get(),
                                       D2D1::RectF(rateL, dy0, dRc.right - 7.0f, textBot), brush_.Get());
                    }
                }
            }

            if (fmtCardSub_) {
                float fy0 = rc.bottom - 26.0f;
                float fy1 = rc.bottom - 5.0f;
                float fcy = (fy0 + fy1) * 0.5f;
                float fx = rc.left + 14.0f;
                float fMaxR = rc.right - 14.0f;
                fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

                wchar_t rTxt[64], wTxt[64], dTxt[64];
                std::swprintf(rTxt, 64, I18n::Tr(I18n::S::PerfLegendReadFmt), FormatBytesRate(sysSnap_.diskReadBytesPerSec).c_str());
                std::swprintf(wTxt, 64, I18n::Tr(I18n::S::PerfLegendWriteFmt), FormatBytesRate(sysSnap_.diskWriteBytesPerSec).c_str());

                brush_->SetColor(theme_.green);
                rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(fx + 3.5f, fcy), 3.2f, 3.2f), brush_.Get());
                fx += 10.0f;
                float rw = MeasureTextWidthDip(rTxt, fmtCardSub_.Get(), std::max(20.0f, fMaxR - fx));
                brush_->SetColor(theme_.textSecondary);
                rt_->DrawTextW(rTxt, static_cast<UINT32>(std::wcslen(rTxt)), fmtCardSub_.Get(),
                               D2D1::RectF(fx, fy0, std::min(fMaxR, fx + rw + 4.0f), fy1), brush_.Get());
                fx += rw + 14.0f;

                if (fx + 14.0f < fMaxR) {
                    brush_->SetColor(theme_.cyan);
                    rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(fx + 3.5f, fcy), 3.2f, 3.2f), brush_.Get());
                    fx += 10.0f;
                    float ww = MeasureTextWidthDip(wTxt, fmtCardSub_.Get(), std::max(20.0f, fMaxR - fx));
                    brush_->SetColor(theme_.textSecondary);
                    rt_->DrawTextW(wTxt, static_cast<UINT32>(std::wcslen(wTxt)), fmtCardSub_.Get(),
                                   D2D1::RectF(fx, fy0, std::min(fMaxR, fx + ww + 4.0f), fy1), brush_.Get());
                    fx += ww + 8.0f;
                }
                if (driveCount > 0 && fx + 24.0f < fMaxR) {
                    std::swprintf(dTxt, 64, I18n::Tr(I18n::S::PerfLegendDrivesFmt), driveCount);
                    brush_->SetColor(theme_.textMuted);
                    rt_->DrawTextW(dTxt, static_cast<UINT32>(std::wcslen(dTxt)), fmtCardSub_.Get(),
                                   D2D1::RectF(fx, fy0, fMaxR, fy1), brush_.Get());
                }
            }
            return;
        }

        if (kind == MetricKind::Network) {
            D2D1_RECT_F rcChart{};
            D2D1_RECT_F rc = drawPanelFrame(px, py, I18n::Tr(I18n::S::PerfNetTitle),
                                            FormatCompactRate(sysSnap_.netRecvBytesPerSec + sysSnap_.netSendBytesPerSec, settings_.netUnitMode),
                                            theme_.amber, rcChart, 34.0f);
            float netPeakMb = DrawDualSparkline(rcChart, histNetDown_, histNetUp_, histHead_, theme_.green, theme_.amber);
            if (fmtBadge_) {
                wchar_t peakBuf[64];
                std::swprintf(peakBuf, 64, I18n::Tr(I18n::S::PerfPeakFmt),
                              FormatCompactRate(static_cast<double>(netPeakMb) * 1024.0 * 1024.0, settings_.netUnitMode).c_str());
                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
                D2D1_COLOR_F pkCol = theme_.textMuted;
                pkCol.a = 0.85f;
                brush_->SetColor(pkCol);
                rt_->DrawTextW(peakBuf, static_cast<UINT32>(std::wcslen(peakBuf)), fmtBadge_.Get(),
                               D2D1::RectF(rcChart.left + 6.0f, rcChart.top + 3.0f, rcChart.right - 6.0f, rcChart.top + 18.0f), brush_.Get());
            }

            if (fmtCardSub_) {
                float fy0 = rc.bottom - 28.0f;
                float fy1 = rc.bottom - 6.0f;
                float fcy = (fy0 + fy1) * 0.5f;
                float fx = rc.left + 14.0f;
                float fMaxR = rc.right - 14.0f;
                fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

                wchar_t dnTxt[64], upTxt[64];
                std::swprintf(dnTxt, 64, I18n::Tr(I18n::S::PerfLegendDownFmt),
                              FormatCompactRate(sysSnap_.netRecvBytesPerSec, settings_.netUnitMode).c_str());
                std::swprintf(upTxt, 64, I18n::Tr(I18n::S::PerfLegendUpFmt),
                              FormatCompactRate(sysSnap_.netSendBytesPerSec, settings_.netUnitMode).c_str());

                UiDraw::DrawIconArrowVertical(rt_, brush_.Get(), roundStroke_.Get(), fx + 4.0f, fcy, 4.0f, true, theme_.green);
                fx += 11.0f;
                float dw = MeasureTextWidthDip(dnTxt, fmtCardSub_.Get(), std::max(20.0f, fMaxR - fx));
                brush_->SetColor(theme_.textSecondary);
                rt_->DrawTextW(dnTxt, static_cast<UINT32>(std::wcslen(dnTxt)), fmtCardSub_.Get(),
                               D2D1::RectF(fx, fy0, std::min(fMaxR, fx + dw + 4.0f), fy1), brush_.Get());
                fx += dw + 16.0f;

                if (fx + 14.0f < fMaxR) {
                    UiDraw::DrawIconArrowVertical(rt_, brush_.Get(), roundStroke_.Get(), fx + 4.0f, fcy, 4.0f, false, theme_.amber);
                    fx += 11.0f;
                    brush_->SetColor(theme_.textSecondary);
                    rt_->DrawTextW(upTxt, static_cast<UINT32>(std::wcslen(upTxt)), fmtCardSub_.Get(),
                                   D2D1::RectF(fx, fy0, fMaxR, fy1), brush_.Get());
                }
            }
            return;
        }

        // MetricKind::Gpu
        {
            D2D1_RECT_F rcChart{};
            std::wstring gpuStat = sysSnap_.gpuAvailable
                ? FormatPercent(sysSnap_.gpuUsagePercent, settings_.showDecimals)
                : I18n::Tr(I18n::S::GpuUnavailable);
            D2D1_RECT_F rc = drawPanelFrame(px, py, I18n::Tr(I18n::S::PerfGpuTitle),
                                            gpuStat, theme_.cyan, rcChart, 62.0f);
            DrawSparkline(rcChart, histGpu_, histHead_, 100.0f, theme_.cyan, 0.20f);

            float barL = rc.left + 15.0f;
            float barR = rc.right - 15.0f;
            float barW = barR - barL;
            float barY = rcChart.bottom + 12.5f;
            D2D1_RECT_F track = D2D1::RectF(barL, barY, barR, barY + 8.0f);
            brush_->SetColor(theme_.bgInput);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(track, 4.0f, 4.0f), brush_.Get());

            if (sysSnap_.gpuVramTotalBytes > 0) {
                float usedW = static_cast<float>(std::clamp(
                    static_cast<double>(sysSnap_.gpuVramUsedBytes) / static_cast<double>(sysSnap_.gpuVramTotalBytes),
                    0.0, 1.0)) * barW;
                if (usedW > 2.0f) {
                    brush_->SetColor(theme_.cyan);
                    rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(barL, barY, barL + usedW, barY + 8.0f), 4.0f, 4.0f), brush_.Get());
                }
            }

            wchar_t gpuFoot[256];
            if (sysSnap_.gpuAvailable) {
                if (sysSnap_.gpuVramTotalBytes > 0) {
                    std::swprintf(gpuFoot, 256, I18n::Tr(I18n::S::PerfGpuFootVramFmt),
                                  sysSnap_.gpuName.c_str(),
                                  static_cast<double>(sysSnap_.gpuVramUsedBytes) / (1024.0 * 1024.0 * 1024.0),
                                  static_cast<double>(sysSnap_.gpuVramTotalBytes) / (1024.0 * 1024.0 * 1024.0));
                } else {
                    std::swprintf(gpuFoot, 256, L"%s", sysSnap_.gpuName.c_str());
                }
            } else {
                wcsncpy_s(gpuFoot, I18n::Tr(I18n::S::PerfGpuNoWddm), _TRUNCATE);
            }
            if (fmtCardSub_) {
                fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textSecondary);
                rt_->DrawTextW(gpuFoot, static_cast<UINT32>(std::wcslen(gpuFoot)), fmtCardSub_.Get(),
                               D2D1::RectF(rc.left + 14.0f, rc.bottom - 26.0f, rc.right - 14.0f, rc.bottom - 5.0f), brush_.Get());
            }
        }
    };

    renderMetricPanel(settings_.dashboardMetrics[0], contentL,               viewTop);
    renderMetricPanel(settings_.dashboardMetrics[1], contentL + cellW + gap, viewTop);
    renderMetricPanel(settings_.dashboardMetrics[2], contentL,               viewTop + cellH + gap);
    renderMetricPanel(settings_.dashboardMetrics[3], contentL + cellW + gap, viewTop + cellH + gap);
}

void MainWindow::RenderServicesView(float contentL, float W, float viewTop, float viewBottom) {
    const float padR = 14.0f;
    const float hdrH = 34.0f;
    const float scrollW = 8.0f;

    D2D1_RECT_F rcContainer = D2D1::RectF(contentL, viewTop, W - padR, viewBottom);
    rcTableHeader_ = D2D1::RectF(contentL, viewTop, W - padR, viewTop + hdrH);
    rcTableBody_   = D2D1::RectF(contentL, viewTop + hdrH, W - padR - scrollW - 4.0f, viewBottom);
    rcScrollTrack_ = D2D1::RectF(W - padR - scrollW - 2.0f, viewTop + hdrH + 4.0f, W - padR - 2.0f, viewBottom - 4.0f);
    ClampScrollOffset();
    if (maxScrollY_ <= 1.0f) {
        rcTableBody_.right = W - padR - 2.0f;
    }
    DrawTableCardShell(rcContainer, hdrH, false);

    const float tableL = rcTableBody_.left;
    const float tableR = rcTableBody_.right;
    const float tableW = std::max(320.0f, tableR - tableL);
    float wName   = std::clamp(static_cast<float>(settings_.svcColNameW),   100.0f, 460.0f);
    float wPid    = std::clamp(static_cast<float>(settings_.svcColPidW),    52.0f,  180.0f);
    float wStatus = std::clamp(static_cast<float>(settings_.svcColStatusW), 76.0f,  220.0f);
    const float minDescW = 140.0f;
    if (tableW - (wName + wPid + wStatus) < minDescW) {
        float deficit = minDescW - (tableW - (wName + wPid + wStatus));
        float* ptrs[3] = { &wName, &wPid, &wStatus };
        const float mins[3] = { 100.0f, 52.0f, 76.0f };
        float slack = 0.0f;
        for (int k = 0; k < 3; ++k) slack += std::max(0.0f, *ptrs[k] - mins[k]);
        if (slack > 0.5f) {
            float ratio = std::min(1.0f, deficit / slack);
            for (int k = 0; k < 3; ++k) *ptrs[k] -= std::max(0.0f, *ptrs[k] - mins[k]) * ratio;
        }
    }
    svcCols_.c0L = tableL;
    svcCols_.c0R = svcCols_.c0L + wName;
    svcCols_.c3R = tableR;
    svcCols_.c3L = svcCols_.c3R - wStatus;
    svcCols_.c2R = svcCols_.c3L;
    svcCols_.c2L = svcCols_.c2R - wPid;
    svcCols_.c1L = svcCols_.c0R;
    svcCols_.c1R = std::max(svcCols_.c1L + 60.0f, svcCols_.c2L);

    float cNameL = svcCols_.c0L + 16.0f, cNameR = svcCols_.c0R - 6.0f;
    float cDescL = svcCols_.c1L + 8.0f,  cDescR = svcCols_.c1R - 8.0f;
    float cPidL  = svcCols_.c2L + 4.0f,  cPidR  = svcCols_.c2R - 8.0f;
    float cStL   = svcCols_.c3L;

    if (fmtColHeader_) {
        auto drawSvcHdr = [&](int hdrIdx, float x0, float x1, const wchar_t* txt, ServiceSortColumn col, DWRITE_TEXT_ALIGNMENT align) {
            bool isSorted = (svcSortCol_ == col);
            bool isHov = (hoveredColHdr_ == hdrIdx);
            if (isHov) {
                brush_->SetColor(theme_.isDark ? ColorHex(0xFFFFFF, 0.045f) : ColorHex(0x000000, 0.035f));
                rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x0 - 4.0f, viewTop + 4.0f, x1 + 2.0f, viewTop + hdrH - 4.0f), 4.5f, 4.5f), brush_.Get());
            }
            fmtColHeader_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            fmtColHeader_->SetTextAlignment(align);
            brush_->SetColor(isSorted ? theme_.accent : (isHov ? theme_.textPrimary : theme_.textSecondary));
            float tR = isSorted ? std::max(x0 + 16.0f, x1 - 15.0f) : x1;
            rt_->DrawTextW(txt, static_cast<UINT32>(std::wcslen(txt)), fmtColHeader_.Get(), D2D1::RectF(x0, viewTop, tR, viewTop + hdrH), brush_.Get());
            if (isSorted) {
                float arrowX = x1 - 7.0f;
                if (align == DWRITE_TEXT_ALIGNMENT_LEADING) {
                    float tw = MeasureTextWidthDip(txt, fmtColHeader_.Get(), std::max(16.0f, tR - x0));
                    arrowX = std::min(x1 - 7.0f, x0 + tw + 8.0f);
                } else if (align == DWRITE_TEXT_ALIGNMENT_CENTER) {
                    float tw = MeasureTextWidthDip(txt, fmtColHeader_.Get(), std::max(16.0f, tR - x0));
                    arrowX = std::min(x1 - 7.0f, (x0 + tR + tw) * 0.5f + 7.0f);
                }
                UiDraw::DrawIconArrowVertical(rt_, brush_.Get(), roundStroke_.Get(), arrowX, viewTop + hdrH * 0.5f, 3.8f, svcSortDesc_, theme_.accent);
            }
        };
        drawSvcHdr(0, cNameL, cNameR, I18n::Tr(I18n::S::SvcColName), ServiceSortColumn::Name, DWRITE_TEXT_ALIGNMENT_LEADING);
        drawSvcHdr(1, cDescL, cDescR, I18n::Tr(I18n::S::SvcColDesc), ServiceSortColumn::Description, DWRITE_TEXT_ALIGNMENT_LEADING);
        drawSvcHdr(2, cPidL,  cPidR,  L"PID", ServiceSortColumn::Pid, DWRITE_TEXT_ALIGNMENT_TRAILING);
        drawSvcHdr(3, cStL,   rcTableBody_.right - 8.0f, I18n::Tr(I18n::S::SvcColStatus), ServiceSortColumn::Status, DWRITE_TEXT_ALIGNMENT_CENTER);
    }

    rt_->PushAxisAlignedClip(rcTableBody_, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    if (filteredServiceIndices_.empty() && fmtNav_) {
        fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(theme_.textMuted);
        const wchar_t* emptyTxt = I18n::Tr(I18n::S::EmptySvcHint);
        rt_->DrawTextW(emptyTxt, static_cast<UINT32>(std::wcslen(emptyTxt)), fmtNav_.Get(), rcTableBody_, brush_.Get());
    }
    const float secRowH = SecRowH();
    float curY = rcTableBody_.top - scrollY_;
    for (size_t i = 0; i < filteredServiceIndices_.size(); ++i) {
        float nextY = curY + secRowH;
        if (nextY < rcTableBody_.top) { curY = nextY; continue; }
        if (curY > rcTableBody_.bottom) break;

        const auto& svc = services_[filteredServiceIndices_[i]];
        D2D1_RECT_F rcRow = D2D1::RectF(rcTableBody_.left + 4.0f, curY + 1.0f, rcTableBody_.right - 2.0f, nextY - 1.0f);
        if (static_cast<int>(i) == selectedRow_) {
            brush_->SetColor(theme_.bgRowSelected);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcRow, 6.0f, 6.0f), brush_.Get());
            brush_->SetColor(theme_.accent);
            rt_->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(rcRow.left + 2.5f, curY + 8.0f, rcRow.left + 5.0f, nextY - 8.0f), 1.25f, 1.25f),
                brush_.Get());
        } else if (static_cast<int>(i) == hoveredRow_) {
            brush_->SetColor(theme_.bgRowHover);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcRow, 6.0f, 6.0f), brush_.Get());
        } else if (i > 0) {
            UiDraw::DrawHairlineH(rt_, brush_.Get(), cNameL, rcTableBody_.right - 8.0f, curY, theme_.borderSubtle);
        }

        if (fmtGroupName_) {
            fmtGroupName_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtGroupName_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textPrimary);
            rt_->DrawTextW(svc.serviceName.c_str(), static_cast<UINT32>(svc.serviceName.size()),
                           fmtGroupName_.Get(), D2D1::RectF(cNameL, curY, cNameR, nextY), brush_.Get());
        }
        if (fmtChildName_) {
            fmtChildName_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtChildName_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textSecondary);
            rt_->DrawTextW(svc.displayName.c_str(), static_cast<UINT32>(svc.displayName.size()),
                           fmtChildName_.Get(), D2D1::RectF(cDescL, curY, cDescR, nextY), brush_.Get());
        }
        if (fmtMetric_) {
            fmtMetric_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            fmtMetric_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            wchar_t pidBuf[24];
            if (svc.pid > 0) std::swprintf(pidBuf, 24, L"%u", svc.pid);
            else wcscpy_s(pidBuf, L"-");
            brush_->SetColor(theme_.textMuted);
            rt_->DrawTextW(pidBuf, static_cast<UINT32>(std::wcslen(pidBuf)),
                           fmtMetric_.Get(), D2D1::RectF(cPidL, curY, cPidR, nextY), brush_.Get());
        }

        bool running = (svc.currentState == SERVICE_RUNNING);
        float midY = (curY + nextY) * 0.5f;
        const wchar_t* st = I18n::Tr(running ? I18n::S::SvcRunning : I18n::S::SvcStopped);
        const float colMidX = (cStL + rcTableBody_.right - 8.0f) * 0.5f;
        const float stW = fmtBadge_ ? MeasureTextWidthDip(st, fmtBadge_.Get(), 120.0f) : 48.0f;
        const float pillW = std::clamp(stW + 24.0f, 62.0f, std::max(62.0f, (rcTableBody_.right - 8.0f - cStL) - 12.0f));
        D2D1_RECT_F rcPill = D2D1::RectF(colMidX - pillW * 0.5f, midY - 9.5f, colMidX + pillW * 0.5f, midY + 9.5f);
        brush_->SetColor(running ? theme_.greenSoft : theme_.bgElevated);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcPill, 9.5f, 9.5f), brush_.Get());
        D2D1_COLOR_F pBrd = running ? theme_.green : theme_.borderSubtle;
        if (running) pBrd.a = theme_.isDark ? 0.30f : 0.22f;
        brush_->SetColor(pBrd);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rcPill), 9.5f, 9.5f), brush_.Get(), 1.0f);

        brush_->SetColor(running ? theme_.green : theme_.textMuted);
        rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rcPill.left + 9.0f, midY), 2.3f, 2.3f), brush_.Get());
        if (fmtBadge_) {
            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(running ? theme_.green : theme_.textSecondary);
            rt_->DrawTextW(st, static_cast<UINT32>(std::wcslen(st)), fmtBadge_.Get(),
                           D2D1::RectF(rcPill.left + 13.0f, rcPill.top, rcPill.right - 5.0f, rcPill.bottom), brush_.Get());
        }
        curY = nextY;
    }
    rt_->PopAxisAlignedClip();

    // Scrollbar & Active Column Resize Handle
    DrawVerticalScrollbar();
    const float svcDivXs[3] = { svcCols_.c0R, svcCols_.c1R, svcCols_.c2R };
    DrawActiveColumnDividerOverlay(rcTableHeader_, rcTableBody_, svcDivXs, 3);
}

void MainWindow::RenderStartupView(float contentL, float W, float viewTop, float viewBottom) {
    const float padR = 14.0f;
    const float hdrH = 34.0f;
    const float scrollW = 8.0f;

    D2D1_RECT_F rcContainer = D2D1::RectF(contentL, viewTop, W - padR, viewBottom);
    rcTableHeader_ = D2D1::RectF(contentL, viewTop, W - padR, viewTop + hdrH);
    rcTableBody_   = D2D1::RectF(contentL, viewTop + hdrH, W - padR - scrollW - 4.0f, viewBottom);
    rcScrollTrack_ = D2D1::RectF(W - padR - scrollW - 2.0f, viewTop + hdrH + 4.0f, W - padR - 2.0f, viewBottom - 4.0f);
    ClampScrollOffset();
    if (maxScrollY_ <= 1.0f) {
        rcTableBody_.right = W - padR - 2.0f;
    }
    DrawTableCardShell(rcContainer, hdrH, false);

    const float tableL = rcTableBody_.left;
    const float tableR = rcTableBody_.right;
    const float tableW = std::max(320.0f, tableR - tableL);
    float wName   = std::clamp(static_cast<float>(settings_.stColNameW),   100.0f, 460.0f);
    float wScope  = std::clamp(static_cast<float>(settings_.stColScopeW),  64.0f,  200.0f);
    float wStatus = std::clamp(static_cast<float>(settings_.stColStatusW), 74.0f,  220.0f);
    const float minCmdW = 140.0f;
    if (tableW - (wName + wScope + wStatus) < minCmdW) {
        float deficit = minCmdW - (tableW - (wName + wScope + wStatus));
        float* ptrs[3] = { &wName, &wScope, &wStatus };
        const float mins[3] = { 100.0f, 64.0f, 74.0f };
        float slack = 0.0f;
        for (int k = 0; k < 3; ++k) slack += std::max(0.0f, *ptrs[k] - mins[k]);
        if (slack > 0.5f) {
            float ratio = std::min(1.0f, deficit / slack);
            for (int k = 0; k < 3; ++k) *ptrs[k] -= std::max(0.0f, *ptrs[k] - mins[k]) * ratio;
        }
    }
    stCols_.c0L = tableL;
    stCols_.c0R = stCols_.c0L + wName;
    stCols_.c3R = tableR;
    stCols_.c3L = stCols_.c3R - wStatus;
    stCols_.c2R = stCols_.c3L;
    stCols_.c2L = stCols_.c2R - wScope;
    stCols_.c1L = stCols_.c0R;
    stCols_.c1R = std::max(stCols_.c1L + 60.0f, stCols_.c2L);

    float cNameL  = stCols_.c0L + 16.0f, cNameR  = stCols_.c0R - 6.0f;
    float cCmdL   = stCols_.c1L + 8.0f,  cCmdR   = stCols_.c1R - 8.0f;
    float cScopeL = stCols_.c2L + 4.0f,  cScopeR = stCols_.c2R - 4.0f;
    float cStL    = stCols_.c3L;

    if (fmtColHeader_) {
        auto drawStHdr = [&](int hdrIdx, float x0, float x1, const wchar_t* txt, StartupSortColumn col, DWRITE_TEXT_ALIGNMENT align) {
            bool isSorted = (stSortCol_ == col);
            bool isHov = (hoveredColHdr_ == hdrIdx);
            if (isHov) {
                brush_->SetColor(theme_.isDark ? ColorHex(0xFFFFFF, 0.045f) : ColorHex(0x000000, 0.035f));
                rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x0 - 4.0f, viewTop + 4.0f, x1 + 2.0f, viewTop + hdrH - 4.0f), 4.5f, 4.5f), brush_.Get());
            }
            fmtColHeader_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            fmtColHeader_->SetTextAlignment(align);
            brush_->SetColor(isSorted ? theme_.accent : (isHov ? theme_.textPrimary : theme_.textSecondary));
            float tR = isSorted ? std::max(x0 + 16.0f, x1 - 15.0f) : x1;
            rt_->DrawTextW(txt, static_cast<UINT32>(std::wcslen(txt)), fmtColHeader_.Get(), D2D1::RectF(x0, viewTop, tR, viewTop + hdrH), brush_.Get());
            if (isSorted) {
                float tw = MeasureTextWidthDip(txt, fmtColHeader_.Get(), std::max(16.0f, tR - x0));
                float arrowX = (align == DWRITE_TEXT_ALIGNMENT_LEADING)
                    ? std::min(x1 - 7.0f, x0 + tw + 8.0f)
                    : std::min(x1 - 7.0f, (x0 + tR + tw) * 0.5f + 7.0f);
                UiDraw::DrawIconArrowVertical(rt_, brush_.Get(), roundStroke_.Get(), arrowX, viewTop + hdrH * 0.5f, 3.8f, stSortDesc_, theme_.accent);
            }
        };
        drawStHdr(0, cNameL, cNameR, I18n::Tr(I18n::S::StColName), StartupSortColumn::Name, DWRITE_TEXT_ALIGNMENT_LEADING);
        drawStHdr(1, cCmdL,  cCmdR,  I18n::Tr(I18n::S::StColCmd), StartupSortColumn::Command, DWRITE_TEXT_ALIGNMENT_LEADING);
        drawStHdr(2, cScopeL, cScopeR, I18n::Tr(I18n::S::StColScope), StartupSortColumn::Scope, DWRITE_TEXT_ALIGNMENT_CENTER);
        drawStHdr(3, cStL, rcTableBody_.right - 6.0f, I18n::Tr(I18n::S::StColStatus), StartupSortColumn::Status, DWRITE_TEXT_ALIGNMENT_CENTER);
    }

    rt_->PushAxisAlignedClip(rcTableBody_, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    if (filteredStartupIndices_.empty() && fmtNav_) {
        fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(theme_.textMuted);
        const wchar_t* emptyTxt = I18n::Tr(I18n::S::EmptyStHint);
        rt_->DrawTextW(emptyTxt, static_cast<UINT32>(std::wcslen(emptyTxt)), fmtNav_.Get(), rcTableBody_, brush_.Get());
    }
    const float secRowH = SecRowH();
    float curY = rcTableBody_.top - scrollY_;
    for (size_t i = 0; i < filteredStartupIndices_.size(); ++i) {
        float nextY = curY + secRowH;
        if (nextY < rcTableBody_.top) { curY = nextY; continue; }
        if (curY > rcTableBody_.bottom) break;

        const auto& app = startupApps_[filteredStartupIndices_[i]];
        D2D1_RECT_F rcRow = D2D1::RectF(rcTableBody_.left + 4.0f, curY + 1.0f, rcTableBody_.right - 2.0f, nextY - 1.0f);
        if (static_cast<int>(i) == selectedRow_) {
            brush_->SetColor(theme_.bgRowSelected);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcRow, 6.0f, 6.0f), brush_.Get());
            brush_->SetColor(theme_.accent);
            rt_->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(rcRow.left + 2.5f, curY + 8.0f, rcRow.left + 5.0f, nextY - 8.0f), 1.25f, 1.25f),
                brush_.Get());
        } else if (static_cast<int>(i) == hoveredRow_) {
            brush_->SetColor(theme_.bgRowHover);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcRow, 6.0f, 6.0f), brush_.Get());
        } else if (i > 0) {
            UiDraw::DrawHairlineH(rt_, brush_.Get(), cNameL, rcTableBody_.right - 8.0f, curY, theme_.borderSubtle);
        }

        float midY = (curY + nextY) * 0.5f;
        D2D1_RECT_F rcIcon = D2D1::RectF(cNameL, midY - 9.0f, cNameL + 18.0f, midY + 9.0f);
        ID2D1Bitmap* bmp = iconCache_.GetOrLoadIcon(rt_, app.exePath, 24);
        if (bmp) {
            rt_->DrawBitmap(bmp, rcIcon, app.isEnabled ? 1.0f : 0.45f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        } else {
            UiDraw::DrawFallbackProcessIcon(rt_, brush_.Get(), fmtBadge_.Get(), rcIcon, app.name, false, theme_);
        }

        if (fmtGroupName_) {
            fmtGroupName_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtGroupName_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(app.isEnabled ? theme_.textPrimary : theme_.textMuted);
            rt_->DrawTextW(app.name.c_str(), static_cast<UINT32>(app.name.size()),
                           fmtGroupName_.Get(), D2D1::RectF(cNameL + 24.0f, curY, cNameR, nextY), brush_.Get());
        }
        if (fmtCardSub_) {
            fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textSecondary);
            rt_->DrawTextW(app.command.c_str(), static_cast<UINT32>(app.command.size()),
                           fmtCardSub_.Get(), D2D1::RectF(cCmdL, curY, cCmdR, nextY), brush_.Get());
        }
        if (fmtBadge_) {
            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textMuted);
            const wchar_t* sc = I18n::Tr(app.isMachineScope ? I18n::S::StScopeMachine : I18n::S::StScopeUser);
            rt_->DrawTextW(sc, static_cast<UINT32>(std::wcslen(sc)), fmtBadge_.Get(), D2D1::RectF(cScopeL, curY, cScopeR, nextY), brush_.Get());
        }

        bool pillHov = (static_cast<int>(i) == hoveredRow_ && hoveredStartupPill_);
        const wchar_t* st = I18n::Tr(app.isEnabled ? I18n::S::StEnabled : I18n::S::StDisabled);
        const float colMidX = (cStL + rcTableBody_.right - 6.0f) * 0.5f;
        const float stW = fmtBadge_ ? MeasureTextWidthDip(st, fmtBadge_.Get(), 120.0f) : 48.0f;
        const float pillW = std::clamp(stW + 24.0f, 62.0f, std::max(62.0f, (rcTableBody_.right - 6.0f - cStL) - 10.0f));
        D2D1_RECT_F rcPill = D2D1::RectF(colMidX - pillW * 0.5f, midY - 9.5f, colMidX + pillW * 0.5f, midY + 9.5f);
        brush_->SetColor(pillHov ? (app.isEnabled ? theme_.green : theme_.amber)
                                 : (app.isEnabled ? theme_.greenSoft : theme_.bgElevated));
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcPill, 9.5f, 9.5f), brush_.Get());
        if (!pillHov) {
            D2D1_COLOR_F pBrd = app.isEnabled ? theme_.green : theme_.borderSubtle;
            if (app.isEnabled) pBrd.a = theme_.isDark ? 0.30f : 0.22f;
            brush_->SetColor(pBrd);
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rcPill), 9.5f, 9.5f), brush_.Get(), 1.0f);
        }
        brush_->SetColor(pillHov ? ColorHex(0xFFFFFF) : (app.isEnabled ? theme_.green : theme_.textMuted));
        rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rcPill.left + 9.0f, midY), 2.3f, 2.3f), brush_.Get());
        if (fmtBadge_) {
            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(pillHov ? ColorHex(0xFFFFFF) : (app.isEnabled ? theme_.green : theme_.textSecondary));
            rt_->DrawTextW(st, static_cast<UINT32>(std::wcslen(st)), fmtBadge_.Get(),
                           D2D1::RectF(rcPill.left + 13.0f, rcPill.top, rcPill.right - 5.0f, rcPill.bottom), brush_.Get());
        }
        curY = nextY;
    }
    rt_->PopAxisAlignedClip();

    DrawVerticalScrollbar();
    const float stDivXs[3] = { stCols_.c0R, stCols_.c1R, stCols_.c2R };
    DrawActiveColumnDividerOverlay(rcTableHeader_, rcTableBody_, stDivXs, 3);
}

