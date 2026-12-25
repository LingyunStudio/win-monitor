#include "main_window_internal.h"

using namespace MwInternal;

namespace {

const wchar_t* ProtocolBadgeText(NetProtocol proto) noexcept {
    switch (proto) {
    case NetProtocol::Tcp4: return L"TCP";
    case NetProtocol::Tcp6: return L"TCPv6";
    case NetProtocol::Udp4: return L"UDP";
    case NetProtocol::Udp6: return L"UDPv6";
    }
    return L"TCP";
}

const wchar_t* TcpStateDisplayText(NetProtocol proto, uint32_t state) noexcept {
    using S = I18n::S;
    if (proto == NetProtocol::Udp4 || proto == NetProtocol::Udp6) {
        return I18n::Tr(S::NetStateUdp);
    }
    switch (state) {
    case 1:  return I18n::Tr(S::NetStateClosed);
    case 2:  return I18n::Tr(S::NetStateListen);
    case 3:  return I18n::Tr(S::NetStateSynSent);
    case 4:  return I18n::Tr(S::NetStateSynRcvd);
    case 5:  return I18n::Tr(S::NetStateEstab);
    case 6:
    case 7:  return I18n::Tr(S::NetStateFinWait);
    case 8:  return I18n::Tr(S::NetStateCloseWait);
    case 9:  return I18n::Tr(S::NetStateClosing);
    case 10: return I18n::Tr(S::NetStateLastAck);
    case 11: return I18n::Tr(S::NetStateTimeWait);
    case 12: return I18n::Tr(S::NetStateClosed);
    default: return L"-";
    }
}

} // namespace

