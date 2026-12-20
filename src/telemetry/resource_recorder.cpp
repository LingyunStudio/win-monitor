#include "telemetry/resource_recorder.h"
#include <cmath>
#include <cwchar>

namespace {

constexpr uint32_t kLightSeriesPalette[8] = {
    0x2563EB, // Sapphire Blue
    0x059669, // Emerald Green
    0x7C3AED, // Royal Violet
    0xD97706, // Warm Amber
    0xE11D48, // Crimson Rose
    0x0891B2, // Deep Cyan
    0x4F46E5, // Indigo
    0x0D9488  // Teal
};

constexpr uint32_t kDarkSeriesPalette[8] = {
    0x60A5FA, // Sky Blue
    0x34D399, // Mint Emerald
    0xA78BFA, // Soft Violet
    0xFBBF24, // Golden Amber
    0xFB7185, // Coral Rose
    0x22D3EE, // Electric Cyan
    0x818CF8, // Periwinkle Indigo
    0x2DD4BF  // Bright Teal
};

std::string WideToUtf8(std::wstring_view w) {
    if (w.empty()) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string s(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), len, nullptr, nullptr);
    return s;
}

bool WriteUtf8FileExact(const std::wstring& path, std::string_view content) noexcept {
    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;
    bool ok = true;
    const char* ptr = content.data();
    size_t rem = content.size();
    while (rem > 0) {
        DWORD chunk = static_cast<DWORD>(std::min<size_t>(rem, 1024 * 1024));
        DWORD written = 0;
        if (!WriteFile(hFile, ptr, chunk, &written, nullptr) || written != chunk) {
            ok = false;
            break;
        }
        ptr += chunk;
        rem -= chunk;
    }
    CloseHandle(hFile);
    return ok;
}

std::string CsvEscapeUtf8(const std::string& raw) {
    bool needsQuotes = false;
    for (char c : raw) {
        if (c == ',' || c == '"' || c == '\r' || c == '\n') {
            needsQuotes = true;
            break;
        }
    }
    if (!needsQuotes) return raw;
    std::string out;
    out.reserve(raw.size() + 4);
    out.push_back('"');
    for (char c : raw) {
        if (c == '"') out.push_back('"');
        out.push_back(c);
    }
    out.push_back('"');
    return out;
}

std::wstring SanitizeFileToken(std::wstring_view raw, size_t maxLen) {
    std::wstring out;
    out.reserve(std::min(raw.size(), maxLen));
    for (wchar_t ch : raw) {
        if (out.size() >= maxLen) break;
        if (ch == L'\\' || ch == L'/' || ch == L':' || ch == L'*' ||
            ch == L'?' || ch == L'"' || ch == L'<' || ch == L'>' || ch == L'|' || ch < 32) {
            out.push_back(L'_');
        } else if (ch == L' ') {
            if (!out.empty() && out.back() != L'_') out.push_back(L'_');
        } else {
            out.push_back(ch);
        }
    }
    while (!out.empty() && (out.back() == L'_' || out.back() == L'.')) out.pop_back();
    if (out.empty()) out = L"App";
    return out;
}

} // namespace

uint32_t ResourceRecorder::SeriesColorRgb(size_t idx, bool isDark) noexcept {
    const size_t slot = idx % 8;
    return isDark ? kDarkSeriesPalette[slot] : kLightSeriesPalette[slot];
}

D2D1_COLOR_F ResourceRecorder::SeriesColorD2D(size_t idx, bool isDark, float alpha) noexcept {
    return ColorHex(SeriesColorRgb(idx, isDark), alpha);
}

std::wstring ResourceRecorder::FormatElapsedShort(double sec) {
    if (sec < 0.0) sec = 0.0;
    uint64_t total = static_cast<uint64_t>(sec + 0.5);
    uint64_t h = total / 3600;
    uint64_t m = (total % 3600) / 60;
    uint64_t s = total % 60;
    wchar_t buf[32]{};
    if (h > 0) {
        std::swprintf(buf, 32, L"%llu:%02llu:%02llu",
                      static_cast<unsigned long long>(h),
                      static_cast<unsigned long long>(m),
                      static_cast<unsigned long long>(s));
    } else {
        std::swprintf(buf, 32, L"%02llu:%02llu",
                      static_cast<unsigned long long>(m),
                      static_cast<unsigned long long>(s));
    }
    return buf;
}

