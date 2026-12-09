#include "nt_queries_internal.h"
#include <winsvc.h>

namespace NtInternal {

std::wstring ExtractExePathFromCommand(std::wstring_view cmd) {
    size_t start = cmd.find_first_not_of(L" \t");
    if (start == std::wstring_view::npos) return {};
    if (cmd[start] == L'"') {
        ++start;
        size_t end = cmd.find(L'"', start);
        if (end != std::wstring_view::npos) return std::wstring(cmd.substr(start, end - start));
        return std::wstring(cmd.substr(start));
    }
    size_t end = cmd.find_first_of(L" \t", start);
    if (end == std::wstring_view::npos) return std::wstring(cmd.substr(start));
    // Handle unquoted paths with spaces up to .exe
    std::wstring_view sv = cmd.substr(start);
    for (size_t i = 0; i + 4 <= sv.size(); ++i) {
        if (EqualsIgnoreCase(sv.substr(i, 4), L".exe") &&
            (i + 4 == sv.size() || sv[i + 4] == L' ' || sv[i + 4] == L'\t')) {
            return std::wstring(sv.substr(0, i + 4));
        }
    }
    return std::wstring(cmd.substr(start, end - start));
}


} // namespace NtInternal

// ============================================================================
// Task Manager Power Controls & On-Demand Services / Startup Enumeration
// ============================================================================

bool NtTelemetryCollector::QueryWindowsServices(std::vector<WindowsServiceItem>& outServices) {
    outServices.clear();
    SC_HANDLE hScm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ENUMERATE_SERVICE);
    if (!hScm) return false;

    DWORD bytesNeeded = 0;
    DWORD servicesReturned = 0;
    DWORD resumeHandle = 0;
    EnumServicesStatusExW(hScm, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_STATE_ALL,
                          nullptr, 0, &bytesNeeded, &servicesReturned, &resumeHandle, nullptr);
    if (bytesNeeded > 0 && bytesNeeded <= 2 * 1024 * 1024) {
        std::vector<uint8_t> buf(bytesNeeded);
        resumeHandle = 0;
        if (EnumServicesStatusExW(hScm, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_STATE_ALL,
                                  buf.data(), bytesNeeded, &bytesNeeded, &servicesReturned, &resumeHandle, nullptr)) {
            const auto* entries = reinterpret_cast<const ENUM_SERVICE_STATUS_PROCESSW*>(buf.data());
            outServices.reserve(servicesReturned);
            for (DWORD i = 0; i < servicesReturned; ++i) {
                WindowsServiceItem item{};
                item.serviceName  = entries[i].lpServiceName ? entries[i].lpServiceName : L"";
                item.displayName  = entries[i].lpDisplayName ? entries[i].lpDisplayName : item.serviceName;
                item.pid          = entries[i].ServiceStatusProcess.dwProcessId;
                item.currentState = entries[i].ServiceStatusProcess.dwCurrentState;
                outServices.push_back(std::move(item));
            }
        }
    }
    CloseServiceHandle(hScm);

    // Sort running services first, then alphabetically by service name
    std::sort(outServices.begin(), outServices.end(), [](const WindowsServiceItem& a, const WindowsServiceItem& b) {
        bool aRun = (a.currentState == SERVICE_RUNNING);
        bool bRun = (b.currentState == SERVICE_RUNNING);
        if (aRun != bRun) return aRun > bRun;
        return _wcsicmp(a.serviceName.c_str(), b.serviceName.c_str()) < 0;
    });
    return true;
}

bool NtTelemetryCollector::ControlWindowsService(const std::wstring& serviceName, bool start, bool restart) {
    if (serviceName.empty()) return false;
    SC_HANDLE hScm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!hScm) return false;

    DWORD access = SERVICE_QUERY_STATUS | (start || restart ? SERVICE_START : 0) | (!start || restart ? SERVICE_STOP : 0);
    SC_HANDLE hSvc = OpenServiceW(hScm, serviceName.c_str(), access);
    if (!hSvc) {
        CloseServiceHandle(hScm);
        return false;
    }

    bool ok = false;
    SERVICE_STATUS st{};
    if (!start || restart) {
        ok = (ControlService(hSvc, SERVICE_CONTROL_STOP, &st) != FALSE);
        if (restart) {
            for (int i = 0; i < 20; ++i) {
                Sleep(100);
                if (QueryServiceStatus(hSvc, &st) && st.dwCurrentState == SERVICE_STOPPED) break;
            }
            ok = (StartServiceW(hSvc, 0, nullptr) != FALSE);
        }
    } else {
        ok = (StartServiceW(hSvc, 0, nullptr) != FALSE);
    }

    CloseServiceHandle(hSvc);
    CloseServiceHandle(hScm);
    return ok;
}

