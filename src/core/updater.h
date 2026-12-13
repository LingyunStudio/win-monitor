#pragma once

#include "core/common.h"
#include <atomic>
#include <functional>
#include <memory>

enum class UpdatePhase : uint8_t {
    Idle = 0,
    Checking,
    UpToDate,
    Available,
    Downloading,
    ReadyToRestart,
    Failed
};

enum class UpdateError : uint8_t {
    None = 0,
    NetworkFailed,
    NoReleaseYet,
    InvalidPayload,
    WriteFailed
};

struct UpdateStatus {
    UpdatePhase  phase = UpdatePhase::Idle;
    UpdateError  error = UpdateError::None;
    bool         usedSystemProxy = false;
    std::wstring currentVersion;
    std::wstring latestTag;
    std::wstring downloadUrl;
    std::wstring releaseHtmlUrl;
    std::wstring releaseNotes;   // Raw Markdown body of the latest GitHub release (may be empty)
    uint64_t     assetSizeBytes = 0;
    uint64_t     downloadedBytes = 0;
    int          progressPercent = 0; // 0..100
};

class AppUpdater {
public:
    AppUpdater();
    ~AppUpdater();

    AppUpdater(const AppUpdater&) = delete;
    AppUpdater& operator=(const AppUpdater&) = delete;

    // Set callback invoked on worker thread whenever status changes (caller posts message to UI HWND)
    void SetNotifyCallback(std::function<void()> cb);

    // Asynchronous check against GitHub Releases API (prefers system proxy, falls back to direct)
    void CheckForUpdatesAsync(bool silent = false);

    // Asynchronous download + PE validation + atomic self-replace & relaunch
    void DownloadAndApplyAsync(std::function<void()> onReadyToExitApp);

    // Thread-safe snapshot for UI rendering
    UpdateStatus GetStatus() const;

    // Used only by offline --preview renderer to visually inspect the update + release notes UI
    void SetPreviewStatus(const UpdateStatus& st);

    // Synchronous probe used by CLI --check-update verification
    static UpdateStatus CheckForUpdatesSync();

    // Cleanup leftover .old binary from previous atomic update
    static void CleanupPreviousUpdateArtifact() noexcept;

    // Semantic version comparison: returns >0 if remote > current, 0 if equal, <0 if remote < current
    static int CompareVersions(std::wstring_view remoteTag, std::wstring_view currentVer) noexcept;

private:
    struct SharedState {
        mutable SRWLOCK lock = SRWLOCK_INIT;
        UpdateStatus status{};
        std::function<void()> notifyCb;
        std::atomic<bool> cancel{ false };
        void* activeHttpSession = nullptr; // HINTERNET closed on cancel for instant exit!

        void PublishStatus(const UpdateStatus& st);
        void SetActiveHttpSession(void* hSession) noexcept;
        bool TakeActiveHttpSession(void* hSession) noexcept;
    };

    void CancelAndJoin();

    std::shared_ptr<SharedState> state_;
    HANDLE workerThread_ = nullptr;
};
