#pragma once

#include "core/common.h"
#include "telemetry/process_grouper.h"
#include <array>

struct RecordTarget {
    std::wstring groupKey;
    std::wstring displayName;
    std::wstring iconExePath;
    uint32_t     colorRgb = 0x2563EB;
    bool         visibleInChart = true;
};

struct AppMetricSample {
    float    cpuPercent     = 0.0f;
    float    memPrivateMb   = 0.0f;
    float    memCommitMb    = 0.0f;
    float    diskIoKbPerSec = 0.0f;
    uint32_t processCount   = 0;
    uint32_t threadCount    = 0;
    uint32_t handleCount    = 0;
    uint8_t  isRunning      = 0;
};

struct RecordTickSample {
    float    elapsedSec        = 0.0f;
    uint32_t wallClockSecOfDay = 0; // 0..86399 local time HH:MM:SS
    float    sysCpuPercent     = 0.0f;
    float    sysMemPercent     = 0.0f;
    float    sysMemUsedGb      = 0.0f;
    float    sysDiskMbPerSec   = 0.0f;
    std::vector<AppMetricSample> apps;
};

struct AppSeriesStats {
    float    cpuAvg         = 0.0f;
    float    cpuPeak        = 0.0f;
    float    cpuCur         = 0.0f;
    float    peakCpuTimeSec = 0.0f;

    float    memAvgMb       = 0.0f;
    float    memPeakMb      = 0.0f;
    float    memMinMb       = 0.0f;
    float    memFirstMb     = 0.0f;
    float    memLastMb      = 0.0f;
    float    memDeltaMb     = 0.0f;
    float    peakMemTimeSec = 0.0f;

    float    commitAvgMb    = 0.0f;
    float    commitPeakMb   = 0.0f;

    float    diskAvgKb      = 0.0f;
    float    diskPeakKb     = 0.0f;

    uint32_t procPeak       = 0;
    uint32_t threadPeak     = 0;
    uint32_t handlePeak     = 0;
    uint32_t runningSamples = 0;
};

struct RecordingSession {
    uint32_t     id                 = 0;
    SYSTEMTIME   startLocalTime{};
    SYSTEMTIME   endLocalTime{};
    uint32_t     intervalMs         = 1000;
    uint32_t     plannedDurationSec = 0; // 0 = unlimited / manual stop
    double       actualDurationSec  = 0.0;
    uint32_t     logicalCoreCount   = 0;
    uint64_t     sysTotalMemBytes   = 0;
    std::wstring cpuBrand;

    std::vector<RecordTarget>     targets;
    std::vector<RecordTickSample> samples;
    std::vector<AppSeriesStats>   stats;

    std::wstring exportedHtmlPath;
    std::wstring exportedPngPath;
    std::wstring exportedCsvPath;
};

enum class RecorderState : uint8_t {
    Idle = 0,
    Recording = 1,
    Paused = 2
};

enum class RecorderChartFocus : uint8_t {
    Grid2x2 = 0,
    Cpu     = 1,
    Memory  = 2,
    DiskIo  = 3,
    System  = 4 // 4th panel: Commit / Threads / Handles / Processes
};

enum class RecorderFourthMetric : uint8_t {
    Commit    = 0,
    Threads   = 1,
    Handles   = 2,
    Processes = 3
};

class ResourceRecorder {
public:
    static constexpr size_t   kMaxTargets          = 8;
    static constexpr size_t   kMaxHistorySessions  = 12;
    static constexpr size_t   kMaxSamplesPerSession = 14400; // 4 hours @ 1s

    ResourceRecorder() = default;

    // Draft target management (apps to track in next recording)
    bool AddTarget(const std::wstring& groupKey, const std::wstring& displayName, const std::wstring& iconExePath);
    bool RemoveTarget(const std::wstring& groupKey);
    bool ToggleTarget(const std::wstring& groupKey, const std::wstring& displayName, const std::wstring& iconExePath);
    void ClearTargets();
    bool HasTarget(const std::wstring& groupKey) const noexcept;
    size_t ImportFromPinned(const ProcessGroupingEngine& grouper);
    const std::vector<RecordTarget>& GetDraftTargets() const noexcept { return draftTargets_; }

