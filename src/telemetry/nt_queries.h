#pragma once

#include "core/common.h"
#include <memory>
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

// Rare UWP / WebView2 / Service attribution fields allocated ONLY for the ~15% of processes that carry them
struct ProcessExtendedMeta {
    std::wstring packageFamilyName;     // Layer 1: PackageFamilyName
    std::wstring aumid;                 // Layer 1: ApplicationUserModelId
    std::wstring attributedHostExe;     // Layer 3: --webview-exe-name=...
    std::wstring attributedHostLower;   // Layer 3: pre-lowercased --webview-exe-name
    std::wstring attributedPfn;         // Layer 3: extracted from --user-data-dir=...\Packages\<PFN>\...
    std::wstring attributedPfnGroupKey; // Layer 3: precomputed "PFN:<lower>"
    std::wstring webviewUserDataTag;    // Layer 3: disambiguator for standalone WebView2 hosts
    std::wstring attributedHostPath;    // Layer 3: resolved host .exe path on disk (for icon & friendly name)
    std::wstring attributedHostName;    // Layer 3: resolved host display name (PE FileDescription / folder / stem)
    std::wstring serviceNames;          // Service short/display names if hosted in svchost/service
    uint32_t     attributedHostPid = 0; // Layer 3: --mojo-named-platform-channel-pipe=<HostPid>....
};

// Cached static metadata per unique (PID, CreateTime) instance — queried ONLY ONCE
struct ProcessStaticMeta {
    uint32_t pid = 0;
    int64_t  createTime = 0;
    std::wstring fullPath;
    std::wstring friendlyAppName;       // VersionInfo FileDescription
    std::wstring commandLine;           // Compact command line (truncated safely to save RAM)
    std::wstring roleLabel;             // Layer 3: GPU 进程 / 呈现器 / 实用工具 / 服务名 / COM宿主
    std::wstring cachedGroupKey;        // Precomputed once: "PFN:..." / "AUMID:..." / "PATH:..."
    std::wstring lowerImageName;        // Precomputed once: ToLowerW(imageName)
    uint8_t      cachedGroupOrigin = 0; // 1 = Package (PFN/AUMID), 4 = Path, 0 = None
    std::unique_ptr<ProcessExtendedMeta> ext;

    ProcessExtendedMeta& EnsureExt() {
        if (!ext) ext = std::make_unique<ProcessExtendedMeta>();
        return *ext;
    }
    std::wstring_view PackageFamilyName() const noexcept { return ext ? std::wstring_view(ext->packageFamilyName) : std::wstring_view{}; }
    std::wstring_view Aumid() const noexcept { return ext ? std::wstring_view(ext->aumid) : std::wstring_view{}; }
    std::wstring_view AttributedHostExe() const noexcept { return ext ? std::wstring_view(ext->attributedHostExe) : std::wstring_view{}; }
    std::wstring_view AttributedHostLower() const noexcept { return ext ? std::wstring_view(ext->attributedHostLower) : std::wstring_view{}; }
    std::wstring_view AttributedPfn() const noexcept { return ext ? std::wstring_view(ext->attributedPfn) : std::wstring_view{}; }
    std::wstring_view AttributedPfnGroupKey() const noexcept { return ext ? std::wstring_view(ext->attributedPfnGroupKey) : std::wstring_view{}; }
    std::wstring_view WebviewUserDataTag() const noexcept { return ext ? std::wstring_view(ext->webviewUserDataTag) : std::wstring_view{}; }
    std::wstring_view AttributedHostPath() const noexcept { return ext ? std::wstring_view(ext->attributedHostPath) : std::wstring_view{}; }
    std::wstring_view AttributedHostName() const noexcept { return ext ? std::wstring_view(ext->attributedHostName) : std::wstring_view{}; }
    std::wstring_view ServiceNames() const noexcept { return ext ? std::wstring_view(ext->serviceNames) : std::wstring_view{}; }
    uint32_t AttributedHostPid() const noexcept { return ext ? ext->attributedHostPid : 0; }
};

struct CpuStaticSpecs {
    uint32_t baseSpeedMhz = 0;
    uint32_t sockets = 1;
    uint32_t physicalCores = 1;
    uint32_t logicalProcessors = 1;
    bool     virtualizationEnabled = false;
    uint64_t l1CacheBytes = 0;
    uint64_t l2CacheBytes = 0;
    uint64_t l3CacheBytes = 0;
};

struct MemoryStaticSpecs {
    uint32_t     speedMts = 0;
    uint32_t     slotsUsed = 0;
    uint32_t     slotsTotal = 0;
    std::wstring formFactor;
    uint64_t     hardwareReservedBytes = 0;
};

