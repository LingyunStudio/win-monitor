#include "main_window_internal.h"

using namespace MwInternal;

void MainWindow::RenderPerformanceView(float W, float viewTop, float viewBottom) {
    const float padX = 16.0f;
    const float gap = 12.0f;
    const float cellW = (W - padX * 2.0f - gap) * 0.5f;
    const float cellH = (viewBottom - viewTop - gap) * 0.5f;

    auto drawPanelFrame = [&](float x, float y, const wchar_t* title, const std::wstring& rightStat,
                              const D2D1_COLOR_F& col, D2D1_RECT_F& outChartRc, float bottomReserve) -> D2D1_RECT_F {
        D2D1_RECT_F rc = D2D1::RectF(x, y, x + cellW, y + cellH);
        if (!theme_.isDark) {
            brush_->SetColor(ColorHex(0x000000, 0.035f));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rc.left + 0.5f, rc.top + 1.5f, rc.right - 0.5f, rc.bottom + 1.2f), 8.0f, 8.0f), brush_.Get());
        }
        brush_->SetColor(theme_.bgSurface);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 8.0f, 8.0f), brush_.Get());

        if (fmtGroupName_) {
            fmtGroupName_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtGroupName_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textPrimary);
            rt_->DrawTextW(title, static_cast<UINT32>(std::wcslen(title)), fmtGroupName_.Get(),
                           D2D1::RectF(rc.left + 14.0f, rc.top + 8.0f, rc.right - 165.0f, rc.top + 32.0f), brush_.Get());
        }
        if (fmtMetric_) {
            fmtMetric_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            fmtMetric_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(col);
            rt_->DrawTextW(rightStat.c_str(), static_cast<UINT32>(rightStat.size()), fmtMetric_.Get(),
                           D2D1::RectF(rc.right - 195.0f, rc.top + 8.0f, rc.right - 14.0f, rc.top + 32.0f), brush_.Get());
        }

        outChartRc = D2D1::RectF(rc.left + 14.0f, rc.top + 36.0f, rc.right - 14.0f, rc.bottom - bottomReserve);
        brush_->SetColor(theme_.isDark ? ColorHex(0x16181C) : ColorHex(0xFAFBFD));
        rt_->FillRoundedRectangle(D2D1::RoundedRect(outChartRc, 5.0f, 5.0f), brush_.Get());

        brush_->SetColor(theme_.borderSubtle);
        for (int g = 1; g <= 3; ++g) {
            float gy = outChartRc.top + (outChartRc.bottom - outChartRc.top) * (static_cast<float>(g) * 0.25f);
            rt_->DrawLine(D2D1::Point2F(outChartRc.left + 2.0f, gy), D2D1::Point2F(outChartRc.right - 2.0f, gy), brush_.Get(), 1.0f);
        }

        brush_->SetColor(theme_.borderSubtle);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(rc, 8.0f, 8.0f), brush_.Get(), 1.0f);
        return rc;
    };

    auto renderMetricPanel = [&](MetricKind kind, float px, float py) {
        if (kind == MetricKind::Cpu) {
            D2D1_RECT_F rcChart{};
            D2D1_RECT_F rc = drawPanelFrame(px, py, I18n::Tr(I18n::S::PerfCpuTitle),
                                            FormatPercent(sysSnap_.totalCpuPercent, settings_.showDecimals),
                                            theme_.chartBlue, rcChart, 62.0f);
            DrawSparkline(rcChart, histCpu_, histHead_, 100.0f, theme_.chartBlue, 0.20f);
            brush_->SetColor(theme_.borderSubtle);
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcChart, 6.0f, 6.0f), brush_.Get(), 1.0f);

            if (!sysSnap_.perCoreCpuPercent.empty()) {
                size_t cores = sysSnap_.perCoreCpuPercent.size();
                float barAreaL = rc.left + 14.0f;
                float barAreaR = rc.right - 14.0f;
                float barTop   = rcChart.bottom + 8.0f;
                float barBot   = rc.bottom - 28.0f;
                float barH     = std::max(8.0f, barBot - barTop);
                float gapC     = cores > 16 ? 2.0f : 3.5f;
                float bw       = std::max(3.0f, (barAreaR - barAreaL - gapC * static_cast<float>(cores - 1)) / static_cast<float>(cores));

                for (size_t c = 0; c < cores; ++c) {
                    float bx = barAreaL + static_cast<float>(c) * (bw + gapC);
                    D2D1_RECT_F bg = D2D1::RectF(bx, barTop, bx + bw, barBot);
                    brush_->SetColor(theme_.bgInput);
                    rt_->FillRoundedRectangle(D2D1::RoundedRect(bg, 2.0f, 2.0f), brush_.Get());

                    float ratio = std::clamp(static_cast<float>(sysSnap_.perCoreCpuPercent[c] / 100.0), 0.05f, 1.0f);
                    float fh = barH * ratio;
                    brush_->SetColor(sysSnap_.perCoreCpuPercent[c] >= 80.0 ? theme_.red :
                                     (sysSnap_.perCoreCpuPercent[c] >= 45.0 ? theme_.amber : theme_.chartBlue));
                    rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bx, barBot - fh, bx + bw, barBot), 2.0f, 2.0f), brush_.Get());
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
            D2D1_RECT_F rc = drawPanelFrame(px, py, I18n::Tr(I18n::S::PerfMemTitle),
                                            FormatBytesMemory(sysSnap_.memUsedBytes) + L" / " + FormatBytesMemory(sysSnap_.memTotalBytes),
                                            theme_.purple, rcChart, 62.0f);
            DrawSparkline(rcChart, histMem_, histHead_, 100.0f, theme_.purple, 0.20f);
            brush_->SetColor(theme_.borderSubtle);
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcChart, 6.0f, 6.0f), brush_.Get(), 1.0f);

            if (sysSnap_.memTotalBytes > 0) {
                float barL = rc.left + 14.0f;
                float barR = rc.right - 14.0f;
                float barW = barR - barL;
                float barY = rcChart.bottom + 11.0f;
                D2D1_RECT_F track = D2D1::RectF(barL, barY, barR, barY + 11.0f);
                brush_->SetColor(theme_.bgInput);
                rt_->FillRoundedRectangle(D2D1::RoundedRect(track, 4.0f, 4.0f), brush_.Get());

                double total = static_cast<double>(sysSnap_.memTotalBytes);
                float usedW = static_cast<float>(std::clamp(static_cast<double>(sysSnap_.memUsedBytes) / total, 0.0, 1.0)) * barW;
                float cacheW = static_cast<float>(std::clamp(static_cast<double>(sysSnap_.cachedBytes) / total, 0.0, 1.0 - (usedW / std::max(1.0f, barW)))) * barW;

                if (usedW > 2.0f) {
                    brush_->SetColor(theme_.purple);
                    rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(barL, barY, barL + usedW, barY + 11.0f), 4.0f, 4.0f), brush_.Get());
                }
                if (cacheW > 2.0f) {
                    brush_->SetColor(theme_.cyan);
                    rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(barL + usedW + 2.0f, barY, std::min(barR, barL + usedW + cacheW), barY + 11.0f), 3.0f, 3.0f), brush_.Get());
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
            const float driveStripH = rows == 0 ? 0.0f : (rows == 1 ? 28.0f : 56.0f);
            const float reserveH = 32.0f + (rows > 0 ? (driveStripH + 8.0f) : 0.0f);

            D2D1_RECT_F rcChart{};
            D2D1_RECT_F rc = drawPanelFrame(px, py, I18n::Tr(I18n::S::PerfDiskTitle),
                                            FormatBytesRate(sysSnap_.diskReadBytesPerSec + sysSnap_.diskWriteBytesPerSec),
                                            theme_.green, rcChart, reserveH);
            DrawDualSparkline(rcChart, histDiskRead_, histDiskWrite_, histHead_, theme_.green, theme_.cyan);
            brush_->SetColor(theme_.borderSubtle);
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcChart, 6.0f, 6.0f), brush_.Get(), 1.0f);

            // Multi-drive live breakdown cards (up to 4 physical drives)
            if (shownDrives > 0) {
                float stripL = rc.left + 14.0f;
                float stripR = rc.right - 14.0f;
                float stripTop = rcChart.bottom + 7.0f;
                size_t cols = (shownDrives == 1) ? 1 : 2;
                float cellGap = 8.0f;
                float itemW = (stripR - stripL - (cols > 1 ? cellGap : 0.0f)) / static_cast<float>(cols);
                float itemH = 24.0f;

                for (size_t d = 0; d < shownDrives; ++d) {
                    const auto& drv = sysSnap_.disks[d];
                    size_t col = d % cols;
                    size_t row = d / cols;
                    float dx0 = stripL + static_cast<float>(col) * (itemW + cellGap);
                    float dy0 = stripTop + static_cast<float>(row) * (itemH + 4.0f);
                    D2D1_RECT_F dRc = D2D1::RectF(dx0, dy0, dx0 + itemW, dy0 + itemH);

                    brush_->SetColor(theme_.bgElevated);
                    rt_->FillRoundedRectangle(D2D1::RoundedRect(dRc, 4.5f, 4.5f), brush_.Get());
                    brush_->SetColor(theme_.borderSubtle);
                    rt_->DrawRoundedRectangle(D2D1::RoundedRect(dRc, 4.5f, 4.5f), brush_.Get(), 1.0f);

                    if (drv.activePercent > 0.5) {
                        float fw = std::max(3.0f, (itemW - 6.0f) * static_cast<float>(std::clamp(drv.activePercent / 100.0, 0.0, 1.0)));
                        brush_->SetColor(drv.activePercent >= 80.0 ? theme_.amber : theme_.green);
                        rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(dx0 + 3.0f, dRc.bottom - 2.5f, dx0 + 3.0f + fw, dRc.bottom - 0.5f), 1.0f, 1.0f), brush_.Get());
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
                        fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                        fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                        brush_->SetColor(theme_.textPrimary);
                        rt_->DrawTextW(drvTag, static_cast<UINT32>(std::wcslen(drvTag)), fmtBadge_.Get(),
                                       D2D1::RectF(dx0 + 7.0f, dy0, dx0 + itemW * 0.48f, dy0 + itemH - 1.0f), brush_.Get());

                        fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                        brush_->SetColor((drv.readBytesPerSec + drv.writeBytesPerSec) >= 1024.0 ? theme_.green : theme_.textMuted);
                        rt_->DrawTextW(drvRate, static_cast<UINT32>(std::wcslen(drvRate)), fmtBadge_.Get(),
                                       D2D1::RectF(dx0 + itemW * 0.44f, dy0, dRc.right - 7.0f, dy0 + itemH - 1.0f), brush_.Get());
                    }
                }
            }

            wchar_t diskFoot[192];
            if (driveCount > 0) {
                std::swprintf(diskFoot, 192, I18n::Tr(I18n::S::PerfDiskFootMultiFmt),
                              FormatBytesRate(sysSnap_.diskReadBytesPerSec).c_str(),
                              FormatBytesRate(sysSnap_.diskWriteBytesPerSec).c_str(),
                              driveCount);
            } else {
                std::swprintf(diskFoot, 192, I18n::Tr(I18n::S::PerfDiskFootPlainFmt),
                              FormatBytesRate(sysSnap_.diskReadBytesPerSec).c_str(),
                              FormatBytesRate(sysSnap_.diskWriteBytesPerSec).c_str());
            }
            if (fmtCardSub_) {
                fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textSecondary);
                rt_->DrawTextW(diskFoot, static_cast<UINT32>(std::wcslen(diskFoot)), fmtCardSub_.Get(),
                               D2D1::RectF(rc.left + 14.0f, rc.bottom - 26.0f, rc.right - 14.0f, rc.bottom - 5.0f), brush_.Get());
            }
            return;
        }

        if (kind == MetricKind::Network) {
            D2D1_RECT_F rcChart{};
            D2D1_RECT_F rc = drawPanelFrame(px, py, I18n::Tr(I18n::S::PerfNetTitle),
                                            FormatCompactRate(sysSnap_.netRecvBytesPerSec + sysSnap_.netSendBytesPerSec, settings_.netUnitMode),
                                            theme_.amber, rcChart, 34.0f);
            DrawDualSparkline(rcChart, histNetDown_, histNetUp_, histHead_, theme_.green, theme_.amber);
            brush_->SetColor(theme_.borderSubtle);
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcChart, 6.0f, 6.0f), brush_.Get(), 1.0f);

            wchar_t netFoot[160];
            std::swprintf(netFoot, 160, I18n::Tr(I18n::S::PerfNetFootFmt),
                          FormatCompactRate(sysSnap_.netRecvBytesPerSec, settings_.netUnitMode).c_str(),
                          FormatCompactRate(sysSnap_.netSendBytesPerSec, settings_.netUnitMode).c_str());
            if (fmtCardSub_) {
                fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textSecondary);
                rt_->DrawTextW(netFoot, static_cast<UINT32>(std::wcslen(netFoot)), fmtCardSub_.Get(),
                               D2D1::RectF(rc.left + 14.0f, rc.bottom - 28.0f, rc.right - 14.0f, rc.bottom - 6.0f), brush_.Get());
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
            brush_->SetColor(theme_.borderSubtle);
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcChart, 6.0f, 6.0f), brush_.Get(), 1.0f);

            float barL = rc.left + 14.0f;
            float barR = rc.right - 14.0f;
            float barW = barR - barL;
            float barY = rcChart.bottom + 11.0f;
            D2D1_RECT_F track = D2D1::RectF(barL, barY, barR, barY + 11.0f);
            brush_->SetColor(theme_.bgInput);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(track, 4.0f, 4.0f), brush_.Get());

            if (sysSnap_.gpuVramTotalBytes > 0) {
                float usedW = static_cast<float>(std::clamp(
                    static_cast<double>(sysSnap_.gpuVramUsedBytes) / static_cast<double>(sysSnap_.gpuVramTotalBytes),
                    0.0, 1.0)) * barW;
                if (usedW > 2.0f) {
                    brush_->SetColor(theme_.cyan);
                    rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(barL, barY, barL + usedW, barY + 11.0f), 4.0f, 4.0f), brush_.Get());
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

    renderMetricPanel(settings_.dashboardMetrics[0], padX,               viewTop);
    renderMetricPanel(settings_.dashboardMetrics[1], padX + cellW + gap, viewTop);
    renderMetricPanel(settings_.dashboardMetrics[2], padX,               viewTop + cellH + gap);
    renderMetricPanel(settings_.dashboardMetrics[3], padX + cellW + gap, viewTop + cellH + gap);
}

