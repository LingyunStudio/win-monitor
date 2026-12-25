#include "ui/main_window/process_inspector_dialog.h"
#include "ui/main_window/main_window_internal.h"
#include <dwmapi.h>
#include <windowsx.h>

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWA_CAPTION_COLOR
#define DWMWA_CAPTION_COLOR 35
#endif

namespace {

constexpr wchar_t kInspectorClassName[] = L"WinMonitor_ProcessInspectorWnd";
constexpr float   kRowH = 29.0f;

bool EndsWithExeOrPrimary(std::wstring_view name) noexcept {
    return name.size() >= 4 && EqualsIgnoreCase(name.substr(name.size() - 4), L".exe");
}

std::wstring FormatThreadTotalTime(uint64_t ticks100ns) {
    uint64_t totalMs = ticks100ns / 10000ULL;
    uint64_t cs      = (totalMs % 1000ULL) / 10ULL;
    uint64_t totalS  = totalMs / 1000ULL;
    uint64_t secs    = totalS % 60ULL;
    uint64_t mins    = (totalS / 60ULL) % 60ULL;
    uint64_t hrs     = totalS / 3600ULL;
    wchar_t buf[32]{};
    if (hrs > 0) {
        std::swprintf(buf, 32, L"%llu:%02llu:%02llu",
                      static_cast<unsigned long long>(hrs),
                      static_cast<unsigned long long>(mins),
                      static_cast<unsigned long long>(secs));
    } else {
        std::swprintf(buf, 32, L"%02llu:%02llu.%02llu",
                      static_cast<unsigned long long>(mins),
                      static_cast<unsigned long long>(secs),
                      static_cast<unsigned long long>(cs));
    }
    return buf;
}

std::wstring FormatHex64(uint64_t val, int minDigits = 4) {
    wchar_t buf[32]{};
    if (minDigits >= 12 || val > 0xFFFFFFFFULL) {
        std::swprintf(buf, 32, L"0x%012llX", static_cast<unsigned long long>(val));
    } else if (minDigits >= 8 || val > 0xFFFFULL) {
        std::swprintf(buf, 32, L"0x%08llX", static_cast<unsigned long long>(val));
    } else {
        std::swprintf(buf, 32, L"0x%04llX", static_cast<unsigned long long>(val));
    }
    return buf;
}

const wchar_t* ProtoLabel(NetProtocol p) noexcept {
    switch (p) {
    case NetProtocol::Tcp4: return L"TCP";
    case NetProtocol::Tcp6: return L"TCPv6";
    case NetProtocol::Udp4: return L"UDP";
    case NetProtocol::Udp6: return L"UDPv6";
    }
    return L"TCP";
}

const wchar_t* TcpStateText(NetProtocol proto, uint32_t state) noexcept {
    using S = I18n::S;
    if (proto == NetProtocol::Udp4 || proto == NetProtocol::Udp6) return I18n::Tr(S::NetStateUdp);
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

ProcessInspectorDialog::~ProcessInspectorDialog() {
    Close();
}

void ProcessInspectorDialog::Show(
    HINSTANCE hInst,
    HWND ownerHwnd,
    ID2D1Factory* d2dFactory,
    IDWriteFactory* dwriteFactory,
    const ThemePalette& theme,
    NtTelemetryCollector* collector,
    uint32_t targetPid,
    const std::wstring& displayName,
    const std::wstring& iconPath,
    const std::vector<InspectorMemberOption>& groupMembers,
    const std::vector<RawProcessSample>& currentProcs,
    InspectorTab initialTab) {
    hInst_         = hInst;
    ownerHwnd_     = ownerHwnd;
    d2dFactory_    = d2dFactory;
    dwriteFactory_ = dwriteFactory;
    theme_         = theme;
    collector_     = collector;

    const bool pidChanged = (targetPid_ != targetPid);
    targetPid_    = targetPid;
    procName_     = displayName;
    iconPath_     = iconPath;
    groupMembers_ = groupMembers;
    activeTab_    = initialTab;
    sortCol_      = (initialTab == InspectorTab::Threads) ? 1 : 0;
    sortDesc_     = (initialTab == InspectorTab::Threads);
    scrollY_      = 0.0f;
    selectedRow_  = -1;
    hoveredRow_   = -1;
    if (pidChanged) {
        prevThreadTimes_.clear();
        prevThreadTickMs_ = 0;
        filterText_.clear();
        filterFocused_ = false;
    }

    if (!roundStroke_ && d2dFactory_) {
        roundStroke_ = UiDraw::CreateRoundStrokeStyle(d2dFactory_);
    }
    CreateTextFormats();
    UpdateLiveHeaderFromProcs(currentProcs);
    RefreshActiveTabData(&currentProcs, true);

    wchar_t titleBuf[160]{};
    std::swprintf(titleBuf, 160, I18n::Tr(I18n::S::InspTitleFmt), procName_.c_str(), targetPid_);

    if (IsOpen()) {
        SetWindowTextW(hwnd_, titleBuf);
        ApplyChrome();
        if (IsIconic(hwnd_)) ShowWindow(hwnd_, SW_RESTORE);
        SetForegroundWindow(hwnd_);
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc   = ProcessInspectorDialog::WndProc;
    wc.hInstance     = hInst;
    wc.hIcon         = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON));
    wc.hIconSm       = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON));
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kInspectorClassName;
    RegisterClassExW(&wc);

    UINT dpi = ownerHwnd ? GetDpiForWindow(ownerHwnd) : GetDpiForSystem();
    float scale = static_cast<float>(dpi) / 96.0f;
    int winW = static_cast<int>(840.0f * scale + 0.5f);
    int winH = static_cast<int>(560.0f * scale + 0.5f);

    RECT workArea{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
    int winX = workArea.left + ((workArea.right - workArea.left) - winW) / 2;
    int winY = workArea.top  + ((workArea.bottom - workArea.top) - winH) / 2;
    if (ownerHwnd && IsWindowVisible(ownerHwnd) && !IsIconic(ownerHwnd)) {
        RECT orc{};
        if (GetWindowRect(ownerHwnd, &orc)) {
            HMONITOR hMon = MonitorFromWindow(ownerHwnd, MONITOR_DEFAULTTONEAREST);
            MONITORINFO mi{ sizeof(mi) };
            if (hMon && GetMonitorInfoW(hMon, &mi)) workArea = mi.rcWork;
            winX = orc.left + ((orc.right - orc.left) - winW) / 2;
            winY = orc.top  + ((orc.bottom - orc.top) - winH) / 2;
        }
    }
    winX = std::clamp<int>(winX, workArea.left + 12, std::max<int>(workArea.left + 12, workArea.right - winW - 12));
    winY = std::clamp<int>(winY, workArea.top + 12,  std::max<int>(workArea.top + 12,  workArea.bottom - winH - 12));

    hwnd_ = CreateWindowExW(
        0,
        kInspectorClassName,
        titleBuf,
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        winX, winY, winW, winH,
        ownerHwnd, nullptr, hInst, this);

    if (!hwnd_) return;
    ApplyChrome();
    ShowWindow(hwnd_, SW_SHOWNORMAL);
    UpdateWindow(hwnd_);
}

void ProcessInspectorDialog::Close() {
    if (hwnd_) {
        HWND w = hwnd_;
        hwnd_ = nullptr;
        DestroyWindow(w);
    }
    DiscardDeviceResources();
    modules_.clear();      modules_.shrink_to_fit();
    threads_.clear();      threads_.shrink_to_fit();
    handles_.clear();      handles_.shrink_to_fit();
    connections_.clear();  connections_.shrink_to_fit();
    filteredIndices_.clear(); filteredIndices_.shrink_to_fit();
    groupMembers_.clear(); groupMembers_.shrink_to_fit();
    prevThreadTimes_.clear();
    filterText_.clear();
}