struct DiskDriveSnapshot {
    uint32_t     driveIndex = 0;
    std::wstring driveLetters;        // e.g. L"C:" or L"D:, E:"
    std::wstring modelName;           // e.g. L"Samsung SSD 980 PRO"
    std::wstring mediaTypeTag;        // e.g. L"SSD (NVMe)", L"SSD", L"HDD", L"USB"
    uint64_t     capacityBytes = 0;
    uint64_t     formattedBytes = 0;
    double       readBytesPerSec = 0.0;
    double       writeBytesPerSec = 0.0;
    double       activePercent = 0.0; // 0..100%
    double       avgResponseMs = 0.0;
    bool         isSystemDisk = false;
    bool         hasPageFile = false;
};

struct NetAdapterSnapshot {
    uint64_t     luid = 0;
    std::wstring friendlyName;        // e.g. L"以太网", L"WLAN"
    std::wstring description;         // e.g. L"Realtek Gaming 2.5GbE Family Controller"
    bool         isWifi = false;
    uint64_t     linkSpeedBps = 0;
    std::wstring ipv4Address;
    std::wstring ipv6Address;
    std::wstring macAddress;
    double       recvBytesPerSec = 0.0;
    double       sendBytesPerSec = 0.0;
};

struct GpuAdapterSnapshot {
    uint32_t     adapterIndex = 0;
    std::wstring name;
    std::wstring driverVersion;
    double       usagePercent = 0.0;
    uint64_t     dedicatedUsedBytes = 0;
    uint64_t     dedicatedTotalBytes = 0;
    uint64_t     sharedUsedBytes = 0;
    uint64_t     sharedTotalBytes = 0;
    uint32_t     engineCount = 0;
    bool         isDiscrete = false;
};

struct SystemSnapshot {
    double   totalCpuPercent = 0.0;
    double   kernelCpuPercent = 0.0;
    double   cpuCurrentGhz = 0.0;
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
    std::vector<NetAdapterSnapshot> netAdapters;

    bool         gpuAvailable = false;
    std::wstring gpuName;
    double       gpuUsagePercent = 0.0;
    uint64_t     gpuVramUsedBytes = 0;
    uint64_t     gpuVramTotalBytes = 0;
    std::vector<GpuAdapterSnapshot> gpus;

    uint32_t totalProcesses = 0;
    uint32_t totalThreads = 0;
    uint32_t totalHandles = 0;
    uint64_t uptimeSeconds = 0;

    uint64_t selfPrivateWorkingSet = 0;

    // Reset scalar fields while preserving vector/string capacities to eliminate per-tick heap churn
    void ResetValues() noexcept {
        totalCpuPercent = 0.0;
        kernelCpuPercent = 0.0;
        cpuCurrentGhz = 0.0;
        logicalCoreCount = 0;
        perCoreCpuPercent.clear();
        memTotalBytes = memUsedBytes = memAvailBytes = 0;
        memUsagePercent = 0.0;
        commitTotalBytes = commitLimitBytes = cachedBytes = pagedPoolBytes = nonPagedPoolBytes = 0;
        diskReadBytesPerSec = diskWriteBytesPerSec = 0.0;
        disks.clear();
        netRecvBytesPerSec = netSendBytesPerSec = 0.0;
        netAdapters.clear();
        gpuAvailable = false;
        gpuName.clear();
        gpuUsagePercent = 0.0;
        gpuVramUsedBytes = gpuVramTotalBytes = 0;
        gpus.clear();
        totalProcesses = totalThreads = totalHandles = 0;
        uptimeSeconds = 0;
        selfPrivateWorkingSet = 0;
    }
};

// Compact 80-byte POD snapshot for OverlayWindow & TrayPopupWindow (zero heap vectors, zero deep-copy churn)
struct OverlaySystemMetrics {
    double   totalCpuPercent = 0.0;
    double   memUsagePercent = 0.0;
    uint64_t memUsedBytes = 0;
    uint64_t memTotalBytes = 0;
    double   diskReadBytesPerSec = 0.0;
    double   diskWriteBytesPerSec = 0.0;
    double   netRecvBytesPerSec = 0.0;
    double   netSendBytesPerSec = 0.0;
    double   gpuUsagePercent = 0.0;
    bool     gpuAvailable = false;