void MainWindow::RenderServicesView(float W, float viewTop, float viewBottom) {
    const float padX = 16.0f;
    const float hdrH = 34.0f;
    const float scrollW = 8.0f;

    D2D1_RECT_F rcContainer = D2D1::RectF(padX, viewTop, W - padX, viewBottom);
    rcTableHeader_ = D2D1::RectF(padX, viewTop, W - padX, viewTop + hdrH);
    rcTableBody_   = D2D1::RectF(padX, viewTop + hdrH, W - padX - scrollW - 4.0f, viewBottom);
    rcScrollTrack_ = D2D1::RectF(W - padX - scrollW - 2.0f, viewTop + hdrH + 4.0f, W - padX - 2.0f, viewBottom - 4.0f);
    ClampScrollOffset();

    brush_->SetColor(theme_.bgSurface);
    rt_->FillRoundedRectangle(D2D1::RoundedRect(rcContainer, 10.0f, 10.0f), brush_.Get());
    brush_->SetColor(theme_.bgElevated);
    rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(padX, viewTop, W - padX, viewTop + hdrH + 6.0f), 10.0f, 10.0f), brush_.Get());
    brush_->SetColor(theme_.bgSurface);
    rt_->FillRectangle(D2D1::RectF(padX, viewTop + hdrH, W - padX, viewTop + hdrH + 8.0f), brush_.Get());
    brush_->SetColor(theme_.borderSubtle);
    rt_->DrawLine(D2D1::Point2F(padX, viewTop + hdrH), D2D1::Point2F(W - padX, viewTop + hdrH), brush_.Get(), 1.0f);

    float cNameL = padX + 14.0f, cNameR = padX + 230.0f;
    float cPidR  = rcTableBody_.right - 108.0f;
    float cPidL  = cPidR - 72.0f;
    float cStL   = cPidR + 8.0f;
    float cDescL = cNameR + 10.0f, cDescR = cPidL - 8.0f;

    if (fmtColHeader_) {
        fmtColHeader_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(theme_.textSecondary);
        fmtColHeader_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        const wchar_t* sName = I18n::Tr(I18n::S::SvcColName);
        const wchar_t* sDesc = I18n::Tr(I18n::S::SvcColDesc);
        const wchar_t* sStat = I18n::Tr(I18n::S::SvcColStatus);
        rt_->DrawTextW(sName, static_cast<UINT32>(std::wcslen(sName)), fmtColHeader_.Get(), D2D1::RectF(cNameL, viewTop, cNameR, viewTop + hdrH), brush_.Get());
        rt_->DrawTextW(sDesc, static_cast<UINT32>(std::wcslen(sDesc)), fmtColHeader_.Get(), D2D1::RectF(cDescL, viewTop, cDescR, viewTop + hdrH), brush_.Get());
        fmtColHeader_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
        rt_->DrawTextW(L"PID", 3, fmtColHeader_.Get(), D2D1::RectF(cPidL, viewTop, cPidR, viewTop + hdrH), brush_.Get());
        fmtColHeader_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        rt_->DrawTextW(sStat, static_cast<UINT32>(std::wcslen(sStat)), fmtColHeader_.Get(), D2D1::RectF(cStL, viewTop, rcTableBody_.right - 8.0f, viewTop + hdrH), brush_.Get());
    }

    rt_->PushAxisAlignedClip(rcTableBody_, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    float curY = rcTableBody_.top - scrollY_;
    for (size_t i = 0; i < filteredServiceIndices_.size(); ++i) {
        float nextY = curY + kSecRowH;
        if (nextY < rcTableBody_.top) { curY = nextY; continue; }
        if (curY > rcTableBody_.bottom) break;

        const auto& svc = services_[filteredServiceIndices_[i]];
        D2D1_RECT_F rcRow = D2D1::RectF(rcTableBody_.left + 4.0f, curY + 1.0f, rcTableBody_.right - 2.0f, nextY - 1.0f);
        if (static_cast<int>(i) == selectedRow_) {
            brush_->SetColor(theme_.bgRowSelected);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcRow, 6.0f, 6.0f), brush_.Get());
        } else if (static_cast<int>(i) == hoveredRow_) {
            brush_->SetColor(theme_.bgRowHover);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcRow, 6.0f, 6.0f), brush_.Get());
        } else if (i > 0) {
            brush_->SetColor(theme_.borderSubtle);
            rt_->DrawLine(D2D1::Point2F(cNameL, curY), D2D1::Point2F(rcTableBody_.right - 8.0f, curY), brush_.Get(), 1.0f);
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
        D2D1_RECT_F rcPill = D2D1::RectF(cStL + 10.0f, midY - 10.0f, rcTableBody_.right - 14.0f, midY + 10.0f);
        brush_->SetColor(running ? theme_.greenSoft : theme_.bgInput);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcPill, 5.0f, 5.0f), brush_.Get());
        if (fmtBadge_) {
            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(running ? theme_.green : theme_.textMuted);
            const wchar_t* st = I18n::Tr(running ? I18n::S::SvcRunning : I18n::S::SvcStopped);
            rt_->DrawTextW(st, static_cast<UINT32>(std::wcslen(st)), fmtBadge_.Get(), rcPill, brush_.Get());
        }
        curY = nextY;
    }
    rt_->PopAxisAlignedClip();

    // Scrollbar
    float trackH = rcScrollTrack_.bottom - rcScrollTrack_.top;
    if (maxScrollY_ > 1.0f && trackH > 20.0f) {
        float viewH = rcTableBody_.bottom - rcTableBody_.top;
        float thumbH = std::clamp((viewH / (viewH + maxScrollY_)) * trackH, 28.0f, trackH);
        float thumbY = rcScrollTrack_.top + (scrollY_ / maxScrollY_) * (trackH - thumbH);
        rcScrollThumb_ = D2D1::RectF(rcScrollTrack_.left + 1.5f, thumbY, rcScrollTrack_.right - 1.5f, thumbY + thumbH);
        brush_->SetColor(draggingScrollbar_ ? theme_.accent : theme_.borderStrong);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcScrollThumb_, 3.0f, 3.0f), brush_.Get());
    } else {
        rcScrollThumb_ = D2D1::RectF(0, 0, 0, 0);
    }

    brush_->SetColor(theme_.borderSubtle);
    rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcContainer, 10.0f, 10.0f), brush_.Get(), 1.0f);
}

