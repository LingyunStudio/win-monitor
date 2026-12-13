#pragma once

#include "telemetry/nt_queries.h"
#include <unordered_set>

enum class GroupLayerOrigin : uint8_t {
    Package       = 1, // Layer 1: PackageFamilyName / AUMID
    ProcessTree   = 2, // Layer 2: Creation-time verified parent-child process tree
    HostIsolated  = 3, // Layer 3: Public host blacklist + cmdline attribution
    SameExePath   = 4, // Layer 4: Non-blacklisted same executable path fallback
};

enum class SortColumn : uint8_t {
    Name = 0,
    Pid,
    Cpu,
    Memory,
    DiskIo,
    Threads,
    Handles,
    Commit
};

struct ProcessMemberNode {
    uint32_t pid = 0;
    uint32_t parentPid = 0;
    int64_t  createTime = 0;
    uint32_t treeDepth = 0;         // Indentation depth inside group tree
    bool     isLastSibling = false;
    bool     isGroupMain = false;

    std::wstring imageName;
    const ProcessStaticMeta* meta = nullptr; // Zero-copy pointer into collector static cache!
    std::wstring hostAppName;   // Calling host app name for WebView/WebView2 processes
    std::wstring hostIconPath;  // Calling host executable path for icon display
    bool         isWebView = false;

    double   cpuPercent = 0.0;
    uint64_t privateWorkingSet = 0;
    uint64_t workingSet = 0;
    uint64_t commitBytes = 0;
    double   ioBytesPerSec = 0.0;
    uint32_t threadCount = 0;
    uint32_t handleCount = 0;

    std::wstring_view FullPath() const noexcept {
        return meta ? std::wstring_view(meta->fullPath) : std::wstring_view{};
    }
    std::wstring_view FriendlyName() const noexcept {
        return meta ? std::wstring_view(meta->friendlyAppName) : std::wstring_view{};
    }
    std::wstring_view CommandLine() const noexcept {
        return meta ? std::wstring_view(meta->commandLine) : std::wstring_view{};
    }
    std::wstring_view RoleLabel() const noexcept {
        if (meta && !meta->roleLabel.empty()) return meta->roleLabel;
        if (isGroupMain) return L"主进程";
        return {};
    }
};

// Full background group node — ALWAYS maintains 100% real totals across ALL member processes
struct ProcessGroupNode {
    std::wstring     groupKey;
    std::wstring     displayName;
    std::wstring     subtitle;
    std::wstring     iconExePath;
    std::wstring     webViewExePath;     // msedgewebview2.exe path (for mini corner badge on standalone WebView groups)
    std::wstring     packageFamilyName;
    GroupLayerOrigin origin = GroupLayerOrigin::SameExePath;
    bool             isBlacklistedHost = false;
    bool             isWebViewGroup = false;
    uint32_t         representativePid = 0;

    // Full-group REAL totals (across all Y processes in members)
    uint32_t totalProcessCount = 0;
    double   totalCpuPercent = 0.0;
    uint64_t totalPrivateWorkingSet = 0;
    uint64_t totalWorkingSet = 0;
    uint64_t totalCommitBytes = 0;
    double   totalIoBytesPerSec = 0.0;
    uint32_t totalThreads = 0;
    uint32_t totalHandles = 0;

    std::vector<ProcessMemberNode> members;
};

// Zero-string-copy presentation-layer flattened row for virtualized Direct2D table rendering!
struct FlatTableRow {
    bool     isGroupHeader = true;
    bool     isFlatDetail = false;  // True in Task Manager Flat Details view mode
    size_t   groupIndex = 0;        // Index in fullGroups (use fullGroups[groupIndex].groupKey — ZERO string copies!)
    size_t   memberIndex = 0;       // Valid when !isGroupHeader || isFlatDetail

    bool     isExpanded = false;
    bool     isWatched = false;     // Pinned ("钉选")
    bool     hasFilterBadge = false;
    uint32_t visibleMatchCount = 0; // X in "显示 X / 共 Y 项"
    uint32_t totalMemberCount = 0;  // Y in "显示 X / 共 Y 项"
};