    constexpr OverlaySystemMetrics() noexcept = default;
    constexpr OverlaySystemMetrics(const SystemSnapshot& s) noexcept
        : totalCpuPercent(s.totalCpuPercent),
          memUsagePercent(s.memUsagePercent),
          memUsedBytes(s.memUsedBytes),
          memTotalBytes(s.memTotalBytes),
          diskReadBytesPerSec(s.diskReadBytesPerSec),
          diskWriteBytesPerSec(s.diskWriteBytesPerSec),
          netRecvBytesPerSec(s.netRecvBytesPerSec),
          netSendBytesPerSec(s.netSendBytesPerSec),
          gpuUsagePercent(s.gpuUsagePercent),
          gpuAvailable(s.gpuAvailable) {}
};

enum class NetProtocol : uint8_t {
    Tcp4 = 0,
    Tcp6 = 1,
    Udp4 = 2,
    Udp6 = 3
};

struct NetworkConnectionItem {
    uint32_t     pid = 0;
    NetProtocol  protocol = NetProtocol::Tcp4;
    uint32_t     tcpState = 0; // MIB_TCP_STATE_* (0 for UDP)
    uint32_t     localAddrKey = 0;
    uint16_t     localPort = 0;
    uint16_t     remotePort = 0;
    std::wstring localEndpoint;
    std::wstring remoteEndpoint;
    std::wstring processName;
    std::wstring iconPath;
};

struct ProcessModuleItem {
    std::wstring name;
    std::wstring fullPath;
    uint64_t     baseAddress = 0;
    uint32_t     sizeBytes = 0;
};

struct ProcessThreadItem {
    uint32_t     tid = 0;
    int32_t      priority = 0;
    int32_t      basePriority = 0;
    uint32_t     threadState = 0;
    uint32_t     waitReason = 0;
    uint64_t     totalTime100ns = 0;
    uint64_t     cycleTime = 0;
    double       cpuPercent = 0.0;
    uint64_t     startAddress = 0;
    std::wstring startSymbol;
    std::wstring stateText;
};

struct ProcessHandleItem {
    uint64_t     handleValue = 0;
    uint32_t     grantedAccess = 0;
    uint16_t     typeIndex = 0;
    std::wstring typeName;
    std::wstring objectName;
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
    const CpuStaticSpecs& GetCpuSpecs() const noexcept { return cpuSpecs_; }
    const MemoryStaticSpecs& GetMemorySpecs() const noexcept { return memSpecs_; }
    std::wstring NormalizeDevicePath(std::wstring_view rawPath) const { return NormalizeNtPath(rawPath); }

    // On-demand Network Connections & Process Inspector Diagnostics (0 KB background RAM!)
    void QueryNetworkConnections(
        const std::vector<RawProcessSample>& knownProcs,
        std::vector<NetworkConnectionItem>& outConnections) const;
    static bool QueryProcessModules(
        uint32_t pid,
        std::vector<ProcessModuleItem>& outModules,
        bool* outAccessDenied = nullptr);
    static bool QueryProcessThreads(
        uint32_t pid,
        const std::vector<ProcessModuleItem>* loadedModules,
        std::vector<ProcessThreadItem>& outThreads,
        bool* outAccessDenied = nullptr);
    bool QueryProcessHandles(
        uint32_t pid,
        std::vector<ProcessHandleItem>& outHandles,
        bool* outAccessDenied = nullptr) const;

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
    void InitMemorySpecs();
    void InitDiskDrives();
    void InitGpuAdapters();
    void RefreshNicAddressesIfNeeded(uint64_t nowTickMs);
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
        std::wstring mediaTypeTag;
        uint64_t     capacityBytes = 0;
        uint64_t     formattedBytes = 0;
        bool         isSystemDisk = false;
        bool         hasPageFile = false;
        HANDLE  handle = INVALID_HANDLE_VALUE;
        int64_t bytesRead = 0;
        int64_t bytesWritten = 0;
        int64_t idleTime = 0;
        int64_t ioTime = 0;
        uint32_t ioCount = 0;
        bool    valid = false;
    };
    std::vector<DiskDriveState> diskDrives_;

    // GPU adapters (D3DKMTQueryStatistics from gdi32.dll — Task-Manager-exact system-wide GPU & VRAM, 0 extra DLLs!)
    struct GpuAdapterState {
        LUID         luid{};
        std::wstring name;
        std::wstring driverVersion;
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
    struct NicAddressCache {
        std::wstring friendlyName;
        std::wstring ipv4;
        std::wstring ipv6;
        std::wstring mac;
    };
    std::unordered_map<uint64_t, NicAddressCache> nicAddrCache_;
    std::vector<uint64_t> activeNicLuids_;
    uint64_t lastNicTableScanMs_ = 0;
    uint64_t lastNicAddrRefreshMs_ = 0;
    bool hasPrevNic_ = false;

    std::wstring cpuBrand_;
    CpuStaticSpecs cpuSpecs_{};
    MemoryStaticSpecs memSpecs_{};
};
