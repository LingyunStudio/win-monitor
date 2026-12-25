#include "nt_queries_internal.h"
#include <psapi.h>

namespace NtInternal {
FnNtQuerySystemInformation  g_NtQuerySystemInformation  = nullptr;
FnNtQueryInformationProcess g_NtQueryInformationProcess = nullptr;
FnNtQueryInformationThread  g_NtQueryInformationThread  = nullptr;
FnNtQueryObject             g_NtQueryObject             = nullptr;
FnNtPowerInformation        g_NtPowerInformation        = nullptr;
FnNtSuspendProcess          g_NtSuspendProcess          = nullptr;
FnNtResumeProcess           g_NtResumeProcess           = nullptr;
FnGetPackageFamilyName      g_GetPackageFamilyName      = nullptr;
FnGetApplicationUserModelId g_GetApplicationUserModelId = nullptr;
FnD3DKMTQueryStatistics     g_D3DKMTQueryStatistics     = nullptr;
} // namespace NtInternal

using namespace NtInternal;

namespace {

struct NT_SYSTEM_PROCESS_INFORMATION {
    ULONG NextEntryOffset;
    ULONG NumberOfThreads;
    LARGE_INTEGER WorkingSetPrivateSize;
    ULONG HardFaultCount;
    ULONG NumberOfThreadsHighWatermark;
    ULONGLONG CycleTime;
    LARGE_INTEGER CreateTime;
    LARGE_INTEGER UserTime;
    LARGE_INTEGER KernelTime;
    NT_UNICODE_STRING ImageName;
    LONG BasePriority;
    HANDLE UniqueProcessId;
    HANDLE InheritedFromUniqueProcessId;
    ULONG HandleCount;
    ULONG SessionId;
    ULONG_PTR UniqueProcessKey;
    SIZE_T PeakVirtualSize;
    SIZE_T VirtualSize;
    ULONG PageFaultCount;
    SIZE_T PeakWorkingSetSize;
    SIZE_T WorkingSetSize;
    SIZE_T QuotaPeakPagedPoolUsage;
    SIZE_T QuotaPagedPoolUsage;
    SIZE_T QuotaPeakNonPagedPoolUsage;
    SIZE_T QuotaNonPagedPoolUsage;
    SIZE_T PagefileUsage;
    SIZE_T PeakPagefileUsage;
    SIZE_T PrivatePageCount;
    LARGE_INTEGER ReadOperationCount;
    LARGE_INTEGER WriteOperationCount;
    LARGE_INTEGER OtherOperationCount;
    LARGE_INTEGER ReadTransferCount;
    LARGE_INTEGER WriteTransferCount;
    LARGE_INTEGER OtherTransferCount;
};

#if defined(_M_X64)
static_assert(sizeof(NT_SYSTEM_PROCESS_INFORMATION) == 0x100, "x64 SYSTEM_PROCESS_INFORMATION size mismatch");
#endif

struct NT_SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION {
    LARGE_INTEGER IdleTime;
    LARGE_INTEGER KernelTime;
    LARGE_INTEGER UserTime;
    LARGE_INTEGER DpcTime;
    LARGE_INTEGER InterruptTime;
    ULONG InterruptCount;
};

} // namespace

NtTelemetryCollector::NtTelemetryCollector() {
    // spiBuffer_ is allocated lazily inside Collect() so silent --autostart tray mode uses 0 KB for it!
    LARGE_INTEGER freq{};
    QueryPerformanceFrequency(&freq);
    qpcFreq_ = freq.QuadPart > 0 ? static_cast<uint64_t>(freq.QuadPart) : 1;

    InitNtApis();
    InitVolumeMap();
    InitCpuBrand();
    InitMemorySpecs();
    InitDiskDrives();
    InitGpuAdapters();
}

NtTelemetryCollector::~NtTelemetryCollector() {
    for (auto& d : diskDrives_) {
        if (d.handle != INVALID_HANDLE_VALUE) {
            CloseHandle(d.handle);
            d.handle = INVALID_HANDLE_VALUE;
        }
    }
    gpuAdapters_.clear();
}