static bool ReadStartupApprovedState(HKEY root, const wchar_t* approvedSubKey, const std::wstring& valueName) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(root, approvedSubKey, 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return true; // Default enabled if no StartupApproved override exists
    }
    BYTE data[16]{};
    DWORD cb = sizeof(data);
    DWORD type = 0;
    bool enabled = true;
    if (RegQueryValueExW(hKey, valueName.c_str(), nullptr, &type, data, &cb) == ERROR_SUCCESS && cb >= 1) {
        // Windows Task Manager convention: first byte 0x02 (or 0x06) = Enabled; odd (0x03/0x07) = Disabled
        enabled = ((data[0] & 0x01) == 0);
    }
    RegCloseKey(hKey);
    return enabled;
}

bool NtTelemetryCollector::QueryStartupApps(std::vector<StartupAppItem>& outApps) {
    outApps.clear();

    auto scanRunKey = [&](HKEY root, const wchar_t* runPath, const wchar_t* approvedPath, bool isMachine) {
        HKEY hKey = nullptr;
        if (RegOpenKeyExW(root, runPath, 0, KEY_READ, &hKey) != ERROR_SUCCESS) return;

        DWORD idx = 0;
        wchar_t valName[256];
        BYTE valData[1024];
        while (true) {
            DWORD nameLen = 256;
            DWORD dataLen = sizeof(valData) - sizeof(wchar_t);
            DWORD type = 0;
            LONG rc = RegEnumValueW(hKey, idx++, valName, &nameLen, nullptr, &type, valData, &dataLen);
            if (rc == ERROR_NO_MORE_ITEMS) break;
            if (rc != ERROR_SUCCESS) continue;
            if (type != REG_SZ && type != REG_EXPAND_SZ) continue;

            StartupAppItem item{};
            item.name.assign(valName, wcsnlen(valName, nameLen));
            const auto* rawW = reinterpret_cast<const wchar_t*>(valData);
            size_t maxChars = dataLen / sizeof(wchar_t);
            std::wstring rawCmd(rawW, wcsnlen(rawW, maxChars));
            if (type == REG_EXPAND_SZ && rawCmd.find(L'%') != std::wstring::npos) {
                wchar_t expBuf[1024]{};
                DWORD expLen = ExpandEnvironmentStringsW(rawCmd.c_str(), expBuf, 1024);
                if (expLen > 0 && expLen <= 1024) {
                    rawCmd.assign(expBuf, expLen - 1);
                }
            }
            item.command = std::move(rawCmd);
            item.exePath = NtInternal::ExtractExePathFromCommand(item.command);
            item.isMachineScope = isMachine;
            item.isEnabled = ReadStartupApprovedState(root, approvedPath, item.name);
            outApps.push_back(std::move(item));
        }
        RegCloseKey(hKey);
    };

    scanRunKey(HKEY_CURRENT_USER,
               L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
               L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run",
               false);
    scanRunKey(HKEY_LOCAL_MACHINE,
               L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
               L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run",
               true);

    std::sort(outApps.begin(), outApps.end(), [](const StartupAppItem& a, const StartupAppItem& b) {
        if (a.isEnabled != b.isEnabled) return a.isEnabled > b.isEnabled;
        return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0;
    });
    return true;
}

