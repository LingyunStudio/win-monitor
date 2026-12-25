#include "main_window_internal.h"
#include <cmath>
#include <cwchar>

using namespace MwInternal;

namespace {

enum RecHitId : int {
    REC_START_STOP        = 1,
    REC_PAUSE_RESUME      = 2,
    REC_CYCLE_DURATION    = 3,
    REC_CYCLE_INTERVAL    = 4,
    REC_TOGGLE_AUTOEXPORT = 5,
    REC_EXPORT_HTML       = 6,
    REC_EXPORT_PNG        = 7,
    REC_EXPORT_CSV        = 8,
    REC_OPEN_FOLDER       = 9,
    REC_HISTORY_MENU      = 10,
    REC_TOGGLE_PICKER     = 11,
    REC_IMPORT_PINNED     = 12,
    REC_CLEAR_TARGETS     = 13,
    REC_TARGET_CHIP       = 14,
    REC_TARGET_REMOVE     = 15,
    REC_VIEW_FOCUS        = 16,
    REC_TOGGLE_BASELINE   = 17,
    REC_FOURTH_METRIC     = 18,
    REC_BANNER_OPEN_HTML  = 19,
    REC_BANNER_OPEN_PNG   = 20,
    REC_BANNER_CLOSE      = 22,
    REC_PICKER_ROW        = 23,
    REC_STATS_ROW         = 24
};

D2D1_COLOR_F RecAccentContrast(const D2D1_COLOR_F& bg) noexcept {
    float lum = 0.299f * bg.r + 0.587f * bg.g + 0.114f * bg.b;
    return (lum > 0.58f) ? ColorHex(0x111317) : ColorHex(0xFFFFFF);
}

float NiceAxisCeil(float rawPeak, float floorMin, float hardCap = 0.0f) noexcept {
    float v = std::max(rawPeak * 1.16f, floorMin);
    if (hardCap > 0.0f && v > hardCap) v = hardCap;
    if (v <= 0.0f) return floorMin;
    float exp10 = std::pow(10.0f, std::floor(std::log10(v)));
    float frac = v / exp10;
    float nf = (frac <= 1.0f) ? 1.0f :
               (frac <= 1.5f) ? 1.5f :
               (frac <= 2.0f) ? 2.0f :
               (frac <= 2.5f) ? 2.5f :
               (frac <= 3.0f) ? 3.0f :
               (frac <= 4.0f) ? 4.0f :
               (frac <= 5.0f) ? 5.0f :
               (frac <= 6.0f) ? 6.0f :
               (frac <= 8.0f) ? 8.0f : 10.0f;
    float res = nf * exp10;
    if (hardCap > 0.0f && res > hardCap) res = hardCap;
    return res;
}

std::wstring FormatMemMb(float mb) {
    wchar_t buf[32]{};
    if (mb >= 1024.0f) {
        std::swprintf(buf, 32, L"%.2f GB", static_cast<double>(mb) / 1024.0);
    } else if (mb >= 100.0f) {
        std::swprintf(buf, 32, L"%.0f MB", static_cast<double>(mb));
    } else {
        std::swprintf(buf, 32, L"%.1f MB", static_cast<double>(mb));
    }
    return buf;
}

std::wstring FormatDiskKb(float kb) {
    wchar_t buf[32]{};
    if (kb < 0.5f) return L"0 KB/s";
    if (kb >= 1024.0f) {
        float mb = kb / 1024.0f;
        if (mb >= 100.0f) std::swprintf(buf, 32, L"%.0f MB/s", static_cast<double>(mb));
        else std::swprintf(buf, 32, L"%.1f MB/s", static_cast<double>(mb));
    } else {
        if (kb >= 100.0f) std::swprintf(buf, 32, L"%.0f KB/s", static_cast<double>(kb));
        else std::swprintf(buf, 32, L"%.1f KB/s", static_cast<double>(kb));
    }
    return buf;
}

const wchar_t* DurationPresetLabel(uint32_t sec) noexcept {
    switch (sec) {
    case 60:   return I18n::Tr(I18n::S::RecDuration1m);
    case 300:  return I18n::Tr(I18n::S::RecDuration5m);
    case 900:  return I18n::Tr(I18n::S::RecDuration15m);
    case 1800: return I18n::Tr(I18n::S::RecDuration30m);
    case 3600: return I18n::Tr(I18n::S::RecDuration60m);
    default:   return I18n::Tr(I18n::S::RecDurationManual);
    }
}

uint32_t NextDurationPreset(uint32_t sec) noexcept {
    switch (sec) {
    case 0:    return 60;
    case 60:   return 300;
    case 300:  return 900;
    case 900:  return 1800;
    case 1800: return 3600;
    default:   return 0;
    }
}

uint32_t NextIntervalPreset(uint32_t ms) noexcept {
    switch (ms) {
    case 500:  return 1000;
    case 1000: return 2000;
    case 2000: return 5000;
    default:   return 500;
    }
}

void AddSmoothMonotoneBezier(
    ID2D1GeometrySink* sink,
    const std::vector<D2D1_POINT_2F>& pts,
    float minY,
    float maxY) {
    const size_t n = pts.size();
    if (n < 2) return;
    if (n == 2) {
        sink->AddLine(pts[1]);
        return;
    }
    std::vector<float> d(n - 1, 0.0f);
    for (size_t i = 0; i + 1 < n; ++i) {
        float dx = pts[i + 1].x - pts[i].x;
        d[i] = (dx > 1e-4f) ? ((pts[i + 1].y - pts[i].y) / dx) : 0.0f;
    }
    std::vector<float> m(n, 0.0f);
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
            continue;
        }
        float c1y = std::clamp(pts[i].y + m[i] * dx / 3.0f, minY, maxY);
        float c2y = std::clamp(pts[i + 1].y - m[i + 1] * dx / 3.0f, minY, maxY);
        sink->AddBezier(D2D1::BezierSegment(
            D2D1::Point2F(pts[i].x + dx / 3.0f, c1y),
            D2D1::Point2F(pts[i + 1].x - dx / 3.0f, c2y),
            pts[i + 1]));
    }
}

} // namespace

void MainWindow::SyncRefreshTimer() {
    if (!hwnd_) return;
    KillTimer(hwnd_, kTimerRefresh);
    if (recorder_.IsRecording()) {
        uint32_t ms = recorder_.GetIntervalMs();
        if (settings_.refreshIntervalMs > 0 && settings_.refreshIntervalMs < ms) {
            ms = settings_.refreshIntervalMs;
        }
        SetTimer(hwnd_, kTimerRefresh, std::max<uint32_t>(250u, ms), nullptr);
    } else if (settings_.refreshIntervalMs > 0) {
        SetTimer(hwnd_, kTimerRefresh, settings_.refreshIntervalMs, nullptr);
    }
}

void MainWindow::AutoExportCompletedSession(RecordingSession& sess) {
    if (sess.samples.empty() || sess.targets.empty()) return;
    std::wstring dir = ResourceRecorder::GetDefaultReportsDirectory(true);
    std::wstring base = ResourceRecorder::BuildSessionBaseFilename(sess);
    std::wstring htmlPath = dir + L"\\" + base + L".html";
    std::wstring pngPath  = dir + L"\\" + base + L".png";

    if (ResourceRecorder::ExportHtmlReport(sess, htmlPath, theme_.isDark)) {
        sess.exportedHtmlPath = htmlPath;
    }
    if (d2dFactory_ && dwriteFactory_ &&
        ResourceRecorder::ExportPngChartReport(d2dFactory_.Get(), dwriteFactory_.Get(), theme_, sess, pngPath)) {
        sess.exportedPngPath = pngPath;
    }
    recBannerDismissed_ = false;
}

