#include "nt_queries_internal.h"
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <tlhelp32.h>
#include <psapi.h>

using namespace NtInternal;

namespace {

uint16_t SwapPort16(DWORD netPort) noexcept {
    uint16_t p = static_cast<uint16_t>(netPort & 0xFFFFu);
    return static_cast<uint16_t>((p >> 8) | (p << 8));
}

uint32_t SwapIpv4Key(DWORD netAddr) noexcept {
    const auto* b = reinterpret_cast<const uint8_t*>(&netAddr);
    return (static_cast<uint32_t>(b[0]) << 24) |
           (static_cast<uint32_t>(b[1]) << 16) |
           (static_cast<uint32_t>(b[2]) << 8)  |
           static_cast<uint32_t>(b[3]);
}

std::wstring FormatEndpointV4(DWORD netAddr, uint16_t hostPort, bool wildcardZero) {
    if (wildcardZero && netAddr == 0 && hostPort == 0) {
        return L"*:*";
    }
    const auto* b = reinterpret_cast<const uint8_t*>(&netAddr);
    wchar_t buf[40]{};
    std::swprintf(buf, 40, L"%u.%u.%u.%u:%u", b[0], b[1], b[2], b[3], hostPort);
    return buf;
}

std::wstring FormatEndpointV6(const uint8_t addr[16], uint32_t scopeId, uint16_t hostPort, bool wildcardZero) {
    bool allZero = true;
    for (int i = 0; i < 16; ++i) {
        if (addr[i] != 0) { allZero = false; break; }
    }
    if (wildcardZero && allZero && hostPort == 0) {
        return L"*:*";
    }
    uint16_t words[8]{};
    for (int i = 0; i < 8; ++i) {
        words[i] = static_cast<uint16_t>((static_cast<uint16_t>(addr[i * 2]) << 8) | addr[i * 2 + 1]);
    }
    int bestStart = -1, bestLen = 0;
    int curStart = -1, curLen = 0;
    for (int i = 0; i < 8; ++i) {
        if (words[i] == 0) {
            if (curStart < 0) { curStart = i; curLen = 1; }
            else ++curLen;
            if (curLen > bestLen && curLen >= 2) { bestStart = curStart; bestLen = curLen; }
        } else {
            curStart = -1; curLen = 0;
        }
    }
    std::wstring out = L"[";
    out.reserve(56);
    for (int i = 0; i < 8;) {
        if (i == bestStart) {
            out += (i == 0) ? L"::" : L":";
            i += bestLen;
            continue;
        }
        wchar_t wbuf[8]{};
        std::swprintf(wbuf, 8, L"%x", words[i]);
        out += wbuf;
        ++i;
        if (i < 8) out.push_back(L':');
    }
    if (scopeId != 0) {
        wchar_t sbuf[16]{};
        std::swprintf(sbuf, 16, L"%%%u", scopeId);
        out += sbuf;
    }
    wchar_t pbuf[16]{};
    std::swprintf(pbuf, 16, L"]:%u", hostPort);
    out += pbuf;
    return out;
}

struct NT_CLIENT_ID {
    HANDLE UniqueProcess;
    HANDLE UniqueThread;
};

struct NT_SYSTEM_THREAD_INFORMATION {
    LARGE_INTEGER KernelTime;
    LARGE_INTEGER UserTime;
    LARGE_INTEGER CreateTime;
    ULONG         WaitTime;
    PVOID         StartAddress;
    NT_CLIENT_ID  ClientId;
    LONG          Priority;
    LONG          BasePriority;
    ULONG         ContextSwitches;
    ULONG         ThreadState;
    ULONG         WaitReason;
};

struct NT_SYSTEM_PROCESS_INFORMATION_HDR {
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
static_assert(sizeof(NT_SYSTEM_PROCESS_INFORMATION_HDR) == 0x100, "x64 SYSTEM_PROCESS_INFORMATION size mismatch");
static_assert(sizeof(NT_SYSTEM_THREAD_INFORMATION) == 0x50, "x64 SYSTEM_THREAD_INFORMATION size mismatch");
#endif

struct NT_SYSTEM_HANDLE_TABLE_ENTRY_INFO_EX {
    PVOID     Object;
    ULONG_PTR UniqueProcessId;
    ULONG_PTR HandleValue;
    ULONG     GrantedAccess;
    USHORT    CreatorBackTraceIndex;
    USHORT    ObjectTypeIndex;
    ULONG     HandleAttributes;
    ULONG     Reserved;
};

struct NT_SYSTEM_HANDLE_INFORMATION_EX {
    ULONG_PTR NumberOfHandles;
    ULONG_PTR Reserved;
    NT_SYSTEM_HANDLE_TABLE_ENTRY_INFO_EX Handles[1];
};

struct NT_OBJECT_TYPE_INFORMATION {
    NT_UNICODE_STRING TypeName;
    ULONG Reserved[22];
};

const wchar_t* FormatThreadStateName(ULONG state, ULONG waitReason) noexcept {
    switch (state) {
    case 0: return L"Initialized";
    case 1: return L"Ready";
    case 2: return L"Running";
    case 3: return L"Standby";
    case 4: return L"Terminated";
    case 6: return L"Transition";
    case 7: return L"DeferredReady";
    case 5: // Waiting
        switch (waitReason) {
        case 0:  case 7:  return L"Waiting · Executive";
        case 1:  case 8:  return L"Waiting · FreePage";
        case 2:  case 9:  return L"Waiting · PageIn";
        case 4:  case 11: return L"Waiting · DelayExecution";
        case 5:  case 12: return L"Suspended";
        case 6:  case 13: return L"Waiting · UserRequest";
        case 14:          return L"Waiting · EventPair";
        case 15:          return L"Waiting · Queue";
        case 16:          return L"Waiting · LpcReceive";
        case 17:          return L"Waiting · LpcReply";
        case 29:          return L"Waiting · FastMutex";
        case 31:          return L"Waiting · GuardedMutex";
        case 32:          return L"Waiting · Rundown";
        case 33:          return L"Waiting · AlertByThreadId";
        case 34:          return L"Waiting · PushLock";
        default:          return L"Waiting";
        }
    default:
        return L"Unknown";
    }
}

// Deadlock-proof worker for querying File handle names (protects UI from synchronous named pipes!)
struct SafeFileHandleQueryWorker {
    HANDLE hReqEvent = nullptr;
    HANDLE hDoneEvent = nullptr;
    HANDLE hThread = nullptr;
    HANDLE reqHandle = nullptr;
    wchar_t resultBuf[512]{};
    bool busyOrStuck = false;

