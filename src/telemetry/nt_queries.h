#pragma once

#include "core/common.h"
#include <unordered_map>

struct RawProcessSample {
    uint32_t pid = 0;
    uint32_t parentPid = 0;
    uint32_t sessionId = 0;
    uint32_t threadCount = 0;
    uint32_t handleCount = 0;
    int64_t  createTime = 0;            // 100ns FILETIME ticks
    uint64_t userTime = 0;              // 100ns ticks
    uint64_t kernelTime = 0;            // 100ns ticks
    uint64_t cycleTime = 0;             // CPU hardware cycles
    uint64_t privateWorkingSet = 0;     // Exact Task Manager "Memory (Active Private Working Set)"
    uint64_t workingSet = 0;            // Total Working Set
    uint64_t commitBytes = 0;           // PrivatePageCount (Commit size in bytes)
    uint64_t ioReadBytes = 0;
    uint64_t ioWriteBytes = 0;
    uint64_t ioOtherBytes = 0;

    // Calculated deltas for current tick
    double   cpuPercent = 0.0;
    double   ioBytesPerSec = 0.0;

    std::wstring imageName;
};

// Cached static metadata per unique (PID, CreateTime) instance — queried ONLY ONCE
struct ProcessStaticMeta {
    uint32_t pid = 0;
    int64_t  createTime = 0;
    std::wstring fullPath;
    std::wstring friendlyAppName;       // VersionInfo FileDescription
    std::wstring packageFamilyName;     // Layer 1: PackageFamilyName
    std::wstring aumid;                 // Layer 1: ApplicationUserModelId
    std::wstring commandLine;           // Compact command line (truncated safely to save RAM)
    std::wstring roleLabel;             // Layer 3: GPU 进程 / 呈现器 / 实用工具 / 服务名 / COM宿主
    std::wstring attributedHostExe;     // Layer 3: --webview-exe-name=...
    std::wstring attributedPfn;         // Layer 3: extracted from --user-data-dir=...\Packages\<PFN>\...
    std::wstring webviewUserDataTag;    // Layer 3: disambiguator for standalone WebView2 hosts
    uint32_t     attributedHostPid = 0; // Layer 3: --mojo-named-platform-channel-pipe=<HostPid>....
    std::wstring attributedHostPath;    // Layer 3: resolved host .exe path on disk (for icon & friendly name)
    std::wstring attributedHostName;    // Layer 3: resolved host display name (PE FileDescription / folder / stem)
    std::wstring serviceNames;          // Service short/display names if hosted in svchost/service
};

struct DiskDriveSnapshot {
    uint32_t     driveIndex = 0;
    std::wstring driveLetters;        // e.g. L"C:" or L"D:, E:"
    std::wstring modelName;           // e.g. L"Samsung SSD 980 PRO"
    double       readBytesPerSec = 0.0;
    double       writeBytesPerSec = 0.0;
    double       activePercent = 0.0; // 0..100%
};

struct SystemSnapshot {
    double   totalCpuPercent = 0.0;
    double   kernelCpuPercent = 0.0;
    uint32_t logicalCoreCount = 0;
    std::vector<double> perCoreCpuPercent;

    uint64_t memTotalBytes = 0;
    uint64_t memUsedBytes = 0;
    uint64_t memAvailBytes = 0;
    double   memUsagePercent = 0.0;
    uint64_t commitTotalBytes = 0;
    uint64_t commitLimitBytes = 0;
    uint64_t cachedBytes = 0;
    uint64_t pagedPoolBytes = 0;
    uint64_t nonPagedPoolBytes = 0;

    double   diskReadBytesPerSec = 0.0;
    double   diskWriteBytesPerSec = 0.0;
    std::vector<DiskDriveSnapshot> disks;

    double   netRecvBytesPerSec = 0.0;
    double   netSendBytesPerSec = 0.0;

    bool         gpuAvailable = false;
    std::wstring gpuName;
    double       gpuUsagePercent = 0.0;
    uint64_t     gpuVramUsedBytes = 0;
    uint64_t     gpuVramTotalBytes = 0;

    uint32_t totalProcesses = 0;
    uint32_t totalThreads = 0;
    uint32_t totalHandles = 0;
    uint64_t uptimeSeconds = 0;

    uint64_t selfPrivateWorkingSet = 0;