// Pinned ("钉选") target snapshot for Floating Overlay Window
struct WatchedAppItem {
    std::wstring groupKey;
    std::wstring displayName;
    std::wstring iconExePath;
    bool         isRunning = false;
    uint32_t     processCount = 0;
    uint32_t     representativePid = 0;
    double       cpuPercent = 0.0;
    uint64_t     privateWorkingSet = 0;
    double       ioBytesPerSec = 0.0;
};

class ProcessGroupingEngine {
public:
    ProcessGroupingEngine() = default;

    // Step 1: Rebuild full background group tree from raw process samples (unfiltered, exact full totals)
    void UpdateFullTree(
        const std::vector<RawProcessSample>& rawProcs,
        const NtTelemetryCollector& collector);

    // Step 2: Build presentation-layer rows (supports Smart Grouped Tree AND Flat Details Mode)
    void BuildPresentationRows(
        std::wstring_view searchQuery,
        bool onlyWatched,
        SortColumn sortCol,
        bool sortDescending,
        std::vector<FlatTableRow>& outRows,
        bool flatDetailsMode = false) const;

    // Pinned ("钉选") management
    bool IsGroupWatched(const std::wstring& groupKey) const;
    void ToggleWatchGroup(const std::wstring& groupKey);
    void AddWatchGroup(const std::wstring& groupKey);
    void RemoveWatchGroup(const std::wstring& groupKey);
    void ClearWatchedGroups();
    size_t GetWatchedCount() const noexcept { return watchedOrder_.size(); }

    // Collects live aggregated stats for all pinned apps (in user-pinned order)
    void CollectWatchedSnapshots(std::vector<WatchedAppItem>& outItems) const;

    // Expand / Collapse state
    bool IsGroupExpanded(const std::wstring& groupKey) const;
    void ToggleExpandGroup(const std::wstring& groupKey);
    void ExpandAll();
    void CollapseAll();

    // Release temporary scratch memory when main window hides to tray
    void TrimTransientMemory();

    const std::vector<ProcessGroupNode>& GetFullGroups() const noexcept { return fullGroups_; }
    const ProcessGroupNode* FindGroupByKey(const std::wstring& groupKey) const noexcept;
    const std::wstring& GetRowGroupKey(const FlatTableRow& row) const noexcept {
        static const std::wstring kEmpty;
        return (row.groupIndex < fullGroups_.size()) ? fullGroups_[row.groupIndex].groupKey : kEmpty;
    }

    static bool IsCutoffProcess(std::wstring_view imageName, uint32_t pid) noexcept;
    static bool IsBlacklistedPublicHost(std::wstring_view imageName) noexcept;
    static bool IsWebViewProcess(std::wstring_view imageName) noexcept;

private:
    static std::vector<std::wstring> SplitSearchKeywords(std::wstring_view query);
    static bool MatchesAnyKeyword(const ProcessMemberNode& m, const std::vector<std::wstring>& keywords);
    static bool GroupHeaderMatchesAnyKeyword(const ProcessGroupNode& g, const std::vector<std::wstring>& keywords);
    static std::wstring PrettifyPackageName(std::wstring_view pfn);

private:
    std::vector<ProcessGroupNode> fullGroups_;
    std::unordered_map<std::wstring, size_t> groupKeyToIndex_;

    // Reusable scratch containers to prevent per-tick heap churn/fragmentation
    struct HostExeCandidate {
        std::wstring groupKey;
        std::wstring fullPath;
        std::wstring displayName;
        bool ambiguous = false;
        bool pathAmbiguous = false;
    };
    struct ProcAssignment {
        std::wstring groupKey;
        GroupLayerOrigin origin = GroupLayerOrigin::SameExePath;
        size_t rootProcIdx = 0;
        int32_t validParentIdx = -1;
        int32_t attributedHostIdx = -1;
    };
    std::unordered_map<uint32_t, size_t> pidToIdxScratch_;
    std::vector<const ProcessStaticMeta*> metasScratch_;
    std::unordered_map<std::wstring, HostExeCandidate> exeCandScratch_;
    std::vector<ProcAssignment> assignsScratch_;
    std::vector<std::vector<size_t>> bucketsScratch_;

    std::unordered_set<std::wstring> expandedGroups_;

    struct SavedWatchEntry {
        std::wstring groupKey;
        std::wstring lastDisplayName;
        std::wstring lastIconPath;
    };
    std::vector<SavedWatchEntry> watchedOrder_;
    std::unordered_set<std::wstring> watchedSet_;
};