    void EnsureStarted() noexcept {
        if (hThread && !busyOrStuck) return;
        if (busyOrStuck) {
            // Check if previously stuck pipe finally completed
            if (hDoneEvent && WaitForSingleObject(hDoneEvent, 0) == WAIT_OBJECT_0) {
                busyOrStuck = false;
                return;
            }
            return; // Leave stuck thread asleep rather than spawning unbounded threads
        }
        hReqEvent  = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        hDoneEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!hReqEvent || !hDoneEvent) return;
        hThread = CreateThread(nullptr, 65536, [](LPVOID param) -> DWORD {
            auto* self = static_cast<SafeFileHandleQueryWorker*>(param);
            uint8_t objBuf[1024]{};
            while (WaitForSingleObject(self->hReqEvent, INFINITE) == WAIT_OBJECT_0) {
                self->resultBuf[0] = L'\0';
                HANDLE h = self->reqHandle;
                if (h && g_NtQueryObject) {
                    ULONG retLen = 0;
                    if (g_NtQueryObject(h, kObjectNameInformation, objBuf, sizeof(objBuf) - sizeof(wchar_t), &retLen) >= 0) {
                        const auto* us = reinterpret_cast<const NT_UNICODE_STRING*>(objBuf);
                        if (us->Buffer && us->Length > 0) {
                            size_t chars = std::min<size_t>(us->Length / sizeof(wchar_t), std::size(self->resultBuf) - 1);
                            std::memcpy(self->resultBuf, us->Buffer, chars * sizeof(wchar_t));
                            self->resultBuf[chars] = L'\0';
                        }
                    }
                }
                if (h) CloseHandle(h);
                SetEvent(self->hDoneEvent);
            }
            return 0;
        }, this, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
    }