void MainWindow::StartRecordingFlow() {
    if (recorder_.IsActive()) return;

    // Ensure fresh process list so groups & icons are up to date
    if (grouper_.GetFullGroups().empty() || !collector_.HasPrevProcSample()) {
        RefreshTelemetry(true);
    }

    // Convenience: if user hasn't picked targets manually, import pinned apps or currently selected process row
    if (recorder_.GetDraftTargets().empty()) {
        if (grouper_.GetWatchedCount() > 0) {
            recorder_.ImportFromPinned(grouper_);
        } else if (!selectedGroupKey_.empty()) {
            if (const auto* g = grouper_.FindGroupByKey(selectedGroupKey_)) {
                recorder_.AddTarget(g->groupKey, g->displayName, g->iconExePath);
            }
        }
    }

    if (recorder_.GetDraftTargets().empty()) {
        recPickerOpen_ = true;
        recToastText_  = I18n::Tr(I18n::S::RecNeedTargetHint);
        recToastTick_  = GetTickCount64();
        if (hwnd_) {
            SetTimer(hwnd_, kTimerUiFeedback, 400, nullptr);
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return;
    }

    recorder_.SetIntervalMs(settings_.recordIntervalMs);
    recorder_.SetPlannedDurationSec(settings_.recordDurationSec);
    if (recorder_.StartRecording(grouper_, sysSnap_, collector_.GetCpuBrandString(), GetTickCount64())) {
        recPickerOpen_      = false;
        recBannerDismissed_ = true;
        recHoverSampleIdx_  = -1;
        recHoverChartKind_  = -1;
        recStatsScrollY_    = 0.0f;
        SyncRefreshTimer();
        SyncOverlayRecordingState();
        if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void MainWindow::SyncOverlayRecordingState() {
    std::unordered_set<std::wstring> recKeys;
    if (recorder_.IsActive()) {
        if (const auto* s = recorder_.GetViewedSession()) {
            recKeys.reserve(s->targets.size());
            for (const auto& t : s->targets) {
                recKeys.insert(t.groupKey);
            }
        }
    }
    overlay_.SetRecordingState(recorder_.IsRecording(), recorder_.IsPaused(), recKeys);
}

void MainWindow::ToggleRecordFromOverlay() {
    if (recorder_.IsActive()) {
        StopRecordingFlow(false);
        RestoreFromTray();
        CloseSettingsPage();
        SwitchTab(MainTab::Recorder);
        recPickerOpen_ = false;
        if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }

    // Starting directly from the floating overlay: prefer pinned apps shown on the overlay
    if (grouper_.GetWatchedCount() > 0) {
        if (grouper_.GetFullGroups().empty() || !collector_.HasPrevProcSample()) {
            RefreshTelemetry(true);
        }
        recorder_.ClearTargets();
        recorder_.ImportFromPinned(grouper_);
        StartRecordingFlow();
        return;
    }

    if (!recorder_.GetDraftTargets().empty()) {
        StartRecordingFlow();
        return;
    }

    // No pinned apps and no draft targets -> bring up main window's Recorder app picker
    RestoreFromTray();
    CloseSettingsPage();
    SwitchTab(MainTab::Recorder);
    recPickerOpen_ = true;
    recToastText_  = I18n::Tr(I18n::S::RecNeedTargetHint);
    recToastTick_  = GetTickCount64();
    if (hwnd_) {
        SetTimer(hwnd_, kTimerUiFeedback, 400, nullptr);
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void MainWindow::StopRecordingFlow(bool fromAutoComplete) {
    bool hadSamples = false;
    if (!fromAutoComplete) {
        hadSamples = recorder_.StopRecording(GetTickCount64());
    } else {
        hadSamples = (recorder_.GetViewedSession() != nullptr && !recorder_.GetViewedSession()->samples.empty());
    }
    SyncRefreshTimer();
    SyncOverlayRecordingState();

    if (hadSamples) {
        RecordingSession* sess = recorder_.GetViewedSession();
        if (sess && settings_.recordAutoExport) {
            AutoExportCompletedSession(*sess);
        }
        if (fromAutoComplete && sess && hwnd_ && (!IsWindowVisible(hwnd_) || IsIconic(hwnd_))) {
            ShowTrayRecordingCompletedBalloon(*sess);
        }
    }
    if (hwnd_ && IsWindowVisible(hwnd_)) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void MainWindow::ShowTrayRecordingCompletedBalloon(const RecordingSession& sess) {
    if (!hwnd_ || !trayAdded_) return;
    NOTIFYICONDATAW mod{};
    mod.cbSize      = sizeof(mod);
    mod.hWnd        = hwnd_;
    mod.uID         = nid_.uID;
    mod.uFlags      = NIF_INFO;
    mod.dwInfoFlags = NIIF_INFO;
    wcsncpy_s(mod.szInfoTitle, I18n::Tr(I18n::S::RecBalloonTitle), _TRUNCATE);
    std::wstring durStr = ResourceRecorder::FormatElapsedShort(sess.actualDurationSec);
    wchar_t body[256]{};
    std::swprintf(body, 256, I18n::Tr(I18n::S::RecBalloonBodyFmt), durStr.c_str());
    wcsncpy_s(mod.szInfo, body, _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &mod);
}

void MainWindow::ExportViewedSessionHtml(bool openAfter) {
    RecordingSession* sess = recorder_.GetViewedSession();
    if (!sess || sess->samples.empty()) return;

    std::wstring outPath = sess->exportedHtmlPath;
    if (outPath.empty() || GetFileAttributesW(outPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        std::wstring dir = ResourceRecorder::GetDefaultReportsDirectory(true);
        outPath = dir + L"\\" + ResourceRecorder::BuildSessionBaseFilename(*sess) + L".html";
    }
    if (ResourceRecorder::ExportHtmlReport(*sess, outPath, theme_.isDark)) {
        sess->exportedHtmlPath = outPath;
        recBannerDismissed_ = false;
        if (openAfter) {
            ShellExecuteW(hwnd_, L"open", outPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
        if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void MainWindow::ExportViewedSessionPng(bool promptSaveAs) {
    RecordingSession* sess = recorder_.GetViewedSession();
    if (!sess || sess->samples.empty() || !d2dFactory_ || !dwriteFactory_) return;

    std::wstring dir = ResourceRecorder::GetDefaultReportsDirectory(true);
    std::wstring outPath = dir + L"\\" + ResourceRecorder::BuildSessionBaseFilename(*sess) + L".png";
    if (promptSaveAs) {
        static constexpr wchar_t kPngFilter[] = L"PNG Image (*.png)\0*.png\0All Files (*.*)\0*.*\0";
        if (!PickSaveFileDialog(hwnd_, kPngFilter, L"png", dir, outPath)) {
            return;
        }
    }
    if (ResourceRecorder::ExportPngChartReport(d2dFactory_.Get(), dwriteFactory_.Get(), theme_, *sess, outPath)) {
        sess->exportedPngPath = outPath;
        recBannerDismissed_ = false;
        ShellExecuteW(hwnd_, L"open", outPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void MainWindow::ExportViewedSessionCsv() {
    RecordingSession* sess = recorder_.GetViewedSession();
    if (!sess || sess->samples.empty()) return;

    std::wstring dir = ResourceRecorder::GetDefaultReportsDirectory(true);
    std::wstring outPath = dir + L"\\" + ResourceRecorder::BuildSessionBaseFilename(*sess) + L".csv";
    static constexpr wchar_t kCsvFilter[] = L"CSV (UTF-8) (*.csv)\0*.csv\0All Files (*.*)\0*.*\0";
    if (!PickSaveFileDialog(hwnd_, kCsvFilter, L"csv", dir, outPath)) {
        return;
    }
    if (ResourceRecorder::ExportCsvReport(*sess, outPath)) {
        sess->exportedCsvPath = outPath;
        OpenFileLocationPath(outPath);
        if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void MainWindow::OpenReportsDirectory() {
    std::wstring dir = ResourceRecorder::GetDefaultReportsDirectory(true);
    ShellExecuteW(hwnd_, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void MainWindow::ShowRecorderHistoryMenu(float dipX, float dipY) {
    const auto& hist = recorder_.GetHistorySessions();
    if (hist.empty() || !hwnd_) return;

    std::vector<UiMenuItem> menu;
    menu.reserve(hist.size());

    const int curIdx = recorder_.GetSelectedHistoryIndex();
    for (int i = static_cast<int>(hist.size()) - 1; i >= 0; --i) {
        const auto& s = hist[static_cast<size_t>(i)];
        std::wstring names;
        for (size_t a = 0; a < std::min<size_t>(2, s.targets.size()); ++a) {
            if (a > 0) names += L", ";
            names += s.targets[a].displayName;
        }
        if (s.targets.size() > 2) {
            wchar_t more[16]{};
            std::swprintf(more, 16, L" +%zu", s.targets.size() - 2);
            names += more;
        }
        wchar_t item[256]{};
        std::swprintf(item, 256, L"%02u:%02u:%02u  (%s)  ·  %s",
                      s.startLocalTime.wHour, s.startLocalTime.wMinute, s.startLocalTime.wSecond,
                      ResourceRecorder::FormatElapsedShort(s.actualDurationSec).c_str(),
                      names.c_str());
        const bool isCurrent = (i == curIdx && !recorder_.IsActive());
        menu.push_back(UiMenuItem::Action(static_cast<UINT>(100 + i), item, MenuIcon::None, L"", true, isCurrent, false, isCurrent));
    }

    float scale = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
    POINT pt{ static_cast<LONG>(dipX * scale), static_cast<LONG>(dipY * scale) };
    ClientToScreen(hwnd_, &pt);
    UINT cmd = UiContextMenu::Show(hInst_, hwnd_, d2dFactory_.Get(), dwriteFactory_.Get(), theme_, menu, pt.x, pt.y);

    if (cmd >= 100 && static_cast<size_t>(cmd - 100) < hist.size()) {
        if (!recorder_.IsActive()) {
            recorder_.SelectHistorySession(static_cast<int>(cmd - 100));
            recPickerOpen_ = false;
            recBannerDismissed_ = false;
            recHoverSampleIdx_ = -1;
            recStatsScrollY_ = 0.0f;
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
    }
}

void MainWindow::QuickRecordGroup(
    const std::wstring& groupKey,
    const std::wstring& displayName,
    const std::wstring& iconExePath) {
    if (groupKey.empty()) return;
    CloseSettingsPage();
    SwitchTab(MainTab::Recorder);
    if (!recorder_.IsActive()) {
        recorder_.AddTarget(groupKey, displayName, iconExePath);
        StartRecordingFlow();
    } else {
        recPickerOpen_ = false;
    }
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::ToggleSelectedRowRecordTarget() {
    if (selectedRow_ < 0 || static_cast<size_t>(selectedRow_) >= flatRows_.size()) return;
    const auto& row = flatRows_[selectedRow_];
    const auto& groups = grouper_.GetFullGroups();
    if (row.groupIndex >= groups.size()) return;
    const auto& grp = groups[row.groupIndex];

    if (recorder_.HasTarget(grp.groupKey)) {
        CloseSettingsPage();
        SwitchTab(MainTab::Recorder);
        recPickerOpen_ = false;
    } else {
        recorder_.AddTarget(grp.groupKey, grp.displayName, grp.iconExePath);
        CloseSettingsPage();
        SwitchTab(MainTab::Recorder);
        if (!recorder_.IsActive() && !recorder_.GetViewedSession()) {
            recPickerOpen_ = true;
        }
    }
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::RenderRecorderView(float contentL, float W, float viewTop, float viewBottom) {
    recHits_.clear();
    recChartPlots_.clear();
    recPickerGroupKeys_.clear();
    recPickerBodyRect_ = D2D1::RectF(0, 0, 0, 0);
    recStatsBodyRect_  = D2D1::RectF(0, 0, 0, 0);
    recStatsCols_.hdrRect = D2D1::RectF(0, 0, 0, 0);

    const float padR = 12.0f;
    const bool isActive    = recorder_.IsActive();
    const bool isRecording = recorder_.IsRecording();
    const bool isPaused    = recorder_.IsPaused();
    const RecordingSession* sess = recorder_.GetViewedSession();
    const bool hasSamples  = (sess != nullptr && !sess->samples.empty());
    const bool showPicker  = !isActive && (recPickerOpen_ || !hasSamples);

    auto addHit = [&](int id, int val, const D2D1_RECT_F& rc) -> int {
        int idx = static_cast<int>(recHits_.size());
        recHits_.push_back({ id, val, rc });
        return idx;
    };

    auto drawPill = [&](int id, int val, const D2D1_RECT_F& rc, const wchar_t* label,
                        bool active = false, bool enabled = true, bool danger = false, bool primary = false, bool onSurface = true) {
        int hitIdx = enabled ? addHit(id, val, rc) : -1;
        bool hov = (enabled && hitIdx >= 0 && hitIdx == recHoveredHitIdx_);

        D2D1_COLOR_F bg = onSurface ? theme_.bgInput : theme_.bgSurface;
        D2D1_COLOR_F fg = enabled ? theme_.textSecondary : theme_.textMuted;

        if (!enabled) {
            bg = onSurface ? theme_.bgElevated : theme_.bgSurface;
            bg.a *= 0.65f;
            fg.a = 0.45f;
        } else if (danger) {
            bg = hov ? theme_.red : (primary ? theme_.red : theme_.redSoft);
            fg = (primary || hov) ? ColorHex(0xFFFFFF) : theme_.red;
        } else if (primary) {
            bg = theme_.accent;
            if (hov) bg.a = 0.88f;
            fg = RecAccentContrast(theme_.accent);
        } else if (active) {
            bg = theme_.accentSoft;
            fg = theme_.accent;
        } else if (hov) {
            bg = theme_.bgRowHover;
            fg = theme_.textPrimary;
        }

        brush_->SetColor(bg);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 6.5f, 6.5f), brush_.Get());

        if (fmtBadge_ && label && label[0] != L'\0') {
            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(fg);
            rt_->DrawTextW(label, static_cast<UINT32>(std::wcslen(label)), fmtBadge_.Get(), rc, brush_.Get());
        }
    };

    // ==================== 1. Top Control & Export Bar ====================
    const float ctrlH = 44.0f;
    D2D1_RECT_F rcCtrl = D2D1::RectF(contentL, viewTop, W - padR, viewTop + ctrlH);
    if (!theme_.isDark) {
        brush_->SetColor(ColorHex(0x000000, 0.032f));
        rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcCtrl.left + 0.5f, rcCtrl.top + 1.5f, rcCtrl.right - 0.5f, rcCtrl.bottom + 1.2f), 10.0f, 10.0f), brush_.Get());
    }
    brush_->SetColor(theme_.bgSurface);
    rt_->FillRoundedRectangle(D2D1::RoundedRect(rcCtrl, 10.0f, 10.0f), brush_.Get());
    brush_->SetColor(theme_.borderSubtle);
    rt_->DrawRoundedRectangle(D2D1::RoundedRect(
        D2D1::RectF(rcCtrl.left + 0.5f, rcCtrl.top + 0.5f, rcCtrl.right - 0.5f, rcCtrl.bottom - 0.5f), 10.0f, 10.0f), brush_.Get(), 1.0f);

    // Timed recording progress accent bar along bottom of Control Bar
    if (isActive && recorder_.GetPlannedDurationSec() > 0) {
        double el = recorder_.GetActiveElapsedSec(GetTickCount64());
        float ratio = static_cast<float>(std::clamp(el / static_cast<double>(recorder_.GetPlannedDurationSec()), 0.0, 1.0));
        float barW = (rcCtrl.right - rcCtrl.left - 16.0f) * ratio;
        if (barW > 2.0f) {
            brush_->SetColor(theme_.red);
            rt_->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(rcCtrl.left + 8.0f, rcCtrl.bottom - 2.6f, rcCtrl.left + 8.0f + barW, rcCtrl.bottom - 0.6f), 1.0f, 1.0f),
                brush_.Get());
        }
    }

    const float bY0 = rcCtrl.top + 8.0f;
    const float bY1 = rcCtrl.bottom - 8.0f;
    const float bMidY = (bY0 + bY1) * 0.5f;
    float lx = rcCtrl.left + 10.0f;

    // Primary Start / Stop Button
    {
        const wchar_t* btnLbl = I18n::Tr(isActive ? I18n::S::RecStopBtn : I18n::S::RecStartBtn);
        float tw = fmtNav_ ? MeasureTextWidthDip(btnLbl, fmtNav_.Get(), 140.0f) : 64.0f;
        float bw = std::max(88.0f, tw + 34.0f);
        D2D1_RECT_F rcBtn = D2D1::RectF(lx, bY0, lx + bw, bY1);
        int hitIdx = addHit(REC_START_STOP, 0, rcBtn);
        bool hov = (hitIdx == recHoveredHitIdx_);

        if (isActive) {
            D2D1_COLOR_F bg = theme_.red;
            if (hov) bg.a = 0.88f;
            brush_->SetColor(bg);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtn, 6.5f, 6.5f), brush_.Get());
            UiDraw::DrawIconStopSquare(rt_, brush_.Get(), rcBtn.left + 14.5f, bMidY, 4.2f, ColorHex(0xFFFFFF));
            if (fmtNav_) {
                fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(ColorHex(0xFFFFFF));
                rt_->DrawTextW(btnLbl, static_cast<UINT32>(std::wcslen(btnLbl)), fmtNav_.Get(),
                               D2D1::RectF(rcBtn.left + 26.0f, bY0, rcBtn.right - 6.0f, bY1), brush_.Get());
            }
        } else {
            D2D1_COLOR_F bg = theme_.redSoft;
            if (hov) bg.a = theme_.isDark ? 0.24f : 0.16f;
            D2D1_COLOR_F brd = theme_.red;
            brd.a = theme_.isDark ? (hov ? 0.56f : 0.38f) : (hov ? 0.45f : 0.28f);
            D2D1_COLOR_F fg = theme_.isDark ? theme_.textPrimary : theme_.red;
            brush_->SetColor(bg);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBtn, 6.5f, 6.5f), brush_.Get());
            brush_->SetColor(brd);
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(
                D2D1::RectF(rcBtn.left + 0.5f, rcBtn.top + 0.5f, rcBtn.right - 0.5f, rcBtn.bottom - 0.5f), 6.5f, 6.5f), brush_.Get(), 1.0f);
            UiDraw::DrawIconRecordDot(rt_, brush_.Get(), rcBtn.left + 14.5f, bMidY, 3.8f, theme_.red);
            if (fmtNav_) {
                fmtNav_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtNav_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(fg);
                rt_->DrawTextW(btnLbl, static_cast<UINT32>(std::wcslen(btnLbl)), fmtNav_.Get(),
                               D2D1::RectF(rcBtn.left + 26.0f, bY0, rcBtn.right - 6.0f, bY1), brush_.Get());
            }
        }
        lx = rcBtn.right + 7.0f;
    }

    if (isActive) {
        // Pause / Resume pill
        const wchar_t* pLbl = I18n::Tr(isPaused ? I18n::S::RecResumeBtn : I18n::S::RecPauseBtn);
        float pw = std::max(50.0f, (fmtBadge_ ? MeasureTextWidthDip(pLbl, fmtBadge_.Get(), 90.0f) : 34.0f) + 18.0f);
        D2D1_RECT_F rcP = D2D1::RectF(lx, bY0, lx + pw, bY1);
        drawPill(REC_PAUSE_RESUME, 0, rcP, pLbl, isPaused);
        lx = rcP.right + 10.0f;
    } else {
        // Duration preset pill
        const wchar_t* durLbl = DurationPresetLabel(settings_.recordDurationSec);
        float dw = std::max(58.0f, (fmtBadge_ ? MeasureTextWidthDip(durLbl, fmtBadge_.Get(), 90.0f) : 44.0f) + 16.0f);
        D2D1_RECT_F rcDur = D2D1::RectF(lx, bY0, lx + dw, bY1);
        drawPill(REC_CYCLE_DURATION, 0, rcDur, durLbl, settings_.recordDurationSec > 0);
        lx = rcDur.right + 6.0f;

        // Sampling interval pill
        wchar_t intBuf[16]{};
        if (settings_.recordIntervalMs == 500) wcscpy_s(intBuf, L"0.5s");
        else std::swprintf(intBuf, 16, L"%us", settings_.recordIntervalMs / 1000u);
        D2D1_RECT_F rcInt = D2D1::RectF(lx, bY0, lx + 44.0f, bY1);
        drawPill(REC_CYCLE_INTERVAL, 0, rcInt, intBuf, false);
        lx = rcInt.right + 6.0f;

        // Auto-save toggle pill
        const wchar_t* aeLbl = I18n::Tr(settings_.recordAutoExport ? I18n::S::RecAutoExportOn : I18n::S::RecAutoExportOff);
        float aew = std::max(84.0f, (fmtBadge_ ? MeasureTextWidthDip(aeLbl, fmtBadge_.Get(), 130.0f) : 72.0f) + 16.0f);
        D2D1_RECT_F rcAe = D2D1::RectF(lx, bY0, lx + aew, bY1);
        drawPill(REC_TOGGLE_AUTOEXPORT, 0, rcAe, aeLbl, settings_.recordAutoExport);
        lx = rcAe.right + 10.0f;
    }

    // History and saved reports belong to the page, independent of the active session.
    float pageRight = rcBtnOverlay_.left - 6;
    auto pageButton = [&](int id, const wchar_t* text) {
        const float w = std::ceil(MeasureTextWidthDip(text, fmtChildName_.Get(), 180)) + 22;
        const auto rc = D2D1::RectF(pageRight - w, rcBtnOverlay_.top, pageRight, rcBtnOverlay_.bottom);
        pageRight = rc.left - 6;
        const bool hot = addHit(id, 0, rc) == recHoveredHitIdx_;
        brush_->SetColor(hot ? theme_.bgRowHover : theme_.bgSurface);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 8, 8), brush_.Get());
        brush_->SetColor(theme_.borderSubtle);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(
            D2D1::RectF(rc.left + 0.5f, rc.top + 0.5f, rc.right - 0.5f, rc.bottom - 0.5f), 8, 8), brush_.Get(), 1.0f);
        fmtChildName_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        fmtChildName_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(hot ? theme_.textPrimary : theme_.textSecondary);
        rt_->DrawTextW(text, static_cast<UINT32>(std::wcslen(text)), fmtChildName_.Get(), rc, brush_.Get());
    };
    pageButton(REC_OPEN_FOLDER, I18n::Tr(I18n::S::RecBtnFolder));
    if (!isActive && !recorder_.GetHistorySessions().empty()) {
        wchar_t hBuf[32]{};
        std::swprintf(hBuf, 32, I18n::Tr(I18n::S::RecBtnHistoryFmt), recorder_.GetHistorySessions().size());
        pageButton(REC_HISTORY_MENU, hBuf);
    }

    float rx = rcCtrl.right - 10;
    if (hasSamples && !showPicker) {
        auto exportButton = [&](int id, I18n::S label) {
            const auto text = I18n::Tr(label);
            const float w = std::ceil(MeasureTextWidthDip(text, fmtBadge_.Get(), 120)) + 20;
            drawPill(id, 0, D2D1::RectF(rx - w, bY0, rx, bY1), text, false, true, false, false, false);
            rx -= w + 4;
        };
        exportButton(REC_EXPORT_CSV, I18n::S::RecBtnCsv);
        exportButton(REC_EXPORT_PNG, I18n::S::RecBtnPng);
        exportButton(REC_EXPORT_HTML, I18n::S::RecBtnHtml);
    }

    // Center status text (only if enough space between lx and rx)
    if (rx - lx >= 80.0f && fmtCardSub_) {
        wchar_t stBuf[128]{};
        D2D1_COLOR_F dotCol = theme_.textMuted;
        bool drawDot = false;
        if (isRecording) {
            double el = recorder_.GetActiveElapsedSec(GetTickCount64());
            std::wstring elStr = ResourceRecorder::FormatElapsedShort(el);
            size_t cnt = sess ? sess->samples.size() : 0;
            if (recorder_.GetPlannedDurationSec() > 0) {
                std::wstring plStr = ResourceRecorder::FormatElapsedShort(static_cast<double>(recorder_.GetPlannedDurationSec()));
                std::swprintf(stBuf, 128, I18n::Tr(I18n::S::RecStatusRecTimedFmt), elStr.c_str(), plStr.c_str(), cnt);
            } else {
                std::swprintf(stBuf, 128, I18n::Tr(I18n::S::RecStatusRecFmt), elStr.c_str(), cnt);
            }
            dotCol = theme_.red;
            drawDot = true;
        } else if (isPaused) {
            double el = recorder_.GetActiveElapsedSec(GetTickCount64());
            std::swprintf(stBuf, 128, I18n::Tr(I18n::S::RecStatusPausedFmt),
                          ResourceRecorder::FormatElapsedShort(el).c_str(),
                          sess ? sess->samples.size() : 0);
            dotCol = theme_.amber;
            drawDot = true;
        } else if (hasSamples && !showPicker) {
            std::swprintf(stBuf, 128, I18n::Tr(I18n::S::RecStatusDoneFmt),
                          ResourceRecorder::FormatElapsedShort(sess->actualDurationSec).c_str(),
                          sess->samples.size());
            dotCol = theme_.green;
            drawDot = true;
        } else if (!recorder_.GetDraftTargets().empty()) {
            std::swprintf(stBuf, 128, I18n::Tr(I18n::S::RecStatusIdleFmt), recorder_.GetDraftTargets().size());
        } else {
            wcsncpy_s(stBuf, I18n::Tr(I18n::S::RecStatusIdleEmpty), _TRUNCATE);
        }

        float textL = lx;
        if (drawDot) {
            brush_->SetColor(dotCol);
            rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(textL + 4.0f, bMidY), 3.6f, 3.6f), brush_.Get());
            textL += 12.0f;
        }
        fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(isRecording ? theme_.textPrimary : theme_.textSecondary);
        rt_->DrawTextW(stBuf, static_cast<UINT32>(std::wcslen(stBuf)), fmtCardSub_.Get(),
                       D2D1::RectF(textL, bY0, rx - 4.0f, bY1), brush_.Get());
    }

    float curY = rcCtrl.bottom + 8.0f;

    // ==================== 2. Target Software Chips + Chart View Switcher ====================
    const float stripH = 28.0f;
    float chipX = contentL;
    float rightLimit = W - padR;

    // Right side: View Switcher (2x2 | CPU | Mem | Disk | Details) + System Baseline toggle
    if (!showPicker && hasSamples) {
        const wchar_t* baseLbl = I18n::Tr(I18n::S::RecBaselineOn);
        float baseW = std::max(60.0f, (fmtBadge_ ? MeasureTextWidthDip(baseLbl, fmtBadge_.Get(), 90.0f) : 48.0f) + 14.0f);
        D2D1_RECT_F rcBase = D2D1::RectF(rightLimit - baseW, curY, rightLimit, curY + stripH);
        drawPill(REC_TOGGLE_BASELINE, 0, rcBase, baseLbl, settings_.recordShowSysBaseline, true, false, false, false);
        rightLimit = rcBase.left - 8.0f;

        const wchar_t* viewLbls[5] = {
            I18n::Tr(I18n::S::RecViewGrid),
            I18n::Tr(I18n::S::RecViewCpu),
            I18n::Tr(I18n::S::RecViewMem),
            I18n::Tr(I18n::S::RecViewDisk),
            I18n::Tr(I18n::S::RecViewExtra)
        };
        float tabWs[5]{};
        float segTotalW = 6.0f;
        for (int i = 0; i < 5; ++i) {
            tabWs[i] = std::max(38.0f, (fmtBadge_ ? MeasureTextWidthDip(viewLbls[i], fmtBadge_.Get(), 72.0f) : 34.0f) + 14.0f);
            segTotalW += tabWs[i];
        }
        D2D1_RECT_F rcSeg = D2D1::RectF(rightLimit - segTotalW, curY, rightLimit, curY + stripH);
        brush_->SetColor(theme_.bgInput);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcSeg, 6.0f, 6.0f), brush_.Get());

        float sx = rcSeg.left + 3.0f;
        for (int i = 0; i < 5; ++i) {
            D2D1_RECT_F rcT = D2D1::RectF(sx, curY + 2.5f, sx + tabWs[i], curY + stripH - 2.5f);
            int hIdx = addHit(REC_VIEW_FOCUS, i, rcT);
            bool active = (static_cast<int>(recChartFocus_) == i);
            bool hov = (hIdx == recHoveredHitIdx_);
            if (active) {
                brush_->SetColor(theme_.isDark ? theme_.bgElevated : theme_.bgSurface);
                rt_->FillRoundedRectangle(D2D1::RoundedRect(rcT, 4.5f, 4.5f), brush_.Get());
            } else if (hov) {
                brush_->SetColor(theme_.isDark ? ColorHex(0xFFFFFF, 0.05f) : ColorHex(0x000000, 0.04f));
                rt_->FillRoundedRectangle(D2D1::RoundedRect(rcT, 4.5f, 4.5f), brush_.Get());
            }
            if (fmtBadge_) {
                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(active ? theme_.textPrimary : theme_.textSecondary);
                rt_->DrawTextW(viewLbls[i], static_cast<UINT32>(std::wcslen(viewLbls[i])), fmtBadge_.Get(), rcT, brush_.Get());
            }
            sx += tabWs[i];
        }
        rightLimit = rcSeg.left - 10.0f;
    } else if (showPicker && !recorder_.GetDraftTargets().empty()) {
        const wchar_t* clrLbl = I18n::Tr(I18n::S::RecBtnClearTargets);
        float cw = std::max(58.0f, (fmtBadge_ ? MeasureTextWidthDip(clrLbl, fmtBadge_.Get(), 96.0f) : 48.0f) + 16.0f);
        D2D1_RECT_F rcClr = D2D1::RectF(rightLimit - cw, curY, rightLimit, curY + stripH);
        drawPill(REC_CLEAR_TARGETS, 0, rcClr, clrLbl, false, true, false, false, false);
        brush_->SetColor(theme_.borderSubtle);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(
            D2D1::RectF(rcClr.left + 0.5f, rcClr.top + 0.5f, rcClr.right - 0.5f, rcClr.bottom - 0.5f), 6.5f, 6.5f), brush_.Get(), 1.0f);
        rightLimit = rcClr.left - 8.0f;
    }

    // Left side: Pick Apps / Import Pinned pills + Target Chips
    if (!isActive) {
        const wchar_t* pkLbl = I18n::Tr(showPicker && hasSamples ? I18n::S::RecBtnDonePick : I18n::S::RecBtnAddApp);
        float pkw = std::max(72.0f, (fmtBadge_ ? MeasureTextWidthDip(pkLbl, fmtBadge_.Get(), 110.0f) : 64.0f) + 16.0f);
        D2D1_RECT_F rcPk = D2D1::RectF(chipX, curY, chipX + pkw, curY + stripH);
        drawPill(REC_TOGGLE_PICKER, 0, rcPk, pkLbl, showPicker, true, false, false, false);
        chipX = rcPk.right + 6.0f;

        if (grouper_.GetWatchedCount() > 0 && chipX + 100.0f < rightLimit) {
            wchar_t impBuf[48]{};
            std::swprintf(impBuf, 48, I18n::Tr(I18n::S::RecBtnImportPinnedFmt), grouper_.GetWatchedCount());
            float impW = std::max(78.0f, (fmtBadge_ ? MeasureTextWidthDip(impBuf, fmtBadge_.Get(), 120.0f) : 72.0f) + 16.0f);
            if (chipX + impW < rightLimit) {
                D2D1_RECT_F rcImp = D2D1::RectF(chipX, curY, chipX + impW, curY + stripH);
                drawPill(REC_IMPORT_PINNED, 0, rcImp, impBuf, false, true, false, false, false);
                chipX = rcImp.right + 6.0f;
            }
        }
    }

    // Render target chips (legend chips when viewing charts; removable chips when picking/idle)
    const auto& chipTargets = (!showPicker && sess) ? sess->targets : recorder_.GetDraftTargets();
    const bool removableChips = showPicker;
    size_t renderedChips = 0;
    for (size_t a = 0; a < chipTargets.size(); ++a) {
        const auto& t = chipTargets[a];
        float maxNameW = 128.0f;
        float tw = fmtBadge_ ? MeasureTextWidthDip(t.displayName, fmtBadge_.Get(), maxNameW) : 60.0f;
        tw = std::min(tw, maxNameW);
        float chipW = 24.0f + tw + (removableChips ? 22.0f : 10.0f);
        const bool hasMoreAfter = (a + 1 < chipTargets.size());
        const float reserveOverflow = hasMoreAfter ? 38.0f : 0.0f;
        if (chipX + chipW + reserveOverflow > rightLimit) break;

        D2D1_RECT_F rcChip = D2D1::RectF(chipX, curY, chipX + chipW, curY + stripH);
        const bool vis = removableChips ? true : t.visibleInChart;
        int hitIdx = addHit(REC_TARGET_CHIP, static_cast<int>(a), rcChip);
        bool hov = (hitIdx == recHoveredHitIdx_);

        D2D1_COLOR_F chipBg = hov ? theme_.bgRowHover : theme_.bgSurface;
        if (!vis) chipBg.a *= 0.55f;
        brush_->SetColor(chipBg);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcChip, 14.0f, 14.0f), brush_.Get());
        brush_->SetColor(theme_.borderSubtle);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(
            D2D1::RectF(rcChip.left + 0.5f, rcChip.top + 0.5f, rcChip.right - 0.5f, rcChip.bottom - 0.5f), 14.0f, 14.0f), brush_.Get(), 1.0f);

        D2D1_COLOR_F dotCol = ResourceRecorder::SeriesColorD2D(a, theme_.isDark, vis ? 1.0f : 0.35f);
        brush_->SetColor(dotCol);
        rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rcChip.left + 11.0f, curY + stripH * 0.5f), 4.0f, 4.0f), brush_.Get());

        if (fmtBadge_) {
            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            D2D1_COLOR_F fg = theme_.textPrimary;
            if (!vis) fg.a = 0.42f;
            brush_->SetColor(fg);
            float txtR = removableChips ? (rcChip.right - 20.0f) : (rcChip.right - 8.0f);
            rt_->DrawTextW(t.displayName.c_str(), static_cast<UINT32>(t.displayName.size()), fmtBadge_.Get(),
                           D2D1::RectF(rcChip.left + 20.0f, curY, txtR, curY + stripH), brush_.Get());
        }

        if (removableChips) {
            D2D1_RECT_F rcX = D2D1::RectF(rcChip.right - 20.0f, curY + 4.0f, rcChip.right - 4.0f, curY + stripH - 4.0f);
            int xHit = addHit(REC_TARGET_REMOVE, static_cast<int>(a), rcX);
            UiDraw::DrawIconClose(rt_, brush_.Get(), roundStroke_.Get(),
                                  (rcX.left + rcX.right) * 0.5f, curY + stripH * 0.5f, 3.2f,
                                  (xHit == recHoveredHitIdx_) ? theme_.red : theme_.textMuted);
        }
        chipX = rcChip.right + 6.0f;
        ++renderedChips;
    }
    if (renderedChips < chipTargets.size() && chipX + 32.0f <= rightLimit && fmtBadge_) {
        wchar_t moreBuf[16]{};
        std::swprintf(moreBuf, 16, L"+%zu", chipTargets.size() - renderedChips);
        float mw = std::max(30.0f, MeasureTextWidthDip(moreBuf, fmtBadge_.Get(), 48.0f) + 14.0f);
        D2D1_RECT_F rcMore = D2D1::RectF(chipX, curY, std::min(rightLimit, chipX + mw), curY + stripH);
        brush_->SetColor(theme_.bgSurface);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcMore, 14.0f, 14.0f), brush_.Get());
        brush_->SetColor(theme_.borderSubtle);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(
            D2D1::RectF(rcMore.left + 0.5f, rcMore.top + 0.5f, rcMore.right - 0.5f, rcMore.bottom - 0.5f), 14.0f, 14.0f), brush_.Get(), 1.0f);
        fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(theme_.textSecondary);
        rt_->DrawTextW(moreBuf, static_cast<UINT32>(std::wcslen(moreBuf)), fmtBadge_.Get(), rcMore, brush_.Get());
    }

    curY += stripH + 8.0f;

    // ==================== 2.5 Optional Toast or Auto-Export Banner ====================
    const ULONGLONG nowTick = GetTickCount64();
    const bool showToast = (!recToastText_.empty() && recToastTick_ != 0 && (nowTick - recToastTick_) < 3200);
    const bool showExportBanner = (!showToast && !isActive && !showPicker && !recBannerDismissed_ &&
                                   sess != nullptr && !sess->exportedHtmlPath.empty());
    if (showToast) {
        const float banH = 28.0f;
        D2D1_RECT_F rcBan = D2D1::RectF(contentL, curY, W - padR, curY + banH);
        brush_->SetColor(theme_.amberSoft);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBan, 7.0f, 7.0f), brush_.Get());
        if (fmtBadge_) {
            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.amber);
            rt_->DrawTextW(recToastText_.c_str(), static_cast<UINT32>(recToastText_.size()), fmtBadge_.Get(),
                           D2D1::RectF(rcBan.left + 12.0f, rcBan.top, rcBan.right - 12.0f, rcBan.bottom), brush_.Get());
        }
        curY += banH + 8.0f;
    } else if (showExportBanner) {
        const float banH = 30.0f;
        D2D1_RECT_F rcBan = D2D1::RectF(contentL, curY, W - padR, curY + banH);
        brush_->SetColor(theme_.greenSoft);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcBan, 7.0f, 7.0f), brush_.Get());

        float bx = rcBan.right - 6.0f;
        D2D1_RECT_F rcClose = D2D1::RectF(bx - 22.0f, rcBan.top + 4.0f, bx, rcBan.bottom - 4.0f);
        int cHit = addHit(REC_BANNER_CLOSE, 0, rcClose);
        UiDraw::DrawIconClose(rt_, brush_.Get(), roundStroke_.Get(),
                              (rcClose.left + rcClose.right) * 0.5f, (rcBan.top + rcBan.bottom) * 0.5f, 3.4f,
                              cHit == recHoveredHitIdx_ ? theme_.textPrimary : theme_.green);
        bx = rcClose.left - 6.0f;

        auto drawBanBtn = [&](int id, const wchar_t* lbl) {
            float w = std::max(58.0f, (fmtBadge_ ? MeasureTextWidthDip(lbl, fmtBadge_.Get(), 110.0f) : 52.0f) + 14.0f);
            D2D1_RECT_F rc = D2D1::RectF(bx - w, rcBan.top + 4.0f, bx, rcBan.bottom - 4.0f);
            int hIdx = addHit(id, 0, rc);
            bool hov = (hIdx == recHoveredHitIdx_);
            brush_->SetColor(hov ? theme_.green : theme_.bgSurface);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rc, 5.5f, 5.5f), brush_.Get());
            if (fmtBadge_) {
                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(hov ? ColorHex(0xFFFFFF) : theme_.green);
                rt_->DrawTextW(lbl, static_cast<UINT32>(std::wcslen(lbl)), fmtBadge_.Get(), rc, brush_.Get());
            }
            bx = rc.left - 6.0f;
        };

        if (!sess->exportedPngPath.empty()) {
            drawBanBtn(REC_BANNER_OPEN_PNG, I18n::Tr(I18n::S::RecBannerOpenPng));
        }
        drawBanBtn(REC_BANNER_OPEN_HTML, I18n::Tr(I18n::S::RecBannerOpenHtml));

        UiDraw::DrawIconCheck(rt_, brush_.Get(), roundStroke_.Get(), rcBan.left + 15.0f, (rcBan.top + rcBan.bottom) * 0.5f, 5.5f, theme_.green);
        if (fmtBadge_) {
            std::wstring fname = ExtractFileName(sess->exportedHtmlPath);
            wchar_t msg[256]{};
            std::swprintf(msg, 256, I18n::Tr(I18n::S::RecBannerSavedFmt), fname.c_str());
            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.green);
            rt_->DrawTextW(msg, static_cast<UINT32>(std::wcslen(msg)), fmtBadge_.Get(),
                           D2D1::RectF(rcBan.left + 26.0f, rcBan.top, std::max(rcBan.left + 80.0f, bx - 4.0f), rcBan.bottom), brush_.Get());
        }
        curY += banH + 8.0f;
    }

    // ==================== 3A. Running Software Multi-Select Picker ====================
    if (showPicker) {
        const float hdrH = 34.0f;
        const float footH = 26.0f;
        D2D1_RECT_F rcContainer = D2D1::RectF(contentL, curY, W - padR, viewBottom);
        DrawTableCardShell(rcContainer, hdrH, true);

        recPickerBodyRect_ = D2D1::RectF(rcContainer.left, rcContainer.top + hdrH, rcContainer.right - 10.0f, rcContainer.bottom - footH);

        // Aligned numeric column headers inside picker bar
        {
            const float hdrIoR  = recPickerBodyRect_.right - 16.0f;
            const float hdrMemR = hdrIoR - 92.0f;
            const float hdrCpuR = hdrMemR - 108.0f;
            const float hdrCpuL = hdrCpuR - 72.0f;
            const wchar_t* pkTitle = I18n::Tr(I18n::S::RecPickerTitle);
            if (fmtColHeader_) {
                fmtColHeader_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtColHeader_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textPrimary);
                const bool showNumHdrs = (hdrCpuL - 12.0f >= rcContainer.left + 160.0f);
                const float maxTitleR = showNumHdrs ? (hdrCpuL - 10.0f) : (rcContainer.right - 14.0f);
                rt_->DrawTextW(pkTitle, static_cast<UINT32>(std::wcslen(pkTitle)), fmtColHeader_.Get(),
                               D2D1::RectF(rcContainer.left + 14.0f, rcContainer.top, std::max(rcContainer.left + 120.0f, maxTitleR), rcContainer.top + hdrH), brush_.Get());

                if (showNumHdrs) {
                    fmtColHeader_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                    brush_->SetColor(theme_.textMuted);
                    rt_->DrawTextW(L"CPU", 3, fmtColHeader_.Get(),
                                   D2D1::RectF(hdrCpuL, rcContainer.top, hdrCpuR, rcContainer.top + hdrH), brush_.Get());
                    const wchar_t* memH = I18n::Tr(I18n::S::ColPrivWs);
                    rt_->DrawTextW(memH, static_cast<UINT32>(std::wcslen(memH)), fmtColHeader_.Get(),
                                   D2D1::RectF(hdrMemR - 98.0f, rcContainer.top, hdrMemR, rcContainer.top + hdrH), brush_.Get());
                    const wchar_t* ioH = I18n::Tr(I18n::S::ColDiskIo);
                    rt_->DrawTextW(ioH, static_cast<UINT32>(std::wcslen(ioH)), fmtColHeader_.Get(),
                                   D2D1::RectF(hdrIoR - 86.0f, rcContainer.top, hdrIoR, rcContainer.top + hdrH), brush_.Get());
                }
            }
        }

        // Build sorted candidate list (filtered by top search box if non-empty!)
        std::vector<FlatTableRow> candRows;
        grouper_.BuildPresentationRows(searchText_, false, SortColumn::Memory, true, candRows, false);
        const auto& groups = grouper_.GetFullGroups();
        std::vector<size_t> candGroupIndices;
        candGroupIndices.reserve(candRows.size());
        for (const auto& r : candRows) {
            if (r.isGroupHeader && r.groupIndex < groups.size()) {
                candGroupIndices.push_back(r.groupIndex);
            }
        }

        const float rowH = 34.0f;
        const float viewH = std::max(1.0f, recPickerBodyRect_.bottom - recPickerBodyRect_.top);
        recPickerMaxScrollY_ = std::max(0.0f, static_cast<float>(candGroupIndices.size()) * rowH - viewH);
        recPickerScrollY_ = std::clamp(recPickerScrollY_, 0.0f, recPickerMaxScrollY_);

        rt_->PushAxisAlignedClip(recPickerBodyRect_, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        float y = recPickerBodyRect_.top - recPickerScrollY_;
        for (size_t i = 0; i < candGroupIndices.size(); ++i) {
            float ny = y + rowH;
            if (ny < recPickerBodyRect_.top) { y = ny; continue; }
            if (y > recPickerBodyRect_.bottom) break;

            const auto& grp = groups[candGroupIndices[i]];
            const bool checked = recorder_.HasTarget(grp.groupKey);
            D2D1_RECT_F rcRow = D2D1::RectF(recPickerBodyRect_.left + 6.0f, y + 1.0f, recPickerBodyRect_.right - 4.0f, ny - 1.0f);

            int keyIdx = static_cast<int>(recPickerGroupKeys_.size());
            recPickerGroupKeys_.push_back(grp.groupKey);
            D2D1_RECT_F hitRc = IntersectRectF(rcRow, recPickerBodyRect_);
            int hIdx = addHit(REC_PICKER_ROW, keyIdx, hitRc);
            bool hov = (hIdx == recHoveredHitIdx_);

            if (checked) {
                brush_->SetColor(theme_.accentSoft);
                rt_->FillRoundedRectangle(D2D1::RoundedRect(rcRow, 6.0f, 6.0f), brush_.Get());
            } else if (hov) {
                brush_->SetColor(theme_.bgRowHover);
                rt_->FillRoundedRectangle(D2D1::RoundedRect(rcRow, 6.0f, 6.0f), brush_.Get());
            } else if (i > 0) {
                brush_->SetColor(theme_.borderSubtle);
                rt_->DrawLine(D2D1::Point2F(recPickerBodyRect_.left + 44.0f, y), D2D1::Point2F(recPickerBodyRect_.right - 8.0f, y), brush_.Get(), 1.0f);
            }

            float midY = (y + ny) * 0.5f;
            // Checkbox
            D2D1_RECT_F rcChk = D2D1::RectF(rcRow.left + 10.0f, midY - 7.5f, rcRow.left + 25.0f, midY + 7.5f);
            if (checked) {
                brush_->SetColor(theme_.accent);
                rt_->FillRoundedRectangle(D2D1::RoundedRect(rcChk, 4.0f, 4.0f), brush_.Get());
                UiDraw::DrawIconCheck(rt_, brush_.Get(), roundStroke_.Get(),
                                      (rcChk.left + rcChk.right) * 0.5f, midY, 4.5f, RecAccentContrast(theme_.accent));
            } else {
                brush_->SetColor(theme_.bgInput);
                rt_->FillRoundedRectangle(D2D1::RoundedRect(rcChk, 4.0f, 4.0f), brush_.Get());
                brush_->SetColor(theme_.borderStrong);
                rt_->DrawRoundedRectangle(D2D1::RoundedRect(
                    D2D1::RectF(rcChk.left + 0.5f, rcChk.top + 0.5f, rcChk.right - 0.5f, rcChk.bottom - 0.5f), 4.0f, 4.0f), brush_.Get(), 1.0f);
            }

            // Icon
            D2D1_RECT_F rcIc = D2D1::RectF(rcChk.right + 10.0f, midY - 9.0f, rcChk.right + 28.0f, midY + 9.0f);
            ID2D1Bitmap* bmp = iconCache_.GetOrLoadIcon(rt_, grp.iconExePath, 24);
            if (bmp) {
                rt_->DrawBitmap(bmp, rcIc, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            } else {
                UiDraw::DrawFallbackProcessIcon(rt_, brush_.Get(), fmtBadge_.Get(), rcIc, grp.displayName, grp.isBlacklistedHost, theme_);
            }

            // Live metrics right aligned
            float ioR  = rcRow.right - 12.0f;
            float memR = ioR - 92.0f;
            float cpuR = memR - 108.0f;
            float nameR = cpuR - 86.0f;

            if (fmtGroupName_) {
                fmtGroupName_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtGroupName_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textPrimary);
                rt_->DrawTextW(grp.displayName.c_str(), static_cast<UINT32>(grp.displayName.size()), fmtGroupName_.Get(),
                               D2D1::RectF(rcIc.right + 9.0f, y, std::max(rcIc.right + 60.0f, nameR), ny), brush_.Get());
            }
            if (fmtMetric_) {
                fmtMetric_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                fmtMetric_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

                std::wstring cpuStr = FormatPercent(grp.totalCpuPercent, settings_.showDecimals);
                brush_->SetColor(grp.totalCpuPercent >= 10.0 ? theme_.amber : (grp.totalCpuPercent >= 0.1 ? theme_.textPrimary : theme_.textMuted));
                rt_->DrawTextW(cpuStr.c_str(), static_cast<UINT32>(cpuStr.size()), fmtMetric_.Get(),
                               D2D1::RectF(cpuR - 72.0f, y, cpuR, ny), brush_.Get());

                std::wstring memStr = FormatBytesMemory(grp.totalPrivateWorkingSet);
                brush_->SetColor(theme_.textPrimary);
                rt_->DrawTextW(memStr.c_str(), static_cast<UINT32>(memStr.size()), fmtMetric_.Get(),
                               D2D1::RectF(memR - 98.0f, y, memR, ny), brush_.Get());

                std::wstring ioStr = FormatBytesRate(grp.totalIoBytesPerSec);
                brush_->SetColor(grp.totalIoBytesPerSec >= 1024.0 ? theme_.green : theme_.textMuted);
                rt_->DrawTextW(ioStr.c_str(), static_cast<UINT32>(ioStr.size()), fmtMetric_.Get(),
                               D2D1::RectF(ioR - 86.0f, y, ioR, ny), brush_.Get());
            }
            y = ny;
        }
        rt_->PopAxisAlignedClip();

        // Picker scrollbar
        if (recPickerMaxScrollY_ > 1.0f) {
            float trTop = recPickerBodyRect_.top + 4.0f;
            float trBot = recPickerBodyRect_.bottom - 4.0f;
            float trH   = std::max(20.0f, trBot - trTop);
            float thH   = std::clamp((viewH / (viewH + recPickerMaxScrollY_)) * trH, 26.0f, trH);
            float thY   = trTop + (recPickerScrollY_ / recPickerMaxScrollY_) * (trH - thH);
            brush_->SetColor(theme_.borderStrong);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcContainer.right - 7.5f, thY, rcContainer.right - 3.0f, thY + thH), 2.5f, 2.5f), brush_.Get());
        }

        // Bottom hint strip
        brush_->SetColor(theme_.borderSubtle);
        rt_->DrawLine(D2D1::Point2F(rcContainer.left, rcContainer.bottom - footH),
                      D2D1::Point2F(rcContainer.right, rcContainer.bottom - footH), brush_.Get(), 1.0f);
        if (fmtCardSub_) {
            const wchar_t* hint = I18n::Tr(I18n::S::RecPickerHint);
            fmtCardSub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtCardSub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textMuted);
            rt_->DrawTextW(hint, static_cast<UINT32>(std::wcslen(hint)), fmtCardSub_.Get(),
                           D2D1::RectF(rcContainer.left + 14.0f, rcContainer.bottom - footH, rcContainer.right - 14.0f, rcContainer.bottom), brush_.Get());
        }
        return;
    }

    // ==================== 3B. Multi-Series Charts + Summary Statistics Table ====================
    if (!sess || sess->samples.empty()) return;

    const float availH = std::max(160.0f, viewBottom - curY);
    const size_t nApps = sess->targets.size();
    const float statsHdrH = 28.0f;
    const float statsRowH = 27.0f;
    const float idealStatsH = statsHdrH + static_cast<float>(std::min<size_t>(std::max<size_t>(1, nApps), 4)) * statsRowH + 4.0f;
    const float statsH = std::min(idealStatsH, availH * 0.32f);
    const float chartsGap = 10.0f;
    const float chartsBottom = std::max(curY + 120.0f, viewBottom - statsH - chartsGap);

    // Dashed grid stroke for crisp lightweight chart guides
    ComPtr<ID2D1StrokeStyle> dashStroke;
    if (d2dFactory_) {
        float dashes[2] = { 3.0f, 3.0f };
        D2D1_STROKE_STYLE_PROPERTIES dp = D2D1::StrokeStyleProperties(
            D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT,
            D2D1_LINE_JOIN_MITER, 2.0f, D2D1_DASH_STYLE_CUSTOM, 0.0f);
        d2dFactory_->CreateStrokeStyle(dp, dashes, 2, dashStroke.GetAddressOf());
    }

    // Helper to draw a studio-grade multi-series smooth chart card
    auto drawSeriesCard = [&](int chartKind, const D2D1_RECT_F& rcCard, const wchar_t* title,
                              const D2D1_COLOR_F& chartAccent,
                              auto getVal, auto fmtVal, float floorMin, float hardCap,
                              const float* (*getSysVal)(const RecordTickSample&, float&) = nullptr) {
        if (!theme_.isDark) {
            brush_->SetColor(ColorHex(0x0F172A, 0.036f));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcCard.left + 0.5f, rcCard.top + 2.0f, rcCard.right - 0.5f, rcCard.bottom + 2.0f), 9.0f, 9.0f), brush_.Get());
        }
        brush_->SetColor(theme_.bgSurface);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcCard, 9.0f, 9.0f), brush_.Get());
        brush_->SetColor(theme_.borderSubtle);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(
            D2D1::RectF(rcCard.left + 0.5f, rcCard.top + 0.5f, rcCard.right - 0.5f, rcCard.bottom - 0.5f), 9.0f, 9.0f), brush_.Get(), 1.0f);

        float rawPeak = 0.0f;
        size_t peakAppIdx = 0;
        size_t peakSampleK = 0;
        bool hasPeak = false;
        float sysPeak = 0.0f;
        size_t visApps = 0;
        for (size_t a = 0; a < nApps; ++a) {
            if (!sess->targets[a].visibleInChart) continue;
            ++visApps;
            for (size_t k = 0; k < sess->samples.size(); ++k) {
                const auto& tk = sess->samples[k];
                if (a < tk.apps.size()) {
                    float v = getVal(tk.apps[a]);
                    if (!hasPeak || v > rawPeak) {
                        rawPeak = v;
                        peakAppIdx = a;
                        peakSampleK = k;
                        hasPeak = true;
                    }
                }
            }
        }
        if (settings_.recordShowSysBaseline && getSysVal) {
            float tmp = 0.0f;
            for (const auto& tk : sess->samples) {
                if (getSysVal(tk, tmp) && tmp > sysPeak) sysPeak = tmp;
            }
        }
        const float yMax = NiceAxisCeil(std::max(rawPeak, sysPeak), floorMin, hardCap);

        // Card header with colored vertical accent bar
        brush_->SetColor(chartAccent);
        rt_->FillRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(rcCard.left + 12.0f, rcCard.top + 10.5f, rcCard.left + 15.2f, rcCard.top + 22.5f), 1.6f, 1.6f),
            brush_.Get());

        float hdrRight = rcCard.right - 12.0f;
        if (chartKind == 3) {
            // Inline 4th metric switcher pills: Commit | Threads | Handles | Procs
            const wchar_t* mLbls[4] = {
                I18n::Tr(I18n::S::RecSubCommit),
                I18n::Tr(I18n::S::RecSubThreads),
                I18n::Tr(I18n::S::RecSubHandles),
                I18n::Tr(I18n::S::RecSubProcs)
            };
            for (int m = 3; m >= 0; --m) {
                float mw = std::max(34.0f, (fmtBadge_ ? MeasureTextWidthDip(mLbls[m], fmtBadge_.Get(), 64.0f) : 32.0f) + 10.0f);
                D2D1_RECT_F rcM = D2D1::RectF(hdrRight - mw, rcCard.top + 6.5f, hdrRight, rcCard.top + 25.5f);
                int hIdx = addHit(REC_FOURTH_METRIC, m, rcM);
                bool active = (static_cast<int>(recFourthMetric_) == m);
                bool hov = (hIdx == recHoveredHitIdx_);
                if (active || hov) {
                    brush_->SetColor(active ? theme_.accentSoft : theme_.bgRowHover);
                    rt_->FillRoundedRectangle(D2D1::RoundedRect(rcM, 4.5f, 4.5f), brush_.Get());
                }
                if (fmtBadge_) {
                    fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                    fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                    brush_->SetColor(active ? theme_.accent : theme_.textMuted);
                    rt_->DrawTextW(mLbls[m], static_cast<UINT32>(std::wcslen(mLbls[m])), fmtBadge_.Get(), rcM, brush_.Get());
                }
                hdrRight = rcM.left - 3.0f;
            }
        } else if (fmtBadge_) {
            wchar_t pkBuf[64]{};
            std::wstring pkStr = fmtVal(rawPeak);
            std::swprintf(pkBuf, 64, I18n::Tr(I18n::S::RecPeakFmt), pkStr.c_str());
            float pkW = std::clamp(MeasureTextWidthDip(pkBuf, fmtBadge_.Get(), 132.0f) + 16.0f, 58.0f, 138.0f);
            D2D1_RECT_F rcPk = D2D1::RectF(hdrRight - pkW, rcCard.top + 7.0f, hdrRight, rcCard.top + 25.0f);
            D2D1_COLOR_F pkBg = chartAccent;
            pkBg.a = theme_.isDark ? 0.16f : 0.10f;
            brush_->SetColor(pkBg);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcPk, 9.0f, 9.0f), brush_.Get());
            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(chartAccent);
            rt_->DrawTextW(pkBuf, static_cast<UINT32>(std::wcslen(pkBuf)), fmtBadge_.Get(), rcPk, brush_.Get());
            hdrRight = rcPk.left - 6.0f;
        }

        if (fmtGroupName_) {
            fmtGroupName_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtGroupName_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textPrimary);
            rt_->DrawTextW(title, static_cast<UINT32>(std::wcslen(title)), fmtGroupName_.Get(),
                           D2D1::RectF(rcCard.left + 21.0f, rcCard.top + 5.5f, std::max(rcCard.left + 84.0f, hdrRight), rcCard.top + 27.5f), brush_.Get());
        }

        D2D1_RECT_F rcPlot = D2D1::RectF(rcCard.left + 64.0f, rcCard.top + 32.0f, rcCard.right - 12.0f, rcCard.bottom - 22.0f);
        recChartPlots_.push_back({ chartKind, rcPlot, rcCard });

        // Soft ambient plot well without heavy boxy perimeter stroke
        D2D1_COLOR_F plotBg = theme_.isDark ? ColorHex(0xFFFFFF, 0.024f) : ColorHex(0x0F172A, 0.018f);
        brush_->SetColor(plotBg);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(rcPlot, 5.0f, 5.0f), brush_.Get());

        const float pw = std::max(1.0f, rcPlot.right - rcPlot.left);
        const float ph = std::max(1.0f, rcPlot.bottom - rcPlot.top);
        const int yGridN = (recChartFocus_ == RecorderChartFocus::Grid2x2) ? 3 : 4;

        // Horizontal dashed gridlines + crisp baseline + Y-axis labels
        for (int g = 0; g <= yGridN; ++g) {
            float ratio = static_cast<float>(g) / static_cast<float>(yGridN);
            float gy = rcPlot.bottom - ratio * ph;
            if (g == 0) {
                brush_->SetColor(theme_.borderStrong);
                rt_->DrawLine(D2D1::Point2F(rcPlot.left, gy), D2D1::Point2F(rcPlot.right, gy), brush_.Get(), 1.0f);
            } else {
                D2D1_COLOR_F glCol = theme_.borderSubtle;
                glCol.a *= 0.9f;
                brush_->SetColor(glCol);
                rt_->DrawLine(D2D1::Point2F(rcPlot.left + 1.0f, gy), D2D1::Point2F(rcPlot.right - 1.0f, gy), brush_.Get(), 1.0f, dashStroke.Get());
            }
            if (fmtBadge_) {
                std::wstring yLbl = fmtVal(yMax * ratio);
                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(theme_.textMuted);
                rt_->DrawTextW(yLbl.c_str(), static_cast<UINT32>(yLbl.size()), fmtBadge_.Get(),
                               D2D1::RectF(rcCard.left + 4.0f, gy - 8.0f, rcPlot.left - 7.0f, gy + 8.0f), brush_.Get());
            }
        }

        // Subtle vertical time guides + X-axis clock labels
        const size_t N = sess->samples.size();
        const int xTicks = static_cast<int>(std::min<size_t>(recChartFocus_ == RecorderChartFocus::Grid2x2 ? 4 : 6, N));
        if (xTicks > 0) {
            for (int t = 0; t < xTicks; ++t) {
                size_t k = (xTicks > 1) ? (static_cast<size_t>(t) * (N - 1)) / static_cast<size_t>(xTicks - 1) : 0;
                float tx = rcPlot.left + ((N > 1) ? (static_cast<float>(k) / static_cast<float>(N - 1)) * pw : pw * 0.5f);
                if (t > 0 && t < xTicks - 1) {
                    D2D1_COLOR_F vCol = theme_.borderSubtle;
                    vCol.a *= 0.6f;
                    brush_->SetColor(vCol);
                    rt_->DrawLine(D2D1::Point2F(tx, rcPlot.top), D2D1::Point2F(tx, rcPlot.bottom), brush_.Get(), 1.0f);
                }
                if (fmtBadge_) {
                    std::wstring clk = ResourceRecorder::FormatWallClock(sess->samples[k].wallClockSecOfDay);
                    fmtBadge_->SetTextAlignment(t == 0 ? DWRITE_TEXT_ALIGNMENT_LEADING :
                                                (t == xTicks - 1 ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_CENTER));
                    fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                    brush_->SetColor(theme_.textMuted);
                    float xL = (t == 0) ? tx : ((t == xTicks - 1) ? (tx - 60.0f) : (tx - 30.0f));
                    rt_->DrawTextW(clk.c_str(), static_cast<UINT32>(clk.size()), fmtBadge_.Get(),
                                   D2D1::RectF(xL, rcPlot.bottom + 3.0f, xL + 60.0f, rcCard.bottom - 2.0f), brush_.Get());
                }
            }
        }

        auto yOf = [&](float v) -> float {
            float norm = std::clamp(v / yMax, 0.0f, 1.0f);
            return rcPlot.bottom - norm * (ph - 5.0f) - 1.5f;
        };
        auto xOf = [&](size_t k) -> float {
            return rcPlot.left + ((N > 1) ? (static_cast<float>(k) / static_cast<float>(N - 1)) * pw : pw * 0.5f);
        };

        rt_->PushAxisAlignedClip(rcPlot, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

        // Optional System Total dashed reference line
        if (settings_.recordShowSysBaseline && getSysVal && N > 1 && d2dFactory_) {
            ComPtr<ID2D1PathGeometry> sysGeo;
            ComPtr<ID2D1GeometrySink> sysSink;
            if (SUCCEEDED(d2dFactory_->CreatePathGeometry(sysGeo.GetAddressOf())) &&
                SUCCEEDED(sysGeo->Open(sysSink.GetAddressOf()))) {
                float sv = 0.0f;
                getSysVal(sess->samples[0], sv);
                sysSink->BeginFigure(D2D1::Point2F(xOf(0), yOf(sv)), D2D1_FIGURE_BEGIN_HOLLOW);
                const size_t step = std::max<size_t>(1, N / static_cast<size_t>(std::max(100.0f, pw)));
                for (size_t k = step; k < N; k += step) {
                    getSysVal(sess->samples[k], sv);
                    sysSink->AddLine(D2D1::Point2F(xOf(k), yOf(sv)));
                }
                if ((N - 1) % step != 0) {
                    getSysVal(sess->samples[N - 1], sv);
                    sysSink->AddLine(D2D1::Point2F(xOf(N - 1), yOf(sv)));
                }
                sysSink->EndFigure(D2D1_FIGURE_END_OPEN);
                sysSink->Close();
                D2D1_COLOR_F sc = theme_.textMuted;
                sc.a = 0.55f;
                brush_->SetColor(sc);
                rt_->DrawGeometry(sysGeo.Get(), brush_.Get(), 1.25f, dashStroke.Get());
            }
        }

        // Draw each visible app series (monotone smooth cubic Bezier + vertical linear gradient fill!)
        const size_t maxSmoothPts = 240;
        const size_t maxCols = static_cast<size_t>(std::max(100.0f, pw));
        const float fillTopAlpha = (visApps <= 1) ? 0.24f : ((visApps == 2) ? 0.16f : 0.10f);

        for (size_t a = 0; a < nApps; ++a) {
            if (!sess->targets[a].visibleInChart) continue;
            D2D1_COLOR_F col = ResourceRecorder::SeriesColorD2D(a, theme_.isDark);

            if (N == 1) {
                float v = (a < sess->samples[0].apps.size()) ? getVal(sess->samples[0].apps[a]) : 0.0f;
                brush_->SetColor(col);
                rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(xOf(0), yOf(v)), 3.8f, 3.8f), brush_.Get());
                continue;
            }

            std::vector<D2D1_POINT_2F> pts;
            float seriesMinY = rcPlot.bottom;
            const bool useBezier = (N <= maxSmoothPts);
            if (N <= maxCols * 2) {
                pts.reserve(N);
                for (size_t k = 0; k < N; ++k) {
                    float v = (a < sess->samples[k].apps.size()) ? getVal(sess->samples[k].apps[a]) : 0.0f;
                    float pyVal = yOf(v);
                    if (pyVal < seriesMinY) seriesMinY = pyVal;
                    pts.push_back(D2D1::Point2F(xOf(k), pyVal));
                }
            } else {
                pts.reserve(maxCols * 2);
                for (size_t c = 0; c < maxCols; ++c) {
                    size_t k0 = (c * N) / maxCols;
                    size_t k1 = std::min(N, std::max(k0 + 1, ((c + 1) * N) / maxCols));
                    float mn = 1e30f, mx = -1e30f;
                    for (size_t k = k0; k < k1; ++k) {
                        float v = (a < sess->samples[k].apps.size()) ? getVal(sess->samples[k].apps[a]) : 0.0f;
                        if (v < mn) mn = v;
                        if (v > mx) mx = v;
                    }
                    float cx = rcPlot.left + (static_cast<float>(c) / static_cast<float>(maxCols - 1)) * pw;
                    float yMn = yOf(mn), yMx = yOf(mx);
                    if (yMx < seriesMinY) seriesMinY = yMx;
                    pts.push_back(D2D1::Point2F(cx, yMn));
                    if (mx > mn) pts.push_back(D2D1::Point2F(cx, yMx));
                }
            }

            if (d2dFactory_ && !pts.empty()) {
                ComPtr<ID2D1PathGeometry> lineGeo, fillGeo;
                ComPtr<ID2D1GeometrySink> lineSink, fillSink;
                if (SUCCEEDED(d2dFactory_->CreatePathGeometry(lineGeo.GetAddressOf())) &&
                    SUCCEEDED(lineGeo->Open(lineSink.GetAddressOf()))) {
                    const bool doFill = SUCCEEDED(d2dFactory_->CreatePathGeometry(fillGeo.GetAddressOf())) &&
                                        SUCCEEDED(fillGeo->Open(fillSink.GetAddressOf()));
                    lineSink->BeginFigure(pts[0], D2D1_FIGURE_BEGIN_HOLLOW);
                    if (doFill) {
                        fillSink->BeginFigure(D2D1::Point2F(pts[0].x, rcPlot.bottom), D2D1_FIGURE_BEGIN_FILLED);
                        fillSink->AddLine(pts[0]);
                    }
                    if (useBezier) {
                        AddSmoothMonotoneBezier(lineSink.Get(), pts, rcPlot.top + 1.0f, rcPlot.bottom - 0.5f);
                        if (doFill) AddSmoothMonotoneBezier(fillSink.Get(), pts, rcPlot.top + 1.0f, rcPlot.bottom - 0.5f);
                    } else {
                        for (size_t i = 1; i < pts.size(); ++i) {
                            lineSink->AddLine(pts[i]);
                            if (doFill) fillSink->AddLine(pts[i]);
                        }
                    }
                    lineSink->EndFigure(D2D1_FIGURE_END_OPEN);
                    lineSink->Close();
                    if (doFill) {
                        fillSink->AddLine(D2D1::Point2F(pts.back().x, rcPlot.bottom));
                        fillSink->EndFigure(D2D1_FIGURE_END_CLOSED);
                        fillSink->Close();

                        D2D1_GRADIENT_STOP stops[3] = {
                            { 0.00f, D2D1::ColorF(col.r, col.g, col.b, fillTopAlpha) },
                            { 0.65f, D2D1::ColorF(col.r, col.g, col.b, fillTopAlpha * 0.25f) },
                            { 1.00f, D2D1::ColorF(col.r, col.g, col.b, 0.0f) }
                        };
                        ComPtr<ID2D1GradientStopCollection> sc;
                        ComPtr<ID2D1LinearGradientBrush> gb;
                        if (SUCCEEDED(rt_->CreateGradientStopCollection(stops, 3, sc.GetAddressOf())) &&
                            SUCCEEDED(rt_->CreateLinearGradientBrush(
                                D2D1::LinearGradientBrushProperties(
                                    D2D1::Point2F(0.0f, std::min(seriesMinY, rcPlot.bottom - 8.0f)),
                                    D2D1::Point2F(0.0f, rcPlot.bottom)),
                                sc.Get(), gb.GetAddressOf()))) {
                            rt_->FillGeometry(fillGeo.Get(), gb.Get());
                        }
                    }
                    brush_->SetColor(col);
                    rt_->DrawGeometry(lineGeo.Get(), brush_.Get(), 2.0f, roundStroke_.Get());
                }
            }
        }

        // Peak point glowing halo when not hovering
        if (recHoverSampleIdx_ < 0 && hasPeak && rawPeak > 0.0f && N > 1) {
            float pkX = xOf(peakSampleK);
            float pkY = yOf(rawPeak);
            D2D1_COLOR_F pkCol = ResourceRecorder::SeriesColorD2D(peakAppIdx, theme_.isDark);
            D2D1_COLOR_F halo = pkCol; halo.a = 0.24f;
            brush_->SetColor(halo);
            rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(pkX, pkY), 7.0f, 7.0f), brush_.Get());
            brush_->SetColor(theme_.bgSurface);
            rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(pkX, pkY), 4.4f, 4.4f), brush_.Get());
            brush_->SetColor(pkCol);
            rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(pkX, pkY), 2.8f, 2.8f), brush_.Get());
        }

        // Synchronized interactive hover crosshair + active point dots
        if (recHoverSampleIdx_ >= 0 && static_cast<size_t>(recHoverSampleIdx_) < N) {
            const size_t hk = static_cast<size_t>(recHoverSampleIdx_);
            const float hx = xOf(hk);
            D2D1_COLOR_F hairCol = theme_.textSecondary;
            hairCol.a = 0.55f;
            brush_->SetColor(hairCol);
            rt_->DrawLine(D2D1::Point2F(hx, rcPlot.top), D2D1::Point2F(hx, rcPlot.bottom), brush_.Get(), 1.0f, dashStroke.Get());

            for (size_t a = 0; a < nApps; ++a) {
                if (!sess->targets[a].visibleInChart || a >= sess->samples[hk].apps.size()) continue;
                float v = getVal(sess->samples[hk].apps[a]);
                float hy = yOf(v);
                D2D1_COLOR_F dc = ResourceRecorder::SeriesColorD2D(a, theme_.isDark);
                D2D1_COLOR_F halo = dc; halo.a = 0.24f;
                brush_->SetColor(halo);
                rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(hx, hy), 7.2f, 7.2f), brush_.Get());
                brush_->SetColor(theme_.bgSurface);
                rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(hx, hy), 4.8f, 4.8f), brush_.Get());
                brush_->SetColor(dc);
                rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(hx, hy), 3.1f, 3.1f), brush_.Get());
            }
        }

        rt_->PopAxisAlignedClip();
    };

    auto drawCpu = [&](const D2D1_RECT_F& rc) {
        drawSeriesCard(
            0, rc, I18n::Tr(I18n::S::RecChartCpuTitle), theme_.chartBlue,
            [](const AppMetricSample& s) { return s.cpuPercent; },
            [](float v) { wchar_t b[24]; std::swprintf(b, 24, L"%.1f%%", static_cast<double>(v)); return std::wstring(b); },
            10.0f, 100.0f,
            [](const RecordTickSample& tk, float& out) -> const float* { out = tk.sysCpuPercent; return &out; });
    };
    auto drawMem = [&](const D2D1_RECT_F& rc) {
        drawSeriesCard(
            1, rc, I18n::Tr(I18n::S::RecChartMemTitle), theme_.purple,
            [](const AppMetricSample& s) { return s.memPrivateMb; },
            [](float v) { return FormatMemMb(v); },
            32.0f, 0.0f);
    };
    auto drawDisk = [&](const D2D1_RECT_F& rc) {
        drawSeriesCard(
            2, rc, I18n::Tr(I18n::S::RecChartDiskTitle), theme_.green,
            [](const AppMetricSample& s) { return s.diskIoKbPerSec; },
            [](float v) { return FormatDiskKb(v); },
            16.0f, 0.0f);
    };
    auto drawFourth = [&](const D2D1_RECT_F& rc) {
        if (recFourthMetric_ == RecorderFourthMetric::Threads) {
            drawSeriesCard(
                3, rc, I18n::Tr(I18n::S::RecChartThreadsTitle), theme_.cyan,
                [](const AppMetricSample& s) { return static_cast<float>(s.threadCount); },
                [](float v) { wchar_t b[24]; std::swprintf(b, 24, L"%u", static_cast<unsigned>(v + 0.5f)); return std::wstring(b); },
                10.0f, 0.0f);
        } else if (recFourthMetric_ == RecorderFourthMetric::Handles) {
            drawSeriesCard(
                3, rc, I18n::Tr(I18n::S::RecChartHandlesTitle), theme_.cyan,
                [](const AppMetricSample& s) { return static_cast<float>(s.handleCount); },
                [](float v) { wchar_t b[24]; std::swprintf(b, 24, L"%u", static_cast<unsigned>(v + 0.5f)); return std::wstring(b); },
                50.0f, 0.0f);
        } else if (recFourthMetric_ == RecorderFourthMetric::Processes) {
            drawSeriesCard(
                3, rc, I18n::Tr(I18n::S::RecChartProcsTitle), theme_.cyan,
                [](const AppMetricSample& s) { return static_cast<float>(s.processCount); },
                [](float v) { wchar_t b[24]; std::swprintf(b, 24, L"%u", static_cast<unsigned>(v + 0.5f)); return std::wstring(b); },
                4.0f, 0.0f);
        } else {
            drawSeriesCard(
                3, rc, I18n::Tr(I18n::S::RecChartCommitTitle), theme_.cyan,
                [](const AppMetricSample& s) { return s.memCommitMb; },
                [](float v) { return FormatMemMb(v); },
                32.0f, 0.0f);
        }
    };

    if (recChartFocus_ == RecorderChartFocus::Grid2x2) {
        const float gap = 10.0f;
        const float cellW = (W - contentL - padR - gap) * 0.5f;
        const float cellH = (chartsBottom - curY - gap) * 0.5f;
        drawCpu   (D2D1::RectF(contentL,               curY,               contentL + cellW,           curY + cellH));
        drawMem   (D2D1::RectF(contentL + cellW + gap, curY,               W - padR,                   curY + cellH));
        drawDisk  (D2D1::RectF(contentL,               curY + cellH + gap, contentL + cellW,           chartsBottom));
        drawFourth(D2D1::RectF(contentL + cellW + gap, curY + cellH + gap, W - padR,                   chartsBottom));
    } else {
        D2D1_RECT_F rcFull = D2D1::RectF(contentL, curY, W - padR, chartsBottom);
        if (recChartFocus_ == RecorderChartFocus::Cpu) drawCpu(rcFull);
        else if (recChartFocus_ == RecorderChartFocus::Memory) drawMem(rcFull);
        else if (recChartFocus_ == RecorderChartFocus::DiskIo) drawDisk(rcFull);
        else drawFourth(rcFull);
    }

    // ==================== 4. Per-Software Summary Statistics Table ====================
    D2D1_RECT_F rcStats = D2D1::RectF(contentL, chartsBottom + chartsGap, W - padR, viewBottom);
    DrawTableCardShell(rcStats, statsHdrH, false);

    const float c0  = rcStats.left + 12.0f;
    const float c5R = rcStats.right - 16.0f;
    const float stW = std::max(360.0f, c5R - c0);

    float wPth   = (settings_.recColPthW   > 0) ? static_cast<float>(settings_.recColPthW)   : std::clamp(stW * 0.15f, 118.0f, 165.0f);
    float wDisk  = (settings_.recColDiskW  > 0) ? static_cast<float>(settings_.recColDiskW)  : std::clamp(stW * 0.16f, 146.0f, 180.0f);
    float wDelta = (settings_.recColDeltaW > 0) ? static_cast<float>(settings_.recColDeltaW) : std::clamp(stW * 0.11f, 84.0f,  120.0f);
    float wMem   = (settings_.recColMemW   > 0) ? static_cast<float>(settings_.recColMemW)   : std::clamp(stW * 0.18f, 130.0f, 200.0f);
    float wCpu   = (settings_.recColCpuW   > 0) ? static_cast<float>(settings_.recColCpuW)   : std::clamp(stW * 0.14f, 108.0f, 155.0f);

    const float minAppW = 110.0f;
    float rightSum = wCpu + wMem + wDelta + wDisk + wPth;
    if (stW - rightSum < minAppW) {
        float deficit = minAppW - (stW - rightSum);
        float* ptrs[5] = { &wCpu, &wMem, &wDelta, &wDisk, &wPth };
        const float mins[5] = { 84.0f, 100.0f, 72.0f, 96.0f, 88.0f };
        float slack = 0.0f;
        for (int k = 0; k < 5; ++k) slack += std::max(0.0f, *ptrs[k] - mins[k]);
        if (slack > 0.5f) {
            float ratio = std::min(1.0f, deficit / slack);
            for (int k = 0; k < 5; ++k) *ptrs[k] -= std::max(0.0f, *ptrs[k] - mins[k]) * ratio;
        }
    }

    const float c5L = c5R - wPth;
    const float c4L = c5L - wDisk;
    const float c3L = c4L - wDelta;
    const float c2L = c3L - wMem;
    const float c1L = std::max(c0 + 80.0f, c2L - wCpu);

    recStatsCols_.hdrRect = D2D1::RectF(rcStats.left, rcStats.top, rcStats.right, rcStats.top + statsHdrH);
    recStatsCols_.edges   = { c0, c1L, c2L, c3L, c4L, c5L, c5R };

    if (fmtBadge_) {
        fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush_->SetColor(theme_.textSecondary);
        auto drawStHdr = [&](float x0, float x1, I18n::S sid, DWRITE_TEXT_ALIGNMENT al) {
            fmtBadge_->SetTextAlignment(al);
            const wchar_t* txt = I18n::Tr(sid);
            rt_->DrawTextW(txt, static_cast<UINT32>(std::wcslen(txt)), fmtBadge_.Get(),
                           D2D1::RectF(x0, rcStats.top, x1, rcStats.top + statsHdrH), brush_.Get());
        };
        drawStHdr(c0,  c1L - 6.0f, I18n::S::RecColApp,        DWRITE_TEXT_ALIGNMENT_LEADING);
        drawStHdr(c1L, c2L - 6.0f, I18n::S::RecColCpuAvgPeak, DWRITE_TEXT_ALIGNMENT_TRAILING);
        drawStHdr(c2L, c3L - 6.0f, I18n::S::RecColMemAvgPeak, DWRITE_TEXT_ALIGNMENT_TRAILING);
        drawStHdr(c3L, c4L - 6.0f, I18n::S::RecColMemDelta,   DWRITE_TEXT_ALIGNMENT_TRAILING);
        drawStHdr(c4L, c5L - 6.0f, I18n::S::RecColDiskAvgPeak,DWRITE_TEXT_ALIGNMENT_TRAILING);
        drawStHdr(c5L, c5R,        I18n::S::RecColPeakPth,    DWRITE_TEXT_ALIGNMENT_TRAILING);
    }

    recStatsBodyRect_ = D2D1::RectF(rcStats.left, rcStats.top + statsHdrH, rcStats.right - 8.0f, rcStats.bottom - 2.0f);
    float stViewH = std::max(1.0f, recStatsBodyRect_.bottom - recStatsBodyRect_.top);
    recStatsMaxScrollY_ = std::max(0.0f, static_cast<float>(nApps) * statsRowH - stViewH);
    recStatsScrollY_ = std::clamp(recStatsScrollY_, 0.0f, recStatsMaxScrollY_);

    rt_->PushAxisAlignedClip(recStatsBodyRect_, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    float sy = recStatsBodyRect_.top - recStatsScrollY_;
    for (size_t a = 0; a < nApps; ++a) {
        float sny = sy + statsRowH;
        if (sny < recStatsBodyRect_.top) { sy = sny; continue; }
        if (sy > recStatsBodyRect_.bottom) break;

        const auto& t  = sess->targets[a];
        const auto& st = (a < sess->stats.size()) ? sess->stats[a] : AppSeriesStats{};
        D2D1_RECT_F rcRow = D2D1::RectF(rcStats.left + 4.0f, sy + 1.0f, recStatsBodyRect_.right - 2.0f, sny - 1.0f);
        int hIdx = addHit(REC_STATS_ROW, static_cast<int>(a), IntersectRectF(rcRow, recStatsBodyRect_));
        if (hIdx == recHoveredHitIdx_) {
            brush_->SetColor(theme_.bgRowHover);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcRow, 5.0f, 5.0f), brush_.Get());
        } else if (a > 0) {
            brush_->SetColor(theme_.borderSubtle);
            rt_->DrawLine(D2D1::Point2F(c0, sy), D2D1::Point2F(c5R, sy), brush_.Get(), 1.0f);
        }

        const float midY = (sy + sny) * 0.5f;
        const float alpha = t.visibleInChart ? 1.0f : 0.42f;
        brush_->SetColor(ResourceRecorder::SeriesColorD2D(a, theme_.isDark, alpha));
        rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(c0, midY - 6.0f, c0 + 3.5f, midY + 6.0f), 1.5f, 1.5f), brush_.Get());

        D2D1_RECT_F rcIc = D2D1::RectF(c0 + 9.0f, midY - 8.0f, c0 + 25.0f, midY + 8.0f);
        ID2D1Bitmap* bmp = iconCache_.GetOrLoadIcon(rt_, t.iconExePath, 24);
        if (bmp) {
            rt_->DrawBitmap(bmp, rcIc, alpha, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        } else {
            UiDraw::DrawFallbackProcessIcon(rt_, brush_.Get(), fmtBadge_.Get(), rcIc, t.displayName, false, theme_);
        }

        if (fmtChildName_) {
            fmtChildName_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtChildName_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            D2D1_COLOR_F fg = theme_.textPrimary; fg.a *= alpha;
            brush_->SetColor(fg);
            rt_->DrawTextW(t.displayName.c_str(), static_cast<UINT32>(t.displayName.size()), fmtChildName_.Get(),
                           D2D1::RectF(rcIc.right + 7.0f, sy, std::max(rcIc.right + 40.0f, c1L - 6.0f), sny), brush_.Get());
        }

        if (fmtMetric_) {
            fmtMetric_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            fmtMetric_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            D2D1_COLOR_F fg = theme_.textPrimary; fg.a *= alpha;
            wchar_t b[64]{};

            std::swprintf(b, 64, L"%.1f%% / %.1f%%", static_cast<double>(st.cpuAvg), static_cast<double>(st.cpuPeak));
            brush_->SetColor(fg);
            rt_->DrawTextW(b, static_cast<UINT32>(std::wcslen(b)), fmtMetric_.Get(),
                           D2D1::RectF(c1L, sy, c2L - 6.0f, sny), brush_.Get());

            std::wstring mTxt = FormatMemMb(st.memAvgMb) + L" / " + FormatMemMb(st.memPeakMb);
            rt_->DrawTextW(mTxt.c_str(), static_cast<UINT32>(mTxt.size()), fmtMetric_.Get(),
                           D2D1::RectF(c2L, sy, c3L - 6.0f, sny), brush_.Get());

            // Memory Delta pill
            std::swprintf(b, 64, L"%+.1f MB", static_cast<double>(st.memDeltaMb));
            D2D1_COLOR_F dFg = theme_.textSecondary;
            D2D1_COLOR_F dBg = theme_.bgInput;
            if (st.memDeltaMb >= 10.0f) { dFg = theme_.red; dBg = theme_.redSoft; }
            else if (st.memDeltaMb <= -10.0f) { dFg = theme_.green; dBg = theme_.greenSoft; }
            dFg.a *= alpha; dBg.a *= alpha;
            float dw = fmtBadge_ ? std::min(c4L - c3L - 10.0f, MeasureTextWidthDip(b, fmtBadge_.Get(), 96.0f) + 12.0f) : 64.0f;
            D2D1_RECT_F rcD = D2D1::RectF(c4L - 6.0f - dw, midY - 9.0f, c4L - 6.0f, midY + 9.0f);
            brush_->SetColor(dBg);
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcD, 4.5f, 4.5f), brush_.Get());
            if (fmtBadge_) {
                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush_->SetColor(dFg);
                rt_->DrawTextW(b, static_cast<UINT32>(std::wcslen(b)), fmtBadge_.Get(), rcD, brush_.Get());
            }

            std::wstring ioTxt = FormatDiskKb(st.diskAvgKb) + L" / " + FormatDiskKb(st.diskPeakKb);
            brush_->SetColor(fg);
            rt_->DrawTextW(ioTxt.c_str(), static_cast<UINT32>(ioTxt.size()), fmtMetric_.Get(),
                           D2D1::RectF(c4L, sy, c5L - 6.0f, sny), brush_.Get());

            std::swprintf(b, 64, L"%u / %u / %u", st.procPeak, st.threadPeak, st.handlePeak);
            D2D1_COLOR_F fg2 = theme_.textSecondary; fg2.a *= alpha;
            brush_->SetColor(fg2);
            rt_->DrawTextW(b, static_cast<UINT32>(std::wcslen(b)), fmtMetric_.Get(),
                           D2D1::RectF(c5L, sy, c5R, sny), brush_.Get());
        }
        sy = sny;
    }
    rt_->PopAxisAlignedClip();

    const float recDivXs[5] = { c1L, c2L, c3L, c4L, c5L };
    DrawActiveColumnDividerOverlay(recStatsCols_.hdrRect, recStatsBodyRect_, recDivXs, 5);

    // ==================== 5. Floating Synchronized Crosshair Tooltip ====================
    if (recHoverSampleIdx_ >= 0 && static_cast<size_t>(recHoverSampleIdx_) < sess->samples.size() &&
        recHoverChartKind_ >= 0 && fmtBadge_) {
        const auto& tk = sess->samples[static_cast<size_t>(recHoverSampleIdx_)];

        struct TipLine {
            D2D1_COLOR_F col;
            std::wstring name;
            std::wstring val;
        };
        std::vector<TipLine> lines;
        lines.reserve(nApps + 1);
        for (size_t a = 0; a < nApps && a < tk.apps.size(); ++a) {
            if (!sess->targets[a].visibleInChart) continue;
            const auto& sp = tk.apps[a];
            std::wstring vStr;
            if (recHoverChartKind_ == 0) {
                wchar_t b[24]; std::swprintf(b, 24, L"%.1f%%", static_cast<double>(sp.cpuPercent)); vStr = b;
            } else if (recHoverChartKind_ == 1) {
                vStr = FormatMemMb(sp.memPrivateMb);
            } else if (recHoverChartKind_ == 2) {
                vStr = FormatDiskKb(sp.diskIoKbPerSec);
            } else {
                if (recFourthMetric_ == RecorderFourthMetric::Threads) vStr = std::to_wstring(sp.threadCount);
                else if (recFourthMetric_ == RecorderFourthMetric::Handles) vStr = std::to_wstring(sp.handleCount);
                else if (recFourthMetric_ == RecorderFourthMetric::Processes) vStr = std::to_wstring(sp.processCount);
                else vStr = FormatMemMb(sp.memCommitMb);
            }
            lines.push_back({ ResourceRecorder::SeriesColorD2D(a, theme_.isDark), sess->targets[a].displayName, vStr });
        }
        if (settings_.recordShowSysBaseline && recHoverChartKind_ == 0) {
            wchar_t b[24]; std::swprintf(b, 24, L"%.1f%%", static_cast<double>(tk.sysCpuPercent));
            lines.push_back({ theme_.textMuted, I18n::Tr(I18n::S::RecSysTotalLabel), b });
        }

        if (!lines.empty()) {
            std::wstring hdr = ResourceRecorder::FormatWallClock(tk.wallClockSecOfDay) +
                               L"  (+" + ResourceRecorder::FormatElapsedShort(tk.elapsedSec) + L")";
            float maxNameW = 92.0f;
            float maxValW  = 44.0f;
            for (const auto& ln : lines) {
                maxNameW = std::max(maxNameW, MeasureTextWidthDip(ln.name, fmtBadge_.Get(), 148.0f));
                maxValW  = std::max(maxValW,  MeasureTextWidthDip(ln.val,  fmtBadge_.Get(), 72.0f));
            }
            // Clamp tooltip strictly within the hovered chart card so it never covers adjacent card titles!
            D2D1_RECT_F cardRc = D2D1::RectF(contentL + 6.0f, curY + 4.0f, W - padR - 6.0f, chartsBottom - 4.0f);
            for (const auto& cp : recChartPlots_) {
                if (cp.chartKind == recHoverChartKind_) {
                    cardRc = cp.cardRect;
                    break;
                }
            }
            const bool compactTip = (cardRc.bottom - cardRc.top) < 134.0f;
            const float tipHdrH = compactTip ? 21.0f : 26.0f;
            const float tipRowH = compactTip ? 17.5f : 20.0f;
            const float tipPadB = compactTip ? 4.0f : 6.0f;
            const float tipW = std::clamp(38.0f + maxNameW + maxValW, 188.0f, 242.0f);
            const float tipH = tipHdrH + static_cast<float>(lines.size()) * tipRowH + tipPadB;

            D2D1_RECT_F boundRc = D2D1::RectF(
                cardRc.left + 8.0f,
                compactTip ? (cardRc.top + 4.0f) : (cardRc.top + 30.0f),
                cardRc.right - 8.0f,
                cardRc.bottom - 4.0f);
            if (boundRc.bottom - boundRc.top < tipH) {
                boundRc.top = std::max(curY + 2.0f, cardRc.top + 2.0f);
            }

            float tx = recHoverMouseDip_.x + 14.0f;
            if (tx + tipW > boundRc.right) {
                float leftCandidate = recHoverMouseDip_.x - tipW - 14.0f;
                tx = (leftCandidate >= boundRc.left) ? leftCandidate : (boundRc.right - tipW);
            }
            float ty = recHoverMouseDip_.y - tipH * 0.5f;
            tx = std::clamp(tx, std::max(contentL + 6.0f, boundRc.left), std::max(contentL + 6.0f, boundRc.right - tipW));
            ty = std::clamp(ty, boundRc.top, std::max(boundRc.top, boundRc.bottom - tipH));

            D2D1_RECT_F rcTip = D2D1::RectF(tx, ty, tx + tipW, ty + tipH);
            brush_->SetColor(ColorHex(0x000000, theme_.isDark ? 0.34f : 0.12f));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcTip.left - 1.0f, rcTip.top + 2.0f, rcTip.right + 1.0f, rcTip.bottom + 3.5f), 9.0f, 9.0f), brush_.Get());
            brush_->SetColor(theme_.isDark ? ColorHex(0x1B2230, 0.97f) : ColorHex(0xFFFFFF, 0.97f));
            rt_->FillRoundedRectangle(D2D1::RoundedRect(rcTip, 8.5f, 8.5f), brush_.Get());
            brush_->SetColor(theme_.borderStrong);
            rt_->DrawRoundedRectangle(D2D1::RoundedRect(
                D2D1::RectF(rcTip.left + 0.5f, rcTip.top + 0.5f, rcTip.right - 0.5f, rcTip.bottom - 0.5f), 8.5f, 8.5f), brush_.Get(), 1.0f);

            fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtBadge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush_->SetColor(theme_.textMuted);
            rt_->DrawTextW(hdr.c_str(), static_cast<UINT32>(hdr.size()), fmtBadge_.Get(),
                           D2D1::RectF(tx + 10.0f, ty + 2.0f, tx + tipW - 10.0f, ty + tipHdrH - 2.0f), brush_.Get());
            brush_->SetColor(theme_.borderSubtle);
            rt_->DrawLine(D2D1::Point2F(tx + 10.0f, ty + tipHdrH - 0.5f), D2D1::Point2F(tx + tipW - 10.0f, ty + tipHdrH - 0.5f), brush_.Get(), 1.0f);

            float ly = ty + tipHdrH + 1.5f;
            for (const auto& ln : lines) {
                brush_->SetColor(ln.col);
                rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(tx + 14.0f, ly + tipRowH * 0.5f), 3.3f, 3.3f), brush_.Get());

                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                brush_->SetColor(theme_.textSecondary);
                rt_->DrawTextW(ln.name.c_str(), static_cast<UINT32>(ln.name.size()), fmtBadge_.Get(),
                               D2D1::RectF(tx + 22.0f, ly, tx + tipW - maxValW - 16.0f, ly + tipRowH), brush_.Get());

                fmtBadge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                brush_->SetColor(theme_.textPrimary);
                rt_->DrawTextW(ln.val.c_str(), static_cast<UINT32>(ln.val.size()), fmtBadge_.Get(),
                               D2D1::RectF(tx + tipW - maxValW - 14.0f, ly, tx + tipW - 10.0f, ly + tipRowH), brush_.Get());
                ly += tipRowH;
            }
        }
    }
}