void ProcessInspectorDialog::SetTheme(const ThemePalette& theme) {
    theme_ = theme;
    if (I18n::ActiveLangIndex() != activeLangIdx_) {
        CreateTextFormats();
    }
    if (IsOpen()) {
        ApplyChrome();
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void ProcessInspectorDialog::ApplyChrome() {
    if (!hwnd_) return;
    BOOL dark = theme_.isDark ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd_, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    DWORD corner = 2;
    DwmSetWindowAttribute(hwnd_, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
    COLORREF capCol = RGB(
        static_cast<BYTE>(std::clamp(theme_.bgWindow.r * 255.0f + 0.5f, 0.0f, 255.0f)),
        static_cast<BYTE>(std::clamp(theme_.bgWindow.g * 255.0f + 0.5f, 0.0f, 255.0f)),
        static_cast<BYTE>(std::clamp(theme_.bgWindow.b * 255.0f + 0.5f, 0.0f, 255.0f)));
    DwmSetWindowAttribute(hwnd_, DWMWA_CAPTION_COLOR, &capCol, sizeof(capCol));
}

void ProcessInspectorDialog::CreateTextFormats() {
    if (!dwriteFactory_) return;
    activeLangIdx_ = I18n::ActiveLangIndex();
    const wchar_t* locale     = I18n::GetLocaleName();
    const wchar_t* uiFont     = UiDraw::PickUiFontFamily(dwriteFactory_, activeLangIdx_);
    const wchar_t* dispFont   = UiDraw::PickDisplayFontFamily(dwriteFactory_, activeLangIdx_);
    const wchar_t* metricFont = UiDraw::PickMetricFontFamily(dwriteFactory_);

    auto makeFmt = [&](const wchar_t* font, DWRITE_FONT_WEIGHT weight, float sz, ComPtr<IDWriteTextFormat>& out) {
        out.Reset();
        dwriteFactory_->CreateTextFormat(font, nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
                                         DWRITE_FONT_STRETCH_NORMAL, sz, locale, out.GetAddressOf());
        if (!out) {
            dwriteFactory_->CreateTextFormat(L"Microsoft YaHei UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
                                             DWRITE_FONT_STRETCH_NORMAL, sz, locale, out.GetAddressOf());
        }
        if (out) {
            out->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            DWRITE_TRIMMING trim{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
            ComPtr<IDWriteInlineObject> ellipsis;
            dwriteFactory_->CreateEllipsisTrimmingSign(out.Get(), ellipsis.GetAddressOf());
            out->SetTrimming(&trim, ellipsis.Get());
        }
    };

    makeFmt(dispFont,   DWRITE_FONT_WEIGHT_SEMI_BOLD, 16.5f, fmtTitle_);
    makeFmt(uiFont,     DWRITE_FONT_WEIGHT_NORMAL,    11.8f, fmtSub_);
    makeFmt(uiFont,     DWRITE_FONT_WEIGHT_NORMAL,    12.4f, fmtTab_);
    makeFmt(uiFont,     DWRITE_FONT_WEIGHT_MEDIUM,    12.4f, fmtTabActive_);
    makeFmt(uiFont,     DWRITE_FONT_WEIGHT_MEDIUM,    11.6f, fmtColHdr_);
    makeFmt(uiFont,     DWRITE_FONT_WEIGHT_NORMAL,    12.2f, fmtCell_);
    makeFmt(metricFont, DWRITE_FONT_WEIGHT_MEDIUM,    12.0f, fmtCellMono_);
    makeFmt(uiFont,     DWRITE_FONT_WEIGHT_MEDIUM,    11.0f, fmtBadge_);
}

bool ProcessInspectorDialog::EnsureRenderTarget() {
    if (hwndRt_) return true;
    if (!hwnd_ || !d2dFactory_ || IsIconic(hwnd_)) return false;

    D2D1_SIZE_U pxSize{};
    float dpiX = 96.0f, dpiY = 96.0f;
    MwInternal::ComputeBoundedRtSpec(hwnd_, pxSize, dpiX, dpiY);

    D2D1_RENDER_TARGET_PROPERTIES rtProps = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
        dpiX, dpiY);
    D2D1_HWND_RENDER_TARGET_PROPERTIES hwndProps = D2D1::HwndRenderTargetProperties(
        hwnd_, pxSize, D2D1_PRESENT_OPTIONS_NONE);

    if (FAILED(d2dFactory_->CreateHwndRenderTarget(rtProps, hwndProps, hwndRt_.GetAddressOf()))) {
        return false;
    }
    hwndRt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    hwndRt_->CreateSolidColorBrush(theme_.textPrimary, brush_.GetAddressOf());
    return static_cast<bool>(brush_);
}

void ProcessInspectorDialog::DiscardDeviceResources() {
    iconCache_.ClearRenderTargetBitmaps();
    brush_.Reset();
    hwndRt_.Reset();
}

float ProcessInspectorDialog::MeasureTextW(std::wstring_view text, IDWriteTextFormat* fmt, float maxW) const {
    if (!dwriteFactory_ || !fmt || text.empty() || maxW <= 0.0f) return 0.0f;
    ComPtr<IDWriteTextLayout> layout;
    if (FAILED(dwriteFactory_->CreateTextLayout(text.data(), static_cast<UINT32>(text.size()),
                                                fmt, maxW, 32.0f, layout.GetAddressOf()))) {
        return static_cast<float>(text.size()) * 7.5f;
    }
    DWRITE_TEXT_METRICS tm{};
    layout->GetMetrics(&tm);
    return tm.widthIncludingTrailingWhitespace;
}

void ProcessInspectorDialog::UpdateLiveHeaderFromProcs(const std::vector<RawProcessSample>& rawProcs) {
    if (rawProcs.empty()) return;
    for (const auto& p : rawProcs) {
        if (p.pid == targetPid_) {
            procAlive_    = true;
            liveCpuPct_   = p.cpuPercent;
            liveMemBytes_ = p.privateWorkingSet;
            liveThreads_  = p.threadCount;
            liveHandles_  = p.handleCount;
            return;
        }
    }
    if (targetPid_ > 4) {
        procAlive_ = false;
    }
}

void ProcessInspectorDialog::OnParentTelemetryTick(const std::vector<RawProcessSample>& rawProcs) {
    if (!IsOpen()) return;
    UpdateLiveHeaderFromProcs(rawProcs);
    if (autoRefresh_ && procAlive_) {
        if (activeTab_ == InspectorTab::Threads || activeTab_ == InspectorTab::Network) {
            RefreshActiveTabData(&rawProcs, false);
        }
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void ProcessInspectorDialog::RefreshActiveTabData(const std::vector<RawProcessSample>* knownProcs, bool forceAllCounts) {
    if (!collector_ || targetPid_ == 0) return;

    if (forceAllCounts || activeTab_ == InspectorTab::Modules || (activeTab_ == InspectorTab::Threads && modules_.empty())) {
        NtTelemetryCollector::QueryProcessModules(targetPid_, modules_, &accessDeniedModules_);
    }

    if (forceAllCounts || activeTab_ == InspectorTab::Threads) {
        std::vector<ProcessThreadItem> nextThreads;
        NtTelemetryCollector::QueryProcessThreads(targetPid_, &modules_, nextThreads, &accessDeniedThreads_);

        const ULONGLONG nowMs = GetTickCount64();
        const double dt100ns = (prevThreadTickMs_ > 0 && nowMs > prevThreadTickMs_)
            ? (static_cast<double>(nowMs - prevThreadTickMs_) * 10000.0)
            : 0.0;
        const uint32_t cores = std::max<uint32_t>(1u, collector_->GetCpuSpecs().logicalProcessors);

        std::unordered_map<uint32_t, uint64_t> curTimes;
        curTimes.reserve(nextThreads.size());
        for (auto& t : nextThreads) {
            curTimes[t.tid] = t.totalTime100ns;
            if (dt100ns > 100000.0) {
                auto it = prevThreadTimes_.find(t.tid);
                if (it != prevThreadTimes_.end() && t.totalTime100ns >= it->second) {
                    double d = static_cast<double>(t.totalTime100ns - it->second);
                    t.cpuPercent = std::clamp((d * 100.0) / (dt100ns * static_cast<double>(cores)), 0.0, 100.0);
                }
            }
        }
        prevThreadTimes_.swap(curTimes);
        prevThreadTickMs_ = nowMs;
        threads_ = std::move(nextThreads);
    }

    if (activeTab_ == InspectorTab::Handles || (forceAllCounts && activeTab_ == InspectorTab::Handles)) {
        collector_->QueryProcessHandles(targetPid_, handles_, &accessDeniedHandles_);
    }

    if (forceAllCounts || activeTab_ == InspectorTab::Network) {
        std::vector<NetworkConnectionItem> allConns;
        const std::vector<RawProcessSample> emptyProcs;
        collector_->QueryNetworkConnections(knownProcs ? *knownProcs : emptyProcs, allConns);
        connections_.clear();
        for (auto& c : allConns) {
            if (c.pid == targetPid_) {
                connections_.push_back(std::move(c));
            }
        }
    }

    RebuildFilteredRows();
}

void ProcessInspectorDialog::RebuildFilteredRows() {
    filteredIndices_.clear();

    if (activeTab_ == InspectorTab::Modules) {
        for (size_t i = 0; i < modules_.size(); ++i) {
            const auto& m = modules_[i];
            if (!filterText_.empty()) {
                std::wstring baseHex = FormatHex64(m.baseAddress, 12);
                if (!ContainsIgnoreCase(m.name, filterText_) &&
                    !ContainsIgnoreCase(m.fullPath, filterText_) &&
                    !ContainsIgnoreCase(baseHex, filterText_)) continue;
            }
            filteredIndices_.push_back(i);
        }
        std::sort(filteredIndices_.begin(), filteredIndices_.end(), [&](size_t a, size_t b) {
            const auto& ma = modules_[a];
            const auto& mb = modules_[b];
            int cmp = 0;
            if (sortCol_ == 0) cmp = _wcsicmp(ma.name.c_str(), mb.name.c_str());
            else if (sortCol_ == 1) cmp = (ma.baseAddress < mb.baseAddress) ? -1 : (ma.baseAddress > mb.baseAddress ? 1 : 0);
            else if (sortCol_ == 2) cmp = (ma.sizeBytes < mb.sizeBytes) ? -1 : (ma.sizeBytes > mb.sizeBytes ? 1 : 0);
            else cmp = _wcsicmp(ma.fullPath.c_str(), mb.fullPath.c_str());
            if (cmp == 0) cmp = (a < b) ? -1 : 1;
            return sortDesc_ ? (cmp > 0) : (cmp < 0);
        });
    } else if (activeTab_ == InspectorTab::Threads) {
        for (size_t i = 0; i < threads_.size(); ++i) {
            const auto& t = threads_[i];
            if (!filterText_.empty()) {
                std::wstring tidStr = std::to_wstring(t.tid);
                if (!ContainsIgnoreCase(tidStr, filterText_) &&
                    !ContainsIgnoreCase(t.startSymbol, filterText_) &&
                    !ContainsIgnoreCase(t.stateText, filterText_)) continue;
            }
            filteredIndices_.push_back(i);
        }
        std::sort(filteredIndices_.begin(), filteredIndices_.end(), [&](size_t a, size_t b) {
            const auto& ta = threads_[a];
            const auto& tb = threads_[b];
            int cmp = 0;
            if (sortCol_ == 0) cmp = (ta.tid < tb.tid) ? -1 : (ta.tid > tb.tid ? 1 : 0);
            else if (sortCol_ == 1) {
                if (std::fabs(ta.cpuPercent - tb.cpuPercent) > 0.001) cmp = (ta.cpuPercent < tb.cpuPercent) ? -1 : 1;
                else cmp = (ta.totalTime100ns < tb.totalTime100ns) ? -1 : (ta.totalTime100ns > tb.totalTime100ns ? 1 : 0);
            }
            else if (sortCol_ == 2) cmp = (ta.totalTime100ns < tb.totalTime100ns) ? -1 : (ta.totalTime100ns > tb.totalTime100ns ? 1 : 0);
            else if (sortCol_ == 3) cmp = (ta.priority < tb.priority) ? -1 : (ta.priority > tb.priority ? 1 : 0);
            else if (sortCol_ == 4) cmp = _wcsicmp(ta.stateText.c_str(), tb.stateText.c_str());
            else cmp = _wcsicmp(ta.startSymbol.c_str(), tb.startSymbol.c_str());
            if (cmp == 0) cmp = (ta.tid < tb.tid) ? -1 : 1;
            return sortDesc_ ? (cmp > 0) : (cmp < 0);
        });
    } else if (activeTab_ == InspectorTab::Handles) {
        for (size_t i = 0; i < handles_.size(); ++i) {
            const auto& h = handles_[i];
            if (!filterText_.empty()) {
                std::wstring hHex = FormatHex64(h.handleValue, 4);
                if (!ContainsIgnoreCase(h.typeName, filterText_) &&
                    !ContainsIgnoreCase(h.objectName, filterText_) &&
                    !ContainsIgnoreCase(hHex, filterText_)) continue;
            }
            filteredIndices_.push_back(i);
        }
        std::sort(filteredIndices_.begin(), filteredIndices_.end(), [&](size_t a, size_t b) {
            const auto& ha = handles_[a];
            const auto& hb = handles_[b];
            int cmp = 0;
            if (sortCol_ == 0) {
                if (sortDesc_) cmp = (ha.handleValue < hb.handleValue) ? -1 : (ha.handleValue > hb.handleValue ? 1 : 0);
                else {
                    bool an = !ha.objectName.empty(), bn = !hb.objectName.empty();
                    if (an != bn) return an > bn;
                    return ha.handleValue < hb.handleValue;
                }
            } else if (sortCol_ == 1) cmp = _wcsicmp(ha.typeName.c_str(), hb.typeName.c_str());
            else if (sortCol_ == 2) cmp = (ha.grantedAccess < hb.grantedAccess) ? -1 : (ha.grantedAccess > hb.grantedAccess ? 1 : 0);
            else cmp = _wcsicmp(ha.objectName.c_str(), hb.objectName.c_str());
            if (cmp == 0) cmp = (ha.handleValue < hb.handleValue) ? -1 : 1;
            return sortDesc_ ? (cmp > 0) : (cmp < 0);
        });
    } else {
        for (size_t i = 0; i < connections_.size(); ++i) {
            const auto& c = connections_[i];
            if (!filterText_.empty()) {
                if (!ContainsIgnoreCase(ProtoLabel(c.protocol), filterText_) &&
                    !ContainsIgnoreCase(c.localEndpoint, filterText_) &&
                    !ContainsIgnoreCase(c.remoteEndpoint, filterText_)) continue;
            }
            filteredIndices_.push_back(i);
        }
        std::sort(filteredIndices_.begin(), filteredIndices_.end(), [&](size_t a, size_t b) {
            const auto& ca = connections_[a];
            const auto& cb = connections_[b];
            int cmp = 0;
            if (sortCol_ == 0) cmp = static_cast<int>(ca.protocol) - static_cast<int>(cb.protocol);
            else if (sortCol_ == 1) cmp = (ca.localPort < cb.localPort) ? -1 : (ca.localPort > cb.localPort ? 1 : 0);
            else if (sortCol_ == 2) cmp = _wcsicmp(ca.remoteEndpoint.c_str(), cb.remoteEndpoint.c_str());
            else cmp = static_cast<int>(ca.tcpState) - static_cast<int>(cb.tcpState);
            if (cmp == 0) cmp = (ca.localPort < cb.localPort) ? -1 : 1;
            return sortDesc_ ? (cmp > 0) : (cmp < 0);
        });
    }

    if (selectedRow_ >= static_cast<int>(filteredIndices_.size())) selectedRow_ = -1;
    ClampScroll();
}

void ProcessInspectorDialog::ClampScroll() {
    const float viewH = std::max(0.0f, rcTableBody_.bottom - rcTableBody_.top);
    const float contentH = static_cast<float>(filteredIndices_.size()) * kRowH;
    maxScrollY_ = std::max(0.0f, contentH - viewH);
    scrollY_    = std::clamp(scrollY_, 0.0f, maxScrollY_);
}

void ProcessInspectorDialog::Render() {
    if (!EnsureRenderTarget()) return;
    D2D1_SIZE_F sz = hwndRt_->GetSize();
    hwndRt_->BeginDraw();
    DrawToTarget(hwndRt_.Get(), sz.width, sz.height);
    if (hwndRt_->EndDraw() == D2DERR_RECREATE_TARGET) {
        DiscardDeviceResources();
    }
}

void ProcessInspectorDialog::RenderPreview(
    ID2D1RenderTarget* externalRt,
    ID2D1Factory* d2dFactory,
    IDWriteFactory* dwriteFactory,
    const ThemePalette& theme,
    NtTelemetryCollector* collector,
    uint32_t targetPid,
    const std::wstring& displayName,
    const std::wstring& iconPath,
    const std::vector<RawProcessSample>& currentProcs,
    InspectorTab tab,
    float W,
    float H) {
    if (!externalRt || !d2dFactory || !dwriteFactory) return;
    d2dFactory_    = d2dFactory;
    dwriteFactory_ = dwriteFactory;
    collector_     = collector;
    theme_         = theme;
    targetPid_     = targetPid;
    procName_      = displayName;
    iconPath_      = iconPath;
    activeTab_     = tab;
    sortCol_       = (tab == InspectorTab::Threads) ? 1 : 0;
    sortDesc_      = (tab == InspectorTab::Threads);

    if (!roundStroke_) roundStroke_ = UiDraw::CreateRoundStrokeStyle(d2dFactory_);
    CreateTextFormats();
    UpdateLiveHeaderFromProcs(currentProcs);
    RefreshActiveTabData(&currentProcs, true);
    // Sanitize local developer/user paths in headless preview bitmaps
    auto sanitizePreviewPath = [](std::wstring& p) {
        if (p.empty()) return;
        size_t uPos = p.find(L"\\Users\\");
        if (uPos == std::wstring::npos) uPos = p.find(L"\\users\\");
        if (uPos != std::wstring::npos) {
            size_t nameStart = uPos + 7;
            size_t nameEnd = p.find(L'\\', nameStart);
            if (nameEnd != std::wstring::npos) {
                p.replace(nameStart, nameEnd - nameStart, L"Demo");
            }
        }
        if (ContainsIgnoreCase(p, L"WinMonitor.exe")) {
            p = L"C:\\Program Files\\WinMonitor\\WinMonitor.exe";
        } else if (ContainsIgnoreCase(p, L"\\win-monitor")) {
            size_t slash = p.find_last_of(L"\\/");
            std::wstring leaf = (slash != std::wstring::npos) ? p.substr(slash + 1) : p;
            p = L"C:\\Program Files\\WinMonitor\\" + leaf;
        }
    };
    for (auto& m : modules_) sanitizePreviewPath(m.fullPath);
    for (auto& h : handles_) sanitizePreviewPath(h.objectName);
    if (!filteredIndices_.empty()) selectedRow_ = 0;

    ComPtr<ID2D1SolidColorBrush> savedBrush = brush_;
    iconCache_.ClearRenderTargetBitmaps();
    brush_.Reset();
    externalRt->CreateSolidColorBrush(theme_.textPrimary, brush_.GetAddressOf());
    if (brush_) {
        DrawToTarget(externalRt, W, H);
    }
    iconCache_.ClearRenderTargetBitmaps();
    brush_ = savedBrush;
}

void ProcessInspectorDialog::DrawToTarget(ID2D1RenderTarget* rt, float W, float H) {
    using S = I18n::S;
    rt->Clear(theme_.bgWindow);

    const float padX = 16.0f;
    const float rightX = W - padX;

    // ==================== 1. Header Strip ====================
    const float hdrTop = 12.0f;
    D2D1_RECT_F rcIcon = D2D1::RectF(padX, hdrTop + 4.0f, padX + 24.0f, hdrTop + 28.0f);
    ID2D1Bitmap* bmp = !iconPath_.empty() ? iconCache_.GetOrLoadIcon(rt, iconPath_, 32) : nullptr;
    if (bmp) {
        rt->DrawBitmap(bmp, rcIcon, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
    } else {
        UiDraw::DrawFallbackProcessIcon(rt, brush_.Get(), fmtBadge_.Get(), rcIcon, procName_, targetPid_ <= 4, theme_);
    }

    // Top-right Auto-Refresh & Refresh Now pills
    float hdrRx = rightX;
    {
        const wchar_t* refTxt = I18n::Tr(S::InspRefreshNow);
        const float rw = std::ceil(MeasureTextW(refTxt, fmtBadge_.Get(), 120.0f)) + 30.0f;
        rcBtnRefresh_ = D2D1::RectF(hdrRx - rw, hdrTop + 2.0f, hdrRx, hdrTop + 28.0f);
        hdrRx = rcBtnRefresh_.left - 6.0f;
        const bool hov = (hoveredBtn_ == 5);
        brush_->SetColor(hov ? theme_.bgRowHover : theme_.bgSurface);
        rt->FillRoundedRectangle(D2D1::RoundedRect(rcBtnRefresh_, 6.5f, 6.5f), brush_.Get());
        brush_->SetColor(hov ? theme_.borderStrong : theme_.borderSubtle);
        rt->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rcBtnRefresh_), 6.5f, 6.5f), brush_.Get(), 1.0f);
        UiDraw::DrawIconRestart(rt, d2dFactory_, brush_.Get(), roundStroke_.Get(),
                                rcBtnRefresh_.left + 12.0f, hdrTop + 15.0f, 4.8f,
                                hov ? theme_.textPrimary : theme_.textSecondary);
        if (fmtBadge_) {
            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(hov ? theme_.textPrimary : theme_.textSecondary);
            rt->DrawTextW(refTxt, static_cast<UINT32>(std::wcslen(refTxt)), fmtBadge_.Get(),
                          D2D1::RectF(rcBtnRefresh_.left + 21.0f, rcBtnRefresh_.top, rcBtnRefresh_.right - 4.0f, rcBtnRefresh_.bottom), brush_.Get());
        }
    }
    {
        const wchar_t* autoTxt = I18n::Tr(S::InspAutoRefresh);
        const float aw = std::ceil(MeasureTextW(autoTxt, fmtBadge_.Get(), 130.0f)) + 26.0f;
        rcBtnAutoRefresh_ = D2D1::RectF(hdrRx - aw, hdrTop + 2.0f, hdrRx, hdrTop + 28.0f);
        hdrRx = rcBtnAutoRefresh_.left - 8.0f;
        const bool hov = (hoveredBtn_ == 4);
        brush_->SetColor(autoRefresh_ ? theme_.accentSoft : (hov ? theme_.bgRowHover : theme_.bgSurface));
        rt->FillRoundedRectangle(D2D1::RoundedRect(rcBtnAutoRefresh_, 6.5f, 6.5f), brush_.Get());
        brush_->SetColor(autoRefresh_ ? theme_.accentBorder : (hov ? theme_.borderStrong : theme_.borderSubtle));
        rt->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rcBtnAutoRefresh_), 6.5f, 6.5f), brush_.Get(), 1.0f);
        brush_->SetColor(autoRefresh_ ? theme_.green : theme_.textMuted);
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rcBtnAutoRefresh_.left + 10.5f, hdrTop + 15.0f), 2.6f, 2.6f), brush_.Get());
        if (fmtBadge_) {
            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(autoRefresh_ ? theme_.accent : theme_.textSecondary);
            rt->DrawTextW(autoTxt, static_cast<UINT32>(std::wcslen(autoTxt)), fmtBadge_.Get(),
                          D2D1::RectF(rcBtnAutoRefresh_.left + 18.0f, rcBtnAutoRefresh_.top, rcBtnAutoRefresh_.right - 4.0f, rcBtnAutoRefresh_.bottom), brush_.Get());
        }
    }

    // Process Name + Optional Group Member PID Switcher Pill
    float titleL = padX + 32.0f;
    if (fmtTitle_) {
        const float maxTw = std::max(60.0f, hdrRx - titleL - (groupMembers_.size() > 1 ? 110.0f : 8.0f));
        const float tw = std::min(maxTw, std::ceil(MeasureTextW(procName_, fmtTitle_.Get(), maxTw)) + 4.0f);
        fmtTitle_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtTitle_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(theme_.textPrimary);
        rt->DrawTextW(procName_.c_str(), static_cast<UINT32>(procName_.size()), fmtTitle_.Get(),
                      D2D1::RectF(titleL, hdrTop - 2.0f, titleL + tw, hdrTop + 22.0f), brush_.Get());

        rcMemberSwitch_ = {};
        if (groupMembers_.size() > 1 && fmtBadge_) {
            wchar_t swBuf[64]{};
            std::swprintf(swBuf, 64, L"%s (%zu)", I18n::Tr(S::InspSwitchMember), groupMembers_.size());
            const float swW = std::ceil(MeasureTextW(swBuf, fmtBadge_.Get(), 150.0f)) + 24.0f;
            const float sx0 = titleL + tw + 8.0f;
            if (sx0 + swW < hdrRx) {
                rcMemberSwitch_ = D2D1::RectF(sx0, hdrTop + 1.0f, sx0 + swW, hdrTop + 21.0f);
                const bool hov = (hoveredBtn_ == 6);
                brush_->SetColor(hov ? theme_.bgRowHover : theme_.bgElevated);
                rt->FillRoundedRectangle(D2D1::RoundedRect(rcMemberSwitch_, 5.0f, 5.0f), brush_.Get());
                brush_->SetColor(hov ? theme_.borderStrong : theme_.borderSubtle);
                rt->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rcMemberSwitch_), 5.0f, 5.0f), brush_.Get(), 1.0f);
                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textSecondary);
                rt->DrawTextW(swBuf, static_cast<UINT32>(std::wcslen(swBuf)), fmtBadge_.Get(),
                              D2D1::RectF(rcMemberSwitch_.left + 8.0f, rcMemberSwitch_.top, rcMemberSwitch_.right - 14.0f, rcMemberSwitch_.bottom), brush_.Get());
                UiDraw::DrawIconChevron(rt, brush_.Get(), roundStroke_.Get(), rcMemberSwitch_.right - 9.0f, hdrTop + 11.0f, 2.8f, true, theme_.textSecondary);
            }
        }
    }

    if (fmtSub_) {
        std::wstring subLine;
        if (!procAlive_) {
            subLine = I18n::Tr(S::InspProcExited);
        } else {
            wchar_t mbuf[160]{};
            std::swprintf(mbuf, 160, I18n::Tr(S::InspMetaFmt),
                          targetPid_,
                          FormatPercent(liveCpuPct_, true).c_str(),
                          FormatBytesMemory(liveMemBytes_).c_str(),
                          liveThreads_,
                          liveHandles_);
            subLine = mbuf;
        }
        fmtSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(procAlive_ ? theme_.textMuted : theme_.red);
        rt->DrawTextW(subLine.c_str(), static_cast<UINT32>(subLine.size()), fmtSub_.Get(),
                      D2D1::RectF(titleL, hdrTop + 21.0f, hdrRx, hdrTop + 40.0f), brush_.Get());
    }

    // ==================== 2. Tab Switcher + Filter Box ====================
    const float barY = 58.0f;
    const float barH = 30.0f;

    wchar_t t0[48]{}, t1[48]{}, t2[48]{}, t3[48]{};
    std::swprintf(t0, 48, I18n::Tr(S::InspTabModulesFmt), modules_.size());
    std::swprintf(t1, 48, I18n::Tr(S::InspTabThreadsFmt), threads_.size());
    std::swprintf(t2, 48, activeTab_ == InspectorTab::Handles || !handles_.empty()
                              ? I18n::Tr(S::InspTabHandlesFmt) : I18n::Tr(S::InspTabHandlesFmt),
                  (!handles_.empty() || activeTab_ == InspectorTab::Handles) ? handles_.size() : static_cast<size_t>(liveHandles_));
    std::swprintf(t3, 48, I18n::Tr(S::InspTabNetworkFmt), connections_.size());
    const wchar_t* tabNames[4] = { t0, t1, t2, t3 };

    float tabW[4]{};
    float totalTabsW = 4.0f;
    for (int i = 0; i < 4; ++i) {
        tabW[i] = std::ceil(MeasureTextW(tabNames[i], fmtTabActive_.Get(), 140.0f)) + 22.0f;
        totalTabsW += tabW[i];
    }

    D2D1_RECT_F rcTabTrack = D2D1::RectF(padX, barY, padX + totalTabsW, barY + barH);
    brush_->SetColor(theme_.bgInput);
    rt->FillRoundedRectangle(D2D1::RoundedRect(rcTabTrack, 7.5f, 7.5f), brush_.Get());
    brush_->SetColor(theme_.borderSubtle);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rcTabTrack), 7.5f, 7.5f), brush_.Get(), 1.0f);

    float tx = rcTabTrack.left + 2.0f;
    for (int i = 0; i < 4; ++i) {
        rcTabs_[i] = D2D1::RectF(tx, barY + 2.0f, tx + tabW[i], barY + barH - 2.0f);
        const bool act = (static_cast<int>(activeTab_) == i);
        const bool hov = (hoveredBtn_ == i);
        if (act) {
            if (!theme_.isDark) UiDraw::DrawCardShadow(rt, brush_.Get(), rcTabs_[i], 5.5f, false);
            brush_->SetColor(theme_.isDark ? theme_.bgElevated : theme_.bgSurface);
            rt->FillRoundedRectangle(D2D1::RoundedRect(rcTabs_[i], 5.5f, 5.5f), brush_.Get());
            brush_->SetColor(theme_.borderSubtle);
            rt->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rcTabs_[i]), 5.5f, 5.5f), brush_.Get(), 1.0f);
        } else if (hov) {
            brush_->SetColor(theme_.bgRowHover);
            rt->FillRoundedRectangle(D2D1::RoundedRect(rcTabs_[i], 5.5f, 5.5f), brush_.Get());
        }
        IDWriteTextFormat* tf = act ? fmtTabActive_.Get() : fmtTab_.Get();
        if (tf) {
            tf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            tf->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(act ? theme_.textPrimary : (hov ? theme_.textPrimary : theme_.textSecondary));
            rt->DrawTextW(tabNames[i], static_cast<UINT32>(std::wcslen(tabNames[i])), tf, rcTabs_[i], brush_.Get());
        }
        tx += tabW[i];
    }

    // Inline Filter Box
    const float fltL = std::max(rcTabTrack.right + 12.0f, rightX - 260.0f);
    rcFilterBox_ = D2D1::RectF(fltL, barY, rightX, barY + barH);
    rcFilterClear_ = filterText_.empty() ? D2D1::RectF(0, 0, 0, 0)
        : D2D1::RectF(rcFilterBox_.right - 23.0f, barY + 4.0f, rcFilterBox_.right - 4.0f, barY + barH - 4.0f);

    if (filterFocused_) {
        brush_->SetColor(theme_.accentSoft);
        rt->FillRoundedRectangle(D2D1::RoundedRect(
            D2D1::RectF(rcFilterBox_.left - 1.5f, rcFilterBox_.top - 1.5f, rcFilterBox_.right + 1.5f, rcFilterBox_.bottom + 1.5f),
            8.5f, 8.5f), brush_.Get());
    }
    brush_->SetColor(theme_.bgSurface);
    rt->FillRoundedRectangle(D2D1::RoundedRect(rcFilterBox_, 7.0f, 7.0f), brush_.Get());
    brush_->SetColor(filterFocused_ ? theme_.accentBorder : theme_.borderSubtle);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rcFilterBox_), 7.0f, 7.0f), brush_.Get(), 1.0f);
    UiDraw::DrawIconSearch(rt, brush_.Get(), roundStroke_.Get(), rcFilterBox_.left + 12.5f, barY + barH * 0.5f, 4.8f,
                           filterFocused_ ? theme_.accent : theme_.textMuted);

    if (fmtSub_) {
        fmtSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        const wchar_t* dispTxt = filterText_.empty() ? I18n::Tr(S::InspSearchHint) : filterText_.c_str();
        brush_->SetColor(filterText_.empty() ? theme_.textMuted : theme_.textPrimary);
        D2D1_RECT_F rcFt = D2D1::RectF(rcFilterBox_.left + 25.0f, barY, rcFilterBox_.right - (filterText_.empty() ? 8.0f : 25.0f), barY + barH);
        rt->DrawTextW(dispTxt, static_cast<UINT32>(std::wcslen(dispTxt)), fmtSub_.Get(), rcFt, brush_.Get());
    }
    if (!filterText_.empty()) {
        if (hoveredBtn_ == 7) {
            brush_->SetColor(theme_.bgRowHover);
            rt->FillRoundedRectangle(D2D1::RoundedRect(rcFilterClear_, 4.0f, 4.0f), brush_.Get());
        }
        UiDraw::DrawIconClose(rt, brush_.Get(), roundStroke_.Get(),
                              (rcFilterClear_.left + rcFilterClear_.right) * 0.5f, barY + barH * 0.5f, 3.1f,
                              hoveredBtn_ == 7 ? theme_.textPrimary : theme_.textMuted);
    }

    // ==================== 3. Main Data Table Card ====================
    const float tblTop = 98.0f;
    const float tblBot = H - 50.0f;
    const float colHdrH = 31.0f;
    D2D1_RECT_F rcCard = D2D1::RectF(padX, tblTop, rightX, tblBot);
    rcTableHeader_ = D2D1::RectF(padX, tblTop, rightX, tblTop + colHdrH);
    rcTableBody_   = D2D1::RectF(padX, tblTop + colHdrH, rightX - 10.0f, tblBot - 2.0f);
    rcScrollTrack_ = D2D1::RectF(rightX - 9.0f, tblTop + colHdrH + 4.0f, rightX - 2.0f, tblBot - 4.0f);
    ClampScroll();
    if (maxScrollY_ <= 1.0f) {
        rcTableBody_.right = rightX - 2.0f;
    }

    UiDraw::DrawCardShadow(rt, brush_.Get(), rcCard, 10.0f, theme_.isDark);
    brush_->SetColor(theme_.bgSurface);
    rt->FillRoundedRectangle(D2D1::RoundedRect(rcCard, 10.0f, 10.0f), brush_.Get());
    brush_->SetColor(theme_.bgElevated);
    rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcCard.left, rcCard.top, rcCard.right, rcCard.top + colHdrH + 6.0f), 10.0f, 10.0f), brush_.Get());
    brush_->SetColor(theme_.bgSurface);
    rt->FillRectangle(D2D1::RectF(rcCard.left, rcCard.top + colHdrH, rcCard.right, rcCard.top + colHdrH + 8.0f), brush_.Get());
    UiDraw::DrawHairlineH(rt, brush_.Get(), rcCard.left + 1.0f, rcCard.right - 1.0f, rcCard.top + colHdrH, theme_.borderSubtle);

    const float tL = rcTableBody_.left + 10.0f;
    const float tR = rcTableBody_.right - 8.0f;
    const float tW = std::max(300.0f, tR - tL);

    struct ColDef {
        const wchar_t* title;
        DWRITE_TEXT_ALIGNMENT align;
    };
    ColDef cols[6]{};

    if (activeTab_ == InspectorTab::Modules) {
        colCount_ = 4;
        colEdges_[0] = tL;
        colEdges_[1] = tL + std::clamp(tW * 0.24f, 130.0f, 210.0f);
        colEdges_[2] = colEdges_[1] + 132.0f;
        colEdges_[3] = colEdges_[2] + 88.0f;
        colEdges_[4] = tR;
        cols[0] = { I18n::Tr(S::InspColModName), DWRITE_TEXT_ALIGNMENT_LEADING };
        cols[1] = { I18n::Tr(S::InspColModBase), DWRITE_TEXT_ALIGNMENT_LEADING };
        cols[2] = { I18n::Tr(S::InspColModSize), DWRITE_TEXT_ALIGNMENT_TRAILING };
        cols[3] = { I18n::Tr(S::InspColModPath), DWRITE_TEXT_ALIGNMENT_LEADING };
    } else if (activeTab_ == InspectorTab::Threads) {
        colCount_ = 6;
        colEdges_[0] = tL;
        colEdges_[1] = tL + 68.0f;
        colEdges_[2] = colEdges_[1] + 68.0f;
        colEdges_[3] = colEdges_[2] + 86.0f;
        colEdges_[4] = colEdges_[3] + 58.0f;
        colEdges_[5] = colEdges_[4] + std::clamp(tW * 0.24f, 140.0f, 195.0f);
        colEdges_[6] = tR;
        cols[0] = { I18n::Tr(S::InspColThrTid),   DWRITE_TEXT_ALIGNMENT_TRAILING };
        cols[1] = { I18n::Tr(S::InspColThrCpu),   DWRITE_TEXT_ALIGNMENT_TRAILING };
        cols[2] = { I18n::Tr(S::InspColThrTime),  DWRITE_TEXT_ALIGNMENT_TRAILING };
        cols[3] = { I18n::Tr(S::InspColThrPrio),  DWRITE_TEXT_ALIGNMENT_CENTER };
        cols[4] = { I18n::Tr(S::InspColThrState), DWRITE_TEXT_ALIGNMENT_LEADING };
        cols[5] = { I18n::Tr(S::InspColThrStart), DWRITE_TEXT_ALIGNMENT_LEADING };
    } else if (activeTab_ == InspectorTab::Handles) {
        colCount_ = 4;
        colEdges_[0] = tL;
        colEdges_[1] = tL + 78.0f;
        colEdges_[2] = colEdges_[1] + 114.0f;
        colEdges_[3] = colEdges_[2] + 98.0f;
        colEdges_[4] = tR;
        cols[0] = { I18n::Tr(S::InspColHndVal),    DWRITE_TEXT_ALIGNMENT_LEADING };
        cols[1] = { I18n::Tr(S::InspColHndType),   DWRITE_TEXT_ALIGNMENT_LEADING };
        cols[2] = { I18n::Tr(S::InspColHndAccess), DWRITE_TEXT_ALIGNMENT_LEADING };
        cols[3] = { I18n::Tr(S::InspColHndName),   DWRITE_TEXT_ALIGNMENT_LEADING };
    } else {
        colCount_ = 4;
        colEdges_[0] = tL;
        colEdges_[1] = tL + 76.0f;
        colEdges_[2] = colEdges_[1] + std::clamp((tW - 196.0f) * 0.5f, 130.0f, 260.0f);
        colEdges_[4] = tR;
        colEdges_[3] = tR - 116.0f;
        cols[0] = { I18n::Tr(S::NetColProto),  DWRITE_TEXT_ALIGNMENT_CENTER };
        cols[1] = { I18n::Tr(S::NetColLocal),  DWRITE_TEXT_ALIGNMENT_LEADING };
        cols[2] = { I18n::Tr(S::NetColRemote), DWRITE_TEXT_ALIGNMENT_LEADING };
        cols[3] = { I18n::Tr(S::NetColState),  DWRITE_TEXT_ALIGNMENT_CENTER };
    }

    if (fmtColHdr_) {
        for (int c = 0; c < colCount_; ++c) {
            const float x0 = colEdges_[c] + 4.0f;
            const bool nextIsLeading = (c + 1 < colCount_ && cols[c + 1].align == DWRITE_TEXT_ALIGNMENT_LEADING);
            const float rightPad = (cols[c].align == DWRITE_TEXT_ALIGNMENT_TRAILING && nextIsLeading) ? 16.0f : 6.0f;
            const float x1 = colEdges_[c + 1] - rightPad;
            const bool isSorted = (sortCol_ == c);
            const bool isHov = (hoveredCol_ == c);
            if (isHov) {
                brush_->SetColor(theme_.bgRowHover);
                rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x0 - 3.0f, tblTop + 3.0f, x1 + 3.0f, tblTop + colHdrH - 3.0f), 4.0f, 4.0f), brush_.Get());
            }
            fmtColHdr_->SetTextAlignment(cols[c].align);
            fmtColHdr_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(isSorted ? theme_.accent : (isHov ? theme_.textPrimary : theme_.textSecondary));
            float tr = (isSorted && cols[c].align == DWRITE_TEXT_ALIGNMENT_TRAILING) ? std::max(x0 + 12.0f, x1 - 12.0f) : x1;
            rt->DrawTextW(cols[c].title, static_cast<UINT32>(std::wcslen(cols[c].title)), fmtColHdr_.Get(),
                          D2D1::RectF(x0, tblTop, tr, tblTop + colHdrH), brush_.Get());
            if (isSorted) {
                float tw = MeasureTextW(cols[c].title, fmtColHdr_.Get(), std::max(12.0f, tr - x0));
                float ax = x1 - 4.0f;
                if (cols[c].align == DWRITE_TEXT_ALIGNMENT_LEADING) ax = std::min(x1 - 4.0f, x0 + tw + 7.5f);
                else if (cols[c].align == DWRITE_TEXT_ALIGNMENT_CENTER) ax = std::min(x1 - 4.0f, (x0 + tr + tw) * 0.5f + 7.0f);
                UiDraw::DrawIconArrowVertical(rt, brush_.Get(), roundStroke_.Get(), ax, tblTop + colHdrH * 0.5f, 3.4f, sortDesc_, theme_.accent);
            }
        }
    }

    // Table Rows
    rt->PushAxisAlignedClip(rcTableBody_, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    if (filteredIndices_.empty() && fmtTab_) {
        const bool denied = (activeTab_ == InspectorTab::Modules && accessDeniedModules_ && modules_.empty()) ||
                            (activeTab_ == InspectorTab::Handles && accessDeniedHandles_ && handles_.empty());
        const wchar_t* emptyMsg = I18n::Tr(denied ? S::InspAccessDeniedHint : S::InspEmptyHint);
        fmtTab_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        fmtTab_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(theme_.textMuted);
        rt->DrawTextW(emptyMsg, static_cast<UINT32>(std::wcslen(emptyMsg)), fmtTab_.Get(), rcTableBody_, brush_.Get());
    }

    float curY = rcTableBody_.top - scrollY_;
    for (size_t i = 0; i < filteredIndices_.size(); ++i) {
        const float nextY = curY + kRowH;
        if (nextY < rcTableBody_.top) { curY = nextY; continue; }
        if (curY > rcTableBody_.bottom) break;

        D2D1_RECT_F rcRow = D2D1::RectF(rcCard.left + 4.0f, curY + 1.0f, rcTableBody_.right - 2.0f, nextY - 1.0f);
        const bool isSel = (static_cast<int>(i) == selectedRow_);
        const bool isHov = (static_cast<int>(i) == hoveredRow_);
        if (isSel) {
            brush_->SetColor(theme_.bgRowSelected);
            rt->FillRoundedRectangle(D2D1::RoundedRect(rcRow, 5.5f, 5.5f), brush_.Get());
            brush_->SetColor(theme_.accent);
            rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcRow.left + 2.5f, curY + 7.0f, rcRow.left + 5.0f, nextY - 7.0f), 1.25f, 1.25f), brush_.Get());
        } else if (isHov) {
            brush_->SetColor(theme_.bgRowHover);
            rt->FillRoundedRectangle(D2D1::RoundedRect(rcRow, 5.5f, 5.5f), brush_.Get());
        } else if (i > 0) {
            UiDraw::DrawHairlineH(rt, brush_.Get(), tL, tR, curY, theme_.borderSubtle);
        }

        const float midY = (curY + nextY) * 0.5f;
        const size_t rawIdx = filteredIndices_[i];

        auto drawCell = [&](int c, std::wstring_view txt, IDWriteTextFormat* fmt, const D2D1_COLOR_F& col, DWRITE_TEXT_ALIGNMENT align) {
            if (!fmt || txt.empty()) return;
            fmt->SetTextAlignment(align);
            fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(col);
            const bool nextIsLeading = (c + 1 < colCount_ && cols[c + 1].align == DWRITE_TEXT_ALIGNMENT_LEADING);
            const float rightPad = (align == DWRITE_TEXT_ALIGNMENT_TRAILING && nextIsLeading) ? 16.0f : 6.0f;
            rt->DrawTextW(txt.data(), static_cast<UINT32>(txt.size()), fmt,
                          D2D1::RectF(colEdges_[c] + 4.0f, curY, colEdges_[c + 1] - rightPad, nextY), brush_.Get());
        };

        if (activeTab_ == InspectorTab::Modules && rawIdx < modules_.size()) {
            const auto& m = modules_[rawIdx];
            const bool isExe = EndsWithExeOrPrimary(m.name);
            drawCell(0, m.name, isExe ? fmtTabActive_.Get() : fmtCell_.Get(),
                     isExe ? theme_.accent : theme_.textPrimary, DWRITE_TEXT_ALIGNMENT_LEADING);
            drawCell(1, FormatHex64(m.baseAddress, 12), fmtCellMono_.Get(), theme_.textMuted, DWRITE_TEXT_ALIGNMENT_LEADING);
            drawCell(2, FormatBytesMemory(m.sizeBytes), fmtCellMono_.Get(), theme_.textSecondary, DWRITE_TEXT_ALIGNMENT_TRAILING);
            drawCell(3, m.fullPath, fmtCell_.Get(), theme_.textSecondary, DWRITE_TEXT_ALIGNMENT_LEADING);
        } else if (activeTab_ == InspectorTab::Threads && rawIdx < threads_.size()) {
            const auto& t = threads_[rawIdx];
            drawCell(0, std::to_wstring(t.tid), fmtCellMono_.Get(), theme_.textPrimary, DWRITE_TEXT_ALIGNMENT_TRAILING);
            std::wstring cpuStr = FormatPercent(t.cpuPercent, true);
            D2D1_COLOR_F cpuCol = t.cpuPercent >= 15.0 ? theme_.red : (t.cpuPercent >= 1.0 ? theme_.amber : (t.cpuPercent >= 0.05 ? theme_.textPrimary : theme_.textMuted));
            drawCell(1, cpuStr, fmtCellMono_.Get(), cpuCol, DWRITE_TEXT_ALIGNMENT_TRAILING);
            drawCell(2, FormatThreadTotalTime(t.totalTime100ns), fmtCellMono_.Get(), theme_.textSecondary, DWRITE_TEXT_ALIGNMENT_TRAILING);
            drawCell(3, std::to_wstring(t.priority), fmtCellMono_.Get(), theme_.textMuted, DWRITE_TEXT_ALIGNMENT_CENTER);

            D2D1_COLOR_F stCol = (t.threadState == 2) ? theme_.green : (t.stateText == L"Suspended" ? theme_.amber : theme_.textSecondary);
            drawCell(4, t.stateText, fmtCell_.Get(), stCol, DWRITE_TEXT_ALIGNMENT_LEADING);
            drawCell(5, t.startSymbol, fmtCellMono_.Get(), theme_.textPrimary, DWRITE_TEXT_ALIGNMENT_LEADING);
        } else if (activeTab_ == InspectorTab::Handles && rawIdx < handles_.size()) {
            const auto& h = handles_[rawIdx];
            drawCell(0, FormatHex64(h.handleValue, 4), fmtCellMono_.Get(), theme_.textMuted, DWRITE_TEXT_ALIGNMENT_LEADING);

            // Subtle colored type badge
            if (fmtBadge_) {
                D2D1_COLOR_F fg = theme_.textSecondary;
                D2D1_COLOR_F bg = theme_.bgElevated;
                bool brd = true;
                if (h.typeName == L"File") { fg = theme_.chartBlue; bg = theme_.accentSoft; brd = false; }
                else if (h.typeName == L"Key") { fg = theme_.purple; bg = theme_.purpleSoft; brd = false; }
                else if (h.typeName == L"Section") { fg = theme_.cyan; bg = theme_.accentSoft; brd = false; }
                else if (h.typeName == L"Process" || h.typeName == L"Thread") { fg = theme_.amber; bg = theme_.amberSoft; brd = false; }

                const float tw = MeasureTextW(h.typeName, fmtBadge_.Get(), 96.0f);
                const float pw = std::min(colEdges_[2] - colEdges_[1] - 10.0f, tw + 12.0f);
                D2D1_RECT_F rcP = D2D1::RectF(colEdges_[1] + 4.0f, midY - 8.5f, colEdges_[1] + 4.0f + pw, midY + 8.5f);
                brush_->SetColor(bg);
                rt->FillRoundedRectangle(D2D1::RoundedRect(rcP, 4.0f, 4.0f), brush_.Get());
                if (brd) {
                    brush_->SetColor(theme_.borderSubtle);
                    rt->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rcP), 4.0f, 4.0f), brush_.Get(), 1.0f);
                }
                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(fg);
                rt->DrawTextW(h.typeName.c_str(), static_cast<UINT32>(h.typeName.size()), fmtBadge_.Get(), rcP, brush_.Get());
            }

            drawCell(2, FormatHex64(h.grantedAccess, 8), fmtCellMono_.Get(), theme_.textMuted, DWRITE_TEXT_ALIGNMENT_LEADING);
            drawCell(3, h.objectName.empty() ? std::wstring_view(L"-") : std::wstring_view(h.objectName),
                     fmtCell_.Get(), h.objectName.empty() ? theme_.textMuted : theme_.textPrimary, DWRITE_TEXT_ALIGNMENT_LEADING);
        } else if (activeTab_ == InspectorTab::Network && rawIdx < connections_.size()) {
            const auto& c = connections_[rawIdx];
            drawCell(0, ProtoLabel(c.protocol), fmtBadge_.Get(),
                     (c.protocol == NetProtocol::Udp4 || c.protocol == NetProtocol::Udp6) ? theme_.purple : theme_.chartBlue,
                     DWRITE_TEXT_ALIGNMENT_CENTER);
            drawCell(1, c.localEndpoint, fmtCellMono_.Get(), theme_.textPrimary, DWRITE_TEXT_ALIGNMENT_LEADING);
            drawCell(2, c.remoteEndpoint, fmtCellMono_.Get(),
                     c.remoteEndpoint == L"*:*" ? theme_.textMuted : theme_.textSecondary, DWRITE_TEXT_ALIGNMENT_LEADING);
            const bool isEstab = (c.protocol == NetProtocol::Tcp4 || c.protocol == NetProtocol::Tcp6) && c.tcpState == 5;
            const bool isListen = (c.protocol == NetProtocol::Tcp4 || c.protocol == NetProtocol::Tcp6) && c.tcpState == 2;
            drawCell(3, TcpStateText(c.protocol, c.tcpState), fmtBadge_.Get(),
                     isEstab ? theme_.green : (isListen ? theme_.chartBlue : theme_.textSecondary),
                     DWRITE_TEXT_ALIGNMENT_CENTER);
        }

        curY = nextY;
    }
    rt->PopAxisAlignedClip();

    // Scrollbar
    float trackH = rcScrollTrack_.bottom - rcScrollTrack_.top;
    if (maxScrollY_ > 1.0f && trackH > 20.0f) {
        float viewH = rcTableBody_.bottom - rcTableBody_.top;
        float thumbH = std::clamp((viewH / (viewH + maxScrollY_)) * trackH, 26.0f, trackH);
        float thumbY = rcScrollTrack_.top + (scrollY_ / maxScrollY_) * (trackH - thumbH);
        rcScrollThumb_ = D2D1::RectF(rcScrollTrack_.left + 1.0f, thumbY, rcScrollTrack_.right - 1.0f, thumbY + thumbH);
        brush_->SetColor(draggingScrollbar_ ? theme_.accent : theme_.borderStrong);
        rt->FillRoundedRectangle(D2D1::RoundedRect(rcScrollThumb_, 2.5f, 2.5f), brush_.Get());
    } else {
        rcScrollThumb_ = {};
    }

    brush_->SetColor(theme_.borderSubtle);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rcCard), 10.0f, 10.0f), brush_.Get(), 1.0f);

    // ==================== 4. Footer Buttons ====================
    const float footY0 = H - 40.0f;
    const float footY1 = H - 11.0f;
    auto drawFootBtn = [&](D2D1_RECT_F& rc, float x0, float w, int btnId, const wchar_t* label) {
        rc = D2D1::RectF(x0, footY0, x0 + w, footY1);
        const bool hov = (hoveredBtn_ == btnId);
        if (!hov && !theme_.isDark) UiDraw::DrawCardShadow(rt, brush_.Get(), rc, 7.0f, false);
        brush_->SetColor(hov ? theme_.bgRowHover : theme_.bgSurface);
        rt->FillRoundedRectangle(D2D1::RoundedRect(rc, 7.0f, 7.0f), brush_.Get());
        brush_->SetColor(hov ? theme_.borderStrong : theme_.borderSubtle);
        rt->DrawRoundedRectangle(D2D1::RoundedRect(UiDraw::SnapStrokeRect(rc), 7.0f, 7.0f), brush_.Get(), 1.0f);
        if (fmtCell_) {
            fmtCell_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtCell_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(hov ? theme_.textPrimary : theme_.textSecondary);
            rt->DrawTextW(label, static_cast<UINT32>(std::wcslen(label)), fmtCell_.Get(), rc, brush_.Get());
        }
    };

    const wchar_t* openTxt = I18n::Tr(S::MenuOpenFileLoc);
    const wchar_t* copyTxt = I18n::Tr(S::MenuCopySub);
    const wchar_t* closeTxt = I18n::Tr(S::UpdDlgClose);
    const float openW  = std::ceil(MeasureTextW(openTxt, fmtCell_.Get(), 160.0f)) + 26.0f;
    const float copyW  = std::ceil(MeasureTextW(copyTxt, fmtCell_.Get(), 140.0f)) + 26.0f;
    const float closeW = std::max(84.0f, std::ceil(MeasureTextW(closeTxt, fmtCell_.Get(), 120.0f)) + 28.0f);

    drawFootBtn(rcBtnOpenLoc_, padX,              openW,  8,  openTxt);
    drawFootBtn(rcBtnCopy_,    padX + openW + 8.0f, copyW,  9,  copyTxt);
    drawFootBtn(rcBtnClose_,   rightX - closeW,   closeW, 10, closeTxt);
}