    // Transfers ownership of dupHandle to worker so caller never closes a handle while worker is inside NtQueryObject!
    bool QueryFileObjectName(HANDLE dupHandle, uint32_t grantedAccess, std::wstring& outRawName) noexcept {
        outRawName.clear();
        if (!dupHandle) return false;

        // Well-known synchronous named-pipe access masks that frequently deadlock NtQueryObject
        if (grantedAccess == 0x0012019Fu || grantedAccess == 0x00120189u ||
            grantedAccess == 0x00120089u || grantedAccess == 0x00100020u) {
            if (busyOrStuck) {
                CloseHandle(dupHandle);
                return false;
            }
        }

        EnsureStarted();
        if (!hThread || busyOrStuck) {
            CloseHandle(dupHandle);
            return false;
        }

        reqHandle = dupHandle;
        SetEvent(hReqEvent);
        if (WaitForSingleObject(hDoneEvent, 12) == WAIT_OBJECT_0) {
            if (resultBuf[0] != L'\0') {
                outRawName = resultBuf;
            }
            return true;
        }
        // A synchronous pipe blocked > 12ms; worker now owns dupHandle and will close it if it ever wakes.
        busyOrStuck = true;
        return false;
    }
};

std::wstring PrettifyKernelObjectName(const NtTelemetryCollector& collector, std::wstring_view raw) {
    if (raw.empty()) return {};
    if (raw.starts_with(L"\\REGISTRY\\MACHINE\\")) {
        return L"HKLM\\" + std::wstring(raw.substr(18));
    }
    if (raw == L"\\REGISTRY\\MACHINE") return L"HKLM";
    if (raw.starts_with(L"\\REGISTRY\\USER\\")) {
        return L"HKU\\" + std::wstring(raw.substr(15));
    }
    if (raw == L"\\REGISTRY\\USER") return L"HKU";
    return collector.NormalizeDevicePath(raw);
}

// Constexpr-initialized locks & lazy pointers (zero C++ static init guard, zero <mutex> runtime overhead!)
SRWLOCK g_typeCacheLock = SRWLOCK_INIT;
std::unordered_map<uint16_t, std::wstring>* g_typeNameCachePtr = nullptr;
SRWLOCK g_fileWorkerLock = SRWLOCK_INIT;
SafeFileHandleQueryWorker g_fileWorker{};

struct SrwExclGuard {
    SRWLOCK* lk;
    explicit SrwExclGuard(SRWLOCK& l) noexcept : lk(&l) { AcquireSRWLockExclusive(lk); }
    ~SrwExclGuard() noexcept { ReleaseSRWLockExclusive(lk); }
    SrwExclGuard(const SrwExclGuard&) = delete;
    SrwExclGuard& operator=(const SrwExclGuard&) = delete;
};

} // namespace

void NtTelemetryCollector::QueryNetworkConnections(
    const std::vector<RawProcessSample>& knownProcs,
    std::vector<NetworkConnectionItem>& outConnections) const {
    outConnections.clear();

    struct ProcBriefView {
        std::wstring_view name;
        std::wstring_view path;
    };
    std::unordered_map<uint32_t, ProcBriefView> pidLookup;
    pidLookup.reserve(knownProcs.size() + 16);
    for (const auto& p : knownProcs) {
        ProcBriefView b{ p.imageName, {} };
        if (const auto* meta = GetStaticMeta(p.pid, p.createTime)) {
            b.path = meta->fullPath;
        }
        pidLookup.emplace(p.pid, b);
    }

    struct ProcBriefOwned {
        std::wstring name;
        std::wstring path;
    };
    std::unordered_map<uint32_t, ProcBriefOwned> fallbackCache;

    auto resolvePid = [&](uint32_t pid, std::wstring& outName, std::wstring& outPath) {
        if (pid == 0) {
            outName = L"System Idle";
            outPath.clear();
            return;
        }
        if (pid == 4) {
            outName = L"System";
            outPath.clear();
            return;
        }
        auto it = pidLookup.find(pid);
        if (it != pidLookup.end()) {
            outName.assign(it->second.name);
            outPath.assign(it->second.path);
            return;
        }
        auto fit = fallbackCache.find(pid);
        if (fit != fallbackCache.end()) {
            outName = fit->second.name;
            outPath = fit->second.path;
            return;
        }
        ProcBriefOwned b{};
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (h) {
            wchar_t pathBuf[MAX_PATH * 2]{};
            DWORD cch = static_cast<DWORD>(std::size(pathBuf));
            if (QueryFullProcessImageNameW(h, 0, pathBuf, &cch) && cch > 0) {
                b.path.assign(pathBuf, cch);
                b.name = ExtractFileName(b.path);
            }
            CloseHandle(h);
        }
        if (b.name.empty()) {
            wchar_t fb[32]{};
            std::swprintf(fb, 32, L"PID %u", pid);
            b.name = fb;
        }
        outName = b.name;
        outPath = b.path;
        fallbackCache.emplace(pid, std::move(b));
    };

    std::vector<uint8_t> buf(65536);

    // 1. TCP IPv4
    {
        DWORD sz = static_cast<DWORD>(buf.size());
        DWORD rc = GetExtendedTcpTable(buf.data(), &sz, FALSE, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0);
        if (rc == ERROR_INSUFFICIENT_BUFFER && sz <= 8 * 1024 * 1024) {
            buf.resize(sz + 4096);
            sz = static_cast<DWORD>(buf.size());
            rc = GetExtendedTcpTable(buf.data(), &sz, FALSE, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0);
        }
        if (rc == NO_ERROR && sz >= sizeof(DWORD)) {
            const auto* tbl = reinterpret_cast<const MIB_TCPTABLE_OWNER_PID*>(buf.data());
            outConnections.reserve(outConnections.size() + tbl->dwNumEntries);
            for (DWORD i = 0; i < tbl->dwNumEntries; ++i) {
                const auto& r = tbl->table[i];
                NetworkConnectionItem item{};
                item.pid            = r.dwOwningPid;
                item.protocol       = NetProtocol::Tcp4;
                item.tcpState       = r.dwState;
                item.localAddrKey   = SwapIpv4Key(r.dwLocalAddr);
                item.localPort      = SwapPort16(r.dwLocalPort);
                const bool isListen = (r.dwState == MIB_TCP_STATE_LISTEN);
                item.remotePort     = isListen ? 0 : SwapPort16(r.dwRemotePort);
                item.localEndpoint  = FormatEndpointV4(r.dwLocalAddr, item.localPort, false);
                item.remoteEndpoint = FormatEndpointV4(isListen ? 0 : r.dwRemoteAddr, item.remotePort, isListen);
                resolvePid(item.pid, item.processName, item.iconPath);
                outConnections.push_back(std::move(item));
            }
        }
    }

    // 2. TCP IPv6
    {
        DWORD sz = static_cast<DWORD>(buf.size());
        DWORD rc = GetExtendedTcpTable(buf.data(), &sz, FALSE, AF_INET6, TCP_TABLE_OWNER_PID_ALL, 0);
        if (rc == ERROR_INSUFFICIENT_BUFFER && sz <= 8 * 1024 * 1024) {
            buf.resize(sz + 4096);
            sz = static_cast<DWORD>(buf.size());
            rc = GetExtendedTcpTable(buf.data(), &sz, FALSE, AF_INET6, TCP_TABLE_OWNER_PID_ALL, 0);
        }
        if (rc == NO_ERROR && sz >= sizeof(DWORD)) {
            const auto* tbl = reinterpret_cast<const MIB_TCP6TABLE_OWNER_PID*>(buf.data());
            for (DWORD i = 0; i < tbl->dwNumEntries; ++i) {
                const auto& r = tbl->table[i];
                NetworkConnectionItem item{};
                item.pid            = r.dwOwningPid;
                item.protocol       = NetProtocol::Tcp6;
                item.tcpState       = r.dwState;
                item.localPort      = SwapPort16(r.dwLocalPort);
                const bool isListen = (r.dwState == MIB_TCP_STATE_LISTEN);
                item.remotePort     = isListen ? 0 : SwapPort16(r.dwRemotePort);
                item.localEndpoint  = FormatEndpointV6(r.ucLocalAddr, r.dwLocalScopeId, item.localPort, false);
                static constexpr uint8_t kZero6[16]{};
                item.remoteEndpoint = FormatEndpointV6(isListen ? kZero6 : r.ucRemoteAddr,
                                                       isListen ? 0 : r.dwRemoteScopeId,
                                                       item.remotePort, isListen);
                resolvePid(item.pid, item.processName, item.iconPath);
                outConnections.push_back(std::move(item));
            }
        }
    }

    // 3. UDP IPv4
    {
        DWORD sz = static_cast<DWORD>(buf.size());
        DWORD rc = GetExtendedUdpTable(buf.data(), &sz, FALSE, AF_INET, UDP_TABLE_OWNER_PID, 0);
        if (rc == ERROR_INSUFFICIENT_BUFFER && sz <= 8 * 1024 * 1024) {
            buf.resize(sz + 4096);
            sz = static_cast<DWORD>(buf.size());
            rc = GetExtendedUdpTable(buf.data(), &sz, FALSE, AF_INET, UDP_TABLE_OWNER_PID, 0);
        }
        if (rc == NO_ERROR && sz >= sizeof(DWORD)) {
            const auto* tbl = reinterpret_cast<const MIB_UDPTABLE_OWNER_PID*>(buf.data());
            for (DWORD i = 0; i < tbl->dwNumEntries; ++i) {
                const auto& r = tbl->table[i];
                NetworkConnectionItem item{};
                item.pid            = r.dwOwningPid;
                item.protocol       = NetProtocol::Udp4;
                item.tcpState       = 0;
                item.localAddrKey   = SwapIpv4Key(r.dwLocalAddr);
                item.localPort      = SwapPort16(r.dwLocalPort);
                item.remotePort     = 0;
                item.localEndpoint  = FormatEndpointV4(r.dwLocalAddr, item.localPort, false);
                item.remoteEndpoint = L"*:*";
                resolvePid(item.pid, item.processName, item.iconPath);
                outConnections.push_back(std::move(item));
            }
        }
    }

    // 4. UDP IPv6
    {
        DWORD sz = static_cast<DWORD>(buf.size());
        DWORD rc = GetExtendedUdpTable(buf.data(), &sz, FALSE, AF_INET6, UDP_TABLE_OWNER_PID, 0);
        if (rc == ERROR_INSUFFICIENT_BUFFER && sz <= 8 * 1024 * 1024) {
            buf.resize(sz + 4096);
            sz = static_cast<DWORD>(buf.size());
            rc = GetExtendedUdpTable(buf.data(), &sz, FALSE, AF_INET6, UDP_TABLE_OWNER_PID, 0);
        }
        if (rc == NO_ERROR && sz >= sizeof(DWORD)) {
            const auto* tbl = reinterpret_cast<const MIB_UDP6TABLE_OWNER_PID*>(buf.data());
            for (DWORD i = 0; i < tbl->dwNumEntries; ++i) {
                const auto& r = tbl->table[i];
                NetworkConnectionItem item{};
                item.pid            = r.dwOwningPid;
                item.protocol       = NetProtocol::Udp6;
                item.tcpState       = 0;
                item.localPort      = SwapPort16(r.dwLocalPort);
                item.remotePort     = 0;
                item.localEndpoint  = FormatEndpointV6(r.ucLocalAddr, r.dwLocalScopeId, item.localPort, false);
                item.remoteEndpoint = L"*:*";
                resolvePid(item.pid, item.processName, item.iconPath);
                outConnections.push_back(std::move(item));
            }
        }
    }
}

bool NtTelemetryCollector::QueryProcessModules(
    uint32_t pid,
    std::vector<ProcessModuleItem>& outModules,
    bool* outAccessDenied) {
    outModules.clear();
    if (outAccessDenied) *outAccessDenied = false;
    if (pid <= 4) {
        if (outAccessDenied) *outAccessDenied = true;
        return false;
    }

    HANDLE hSnap = INVALID_HANDLE_VALUE;
    for (int retry = 0; retry < 4; ++retry) {
        hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
        if (hSnap != INVALID_HANDLE_VALUE) break;
        if (GetLastError() != ERROR_BAD_LENGTH) break;
        Sleep(8);
    }

    if (hSnap != INVALID_HANDLE_VALUE) {
        MODULEENTRY32W me{};
        me.dwSize = sizeof(me);
        if (Module32FirstW(hSnap, &me)) {
            do {
                ProcessModuleItem m{};
                m.name        = me.szModule;
                m.fullPath    = me.szExePath;
                m.baseAddress = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(me.modBaseAddr));
                m.sizeBytes   = me.modBaseSize;
                outModules.push_back(std::move(m));
            } while (Module32NextW(hSnap, &me));
        }
        CloseHandle(hSnap);
        return !outModules.empty();
    }