    // Reset scalar fields while preserving vector/string capacities to eliminate per-tick heap churn
    void ResetValues() noexcept {
        totalCpuPercent = 0.0;
        kernelCpuPercent = 0.0;
        logicalCoreCount = 0;
        perCoreCpuPercent.clear();
        memTotalBytes = memUsedBytes = memAvailBytes = 0;
        memUsagePercent = 0.0;
        commitTotalBytes = commitLimitBytes = cachedBytes = pagedPoolBytes = nonPagedPoolBytes = 0;
        diskReadBytesPerSec = diskWriteBytesPerSec = 0.0;
        disks.clear();
        netRecvBytesPerSec = netSendBytesPerSec = 0.0;
        gpuAvailable = false;
        gpuName.clear();
        gpuUsagePercent = 0.0;
        gpuVramUsedBytes = gpuVramTotalBytes = 0;
        totalProcesses = totalThreads = totalHandles = 0;
        uptimeSeconds = 0;
        selfPrivateWorkingSet = 0;
    }
};

// Task Manager "Services" tab item (lazy-loaded on demand)
struct WindowsServiceItem {
    std::wstring serviceName;
    std::wstring displayName;
    uint32_t     pid = 0;
    uint32_t     currentState = 0; // SERVICE_RUNNING, SERVICE_STOPPED, etc.
};

// Task Manager "Startup Apps" tab item (lazy-loaded on demand)
struct StartupAppItem {
    std::wstring name;
    std::wstring command;
    std::wstring exePath;
    bool         isMachineScope = false; // HKLM vs HKCU
    bool         isEnabled = true;
};

struct ProcInstanceKey {
    uint32_t pid = 0;
    int64_t  createTime = 0;

    bool operator==(const ProcInstanceKey& o) const noexcept {
        return pid == o.pid && createTime == o.createTime;
    }
};

struct ProcInstanceKeyHash {
    size_t operator()(const ProcInstanceKey& k) const noexcept {
        uint64_t h = (static_cast<uint64_t>(k.pid) * 11400714819323198485ULL) ^
                     static_cast<uint64_t>(k.createTime);
        h ^= (h >> 33);
        h *= 0xff51afd7ed558ccdULL;
        h ^= (h >> 33);
        return static_cast<size_t>(h);
    }
};

class NtTelemetryCollector {
public:
    NtTelemetryCollector();
    ~NtTelemetryCollector();

    // Full system + process snapshot
    void Collect(std::vector<RawProcessSample>& outProcesses, SystemSnapshot& outSystem);

    // Ultra-lightweight system-only snapshot (skips process enumeration when main window hidden & 0 pinned apps)
    void CollectSystemOnly(SystemSnapshot& outSystem);

    // Release temporary/oversized buffers when main window is hidden (and process caches when not needed)
    void TrimTransientMemory(bool releaseProcessCaches = false);
    bool HasPrevProcSample() const noexcept { return hasPrevProcSample_; }

    // Looks up cached static metadata for (pid, createTime)
    const ProcessStaticMeta* GetStaticMeta(uint32_t pid, int64_t createTime) const noexcept;

    const std::wstring& GetCpuBrandString() const noexcept { return cpuBrand_; }

    // Task Manager power actions & tabs (on-demand, zero background RAM overhead)
    static bool QueryWindowsServices(std::vector<WindowsServiceItem>& outServices);
    static bool QueryRestartableServicesForPids(const std::vector<uint32_t>& pids, std::vector<std::wstring>& outServiceNames);
    static bool ControlWindowsService(const std::wstring& serviceName, bool start, bool restart = false);
    static bool RestartExplorerProcessSafe(const std::vector<uint32_t>& targetPids);

    static bool QueryStartupApps(std::vector<StartupAppItem>& outApps);
    static bool SetStartupAppEnabled(const StartupAppItem& item, bool enable);