void NtTelemetryCollector::InitNtApis() {
    HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");
    if (hNtdll) {
        g_NtQuerySystemInformation = reinterpret_cast<FnNtQuerySystemInformation>(
            GetProcAddress(hNtdll, "NtQuerySystemInformation"));
        g_NtQueryInformationProcess = reinterpret_cast<FnNtQueryInformationProcess>(
            GetProcAddress(hNtdll, "NtQueryInformationProcess"));
        g_NtQueryInformationThread = reinterpret_cast<FnNtQueryInformationThread>(
            GetProcAddress(hNtdll, "NtQueryInformationThread"));
        g_NtQueryObject = reinterpret_cast<FnNtQueryObject>(
            GetProcAddress(hNtdll, "NtQueryObject"));
        g_NtPowerInformation = reinterpret_cast<FnNtPowerInformation>(
            GetProcAddress(hNtdll, "NtPowerInformation"));
        NtInternal::g_NtSuspendProcess = reinterpret_cast<NtInternal::FnNtSuspendProcess>(
            GetProcAddress(hNtdll, "NtSuspendProcess"));
        NtInternal::g_NtResumeProcess = reinterpret_cast<NtInternal::FnNtResumeProcess>(
            GetProcAddress(hNtdll, "NtResumeProcess"));
    }
    HMODULE hKernel = GetModuleHandleW(L"kernelbase.dll");
    if (!hKernel) hKernel = GetModuleHandleW(L"kernel32.dll");
    if (hKernel) {
        g_GetPackageFamilyName = reinterpret_cast<FnGetPackageFamilyName>(
            GetProcAddress(hKernel, "GetPackageFamilyName"));
        g_GetApplicationUserModelId = reinterpret_cast<FnGetApplicationUserModelId>(
            GetProcAddress(hKernel, "GetApplicationUserModelId"));
    }
    HMODULE hGdi = GetModuleHandleW(L"gdi32.dll");
    if (hGdi) {
        NtInternal::g_D3DKMTQueryStatistics = reinterpret_cast<NtInternal::FnD3DKMTQueryStatistics>(
            GetProcAddress(hGdi, "D3DKMTQueryStatistics"));
    }
}

void NtTelemetryCollector::TrimTransientMemory(bool releaseProcessCaches) {
    if (releaseProcessCaches) {
        std::vector<uint8_t>().swap(spiBuffer_);
        prevProcMap_.clear();
        std::unordered_map<ProcInstanceKey, PrevProcCounters, ProcInstanceKeyHash>().swap(prevProcMap_);
        std::unordered_map<ProcInstanceKey, PrevProcCounters, ProcInstanceKeyHash>().swap(nextProcMapScratch_);
        std::unordered_map<uint32_t, std::wstring>().swap(servicePidMap_);
        std::vector<CycleFallbackRef>().swap(subTickProcsScratch_);
        std::unordered_map<uint64_t, NicCounters>().swap(curNicScratch_);
        // Keep lightweight staticMetaMap_, exeDescCache_, and comGuidCache_ (~150 KB total) warm
        // across tray minimize so reopening the main window avoids 300+ OpenProcess & 150+ disk
        // GetFileVersionInfoW reads on the UI thread. Exited PIDs are auto-evicted on next Collect().
        hasPrevProcSample_ = false;
        lastServiceRefreshMs_ = 0;
        return;
    }

    if (spiBuffer_.capacity() > 288 * 1024) {
        std::vector<uint8_t>(224 * 1024).swap(spiBuffer_);
    }
    std::unordered_map<uint32_t, std::wstring>().swap(servicePidMap_);
    lastServiceRefreshMs_ = 0;
    std::unordered_map<ProcInstanceKey, PrevProcCounters, ProcInstanceKeyHash>().swap(nextProcMapScratch_);
    std::unordered_map<uint64_t, NicCounters>().swap(curNicScratch_);
    std::vector<CycleFallbackRef>().swap(subTickProcsScratch_);
    if (exeDescCache_.size() > 140) std::unordered_map<std::wstring, std::wstring>().swap(exeDescCache_);
    if (comGuidCache_.size() > 48) std::unordered_map<std::wstring, std::wstring>().swap(comGuidCache_);
}