bool MainWindow::HandleRecorderMouseMove(float mx, float my) {
    int newHit = -1;
    // Reverse order so small inner buttons (like chip remove 'x') win over their parent chip rect!
    for (int i = static_cast<int>(recHits_.size()) - 1; i >= 0; --i) {
        if (HitRect(recHits_[static_cast<size_t>(i)].rect, mx, my)) {
            newHit = i;
            break;
        }
    }

    int newSampleIdx = -1;
    int newChartKind = -1;
    const RecordingSession* sess = recorder_.GetViewedSession();
    if (sess && !sess->samples.empty()) {
        for (const auto& cp : recChartPlots_) {
            if (HitRect(cp.plotRect, mx, my)) {
                float pw = std::max(1.0f, cp.plotRect.right - cp.plotRect.left);
                float frac = std::clamp((mx - cp.plotRect.left) / pw, 0.0f, 1.0f);
                size_t N = sess->samples.size();
                newSampleIdx = (N > 1) ? static_cast<int>(std::round(frac * static_cast<float>(N - 1))) : 0;
                newChartKind = cp.chartKind;
                break;
            }
        }
    }

    bool changed = (newHit != recHoveredHitIdx_ || newSampleIdx != recHoverSampleIdx_ || newChartKind != recHoverChartKind_);
    if (newSampleIdx >= 0 && (std::abs(recHoverMouseDip_.x - mx) > 2.0f || std::abs(recHoverMouseDip_.y - my) > 2.0f)) {
        changed = true;
    }

    recHoveredHitIdx_  = newHit;
    recHoverSampleIdx_ = newSampleIdx;
    recHoverChartKind_ = newChartKind;
    recHoverMouseDip_  = D2D1::Point2F(mx, my);

    if (changed && hwnd_) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
    return (newHit >= 0 || newSampleIdx >= 0);
}