std::wstring ResourceRecorder::FormatWallClock(uint32_t secOfDay) {
    secOfDay %= 86400u;
    uint32_t h = secOfDay / 3600u;
    uint32_t m = (secOfDay % 3600u) / 60u;
    uint32_t s = secOfDay % 60u;
    wchar_t buf[16]{};
    std::swprintf(buf, 16, L"%02u:%02u:%02u", h, m, s);
    return buf;
}

std::wstring ResourceRecorder::FormatSessionTimestamp(const SYSTEMTIME& st) {
    wchar_t buf[48]{};
    std::swprintf(buf, 48, L"%04u-%02u-%02u %02u:%02u:%02u",
                  st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return buf;
}

uint32_t ResourceRecorder::PickNextColorRgb() const noexcept {
    for (size_t c = 0; c < 8; ++c) {
        uint32_t candidate = kLightSeriesPalette[c];
        bool used = false;
        for (const auto& t : draftTargets_) {
            if (t.colorRgb == candidate) {
                used = true;
                break;
            }
        }
        if (!used) return candidate;
    }
    return kLightSeriesPalette[draftTargets_.size() % 8];
}

bool ResourceRecorder::AddTarget(
    const std::wstring& groupKey,
    const std::wstring& displayName,
    const std::wstring& iconExePath) {
    if (groupKey.empty()) return false;
    for (auto& t : draftTargets_) {
        if (t.groupKey == groupKey) {
            if (!displayName.empty()) t.displayName = displayName;
            if (!iconExePath.empty()) t.iconExePath = iconExePath;
            return false;
        }
    }
    if (draftTargets_.size() >= kMaxTargets) return false;
    RecordTarget target{};
    target.groupKey       = groupKey;
    target.displayName    = displayName.empty() ? groupKey : displayName;
    target.iconExePath    = iconExePath;
    target.colorRgb       = PickNextColorRgb();
    target.visibleInChart = true;
    draftTargets_.push_back(std::move(target));
    return true;
}

bool ResourceRecorder::RemoveTarget(const std::wstring& groupKey) {
    auto it = std::find_if(draftTargets_.begin(), draftTargets_.end(),
                           [&](const RecordTarget& t) { return t.groupKey == groupKey; });
    if (it == draftTargets_.end()) return false;
    draftTargets_.erase(it);
    return true;
}

bool ResourceRecorder::ToggleTarget(
    const std::wstring& groupKey,
    const std::wstring& displayName,
    const std::wstring& iconExePath) {
    if (HasTarget(groupKey)) {
        RemoveTarget(groupKey);
        return false;
    }
    return AddTarget(groupKey, displayName, iconExePath);
}

void ResourceRecorder::ClearTargets() {
    draftTargets_.clear();
}

bool ResourceRecorder::HasTarget(const std::wstring& groupKey) const noexcept {
    for (const auto& t : draftTargets_) {
        if (t.groupKey == groupKey) return true;
    }
    return false;
}

size_t ResourceRecorder::ImportFromPinned(const ProcessGroupingEngine& grouper) {
    std::vector<WatchedAppItem> watched;
    grouper.CollectWatchedSnapshots(watched);
    size_t added = 0;
    for (const auto& w : watched) {
        if (draftTargets_.size() >= kMaxTargets) break;
        if (AddTarget(w.groupKey, w.displayName, w.iconExePath)) {
            ++added;
        }
    }
    return added;
}

void ResourceRecorder::SetIntervalMs(uint32_t ms) noexcept {
    if (ms == 500 || ms == 1000 || ms == 2000 || ms == 5000) {
        intervalMs_ = ms;
    } else {
        intervalMs_ = 1000;
    }
}

bool ResourceRecorder::StartRecording(
    const ProcessGroupingEngine& grouper,
    const SystemSnapshot& sys,
    const std::wstring& cpuBrand,
    uint64_t nowTickMs) {
    if (draftTargets_.empty()) return false;

    activeSession_ = RecordingSession{};
    activeSession_.id                 = nextSessionId_++;
    GetLocalTime(&activeSession_.startLocalTime);
    activeSession_.endLocalTime       = activeSession_.startLocalTime;
    activeSession_.intervalMs         = intervalMs_;
    activeSession_.plannedDurationSec = plannedDurationSec_;
    activeSession_.actualDurationSec  = 0.0;
    activeSession_.logicalCoreCount   = sys.logicalCoreCount;
    activeSession_.sysTotalMemBytes   = sys.memTotalBytes;
    activeSession_.cpuBrand           = cpuBrand;
    activeSession_.targets            = draftTargets_;

    // Refresh target metadata from current live groups if running
    for (auto& t : activeSession_.targets) {
        t.visibleInChart = true;
        if (const auto* g = grouper.FindGroupByKey(t.groupKey)) {
            if (!g->displayName.empty()) t.displayName = g->displayName;
            if (!g->iconExePath.empty()) t.iconExePath = g->iconExePath;
        }
    }

    activeSession_.stats.assign(activeSession_.targets.size(), AppSeriesStats{});
    const size_t reserveCount = (plannedDurationSec_ > 0 && intervalMs_ > 0)
        ? std::min<size_t>(kMaxSamplesPerSession, (static_cast<size_t>(plannedDurationSec_) * 1000u) / intervalMs_ + 4u)
        : 256u;
    activeSession_.samples.reserve(reserveCount);

    state_              = RecorderState::Recording;
    recordStartTickMs_  = nowTickMs;
    pauseStartTickMs_   = 0;
    accumulatedPauseMs_ = 0;
    lastSampleTickMs_   = nowTickMs;

    // Immediately capture t=0 baseline sample so charts have instant data
    CaptureSamplePoint(grouper, sys, 0.0);
    return true;
}

void ResourceRecorder::TogglePause(uint64_t nowTickMs) {
    if (state_ == RecorderState::Recording) {
        state_ = RecorderState::Paused;
        pauseStartTickMs_ = nowTickMs;
    } else if (state_ == RecorderState::Paused) {
        if (nowTickMs >= pauseStartTickMs_) {
            accumulatedPauseMs_ += (nowTickMs - pauseStartTickMs_);
        }
        pauseStartTickMs_ = 0;
        lastSampleTickMs_ = nowTickMs;
        state_ = RecorderState::Recording;
    }
}

double ResourceRecorder::GetActiveElapsedSec(uint64_t nowTickMs) const noexcept {
    if (state_ == RecorderState::Idle) return 0.0;
    uint64_t refTick = (state_ == RecorderState::Paused && pauseStartTickMs_ > 0) ? pauseStartTickMs_ : nowTickMs;
    uint64_t grossMs = (refTick >= recordStartTickMs_) ? (refTick - recordStartTickMs_) : 0;
    uint64_t netMs   = (grossMs >= accumulatedPauseMs_) ? (grossMs - accumulatedPauseMs_) : 0;
    return static_cast<double>(netMs) / 1000.0;
}

void ResourceRecorder::CaptureSamplePoint(
    const ProcessGroupingEngine& grouper,
    const SystemSnapshot& sys,
    double elapsedSec) {
    if (activeSession_.samples.size() >= kMaxSamplesPerSession) {
        // Compress by dropping every odd sample to preserve full timeline without unbounded RAM!
        std::vector<RecordTickSample> compacted;
        compacted.reserve(activeSession_.samples.size() / 2 + 2);
        for (size_t i = 0; i < activeSession_.samples.size(); i += 2) {
            compacted.push_back(std::move(activeSession_.samples[i]));
        }
        activeSession_.samples.swap(compacted);
    }

    SYSTEMTIME stNow{};
    GetLocalTime(&stNow);

    RecordTickSample tick{};
    tick.elapsedSec        = static_cast<float>(elapsedSec);
    tick.wallClockSecOfDay = static_cast<uint32_t>(stNow.wHour) * 3600u +
                             static_cast<uint32_t>(stNow.wMinute) * 60u +
                             static_cast<uint32_t>(stNow.wSecond);
    tick.sysCpuPercent     = static_cast<float>(std::clamp(sys.totalCpuPercent, 0.0, 100.0));
    tick.sysMemPercent     = static_cast<float>(std::clamp(sys.memUsagePercent, 0.0, 100.0));
    tick.sysMemUsedGb      = static_cast<float>(static_cast<double>(sys.memUsedBytes) / (1024.0 * 1024.0 * 1024.0));
    tick.sysDiskMbPerSec   = static_cast<float>((sys.diskReadBytesPerSec + sys.diskWriteBytesPerSec) / (1024.0 * 1024.0));

    tick.apps.resize(activeSession_.targets.size());
    for (size_t i = 0; i < activeSession_.targets.size(); ++i) {
        auto& dst = tick.apps[i];
        const auto* grp = grouper.FindGroupByKey(activeSession_.targets[i].groupKey);
        if (grp) {
            dst.isRunning      = 1;
            dst.cpuPercent     = static_cast<float>(std::max(0.0, grp->totalCpuPercent));
            dst.memPrivateMb   = static_cast<float>(static_cast<double>(grp->totalPrivateWorkingSet) / (1024.0 * 1024.0));
            dst.memCommitMb    = static_cast<float>(static_cast<double>(grp->totalCommitBytes) / (1024.0 * 1024.0));
            dst.diskIoKbPerSec = static_cast<float>(std::max(0.0, grp->totalIoBytesPerSec) / 1024.0);
            dst.processCount   = grp->totalProcessCount;
            dst.threadCount    = grp->totalThreads;
            dst.handleCount    = grp->totalHandles;
            if (!grp->iconExePath.empty() && activeSession_.targets[i].iconExePath.empty()) {
                activeSession_.targets[i].iconExePath = grp->iconExePath;
            }
        } else {
            dst.isRunning = 0;
        }
    }

    activeSession_.actualDurationSec = elapsedSec;
    activeSession_.endLocalTime      = stNow;
    activeSession_.samples.push_back(std::move(tick));
    RecomputeStats(activeSession_);
}

bool ResourceRecorder::OnTelemetryTick(
    const ProcessGroupingEngine& grouper,
    const SystemSnapshot& sys,
    uint64_t nowTickMs) {
    if (state_ != RecorderState::Recording) return false;

    const double elapsedSec = GetActiveElapsedSec(nowTickMs);
    const uint64_t sinceLast = (nowTickMs >= lastSampleTickMs_) ? (nowTickMs - lastSampleTickMs_) : 0;
    const uint64_t tolerance = (intervalMs_ >= 500) ? 80u : 25u;
    const bool hitPlannedEnd = (plannedDurationSec_ > 0 && elapsedSec >= static_cast<double>(plannedDurationSec_));

    if (hitPlannedEnd || sinceLast + tolerance >= intervalMs_) {
        lastSampleTickMs_ = nowTickMs;
        CaptureSamplePoint(grouper, sys, elapsedSec);
    }

    if (hitPlannedEnd) {
        StopRecording(nowTickMs);
        return true;
    }
    return false;
}

bool ResourceRecorder::StopRecording(uint64_t nowTickMs) {
    if (state_ == RecorderState::Idle) return false;

    const double elapsedSec = GetActiveElapsedSec(nowTickMs);
    activeSession_.actualDurationSec = std::max(activeSession_.actualDurationSec, elapsedSec);
    GetLocalTime(&activeSession_.endLocalTime);
    RecomputeStats(activeSession_);

    state_ = RecorderState::Idle;
    if (activeSession_.samples.empty()) {
        return false;
    }

    if (history_.size() >= kMaxHistorySessions) {
        history_.erase(history_.begin());
    }
    history_.push_back(std::move(activeSession_));
    activeSession_ = RecordingSession{};
    selectedHistoryIdx_ = static_cast<int>(history_.size()) - 1;
    return true;
}

RecordingSession* ResourceRecorder::GetViewedSession() noexcept {
    if (state_ != RecorderState::Idle) return &activeSession_;
    if (selectedHistoryIdx_ >= 0 && static_cast<size_t>(selectedHistoryIdx_) < history_.size()) {
        return &history_[static_cast<size_t>(selectedHistoryIdx_)];
    }
    return nullptr;
}

const RecordingSession* ResourceRecorder::GetViewedSession() const noexcept {
    if (state_ != RecorderState::Idle) return &activeSession_;
    if (selectedHistoryIdx_ >= 0 && static_cast<size_t>(selectedHistoryIdx_) < history_.size()) {
        return &history_[static_cast<size_t>(selectedHistoryIdx_)];
    }
    return nullptr;
}

void ResourceRecorder::SelectHistorySession(int idx) noexcept {
    if (idx < 0 || static_cast<size_t>(idx) >= history_.size()) {
        selectedHistoryIdx_ = -1;
    } else {
        selectedHistoryIdx_ = idx;
    }
}

void ResourceRecorder::DeleteHistorySession(int idx) {
    if (idx < 0 || static_cast<size_t>(idx) >= history_.size()) return;
    history_.erase(history_.begin() + idx);
    if (history_.empty()) {
        selectedHistoryIdx_ = -1;
    } else if (selectedHistoryIdx_ >= static_cast<int>(history_.size())) {
        selectedHistoryIdx_ = static_cast<int>(history_.size()) - 1;
    }
}

void ResourceRecorder::ToggleViewedTargetVisibility(size_t targetIdx) noexcept {
    RecordingSession* sess = GetViewedSession();
    if (!sess || targetIdx >= sess->targets.size()) return;
    // Keep at least one target visible so the chart is never accidentally emptied
    size_t visibleCount = 0;
    for (const auto& t : sess->targets) {
        if (t.visibleInChart) ++visibleCount;
    }
    if (sess->targets[targetIdx].visibleInChart && visibleCount <= 1) {
        return;
    }
    sess->targets[targetIdx].visibleInChart = !sess->targets[targetIdx].visibleInChart;
}

void ResourceRecorder::RecomputeStats(RecordingSession& sess) {
    const size_t nApps = sess.targets.size();
    sess.stats.assign(nApps, AppSeriesStats{});
    if (sess.samples.empty() || nApps == 0) return;

    const double invN = 1.0 / static_cast<double>(sess.samples.size());
    for (size_t a = 0; a < nApps; ++a) {
        AppSeriesStats st{};
        double sumCpu = 0.0, sumMem = 0.0, sumCommit = 0.0, sumDisk = 0.0;
        bool hasFirstRunning = false;
        float minMemRunning = 0.0f;

        for (const auto& tk : sess.samples) {
            if (a >= tk.apps.size()) continue;
            const auto& sp = tk.apps[a];

            sumCpu    += sp.cpuPercent;
            sumMem    += sp.memPrivateMb;
            sumCommit += sp.memCommitMb;
            sumDisk   += sp.diskIoKbPerSec;

            st.cpuCur = sp.cpuPercent;
            if (sp.cpuPercent > st.cpuPeak) {
                st.cpuPeak = sp.cpuPercent;
                st.peakCpuTimeSec = tk.elapsedSec;
            }
            if (sp.memPrivateMb > st.memPeakMb) {
                st.memPeakMb = sp.memPrivateMb;
                st.peakMemTimeSec = tk.elapsedSec;
            }
            if (sp.memCommitMb > st.commitPeakMb) st.commitPeakMb = sp.memCommitMb;
            if (sp.diskIoKbPerSec > st.diskPeakKb) st.diskPeakKb = sp.diskIoKbPerSec;
            if (sp.processCount > st.procPeak) st.procPeak = sp.processCount;
            if (sp.threadCount > st.threadPeak) st.threadPeak = sp.threadCount;
            if (sp.handleCount > st.handlePeak) st.handlePeak = sp.handleCount;

            if (sp.isRunning) {
                ++st.runningSamples;
                if (!hasFirstRunning) {
                    hasFirstRunning = true;
                    st.memFirstMb = sp.memPrivateMb;
                    minMemRunning = sp.memPrivateMb;
                } else if (sp.memPrivateMb < minMemRunning) {
                    minMemRunning = sp.memPrivateMb;
                }
                st.memLastMb = sp.memPrivateMb;
            }
        }

        st.cpuAvg    = static_cast<float>(sumCpu * invN);
        st.memAvgMb  = static_cast<float>(sumMem * invN);
        st.commitAvgMb = static_cast<float>(sumCommit * invN);
        st.diskAvgKb = static_cast<float>(sumDisk * invN);
        st.memMinMb  = hasFirstRunning ? minMemRunning : 0.0f;
        st.memDeltaMb = hasFirstRunning ? (st.memLastMb - st.memFirstMb) : 0.0f;
        sess.stats[a] = st;
    }
}

void ResourceRecorder::LoadPreviewDemoSession(
    const ProcessGroupingEngine& grouper,
    const SystemSnapshot& sys,
    const std::wstring& cpuBrand) {
    draftTargets_.clear();
    history_.clear();
    state_ = RecorderState::Idle;

    // Pick up to 3 top memory groups from current live machine for authentic icons & names
    std::vector<FlatTableRow> topRows;
    grouper.BuildPresentationRows(L"", false, SortColumn::Memory, true, topRows, false);
    const auto& groups = grouper.GetFullGroups();
    for (const auto& r : topRows) {
        if (!r.isGroupHeader || r.groupIndex >= groups.size()) continue;
        const auto& g = groups[r.groupIndex];
        if (g.isBlacklistedHost || g.groupKey.starts_with(L"KERNEL:") || g.iconExePath.empty()) continue;
        if (g.totalPrivateWorkingSet < 20ULL * 1024ULL * 1024ULL) continue;
        AddTarget(g.groupKey, g.displayName, g.iconExePath);
        if (draftTargets_.size() >= 3) break;
    }
    if (draftTargets_.empty()) {
        AddTarget(L"DEMO:chrome", L"Google Chrome", L"");
        AddTarget(L"DEMO:code",   L"Visual Studio Code", L"");
        AddTarget(L"DEMO:node",   L"Node.js Runtime", L"");
    }

    RecordingSession demo{};
    demo.id                 = nextSessionId_++;
    GetLocalTime(&demo.endLocalTime);
    demo.startLocalTime     = demo.endLocalTime;
    {
        FILETIME ftEnd{};
        if (SystemTimeToFileTime(&demo.endLocalTime, &ftEnd)) {
            ULARGE_INTEGER uli{};
            uli.LowPart  = ftEnd.dwLowDateTime;
            uli.HighPart = ftEnd.dwHighDateTime;
            const uint64_t delta100ns = 180ULL * 10000000ULL;
            if (uli.QuadPart > delta100ns) {
                uli.QuadPart -= delta100ns;
                FILETIME ftStart{ uli.LowPart, uli.HighPart };
                FileTimeToSystemTime(&ftStart, &demo.startLocalTime);
            }
        }
    }
    demo.intervalMs         = 1000;
    demo.plannedDurationSec = 180;
    demo.actualDurationSec  = 180.0;
    demo.logicalCoreCount   = sys.logicalCoreCount ? sys.logicalCoreCount : 16;
    demo.sysTotalMemBytes   = sys.memTotalBytes ? sys.memTotalBytes : (32ULL * 1024ULL * 1024ULL * 1024ULL);
    demo.cpuBrand           = cpuBrand.empty() ? L"AMD Ryzen 9 7940HS" : cpuBrand;
    demo.targets            = draftTargets_;

    const uint32_t baseSec = static_cast<uint32_t>(demo.endLocalTime.wHour) * 3600u +
                             static_cast<uint32_t>(demo.endLocalTime.wMinute) * 60u +
                             static_cast<uint32_t>(demo.endLocalTime.wSecond);
    const uint32_t startSec = (baseSec >= 180u) ? (baseSec - 180u) : 0u;

    const size_t N = 181;
    demo.samples.reserve(N);
    for (size_t i = 0; i < N; ++i) {
        const double t = static_cast<double>(i);
        RecordTickSample tk{};
        tk.elapsedSec        = static_cast<float>(t);
        tk.wallClockSecOfDay = (startSec + static_cast<uint32_t>(i)) % 86400u;
        tk.apps.resize(demo.targets.size());

        float sumCpu = 0.0f;
        for (size_t a = 0; a < demo.targets.size(); ++a) {
            auto& sp = tk.apps[a];
            sp.isRunning = 1;
            const double phase = t * (0.07 + 0.025 * static_cast<double>(a)) + static_cast<double>(a) * 1.4;
            const double spike = (i == 42 + a * 35 || i == 43 + a * 35 || i == 118 + a * 18) ? (18.0 - static_cast<double>(a) * 3.5) : 0.0;
            const double baseCpu = (a == 0) ? 9.5 : ((a == 1) ? 5.2 : 2.8);
            sp.cpuPercent = static_cast<float>(std::clamp(baseCpu + std::sin(phase) * 4.2 + std::cos(phase * 2.3) * 2.1 + spike, 0.2, 65.0));
            sumCpu += sp.cpuPercent;

            const double baseMem = (a == 0) ? 620.0 : ((a == 1) ? 390.0 : 185.0);
            const double drift   = (a == 0) ? (t * 0.48) : ((a == 1) ? (std::sin(t * 0.04) * 28.0 + t * 0.12) : (-t * 0.06));
            sp.memPrivateMb = static_cast<float>(std::max(32.0, baseMem + drift + std::sin(phase * 0.8) * 18.0));
            sp.memCommitMb  = sp.memPrivateMb * 1.24f;

            const double ioBurst = (i % 37 == (a * 11 + 5)) ? (12500.0 / static_cast<double>(a + 1)) : 0.0;
            sp.diskIoKbPerSec = static_cast<float>(std::max(0.0, 95.0 + std::abs(std::sin(phase * 1.7)) * 420.0 + ioBurst));
            sp.processCount   = static_cast<uint32_t>((a == 0 ? 14 : (a == 1 ? 8 : 3)) + ((i > 60 && i < 140) ? 2 : 0));
            sp.threadCount    = static_cast<uint32_t>((a == 0 ? 290 : (a == 1 ? 148 : 64)) + static_cast<int>(std::sin(phase) * 16.0) + (i / 18));
            sp.handleCount    = static_cast<uint32_t>((a == 0 ? 5400 : (a == 1 ? 2650 : 980)) + static_cast<int>(t * (a == 0 ? 3.2 : 0.8)));
        }
        tk.sysCpuPercent   = std::clamp(sumCpu + 8.5f + static_cast<float>(std::sin(t * 0.09) * 3.0), 4.0f, 95.0f);
        tk.sysMemPercent   = static_cast<float>(std::clamp(52.0 + t * 0.015, 20.0, 92.0));
        tk.sysMemUsedGb    = static_cast<float>((static_cast<double>(demo.sysTotalMemBytes) / (1024.0 * 1024.0 * 1024.0)) * (tk.sysMemPercent / 100.0));
        tk.sysDiskMbPerSec = 2.4f;
        demo.samples.push_back(std::move(tk));
    }

    RecomputeStats(demo);
    demo.exportedHtmlPath = GetDefaultReportsDirectory(false) + L"\\" + BuildSessionBaseFilename(demo) + L".html";
    demo.exportedPngPath  = GetDefaultReportsDirectory(false) + L"\\" + BuildSessionBaseFilename(demo) + L".png";
    history_.push_back(std::move(demo));
    selectedHistoryIdx_ = 0;
}

std::wstring ResourceRecorder::GetDefaultReportsDirectory(bool ensureDir) {
    std::wstring dir;
    wchar_t buf[MAX_PATH]{};
    DWORD len = GetEnvironmentVariableW(L"USERPROFILE", buf, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        std::wstring docs(buf, len);
        docs += L"\\Documents";
        DWORD attr = GetFileAttributesW(docs.c_str());
        if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) {
            dir = docs + L"\\WinMonitor Reports";
        }
    }
    if (dir.empty()) {
        len = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, MAX_PATH);
        if (len > 0 && len < MAX_PATH) {
            dir.assign(buf, len);
            dir += L"\\WinMonitor";
            if (ensureDir) CreateDirectoryW(dir.c_str(), nullptr);
            dir += L"\\Reports";
        } else {
            wchar_t exePath[MAX_PATH]{};
            GetModuleFileNameW(nullptr, exePath, MAX_PATH);
            dir = exePath;
            size_t pos = dir.find_last_of(L"\\/");
            if (pos != std::wstring::npos) dir.resize(pos);
            dir += L"\\Reports";
        }
    }
    if (ensureDir && !dir.empty()) {
        CreateDirectoryW(dir.c_str(), nullptr);
    }
    return dir;
}