uint64_t NtTelemetryCollector::QuerySelfPrivateWorkingSet() noexcept {
    // Prefer exact PrivateWorkingSetSize (Win10/11 Task Manager metric), fallback to PrivateUsage
    struct LocalPmcEx2 {
        DWORD  cb;
        DWORD  PageFaultCount;
        SIZE_T PeakWorkingSetSize;
        SIZE_T WorkingSetSize;
        SIZE_T QuotaPeakPagedPoolUsage;
        SIZE_T QuotaPagedPoolUsage;
        SIZE_T QuotaPeakNonPagedPoolUsage;
        SIZE_T QuotaNonPagedPoolUsage;
        SIZE_T PagefileUsage;
        SIZE_T PeakPagefileUsage;
        SIZE_T PrivateUsage;
        SIZE_T PrivateWorkingSetSize;
        ULONG64 SharedCommitUsage;
    } pmc2{};
    pmc2.cb = sizeof(pmc2);
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc2), sizeof(pmc2))) {
        return static_cast<uint64_t>(pmc2.PrivateWorkingSetSize > 0 ? pmc2.PrivateWorkingSetSize : pmc2.PrivateUsage);
    }
    PROCESS_MEMORY_COUNTERS_EX pmc{};
    pmc.cb = sizeof(pmc);
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc))) {
        return static_cast<uint64_t>(pmc.PrivateUsage);
    }
    return 0;
}

