#include "nt_queries_internal.h"
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <winioctl.h>
#include <dxgi1_4.h>

namespace {
using FnCreateDXGIFactory1 = HRESULT(WINAPI*)(REFIID riid, void** ppFactory);

std::wstring FormatIpv4Bytes(const uint8_t b[4]) {
    wchar_t buf[32]{};
    std::swprintf(buf, 32, L"%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
    return buf;
}

std::wstring FormatIpv6Bytes(const uint8_t b[16]) {
    // Compact standard IPv6 formatting without pulling ws2_32.dll
    uint16_t words[8]{};
    for (int i = 0; i < 8; ++i) {
        words[i] = static_cast<uint16_t>((static_cast<uint16_t>(b[i * 2]) << 8) | b[i * 2 + 1]);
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
    std::wstring out;
    out.reserve(40);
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
    return out;
}

uint16_t ReadLe16(const uint8_t* p) noexcept {
    return static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8));
}

uint32_t ReadLe32(const uint8_t* p) noexcept {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}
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
        DWORD mhz = 0;
        DWORD mhzCb = sizeof(mhz);
        DWORD mhzType = 0;
        if (RegQueryValueExW(hKey, L"~MHz", nullptr, &mhzType,
                             reinterpret_cast<LPBYTE>(&mhz), &mhzCb) == ERROR_SUCCESS &&
            mhzType == REG_DWORD && mhz > 0) {
            cpuSpecs_.baseSpeedMhz = mhz;
        }
        RegCloseKey(hKey);
    }
    if (cpuBrand_.empty()) {
        cpuBrand_ = L"Windows x64 Processor";
    }

    SYSTEM_INFO sysInfo{};
    GetNativeSystemInfo(&sysInfo);
    cpuSpecs_.logicalProcessors = sysInfo.dwNumberOfProcessors > 0 ? sysInfo.dwNumberOfProcessors : 1;
    cpuSpecs_.virtualizationEnabled = (IsProcessorFeaturePresent(PF_VIRT_FIRMWARE_ENABLED) != FALSE);

    DWORD len = 0;
    GetLogicalProcessorInformationEx(RelationAll, nullptr, &len);
    if (len > 0 && len <= 512 * 1024) {
        std::vector<uint8_t> buf(len);
        if (GetLogicalProcessorInformationEx(
                RelationAll,
                reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buf.data()),
                &len)) {
            uint32_t sockets = 0;
            uint32_t cores = 0;
            uint64_t l1 = 0, l2 = 0, l3 = 0;
            size_t off = 0;
            while (off + sizeof(LOGICAL_PROCESSOR_RELATIONSHIP) + sizeof(DWORD) <= len) {
                const auto* info = reinterpret_cast<const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(buf.data() + off);
                if (info->Size == 0 || off + info->Size > len) break;
                if (info->Relationship == RelationProcessorPackage) {
                    ++sockets;
                } else if (info->Relationship == RelationProcessorCore) {
                    ++cores;
                } else if (info->Relationship == RelationCache) {
                    if (info->Cache.Level == 1) l1 += info->Cache.CacheSize;
                    else if (info->Cache.Level == 2) l2 += info->Cache.CacheSize;
                    else if (info->Cache.Level == 3) l3 += info->Cache.CacheSize;
                }
                off += info->Size;
            }
            if (sockets > 0) cpuSpecs_.sockets = sockets;
            if (cores > 0) cpuSpecs_.physicalCores = cores;
            else cpuSpecs_.physicalCores = cpuSpecs_.logicalProcessors;
            cpuSpecs_.l1CacheBytes = l1;
            cpuSpecs_.l2CacheBytes = l2;
            cpuSpecs_.l3CacheBytes = l3;
        }
    }
}

