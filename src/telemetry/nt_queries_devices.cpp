#include "nt_queries_internal.h"
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <winioctl.h>
#include <dxgi1_4.h>

namespace {
using FnCreateDXGIFactory1 = HRESULT(WINAPI*)(REFIID riid, void** ppFactory);
} // namespace

void NtTelemetryCollector::InitVolumeMap() {
    wchar_t drive[4] = L"A:";
    wchar_t target[MAX_PATH];
    for (wchar_t c = L'A'; c <= L'Z'; ++c) {
        drive[0] = c;
        if (QueryDosDeviceW(drive, target, MAX_PATH) > 0) {
            VolumeEntry ve;
            ve.devicePrefix = target;
            ve.driveLetter = drive;
            volumeMap_.push_back(std::move(ve));
        }
    }
}

void NtTelemetryCollector::InitCpuBrand() {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
                      L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",
                      0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        wchar_t buf[128]{};
        DWORD cb = sizeof(buf) - sizeof(wchar_t);
        if (RegQueryValueExW(hKey, L"ProcessorNameString", nullptr, nullptr,
                             reinterpret_cast<LPBYTE>(buf), &cb) == ERROR_SUCCESS) {
            std::wstring s = buf;
            size_t first = s.find_first_not_of(L" \t");
            size_t last = s.find_last_not_of(L" \t");
            if (first != std::wstring::npos) {
                cpuBrand_ = s.substr(first, last - first + 1);
            }
        }
        RegCloseKey(hKey);
    }
    if (cpuBrand_.empty()) {
        cpuBrand_ = L"Windows x64 Processor";
    }
}

static std::wstring TrimAsciiToWide(const char* s, size_t maxLen) {
    if (!s || maxLen == 0) return {};
    size_t len = 0;
    while (len < maxLen && s[len] != '\0') ++len;
    size_t a = 0;
    while (a < len && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    while (len > a && (s[len - 1] == ' ' || s[len - 1] == '\t' || s[len - 1] == '\r' || s[len - 1] == '\n')) --len;
    std::wstring out;
    out.reserve(len - a);
    bool prevSpace = false;
    for (size_t i = a; i < len; ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 32 || c > 126) continue;
        if (c == ' ') {
            if (prevSpace) continue;
            prevSpace = true;
        } else {
            prevSpace = false;
        }
        out.push_back(static_cast<wchar_t>(c));
    }
    return out;
}