void NtTelemetryCollector::SampleSystemCoreMetrics(double& outDtSec, uint64_t& outTotalSysTimeDelta, SystemSnapshot& outSystem) {
    LARGE_INTEGER nowQpc{};
    QueryPerformanceCounter(&nowQpc);
    const uint64_t curQpc = static_cast<uint64_t>(nowQpc.QuadPart);
    outDtSec = (hasPrevSample_ && curQpc > prevSampleQpc_)
        ? static_cast<double>(curQpc - prevSampleQpc_) / static_cast<double>(qpcFreq_)
        : 0.0;
    prevSampleQpc_ = curQpc;

    SYSTEM_INFO sysInfo{};
    GetNativeSystemInfo(&sysInfo);
    const uint32_t coreCount = sysInfo.dwNumberOfProcessors > 0 ? sysInfo.dwNumberOfProcessors : 1;
    outSystem.logicalCoreCount = coreCount;
    outSystem.perCoreCpuPercent.assign(coreCount, 0.0);

    outTotalSysTimeDelta = 0;
    uint64_t totalBusyTimeDelta = 0;
    uint64_t totalKernelBusyDelta = 0;

    if (g_NtQuerySystemInformation) {
        // Stack buffer for up to 128 logical cores — ZERO heap allocation per tick!
        NT_SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION stackPerf[128]{};
        std::vector<NT_SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION> heapPerf;
        NT_SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION* perfPtr = stackPerf;
        if (coreCount > 128) {
            heapPerf.resize(coreCount);
            perfPtr = heapPerf.data();
        }
        ULONG retLen = 0;
        if (g_NtQuerySystemInformation(
                kSystemProcessorPerformanceInformation,
                perfPtr,
                static_cast<ULONG>(coreCount * sizeof(NT_SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION)),
                &retLen) >= 0) {
            if (prevCores_.size() != coreCount) {
                prevCores_.assign(coreCount, CoreCounters{});
                hasPrevSample_ = false;
            }
            for (uint32_t i = 0; i < coreCount; ++i) {
                int64_t curIdle   = perfPtr[i].IdleTime.QuadPart;
                int64_t curKernel = perfPtr[i].KernelTime.QuadPart;
                int64_t curUser   = perfPtr[i].UserTime.QuadPart;

                if (hasPrevSample_) {
                    int64_t dIdle   = std::max<int64_t>(0, curIdle - prevCores_[i].idle);
                    int64_t dKernel = std::max<int64_t>(0, curKernel - prevCores_[i].kernel);
                    int64_t dUser   = std::max<int64_t>(0, curUser - prevCores_[i].user);
                    int64_t dTotal  = dKernel + dUser;
                    int64_t dBusy   = std::max<int64_t>(0, dTotal - dIdle);
                    int64_t dKrnlBusy = std::max<int64_t>(0, dKernel - dIdle);

                    if (dTotal > 0) {
                        outSystem.perCoreCpuPercent[i] = std::clamp(
                            static_cast<double>(dBusy) * 100.0 / static_cast<double>(dTotal), 0.0, 100.0);
                    }
                    outTotalSysTimeDelta += static_cast<uint64_t>(dTotal);
                    totalBusyTimeDelta   += static_cast<uint64_t>(dBusy);
                    totalKernelBusyDelta += static_cast<uint64_t>(dKrnlBusy);
                }

                prevCores_[i].idle   = curIdle;
                prevCores_[i].kernel = curKernel;
                prevCores_[i].user   = curUser;
            }

            if (hasPrevSample_ && outTotalSysTimeDelta > 0) {
                outSystem.totalCpuPercent = std::clamp(
                    static_cast<double>(totalBusyTimeDelta) * 100.0 / static_cast<double>(outTotalSysTimeDelta),
                    0.0, 100.0);
                outSystem.kernelCpuPercent = std::clamp(
                    static_cast<double>(totalKernelBusyDelta) * 100.0 / static_cast<double>(outTotalSysTimeDelta),
                    0.0, 100.0);
            }
        }
    }

    MEMORYSTATUSEX memSt{};
    memSt.dwLength = sizeof(memSt);
    if (GlobalMemoryStatusEx(&memSt)) {
        outSystem.memTotalBytes = memSt.ullTotalPhys;
        outSystem.memAvailBytes = memSt.ullAvailPhys;
        outSystem.memUsedBytes  = (memSt.ullTotalPhys > memSt.ullAvailPhys)
            ? (memSt.ullTotalPhys - memSt.ullAvailPhys) : 0;
        outSystem.memUsagePercent = memSt.ullTotalPhys > 0
            ? (static_cast<double>(outSystem.memUsedBytes) * 100.0 / static_cast<double>(memSt.ullTotalPhys))
            : 0.0;
    }

    PERFORMANCE_INFORMATION perfInfo{};
    perfInfo.cb = sizeof(perfInfo);
    if (GetPerformanceInfo(&perfInfo, sizeof(perfInfo))) {
        const uint64_t pageSz = perfInfo.PageSize;
        outSystem.commitTotalBytes  = static_cast<uint64_t>(perfInfo.CommitTotal) * pageSz;
        outSystem.commitLimitBytes  = static_cast<uint64_t>(perfInfo.CommitLimit) * pageSz;
        outSystem.cachedBytes       = static_cast<uint64_t>(perfInfo.SystemCache) * pageSz;
        outSystem.pagedPoolBytes    = static_cast<uint64_t>(perfInfo.KernelPaged) * pageSz;
        outSystem.nonPagedPoolBytes = static_cast<uint64_t>(perfInfo.KernelNonpaged) * pageSz;
        outSystem.totalProcesses    = perfInfo.ProcessCount;
        outSystem.totalThreads      = perfInfo.ThreadCount;
        outSystem.totalHandles      = perfInfo.HandleCount;
    }

    outSystem.uptimeSeconds = GetTickCount64() / 1000ULL;

    // Sample live CPU frequency via ntdll!NtPowerInformation(ProcessorInformation == 11)
    struct LocalProcPowerInfo {
        ULONG Number;
        ULONG MaxMhz;
        ULONG CurrentMhz;
        ULONG MhzLimit;
        ULONG MaxIdleState;
        ULONG CurrentIdleState;
    };
    if (g_NtPowerInformation) {
        LocalProcPowerInfo ppiStack[128]{};
        const uint32_t n = std::min<uint32_t>(coreCount, 128u);
        if (g_NtPowerInformation(11, nullptr, 0, ppiStack, n * static_cast<ULONG>(sizeof(LocalProcPowerInfo))) >= 0) {
            uint64_t sumMhz = 0;
            uint32_t validN = 0;
            for (uint32_t i = 0; i < n; ++i) {
                if (ppiStack[i].CurrentMhz > 0) {
                    sumMhz += ppiStack[i].CurrentMhz;
                    ++validN;
                }
                if (cpuSpecs_.baseSpeedMhz == 0 && ppiStack[i].MaxMhz > 0) {
                    cpuSpecs_.baseSpeedMhz = ppiStack[i].MaxMhz;
                }
            }
            if (validN > 0) {
                outSystem.cpuCurrentGhz = (static_cast<double>(sumMhz) / static_cast<double>(validN)) / 1000.0;
            }
        }
    }
    if (outSystem.cpuCurrentGhz <= 0.01 && cpuSpecs_.baseSpeedMhz > 0) {
        outSystem.cpuCurrentGhz = static_cast<double>(cpuSpecs_.baseSpeedMhz) / 1000.0;
    }
}

