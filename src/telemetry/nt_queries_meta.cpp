#include "nt_queries_internal.h"
#include <winsvc.h>
#include <appmodel.h>

using namespace NtInternal;

namespace {

std::wstring ExtractCmdFlagValue(std::wstring_view cmd, std::wstring_view prefix) {
    size_t pos = 0;
    while (pos < cmd.size()) {
        size_t found = std::wstring_view::npos;
        if (cmd.size() - pos >= prefix.size()) {
            const size_t limit = cmd.size() - prefix.size();
            for (size_t i = pos; i <= limit; ++i) {
                if (EqualsIgnoreCase(cmd.substr(i, prefix.size()), prefix)) {
                    found = i;
                    break;
                }
            }
        }
        if (found == std::wstring_view::npos) break;

        size_t valStart = found + prefix.size();
        if (valStart >= cmd.size()) break;

        if (cmd[valStart] == L'"') {
            ++valStart;
            size_t endQuote = cmd.find(L'"', valStart);
            if (endQuote == std::wstring_view::npos) {
                return std::wstring(cmd.substr(valStart));
            }
            return std::wstring(cmd.substr(valStart, endQuote - valStart));
        } else {
            size_t endSpace = cmd.find_first_of(L" \t\r\n", valStart);
            if (endSpace == std::wstring_view::npos) {
                return std::wstring(cmd.substr(valStart));
            }
            return std::wstring(cmd.substr(valStart, endSpace - valStart));
        }
    }
    return {};
}

std::wstring ExtractSpaceSwitchArg(std::wstring_view cmd, std::wstring_view sw) {
    for (size_t i = 0; i + sw.size() < cmd.size(); ++i) {
        if (EqualsIgnoreCase(cmd.substr(i, sw.size()), sw)) {
            size_t start = i + sw.size();
            while (start < cmd.size() && (cmd[start] == L' ' || cmd[start] == L'\t')) ++start;
            if (start >= cmd.size()) return {};
            if (cmd[start] == L'"') {
                ++start;
                size_t end = cmd.find(L'"', start);
                return std::wstring(cmd.substr(start, end == std::wstring_view::npos ? cmd.size() - start : end - start));
            }
            size_t end = cmd.find_first_of(L" \t\r\n", start);
            return std::wstring(cmd.substr(start, end == std::wstring_view::npos ? cmd.size() - start : end - start));
        }
    }
    return {};
}

} // namespace