    static DWORD GetProcessPriorityClassSafe(uint32_t pid) noexcept;
    static bool  SetProcessPriorityClassSafe(uint32_t pid, DWORD priorityClass) noexcept;
    static bool  GetProcessEcoModeSafe(uint32_t pid) noexcept;
    static bool  SetProcessEcoModeSafe(uint32_t pid, bool enable) noexcept;
    static bool  SuspendOrResumeProcessSafe(uint32_t pid, bool suspend) noexcept;
    static bool  IsCriticalSystemProcess(std::wstring_view imageName, uint32_t pid) noexcept;
    static uint64_t QuerySelfPrivateWorkingSet() noexcept;

private:
    void InitNtApis();
    void InitVolumeMap();
    void InitCpuBrand();
    void InitDiskDrives();
    void InitGpuAdapters();
    void SampleSystemCoreMetrics(double& outDtSec, uint64_t& outTotalSysTimeDelta, SystemSnapshot& outSystem);
    std::wstring NormalizeNtPath(std::wstring_view rawPath) const;
    std::wstring LookupExeDescription(const std::wstring& fullPath);
    std::wstring LookupComAppIdName(const std::wstring& guidStr);
    void RefreshServicePidMapIfNeeded(uint64_t nowTickMs);
    void PopulateStaticMetaOnce(const RawProcessSample& proc, ProcessStaticMeta& meta);
    static void ParseCommandLineAttribution(std::wstring_view imageName, std::wstring_view cmdLine, ProcessStaticMeta& meta);

    void SampleDiskIo(double dtSec, double fallbackProcIoRate, SystemSnapshot& outSystem);
    void SampleNetworkIo(double dtSec, SystemSnapshot& outSystem);
    void SampleGpuMetrics(double dtSec, SystemSnapshot& outSystem);

private:
    std::vector<uint8_t> spiBuffer_;

    struct PrevProcCounters {
        uint64_t userTime = 0;
        uint64_t kernelTime = 0;
        uint64_t cycleTime = 0;
        uint64_t ioTransferBytes = 0;
    };
    std::unordered_map<ProcInstanceKey, PrevProcCounters, ProcInstanceKeyHash> prevProcMap_;
    std::unordered_map<ProcInstanceKey, PrevProcCounters, ProcInstanceKeyHash> nextProcMapScratch_;
    std::unordered_map<ProcInstanceKey, ProcessStaticMeta, ProcInstanceKeyHash> staticMetaMap_;

    // Bounded caches for executable descriptions & COM AppIDs
    std::unordered_map<std::wstring, std::wstring> exeDescCache_;
    std::unordered_map<std::wstring, std::wstring> comGuidCache_;

    // PID -> service names cache
    std::unordered_map<uint32_t, std::wstring> servicePidMap_;
    uint64_t lastServiceRefreshMs_ = 0;

    // NT device prefix (\Device\HarddiskVolumeX) -> DOS drive (C:)
    struct VolumeEntry {
        std::wstring devicePrefix;
        std::wstring driveLetter;
    };
    std::vector<VolumeEntry> volumeMap_;

    // Previous per-core CPU performance counters
    struct CoreCounters {
        int64_t idle = 0;
        int64_t kernel = 0;
        int64_t user = 0;
    };
    std::vector<CoreCounters> prevCores_;
    uint64_t prevSampleQpc_ = 0;
    uint64_t qpcFreq_ = 1;
    bool hasPrevSample_ = false;
    bool hasPrevProcSample_ = false;

    // Disk physical handles & previous counters (multi-drive aware)
    struct DiskDriveState {
        uint32_t     driveIndex = 0;
        std::wstring driveLetters;
        std::wstring modelName;
        HANDLE  handle = INVALID_HANDLE_VALUE;
        int64_t bytesRead = 0;
        int64_t bytesWritten = 0;
        int64_t idleTime = 0;
        bool    valid = false;
    };
    std::vector<DiskDriveState> diskDrives_;

    // GPU adapters (D3DKMTQueryStatistics from gdi32.dll — Task-Manager-exact system-wide GPU & VRAM, 0 extra DLLs!)
    struct GpuAdapterState {
        LUID         luid{};
        std::wstring name;
        uint64_t     dedicatedVramBytes = 0;
        uint64_t     sharedMemBytes = 0;
        uint32_t     nodeCount = 0;
        uint32_t     segmentCount = 0;
        std::vector<int64_t> prevNodeRunTime;
        bool         hasPrevRun = false;
    };
    std::vector<GpuAdapterState> gpuAdapters_;
    bool gpuInitialized_ = false;

    struct CycleFallbackRef {
        size_t index;
        uint64_t cycleDelta;
    };
    std::vector<CycleFallbackRef> subTickProcsScratch_;

    // Network per-interface LUID previous octets (reusable scratch map)
    struct NicCounters {
        uint64_t inOctets = 0;
        uint64_t outOctets = 0;
    };
    std::unordered_map<uint64_t, NicCounters> prevNicMap_;
    std::unordered_map<uint64_t, NicCounters> curNicScratch_;
    bool hasPrevNic_ = false;

    std::wstring cpuBrand_;
};