void MainWindow::RenderStartupView(float W, float viewTop, float viewBottom) {
    const float padX = 16.0f;
    const float hdrH = 34.0f;
    const float scrollW = 8.0f;

    D2D1_RECT_F rcContainer = D2D1::RectF(padX, viewTop, W - padX, viewBottom);
    rcTableHeader_ = D2D1::RectF(padX, viewTop, W - padX, viewTop + hdrH);
    rcTableBody_   = D2D1::RectF(padX, viewTop + hdrH, W - padX - scrollW - 4.0f, viewBottom);
    rcScrollTrack_ = D2D1::RectF(W - padX - scrollW - 2.0f, viewTop + hdrH + 4.0f, W - padX - 2.0f, viewBottom - 4.0f);
    ClampScrollOffset();

    brush_->SetColor(theme_.bgSurface);
    rt_->FillRoundedRectangle(D2D1::RoundedRect(rcContainer, 10.0f, 10.0f), brush_.Get());
    brush_->SetColor(theme_.bgElevated);
    rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(padX, viewTop, W - padX, viewTop + hdrH + 6.0f), 10.0f, 10.0f), brush_.Get());
    brush_->SetColor(theme_.bgSurface);
    rt_->FillRectangle(D2D1::RectF(padX, viewTop + hdrH, W - padX, viewTop + hdrH + 8.0f), brush_.Get());
    brush_->SetColor(theme_.borderSubtle);
    rt_->DrawLine(D2D1::Point2F(padX, viewTop + hdrH), D2D1::Point2F(W - padX, viewTop + hdrH), brush_.Get(), 1.0f);

    float cNameL = padX + 14.0f, cNameR = padX + 230.0f;
    float cStL   = rcTableBody_.right - 96.0f;
    float cScopeR = cStL - 8.0f;
    float cScopeL = cScopeR - 86.0f;
    float cCmdL  = cNameR + 10.0f, cCmdR = cScopeL - 10.0f;

    if (fmtColHeader_) {
        fmtColHeader_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(theme_.textSecondary);
        fmtColHeader_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        const wchar_t* tName  = I18n::Tr(I18n::S::StColName);
        const wchar_t* tCmd   = I18n::Tr(I18n::S::StColCmd);
        const wchar_t* tScope = I18n::Tr(I18n::S::StColScope);
        const wchar_t* tStat  = I18n::Tr(I18n::S::StColStatus);
        rt_->DrawTextW(tName, static_cast<UINT32>(std::wcslen(tName)), fmtColHeader_.Get(), D2D1::RectF(cNameL, viewTop, cNameR, viewTop + hdrH), brush_.Get());
        rt_->DrawTextW(tCmd, static_cast<UINT32>(std::wcslen(tCmd)), fmtColHeader_.Get(), D2D1::RectF(cCmdL, viewTop, cCmdR, viewTop + hdrH), brush_.Get());
        fmtColHeader_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        rt_->DrawTextW(tScope, static_cast<UINT32>(std::wcslen(tScope)), fmtColHeader_.Get(), D2D1::RectF(cScopeL, viewTop, cScopeR, viewTop + hdrH), brush_.Get());
        rt_->DrawTextW(tStat, static_cast<UINT32>(std::wcslen(tStat)), fmtColHeader_.Get(), D2D1::RectF(cStL - 12.0f, viewTop, rcTableBody_.right - 6.0f, viewTop + hdrH), brush_.Get());
    }

    rt_->PushAxisAlignedClip(rcTableBody_, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    float curY = rcTableBody_.top - scrollY_;
    for (size_t i = 0; i < filteredStartupIndices_.size(); ++i) {
        float nextY = curY + kSecRowH;
        if (nextY < rcTableBody_.top) { curY = nextY; continue; }
        if (curY > rcTableBody_.bottom) break;

        const auto& app = startupApps_[filteredStartupIndices_[i]];
        D2D1_RECT_F rcRow = D2D1::RectF(rcTableBody_.left + 4.0f, curY + 1.0f, rcTableBody_.right - 2.0f, nextY - 1.0f);
        if (static_cast<int>(i) == selectedRow_) {
            brush_->SetColor(theme_.bgRowSelected);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcRow, 6.0f, 6.0f), brush_.Get());
        } else if (static_cast<int>(i) == hoveredRow_) {
            brush_->SetColor(theme_.bgRowHover);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcRow, 6.0f, 6.0f), brush_.Get());
        } else if (i > 0) {
            brush_->SetColor(theme_.borderSubtle);
            rt_->DrawLine(D2D1::Point2F(cNameL, curY), D2D1::Point2F(rcTableBody_.right - 8.0f, curY), brush_.Get(), 1.0f);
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

        D2D1_RECT_F rcPill = D2D1::RectF(cStL + 8.0f, midY - 10.0f, rcTableBody_.right - 12.0f, midY + 10.0f);
        brush_->SetColor(app.isEnabled ? theme_.greenSoft : theme_.amberSoft);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcPill, 5.0f, 5.0f), brush_.Get());
        if (fmtBadge_) {
            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(app.isEnabled ? theme_.green : theme_.amber);
            const wchar_t* st = I18n::Tr(app.isEnabled ? I18n::S::StEnabled : I18n::S::StDisabled);
            rt_->DrawTextW(st, static_cast<UINT32>(std::wcslen(st)), fmtBadge_.Get(), rcPill, brush_.Get());
        }
        curY = nextY;
    }
    rt_->PopAxisAlignedClip();

    brush_->SetColor(theme_.borderSubtle);
    rt_->DrawRoundedRectangle(D2D1::RoundedRect(rcContainer, 10.0f, 10.0f), brush_.Get(), 1.0f);
}