    DWORD lastErr = GetLastError();
    if (lastErr == ERROR_ACCESS_DENIED || lastErr == ERROR_PARTIAL_COPY) {
        if (outAccessDenied) *outAccessDenied = true;
    }

    // Fallback: EnumProcessModulesEx if accessible, or at least main executable image path
    HANDLE hProc = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
    if (hProc) {
        std::vector<HMODULE> mods(512);
        DWORD cbNeeded = 0;
        if (EnumProcessModulesEx(hProc, mods.data(), static_cast<DWORD>(mods.size() * sizeof(HMODULE)), &cbNeeded, LIST_MODULES_ALL)) {
            size_t count = cbNeeded / sizeof(HMODULE);
            if (count > mods.size() && count <= 4096) {
                mods.resize(count);
                EnumProcessModulesEx(hProc, mods.data(), static_cast<DWORD>(mods.size() * sizeof(HMODULE)), &cbNeeded, LIST_MODULES_ALL);
                count = std::min<size_t>(mods.size(), cbNeeded / sizeof(HMODULE));
            }
            outModules.reserve(count);
            for (size_t i = 0; i < count; ++i) {
                wchar_t pathBuf[MAX_PATH * 2]{};
                MODULEINFO mi{};
                if (GetModuleFileNameExW(hProc, mods[i], pathBuf, static_cast<DWORD>(std::size(pathBuf))) > 0) {
                    GetModuleInformation(hProc, mods[i], &mi, sizeof(mi));
                    ProcessModuleItem m{};
                    m.fullPath    = pathBuf;
                    m.name        = ExtractFileName(m.fullPath);
                    m.baseAddress = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(mi.lpBaseOfDll ? mi.lpBaseOfDll : mods[i]));
                    m.sizeBytes   = mi.SizeOfImage;
                    outModules.push_back(std::move(m));
                }
            }
            if (outAccessDenied && !outModules.empty()) *outAccessDenied = false;
        }
        CloseHandle(hProc);
    }

    return !outModules.empty();
}