std::wstring NtTelemetryCollector::LookupExeDescription(const std::wstring& fullPath) {
    if (fullPath.empty()) return {};
    std::wstring cacheKey = ToLowerW(fullPath);
    auto it = exeDescCache_.find(cacheKey);
    if (it != exeDescCache_.end()) return it->second;

    if (exeDescCache_.size() > 220) {
        exeDescCache_.clear();
    }

    std::wstring fileName = ExtractFileName(fullPath);
    if (EqualsIgnoreCase(fileName, L"svchost.exe")) {
        return exeDescCache_.emplace(std::move(cacheKey), L"Windows 服务主进程").first->second;
    }
    if (EqualsIgnoreCase(fileName, L"conhost.exe")) {
        return exeDescCache_.emplace(std::move(cacheKey), L"控制台窗口宿主").first->second;
    }
    if (EqualsIgnoreCase(fileName, L"RuntimeBroker.exe")) {
        return exeDescCache_.emplace(std::move(cacheKey), L"Runtime Broker").first->second;
    }
    if (EqualsIgnoreCase(fileName, L"dllhost.exe")) {
        return exeDescCache_.emplace(std::move(cacheKey), L"COM Surrogate").first->second;
    }

    std::wstring desc;
    DWORD dummy = 0;
    DWORD verSize = GetFileVersionInfoSizeW(fullPath.c_str(), &dummy);
    if (verSize > 0 && verSize <= 65536) {
        uint8_t stackVerBuf[4096];
        std::vector<uint8_t> heapVerBuf;
        uint8_t* verData = stackVerBuf;
        if (verSize > sizeof(stackVerBuf)) {
            heapVerBuf.resize(verSize);
            verData = heapVerBuf.data();
        }
        if (GetFileVersionInfoW(fullPath.c_str(), 0, verSize, verData)) {
            struct LangCodePage {
                WORD language;
                WORD codePage;
            }* translate = nullptr;
            UINT cbTranslate = 0;

            auto tryQuery = [&](WORD lang, WORD cp) -> std::wstring {
                wchar_t subBlock[64];
                std::swprintf(subBlock, 64, L"\\StringFileInfo\\%04x%04x\\FileDescription", lang, cp);
                LPWSTR val = nullptr;
                UINT valLen = 0;
                if (VerQueryValueW(verData, subBlock, reinterpret_cast<LPVOID*>(&val), &valLen) &&
                    val && valLen > 0) {
                    size_t safeLen = wcsnlen(val, static_cast<size_t>(valLen));
                    std::wstring s(val, safeLen);
                    size_t f = s.find_first_not_of(L" \t\r\n");
                    size_t l = s.find_last_not_of(L" \t\r\n");
                    if (f != std::wstring::npos) return s.substr(f, l - f + 1);
                }
                return {};
            };

            if (VerQueryValueW(verData, L"\\VarFileInfo\\Translation",
                               reinterpret_cast<LPVOID*>(&translate), &cbTranslate) &&
                translate && cbTranslate >= sizeof(LangCodePage)) {
                UINT count = cbTranslate / sizeof(LangCodePage);
                for (UINT i = 0; i < count && desc.empty(); ++i) {
                    desc = tryQuery(translate[i].language, translate[i].codePage);
                }
            }
            if (desc.empty()) desc = tryQuery(0x0804, 0x04B0);
            if (desc.empty()) desc = tryQuery(0x0409, 0x04B0);
            if (desc.empty()) desc = tryQuery(0x0409, 0x04E4);
        }
    }

    desc.shrink_to_fit();
    exeDescCache_.emplace(std::move(cacheKey), desc);
    return desc;
}

std::wstring NtTelemetryCollector::LookupComAppIdName(const std::wstring& guidStr) {
    if (guidStr.empty()) return {};
    auto it = comGuidCache_.find(guidStr);
    if (it != comGuidCache_.end()) return it->second;
    if (comGuidCache_.size() > 96) comGuidCache_.clear();

    std::wstring result;
    const wchar_t* prefixes[] = { L"AppID\\", L"CLSID\\" };
    for (const wchar_t* pfx : prefixes) {
        std::wstring subKey = pfx + guidStr;
        HKEY hKey = nullptr;
        if (RegOpenKeyExW(HKEY_CLASSES_ROOT, subKey.c_str(), 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
            wchar_t buf[128]{};
            DWORD cb = sizeof(buf) - sizeof(wchar_t);
            if (RegQueryValueExW(hKey, nullptr, nullptr, nullptr, reinterpret_cast<LPBYTE>(buf), &cb) == ERROR_SUCCESS && buf[0]) {
                result = buf;
            }
            RegCloseKey(hKey);
            if (!result.empty()) break;
        }
    }
    result.shrink_to_fit();
    comGuidCache_.emplace(guidStr, result);
    return result;
}

void NtTelemetryCollector::RefreshServicePidMapIfNeeded(uint64_t nowTickMs) {
    if (lastServiceRefreshMs_ != 0 && (nowTickMs - lastServiceRefreshMs_) < 5000) {
        return;
    }
    lastServiceRefreshMs_ = nowTickMs;
    servicePidMap_.clear();

    SC_HANDLE hScm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ENUMERATE_SERVICE);
    if (!hScm) return;

    DWORD bytesNeeded = 0;
    DWORD servicesReturned = 0;
    DWORD resumeHandle = 0;
    EnumServicesStatusExW(hScm, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_ACTIVE,
                          nullptr, 0, &bytesNeeded, &servicesReturned, &resumeHandle, nullptr);
    if (bytesNeeded > 0 && bytesNeeded <= 512 * 1024) {
        std::vector<uint8_t> buf(bytesNeeded);
        resumeHandle = 0;
        if (EnumServicesStatusExW(hScm, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_ACTIVE,
                                  buf.data(), bytesNeeded, &bytesNeeded, &servicesReturned, &resumeHandle, nullptr)) {
            const auto* entries = reinterpret_cast<const ENUM_SERVICE_STATUS_PROCESSW*>(buf.data());
            for (DWORD i = 0; i < servicesReturned; ++i) {
                uint32_t pid = entries[i].ServiceStatusProcess.dwProcessId;
                if (pid == 0) continue;
                auto& label = servicePidMap_[pid];
                if (!label.empty()) label += L", ";
                if (label.size() < 80) {
                    label += entries[i].lpServiceName ? entries[i].lpServiceName : L"";
                }
            }
        }
    }
    CloseServiceHandle(hScm);
}