bool NtTelemetryCollector::SetStartupAppEnabled(const StartupAppItem& item, bool enable) {
    HKEY root = item.isMachineScope ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
    const wchar_t* approvedPath = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
    HKEY hKey = nullptr;
    if (RegCreateKeyExW(root, approvedPath, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &hKey, nullptr) != ERROR_SUCCESS) {
        return false;
    }

    BYTE blob[12]{};
    if (enable) {
        blob[0] = 0x02; // Enabled
    } else {
        blob[0] = 0x03; // Disabled
        FILETIME ft{};
        GetSystemTimeAsFileTime(&ft);
        std::memcpy(blob + 4, &ft, sizeof(ft));
    }

    LONG rc = RegSetValueExW(hKey, item.name.c_str(), 0, REG_BINARY, blob, sizeof(blob));
    RegCloseKey(hKey);
    return rc == ERROR_SUCCESS;
}

DWORD NtTelemetryCollector::GetProcessPriorityClassSafe(uint32_t pid) noexcept {
    if (pid <= 4) return NORMAL_PRIORITY_CLASS;
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return NORMAL_PRIORITY_CLASS;
    DWORD pc = GetPriorityClass(h);
    CloseHandle(h);
    return pc ? pc : NORMAL_PRIORITY_CLASS;
}

bool NtTelemetryCollector::SetProcessPriorityClassSafe(uint32_t pid, DWORD priorityClass) noexcept {
    if (pid <= 4) return false;
    HANDLE h = OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid);
    if (!h) return false;
    BOOL ok = SetPriorityClass(h, priorityClass);
    CloseHandle(h);
    return ok != FALSE;
}

bool NtTelemetryCollector::GetProcessEcoModeSafe(uint32_t pid) noexcept {
    if (pid <= 4) return false;
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return false;
    PROCESS_POWER_THROTTLING_STATE state{};
    state.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
    BOOL ok = GetProcessInformation(h, ProcessPowerThrottling, &state, sizeof(state));
    CloseHandle(h);
    return ok != FALSE &&
           (state.ControlMask & PROCESS_POWER_THROTTLING_EXECUTION_SPEED) != 0 &&
           (state.StateMask & PROCESS_POWER_THROTTLING_EXECUTION_SPEED) != 0;
}

bool NtTelemetryCollector::SetProcessEcoModeSafe(uint32_t pid, bool enable) noexcept {
    if (pid <= 4 || pid == GetCurrentProcessId()) return false;
    HANDLE h = OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid);
    if (!h) return false;

    PROCESS_POWER_THROTTLING_STATE state{};
    state.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
    state.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
    state.StateMask   = enable ? PROCESS_POWER_THROTTLING_EXECUTION_SPEED : 0;

    BOOL ok1 = SetProcessInformation(h, ProcessPowerThrottling, &state, sizeof(state));
    BOOL ok2 = SetPriorityClass(h, enable ? IDLE_PRIORITY_CLASS : NORMAL_PRIORITY_CLASS);
    CloseHandle(h);
    return (ok1 != FALSE) || (ok2 != FALSE);
}

bool NtTelemetryCollector::IsCriticalSystemProcess(std::wstring_view imageName, uint32_t pid) noexcept {
    if (pid <= 4 || pid == GetCurrentProcessId()) return true;
    return EqualsIgnoreCase(imageName, L"csrss.exe")          ||
           EqualsIgnoreCase(imageName, L"smss.exe")           ||
           EqualsIgnoreCase(imageName, L"lsass.exe")          ||
           EqualsIgnoreCase(imageName, L"wininit.exe")        ||
           EqualsIgnoreCase(imageName, L"winlogon.exe")       ||
           EqualsIgnoreCase(imageName, L"services.exe")       ||
           EqualsIgnoreCase(imageName, L"dwm.exe")            ||
           EqualsIgnoreCase(imageName, L"System")             ||
           EqualsIgnoreCase(imageName, L"Registry")           ||
           EqualsIgnoreCase(imageName, L"Memory Compression");
}

bool NtTelemetryCollector::SuspendOrResumeProcessSafe(uint32_t pid, bool suspend) noexcept {
    if (pid <= 4 || pid == GetCurrentProcessId()) return false;
    if (!NtInternal::g_NtSuspendProcess || !NtInternal::g_NtResumeProcess) return false;
    HANDLE h = OpenProcess(PROCESS_SUSPEND_RESUME, FALSE, pid);
    if (!h) return false;
    NTSTATUS st = suspend ? NtInternal::g_NtSuspendProcess(h) : NtInternal::g_NtResumeProcess(h);
    CloseHandle(h);
    return st >= 0;
}