bool NtTelemetryCollector::QueryProcessThreads(
    uint32_t pid,
    const std::vector<ProcessModuleItem>* loadedModules,
    std::vector<ProcessThreadItem>& outThreads,
    bool* outAccessDenied) {
    outThreads.clear();
    if (outAccessDenied) *outAccessDenied = false;
    if (!g_NtQuerySystemInformation || pid == 0) return false;

    std::vector<uint8_t> buf(384 * 1024);
    ULONG needed = 0;
    NTSTATUS st = kStatusInfoLengthMismatch;
    for (int attempt = 0; attempt < 6; ++attempt) {
        st = g_NtQuerySystemInformation(kSystemProcessInformation, buf.data(), static_cast<ULONG>(buf.size()), &needed);
        if (st != kStatusInfoLengthMismatch) break;
        size_t nextSz = static_cast<size_t>(needed) + 32768;
        if (nextSz > 16 * 1024 * 1024) break;
        buf.resize(nextSz);
    }
    if (st < 0) return false;

    auto formatSymbol = [&](uint64_t addr) -> std::wstring {
        if (addr == 0) return L"-";
        if (loadedModules) {
            for (const auto& m : *loadedModules) {
                if (m.sizeBytes > 0 && addr >= m.baseAddress && addr < m.baseAddress + m.sizeBytes) {
                    wchar_t sym[160]{};
                    std::swprintf(sym, 160, L"%s+0x%llX",
                                  m.name.c_str(),
                                  static_cast<unsigned long long>(addr - m.baseAddress));
                    return sym;
                }
            }
        }
        wchar_t hex[32]{};
        std::swprintf(hex, 32, L"0x%llX", static_cast<unsigned long long>(addr));
        return hex;
    };

    size_t offset = 0;
    while (offset + sizeof(NT_SYSTEM_PROCESS_INFORMATION_HDR) <= buf.size()) {
        const auto* spi = reinterpret_cast<const NT_SYSTEM_PROCESS_INFORMATION_HDR*>(buf.data() + offset);
        const uint32_t curPid = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(spi->UniqueProcessId));
        if (curPid == pid) {
            const size_t thrBase = offset + sizeof(NT_SYSTEM_PROCESS_INFORMATION_HDR);
            const ULONG thrCount = spi->NumberOfThreads;
            outThreads.reserve(thrCount);
            for (ULONG t = 0; t < thrCount; ++t) {
                const size_t tOff = thrBase + static_cast<size_t>(t) * sizeof(NT_SYSTEM_THREAD_INFORMATION);
                if (tOff + sizeof(NT_SYSTEM_THREAD_INFORMATION) > buf.size()) break;
                const auto* ti = reinterpret_cast<const NT_SYSTEM_THREAD_INFORMATION*>(buf.data() + tOff);

                ProcessThreadItem item{};
                item.tid            = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ti->ClientId.UniqueThread));
                item.priority       = ti->Priority;
                item.basePriority   = ti->BasePriority;
                item.threadState    = ti->ThreadState;
                item.waitReason     = ti->WaitReason;
                item.totalTime100ns = static_cast<uint64_t>(std::max<int64_t>(0, ti->KernelTime.QuadPart)) +
                                      static_cast<uint64_t>(std::max<int64_t>(0, ti->UserTime.QuadPart));
                item.startAddress   = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(ti->StartAddress));

                // Prefer Win32 user thread start address over ntdll!RtlUserThreadStart when accessible
                // Note: ThreadQuerySetWin32StartAddress requires THREAD_QUERY_INFORMATION (0x0040), not LIMITED!
                if (item.tid != 0 && g_NtQueryInformationThread) {
                    HANDLE hThr = OpenThread(THREAD_QUERY_INFORMATION | THREAD_QUERY_LIMITED_INFORMATION, FALSE, item.tid);
                    if (!hThr) {
                        hThr = OpenThread(THREAD_QUERY_LIMITED_INFORMATION, FALSE, item.tid);
                    }
                    if (hThr) {
                        PVOID win32Start = nullptr;
                        if (g_NtQueryInformationThread(hThr, kThreadQuerySetWin32StartAddress,
                                                       &win32Start, sizeof(win32Start), nullptr) >= 0 &&
                            win32Start != nullptr) {
                            item.startAddress = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(win32Start));
                        }
                        ULONG64 cyc = 0;
                        if (QueryThreadCycleTime(hThr, &cyc)) {
                            item.cycleTime = cyc;
                        }
                        CloseHandle(hThr);
                    }
                }

                item.startSymbol = formatSymbol(item.startAddress);
                item.stateText   = FormatThreadStateName(item.threadState, item.waitReason);
                outThreads.push_back(std::move(item));
            }
            return true;
        }
        if (spi->NextEntryOffset == 0) break;
        offset += spi->NextEntryOffset;
    }

    return false;
}