static bool FileExistsOnDisk(const std::wstring& path) noexcept {
    if (path.empty()) return false;
    DWORD attr = GetFileAttributesW(path.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES) && ((attr & FILE_ATTRIBUTE_DIRECTORY) == 0);
}

static std::wstring LookupRegisteredAppPath(const std::wstring& exeName) {
    if (exeName.empty() || exeName.find_first_of(L"\\/") != std::wstring::npos) return {};
    std::wstring subKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\App Paths\\" + exeName;
    const HKEY roots[2] = { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE };
    for (HKEY root : roots) {
        HKEY hKey = nullptr;
        if (RegOpenKeyExW(root, subKey.c_str(), 0, KEY_READ, &hKey) != ERROR_SUCCESS) continue;
        wchar_t buf[1024]{};
        DWORD cb = sizeof(buf) - sizeof(wchar_t);
        DWORD type = 0;
        LONG rc = RegQueryValueExW(hKey, nullptr, nullptr, &type, reinterpret_cast<BYTE*>(buf), &cb);
        RegCloseKey(hKey);
        if (rc == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ) && buf[0] != L'\0') {
            std::wstring val(buf, wcsnlen(buf, cb / sizeof(wchar_t)));
            if (type == REG_EXPAND_SZ && val.find(L'%') != std::wstring::npos) {
                wchar_t expBuf[1024]{};
                DWORD expLen = ExpandEnvironmentStringsW(val.c_str(), expBuf, 1024);
                if (expLen > 0 && expLen <= 1024) val.assign(expBuf, expLen - 1);
            }
            if (val.size() >= 2 && val.front() == L'"' && val.back() == L'"') {
                val = val.substr(1, val.size() - 2);
            }
            if (FileExistsOnDisk(val)) return val;
        }
    }
    return {};
}

static std::wstring InferAppFolderFromUserDataDir(std::wstring_view dir) {
    if (dir.empty()) return {};
    // Walk path segments from leaf toward root, skipping generic WebView/AppData folder names
    auto isGeneric = [](std::wstring_view seg) noexcept -> bool {
        return EqualsIgnoreCase(seg, L"EBWebView") ||
               EqualsIgnoreCase(seg, L"WebView2") ||
               EqualsIgnoreCase(seg, L"WebView") ||
               EqualsIgnoreCase(seg, L"User Data") ||
               EqualsIgnoreCase(seg, L"UserData") ||
               EqualsIgnoreCase(seg, L"Default") ||
               EqualsIgnoreCase(seg, L"Cache") ||
               EqualsIgnoreCase(seg, L"Temp") ||
               EqualsIgnoreCase(seg, L"LocalState") ||
               EqualsIgnoreCase(seg, L"LocalCache") ||
               EqualsIgnoreCase(seg, L"Local") ||
               EqualsIgnoreCase(seg, L"Roaming") ||
               EqualsIgnoreCase(seg, L"LocalLow") ||
               EqualsIgnoreCase(seg, L"AppData") ||
               EqualsIgnoreCase(seg, L"Packages") ||
               EqualsIgnoreCase(seg, L"Microsoft") ||
               EqualsIgnoreCase(seg, L"Windows") ||
               EqualsIgnoreCase(seg, L"Users") ||
               EqualsIgnoreCase(seg, L"ProgramData") ||
               EqualsIgnoreCase(seg, L"data") ||
               EqualsIgnoreCase(seg, L"profile") ||
               EqualsIgnoreCase(seg, L"profiles");
    };
    size_t end = dir.size();
    while (end > 0 && (dir[end - 1] == L'\\' || dir[end - 1] == L'/')) --end;
    int checked = 0;
    while (end > 0 && checked < 5) {
        size_t sep = dir.find_last_of(L"\\/", end - 1);
        size_t start = (sep == std::wstring_view::npos) ? 0 : (sep + 1);
        std::wstring_view seg = dir.substr(start, end - start);
        ++checked;
        if (seg.size() >= 2 && seg.back() != L':' && !isGeneric(seg)) {
            // Strip trailing ".exe.WebView2" or ".WebView2" if present
            if (seg.size() > 13 && EqualsIgnoreCase(seg.substr(seg.size() - 13), L".exe.webview2")) {
                seg = seg.substr(0, seg.size() - 13);
            } else if (seg.size() > 9 && EqualsIgnoreCase(seg.substr(seg.size() - 9), L".webview2")) {
                seg = seg.substr(0, seg.size() - 9);
            }
            if (!seg.empty()) return std::wstring(seg);
        }
        if (sep == std::wstring_view::npos) break;
        end = sep;
    }
    return {};
}