void NtTelemetryCollector::InitMemorySpecs() {
    MEMORYSTATUSEX memSt{};
    memSt.dwLength = sizeof(memSt);
    uint64_t osTotalBytes = 0;
    if (GlobalMemoryStatusEx(&memSt)) {
        osTotalBytes = memSt.ullTotalPhys;
    }

    ULONGLONG installedKb = 0;
    if (GetPhysicallyInstalledSystemMemory(&installedKb) && installedKb > 0) {
        uint64_t installedBytes = static_cast<uint64_t>(installedKb) * 1024ULL;
        if (installedBytes > osTotalBytes && osTotalBytes > 0) {
            memSpecs_.hardwareReservedBytes = installedBytes - osTotalBytes;
        }
    }

    // Parse raw SMBIOS Type 17 (Memory Device) — <0.1 ms, zero WMI overhead!
    const DWORD rsmbSig = (static_cast<DWORD>('R') << 24) |
                          (static_cast<DWORD>('S') << 16) |
                          (static_cast<DWORD>('M') << 8)  |
                          static_cast<DWORD>('B');
    UINT sz = GetSystemFirmwareTable(rsmbSig, 0, nullptr, 0);
    if (sz < 16 || sz > 256 * 1024) return;

    std::vector<uint8_t> raw(sz);
    if (GetSystemFirmwareTable(rsmbSig, 0, raw.data(), sz) != sz) return;

    // RawSMBIOSData header is 8 bytes: Used20CallingMethod(1), Major(1), Minor(1), DmiRev(1), Length(4)
    const DWORD tableLen = ReadLe32(raw.data() + 4);
    const size_t endOff = std::min<size_t>(sz, 8u + static_cast<size_t>(tableLen));
    size_t pos = 8;

    uint32_t slotsTotal = 0;
    uint32_t slotsUsed = 0;
    uint32_t bestSpeed = 0;
    uint8_t bestFormFactor = 0;
    uint64_t smbiosInstalledBytes = 0;

    while (pos + 4 <= endOff) {
        const uint8_t type = raw[pos];
        const uint8_t len  = raw[pos + 1];
        if (len < 4 || pos + len > endOff) break;

        if (type == 17 && len >= 0x15) {
            ++slotsTotal;
            const uint16_t sizeField = ReadLe16(raw.data() + pos + 0x0C);
            if (sizeField != 0 && sizeField != 0xFFFF) {
                ++slotsUsed;
                if (sizeField == 0x7FFF && len >= 0x20) {
                    uint32_t extMb = ReadLe32(raw.data() + pos + 0x1C) & 0x7FFFFFFFu;
                    smbiosInstalledBytes += static_cast<uint64_t>(extMb) * 1024ULL * 1024ULL;
                } else if ((sizeField & 0x8000u) != 0) {
                    smbiosInstalledBytes += static_cast<uint64_t>(sizeField & 0x7FFFu) * 1024ULL;
                } else {
                    smbiosInstalledBytes += static_cast<uint64_t>(sizeField) * 1024ULL * 1024ULL;
                }

                const uint8_t ff = raw[pos + 0x0E];
                if (bestFormFactor == 0 && ff != 0 && ff != 0x02) {
                    bestFormFactor = ff;
                }

                uint32_t modSpeed = 0;
                if (len >= 0x17) modSpeed = ReadLe16(raw.data() + pos + 0x15);
                if (len >= 0x22) {
                    uint16_t cfgSpeed = ReadLe16(raw.data() + pos + 0x20);
                    if (cfgSpeed == 0xFFFF && len >= 0x5C) {
                        uint32_t extCfg = ReadLe32(raw.data() + pos + 0x58);
                        if (extCfg > 0) modSpeed = extCfg;
                    } else if (cfgSpeed > 0) {
                        modSpeed = cfgSpeed;
                    }
                }
                if (modSpeed > bestSpeed && modSpeed <= 20000) {
                    bestSpeed = modSpeed;
                }
            }
        }

        // Advance past unformatted string section (terminated by double NUL \0\0)
        size_t strPos = pos + len;
        while (strPos + 1 < endOff && !(raw[strPos] == 0 && raw[strPos + 1] == 0)) {
            ++strPos;
        }
        pos = strPos + 2;
        if (type == 127) break; // End-of-Table
    }

    memSpecs_.slotsTotal = slotsTotal;
    memSpecs_.slotsUsed  = slotsUsed;
    memSpecs_.speedMts   = bestSpeed;
    switch (bestFormFactor) {
    case 0x09: memSpecs_.formFactor = L"DIMM"; break;
    case 0x0B: memSpecs_.formFactor = L"Row of chips"; break;
    case 0x0C:
    case 0x0D: memSpecs_.formFactor = L"SODIMM"; break;
    default: break;
    }
    if (memSpecs_.hardwareReservedBytes == 0 && smbiosInstalledBytes > osTotalBytes && osTotalBytes > 0) {
        memSpecs_.hardwareReservedBytes = smbiosInstalledBytes - osTotalBytes;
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
    wchar_t winDir[MAX_PATH]{};
    UINT winLen = GetWindowsDirectoryW(winDir, MAX_PATH);
    const wchar_t sysDriveCh = (winLen >= 2 && winDir[1] == L':')
        ? static_cast<wchar_t>(std::towupper(winDir[0])) : L'C';

    struct DiskVolumeAgg {
        std::wstring letters;
        uint64_t formattedBytes = 0;
        bool isSystem = false;
        bool hasPageFile = false;
    };
    std::unordered_map<uint32_t, DiskVolumeAgg> diskVolMap;

    DWORD driveMask = GetLogicalDrives();
    for (int bit = 0; bit < 26; ++bit) {
        if ((driveMask & (1u << bit)) == 0) continue;
        const wchar_t drvCh = static_cast<wchar_t>(L'A' + bit);
        wchar_t rootPath[4] = { drvCh, L':', L'\\', L'\0' };
        UINT dtype = GetDriveTypeW(rootPath);
        if (dtype != DRIVE_FIXED && dtype != DRIVE_REMOVABLE) continue;

        ULARGE_INTEGER totalBytes{};
        uint64_t volCap = 0;
        if (GetDiskFreeSpaceExW(rootPath, nullptr, &totalBytes, nullptr)) {
            volCap = totalBytes.QuadPart;
        }
        wchar_t pfPath[24]{};
        std::swprintf(pfPath, 24, L"%c:\\pagefile.sys", drvCh);
        DWORD pfAttr = GetFileAttributesW(pfPath);
        const bool hasPf = (pfAttr != INVALID_FILE_ATTRIBUTES) ||
                           (pfAttr == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_SHARING_VIOLATION);

        wchar_t volPath[16];
        std::swprintf(volPath, 16, L"\\\\.\\%c:", drvCh);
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
                auto& agg = diskVolMap[diskNum];
                wchar_t letterBuf[4] = { drvCh, L':', L'\0', L'\0' };
                if (agg.letters.find(letterBuf) == std::wstring::npos) {
                    if (!agg.letters.empty()) agg.letters += L" ";
                    agg.letters += letterBuf;
                    agg.formattedBytes += volCap;
                }
                if (drvCh == sysDriveCh) agg.isSystem = true;
                if (hasPf) agg.hasPageFile = true;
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
        auto lit = diskVolMap.find(i);
        if (lit != diskVolMap.end()) {
            st.driveLetters   = lit->second.letters;
            st.formattedBytes = lit->second.formattedBytes;
            st.isSystemDisk   = lit->second.isSystem;
            st.hasPageFile    = lit->second.hasPageFile;
        }

        // Query raw capacity via IOCTL_DISK_GET_LENGTH_INFO (fallback to IOCTL_DISK_GET_DRIVE_GEOMETRY_EX)
        GET_LENGTH_INFORMATION lenInfo{};
        DWORD lenRet = 0;
        if (DeviceIoControl(hDisk, IOCTL_DISK_GET_LENGTH_INFO, nullptr, 0, &lenInfo, sizeof(lenInfo), &lenRet, nullptr) &&
            lenInfo.Length.QuadPart > 0) {
            st.capacityBytes = static_cast<uint64_t>(lenInfo.Length.QuadPart);
        } else {
            uint8_t geoBuf[256]{};
            if (DeviceIoControl(hDisk, IOCTL_DISK_GET_DRIVE_GEOMETRY_EX, nullptr, 0, geoBuf, sizeof(geoBuf), &lenRet, nullptr) &&
                lenRet >= sizeof(DISK_GEOMETRY_EX)) {
                const auto* gx = reinterpret_cast<const DISK_GEOMETRY_EX*>(geoBuf);
                if (gx->DiskSize.QuadPart > 0) {
                    st.capacityBytes = static_cast<uint64_t>(gx->DiskSize.QuadPart);
                }
            }
        }
        if (st.capacityBytes == 0) st.capacityBytes = st.formattedBytes;

        // Query friendly model name & storage bus type
        STORAGE_PROPERTY_QUERY spq{};
        spq.PropertyId = StorageDeviceProperty;
        spq.QueryType = PropertyStandardQuery;
        uint8_t descBuf[1024]{};
        DWORD retBytes = 0;
        STORAGE_BUS_TYPE busType = BusTypeUnknown;
        if (DeviceIoControl(hDisk, IOCTL_STORAGE_QUERY_PROPERTY,
                            &spq, sizeof(spq), descBuf, sizeof(descBuf), &retBytes, nullptr) &&
            retBytes >= sizeof(STORAGE_DEVICE_DESCRIPTOR)) {
            const auto* sdd = reinterpret_cast<const STORAGE_DEVICE_DESCRIPTOR*>(descBuf);
            busType = sdd->BusType;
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
            std::swprintf(fallback, 32, L"Disk %u", i);
            st.modelName = fallback;
        }

        // Determine media type tag matching Win11 Task Manager: SSD (NVMe) / SSD (SATA) / HDD / USB
        if (busType == BusTypeNvme) {
            st.mediaTypeTag = L"SSD (NVMe)";
        } else if (busType == BusTypeUsb) {
            st.mediaTypeTag = L"USB";
        } else {
            struct LocalSeekPenaltyDesc {
                DWORD Version;
                DWORD Size;
                BOOLEAN IncursSeekPenalty;
            } spd{};
            STORAGE_PROPERTY_QUERY seekQ{};
            seekQ.PropertyId = static_cast<STORAGE_PROPERTY_ID>(7); // StorageDeviceSeekPenaltyProperty
            seekQ.QueryType  = PropertyStandardQuery;
            DWORD seekRet = 0;
            if (DeviceIoControl(hDisk, IOCTL_STORAGE_QUERY_PROPERTY,
                                &seekQ, sizeof(seekQ), &spd, sizeof(spd), &seekRet, nullptr) &&
                seekRet >= sizeof(spd)) {
                if (!spd.IncursSeekPenalty) {
                    st.mediaTypeTag = (busType == BusTypeSata) ? L"SSD (SATA)" : L"SSD";
                } else {
                    st.mediaTypeTag = L"HDD";
                }
            } else if (ContainsIgnoreCase(st.modelName, L"NVMe")) {
                st.mediaTypeTag = L"SSD (NVMe)";
            } else if (ContainsIgnoreCase(st.modelName, L"SSD")) {
                st.mediaTypeTag = L"SSD";
            } else {
                st.mediaTypeTag = L"SSD/HDD";
            }
        }

        DISK_PERFORMANCE dp{};
        DWORD bytesReturned = 0;
        if (DeviceIoControl(hDisk, IOCTL_DISK_PERFORMANCE, nullptr, 0, &dp, sizeof(dp), &bytesReturned, nullptr)) {
            st.bytesRead    = dp.BytesRead.QuadPart;
            st.bytesWritten = dp.BytesWritten.QuadPart;
            st.idleTime     = dp.IdleTime.QuadPart;
            st.ioTime       = dp.ReadTime.QuadPart + dp.WriteTime.QuadPart;
            st.ioCount      = dp.ReadCount + dp.WriteCount;
            st.valid        = true;
        }
        diskDrives_.push_back(std::move(st));
    }
}

void NtTelemetryCollector::InitGpuAdapters() {
    if (gpuInitialized_) return;
    gpuInitialized_ = true;

    // Pre-read Display Class driver versions by adapter description
    std::unordered_map<std::wstring, std::wstring> descToDriverVer;
    HKEY hClass = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
                      L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}",
                      0, KEY_READ, &hClass) == ERROR_SUCCESS) {
        for (uint32_t k = 0; k < 16; ++k) {
            wchar_t sub[16]{};
            std::swprintf(sub, 16, L"%04u", k);
            HKEY hSub = nullptr;
            if (RegOpenKeyExW(hClass, sub, 0, KEY_READ, &hSub) == ERROR_SUCCESS) {
                wchar_t desc[128]{}, ver[64]{};
                DWORD cbD = sizeof(desc) - sizeof(wchar_t), cbV = sizeof(ver) - sizeof(wchar_t);
                if (RegQueryValueExW(hSub, L"DriverDesc", nullptr, nullptr, reinterpret_cast<LPBYTE>(desc), &cbD) == ERROR_SUCCESS &&
                    RegQueryValueExW(hSub, L"DriverVersion", nullptr, nullptr, reinterpret_cast<LPBYTE>(ver), &cbV) == ERROR_SUCCESS &&
                    desc[0] != L'\0' && ver[0] != L'\0') {
                    descToDriverVer[ToLowerW(desc)] = ver;
                }
                RegCloseKey(hSub);
            }
        }
        RegCloseKey(hClass);
    }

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
                auto vit = descToDriverVer.find(ToLowerW(gs.name));
                if (vit != descToDriverVer.end()) {
                    gs.driverVersion = vit->second;
                }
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
    std::sort(gpuAdapters_.begin(), gpuAdapters_.end(), [](const GpuAdapterState& a, const GpuAdapterState& b) {
        if (a.dedicatedVramBytes != b.dedicatedVramBytes) return a.dedicatedVramBytes > b.dedicatedVramBytes;
        if (a.sharedMemBytes != b.sharedMemBytes) return a.sharedMemBytes > b.sharedMemBytes;
        if (a.luid.HighPart != b.luid.HighPart) return a.luid.HighPart < b.luid.HighPart;
        return a.luid.LowPart < b.luid.LowPart;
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
        snap.driveIndex     = d.driveIndex;
        snap.driveLetters   = d.driveLetters;
        snap.modelName      = d.modelName;
        snap.mediaTypeTag   = d.mediaTypeTag;
        snap.capacityBytes  = d.capacityBytes;
        snap.formattedBytes = d.formattedBytes;
        snap.isSystemDisk   = d.isSystemDisk;
        snap.hasPageFile    = d.hasPageFile;

        DISK_PERFORMANCE dp{};
        DWORD bytesReturned = 0;
        if (DeviceIoControl(d.handle, IOCTL_DISK_PERFORMANCE, nullptr, 0, &dp, sizeof(dp), &bytesReturned, nullptr)) {
            const int64_t curIoTime = dp.ReadTime.QuadPart + dp.WriteTime.QuadPart;
            const uint32_t curIoCnt = dp.ReadCount + dp.WriteCount;
            if (d.valid && dtSec > 0.001) {
                int64_t dR = (dp.BytesRead.QuadPart >= d.bytesRead) ? (dp.BytesRead.QuadPart - d.bytesRead) : 0;
                int64_t dW = (dp.BytesWritten.QuadPart >= d.bytesWritten) ? (dp.BytesWritten.QuadPart - d.bytesWritten) : 0;
                deltaRead  += dR;
                deltaWrite += dW;
                snap.readBytesPerSec  = static_cast<double>(dR) / dtSec;
                snap.writeBytesPerSec = static_cast<double>(dW) / dtSec;

                const uint32_t dCnt = (curIoCnt >= d.ioCount) ? (curIoCnt - d.ioCount) : 0;
                if (dR > 0 || dW > 0 || dCnt > 0) {
                    int64_t dIdle = (dp.IdleTime.QuadPart >= d.idleTime) ? (dp.IdleTime.QuadPart - d.idleTime) : 0;
                    double elapsed100ns = dtSec * 10000000.0;
                    double busyRatio = 1.0 - (static_cast<double>(dIdle) / std::max(1.0, elapsed100ns));
                    snap.activePercent = std::clamp(busyRatio * 100.0, 0.0, 100.0);
                    if (dCnt > 0 && curIoTime >= d.ioTime) {
                        double totalMs = static_cast<double>(curIoTime - d.ioTime) / 10000.0;
                        snap.avgResponseMs = std::clamp(totalMs / static_cast<double>(dCnt), 0.0, 9999.0);
                    }
                }
                anyValid = true;
            }
            d.bytesRead    = dp.BytesRead.QuadPart;
            d.bytesWritten = dp.BytesWritten.QuadPart;
            d.idleTime     = dp.IdleTime.QuadPart;
            d.ioTime       = curIoTime;
            d.ioCount      = curIoCnt;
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
    outSystem.gpus.clear();
    if (gpuAdapters_.empty()) {
        outSystem.gpuAvailable = false;
        return;
    }

    size_t bestIdx = 0;
    double bestUsage = 0.0;
    const double elapsed100ns = dtSec * 10000000.0;

    outSystem.gpus.reserve(gpuAdapters_.size());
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

        const double curUsage = std::clamp(maxNodePct, 0.0, 100.0);
        if (a == 0) {
            bestIdx = 0;
            bestUsage = curUsage;
        } else if (curUsage > bestUsage + 2.0 && bestUsage < 2.0) {
            bestIdx = a;
            bestUsage = curUsage;
        }

        uint64_t localUsed = 0, localLimit = 0, sharedUsed = 0, sharedLimit = 0;
        if (NtInternal::g_D3DKMTQueryStatistics && g.segmentCount > 0) {
            for (uint32_t s = 0; s < g.segmentCount; ++s) {
                D3DKMT_QUERYSTATISTICS qs{};
                qs.Type = D3DKMT_QUERYSTATISTICS_SEGMENT;
                qs.AdapterLuid = g.luid;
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

        GpuAdapterSnapshot gs{};
        gs.adapterIndex        = static_cast<uint32_t>(a);
        gs.name                = g.name;
        gs.driverVersion       = g.driverVersion;
        gs.usagePercent        = curUsage;
        gs.dedicatedUsedBytes  = localUsed;
        gs.dedicatedTotalBytes = (g.dedicatedVramBytes > 0) ? g.dedicatedVramBytes : localLimit;
        gs.sharedUsedBytes     = sharedUsed;
        gs.sharedTotalBytes    = (g.sharedMemBytes > 0) ? g.sharedMemBytes : sharedLimit;
        gs.engineCount         = g.nodeCount;
        gs.isDiscrete          = (g.dedicatedVramBytes >= 1024ULL * 1024ULL * 1024ULL);
        if (gs.dedicatedTotalBytes > 0 && gs.dedicatedUsedBytes > gs.dedicatedTotalBytes) {
            gs.dedicatedUsedBytes = gs.dedicatedTotalBytes;
        }
        if (gs.sharedTotalBytes > 0 && gs.sharedUsedBytes > gs.sharedTotalBytes) {
            gs.sharedUsedBytes = gs.sharedTotalBytes;
        }
        outSystem.gpus.push_back(std::move(gs));
    }

    const auto& chosenSnap = outSystem.gpus[bestIdx];
    outSystem.gpuAvailable    = true;
    outSystem.gpuName         = chosenSnap.name;
    outSystem.gpuUsagePercent = chosenSnap.usagePercent;

    if (chosenSnap.dedicatedTotalBytes >= 256ULL * 1024ULL * 1024ULL) {
        outSystem.gpuVramUsedBytes  = chosenSnap.dedicatedUsedBytes;
        outSystem.gpuVramTotalBytes = chosenSnap.dedicatedTotalBytes;
    } else {
        outSystem.gpuVramUsedBytes  = chosenSnap.dedicatedUsedBytes + chosenSnap.sharedUsedBytes;
        outSystem.gpuVramTotalBytes = chosenSnap.dedicatedTotalBytes + chosenSnap.sharedTotalBytes;
    }
    if (outSystem.gpuVramTotalBytes > 0 && outSystem.gpuVramUsedBytes > outSystem.gpuVramTotalBytes) {
        outSystem.gpuVramUsedBytes = outSystem.gpuVramTotalBytes;
    }
}

void NtTelemetryCollector::RefreshNicAddressesIfNeeded(uint64_t nowTickMs) {
    if (!nicAddrCache_.empty() && (nowTickMs - lastNicAddrRefreshMs_) < 10000ULL) {
        return;
    }
    lastNicAddrRefreshMs_ = nowTickMs;

    ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
    ULONG bufLen = 32768;
    std::vector<uint8_t> buf(bufLen);
    ULONG rc = GetAdaptersAddresses(AF_UNSPEC, flags, nullptr,
                                    reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data()), &bufLen);
    if (rc == ERROR_BUFFER_OVERFLOW && bufLen <= 512 * 1024) {
        buf.resize(bufLen);
        rc = GetAdaptersAddresses(AF_UNSPEC, flags, nullptr,
                                  reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data()), &bufLen);
    }
    if (rc != NO_ERROR) return;

    nicAddrCache_.clear();
    for (auto* aa = reinterpret_cast<const IP_ADAPTER_ADDRESSES*>(buf.data()); aa != nullptr; aa = aa->Next) {
        NicAddressCache entry{};
        if (aa->FriendlyName) entry.friendlyName = aa->FriendlyName;
        if (aa->PhysicalAddressLength == 6) {
            wchar_t mac[24]{};
            std::swprintf(mac, 24, L"%02X-%02X-%02X-%02X-%02X-%02X",
                          aa->PhysicalAddress[0], aa->PhysicalAddress[1], aa->PhysicalAddress[2],
                          aa->PhysicalAddress[3], aa->PhysicalAddress[4], aa->PhysicalAddress[5]);
            entry.mac = mac;
        }
        for (auto* ua = aa->FirstUnicastAddress; ua != nullptr; ua = ua->Next) {
            if (!ua->Address.lpSockaddr) continue;
            if (ua->Address.lpSockaddr->sa_family == AF_INET && entry.ipv4.empty()) {
                const auto* sin = reinterpret_cast<const sockaddr_in*>(ua->Address.lpSockaddr);
                entry.ipv4 = FormatIpv4Bytes(reinterpret_cast<const uint8_t*>(&sin->sin_addr));
            } else if (ua->Address.lpSockaddr->sa_family == AF_INET6 && entry.ipv6.empty()) {
                const auto* sin6 = reinterpret_cast<const sockaddr_in6*>(ua->Address.lpSockaddr);
                entry.ipv6 = FormatIpv6Bytes(sin6->sin6_addr.u.Byte);
            }
        }
        nicAddrCache_[aa->Luid.Value] = std::move(entry);
    }
}

void NtTelemetryCollector::SampleNetworkIo(double dtSec, SystemSnapshot& outSystem) {
    outSystem.netAdapters.clear();
    const uint64_t nowMs = GetTickCount64();
    RefreshNicAddressesIfNeeded(nowMs);

    uint64_t deltaRecv = 0;
    uint64_t deltaSend = 0;
    curNicScratch_.clear();

    auto processRow = [&](const MIB_IF_ROW2& row) {
        uint64_t luid = row.InterfaceLuid.Value;
        NicCounters cur{ row.InOctets, row.OutOctets };
        curNicScratch_[luid] = cur;

        double rowRecvRate = 0.0;
        double rowSendRate = 0.0;
        if (hasPrevNic_) {
            auto it = prevNicMap_.find(luid);
            if (it != prevNicMap_.end()) {
                uint64_t dIn  = (cur.inOctets >= it->second.inOctets)   ? (cur.inOctets - it->second.inOctets)   : 0;
                uint64_t dOut = (cur.outOctets >= it->second.outOctets) ? (cur.outOctets - it->second.outOctets) : 0;
                deltaRecv += dIn;
                deltaSend += dOut;
                if (dtSec > 0.001) {
                    rowRecvRate = static_cast<double>(dIn) / dtSec;
                    rowSendRate = static_cast<double>(dOut) / dtSec;
                }
            }
        }

        // Only expose real hardware / primary virtual adapters (skip NDIS lightweights without traffic/IP)
        const auto ait = nicAddrCache_.find(luid);
        const bool hasIp = (ait != nicAddrCache_.end() && (!ait->second.ipv4.empty() || !ait->second.ipv6.empty()));
        const bool isHardware = row.InterfaceAndOperStatusFlags.HardwareInterface != FALSE;
        if (!isHardware && !hasIp && cur.inOctets == 0 && cur.outOctets == 0) return;

        NetAdapterSnapshot nic{};
        nic.luid            = luid;
        nic.friendlyName    = (ait != nicAddrCache_.end() && !ait->second.friendlyName.empty())
                                ? ait->second.friendlyName
                                : std::wstring(row.Alias);
        nic.description     = row.Description;
        nic.isWifi          = (row.Type == IF_TYPE_IEEE80211);
        nic.linkSpeedBps    = (row.ReceiveLinkSpeed != UINT64_MAX && row.ReceiveLinkSpeed > 0)
                                ? row.ReceiveLinkSpeed
                                : ((row.TransmitLinkSpeed != UINT64_MAX) ? row.TransmitLinkSpeed : 0);
        if (ait != nicAddrCache_.end()) {
            nic.ipv4Address = ait->second.ipv4;
            nic.ipv6Address = ait->second.ipv6;
            nic.macAddress  = ait->second.mac;
        }
        nic.recvBytesPerSec = rowRecvRate;
        nic.sendBytesPerSec = rowSendRate;
        outSystem.netAdapters.push_back(std::move(nic));
    };

    bool needFullScan = activeNicLuids_.empty() || (nowMs - lastNicTableScanMs_) >= 5000ULL;
    if (!needFullScan) {
        outSystem.netAdapters.reserve(activeNicLuids_.size());
        for (uint64_t luid : activeNicLuids_) {
            MIB_IF_ROW2 row{};
            row.InterfaceLuid.Value = luid;
            if (GetIfEntry2(&row) != NO_ERROR || row.OperStatus != IfOperStatusUp) {
                // Interface state changed -> immediately fall back to full GetIfTable2 scan on this tick!
                needFullScan = true;
                outSystem.netAdapters.clear();
                curNicScratch_.clear();
                deltaRecv = 0;
                deltaSend = 0;
                break;
            }
            processRow(row);
        }
    }

    if (needFullScan) {
        PMIB_IF_TABLE2 table = nullptr;
        if (GetIfTable2(&table) != NO_ERROR || !table) {
            return;
        }
        lastNicTableScanMs_ = nowMs;
        activeNicLuids_.clear();
        for (ULONG i = 0; i < table->NumEntries; ++i) {
            const MIB_IF_ROW2& row = table->Table[i];
            if (row.InterfaceAndOperStatusFlags.FilterInterface) continue;
            if (row.OperStatus != IfOperStatusUp) continue;
            if (row.Type == IF_TYPE_SOFTWARE_LOOPBACK || row.Type == IF_TYPE_TUNNEL) continue;
            activeNicLuids_.push_back(row.InterfaceLuid.Value);
            processRow(row);
        }
        FreeMibTable(table);
    }

    prevNicMap_.swap(curNicScratch_);

    // Sort physical adapters with IPv4 / active traffic ahead of idle virtual Hyper-V/VMware switches
    std::sort(outSystem.netAdapters.begin(), outSystem.netAdapters.end(),
              [](const NetAdapterSnapshot& a, const NetAdapterSnapshot& b) {
        const bool aAct = (a.recvBytesPerSec + a.sendBytesPerSec) > 1.0;
        const bool bAct = (b.recvBytesPerSec + b.sendBytesPerSec) > 1.0;
        if (aAct != bAct) return aAct > bAct;
        const bool aIp = !a.ipv4Address.empty();
        const bool bIp = !b.ipv4Address.empty();
        if (aIp != bIp) return aIp > bIp;
        return a.luid < b.luid;
    });

    if (hasPrevNic_ && dtSec > 0.001) {
        outSystem.netRecvBytesPerSec = static_cast<double>(deltaRecv) / dtSec;
        outSystem.netSendBytesPerSec = static_cast<double>(deltaSend) / dtSec;
    }
    hasPrevNic_ = true;
}