std::wstring ResourceRecorder::BuildSessionBaseFilename(const RecordingSession& sess) {
    wchar_t ts[48]{};
    std::swprintf(ts, 48, L"WinMonitor_%04u%02u%02u_%02u%02u%02u",
                  sess.startLocalTime.wYear, sess.startLocalTime.wMonth, sess.startLocalTime.wDay,
                  sess.startLocalTime.wHour, sess.startLocalTime.wMinute, sess.startLocalTime.wSecond);
    std::wstring name = ts;
    if (!sess.targets.empty()) {
        name += L"_";
        const size_t maxNames = std::min<size_t>(2, sess.targets.size());
        for (size_t i = 0; i < maxNames; ++i) {
            if (i > 0) name += L"+";
            name += SanitizeFileToken(sess.targets[i].displayName, 20);
        }
        if (sess.targets.size() > maxNames) {
            wchar_t more[16]{};
            std::swprintf(more, 16, L"+%zu", sess.targets.size() - maxNames);
            name += more;
        }
    }
    return name;
}

bool ResourceRecorder::ExportCsvReport(const RecordingSession& sess, const std::wstring& outPath) {
    if (sess.samples.empty() || sess.targets.empty() || outPath.empty()) return false;

    std::string out;
    out.reserve(sess.samples.size() * sess.targets.size() * 72 + 512);
    // UTF-8 BOM for seamless Microsoft Excel CJK decoding
    out.append("\xEF\xBB\xBF");
    out.append("Timestamp,ElapsedSec,AppName,Running,CpuPercent,PrivateMemoryMB,CommitMemoryMB,DiskIO_KBps,Processes,Threads,Handles,SystemCpuPercent,SystemMemPercent\r\n");

    std::vector<std::string> appNamesUtf8;
    appNamesUtf8.reserve(sess.targets.size());
    for (const auto& t : sess.targets) {
        appNamesUtf8.push_back(CsvEscapeUtf8(WideToUtf8(t.displayName)));
    }

    char row[512]{};
    for (const auto& tk : sess.samples) {
        uint32_t sDay = tk.wallClockSecOfDay % 86400u;
        uint32_t hh = sDay / 3600u;
        uint32_t mm = (sDay % 3600u) / 60u;
        uint32_t ss = sDay % 60u;

        for (size_t a = 0; a < sess.targets.size() && a < tk.apps.size(); ++a) {
            const auto& sp = tk.apps[a];
            int n = std::snprintf(
                row, sizeof(row),
                "%02u:%02u:%02u,%.1f,%s,%u,%.2f,%.2f,%.2f,%.2f,%u,%u,%u,%.2f,%.2f\r\n",
                hh, mm, ss,
                static_cast<double>(tk.elapsedSec),
                appNamesUtf8[a].c_str(),
                static_cast<unsigned>(sp.isRunning),
                static_cast<double>(sp.cpuPercent),
                static_cast<double>(sp.memPrivateMb),
                static_cast<double>(sp.memCommitMb),
                static_cast<double>(sp.diskIoKbPerSec),
                sp.processCount,
                sp.threadCount,
                sp.handleCount,
                static_cast<double>(tk.sysCpuPercent),
                static_cast<double>(tk.sysMemPercent));
            if (n > 0) {
                out.append(row, static_cast<size_t>(std::min<int>(n, static_cast<int>(sizeof(row) - 1))));
            }
        }
    }

    return WriteUtf8FileExact(outPath, out);
}