void MainWindow::RenderNetworkView(float contentL, float W, float viewTop, float viewBottom) {
    const float padR = 14.0f;
    const float hdrH = settings_.compactTableRows ? 30.0f : 34.0f;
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
    const float tableW = std::max(420.0f, tableR - tableL);

    float wName  = std::clamp(static_cast<float>(settings_.netColNameW),  100.0f, 4096.0f);
    float wPid   = std::clamp(static_cast<float>(settings_.netColPidW),    52.0f, 4096.0f);
    float wProto = std::clamp(static_cast<float>(settings_.netColProtoW),  56.0f, 4096.0f);
    float wLocal = std::clamp(static_cast<float>(settings_.netColLocalW), 110.0f, 4096.0f);
    float wState = std::clamp(static_cast<float>(settings_.netColStateW),  80.0f, 4096.0f);
    const float minRemoteW = 120.0f;
    const float fixedSum = wName + wPid + wProto + wLocal + wState;
    if (tableW - fixedSum < minRemoteW) {
        float deficit = minRemoteW - (tableW - fixedSum);
        float* ptrs[5] = { &wName, &wPid, &wProto, &wLocal, &wState };
        const float mins[5] = { 100.0f, 52.0f, 56.0f, 110.0f, 80.0f };
        float slack = 0.0f;
        for (int k = 0; k < 5; ++k) slack += std::max(0.0f, *ptrs[k] - mins[k]);
        if (slack > 0.5f) {
            float ratio = std::min(1.0f, deficit / slack);
            for (int k = 0; k < 5; ++k) *ptrs[k] -= std::max(0.0f, *ptrs[k] - mins[k]) * ratio;
        }
    }

    netCols_.c0L = tableL;       netCols_.c0R = netCols_.c0L + wName;
    netCols_.c1L = netCols_.c0R; netCols_.c1R = netCols_.c1L + wPid;
    netCols_.c2L = netCols_.c1R; netCols_.c2R = netCols_.c2L + wProto;
    netCols_.c3L = netCols_.c2R; netCols_.c3R = netCols_.c3L + wLocal;
    netCols_.c5R = tableR;       netCols_.c5L = netCols_.c5R - wState;
    netCols_.c4L = netCols_.c3R; netCols_.c4R = std::max(netCols_.c4L + 60.0f, netCols_.c5L);

    const float cNameL   = netCols_.c0L + 14.0f, cNameR   = netCols_.c0R - 6.0f;
    const float cPidL    = netCols_.c1L + 4.0f,  cPidR    = netCols_.c1R - 10.0f;
    const float cProtoL  = netCols_.c2L + 4.0f,  cProtoR  = netCols_.c2R - 4.0f;
    const float cLocalL  = netCols_.c3L + 10.0f, cLocalR  = netCols_.c3R - 8.0f;
    const float cRemoteL = netCols_.c4L + 10.0f, cRemoteR = netCols_.c4R - 8.0f;
    const float cStateL  = netCols_.c5L + 4.0f,  cStateR  = netCols_.c5R - 8.0f;

    if (fmtColHeader_) {
        auto drawNetHdr = [&](int hdrIdx, float x0, float x1, const wchar_t* txt, NetworkSortColumn col, DWRITE_TEXT_ALIGNMENT align) {
            const bool isSorted = (netSortCol_ == col);
            const bool isHov = (hoveredColHdr_ == hdrIdx);
            if (isHov) {
                brush_->SetColor(theme_.bgRowHover);
                rt_->FillRoundedRectangle(
                    D2D1::RoundedRect(D2D1::RectF(x0 - 4.0f, viewTop + 3.5f, x1 + 4.0f, viewTop + hdrH - 3.5f), 4.5f, 4.5f),
                    brush_.Get());
            }
            fmtColHeader_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            fmtColHeader_->SetTextAlignment(align);
            brush_->SetColor(isSorted ? theme_.accent : (isHov ? theme_.textPrimary : theme_.textSecondary));
            const float tR = (isSorted && align == DWRITE_TEXT_ALIGNMENT_TRAILING) ? std::max(x0 + 16.0f, x1 - 13.0f) : x1;
            rt_->DrawTextW(txt, static_cast<UINT32>(std::wcslen(txt)), fmtColHeader_.Get(),
                           D2D1::RectF(x0, viewTop, tR, viewTop + hdrH), brush_.Get());
            if (isSorted) {
                float arrowX = x1 - 5.0f;
                const float tw = MeasureTextWidthDip(txt, fmtColHeader_.Get(), std::max(16.0f, tR - x0));
                if (align == DWRITE_TEXT_ALIGNMENT_LEADING) {
                    arrowX = std::min(x1 - 5.0f, x0 + tw + 8.0f);
                } else if (align == DWRITE_TEXT_ALIGNMENT_CENTER) {
                    arrowX = std::min(x1 - 5.0f, (x0 + tR + tw) * 0.5f + 7.5f);
                }
                UiDraw::DrawIconArrowVertical(rt_, brush_.Get(), roundStroke_.Get(), arrowX, viewTop + hdrH * 0.5f, 3.6f, netSortDesc_, theme_.accent);
            }
        };

        drawNetHdr(0, cNameL,   cNameR,   I18n::Tr(I18n::S::NetColProcess), NetworkSortColumn::Process,  DWRITE_TEXT_ALIGNMENT_LEADING);
        drawNetHdr(1, cPidL,    cPidR,    L"PID",                           NetworkSortColumn::Pid,      DWRITE_TEXT_ALIGNMENT_TRAILING);
        drawNetHdr(2, cProtoL,  cProtoR,  I18n::Tr(I18n::S::NetColProto),   NetworkSortColumn::Protocol, DWRITE_TEXT_ALIGNMENT_CENTER);
        drawNetHdr(3, cLocalL,  cLocalR,  I18n::Tr(I18n::S::NetColLocal),   NetworkSortColumn::Local,    DWRITE_TEXT_ALIGNMENT_LEADING);
        drawNetHdr(4, cRemoteL, cRemoteR, I18n::Tr(I18n::S::NetColRemote),  NetworkSortColumn::Remote,   DWRITE_TEXT_ALIGNMENT_LEADING);
        drawNetHdr(5, cStateL,  cStateR,  I18n::Tr(I18n::S::NetColState),   NetworkSortColumn::State,    DWRITE_TEXT_ALIGNMENT_CENTER);
    }

    rt_->PushAxisAlignedClip(rcTableBody_, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    if (filteredConnIndices_.empty() && fmtNav_) {
        fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(theme_.textMuted);
        const wchar_t* emptyTxt = I18n::Tr(I18n::S::EmptyNetHint);
        rt_->DrawTextW(emptyTxt, static_cast<UINT32>(std::wcslen(emptyTxt)), fmtNav_.Get(), rcTableBody_, brush_.Get());
    }

    const float secRowH = SecRowH();
    float curY = rcTableBody_.top - scrollY_;
    for (size_t i = 0; i < filteredConnIndices_.size(); ++i) {
        const float nextY = curY + secRowH;
        if (nextY < rcTableBody_.top) { curY = nextY; continue; }
        if (curY > rcTableBody_.bottom) break;

        const auto& conn = connections_[filteredConnIndices_[i]];
        D2D1_RECT_F rcRow = D2D1::RectF(rcTableBody_.left + 4.0f, curY + 1.0f, rcTableBody_.right - 2.0f, nextY - 1.0f);
        const bool isSel = (static_cast<int>(i) == selectedRow_);
        const bool isHov = (static_cast<int>(i) == hoveredRow_);

        if (isSel) {
            brush_->SetColor(theme_.bgRowSelected);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcRow, 6.0f, 6.0f), brush_.Get());
            brush_->SetColor(theme_.accent);
            rt_->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(rcRow.left + 2.5f, curY + 8.0f, rcRow.left + 5.0f, nextY - 8.0f), 1.25f, 1.25f),
                brush_.Get());
        } else if (isHov) {
            brush_->SetColor(theme_.bgRowHover);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcRow, 6.0f, 6.0f), brush_.Get());
        } else if (i > 0) {
            UiDraw::DrawHairlineH(rt_, brush_.Get(), cNameL, rcTableBody_.right - 8.0f, curY, theme_.borderSubtle);
        }

        const float midY = (curY + nextY) * 0.5f;

        // 1. Process Icon + Name
        D2D1_RECT_F rcIcon = D2D1::RectF(cNameL, midY - 8.5f, cNameL + 17.0f, midY + 8.5f);
        ID2D1Bitmap* bmp = !conn.iconPath.empty() ? iconCache_.GetOrLoadIcon(rt_, conn.iconPath, 24) : nullptr;
        if (bmp) {
            rt_->DrawBitmap(bmp, rcIcon, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        } else {
            UiDraw::DrawFallbackProcessIcon(rt_, brush_.Get(), fmtBadge_.Get(), rcIcon,
                                            conn.processName, conn.pid <= 4, theme_);
        }
        if (fmtGroupName_ && cNameR > cNameL + 24.0f) {
            fmtGroupName_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtGroupName_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textPrimary);
            rt_->DrawTextW(conn.processName.c_str(), static_cast<UINT32>(conn.processName.size()),
                           fmtGroupName_.Get(), D2D1::RectF(cNameL + 23.0f, curY, cNameR, nextY), brush_.Get());
        }

        // 2. PID
        if (fmtMetric_) {
            wchar_t pidBuf[24]{};
            std::swprintf(pidBuf, 24, L"%u", conn.pid);
            fmtMetric_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            fmtMetric_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textMuted);
            rt_->DrawTextW(pidBuf, static_cast<UINT32>(std::wcslen(pidBuf)), fmtMetric_.Get(),
                           D2D1::RectF(cPidL, curY, cPidR, nextY), brush_.Get());
        }

        // 3. Protocol Chip
        if (fmtBadge_) {
            const wchar_t* pTxt = ProtocolBadgeText(conn.protocol);
            const bool isUdp = (conn.protocol == NetProtocol::Udp4 || conn.protocol == NetProtocol::Udp6);
            const float pMidX = (cProtoL + cProtoR) * 0.5f;
            const float pw = std::min(cProtoR - cProtoL, MeasureTextWidthDip(pTxt, fmtBadge_.Get(), 64.0f) + 14.0f);
            D2D1_RECT_F rcP = D2D1::RectF(pMidX - pw * 0.5f, midY - 8.5f, pMidX + pw * 0.5f, midY + 8.5f);
            D2D1_COLOR_F pBg = isUdp ? theme_.purpleSoft : theme_.accentSoft;
            D2D1_COLOR_F pFg = isUdp ? theme_.purple : theme_.chartBlue;
            brush_->SetColor(pBg);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcP, 4.5f, 4.5f), brush_.Get());
            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(pFg);
            rt_->DrawTextW(pTxt, static_cast<UINT32>(std::wcslen(pTxt)), fmtBadge_.Get(), rcP, brush_.Get());
        }

        // 4. Local & Remote Endpoints
        if (fmtMetric_) {
            fmtMetric_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtMetric_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textPrimary);
            rt_->DrawTextW(conn.localEndpoint.c_str(), static_cast<UINT32>(conn.localEndpoint.size()),
                           fmtMetric_.Get(), D2D1::RectF(cLocalL, curY, cLocalR, nextY), brush_.Get());

            const bool wildRemote = (conn.remoteEndpoint == L"*:*");
            brush_->SetColor(wildRemote ? theme_.textMuted : theme_.textSecondary);
            rt_->DrawTextW(conn.remoteEndpoint.c_str(), static_cast<UINT32>(conn.remoteEndpoint.size()),
                           fmtMetric_.Get(), D2D1::RectF(cRemoteL, curY, cRemoteR, nextY), brush_.Get());
        }

        // 5. Connection State Capsule Pill
        if (fmtBadge_) {
            const bool isUdp = (conn.protocol == NetProtocol::Udp4 || conn.protocol == NetProtocol::Udp6);
            const wchar_t* stTxt = TcpStateDisplayText(conn.protocol, conn.tcpState);
            D2D1_COLOR_F fg = theme_.textSecondary;
            D2D1_COLOR_F bg = theme_.bgElevated;
            D2D1_COLOR_F brd = theme_.borderSubtle;
            D2D1_COLOR_F dot = theme_.textMuted;

            if (!isUdp && conn.tcpState == 5) { // ESTABLISHED
                fg  = theme_.green;
                bg  = theme_.greenSoft;
                brd = theme_.green;
                brd.a = theme_.isDark ? 0.30f : 0.22f;
                dot = theme_.green;
            } else if (!isUdp && conn.tcpState == 2) { // LISTENING
                fg  = theme_.chartBlue;
                bg  = theme_.accentSoft;
                brd = theme_.accentBorder;
                dot = theme_.chartBlue;
            } else if (!isUdp && (conn.tcpState == 3 || conn.tcpState == 4 || conn.tcpState == 8)) { // SYN / CLOSE_WAIT
                fg  = theme_.amber;
                bg  = theme_.amberSoft;
                brd = theme_.amber;
                brd.a = theme_.isDark ? 0.30f : 0.22f;
                dot = theme_.amber;
            }

            const float sMidX = (cStateL + cStateR) * 0.5f;
            const float stW = MeasureTextWidthDip(stTxt, fmtBadge_.Get(), 130.0f);
            const float pillW = std::clamp(stW + 24.0f, 64.0f, std::max(64.0f, cStateR - cStateL - 4.0f));
            D2D1_RECT_F rcPill = D2D1::RectF(sMidX - pillW * 0.5f, midY - 9.5f, sMidX + pillW * 0.5f, midY + 9.5f);

            brush_->SetColor(bg);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcPill, 9.5f, 9.5f), brush_.Get());
            brush_->SetColor(brd);
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rcPill), 9.5f, 9.5f), brush_.Get(), 1.0f);

            brush_->SetColor(dot);
            rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rcPill.left + 9.0f, midY), 2.3f, 2.3f), brush_.Get());
            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(fg);
            rt_->DrawTextW(stTxt, static_cast<UINT32>(std::wcslen(stTxt)), fmtBadge_.Get(),
                           D2D1::RectF(rcPill.left + 13.0f, rcPill.top, rcPill.right - 5.0f, rcPill.bottom), brush_.Get());
        }

        curY = nextY;
    }
    rt_->PopAxisAlignedClip();

    DrawVerticalScrollbar();
    const float netDivXs[5] = { netCols_.c0R, netCols_.c1R, netCols_.c2R, netCols_.c3R, netCols_.c4R };
    DrawActiveColumnDividerOverlay(rcTableHeader_, rcTableBody_, netDivXs, 5);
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
    float wName   = std::clamp(static_cast<float>(settings_.svcColNameW),   100.0f, 4096.0f);
    float wPid    = std::clamp(static_cast<float>(settings_.svcColPidW),    52.0f,  4096.0f);
    float wStatus = std::clamp(static_cast<float>(settings_.svcColStatusW), 76.0f,  4096.0f);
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
    float wName   = std::clamp(static_cast<float>(settings_.stColNameW),   100.0f, 4096.0f);
    float wScope  = std::clamp(static_cast<float>(settings_.stColScopeW),  64.0f,  4096.0f);
    float wStatus = std::clamp(static_cast<float>(settings_.stColStatusW), 74.0f,  4096.0f);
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