static uint32_t ParseMojoHostPid(std::wstring_view cmdLine) noexcept {
    std::wstring pipe = ExtractCmdFlagValue(cmdLine, L"--mojo-named-platform-channel-pipe=");
    if (pipe.empty()) return 0;
    size_t i = 0;
    uint64_t val = 0;
    while (i < pipe.size() && pipe[i] >= L'0' && pipe[i] <= L'9') {
        val = val * 10 + static_cast<uint64_t>(pipe[i] - L'0');
        if (val > 0xFFFFFFFFULL) return 0;
        ++i;
    }
    if (i == 0 || i >= pipe.size() || pipe[i] != L'.') return 0;
    return static_cast<uint32_t>(val);
}

void NtTelemetryCollector::ParseCommandLineAttribution(
    std::wstring_view imageName,
    std::wstring_view cmdLine,
    ProcessStaticMeta& meta) {
    if (cmdLine.empty()) return;

    std::wstring procType = ExtractCmdFlagValue(cmdLine, L"--type=");
    if (!procType.empty()) {
        if (EqualsIgnoreCase(procType, L"gpu-process")) {
            meta.roleLabel = L"GPU 进程";
        } else if (EqualsIgnoreCase(procType, L"renderer")) {
            if (ContainsIgnoreCase(cmdLine, L"--extension-process")) {
                meta.roleLabel = L"扩展呈现器";
            } else {
                meta.roleLabel = L"呈现器";
            }
        } else if (EqualsIgnoreCase(procType, L"utility")) {
            std::wstring subType = ExtractCmdFlagValue(cmdLine, L"--utility-sub-type=");
            if (ContainsIgnoreCase(subType, L"NetworkService")) {
                meta.roleLabel = L"实用工具: 网络";
            } else if (ContainsIgnoreCase(subType, L"AudioService")) {
                meta.roleLabel = L"实用工具: 音频";
            } else if (ContainsIgnoreCase(subType, L"StorageService")) {
                meta.roleLabel = L"实用工具: 存储";
            } else if (ContainsIgnoreCase(subType, L"VideoCapture")) {
                meta.roleLabel = L"实用工具: 视频";
            } else if (!subType.empty()) {
                size_t dot = subType.find_last_of(L'.');
                std::wstring shortSub = (dot != std::wstring::npos) ? subType.substr(dot + 1) : subType;
                if (shortSub.size() > 18) shortSub.resize(18);
                meta.roleLabel = L"实用工具: " + shortSub;
            } else {
                meta.roleLabel = L"实用工具";
            }
        } else if (EqualsIgnoreCase(procType, L"crashpad-handler")) {
            meta.roleLabel = L"崩溃守护";
        } else if (EqualsIgnoreCase(procType, L"ppapi")) {
            meta.roleLabel = L"插件进程";
        } else if (EqualsIgnoreCase(procType, L"broker")) {
            meta.roleLabel = L"代理宿主";
        } else {
            meta.roleLabel = L"子进程: " + procType;
        }
    }

    if (meta.roleLabel.empty() && ContainsIgnoreCase(cmdLine, L"-contentproc")) {
        if (ContainsIgnoreCase(cmdLine, L" gpu")) meta.roleLabel = L"GPU 进程";
        else if (ContainsIgnoreCase(cmdLine, L" tab")) meta.roleLabel = L"呈现器 (Tab)";
        else if (ContainsIgnoreCase(cmdLine, L" rdd")) meta.roleLabel = L"媒体解码";
        else if (ContainsIgnoreCase(cmdLine, L" socket")) meta.roleLabel = L"网络套接字";
        else meta.roleLabel = L"内容子进程";
    }

    if (EqualsIgnoreCase(imageName, L"msedgewebview2.exe")) {
        std::wstring hostExe = ExtractCmdFlagValue(cmdLine, L"--webview-exe-name=");
        uint32_t hostPid     = ParseMojoHostPid(cmdLine);

        std::wstring userDataDir = ExtractCmdFlagValue(cmdLine, L"--user-data-dir=");
        std::wstring attrPfn, attrHostPath, attrHostName, wvTag;
        if (!userDataDir.empty()) {
            const std::wstring_view needle = L"\\Packages\\";
            for (size_t i = 0; i + needle.size() < userDataDir.size(); ++i) {
                if (EqualsIgnoreCase(std::wstring_view(userDataDir).substr(i, needle.size()), needle)) {
                    size_t pfnStart = i + needle.size();
                    size_t pfnEnd = userDataDir.find_first_of(L"\\/", pfnStart);
                    std::wstring candidate = userDataDir.substr(
                        pfnStart, pfnEnd == std::wstring::npos ? userDataDir.size() - pfnStart : pfnEnd - pfnStart);
                    if (candidate.find(L'_') != std::wstring::npos) {
                        attrPfn = std::move(candidate);
                    }
                    break;
                }
            }

            // Tier 4a: Standard WebView2 SDK default folder: "<InstallDir>\<Host>.exe.WebView2"
            std::wstring cleanDir = userDataDir;
            while (!cleanDir.empty() && (cleanDir.back() == L'\\' || cleanDir.back() == L'/')) cleanDir.pop_back();
            if (cleanDir.size() > 13 &&
                EqualsIgnoreCase(std::wstring_view(cleanDir).substr(cleanDir.size() - 13), L".exe.webview2")) {
                std::wstring candExe = cleanDir.substr(0, cleanDir.size() - 9); // strip ".WebView2"
                if (FileExistsOnDisk(candExe)) {
                    attrHostPath = std::move(candExe);
                }
            }

            // Tier 4b: Probe 1-2 parent dirs of userDataDir for --webview-exe-name
            if (attrHostPath.empty() && !hostExe.empty()) {
                std::wstring probeDir = cleanDir;
                for (int up = 0; up < 3 && !probeDir.empty(); ++up) {
                    std::wstring candExe = probeDir + L"\\" + hostExe;
                    if (FileExistsOnDisk(candExe)) {
                        attrHostPath = std::move(candExe);
                        break;
                    }
                    size_t slash = probeDir.find_last_of(L"\\/");
                    if (slash == std::wstring::npos) break;
                    probeDir.resize(slash);
                }
            }

            wvTag = ToLowerW(userDataDir);
            if (wvTag.size() > 140) {
                wvTag = wvTag.substr(wvTag.size() - 140);
            }
        }

        // Tier 4c: Registry App Paths lookup for --webview-exe-name (e.g. Outlook, Teams, WeChat)
        if (attrHostPath.empty() && !hostExe.empty()) {
            attrHostPath = LookupRegisteredAppPath(hostExe);
        }

        // Tier 4d: Infer host friendly name from userDataDir folder if no PE description later
        if (!userDataDir.empty() && attrPfn.empty()) {
            attrHostName = InferAppFolderFromUserDataDir(userDataDir);
        }

        if (!hostExe.empty() || hostPid != 0 || !attrPfn.empty() ||
            !wvTag.empty() || !attrHostPath.empty() || !attrHostName.empty()) {
            auto& ext = meta.EnsureExt();
            ext.attributedHostPid  = hostPid;
            ext.attributedHostLower = ToLowerW(hostExe);
            ext.attributedHostExe  = std::move(hostExe);
            if (!attrPfn.empty()) {
                ext.attributedPfnGroupKey = L"PFN:" + ToLowerW(attrPfn);
                ext.attributedPfn = std::move(attrPfn);
            }
            ext.webviewUserDataTag = std::move(wvTag);
            ext.attributedHostPath = std::move(attrHostPath);
            ext.attributedHostName = std::move(attrHostName);
        }

        if (meta.roleLabel.empty()) {
            meta.roleLabel = L"WebView2 主进程";
        }
    }

    if (EqualsIgnoreCase(imageName, L"svchost.exe")) {
        std::wstring svcName = ExtractSpaceSwitchArg(cmdLine, L"-s");
        std::wstring grpName = ExtractSpaceSwitchArg(cmdLine, L"-k");
        if (!svcName.empty()) {
            meta.roleLabel = L"服务: " + svcName;
        } else if (!grpName.empty()) {
            meta.roleLabel = L"服务组: " + grpName;
        }
    }

    if (EqualsIgnoreCase(imageName, L"conhost.exe") && meta.roleLabel.empty()) {
        if (ContainsIgnoreCase(cmdLine, L"--headless")) {
            meta.roleLabel = L"无头终端宿主";
        } else {
            meta.roleLabel = L"终端控制台宿主";
        }
    }

    if (EqualsIgnoreCase(imageName, L"RuntimeBroker.exe") && meta.roleLabel.empty()) {
        meta.roleLabel = L"运行时代理 (Broker)";
    }
}

