#include "main_window_internal.h"

using namespace MwInternal;

void MainWindow::RenderProcessTable(float contentL, float W, float tableTop, float tableBottom) {
    const float padR = 12.0f;
    const float hdrH = settings_.compactTableRows ? 34.0f : 38.0f;
    const float scrollW = 8.0f;

    D2D1_RECT_F rcContainer = D2D1::RectF(contentL, tableTop, W - padR, tableBottom);
    rcTableHeader_ = D2D1::RectF(contentL, tableTop, W - padR, tableTop + hdrH);
    rcTableBody_   = D2D1::RectF(contentL, tableTop + hdrH, W - padR - scrollW - 4.0f, tableBottom);
    rcScrollTrack_ = D2D1::RectF(W - padR - scrollW - 2.0f, tableTop + hdrH + 4.0f, W - padR - 2.0f, tableBottom - 4.0f);

    const float tableL = rcTableBody_.left;
    const float tableR = rcTableBody_.right;
    const float tableW = std::max(360.0f, tableR - tableL);

    float wWatch = std::clamp(static_cast<float>(settings_.procColWatchW), 36.0f, 84.0f);
    float wPid   = std::clamp(static_cast<float>(settings_.procColPidW),   52.0f, 200.0f);
    float wCpu   = std::clamp(static_cast<float>(settings_.procColCpuW),   64.0f, 240.0f);
    float wMem   = std::clamp(static_cast<float>(settings_.procColMemW),   86.0f, 300.0f);
    float wDisk  = std::clamp(static_cast<float>(settings_.procColDiskW),  72.0f, 240.0f);
    float defaultExtraW = (settings_.extraColumn == ExtraColumnMode::Commit) ? 92.0f : 72.0f;
    float wExtra = (settings_.procColExtraW > 0)
        ? std::clamp(static_cast<float>(settings_.procColExtraW), 60.0f, 240.0f)
        : defaultExtraW;

    // Name column flexes smoothly; if window shrinks, trim right columns gracefully down to minimums
    const float minNameW = 160.0f;
    float fixedSum = wWatch + wPid + wCpu + wMem + wDisk + wExtra;
    if (tableW - fixedSum < minNameW) {
        float deficit = minNameW - (tableW - fixedSum);
        float* colsPtr[6] = { &wWatch, &wPid, &wCpu, &wMem, &wDisk, &wExtra };
        const float mins[6] = { 36.0f, 52.0f, 64.0f, 86.0f, 72.0f, 60.0f };
        float slack = 0.0f;
        for (int k = 0; k < 6; ++k) slack += std::max(0.0f, *colsPtr[k] - mins[k]);
        if (slack > 0.5f) {
            float ratio = std::min(1.0f, deficit / slack);
            for (int k = 0; k < 6; ++k) {
                *colsPtr[k] -= std::max(0.0f, *colsPtr[k] - mins[k]) * ratio;
            }
        }
    }

    cols_.extraRight = tableR;          cols_.extraLeft = cols_.extraRight - wExtra;
    cols_.diskRight  = cols_.extraLeft; cols_.diskLeft  = cols_.diskRight  - wDisk;
    cols_.memRight   = cols_.diskLeft;  cols_.memLeft   = cols_.memRight   - wMem;
    cols_.cpuRight   = cols_.memLeft;   cols_.cpuLeft   = cols_.cpuRight   - wCpu;
    cols_.pidRight   = cols_.cpuLeft;   cols_.pidLeft   = cols_.pidRight   - wPid;
    cols_.watchLeft  = tableL;
    cols_.watchRight = cols_.watchLeft + wWatch;
    cols_.nameLeft   = cols_.watchRight;
    cols_.nameRight  = std::max(cols_.nameLeft + 80.0f, cols_.pidLeft);

    ClampScrollOffset();
    DrawTableCardShell(rcContainer, hdrH, true);

    const auto sortColor = sortCol_ == SortColumn::Cpu ? theme_.chartBlue :
                           sortCol_ == SortColumn::Memory ? theme_.purple :
                           sortCol_ == SortColumn::DiskIo ? theme_.green : theme_.accent;

    auto drawColHdr = [&](int hdrIdx, float x0, float x1, const wchar_t* title, SortColumn col, bool sortable, DWRITE_TEXT_ALIGNMENT align) {
        if (!fmtColHeader_) return;
        bool isSorted = sortable && (sortCol_ == col);
        bool isHov = sortable && (hoveredColHdr_ == hdrIdx);
        if (isSorted || isHov) {
            auto tint = isSorted ? sortColor : theme_.textSecondary;
            tint.a = (theme_.isDark ? 0.13f : 0.075f) + (isHov ? 0.04f : 0.0f);
            brush_->SetColor(tint);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x0 + 2.0f, tableTop + 4.0f, x1 - 2.0f, tableTop + hdrH - 4.0f), 4.5f, 4.5f), brush_.Get());
        }
        fmtColHeader_->SetTextAlignment(align);
        fmtColHeader_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(isSorted ? sortColor : (isHov ? theme_.textPrimary : theme_.textSecondary));

        float textLeft = x0 + 6.0f;
        float textRight = x1 - (isSorted && align == DWRITE_TEXT_ALIGNMENT_TRAILING ? 18.0f : 8.0f);
        rt_->DrawTextW(title, static_cast<UINT32>(std::wcslen(title)), fmtColHeader_.Get(),
                       D2D1::RectF(textLeft, tableTop, textRight, tableTop + hdrH), brush_.Get());

        if (isSorted) {
            float arrowX = x1 - 10.0f;
            if (align != DWRITE_TEXT_ALIGNMENT_TRAILING) {
                float tw = MeasureTextWidthDip(title, fmtColHeader_.Get(), std::max(20.0f, textRight - textLeft - 14.0f));
                arrowX = std::min(textRight - 6.0f, textLeft + tw + 9.0f);
            }
            UiDraw::DrawIconArrowVertical(rt_, brush_.Get(), roundStroke_.Get(),
                                          arrowX, tableTop + hdrH * 0.5f, 4.0f, sortDesc_, sortColor);
        }
    };

    drawColHdr(-1, cols_.watchLeft, cols_.watchRight, I18n::Tr(I18n::S::ColPin), SortColumn::Name, false, DWRITE_TEXT_ALIGNMENT_CENTER);

    float inlineRight = cols_.nameRight - 6.0f;
    auto headerButton = [&](D2D1_RECT_F& rc, int id, const wchar_t* label, bool active) {
        const float width = std::ceil(MeasureTextWidthDip(label, fmtBadge_.Get(), 110)) + 16;
        if (inlineRight - width < cols_.nameLeft + 54.0f) {
            rc = {};
            return;
        }
        const bool highlighted = active || hoveredBtnId_ == id;
        rc = D2D1::RectF(inlineRight - width, tableTop + 6, inlineRight, tableTop + hdrH - 6);
        inlineRight = rc.left - 5;
        brush_->SetColor(highlighted ? theme_.accentSoft : theme_.bgInput);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 6, 6), brush_.Get());
        if (fmtBadge_) {
            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(highlighted ? theme_.accent : theme_.textSecondary);
            rt_->DrawTextW(label, static_cast<UINT32>(std::wcslen(label)), fmtBadge_.Get(), rc, brush_.Get());
        }
    };
    if (!settings_.flatProcessView) {
        headerButton(rcBtnExpandAll_, 5, I18n::Tr(allExpanded_ ? I18n::S::PillCollapseAll : I18n::S::PillExpandAll), false);
    } else {
        rcBtnExpandAll_ = {};
    }
    headerButton(rcBtnViewMode_, 13, I18n::Tr(settings_.flatProcessView ? I18n::S::PillFlatView : I18n::S::PillGroupView),
                 settings_.flatProcessView);

    drawColHdr(0, cols_.nameLeft, inlineRight,
               I18n::Tr(settings_.flatProcessView ? I18n::S::ColProcRole : I18n::S::ColGroupRole),
               SortColumn::Name, true, DWRITE_TEXT_ALIGNMENT_LEADING);

    drawColHdr(1, cols_.pidLeft,  cols_.pidRight,  L"PID", SortColumn::Pid, true, DWRITE_TEXT_ALIGNMENT_TRAILING);
    drawColHdr(2, cols_.cpuLeft,  cols_.cpuRight,  L"CPU", SortColumn::Cpu, true, DWRITE_TEXT_ALIGNMENT_TRAILING);
    drawColHdr(3, cols_.memLeft,  cols_.memRight,  I18n::Tr(I18n::S::ColPrivWs), SortColumn::Memory, true, DWRITE_TEXT_ALIGNMENT_TRAILING);
    drawColHdr(4, cols_.diskLeft, cols_.diskRight, I18n::Tr(I18n::S::ColDiskIo), SortColumn::DiskIo, true, DWRITE_TEXT_ALIGNMENT_TRAILING);

    SortColumn extraSort = (settings_.extraColumn == ExtraColumnMode::Handles) ? SortColumn::Handles :
                           (settings_.extraColumn == ExtraColumnMode::Commit ? SortColumn::Commit : SortColumn::Threads);
    const wchar_t* extraTitle = (settings_.extraColumn == ExtraColumnMode::Handles) ? I18n::Tr(I18n::S::ColHandles) :
                                (settings_.extraColumn == ExtraColumnMode::Commit ? I18n::Tr(I18n::S::ColCommit) : I18n::Tr(I18n::S::ColThreads));
    drawColHdr(5, cols_.extraLeft, cols_.extraRight, extraTitle, extraSort, true, DWRITE_TEXT_ALIGNMENT_TRAILING);

    // Virtualized Table Body
    rt_->PushAxisAlignedClip(rcTableBody_, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    auto measureTextWidth = [&](std::wstring_view text, IDWriteTextFormat* fmt, float maxW) -> float {
        if (!dwriteFactory_ || !fmt || text.empty() || maxW <= 0.0f) return 0.0f;
        ComPtr<IDWriteTextLayout> layout;
        if (FAILED(dwriteFactory_->CreateTextLayout(
                text.data(), static_cast<UINT32>(text.size()), fmt, maxW, 32.0f, layout.GetAddressOf()))) {
            return static_cast<float>(text.size()) * 7.5f;
        }
        DWRITE_TEXT_METRICS tm{};
        layout->GetMetrics(&tm);
        return tm.widthIncludingTrailingWhitespace;
    };

    auto drawPill = [&](float x, float centerY, std::wstring_view text, const D2D1_COLOR_F& fg, const D2D1_COLOR_F& bg, float maxRight) -> float {
        if (!fmtBadge_ || text.empty() || x + 22.0f > maxRight) return x;
        float tw = measureTextWidth(text, fmtBadge_.Get(), maxRight - x - 12.0f);
        float pw = std::min(tw + 11.0f, maxRight - x);
        D2D1_RECT_F rcP = D2D1::RectF(x, centerY - 9.0f, x + pw, centerY + 9.0f);
        brush_->SetColor(bg);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcP, 4.5f, 4.5f), brush_.Get());
        fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(fg);
        rt_->DrawTextW(text.data(), static_cast<UINT32>(text.size()), fmtBadge_.Get(), rcP, brush_.Get());
        return rcP.right + 6.0f;
    };

    auto drawWebViewAttributedIcon = [&](
        const D2D1_RECT_F& rcIcon,
        const std::wstring& hostIconPath,
        const std::wstring& wvExePath,
        std::wstring_view fallbackName,
        bool isSys,
        const D2D1_COLOR_F& haloBg) {
        ID2D1Bitmap* hostBmp = !hostIconPath.empty() ? iconCache_.GetOrLoadIcon(rt_, hostIconPath, 24) : nullptr;
        ID2D1Bitmap* wvBmp   = !wvExePath.empty()    ? iconCache_.GetOrLoadIcon(rt_, wvExePath, 24)    : nullptr;
        if (hostBmp) {
            rt_->DrawBitmap(hostBmp, rcIcon, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            if (wvBmp && !EqualsIgnoreCase(hostIconPath, wvExePath)) {
                const float badgeSz = 9.5f;
                D2D1_RECT_F rcSub = D2D1::RectF(
                    rcIcon.right - badgeSz + 2.0f, rcIcon.bottom - badgeSz + 2.0f,
                    rcIcon.right + 2.0f,           rcIcon.bottom + 2.0f);
                brush_->SetColor(haloBg);
                rt_->FillEllipse(D2D1::Ellipse(
                    D2D1::Point2F((rcSub.left + rcSub.right) * 0.5f, (rcSub.top + rcSub.bottom) * 0.5f),
                    badgeSz * 0.5f + 1.0f, badgeSz * 0.5f + 1.0f), brush_.Get());
                rt_->DrawBitmap(wvBmp, rcSub, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            }
        } else if (wvBmp) {
            rt_->DrawBitmap(wvBmp, rcIcon, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        } else {
            UiDraw::DrawFallbackProcessIcon(rt_, brush_.Get(), fmtBadge_.Get(), rcIcon, fallbackName, isSys, theme_);
        }
    };

    if (flatRows_.empty() && fmtNav_) {
        fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(theme_.textMuted);
        const wchar_t* emptyTxt = I18n::Tr(onlyWatchedFilter_ ? I18n::S::EmptyPinnedHint : I18n::S::EmptySearchHint);
        rt_->DrawTextW(emptyTxt, static_cast<UINT32>(std::wcslen(emptyTxt)), fmtNav_.Get(), rcTableBody_, brush_.Get());
    }

    const auto& groups = grouper_.GetFullGroups();
    // Compare the selected resource against the largest filtered group (or process in flat view).
    // In ascending order the last row may be a child of the largest group.
    const bool showBars = sortCol_ == SortColumn::Memory || sortCol_ == SortColumn::Cpu || sortCol_ == SortColumn::DiskIo;
    const float barLeft = (sortCol_ == SortColumn::Memory ? cols_.memLeft :
                           sortCol_ == SortColumn::Cpu ? cols_.cpuLeft : cols_.diskLeft) + 4;
    const float barRight = (sortCol_ == SortColumn::Memory ? cols_.memRight :
                            sortCol_ == SortColumn::Cpu ? cols_.cpuRight : cols_.diskRight) - 4;
    auto resourceValue = [&](const FlatTableRow& row, bool group) -> double {
        const auto& g = groups[row.groupIndex];
        const auto* m = !group && row.memberIndex < g.members.size() ? &g.members[row.memberIndex] : nullptr;
        if (sortCol_ == SortColumn::Memory) return static_cast<double>(m ? m->privateWorkingSet : g.totalPrivateWorkingSet);
        if (sortCol_ == SortColumn::Cpu) return m ? m->cpuPercent : g.totalCpuPercent;
        return m ? m->ioBytesPerSec : g.totalIoBytesPerSec;
    };
    double maxValue = 0;
    if (showBars && !flatRows_.empty()) {
        const auto& largest = sortDesc_ ? flatRows_.front() : flatRows_.back();
        if (largest.groupIndex < groups.size()) maxValue = resourceValue(largest, !largest.isFlatDetail);
    }

    const float gH = GroupRowH();
    const float cH = ChildRowH();
    float curY = rcTableBody_.top - scrollY_;

    for (size_t i = 0; i < flatRows_.size(); ++i) {
        const FlatTableRow& row = flatRows_[i];
        const float rowH = (row.isGroupHeader || row.isFlatDetail) ? gH : cH;
        const float nextY = curY + rowH;

        if (nextY < rcTableBody_.top) { curY = nextY; continue; }
        if (curY > rcTableBody_.bottom) break;
        if (row.groupIndex >= groups.size()) { curY = nextY; continue; }

        const ProcessGroupNode& grp = groups[row.groupIndex];
        D2D1_RECT_F rcRow = D2D1::RectF(rcTableBody_.left + 4.0f, curY + 1.0f, rcTableBody_.right - 2.0f, nextY - 1.0f);
        const bool isSel = (static_cast<int>(i) == selectedRow_);
        const bool isHov = (static_cast<int>(i) == hoveredRow_);

        if (isSel) {
            brush_->SetColor(theme_.bgRowSelected);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcRow, 6.0f, 6.0f), brush_.Get());
            brush_->SetColor(theme_.accent);
            rt_->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(rcRow.left + 1.5f, curY + 7.0f, rcRow.left + 4.5f, nextY - 7.0f), 1.5f, 1.5f),
                brush_.Get());
        } else if (isHov) {
            brush_->SetColor(theme_.bgRowHover);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcRow, 6.0f, 6.0f), brush_.Get());
        } else if (!row.isGroupHeader && !row.isFlatDetail) {
            brush_->SetColor(theme_.bgRowAlt);
            rt_->FillRectangle(D2D1::RectF(rcTableBody_.left, curY, rcTableBody_.right, nextY), brush_.Get());
        }

        if ((row.isGroupHeader || row.isFlatDetail) && i > 0 && !isSel && !isHov) {
            brush_->SetColor(theme_.borderSubtle);
            rt_->DrawLine(D2D1::Point2F(cols_.nameLeft, curY), D2D1::Point2F(rcTableBody_.right - 6.0f, curY), brush_.Get(), 1.0f);
        }

        const float midY = (curY + nextY) * 0.5f;
        const D2D1_COLOR_F rowBgCol = isSel ? theme_.bgRowSelected
            : (isHov ? theme_.bgRowHover
            : ((!row.isGroupHeader && !row.isFlatDetail) ? theme_.bgRowAlt : theme_.bgSurface));

        if (maxValue > 0) {
            const float ratio = static_cast<float>(std::clamp(resourceValue(row, row.isGroupHeader) / maxValue, 0.0, 1.0));
            const float width = (barRight - barLeft) * ratio;
            if (width >= 1) {
                auto fill = sortColor;
                fill.a = theme_.isDark ? 0.19f : 0.12f;
                brush_->SetColor(fill);
                const float radius = std::min(width * 0.5f, 4.0f);
                rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(
                    barLeft, midY - 10, barLeft + width, midY + 10), radius, radius), brush_.Get());
            }
        }

        if (row.isGroupHeader) {
            // 1. Sleek Vector Pushpin ("钉选") Toggle
            UiDraw::DrawPinToggle(rt_, brush_.Get(), roundStroke_.Get(),
                                  (cols_.watchLeft + cols_.watchRight) * 0.5f, midY,
                                  row.isWatched, isHov, theme_);

            // 2. Disclosure Chevron
            float xCur = cols_.nameLeft + 4.0f;
            if (grp.totalProcessCount > 1) {
                UiDraw::DrawIconChevron(rt_, brush_.Get(), roundStroke_.Get(),
                                        xCur + 6.0f, midY, 3.8f, row.isExpanded, theme_.textSecondary);
            }
            xCur += 18.0f;

            // 3. App Icon (for standalone WebView2 groups, render calling host icon + mini WebView2 corner badge)
            D2D1_RECT_F rcIcon = D2D1::RectF(xCur, midY - 9.5f, xCur + 19.0f, midY + 9.5f);
            if (grp.isWebViewGroup) {
                drawWebViewAttributedIcon(rcIcon, grp.iconExePath, grp.webViewExePath, grp.displayName, true, rowBgCol);
            } else {
                ID2D1Bitmap* bmp = iconCache_.GetOrLoadIcon(rt_, grp.iconExePath, 24);
                if (bmp) {
                    rt_->DrawBitmap(bmp, rcIcon, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
                } else {
                    bool isSys = grp.isBlacklistedHost || grp.groupKey.starts_with(L"KERNEL:");
                    UiDraw::DrawFallbackProcessIcon(rt_, brush_.Get(), fmtBadge_.Get(), rcIcon,
                                                    grp.displayName, isSys, theme_);
                }
            }
            xCur += 26.0f;

            // 4. Group Name + Badges + Subtitle
            float nameMaxRight = cols_.nameRight - 8.0f;
            float badgeReserve = row.hasFilterBadge ? 132.0f : (grp.totalProcessCount > 1 ? 46.0f : 12.0f);
            if (grp.origin == GroupLayerOrigin::Package) badgeReserve += 42.0f;
            if (grp.isWebViewGroup) badgeReserve += 64.0f;

            float availTitle = std::max(16.0f, nameMaxRight - xCur);
            float maxTitleW = std::min(availTitle, std::max(60.0f, availTitle - badgeReserve));
            float actualTitleW = measureTextWidth(grp.displayName, fmtGroupName_.Get(), maxTitleW);
            float titleDrawW = std::min(actualTitleW + 3.0f, maxTitleW);

            if (fmtGroupName_) {
                fmtGroupName_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtGroupName_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textPrimary);
                rt_->DrawTextW(grp.displayName.c_str(), static_cast<UINT32>(grp.displayName.size()),
                               fmtGroupName_.Get(), D2D1::RectF(xCur, curY, xCur + titleDrawW, nextY), brush_.Get());
            }
            float pillX = xCur + titleDrawW + 6.0f;

            if (grp.origin == GroupLayerOrigin::Package) {
                pillX = drawPill(pillX, midY, L"UWP", theme_.purple, theme_.purpleSoft, nameMaxRight);
            }
            if (grp.isWebViewGroup) {
                D2D1_COLOR_F wvBg = theme_.cyan;
                wvBg.a = theme_.isDark ? 0.18f : 0.11f;
                pillX = drawPill(pillX, midY, L"WebView2", theme_.cyan, wvBg, nameMaxRight);
            }
            if (row.hasFilterBadge) {
                wchar_t fltBuf[48];
                std::swprintf(fltBuf, 48, I18n::Tr(I18n::S::BadgeFilterFmt), row.visibleMatchCount, row.totalMemberCount);
                pillX = drawPill(pillX, midY, fltBuf, theme_.accent, theme_.accentSoft, nameMaxRight);
            } else if (grp.totalProcessCount > 1) {
                wchar_t cntBuf[24];
                std::swprintf(cntBuf, 24, L"%u", grp.totalProcessCount);
                pillX = drawPill(pillX, midY, cntBuf, theme_.textSecondary, theme_.bgInput, nameMaxRight);
            }

            if (!suspendedPids_.empty() || !ecoPids_.empty()) {
                bool anySusp = false, anyEco = false;
                for (const auto& gm : grp.members) {
                    if (suspendedPids_.contains(gm.pid)) anySusp = true;
                    if (ecoPids_.contains(gm.pid)) anyEco = true;
                    if (anySusp && anyEco) break;
                }
                if (anySusp) pillX = drawPill(pillX, midY, I18n::Tr(I18n::S::BadgeSuspended), theme_.amber, theme_.amberSoft, nameMaxRight);
                if (anyEco)  pillX = drawPill(pillX, midY, I18n::Tr(I18n::S::BadgeEco), theme_.green, theme_.greenSoft, nameMaxRight);
            }
            if (recorder_.IsActive()) {
                if (const auto* activeSess = recorder_.GetViewedSession()) {
                    for (const auto& rtTarget : activeSess->targets) {
                        if (rtTarget.groupKey == grp.groupKey) {
                            pillX = drawPill(pillX, midY, I18n::Tr(I18n::S::RecBadgeRecording), theme_.red, theme_.redSoft, nameMaxRight);
                            break;
                        }
                    }
                }
            }

            if (!grp.subtitle.empty() && fmtCardSub_ && pillX + 45.0f < nameMaxRight) {
                fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textMuted);
                rt_->DrawTextW(grp.subtitle.c_str(), static_cast<UINT32>(grp.subtitle.size()),
                               fmtCardSub_.Get(), D2D1::RectF(pillX + 2.0f, curY, nameMaxRight, nextY), brush_.Get());
            }

            // 5. Restrained Heat Tint (only for genuinely elevated CPU >= 15%, clean Task Manager style)
            if (grp.totalCpuPercent >= 15.0 && sortCol_ != SortColumn::Cpu) {
                D2D1_RECT_F rcHeat = D2D1::RectF(cols_.cpuLeft + 8.0f, curY + 5.0f, cols_.cpuRight - 4.0f, nextY - 5.0f);
                brush_->SetColor(grp.totalCpuPercent >= 45.0 ? theme_.redSoft : theme_.amberSoft);
                rt_->FillRoundedRectangle(D2D1::RoundedRect(rcHeat, 4.0f, 4.0f), brush_.Get());
            }

            // 6. Full-group Real Totals
            if (fmtMetric_) {
                fmtMetric_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                fmtMetric_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

                wchar_t pidStr[24];
                std::swprintf(pidStr, 24, L"%u", grp.representativePid);
                brush_->SetColor(theme_.textMuted);
                rt_->DrawTextW(pidStr, static_cast<UINT32>(std::wcslen(pidStr)), fmtMetric_.Get(),
                               D2D1::RectF(cols_.pidLeft + 4.0f, curY, cols_.pidRight - 8.0f, nextY), brush_.Get());

                std::wstring cpuStr = FormatPercent(grp.totalCpuPercent, settings_.showDecimals);
                brush_->SetColor(grp.totalCpuPercent >= 35.0 ? theme_.red :
                                 (grp.totalCpuPercent >= 8.0 ? theme_.amber :
                                 (grp.totalCpuPercent >= 0.1 ? theme_.textPrimary : theme_.textMuted)));
                rt_->DrawTextW(cpuStr.c_str(), static_cast<UINT32>(cpuStr.size()), fmtMetric_.Get(),
                               D2D1::RectF(cols_.cpuLeft + 4.0f, curY, cols_.cpuRight - 10.0f, nextY), brush_.Get());

                std::wstring memStr = FormatBytesMemory(grp.totalPrivateWorkingSet);
                brush_->SetColor(theme_.textPrimary);
                rt_->DrawTextW(memStr.c_str(), static_cast<UINT32>(memStr.size()), fmtMetric_.Get(),
                               D2D1::RectF(cols_.memLeft + 4.0f, curY, cols_.memRight - 8.0f, nextY), brush_.Get());

                std::wstring ioStr = FormatBytesRate(grp.totalIoBytesPerSec);
                brush_->SetColor(grp.totalIoBytesPerSec >= 1024.0 ? theme_.green : theme_.textMuted);
                rt_->DrawTextW(ioStr.c_str(), static_cast<UINT32>(ioStr.size()), fmtMetric_.Get(),
                               D2D1::RectF(cols_.diskLeft + 4.0f, curY, cols_.diskRight - 8.0f, nextY), brush_.Get());

                std::wstring extraStr;
                if (settings_.extraColumn == ExtraColumnMode::Handles) {
                    wchar_t b[24]; std::swprintf(b, 24, L"%u", grp.totalHandles); extraStr = b;
                } else if (settings_.extraColumn == ExtraColumnMode::Commit) {
                    extraStr = FormatBytesMemory(grp.totalCommitBytes);
                } else {
                    wchar_t b[24]; std::swprintf(b, 24, L"%u", grp.totalThreads); extraStr = b;
                }
                brush_->SetColor(theme_.textSecondary);
                rt_->DrawTextW(extraStr.c_str(), static_cast<UINT32>(extraStr.size()), fmtMetric_.Get(),
                               D2D1::RectF(cols_.extraLeft + 4.0f, curY, cols_.extraRight - 10.0f, nextY), brush_.Get());
            }
        } else if (row.memberIndex < grp.members.size()) {
            const ProcessMemberNode& m = grp.members[row.memberIndex];
            float xCur = cols_.nameLeft;

            if (row.isFlatDetail) {
                // Flat Task Manager Details row
                UiDraw::DrawPinToggle(rt_, brush_.Get(), roundStroke_.Get(),
                                      (cols_.watchLeft + cols_.watchRight) * 0.5f, midY,
                                      row.isWatched, isHov, theme_);
                xCur += 8.0f;
                D2D1_RECT_F rcIcon = D2D1::RectF(xCur, midY - 9.0f, xCur + 18.0f, midY + 9.0f);
                std::wstring exePath(m.FullPath());
                if (m.isWebView && !m.hostIconPath.empty()) {
                    drawWebViewAttributedIcon(rcIcon, m.hostIconPath, exePath,
                                              !m.hostAppName.empty() ? std::wstring_view(m.hostAppName) : std::wstring_view(m.imageName),
                                              grp.isBlacklistedHost, rowBgCol);
                } else {
                    ID2D1Bitmap* bmp = iconCache_.GetOrLoadIcon(rt_, exePath.empty() ? grp.iconExePath : exePath, 24);
                    if (bmp) {
                        rt_->DrawBitmap(bmp, rcIcon, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
                    } else {
                        UiDraw::DrawFallbackProcessIcon(rt_, brush_.Get(), fmtBadge_.Get(), rcIcon,
                                                        m.imageName, grp.isBlacklistedHost, theme_);
                    }
                }
                xCur += 25.0f;
            } else {
                // Indented tree child row
                const float maxIndent = std::max(16.0f, (cols_.nameRight - cols_.nameLeft) - 72.0f);
                float indent = std::min(maxIndent, 32.0f + static_cast<float>(m.treeDepth) * 16.0f);
                xCur = cols_.nameLeft + indent;
                brush_->SetColor(theme_.borderStrong);
                float branchX = xCur - 11.0f;
                rt_->DrawLine(D2D1::Point2F(branchX, curY),
                              D2D1::Point2F(branchX, m.isLastSibling ? midY : nextY), brush_.Get(), 1.0f);
                rt_->DrawLine(D2D1::Point2F(branchX, midY),
                              D2D1::Point2F(branchX + 7.0f, midY), brush_.Get(), 1.0f);
            }

            std::wstring_view role = m.RoleLabel();
            const bool showHostPill = m.isWebView && !m.hostAppName.empty() &&
                (row.isFlatDetail ||
                 (!EqualsIgnoreCase(m.hostAppName, grp.displayName) &&
                  (role == L"WebView2 主进程" || !searchText_.empty())));

            float nameMaxRight = cols_.nameRight - 8.0f;
            float roleReserve = role.empty() ? 8.0f : 115.0f;
            if (showHostPill) roleReserve += 84.0f;
            float availChild = std::max(0.0f, nameMaxRight - xCur);
            float maxChildW = std::min(availChild, std::max(50.0f, availChild - roleReserve));
            IDWriteTextFormat* nameFmt = row.isFlatDetail ? fmtGroupName_.Get() : fmtChildName_.Get();
            float actualW = measureTextWidth(m.imageName, nameFmt, maxChildW);
            float drawW = std::min(actualW + 3.0f, maxChildW);

            if (nameFmt && drawW > 4.0f) {
                nameFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                nameFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(row.isFlatDetail ? theme_.textPrimary : theme_.textSecondary);
                rt_->DrawTextW(m.imageName.c_str(), static_cast<UINT32>(m.imageName.size()),
                               nameFmt, D2D1::RectF(xCur, curY, xCur + drawW, nextY), brush_.Get());
            }

            float pillX = xCur + drawW + 6.0f;
            if (!role.empty()) {
                std::wstring locRole = I18n::LocalizeRole(role);
                D2D1_COLOR_F rFg = theme_.textSecondary;
                D2D1_COLOR_F rBg = theme_.bgInput;
                if (ContainsIgnoreCase(role, L"GPU")) {
                    rFg = theme_.amber; rBg = theme_.amberSoft;
                } else if (ContainsIgnoreCase(role, L"呈现器")) {
                    rFg = theme_.accent; rBg = theme_.accentSoft;
                }
                pillX = drawPill(pillX, midY, locRole, rFg, rBg, nameMaxRight);
            }
            if (showHostPill) {
                wchar_t hostBuf[96]{};
                std::swprintf(hostBuf, 96, I18n::Tr(I18n::S::BadgeHostFmt), m.hostAppName.c_str());
                D2D1_COLOR_F hBg = theme_.cyan;
                hBg.a = theme_.isDark ? 0.18f : 0.11f;
                pillX = drawPill(pillX, midY, hostBuf, theme_.cyan, hBg, nameMaxRight);
            }
            if (suspendedPids_.contains(m.pid)) {
                pillX = drawPill(pillX, midY, I18n::Tr(I18n::S::BadgeSuspended), theme_.amber, theme_.amberSoft, nameMaxRight);
            }
            if (ecoPids_.contains(m.pid)) {
                pillX = drawPill(pillX, midY, I18n::Tr(I18n::S::BadgeEco), theme_.green, theme_.greenSoft, nameMaxRight);
            }

            if (row.isFlatDetail && !m.FriendlyName().empty() && fmtCardSub_ && pillX + 40.0f < nameMaxRight) {
                std::wstring_view fn = m.FriendlyName();
                fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textMuted);
                rt_->DrawTextW(fn.data(), static_cast<UINT32>(fn.size()), fmtCardSub_.Get(),
                               D2D1::RectF(pillX + 2.0f, curY, nameMaxRight, nextY), brush_.Get());
            }

            if (fmtMetric_) {
                fmtMetric_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                fmtMetric_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

                wchar_t pidStr[24];
                std::swprintf(pidStr, 24, L"%u", m.pid);
                brush_->SetColor(theme_.textMuted);
                rt_->DrawTextW(pidStr, static_cast<UINT32>(std::wcslen(pidStr)), fmtMetric_.Get(),
                               D2D1::RectF(cols_.pidLeft + 4.0f, curY, cols_.pidRight - 8.0f, nextY), brush_.Get());

                std::wstring cpuStr = FormatPercent(m.cpuPercent, settings_.showDecimals);
                brush_->SetColor(m.cpuPercent >= 10.0 ? theme_.amber :
                                 (m.cpuPercent >= 0.1 ? (row.isFlatDetail ? theme_.textPrimary : theme_.textSecondary) : theme_.textMuted));
                rt_->DrawTextW(cpuStr.c_str(), static_cast<UINT32>(cpuStr.size()), fmtMetric_.Get(),
                               D2D1::RectF(cols_.cpuLeft + 4.0f, curY, cols_.cpuRight - 10.0f, nextY), brush_.Get());

                std::wstring memStr = FormatBytesMemory(m.privateWorkingSet);
                brush_->SetColor(row.isFlatDetail ? theme_.textPrimary : theme_.textSecondary);
                rt_->DrawTextW(memStr.c_str(), static_cast<UINT32>(memStr.size()), fmtMetric_.Get(),
                               D2D1::RectF(cols_.memLeft + 4.0f, curY, cols_.memRight - 8.0f, nextY), brush_.Get());

                std::wstring ioStr = FormatBytesRate(m.ioBytesPerSec);
                brush_->SetColor(m.ioBytesPerSec >= 1024.0 ? theme_.green : theme_.textMuted);
                rt_->DrawTextW(ioStr.c_str(), static_cast<UINT32>(ioStr.size()), fmtMetric_.Get(),
                               D2D1::RectF(cols_.diskLeft + 4.0f, curY, cols_.diskRight - 8.0f, nextY), brush_.Get());

                std::wstring extraStr;
                if (settings_.extraColumn == ExtraColumnMode::Handles) {
                    wchar_t b[24]; std::swprintf(b, 24, L"%u", m.handleCount); extraStr = b;
                } else if (settings_.extraColumn == ExtraColumnMode::Commit) {
                    extraStr = FormatBytesMemory(m.commitBytes);
                } else {
                    wchar_t b[24]; std::swprintf(b, 24, L"%u", m.threadCount); extraStr = b;
                }
                brush_->SetColor(theme_.textMuted);
                rt_->DrawTextW(extraStr.c_str(), static_cast<UINT32>(extraStr.size()), fmtMetric_.Get(),
                               D2D1::RectF(cols_.extraLeft + 4.0f, curY, cols_.extraRight - 10.0f, nextY), brush_.Get());
            }
        }

        curY = nextY;
    }

    rt_->PopAxisAlignedClip();

    // Minimalist Floating Scrollbar & Active Column Resize Handle
    DrawVerticalScrollbar();
    const float divXs[6] = { cols_.watchRight, cols_.pidLeft, cols_.cpuLeft, cols_.memLeft, cols_.diskLeft, cols_.extraLeft };
    DrawActiveColumnDividerOverlay(rcTableHeader_, rcTableBody_, divXs, 6);
}