void NtTelemetryCollector::InitDiskDrives() {
    // 1. Map logical drive letters (C:, D:, ...) -> PhysicalDrive number (works without Admin!)
    std::unordered_map<uint32_t, std::wstring> diskLettersMap;
    DWORD driveMask = GetLogicalDrives();
    for (int bit = 0; bit < 26; ++bit) {
        if ((driveMask & (1u << bit)) == 0) continue;
        wchar_t rootPath[4] = { static_cast<wchar_t>(L'A' + bit), L':', L'\\', L'\0' };
        UINT dtype = GetDriveTypeW(rootPath);
        if (dtype != DRIVE_FIXED && dtype != DRIVE_REMOVABLE) continue;

        wchar_t volPath[16];
        std::swprintf(volPath, 16, L"\\\\.\\%c:", static_cast<wchar_t>(L'A' + bit));
        HANDLE hVol = CreateFileW(
            volPath, 0,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            nullptr, OPEN_EXISTING, 0, nullptr);
        if (hVol == INVALID_HANDLE_VALUE) continue;

        alignas(VOLUME_DISK_EXTENTS) uint8_t extBuf[512]{};
        DWORD ret = 0;
        if (DeviceIoControl(hVol, IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS,
                            nullptr, 0, extBuf, sizeof(extBuf), &ret, nullptr) &&
            ret >= sizeof(VOLUME_DISK_EXTENTS)) {
            const auto* vde = reinterpret_cast<const VOLUME_DISK_EXTENTS*>(extBuf);
            for (DWORD e = 0; e < vde->NumberOfDiskExtents && e < 8; ++e) {
                uint32_t diskNum = vde->Extents[e].DiskNumber;
                auto& letters = diskLettersMap[diskNum];
                wchar_t letterBuf[4] = { static_cast<wchar_t>(L'A' + bit), L':', L'\0', L'\0' };
                if (letters.find(letterBuf) == std::wstring::npos) {
                    if (!letters.empty()) letters += L", ";
                    letters += letterBuf;
                }
            }
        }
        CloseHandle(hVol);
    }

    // 2. Open all present physical drives (0..15) with dwDesiredAccess = 0 (no Admin needed)
    for (uint32_t i = 0; i < 16; ++i) {
        wchar_t devPath[32];
        std::swprintf(devPath, 32, L"\\\\.\\PhysicalDrive%u", i);
        HANDLE hDisk = CreateFileW(
            devPath, 0,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            nullptr, OPEN_EXISTING, 0, nullptr);
        if (hDisk == INVALID_HANDLE_VALUE) continue;

        DiskDriveState st{};
        st.driveIndex = i;
        st.handle = hDisk;
        auto lit = diskLettersMap.find(i);
        if (lit != diskLettersMap.end()) {
            st.driveLetters = lit->second;
        }

        // Query friendly model name (e.g. Samsung SSD 980 PRO)
        STORAGE_PROPERTY_QUERY spq{};
        spq.PropertyId = StorageDeviceProperty;
        spq.QueryType = PropertyStandardQuery;
        uint8_t descBuf[1024]{};
        DWORD retBytes = 0;
        if (DeviceIoControl(hDisk, IOCTL_STORAGE_QUERY_PROPERTY,
                            &spq, sizeof(spq), descBuf, sizeof(descBuf), &retBytes, nullptr) &&
            retBytes >= sizeof(STORAGE_DEVICE_DESCRIPTOR)) {
            const auto* sdd = reinterpret_cast<const STORAGE_DEVICE_DESCRIPTOR*>(descBuf);
            std::wstring vendor, product;
            if (sdd->VendorIdOffset > 0 && sdd->VendorIdOffset < retBytes) {
                vendor = TrimAsciiToWide(reinterpret_cast<const char*>(descBuf + sdd->VendorIdOffset),
                                         retBytes - sdd->VendorIdOffset);
            }
            if (sdd->ProductIdOffset > 0 && sdd->ProductIdOffset < retBytes) {
                product = TrimAsciiToWide(reinterpret_cast<const char*>(descBuf + sdd->ProductIdOffset),
                                          retBytes - sdd->ProductIdOffset);
            }
            if (!vendor.empty() && !product.empty() && !ContainsIgnoreCase(product, vendor)) {
                st.modelName = vendor + L" " + product;
            } else if (!product.empty()) {
                st.modelName = std::move(product);
            } else {
                st.modelName = std::move(vendor);
            }
        }
        if (st.modelName.empty()) {
            wchar_t fallback[32];
            std::swprintf(fallback, 32, L"物理硬盘 %u", i);
            st.modelName = fallback;
        }

        DISK_PERFORMANCE dp{};
        DWORD bytesReturned = 0;
        if (DeviceIoControl(hDisk, IOCTL_DISK_PERFORMANCE, nullptr, 0, &dp, sizeof(dp), &bytesReturned, nullptr)) {
            st.bytesRead    = dp.BytesRead.QuadPart;
            st.bytesWritten = dp.BytesWritten.QuadPart;
            st.idleTime     = dp.IdleTime.QuadPart;
            st.valid        = true;
        }
        diskDrives_.push_back(std::move(st));
    }
}