bool NtTelemetryCollector::QueryProcessHandles(
    uint32_t pid,
    std::vector<ProcessHandleItem>& outHandles,
    bool* outAccessDenied) const {
    outHandles.clear();
    if (outAccessDenied) *outAccessDenied = false;
    if (!g_NtQuerySystemInformation || !g_NtQueryObject || pid <= 4) {
        if (outAccessDenied) *outAccessDenied = true;
        return false;
    }

    HANDLE hProc = OpenProcess(PROCESS_DUP_HANDLE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!hProc) {
        hProc = OpenProcess(PROCESS_DUP_HANDLE, FALSE, pid);
    }
    if (!hProc) {
        if (outAccessDenied) *outAccessDenied = true;
        return false;
    }

    std::vector<uint8_t> buf(2 * 1024 * 1024);
    ULONG needed = 0;
    NTSTATUS st = kStatusInfoLengthMismatch;
    for (int attempt = 0; attempt < 7; ++attempt) {
        st = g_NtQuerySystemInformation(kSystemExtendedHandleInformation, buf.data(), static_cast<ULONG>(buf.size()), &needed);
        if (st != kStatusInfoLengthMismatch) break;
        size_t nextSz = std::max<size_t>(buf.size() * 2, static_cast<size_t>(needed) + 262144);
        if (nextSz > 48 * 1024 * 1024) break;
        buf.resize(nextSz);
    }
    if (st < 0) {
        CloseHandle(hProc);
        return false;
    }

    const auto* info = reinterpret_cast<const NT_SYSTEM_HANDLE_INFORMATION_EX*>(buf.data());
    const size_t maxEntries = (buf.size() - offsetof(NT_SYSTEM_HANDLE_INFORMATION_EX, Handles)) /
                              sizeof(NT_SYSTEM_HANDLE_TABLE_ENTRY_INFO_EX);
    const size_t count = std::min<size_t>(info->NumberOfHandles, maxEntries);
    const HANDLE selfProc = GetCurrentProcess();

    uint8_t objBuf[1024]{};
    constexpr size_t kMaxInspectHandles = 2500;

    for (size_t i = 0; i < count && outHandles.size() < kMaxInspectHandles; ++i) {
        const auto& e = info->Handles[i];
        if (static_cast<uint32_t>(e.UniqueProcessId) != pid) continue;

        ProcessHandleItem item{};
        item.handleValue   = static_cast<uint64_t>(e.HandleValue);
        item.grantedAccess = e.GrantedAccess;
        item.typeIndex     = e.ObjectTypeIndex;

        HANDLE hDup = nullptr;
        if (!DuplicateHandle(hProc, reinterpret_cast<HANDLE>(e.HandleValue), selfProc, &hDup, 0, FALSE, 0) || !hDup) {
            continue;
        }

        // 1. Resolve kernel ObjectTypeIndex -> TypeName (cached globally; ObjectTypeInformation NEVER blocks!)
        {
            SrwExclGuard lock(g_typeCacheLock);
            if (!g_typeNameCachePtr) {
                g_typeNameCachePtr = new std::unordered_map<uint16_t, std::wstring>();
                g_typeNameCachePtr->reserve(64);
            }
            auto tit = g_typeNameCachePtr->find(e.ObjectTypeIndex);
            if (tit != g_typeNameCachePtr->end()) {
                item.typeName = tit->second;
            } else {
                ULONG retLen = 0;
                if (g_NtQueryObject(hDup, kObjectTypeInformation, objBuf, sizeof(objBuf), &retLen) >= 0) {
                    const auto* ti = reinterpret_cast<const NT_OBJECT_TYPE_INFORMATION*>(objBuf);
                    if (ti->TypeName.Buffer && ti->TypeName.Length > 0) {
                        item.typeName.assign(ti->TypeName.Buffer, ti->TypeName.Length / sizeof(wchar_t));
                        g_typeNameCachePtr->emplace(e.ObjectTypeIndex, item.typeName);
                    }
                }
            }
        }
        if (item.typeName.empty()) {
            wchar_t tb[24]{};
            std::swprintf(tb, 24, L"Type %u", e.ObjectTypeIndex);
            item.typeName = tb;
        }

        // 2. Resolve Object Name safely by kernel type
        if (item.typeName == L"Process") {
            CloseHandle(hDup);
            hDup = nullptr;
            HANDLE hProcTarget = nullptr;
            if (DuplicateHandle(hProc, reinterpret_cast<HANDLE>(e.HandleValue), selfProc,
                                &hProcTarget, PROCESS_QUERY_LIMITED_INFORMATION, FALSE, 0) && hProcTarget) {
                DWORD targetPid = GetProcessId(hProcTarget);
                wchar_t pBuf[MAX_PATH]{};
                DWORD cch = MAX_PATH;
                if (QueryFullProcessImageNameW(hProcTarget, 0, pBuf, &cch) && cch > 0) {
                    item.objectName = ExtractFileName(std::wstring_view(pBuf, cch)) + L" (PID " + std::to_wstring(targetPid) + L")";
                } else if (targetPid > 0) {
                    item.objectName = L"PID " + std::to_wstring(targetPid);
                }
                CloseHandle(hProcTarget);
            }
        } else if (item.typeName == L"Thread") {
            CloseHandle(hDup);
            hDup = nullptr;
            HANDLE hThrTarget = nullptr;
            if (DuplicateHandle(hProc, reinterpret_cast<HANDLE>(e.HandleValue), selfProc,
                                &hThrTarget, THREAD_QUERY_LIMITED_INFORMATION, FALSE, 0) && hThrTarget) {
                DWORD targetTid = GetThreadId(hThrTarget);
                if (targetTid > 0) {
                    item.objectName = L"TID " + std::to_wstring(targetTid);
                }
                CloseHandle(hThrTarget);
            }
        } else if (item.typeName == L"File") {
            // Transfer hDup to deadlock-proof timed worker thread!
            std::wstring rawName;
            bool gotName = false;
            {
                SrwExclGuard wlock(g_fileWorkerLock);
                gotName = g_fileWorker.QueryFileObjectName(hDup, e.GrantedAccess, rawName);
            }
            if (gotName) {
                item.objectName = PrettifyKernelObjectName(*this, rawName);
            }
            hDup = nullptr; // Worker closed or owns hDup
        } else {
            // Non-File kernel objects (Key, Section, Mutant, Event, Directory, ALPC Port, etc.) never deadlock
            ULONG retLen = 0;
            if (g_NtQueryObject(hDup, kObjectNameInformation, objBuf, sizeof(objBuf) - sizeof(wchar_t), &retLen) >= 0) {
                const auto* us = reinterpret_cast<const NT_UNICODE_STRING*>(objBuf);
                if (us->Buffer && us->Length > 0) {
                    std::wstring_view sv(us->Buffer, us->Length / sizeof(wchar_t));
                    item.objectName = PrettifyKernelObjectName(*this, sv);
                }
            }
            CloseHandle(hDup);
            hDup = nullptr;
        }

        outHandles.push_back(std::move(item));
    }

    CloseHandle(hProc);

    // Put named handles first so the most useful File / Registry Key / Section / Mutant paths appear right at the top
    std::sort(outHandles.begin(), outHandles.end(), [](const ProcessHandleItem& a, const ProcessHandleItem& b) {
        const bool aNamed = !a.objectName.empty();
        const bool bNamed = !b.objectName.empty();
        if (aNamed != bNamed) return aNamed > bNamed;
        return a.handleValue < b.handleValue;
    });

    return true;
}