    // Recording configuration
    void SetIntervalMs(uint32_t ms) noexcept;
    uint32_t GetIntervalMs() const noexcept { return intervalMs_; }
    void SetPlannedDurationSec(uint32_t sec) noexcept { plannedDurationSec_ = sec; }
    uint32_t GetPlannedDurationSec() const noexcept { return plannedDurationSec_; }

    // Lifecycle
    bool StartRecording(
        const ProcessGroupingEngine& grouper,
        const SystemSnapshot& sys,
        const std::wstring& cpuBrand,
        uint64_t nowTickMs);
    void TogglePause(uint64_t nowTickMs);
    bool StopRecording(uint64_t nowTickMs);

    // Returns true if planned duration was reached and recording automatically stopped
    bool OnTelemetryTick(
        const ProcessGroupingEngine& grouper,
        const SystemSnapshot& sys,
        uint64_t nowTickMs);

    RecorderState GetState() const noexcept { return state_; }
    bool IsActive() const noexcept { return state_ == RecorderState::Recording || state_ == RecorderState::Paused; }
    bool IsRecording() const noexcept { return state_ == RecorderState::Recording; }
    bool IsPaused() const noexcept { return state_ == RecorderState::Paused; }
    double GetActiveElapsedSec(uint64_t nowTickMs) const noexcept;

    // Session viewing & history
    RecordingSession* GetViewedSession() noexcept;
    const RecordingSession* GetViewedSession() const noexcept;
    const std::vector<RecordingSession>& GetHistorySessions() const noexcept { return history_; }
    int GetSelectedHistoryIndex() const noexcept { return selectedHistoryIdx_; }
    void SelectHistorySession(int idx) noexcept;
    void ClearViewedSelection() noexcept { selectedHistoryIdx_ = -1; }
    void DeleteHistorySession(int idx);

    // Toggle series visibility on the currently viewed session
    void ToggleViewedTargetVisibility(size_t targetIdx) noexcept;

    // Recompute summary statistics for a session
    static void RecomputeStats(RecordingSession& sess);

    // Populate a synthetic demo session for --preview visual verification
    void LoadPreviewDemoSession(const ProcessGroupingEngine& grouper, const SystemSnapshot& sys, const std::wstring& cpuBrand);

    // Color palette helpers
    static uint32_t SeriesColorRgb(size_t idx, bool isDark) noexcept;
    static D2D1_COLOR_F SeriesColorD2D(size_t idx, bool isDark, float alpha = 1.0f) noexcept;
    static std::wstring FormatElapsedShort(double sec);
    static std::wstring FormatWallClock(uint32_t secOfDay);
    static std::wstring FormatSessionTimestamp(const SYSTEMTIME& st);

    // Report file helpers & exporters (zero external dependencies!)
    static std::wstring GetDefaultReportsDirectory(bool ensureDir = false);
    static std::wstring BuildSessionBaseFilename(const RecordingSession& sess);

    static bool ExportHtmlReport(const RecordingSession& sess, const std::wstring& outPath, bool darkTheme);
    static bool ExportCsvReport(const RecordingSession& sess, const std::wstring& outPath);
    static bool ExportPngChartReport(
        ID2D1Factory* d2dFactory,
        IDWriteFactory* dwriteFactory,
        const ThemePalette& theme,
        const RecordingSession& sess,
        const std::wstring& outPath);

private:
    void CaptureSamplePoint(
        const ProcessGroupingEngine& grouper,
        const SystemSnapshot& sys,
        double elapsedSec);
    uint32_t PickNextColorRgb() const noexcept;

private:
    std::vector<RecordTarget> draftTargets_;
    uint32_t intervalMs_         = 1000;
    uint32_t plannedDurationSec_ = 0;

    RecorderState    state_              = RecorderState::Idle;
    RecordingSession activeSession_{};
    uint32_t         nextSessionId_      = 1;
    uint64_t         recordStartTickMs_  = 0;
    uint64_t         pauseStartTickMs_   = 0;
    uint64_t         accumulatedPauseMs_ = 0;
    uint64_t         lastSampleTickMs_   = 0;

    std::vector<RecordingSession> history_;
    int selectedHistoryIdx_ = -1;
};