void NtTelemetryCollector::PopulateStaticMetaOnce(const RawProcessSample& proc, ProcessStaticMeta& meta) {
    meta.pid = proc.pid;
    meta.createTime = proc.createTime;
    meta.lowerImageName = ToLowerW(proc.imageName);

    if (proc.pid == 0) {
        meta.friendlyAppName = L"System Idle Process";
        return;
    }
    if (proc.pid == 4) {
        meta.friendlyAppName = L"NT Kernel & System";
        meta.roleLabel = L"系统内核";
        return;
    }

    bool isSystemHost = EqualsIgnoreCase(proc.imageName, L"svchost.exe") ||
                        EqualsIgnoreCase(proc.imageName, L"conhost.exe") ||
                        EqualsIgnoreCase(proc.imageName, L"dllhost.exe") ||
                        EqualsIgnoreCase(proc.imageName, L"csrss.exe") ||
                        EqualsIgnoreCase(proc.imageName, L"smss.exe") ||
                        EqualsIgnoreCase(proc.imageName, L"services.exe") ||
                        EqualsIgnoreCase(proc.imageName, L"lsass.exe") ||
                        EqualsIgnoreCase(proc.imageName, L"wininit.exe");

    HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, proc.pid);
    if (hProc) {
        wchar_t pathBuf[1024];
        DWORD pathLen = 1024;
        if (QueryFullProcessImageNameW(hProc, 0, pathBuf, &pathLen) && pathLen > 0) {
            meta.fullPath.assign(pathBuf, pathLen);
        }

        if (!isSystemHost && g_GetPackageFamilyName) {
            UINT32 pfnLen = 0;
            LONG rc = g_GetPackageFamilyName(hProc, &pfnLen, nullptr);
            if (rc == ERROR_INSUFFICIENT_BUFFER && pfnLen > 0 && pfnLen < 256) {
                wchar_t pfnBuf[256]{};
                if (g_GetPackageFamilyName(hProc, &pfnLen, pfnBuf) == ERROR_SUCCESS && pfnBuf[0] != L'\0') {
                    meta.EnsureExt().packageFamilyName.assign(pfnBuf);
                }
            }
        }
        if (!isSystemHost && g_GetApplicationUserModelId) {
            UINT32 aumidLen = 0;
            LONG rc = g_GetApplicationUserModelId(hProc, &aumidLen, nullptr);
            if (rc == ERROR_INSUFFICIENT_BUFFER && aumidLen > 0 && aumidLen < 256) {
                wchar_t aumidBuf[256]{};
                if (g_GetApplicationUserModelId(hProc, &aumidLen, aumidBuf) == ERROR_SUCCESS && aumidBuf[0] != L'\0') {
                    meta.EnsureExt().aumid.assign(aumidBuf);
                }
            }
        }

        if (g_NtQueryInformationProcess) {
            ULONG cmdBytes = 0;
            NTSTATUS st = g_NtQueryInformationProcess(hProc, kProcessCommandLineInformation, nullptr, 0, &cmdBytes);
            if ((st == kStatusInfoLengthMismatch || cmdBytes > 0) && cmdBytes >= sizeof(NT_UNICODE_STRING) && cmdBytes <= 65536) {
                uint8_t stackCmdBuf[2048];
                std::vector<uint8_t> heapCmdBuf;
                const size_t allocBytes = static_cast<size_t>(cmdBytes) + sizeof(wchar_t);
                uint8_t* cmdData = stackCmdBuf;
                if (allocBytes > sizeof(stackCmdBuf)) {
                    heapCmdBuf.resize(allocBytes, 0);
                    cmdData = heapCmdBuf.data();
                } else {
                    std::memset(stackCmdBuf, 0, allocBytes);
                }
                if (g_NtQueryInformationProcess(hProc, kProcessCommandLineInformation, cmdData, cmdBytes, &cmdBytes) >= 0) {
                    const auto* us = reinterpret_cast<const NT_UNICODE_STRING*>(cmdData);
                    const uintptr_t bufBegin = reinterpret_cast<uintptr_t>(cmdData);
                    const uintptr_t bufEnd   = bufBegin + allocBytes;
                    const uintptr_t strPtr   = reinterpret_cast<uintptr_t>(us->Buffer);
                    if (us->Buffer && us->Length > 0 &&
                        strPtr >= bufBegin && strPtr < bufEnd &&
                        static_cast<size_t>(us->Length) <= (bufEnd - strPtr)) {
                        std::wstring_view fullCmd(us->Buffer, us->Length / sizeof(wchar_t));
                        ParseCommandLineAttribution(proc.imageName, fullCmd, meta);

                        if (EqualsIgnoreCase(proc.imageName, L"dllhost.exe")) {
                            std::wstring pidGuid = ExtractCmdFlagValue(fullCmd, L"/Processid:");
                            if (!pidGuid.empty()) {
                                std::wstring comName = LookupComAppIdName(pidGuid);
                                if (!comName.empty()) {
                                    meta.roleLabel = L"COM 宿主: " + comName;
                                } else {
                                    meta.roleLabel = L"COM 宿主: " + pidGuid;
                                }
                            } else if (meta.roleLabel.empty()) {
                                meta.roleLabel = L"COM 代理宿主";
                            }
                        }

                        // Store command line only when it adds arguments beyond fullPath (saves heap across 300+ procs)
                        std::wstring_view trimmedCmd = fullCmd;
                        while (!trimmedCmd.empty() && (trimmedCmd.front() == L' ' || trimmedCmd.front() == L'\t')) trimmedCmd.remove_prefix(1);
                        while (!trimmedCmd.empty() && (trimmedCmd.back() == L' ' || trimmedCmd.back() == L'\t')) trimmedCmd.remove_suffix(1);
                        std::wstring_view unquoted = trimmedCmd;
                        if (unquoted.size() >= 2 && unquoted.front() == L'"' && unquoted.back() == L'"') {
                            unquoted = unquoted.substr(1, unquoted.size() - 2);
                        }
                        if (!unquoted.empty() && !EqualsIgnoreCase(unquoted, meta.fullPath)) {
                            if (trimmedCmd.size() <= 128) {
                                meta.commandLine.assign(trimmedCmd);
                            } else {
                                meta.commandLine.assign(trimmedCmd.substr(0, 125));
                                meta.commandLine += L"...";
                            }
                        }
                    }
                }
            }
        }

        CloseHandle(hProc);
    }

    if (meta.fullPath.empty() && g_NtQuerySystemInformation && proc.pid > 4) {
        wchar_t ntPathBuf[512]{};
        NT_SYSTEM_PROCESS_ID_INFORMATION spii{};
        spii.ProcessId = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(proc.pid));
        spii.ImageName.Length = 0;
        spii.ImageName.MaximumLength = sizeof(ntPathBuf) - sizeof(wchar_t);
        spii.ImageName.Buffer = ntPathBuf;
        if (g_NtQuerySystemInformation(kSystemProcessIdInformation, &spii, sizeof(spii), nullptr) >= 0 &&
            spii.ImageName.Length > 0) {
            meta.fullPath = NormalizeNtPath(
                std::wstring_view(spii.ImageName.Buffer, spii.ImageName.Length / sizeof(wchar_t)));
        }
    }

    if (!meta.fullPath.empty()) {
        meta.friendlyAppName = LookupExeDescription(meta.fullPath);
    }
    if (meta.ext && !meta.ext->attributedHostPath.empty()) {
        std::wstring hostDesc = LookupExeDescription(meta.ext->attributedHostPath);
        if (!hostDesc.empty()) {
            meta.ext->attributedHostName = std::move(hostDesc);
        }
    }

    if (proc.pid > 4) {
        if (servicePidMap_.empty() ||
            EqualsIgnoreCase(proc.imageName, L"svchost.exe") ||
            EqualsIgnoreCase(proc.imageName, L"services.exe")) {
            RefreshServicePidMapIfNeeded(GetTickCount64());
        }
        auto svcIt = servicePidMap_.find(proc.pid);
        if (svcIt != servicePidMap_.end() && !svcIt->second.empty()) {
            meta.EnsureExt().serviceNames = svcIt->second;
            if (meta.roleLabel.empty() || EqualsIgnoreCase(proc.imageName, L"svchost.exe")) {
                meta.roleLabel = L"服务: " + svcIt->second;
            }
        }
    }

    // Precompute primary group key once so UpdateFullTree does ZERO ToLowerW allocations per tick!
    if (!meta.PackageFamilyName().empty()) {
        meta.cachedGroupKey = L"PFN:" + ToLowerW(meta.PackageFamilyName());
        meta.cachedGroupOrigin = 1;
    } else if (!meta.Aumid().empty()) {
        meta.cachedGroupKey = L"AUMID:" + ToLowerW(meta.Aumid());
        meta.cachedGroupOrigin = 1;
    } else if (!meta.fullPath.empty()) {
        meta.cachedGroupKey = L"PATH:" + ToLowerW(meta.fullPath);
        meta.cachedGroupOrigin = 4;
    }

    // Tighten capacity once on creation to eliminate heap slack across 300+ processes
    meta.fullPath.shrink_to_fit();
    meta.friendlyAppName.shrink_to_fit();
    meta.commandLine.shrink_to_fit();
    meta.roleLabel.shrink_to_fit();
    meta.cachedGroupKey.shrink_to_fit();
    meta.lowerImageName.shrink_to_fit();
    if (meta.ext) {
        meta.ext->packageFamilyName.shrink_to_fit();
        meta.ext->aumid.shrink_to_fit();
        meta.ext->attributedHostExe.shrink_to_fit();
        meta.ext->attributedHostLower.shrink_to_fit();
        meta.ext->attributedPfn.shrink_to_fit();
        meta.ext->attributedPfnGroupKey.shrink_to_fit();
        meta.ext->webviewUserDataTag.shrink_to_fit();
        meta.ext->attributedHostPath.shrink_to_fit();
        meta.ext->attributedHostName.shrink_to_fit();
        meta.ext->serviceNames.shrink_to_fit();
    }
}

const ProcessStaticMeta* NtTelemetryCollector::GetStaticMeta(uint32_t pid, int64_t createTime) const noexcept {
    ProcInstanceKey key{ pid, createTime };
    auto it = staticMetaMap_.find(key);
    return (it != staticMetaMap_.end()) ? &it->second : nullptr;
}