void ProcessInspectorDialog::ShowMemberSwitchMenu(int screenX, int screenY) {
    if (groupMembers_.size() <= 1) return;
    std::vector<UiMenuItem> menu;
    menu.reserve(groupMembers_.size());
    for (size_t i = 0; i < std::min<size_t>(groupMembers_.size(), 28); ++i) {
        const auto& m = groupMembers_[i];
        std::wstring lbl = m.imageName + L"  (PID " + std::to_wstring(m.pid) + L")";
        if (!m.roleLabel.empty()) lbl += L" · " + m.roleLabel;
        menu.push_back(UiMenuItem::Action(static_cast<UINT>(5000 + i), std::move(lbl),
                                          MenuIcon::None, L"", true, m.pid == targetPid_));
    }
    const UINT cmd = UiContextMenu::Show(hInst_, hwnd_, d2dFactory_, dwriteFactory_, theme_, menu, screenX, screenY);
    if (cmd >= 5000 && cmd < 5000 + groupMembers_.size()) {
        const auto& chosen = groupMembers_[cmd - 5000];
        targetPid_ = chosen.pid;
        procName_  = chosen.imageName;
        if (!chosen.exePath.empty()) iconPath_ = chosen.exePath;
        prevThreadTimes_.clear();
        prevThreadTickMs_ = 0;
        scrollY_ = 0.0f;
        selectedRow_ = -1;
        RefreshActiveTabData(nullptr, true);
        wchar_t titleBuf[160]{};
        std::swprintf(titleBuf, 160, I18n::Tr(I18n::S::InspTitleFmt), procName_.c_str(), targetPid_);
        if (hwnd_) {
            SetWindowTextW(hwnd_, titleBuf);
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
    }
}

void ProcessInspectorDialog::ShowRowContextMenu(int screenX, int screenY, int rowIdx) {
    if (rowIdx < 0 || static_cast<size_t>(rowIdx) >= filteredIndices_.size()) return;
    const size_t rawIdx = filteredIndices_[rowIdx];

    std::wstring pathToOpen;
    std::wstring copyLine;
    if (activeTab_ == InspectorTab::Modules && rawIdx < modules_.size()) {
        const auto& m = modules_[rawIdx];
        pathToOpen = m.fullPath;
        copyLine   = m.name + L"\t" + FormatHex64(m.baseAddress, 12) + L"\t" + FormatBytesMemory(m.sizeBytes) + L"\t" + m.fullPath;
    } else if (activeTab_ == InspectorTab::Threads && rawIdx < threads_.size()) {
        const auto& t = threads_[rawIdx];
        copyLine = L"TID " + std::to_wstring(t.tid) + L"\tCPU " + FormatPercent(t.cpuPercent, true) +
                   L"\t" + FormatThreadTotalTime(t.totalTime100ns) + L"\t" + t.stateText + L"\t" + t.startSymbol;
    } else if (activeTab_ == InspectorTab::Handles && rawIdx < handles_.size()) {
        const auto& h = handles_[rawIdx];
        if (h.typeName == L"File" && MwInternal::IsSafeExistingFilePath(h.objectName)) pathToOpen = h.objectName;
        copyLine = FormatHex64(h.handleValue, 4) + L"\t" + h.typeName + L"\t" + FormatHex64(h.grantedAccess, 8) + L"\t" + h.objectName;
    } else if (activeTab_ == InspectorTab::Network && rawIdx < connections_.size()) {
        const auto& c = connections_[rawIdx];
        copyLine = std::wstring(ProtoLabel(c.protocol)) + L"\t" + c.localEndpoint + L" -> " + c.remoteEndpoint + L"\t" + TcpStateText(c.protocol, c.tcpState);
    }

    const bool hasFile = MwInternal::IsSafeExistingFilePath(pathToOpen);
    std::vector<UiMenuItem> menu = {
        UiMenuItem::Action(1, I18n::Tr(I18n::S::MenuCopyAllInfo), MenuIcon::Copy,   L"Ctrl+C", !copyLine.empty()),
        UiMenuItem::Action(2, I18n::Tr(I18n::S::MenuOpenFileLoc), MenuIcon::Folder, L"",       hasFile)
    };
    const UINT cmd = UiContextMenu::Show(hInst_, hwnd_, d2dFactory_, dwriteFactory_, theme_, menu, screenX, screenY);
    if (cmd == 1 && !copyLine.empty()) {
        MwInternal::CopyTextToClipboard(hwnd_, copyLine.c_str());
    } else if (cmd == 2 && hasFile) {
        std::wstring param = L"/select,\"" + pathToOpen + L"\"";
        ShellExecuteW(hwnd_, L"open", L"explorer.exe", param.c_str(), nullptr, SW_SHOWNORMAL);
    }
}

LRESULT CALLBACK ProcessInspectorDialog::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    ProcessInspectorDialog* self = nullptr;
    if (msg == WM_NCCREATE) {
        const auto* cs = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        self = static_cast<ProcessInspectorDialog*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<ProcessInspectorDialog*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->HandleMessage(msg, wParam, lParam) : DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT ProcessInspectorDialog::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    auto toDip = [&](LPARAM lp, float& mx, float& my) {
        float sc = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
        mx = static_cast<float>(GET_X_LPARAM(lp)) / sc;
        my = static_cast<float>(GET_Y_LPARAM(lp)) / sc;
    };

    auto hitRow = [&](float my) -> int {
        if (my < rcTableBody_.top || my > rcTableBody_.bottom) return -1;
        int idx = static_cast<int>((my - rcTableBody_.top + scrollY_) / kRowH);
        return (idx >= 0 && static_cast<size_t>(idx) < filteredIndices_.size()) ? idx : -1;
    };

    auto copyCurrentSelection = [&]() {
        if (selectedRow_ < 0 || static_cast<size_t>(selectedRow_) >= filteredIndices_.size()) return;
        const size_t rawIdx = filteredIndices_[selectedRow_];
        std::wstring line;
        if (activeTab_ == InspectorTab::Modules && rawIdx < modules_.size()) {
            const auto& m = modules_[rawIdx];
            line = m.name + L"\t" + FormatHex64(m.baseAddress, 12) + L"\t" + FormatBytesMemory(m.sizeBytes) + L"\t" + m.fullPath;
        } else if (activeTab_ == InspectorTab::Threads && rawIdx < threads_.size()) {
            const auto& t = threads_[rawIdx];
            line = L"TID " + std::to_wstring(t.tid) + L"\t" + FormatPercent(t.cpuPercent, true) + L"\t" + t.stateText + L"\t" + t.startSymbol;
        } else if (activeTab_ == InspectorTab::Handles && rawIdx < handles_.size()) {
            const auto& h = handles_[rawIdx];
            line = FormatHex64(h.handleValue, 4) + L"\t" + h.typeName + L"\t" + h.objectName;
        } else if (activeTab_ == InspectorTab::Network && rawIdx < connections_.size()) {
            const auto& c = connections_[rawIdx];
            line = std::wstring(ProtoLabel(c.protocol)) + L"\t" + c.localEndpoint + L" -> " + c.remoteEndpoint;
        }
        if (!line.empty()) MwInternal::CopyTextToClipboard(hwnd_, line.c_str());
    };

    auto openCurrentLocation = [&]() {
        std::wstring path = iconPath_;
        if (selectedRow_ >= 0 && static_cast<size_t>(selectedRow_) < filteredIndices_.size()) {
            const size_t rawIdx = filteredIndices_[selectedRow_];
            if (activeTab_ == InspectorTab::Modules && rawIdx < modules_.size() && !modules_[rawIdx].fullPath.empty()) {
                path = modules_[rawIdx].fullPath;
            } else if (activeTab_ == InspectorTab::Handles && rawIdx < handles_.size() &&
                       handles_[rawIdx].typeName == L"File" && MwInternal::IsSafeExistingFilePath(handles_[rawIdx].objectName)) {
                path = handles_[rawIdx].objectName;
            }
        }
        if (MwInternal::IsSafeExistingFilePath(path)) {
            std::wstring param = L"/select,\"" + path + L"\"";
            ShellExecuteW(hwnd_, L"open", L"explorer.exe", param.c_str(), nullptr, SW_SHOWNORMAL);
        }
    };

    switch (msg) {
    case WM_ERASEBKGND:
        return 1;

    case WM_GETMINMAXINFO: {
        auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
        float sc = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
        mmi->ptMinTrackSize.x = static_cast<LONG>(640.0f * sc);
        mmi->ptMinTrackSize.y = static_cast<LONG>(420.0f * sc);
        return 0;
    }

    case WM_SIZE:
        if (wParam == SIZE_MINIMIZED) {
            DiscardDeviceResources();
            return 0;
        }
        if (hwndRt_) {
            D2D1_SIZE_U pxSize{};
            float dpiX = 96.0f, dpiY = 96.0f;
            MwInternal::ComputeBoundedRtSpec(hwnd_, pxSize, dpiX, dpiY);
            hwndRt_->Resize(pxSize);
            hwndRt_->SetDpi(dpiX, dpiY);
        }
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;

    case WM_DPICHANGED: {
        DiscardDeviceResources();
        const RECT* sug = reinterpret_cast<const RECT*>(lParam);
        if (sug) {
            SetWindowPos(hwnd_, nullptr, sug->left, sug->top, sug->right - sug->left, sug->bottom - sug->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
        }
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps{};
        BeginPaint(hwnd_, &ps);
        Render();
        EndPaint(hwnd_, &ps);
        return 0;
    }

    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT) {
            POINT pt{};
            GetCursorPos(&pt);
            ScreenToClient(hwnd_, &pt);
            float sc = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
            float mx = static_cast<float>(pt.x) / sc, my = static_cast<float>(pt.y) / sc;
            if (MwInternal::HitRect(rcFilterBox_, mx, my) && !MwInternal::HitRect(rcFilterClear_, mx, my)) {
                SetCursor(LoadCursorW(nullptr, IDC_IBEAM));
                return TRUE;
            }
            if (hoveredBtn_ != -1 || hoveredCol_ != -1) {
                SetCursor(LoadCursorW(nullptr, IDC_HAND));
                return TRUE;
            }
        }
        break;

    case WM_MOUSEWHEEL: {
        int delta = GET_WHEEL_DELTA_WPARAM(wParam);
        scrollY_ -= (static_cast<float>(delta) / 120.0f) * (kRowH * 3.0f);
        ClampScroll();
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    }

    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd_, 0 };
        TrackMouseEvent(&tme);
        float mx = 0.0f, my = 0.0f;
        toDip(lParam, mx, my);

        if (draggingScrollbar_) {
            float trackH = rcScrollTrack_.bottom - rcScrollTrack_.top;
            float thumbH = rcScrollThumb_.bottom - rcScrollThumb_.top;
            if (trackH > thumbH && maxScrollY_ > 0.0f) {
                scrollY_ = std::clamp(dragStartScrollY_ + ((my - dragStartMouseY_) / (trackH - thumbH)) * maxScrollY_,
                                      0.0f, maxScrollY_);
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }

        int nb = -1;
        for (int i = 0; i < 4; ++i) {
            if (MwInternal::HitRect(rcTabs_[i], mx, my)) { nb = i; break; }
        }
        if (nb == -1) {
            if (MwInternal::HitRect(rcBtnAutoRefresh_, mx, my)) nb = 4;
            else if (MwInternal::HitRect(rcBtnRefresh_, mx, my)) nb = 5;
            else if (MwInternal::HitRect(rcMemberSwitch_, mx, my)) nb = 6;
            else if (!filterText_.empty() && MwInternal::HitRect(rcFilterClear_, mx, my)) nb = 7;
            else if (MwInternal::HitRect(rcBtnOpenLoc_, mx, my)) nb = 8;
            else if (MwInternal::HitRect(rcBtnCopy_, mx, my)) nb = 9;
            else if (MwInternal::HitRect(rcBtnClose_, mx, my)) nb = 10;
        }

        int nc = -1;
        if (nb == -1 && MwInternal::HitRect(rcTableHeader_, mx, my)) {
            for (int c = 0; c < colCount_; ++c) {
                if (mx >= colEdges_[c] && mx < colEdges_[c + 1]) { nc = c; break; }
            }
        }
        int nr = (nb == -1 && nc == -1 && MwInternal::HitRect(rcTableBody_, mx, my)) ? hitRow(my) : -1;

        if (nb != hoveredBtn_ || nc != hoveredCol_ || nr != hoveredRow_) {
            hoveredBtn_ = nb;
            hoveredCol_ = nc;
            hoveredRow_ = nr;
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return 0;
    }

    case WM_MOUSELEAVE:
        if (hoveredBtn_ != -1 || hoveredCol_ != -1 || hoveredRow_ != -1) {
            hoveredBtn_ = -1;
            hoveredCol_ = -1;
            hoveredRow_ = -1;
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return 0;

    case WM_LBUTTONDOWN: {
        SetFocus(hwnd_);
        float mx = 0.0f, my = 0.0f;
        toDip(lParam, mx, my);

        if (!filterText_.empty() && MwInternal::HitRect(rcFilterClear_, mx, my)) {
            filterText_.clear();
            scrollY_ = 0.0f;
            RebuildFilteredRows();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        const bool wantFilterFocus = MwInternal::HitRect(rcFilterBox_, mx, my);
        if (filterFocused_ != wantFilterFocus) {
            filterFocused_ = wantFilterFocus;
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        if (wantFilterFocus) return 0;

        for (int i = 0; i < 4; ++i) {
            if (MwInternal::HitRect(rcTabs_[i], mx, my)) {
                InspectorTab nextTab = static_cast<InspectorTab>(i);
                if (activeTab_ != nextTab) {
                    activeTab_   = nextTab;
                    sortCol_     = (nextTab == InspectorTab::Threads) ? 1 : 0;
                    sortDesc_    = (nextTab == InspectorTab::Threads);
                    scrollY_     = 0.0f;
                    selectedRow_ = -1;
                    if ((nextTab == InspectorTab::Handles && handles_.empty()) ||
                        (nextTab == InspectorTab::Modules && modules_.empty()) ||
                        (nextTab == InspectorTab::Threads && threads_.empty()) ||
                        (nextTab == InspectorTab::Network && connections_.empty())) {
                        RefreshActiveTabData(nullptr, false);
                    } else {
                        RebuildFilteredRows();
                    }
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
                return 0;
            }
        }

        if (MwInternal::HitRect(rcBtnAutoRefresh_, mx, my)) {
            autoRefresh_ = !autoRefresh_;
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        if (MwInternal::HitRect(rcBtnRefresh_, mx, my)) {
            RefreshActiveTabData(nullptr, false);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        if (MwInternal::HitRect(rcMemberSwitch_, mx, my)) {
            float sc = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
            POINT pt{ static_cast<LONG>(rcMemberSwitch_.left * sc), static_cast<LONG>((rcMemberSwitch_.bottom + 4.0f) * sc) };
            ClientToScreen(hwnd_, &pt);
            ShowMemberSwitchMenu(pt.x, pt.y);
            return 0;
        }
        if (MwInternal::HitRect(rcBtnOpenLoc_, mx, my)) { openCurrentLocation(); return 0; }
        if (MwInternal::HitRect(rcBtnCopy_, mx, my))    { copyCurrentSelection(); return 0; }
        if (MwInternal::HitRect(rcBtnClose_, mx, my))   { Close(); return 0; }

        if (MwInternal::HitRect(rcScrollThumb_, mx, my)) {
            draggingScrollbar_ = true;
            dragStartMouseY_   = my;
            dragStartScrollY_  = scrollY_;
            SetCapture(hwnd_);
            return 0;
        }
        if (MwInternal::HitRect(rcScrollTrack_, mx, my) && maxScrollY_ > 0.0f) {
            float ratio = (my - rcScrollTrack_.top) / std::max(1.0f, rcScrollTrack_.bottom - rcScrollTrack_.top);
            scrollY_ = std::clamp(ratio * maxScrollY_, 0.0f, maxScrollY_);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        if (MwInternal::HitRect(rcTableHeader_, mx, my)) {
            for (int c = 0; c < colCount_; ++c) {
                if (mx >= colEdges_[c] && mx < colEdges_[c + 1]) {
                    if (sortCol_ == c) sortDesc_ = !sortDesc_;
                    else { sortCol_ = c; sortDesc_ = (activeTab_ == InspectorTab::Threads && (c == 1 || c == 2)); }
                    RebuildFilteredRows();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    break;
                }
            }
            return 0;
        }

        if (MwInternal::HitRect(rcTableBody_, mx, my)) {
            selectedRow_ = hitRow(my);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        return 0;
    }

    case WM_LBUTTONUP:
    case WM_CAPTURECHANGED:
        if (draggingScrollbar_) {
            draggingScrollbar_ = false;
            if (msg == WM_LBUTTONUP && GetCapture() == hwnd_) ReleaseCapture();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        break;

    case WM_LBUTTONDBLCLK: {
        float mx = 0.0f, my = 0.0f;
        toDip(lParam, mx, my);
        if (MwInternal::HitRect(rcTableBody_, mx, my)) {
            selectedRow_ = hitRow(my);
            if (selectedRow_ >= 0) {
                if (activeTab_ == InspectorTab::Modules || activeTab_ == InspectorTab::Handles) openCurrentLocation();
                else copyCurrentSelection();
            }
            return 0;
        }
        break;
    }

    case WM_RBUTTONUP: {
        float mx = 0.0f, my = 0.0f;
        toDip(lParam, mx, my);
        if (MwInternal::HitRect(rcTableBody_, mx, my)) {
            int r = hitRow(my);
            if (r >= 0) {
                selectedRow_ = r;
                InvalidateRect(hwnd_, nullptr, FALSE);
                POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
                ClientToScreen(hwnd_, &pt);
                ShowRowContextMenu(pt.x, pt.y, r);
            }
            return 0;
        }
        break;
    }

    case WM_KEYDOWN: {
        const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        if (ctrl && wParam == 'F') {
            filterFocused_ = true;
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        if (wParam == VK_F5) {
            RefreshActiveTabData(nullptr, false);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        if (filterFocused_) {
            if (wParam == VK_ESCAPE) {
                if (!filterText_.empty()) {
                    filterText_.clear();
                    scrollY_ = 0.0f;
                    RebuildFilteredRows();
                } else {
                    filterFocused_ = false;
                }
                InvalidateRect(hwnd_, nullptr, FALSE);
                return 0;
            }
            if (wParam == VK_BACK && !filterText_.empty()) {
                filterText_.pop_back();
                scrollY_ = 0.0f;
                RebuildFilteredRows();
                InvalidateRect(hwnd_, nullptr, FALSE);
                return 0;
            }
            return 0;
        }
        if (wParam == VK_ESCAPE) {
            Close();
            return 0;
        }
        if (ctrl && wParam == 'C') {
            copyCurrentSelection();
            return 0;
        }
        if ((wParam == VK_UP || wParam == VK_DOWN) && !filteredIndices_.empty()) {
            int n = static_cast<int>(filteredIndices_.size());
            if (selectedRow_ < 0) selectedRow_ = (wParam == VK_DOWN) ? 0 : (n - 1);
            else selectedRow_ = std::clamp(selectedRow_ + (wParam == VK_DOWN ? 1 : -1), 0, n - 1);
            float rowTop = static_cast<float>(selectedRow_) * kRowH;
            float viewH = std::max(0.0f, rcTableBody_.bottom - rcTableBody_.top);
            if (rowTop < scrollY_) scrollY_ = rowTop;
            else if (rowTop + kRowH > scrollY_ + viewH) scrollY_ = rowTop + kRowH - viewH;
            ClampScroll();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        break;
    }

    case WM_CHAR:
        if (filterFocused_) {
            wchar_t ch = static_cast<wchar_t>(wParam);
            if (ch >= 32 && ch != 127 && filterText_.size() < 96) {
                filterText_.push_back(ch);
                scrollY_ = 0.0f;
                RebuildFilteredRows();
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }
        break;

    case WM_CLOSE:
        Close();
        return 0;
    }

    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}