void NtTelemetryCollector::InitGpuAdapters() {
    if (gpuInitialized_) return;
    gpuInitialized_ = true;

    HMODULE hDxgi = LoadLibraryW(L"dxgi.dll");
    if (!hDxgi) return;
    auto fnCreate = reinterpret_cast<FnCreateDXGIFactory1>(GetProcAddress(hDxgi, "CreateDXGIFactory1"));
    if (fnCreate) {
        ComPtr<IDXGIFactory1> factory;
        if (SUCCEEDED(fnCreate(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(factory.GetAddressOf()))) && factory) {
            for (UINT idx = 0; idx < 8; ++idx) {
                ComPtr<IDXGIAdapter1> adapter1;
                if (factory->EnumAdapters1(idx, adapter1.GetAddressOf()) == DXGI_ERROR_NOT_FOUND) break;
                if (!adapter1) continue;

                DXGI_ADAPTER_DESC1 desc{};
                if (FAILED(adapter1->GetDesc1(&desc))) continue;
                if ((desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0) continue;

                bool dup = false;
                for (const auto& existing : gpuAdapters_) {
                    if (existing.luid.LowPart == desc.AdapterLuid.LowPart &&
                        existing.luid.HighPart == desc.AdapterLuid.HighPart) {
                        dup = true;
                        break;
                    }
                }
                if (dup) continue;

                GpuAdapterState gs{};
                gs.luid = desc.AdapterLuid;
                gs.name = desc.Description;
                gs.dedicatedVramBytes = static_cast<uint64_t>(desc.DedicatedVideoMemory);
                gs.sharedMemBytes     = static_cast<uint64_t>(desc.SharedSystemMemory);

                if (NtInternal::g_D3DKMTQueryStatistics) {
                    D3DKMT_QUERYSTATISTICS qs{};
                    qs.Type = D3DKMT_QUERYSTATISTICS_ADAPTER;
                    qs.AdapterLuid = gs.luid;
                    if (NtInternal::g_D3DKMTQueryStatistics(&qs) >= 0) {
                        gs.nodeCount    = std::min<uint32_t>(qs.QueryResult.AdapterInformation.NodeCount, 64u);
                        gs.segmentCount = std::min<uint32_t>(qs.QueryResult.AdapterInformation.NbSegments, 64u);
                        gs.prevNodeRunTime.assign(gs.nodeCount, 0);
                    }
                }
                gpuAdapters_.push_back(std::move(gs));
            }
        }
    }
    // Unload dxgi.dll immediately after one-time LUID/Name enumeration to keep Private Working Set minimal!
    FreeLibrary(hDxgi);

    // Sort primary GPU first (largest dedicated VRAM first — discrete GPU preferred)
    std::stable_sort(gpuAdapters_.begin(), gpuAdapters_.end(), [](const GpuAdapterState& a, const GpuAdapterState& b) {
        return a.dedicatedVramBytes > b.dedicatedVramBytes;
    });
}

std::wstring NtTelemetryCollector::NormalizeNtPath(std::wstring_view rawPath) const {
    if (rawPath.empty()) return {};
    if (rawPath.starts_with(L"\\??\\")) {
        rawPath.remove_prefix(4);
    }
    for (const auto& ve : volumeMap_) {
        if (rawPath.size() >= ve.devicePrefix.size() &&
            EqualsIgnoreCase(rawPath.substr(0, ve.devicePrefix.size()), ve.devicePrefix) &&
            (rawPath.size() == ve.devicePrefix.size() || rawPath[ve.devicePrefix.size()] == L'\\')) {
            std::wstring res = ve.driveLetter;
            res.append(rawPath.substr(ve.devicePrefix.size()));
            return res;
        }
    }
    return std::wstring(rawPath);
}

void NtTelemetryCollector::SampleDiskIo(double dtSec, double fallbackProcIoRate, SystemSnapshot& outSystem) {
    outSystem.disks.clear();
    outSystem.disks.reserve(diskDrives_.size());

    int64_t deltaRead = 0;
    int64_t deltaWrite = 0;
    bool anyValid = false;

    for (auto& d : diskDrives_) {
        if (d.handle == INVALID_HANDLE_VALUE) continue;
        DiskDriveSnapshot snap{};
        snap.driveIndex   = d.driveIndex;
        snap.driveLetters = d.driveLetters;
        snap.modelName    = d.modelName;

        DISK_PERFORMANCE dp{};
        DWORD bytesReturned = 0;
        if (DeviceIoControl(d.handle, IOCTL_DISK_PERFORMANCE, nullptr, 0, &dp, sizeof(dp), &bytesReturned, nullptr)) {
            if (d.valid && dtSec > 0.001) {
                int64_t dR = (dp.BytesRead.QuadPart >= d.bytesRead) ? (dp.BytesRead.QuadPart - d.bytesRead) : 0;
                int64_t dW = (dp.BytesWritten.QuadPart >= d.bytesWritten) ? (dp.BytesWritten.QuadPart - d.bytesWritten) : 0;
                deltaRead  += dR;
                deltaWrite += dW;
                snap.readBytesPerSec  = static_cast<double>(dR) / dtSec;
                snap.writeBytesPerSec = static_cast<double>(dW) / dtSec;

                if (dR > 0 || dW > 0) {
                    int64_t dIdle = (dp.IdleTime.QuadPart >= d.idleTime) ? (dp.IdleTime.QuadPart - d.idleTime) : 0;
                    double elapsed100ns = dtSec * 10000000.0;
                    double busyRatio = 1.0 - (static_cast<double>(dIdle) / std::max(1.0, elapsed100ns));
                    snap.activePercent = std::clamp(busyRatio * 100.0, 0.0, 100.0);
                }
                anyValid = true;
            }
            d.bytesRead    = dp.BytesRead.QuadPart;
            d.bytesWritten = dp.BytesWritten.QuadPart;
            d.idleTime     = dp.IdleTime.QuadPart;
            d.valid        = true;
        } else {
            DWORD err = GetLastError();
            if (err == ERROR_DEVICE_NOT_CONNECTED || err == ERROR_NOT_READY || err == ERROR_FILE_NOT_FOUND) {
                CloseHandle(d.handle);
                d.handle = INVALID_HANDLE_VALUE;
                d.valid = false;
                continue;
            }
        }
        outSystem.disks.push_back(std::move(snap));
    }

    if (anyValid && dtSec > 0.001) {
        outSystem.diskReadBytesPerSec  = static_cast<double>(deltaRead) / dtSec;
        outSystem.diskWriteBytesPerSec = static_cast<double>(deltaWrite) / dtSec;
    } else if (dtSec > 0.001) {
        outSystem.diskReadBytesPerSec  = fallbackProcIoRate;
        outSystem.diskWriteBytesPerSec = 0.0;
    }
}

void NtTelemetryCollector::SampleGpuMetrics(double dtSec, SystemSnapshot& outSystem) {
    if (gpuAdapters_.empty()) {
        outSystem.gpuAvailable = false;
        return;
    }

    size_t bestIdx = 0;
    double bestUsage = 0.0;

    const double elapsed100ns = dtSec * 10000000.0;
    for (size_t a = 0; a < gpuAdapters_.size(); ++a) {
        auto& g = gpuAdapters_[a];
        double maxNodePct = 0.0;

        if (NtInternal::g_D3DKMTQueryStatistics && g.nodeCount > 0) {
            for (uint32_t n = 0; n < g.nodeCount; ++n) {
                D3DKMT_QUERYSTATISTICS qs{};
                qs.Type = D3DKMT_QUERYSTATISTICS_NODE;
                qs.AdapterLuid = g.luid;
                qs.QueryNode.NodeId = n;
                if (NtInternal::g_D3DKMTQueryStatistics(&qs) >= 0) {
                    int64_t curRun = qs.QueryResult.NodeInformation.GlobalInformation.RunningTime.QuadPart;
                    if (g.hasPrevRun && elapsed100ns > 1000.0 && curRun >= g.prevNodeRunTime[n]) {
                        double pct = static_cast<double>(curRun - g.prevNodeRunTime[n]) * 100.0 / elapsed100ns;
                        if (pct > maxNodePct) maxNodePct = pct;
                    }
                    g.prevNodeRunTime[n] = curRun;
                }
            }
            g.hasPrevRun = true;
        }

        double curUsage = std::clamp(maxNodePct, 0.0, 100.0);
        // Prefer discrete/primary GPU unless another hardware GPU is actively loaded (> 2% while primary is idle)
        if (a == 0) {
            bestIdx = 0;
            bestUsage = curUsage;
        } else if (curUsage > bestUsage + 2.0 && bestUsage < 2.0) {
            bestIdx = a;
            bestUsage = curUsage;
        }
    }

    const auto& chosen = gpuAdapters_[bestIdx];
    outSystem.gpuAvailable    = true;
    outSystem.gpuName         = chosen.name;
    outSystem.gpuUsagePercent = bestUsage;

    // Query system-wide GPU VRAM across all processes via D3DKMT_QUERYSTATISTICS_SEGMENT (Task Manager exact!)
    uint64_t localUsed = 0;
    uint64_t localLimit = 0;
    uint64_t sharedUsed = 0;
    uint64_t sharedLimit = 0;
    if (NtInternal::g_D3DKMTQueryStatistics && chosen.segmentCount > 0) {
        for (uint32_t s = 0; s < chosen.segmentCount; ++s) {
            D3DKMT_QUERYSTATISTICS qs{};
            qs.Type = D3DKMT_QUERYSTATISTICS_SEGMENT;
            qs.AdapterLuid = chosen.luid;
            qs.QuerySegment.SegmentId = s;
            if (NtInternal::g_D3DKMTQueryStatistics(&qs) >= 0) {
                const auto& seg = qs.QueryResult.SegmentInformation;
                if (seg.Aperture == 0) {
                    localUsed  += static_cast<uint64_t>(seg.BytesResident);
                    localLimit += static_cast<uint64_t>(seg.CommitLimit);
                } else {
                    sharedUsed  += static_cast<uint64_t>(seg.BytesResident);
                    sharedLimit += static_cast<uint64_t>(seg.CommitLimit);
                }
            }
        }
    }

    const bool hasDedicated = (chosen.dedicatedVramBytes >= 256ULL * 1024 * 1024);
    if (hasDedicated) {
        outSystem.gpuVramUsedBytes  = localUsed;
        outSystem.gpuVramTotalBytes = (chosen.dedicatedVramBytes > 0) ? chosen.dedicatedVramBytes : localLimit;
    } else {
        // Integrated GPU (unified/shared memory): report combined local + shared resident VRAM
        outSystem.gpuVramUsedBytes  = localUsed + sharedUsed;
        outSystem.gpuVramTotalBytes = (chosen.sharedMemBytes > 0) ? chosen.sharedMemBytes : (localLimit + sharedLimit);
    }
    if (outSystem.gpuVramTotalBytes > 0 && outSystem.gpuVramUsedBytes > outSystem.gpuVramTotalBytes) {
        outSystem.gpuVramUsedBytes = outSystem.gpuVramTotalBytes;
    }
}

void NtTelemetryCollector::SampleNetworkIo(double dtSec, SystemSnapshot& outSystem) {
    PMIB_IF_TABLE2 table = nullptr;
    if (GetIfTable2(&table) != NO_ERROR || !table) {
        return;
    }

    uint64_t deltaRecv = 0;
    uint64_t deltaSend = 0;
    curNicScratch_.clear();

    for (ULONG i = 0; i < table->NumEntries; ++i) {
        const MIB_IF_ROW2& row = table->Table[i];
        if (row.InterfaceAndOperStatusFlags.FilterInterface) continue;
        if (row.OperStatus != IfOperStatusUp) continue;
        if (row.Type == IF_TYPE_SOFTWARE_LOOPBACK || row.Type == IF_TYPE_TUNNEL) continue;

        uint64_t luid = row.InterfaceLuid.Value;
        NicCounters cur{ row.InOctets, row.OutOctets };
        curNicScratch_[luid] = cur;

        if (hasPrevNic_) {
            auto it = prevNicMap_.find(luid);
            if (it != prevNicMap_.end()) {
                if (cur.inOctets >= it->second.inOctets) {
                    deltaRecv += (cur.inOctets - it->second.inOctets);
                }
                if (cur.outOctets >= it->second.outOctets) {
                    deltaSend += (cur.outOctets - it->second.outOctets);
                }
            }
        }
    }

    FreeMibTable(table);
    prevNicMap_.swap(curNicScratch_);

    if (hasPrevNic_ && dtSec > 0.001) {
        outSystem.netRecvBytesPerSec = static_cast<double>(deltaRecv) / dtSec;
        outSystem.netSendBytesPerSec = static_cast<double>(deltaSend) / dtSec;
    }
    hasPrevNic_ = true;
}