void NtTelemetryCollector::CollectSystemOnly(SystemSnapshot& outSystem) {
    outSystem.ResetValues();
    double dtSec = 0.0;
    uint64_t totalSysTimeDelta = 0;
    SampleSystemCoreMetrics(dtSec, totalSysTimeDelta, outSystem);
    SampleDiskIo(dtSec, 0.0, outSystem);
    SampleNetworkIo(dtSec, outSystem);
    SampleGpuMetrics(dtSec, outSystem);
    outSystem.selfPrivateWorkingSet = QuerySelfPrivateWorkingSet();
    hasPrevSample_ = true;
    hasPrevProcSample_ = false; // Next full Collect will reset per-process deltas cleanly
}

void NtTelemetryCollector::Collect(std::vector<RawProcessSample>& outProcesses, SystemSnapshot& outSystem) {
    outProcesses.clear();
    outSystem.ResetValues();

    double dtSec = 0.0;
    uint64_t totalSysTimeDelta = 0;
    SampleSystemCoreMetrics(dtSec, totalSysTimeDelta, outSystem);

    if (!g_NtQuerySystemInformation) {
        hasPrevSample_ = true;
        return;
    }

    if (spiBuffer_.size() < 224 * 1024) {
        spiBuffer_.resize(224 * 1024);
    }

    ULONG needed = 0;
    NTSTATUS status = kStatusInfoLengthMismatch;
    for (int attempt = 0; attempt < 6; ++attempt) {
        status = g_NtQuerySystemInformation(
            kSystemProcessInformation,
            spiBuffer_.data(),
            static_cast<ULONG>(spiBuffer_.size()),
            &needed);
        if (status != kStatusInfoLengthMismatch) break;
        size_t newSize = static_cast<size_t>(needed) + 32768;
        if (newSize > 16 * 1024 * 1024) break;
        spiBuffer_.resize(newSize);
    }
    if (status < 0) {
        hasPrevSample_ = true;
        return;
    }

    // Reclaim excess spiBuffer_ slack if it previously spiked far beyond current snapshot size
    if (needed > 0 && spiBuffer_.capacity() > std::max<size_t>(512 * 1024, static_cast<size_t>(needed) * 2 + 128 * 1024)) {
        spiBuffer_.resize(static_cast<size_t>(needed) + 65536);
        spiBuffer_.shrink_to_fit();
    }

    const uint32_t selfPid = GetCurrentProcessId();
    nextProcMapScratch_.clear();

    uint64_t totalCycleDeltaAll = 0;
    subTickProcsScratch_.clear();
    double totalProcIoRate = 0.0;

    uint32_t procCount = 0;
    uint32_t thrdCount = 0;
    uint32_t hndlCount = 0;

    size_t offset = 0;
    while (offset + sizeof(NT_SYSTEM_PROCESS_INFORMATION) <= spiBuffer_.size()) {
        const auto* spi = reinterpret_cast<const NT_SYSTEM_PROCESS_INFORMATION*>(spiBuffer_.data() + offset);
        const uint32_t pid = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(spi->UniqueProcessId));

        RawProcessSample sample{};
        sample.pid               = pid;
        sample.parentPid         = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(spi->InheritedFromUniqueProcessId));
        sample.sessionId         = spi->SessionId;
        sample.threadCount       = spi->NumberOfThreads;
        sample.handleCount       = spi->HandleCount;
        sample.createTime        = spi->CreateTime.QuadPart;
        sample.userTime          = static_cast<uint64_t>(std::max<int64_t>(0, spi->UserTime.QuadPart));
        sample.kernelTime        = static_cast<uint64_t>(std::max<int64_t>(0, spi->KernelTime.QuadPart));
        sample.cycleTime         = spi->CycleTime;
        sample.privateWorkingSet = static_cast<uint64_t>(std::max<int64_t>(0, spi->WorkingSetPrivateSize.QuadPart));
        sample.workingSet        = static_cast<uint64_t>(spi->WorkingSetSize);
        sample.commitBytes       = static_cast<uint64_t>(spi->PrivatePageCount);
        sample.ioReadBytes       = static_cast<uint64_t>(std::max<int64_t>(0, spi->ReadTransferCount.QuadPart));
        sample.ioWriteBytes      = static_cast<uint64_t>(std::max<int64_t>(0, spi->WriteTransferCount.QuadPart));
        sample.ioOtherBytes      = static_cast<uint64_t>(std::max<int64_t>(0, spi->OtherTransferCount.QuadPart));

        if (spi->ImageName.Buffer && spi->ImageName.Length > 0) {
            sample.imageName.assign(spi->ImageName.Buffer, spi->ImageName.Length / sizeof(wchar_t));
        } else if (pid == 0) {
            sample.imageName = L"System Idle Process";
        } else if (pid == 4) {
            sample.imageName = L"System";
        } else {
            sample.imageName = L"System Process";
        }

        if (pid == selfPid) {
            outSystem.selfPrivateWorkingSet = sample.privateWorkingSet;
        }

        const uint64_t totalIoBytes = sample.ioReadBytes + sample.ioWriteBytes;
        ProcInstanceKey key{ sample.pid, sample.createTime };

        if (hasPrevSample_ && hasPrevProcSample_) {
            auto prevIt = prevProcMap_.find(key);
            if (prevIt != prevProcMap_.end()) {
                const auto& prev = prevIt->second;
                uint64_t dUser   = (sample.userTime >= prev.userTime) ? (sample.userTime - prev.userTime) : 0;
                uint64_t dKernel = (sample.kernelTime >= prev.kernelTime) ? (sample.kernelTime - prev.kernelTime) : 0;
                uint64_t dCycle  = (sample.cycleTime >= prev.cycleTime) ? (sample.cycleTime - prev.cycleTime) : 0;
                uint64_t dIo     = (totalIoBytes >= prev.ioTransferBytes) ? (totalIoBytes - prev.ioTransferBytes) : 0;

                totalCycleDeltaAll += dCycle;

                if (pid != 0) {
                    if (totalSysTimeDelta > 0) {
                        uint64_t dTime = dUser + dKernel;
                        if (dTime > 0) {
                            sample.cpuPercent = std::clamp(
                                static_cast<double>(dTime) * 100.0 / static_cast<double>(totalSysTimeDelta),
                                0.0, 100.0);
                        } else if (dCycle > 0) {
                            subTickProcsScratch_.push_back({ outProcesses.size(), dCycle });
                        }
                    }
                    if (dtSec > 0.001) {
                        sample.ioBytesPerSec = static_cast<double>(dIo) / dtSec;
                        totalProcIoRate += sample.ioBytesPerSec;
                    }
                }
            }
        }

        nextProcMapScratch_.emplace(key, PrevProcCounters{
            sample.userTime,
            sample.kernelTime,
            sample.cycleTime,
            totalIoBytes
        });

        if (pid != 0) {
            procCount += 1;
            thrdCount += sample.threadCount;
            hndlCount += sample.handleCount;

            if (staticMetaMap_.find(key) == staticMetaMap_.end()) {
                ProcessStaticMeta meta{};
                PopulateStaticMetaOnce(sample, meta);
                staticMetaMap_.emplace(key, std::move(meta));
            }
            outProcesses.push_back(std::move(sample));
        }

        if (spi->NextEntryOffset == 0) break;
        offset += spi->NextEntryOffset;
    }

    outSystem.totalProcesses = procCount;
    outSystem.totalThreads   = thrdCount;
    outSystem.totalHandles   = hndlCount;

    if (totalCycleDeltaAll > 0) {
        for (const auto& st : subTickProcsScratch_) {
            if (st.index < outProcesses.size()) {
                outProcesses[st.index].cpuPercent = std::clamp(
                    static_cast<double>(st.cycleDelta) * 100.0 / static_cast<double>(totalCycleDeltaAll),
                    0.0, 1.0);
            }
        }
    }

    // Evict exited (PID, CreateTime) entries from staticMetaMap_ so memory NEVER grows over long runs
    for (auto it = staticMetaMap_.begin(); it != staticMetaMap_.end();) {
        if (nextProcMapScratch_.find(it->first) == nextProcMapScratch_.end()) {
            it = staticMetaMap_.erase(it);
        } else {
            ++it;
        }
    }

    prevProcMap_.swap(nextProcMapScratch_);
    SampleDiskIo(dtSec, totalProcIoRate, outSystem);
    SampleNetworkIo(dtSec, outSystem);
    SampleGpuMetrics(dtSec, outSystem);

    hasPrevSample_ = true;
    hasPrevProcSample_ = true;
}