bool MainWindow::HandleRecorderMouseDown(float mx, float my) {
    // Reverse hit-test so inner close buttons take priority over outer chips
    for (int i = static_cast<int>(recHits_.size()) - 1; i >= 0; --i) {
        const auto& hit = recHits_[static_cast<size_t>(i)];
        if (!HitRect(hit.rect, mx, my)) continue;

        switch (hit.id) {
        case REC_START_STOP:
            if (recorder_.IsActive()) StopRecordingFlow(false);
            else StartRecordingFlow();
            return true;

        case REC_PAUSE_RESUME:
            recorder_.TogglePause(GetTickCount64());
            SyncRefreshTimer();
            SyncOverlayRecordingState();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return true;

        case REC_CYCLE_DURATION:
            settings_.recordDurationSec = NextDurationPreset(settings_.recordDurationSec);
            recorder_.SetPlannedDurationSec(settings_.recordDurationSec);
            SaveAppSettings(settings_);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return true;

        case REC_CYCLE_INTERVAL:
            settings_.recordIntervalMs = NextIntervalPreset(settings_.recordIntervalMs);
            recorder_.SetIntervalMs(settings_.recordIntervalMs);
            SaveAppSettings(settings_);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return true;

        case REC_TOGGLE_AUTOEXPORT:
            settings_.recordAutoExport = !settings_.recordAutoExport;
            SaveAppSettings(settings_);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return true;

        case REC_EXPORT_HTML:
            ExportViewedSessionHtml(true);
            return true;

        case REC_EXPORT_PNG:
            ExportViewedSessionPng(true);
            return true;

        case REC_EXPORT_CSV:
            ExportViewedSessionCsv();
            return true;

        case REC_OPEN_FOLDER:
            OpenReportsDirectory();
            return true;

        case REC_HISTORY_MENU:
            ShowRecorderHistoryMenu(hit.rect.left, hit.rect.bottom + 4.0f);
            return true;

        case REC_TOGGLE_PICKER:
            if (!recorder_.IsActive()) {
                recPickerOpen_ = !recPickerOpen_;
                if (recPickerOpen_) {
                    RefreshTelemetry(true);
                }
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return true;

        case REC_IMPORT_PINNED:
            if (!recorder_.IsActive()) {
                recorder_.ImportFromPinned(grouper_);
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return true;

        case REC_CLEAR_TARGETS:
            if (!recorder_.IsActive()) {
                recorder_.ClearTargets();
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return true;

        case REC_TARGET_REMOVE:
            if (!recorder_.IsActive() && hit.value >= 0 &&
                static_cast<size_t>(hit.value) < recorder_.GetDraftTargets().size()) {
                std::wstring gk = recorder_.GetDraftTargets()[static_cast<size_t>(hit.value)].groupKey;
                recorder_.RemoveTarget(gk);
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return true;

        case REC_TARGET_CHIP:
        case REC_STATS_ROW:
            if (recorder_.GetViewedSession() && !recPickerOpen_) {
                recorder_.ToggleViewedTargetVisibility(static_cast<size_t>(hit.value));
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return true;

        case REC_VIEW_FOCUS:
            recChartFocus_ = static_cast<RecorderChartFocus>(std::clamp(hit.value, 0, 4));
            recHoverSampleIdx_ = -1;
            InvalidateRect(hwnd_, nullptr, FALSE);
            return true;

        case REC_TOGGLE_BASELINE:
            settings_.recordShowSysBaseline = !settings_.recordShowSysBaseline;
            SaveAppSettings(settings_);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return true;

        case REC_FOURTH_METRIC:
            recFourthMetric_ = static_cast<RecorderFourthMetric>(std::clamp(hit.value, 0, 3));
            InvalidateRect(hwnd_, nullptr, FALSE);
            return true;

        case REC_BANNER_OPEN_HTML:
            if (const auto* s = recorder_.GetViewedSession(); s && !s->exportedHtmlPath.empty()) {
                ShellExecuteW(hwnd_, L"open", s->exportedHtmlPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            }
            return true;

        case REC_BANNER_OPEN_PNG:
            if (const auto* s = recorder_.GetViewedSession(); s && !s->exportedPngPath.empty()) {
                ShellExecuteW(hwnd_, L"open", s->exportedPngPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            }
            return true;

        case REC_BANNER_CLOSE:
            recBannerDismissed_ = true;
            InvalidateRect(hwnd_, nullptr, FALSE);
            return true;

        case REC_PICKER_ROW:
            if (!recorder_.IsActive() && hit.value >= 0 &&
                static_cast<size_t>(hit.value) < recPickerGroupKeys_.size()) {
                const std::wstring& gk = recPickerGroupKeys_[static_cast<size_t>(hit.value)];
                if (const auto* g = grouper_.FindGroupByKey(gk)) {
                    recorder_.ToggleTarget(g->groupKey, g->displayName, g->iconExePath);
                } else {
                    recorder_.RemoveTarget(gk);
                }
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return true;
        }
    }
    return false;
}

bool MainWindow::HandleRecorderMouseWheel(int delta, float mx, float my) {
    const float step = (static_cast<float>(delta) / 120.0f) * 80.0f;
    if (HitRect(recPickerBodyRect_, mx, my) && recPickerMaxScrollY_ > 0.0f) {
        recPickerScrollY_ = std::clamp(recPickerScrollY_ - step, 0.0f, recPickerMaxScrollY_);
        InvalidateRect(hwnd_, nullptr, FALSE);
        return true;
    }
    if (HitRect(recStatsBodyRect_, mx, my) && recStatsMaxScrollY_ > 0.0f) {
        recStatsScrollY_ = std::clamp(recStatsScrollY_ - step, 0.0f, recStatsMaxScrollY_);
        InvalidateRect(hwnd_, nullptr, FALSE);
        return true;
    }
    return false;
}
