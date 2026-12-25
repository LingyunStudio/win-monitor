#include "main_window_internal.h"
#include <memory>

using namespace MwInternal;

void MainWindow::ToggleTheme() {
    if (theme_.isDark) {
        settings_.themePreset = AppThemePreset::PorcelainLight;
        settings_.isDarkTheme = false;
    } else {
        settings_.themePreset = AppThemePreset::ObsidianDark;
        settings_.isDarkTheme = true;
    }
    ApplySettingsToAll(true);
}

void MainWindow::CycleRefreshRate() {
    if (settings_.refreshIntervalMs == 1000) settings_.refreshIntervalMs = 500;
    else if (settings_.refreshIntervalMs == 500) settings_.refreshIntervalMs = 2000;
    else if (settings_.refreshIntervalMs == 2000) settings_.refreshIntervalMs = 0;
    else settings_.refreshIntervalMs = 1000;
    ApplySettingsToAll(true);
}

void MainWindow::ToggleOverlayWithFreshData() {
    if (!EnsureDirect2D()) return;
    EnsureOverlayCreated();
    const bool turningOn = !overlay_.IsVisible();
    overlay_.Toggle();
    if (turningOn && overlay_.IsPhysicallyVisible()) {
        const bool mainOnScreen = (hwnd_ && IsWindowVisible(hwnd_) && !IsIconic(hwnd_));
        if (!mainOnScreen || (GetTickCount64() - lastSysSampleTick_) > 1200) {
            RefreshTelemetry();
        } else {
            grouper_.CollectWatchedSnapshots(watchedSnapshots_);
            overlay_.UpdateData(sysSnap_, watchedSnapshots_);
        }
    }
    if (hwnd_ && IsWindowVisible(hwnd_)) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void MainWindow::RunNewTaskDialog() {
    // Native Windows Task Manager "Run New Task" dialog (shell32.dll ordinal 61)
    using FnRunFileDlg = void(WINAPI*)(HWND, HICON, LPCWSTR, LPCWSTR, LPCWSTR, UINT);
    HMODULE hShell = LoadLibraryW(L"shell32.dll");
    if (hShell) {
        auto fnRun = reinterpret_cast<FnRunFileDlg>(GetProcAddress(hShell, MAKEINTRESOURCEA(61)));
        if (fnRun) {
            fnRun(hwnd_, nullptr, nullptr, I18n::Tr(I18n::S::DlgRunTitle),
                  I18n::Tr(I18n::S::DlgRunDesc), 0);
            FreeLibrary(hShell);
            return;
        }
        FreeLibrary(hShell);
    }
    ShellExecuteW(hwnd_, L"open", L"cmd.exe", nullptr, nullptr, SW_SHOWNORMAL);
}

static bool TerminatePidSafe(uint32_t pid, std::wstring_view imageName) {
    if (NtTelemetryCollector::IsCriticalSystemProcess(imageName, pid)) return false;
    HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
    if (!h) return false;
    BOOL ok = TerminateProcess(h, 1);
    CloseHandle(h);
    return ok != FALSE;
}

void MainWindow::TerminateTargetsWithConfirm(
    bool entireGroupTree,
    const std::wstring& displayName,
    const std::vector<std::pair<uint32_t, std::wstring>>& targets) {
    if (targets.empty()) return;

    bool allCritical = true;
    for (const auto& [pid, name] : targets) {
        if (!NtTelemetryCollector::IsCriticalSystemProcess(name, pid)) {
            allCritical = false;
            break;
        }
    }
    if (allCritical) {
        MessageBoxW(hwnd_, I18n::Tr(I18n::S::MsgProtectedBody),
                    I18n::Tr(I18n::S::MsgProtectedTitle), MB_ICONINFORMATION);
        return;
    }

    wchar_t prompt[512];
    const wchar_t* title = nullptr;
    if (entireGroupTree && targets.size() > 1) {
        std::swprintf(prompt, 512,
                      I18n::Tr(I18n::S::MsgKillTreeFmt),
                      displayName.c_str(), static_cast<unsigned>(targets.size()));
        title = I18n::Tr(I18n::S::MsgKillTreeTitle);
    } else {
        std::swprintf(prompt, 512, I18n::Tr(I18n::S::MsgKillProcFmt),
                      targets[0].second.c_str(), targets[0].first);
        title = I18n::Tr(I18n::S::MsgKillProcTitle);
    }

    if (MessageBoxW(hwnd_, prompt, title, MB_ICONWARNING | MB_YESNO | MB_DEFBUTTON2) == IDYES) {
        int succeeded = 0;
        for (const auto& [pid, name] : targets) {
            if (TerminatePidSafe(pid, name)) ++succeeded;
        }
        if (succeeded == 0) {
            MessageBoxW(hwnd_, I18n::Tr(I18n::S::MsgProcCtrlFail),
                        I18n::Tr(I18n::S::MsgProcCtrlTitle), MB_ICONINFORMATION);
        } else {
            Sleep(80);
            RefreshTelemetry();
        }
    }
}

void MainWindow::TerminateSelectedRow(bool entireGroupTree) {
    if (selectedRow_ < 0 || static_cast<size_t>(selectedRow_) >= flatRows_.size()) return;
    const auto& row = flatRows_[selectedRow_];
    const auto& groups = grouper_.GetFullGroups();
    if (row.groupIndex >= groups.size()) return;
    const auto& grp = groups[row.groupIndex];

    // Snapshot target PIDs BEFORE MessageBoxW (modal loop allows WM_TIMER to rebuild flatRows_/groups!)
    std::vector<std::pair<uint32_t, std::wstring>> targets;
    if (entireGroupTree || row.isGroupHeader) {
        targets.reserve(grp.members.size());
        for (const auto& m : grp.members) {
            targets.emplace_back(m.pid, m.imageName);
        }
        TerminateTargetsWithConfirm(true, grp.displayName, targets);
    } else if (row.memberIndex < grp.members.size()) {
        targets.emplace_back(grp.members[row.memberIndex].pid, grp.members[row.memberIndex].imageName);
        TerminateTargetsWithConfirm(false, grp.members[row.memberIndex].imageName, targets);
    }
}

bool MainWindow::IsSelectedRowExplorer() const noexcept {
    if (selectedRow_ < 0 || static_cast<size_t>(selectedRow_) >= flatRows_.size()) return false;
    const auto& row = flatRows_[selectedRow_];
    const auto& groups = grouper_.GetFullGroups();
    if (row.groupIndex >= groups.size()) return false;
    const auto& grp = groups[row.groupIndex];
    if ((!row.isGroupHeader || row.isFlatDetail) && row.memberIndex < grp.members.size()) {
        return EqualsIgnoreCase(grp.members[row.memberIndex].imageName, L"explorer.exe");
    }
    for (const auto& m : grp.members) {
        if (EqualsIgnoreCase(m.imageName, L"explorer.exe")) return true;
    }
    return EqualsIgnoreCase(ExtractFileName(grp.iconExePath), L"explorer.exe");
}

void MainWindow::RestartExplorerAsync(std::vector<uint32_t> targetPids) {
    if (!hwnd_ || targetPids.empty()) return;
    struct ExplorerRestartCtx {
        HWND hwnd;
        std::vector<uint32_t> pids;
    };
    auto* ctx = new ExplorerRestartCtx{ hwnd_, std::move(targetPids) };
    HANDLE hThread = CreateThread(nullptr, 0, [](LPVOID param) -> DWORD {
        std::unique_ptr<ExplorerRestartCtx> guard(static_cast<ExplorerRestartCtx*>(param));
        bool ok = NtTelemetryCollector::RestartExplorerProcessSafe(guard->pids);
        if (IsWindow(guard->hwnd)) {
            PostMessageW(guard->hwnd, kWmAsyncRestartDone, ok ? 1u : 0u, 1);
        }
        return 0;
    }, ctx, 0, nullptr);
    if (hThread) {
        CloseHandle(hThread);
    } else {
        delete ctx;
    }
}

void MainWindow::RestartServicesAsync(std::vector<std::wstring> serviceNames) {
    if (!hwnd_ || serviceNames.empty()) return;
    struct ServiceRestartCtx {
        HWND hwnd;
        std::vector<std::wstring> names;
    };
    auto* ctx = new ServiceRestartCtx{ hwnd_, std::move(serviceNames) };
    HANDLE hThread = CreateThread(nullptr, 0, [](LPVOID param) -> DWORD {
        std::unique_ptr<ServiceRestartCtx> guard(static_cast<ServiceRestartCtx*>(param));
        bool allOk = true;
        for (const auto& name : guard->names) {
            if (!NtTelemetryCollector::ControlWindowsService(name, true, true)) {
                allOk = false;
            }
        }
        if (IsWindow(guard->hwnd)) {
            PostMessageW(guard->hwnd, kWmAsyncRestartDone, allOk ? 1u : 0u, 2);
        }
        return 0;
    }, ctx, 0, nullptr);
    if (hThread) {
        CloseHandle(hThread);
    } else {
        delete ctx;
    }
}

void MainWindow::RestartSelectedExplorer() {
    if (selectedRow_ < 0 || static_cast<size_t>(selectedRow_) >= flatRows_.size()) return;
    const auto& row = flatRows_[selectedRow_];
    const auto& groups = grouper_.GetFullGroups();
    if (row.groupIndex >= groups.size()) return;
    const auto& grp = groups[row.groupIndex];

    std::vector<uint32_t> pids;
    if ((!row.isGroupHeader || row.isFlatDetail) && row.memberIndex < grp.members.size()) {
        if (EqualsIgnoreCase(grp.members[row.memberIndex].imageName, L"explorer.exe")) {
            pids.push_back(grp.members[row.memberIndex].pid);
        }
    } else {
        for (const auto& m : grp.members) {
            if (EqualsIgnoreCase(m.imageName, L"explorer.exe")) {
                pids.push_back(m.pid);
            }
        }
    }
    if (!pids.empty()) {
        RestartExplorerAsync(std::move(pids));
    }
}

void MainWindow::OpenFileLocationPath(const std::wstring& path) {
    if (IsSafeExistingFilePath(path)) {
        std::wstring param = L"/select,\"" + path + L"\"";
        ShellExecuteW(hwnd_, L"open", L"explorer.exe", param.c_str(), nullptr, SW_SHOWNORMAL);
    }
}

void MainWindow::OpenFilePropertiesPath(const std::wstring& path) {
    if (IsSafeExistingFilePath(path)) {
        SHELLEXECUTEINFOW sei{};
        sei.cbSize = sizeof(sei);
        sei.fMask  = SEE_MASK_INVOKEIDLIST;
        sei.hwnd   = hwnd_;
        sei.lpVerb = L"properties";
        sei.lpFile = path.c_str();
        sei.nShow  = SW_SHOW;
        ShellExecuteExW(&sei);
    }
}

void MainWindow::OpenSelectedFileLocation() {
    if (selectedRow_ < 0 || static_cast<size_t>(selectedRow_) >= flatRows_.size()) return;
    const auto& row = flatRows_[selectedRow_];
    const auto& groups = grouper_.GetFullGroups();
    if (row.groupIndex >= groups.size()) return;
    const auto& grp = groups[row.groupIndex];

    std::wstring path = grp.iconExePath;
    if ((!row.isGroupHeader || row.isFlatDetail) && row.memberIndex < grp.members.size() &&
        !grp.members[row.memberIndex].FullPath().empty()) {
        path.assign(grp.members[row.memberIndex].FullPath());
    }
    OpenFileLocationPath(path);
}

void MainWindow::OpenSelectedFileProperties() {
    if (selectedRow_ < 0 || static_cast<size_t>(selectedRow_) >= flatRows_.size()) return;
    const auto& row = flatRows_[selectedRow_];
    const auto& groups = grouper_.GetFullGroups();
    if (row.groupIndex >= groups.size()) return;
    const auto& grp = groups[row.groupIndex];

    std::wstring path = grp.iconExePath;
    if ((!row.isGroupHeader || row.isFlatDetail) && row.memberIndex < grp.members.size() &&
        !grp.members[row.memberIndex].FullPath().empty()) {
        path.assign(grp.members[row.memberIndex].FullPath());
    }
    OpenFilePropertiesPath(path);
}

void MainWindow::CopySelectedRowInfo() {
    if (selectedRow_ < 0 || static_cast<size_t>(selectedRow_) >= flatRows_.size()) return;
    const auto& row = flatRows_[selectedRow_];
    const auto& groups = grouper_.GetFullGroups();
    if (row.groupIndex >= groups.size()) return;
    const auto& grp = groups[row.groupIndex];

    std::wstring info;
    if (row.isGroupHeader) {
        info = std::wstring(I18n::Tr(I18n::S::CopyGroupName)) + grp.displayName +
               L"\r\n" + I18n::Tr(I18n::S::CopyProcCount) + std::to_wstring(grp.totalProcessCount) +
               L"\r\n" + I18n::Tr(I18n::S::CopyGroupCpu) + FormatPercent(grp.totalCpuPercent) +
               L"\r\n" + I18n::Tr(I18n::S::CopyGroupMem) + FormatBytesMemory(grp.totalPrivateWorkingSet) +
               L"\r\n" + I18n::Tr(I18n::S::CopyPath) + grp.iconExePath +
               L"\r\n" + I18n::Tr(I18n::S::CopyPkgId) + grp.packageFamilyName;
    } else if (row.memberIndex < grp.members.size()) {
        const auto& m = grp.members[row.memberIndex];
        std::wstring roleStr = I18n::LocalizeRole(m.RoleLabel());
        std::wstring_view cmdLine = m.CommandLine().empty() ? m.FullPath() : m.CommandLine();
        info = std::wstring(I18n::Tr(I18n::S::CopyProcess)) + m.imageName + L" (PID " + std::to_wstring(m.pid) + L")" +
               L"\r\n" + I18n::Tr(I18n::S::CopyRole) + roleStr;
        if (m.isWebView && !m.hostAppName.empty()) {
            info += L"\r\n" + std::wstring(I18n::Tr(I18n::S::CopyHostApp)) + m.hostAppName;
        }
        info += L"\r\nCPU: " + FormatPercent(m.cpuPercent) +
                L"\r\n" + I18n::Tr(I18n::S::CopyPrivWs) + FormatBytesMemory(m.privateWorkingSet) +
                L"\r\n" + I18n::Tr(I18n::S::CopyPath) + std::wstring(m.FullPath()) +
                L"\r\n" + I18n::Tr(I18n::S::CopyCmdLine) + std::wstring(cmdLine);
    } else {
        return;
    }
    CopyTextToClipboard(hwnd_, info.c_str());
}

void MainWindow::ShowRowContextMenu(int screenX, int screenY, int rowIdx) {
    if (rowIdx < 0 || static_cast<size_t>(rowIdx) >= flatRows_.size()) return;
    const auto& row = flatRows_[rowIdx];
    const auto& groups = grouper_.GetFullGroups();
    if (row.groupIndex >= groups.size()) return;
    const auto& grp = groups[row.groupIndex];
    // Snapshot values BEFORE showing menu (modal loop lets WM_TIMER rebuild flatRows_/fullGroups_!)
    const std::wstring groupKey = grp.groupKey;
    const std::wstring groupDisplayName = grp.displayName;
    const bool isGroupHdr = row.isGroupHeader;
    const bool isWatched  = row.isWatched;
    const uint32_t totalProcCount = grp.totalProcessCount;
    const uint32_t targetPid = ((!isGroupHdr || row.isFlatDetail) && row.memberIndex < grp.members.size())
        ? grp.members[row.memberIndex].pid : grp.representativePid;
    std::wstring targetProcName = grp.displayName;
    std::wstring targetExePath = grp.iconExePath;
    std::wstring targetCmdLine;
    if ((!isGroupHdr || row.isFlatDetail) && row.memberIndex < grp.members.size()) {
        const auto& mem = grp.members[row.memberIndex];
        targetProcName = mem.imageName;
        if (!mem.FullPath().empty()) targetExePath.assign(mem.FullPath());
        if (!mem.CommandLine().empty()) targetCmdLine.assign(mem.CommandLine());
    } else if (!grp.members.empty()) {
        for (const auto& mem : grp.members) {
            if (mem.pid == grp.representativePid) {
                targetProcName = mem.imageName;
                if (!mem.CommandLine().empty()) targetCmdLine.assign(mem.CommandLine());
                break;
            }
        }
    }
    if (targetCmdLine.empty()) targetCmdLine = targetExePath;

    std::vector<std::pair<uint32_t, std::wstring>> groupTargets;
    groupTargets.reserve(grp.members.size());
    for (const auto& m : grp.members) {
        groupTargets.emplace_back(m.pid, m.imageName);
    }

    std::vector<std::pair<uint32_t, std::wstring>> actionTargets;
    if (isGroupHdr) {
        actionTargets = groupTargets;
    } else if (row.memberIndex < grp.members.size()) {
        actionTargets.emplace_back(grp.members[row.memberIndex].pid, grp.members[row.memberIndex].imageName);
    }

    // Detect Windows Task Manager "Restart" eligibility:
    // 1. Windows Explorer (explorer.exe)
    // 2. Active processes hosting stoppable Windows services (e.g. svchost.exe / standalone services)
    bool isExplorerTarget = false;
    std::vector<uint32_t> explorerPids;
    std::vector<uint32_t> candidateServicePids;
    candidateServicePids.reserve(actionTargets.size());
    for (const auto& [pid, name] : actionTargets) {
        candidateServicePids.push_back(pid);
        if (EqualsIgnoreCase(name, L"explorer.exe")) {
            isExplorerTarget = true;
            explorerPids.push_back(pid);
        }
    }
    std::vector<std::wstring> restartableServices;
    if (!isExplorerTarget && !candidateServicePids.empty()) {
        NtTelemetryCollector::QueryRestartableServicesForPids(candidateServicePids, restartableServices);
    }

    std::vector<UiMenuItem> menu;
    menu.reserve(16);

    // ---- Section 1: High-Frequency Destructive / Lifecycle Action at Top ----
    if (isGroupHdr && totalProcCount > 1) {
        wchar_t killTreeLabel[96];
        std::swprintf(killTreeLabel, 96, I18n::Tr(I18n::S::MenuEndGroupFmt), totalProcCount);
        menu.push_back(UiMenuItem::Action(CMD_KILL_GROUP_TREE, killTreeLabel, MenuIcon::KillCircle, L"Del", true, false, true));
    } else {
        menu.push_back(UiMenuItem::Action(CMD_KILL_SINGLE, I18n::Tr(I18n::S::MenuEndProcess), MenuIcon::KillCircle, L"Del", true, false, true));
        if (totalProcCount > 1) {
            wchar_t killTreeLabel[96];
            std::swprintf(killTreeLabel, 96, I18n::Tr(I18n::S::MenuEndGroupFmt), totalProcCount);
            menu.push_back(UiMenuItem::Action(CMD_KILL_GROUP_TREE, killTreeLabel, MenuIcon::KillCircle, L"", true, false, true));
        }
    }

    if (isExplorerTarget) {
        menu.push_back(UiMenuItem::Action(CMD_RESTART_PROC, I18n::Tr(I18n::S::MenuRestartProc), MenuIcon::Restart));
    } else if (!restartableServices.empty()) {
        if (restartableServices.size() == 1) {
            wchar_t restartLabel[128];
            std::swprintf(restartLabel, 128, I18n::Tr(I18n::S::MenuRestartSvcFmt), restartableServices[0].c_str());
            menu.push_back(UiMenuItem::Action(CMD_RESTART_PROC, restartLabel, MenuIcon::Restart));
        } else {
            menu.push_back(UiMenuItem::Action(CMD_RESTART_PROC, I18n::Tr(I18n::S::MenuRestartProc), MenuIcon::Restart));
        }
    }

    menu.push_back(UiMenuItem::Separator());

    // ---- Section 2: Direct Process Controls (Suspend/Resume, EcoQoS, Priority) ----
    const bool isEcoNow  = ecoPids_.contains(targetPid) || NtTelemetryCollector::GetProcessEcoModeSafe(targetPid);
    const bool isSuspNow = suspendedPids_.contains(targetPid);

    menu.push_back(UiMenuItem::Action(
        isSuspNow ? CMD_RESUME_PROC : CMD_SUSPEND_PROC,
        I18n::Tr(isSuspNow ? I18n::S::MenuResume : I18n::S::MenuSuspendShort),
        isSuspNow ? MenuIcon::Play : MenuIcon::Pause,
        L"", true, false, false, isSuspNow));

    menu.push_back(UiMenuItem::Action(
        isEcoNow ? CMD_ECO_DISABLE : CMD_ECO_ENABLE,
        I18n::Tr(I18n::S::MenuEcoMode),
        MenuIcon::EcoLeaf,
        L"", true, isEcoNow, false, isEcoNow));

    const DWORD curPrio = NtTelemetryCollector::GetProcessPriorityClassSafe(targetPid);
    std::vector<UiMenuItem> prioItems = {
        UiMenuItem::Action(CMD_PRIO_REALTIME, I18n::Tr(I18n::S::MenuPrioRealtime), MenuIcon::None, L"", true, curPrio == REALTIME_PRIORITY_CLASS),
        UiMenuItem::Action(CMD_PRIO_HIGH,     I18n::Tr(I18n::S::MenuPrioHigh),     MenuIcon::None, L"", true, curPrio == HIGH_PRIORITY_CLASS),
        UiMenuItem::Action(CMD_PRIO_ABOVE,    I18n::Tr(I18n::S::MenuPrioAbove),    MenuIcon::None, L"", true, curPrio == ABOVE_NORMAL_PRIORITY_CLASS),
        UiMenuItem::Action(CMD_PRIO_NORMAL,   I18n::Tr(I18n::S::MenuPrioNormal),   MenuIcon::None, L"", true, curPrio == NORMAL_PRIORITY_CLASS),
        UiMenuItem::Action(CMD_PRIO_BELOW,    I18n::Tr(I18n::S::MenuPrioBelow),    MenuIcon::None, L"", true, curPrio == BELOW_NORMAL_PRIORITY_CLASS),
        UiMenuItem::Action(CMD_PRIO_IDLE,     I18n::Tr(I18n::S::MenuPrioIdle),     MenuIcon::None, L"", true, curPrio == IDLE_PRIORITY_CLASS)
    };
    menu.push_back(UiMenuItem::Submenu(I18n::Tr(I18n::S::MenuPriority), MenuIcon::Gauge, std::move(prioItems)));

    menu.push_back(UiMenuItem::Separator());

    // ---- Section 3: WinMonitor Monitoring (Pin to Overlay & Resource Recorder) ----
    menu.push_back(UiMenuItem::Action(
        CMD_TOGGLE_WATCH,
        I18n::Tr(isWatched ? I18n::S::MenuUnpinOverlay : I18n::S::MenuPinOverlay),
        MenuIcon::Pin,
        L"", true, isWatched, false, isWatched));

    const bool isRecTarget = recorder_.HasTarget(groupKey);
    const bool recIdle = !recorder_.IsActive();
    std::vector<UiMenuItem> recItems = {
        UiMenuItem::Action(CMD_QUICK_RECORD_APP, I18n::Tr(I18n::S::RecMenuQuickRecord), MenuIcon::RecordDot, L"", recIdle),
        UiMenuItem::Action(CMD_TOGGLE_RECORD_TARGET,
                           I18n::Tr(isRecTarget ? I18n::S::RecMenuRemoveTarget : I18n::S::RecMenuAddTarget),
                           MenuIcon::None, L"", recIdle, isRecTarget)
    };
    menu.push_back(UiMenuItem::Submenu(I18n::Tr(I18n::S::MenuRecordSub), MenuIcon::RecordDot, std::move(recItems)));

    menu.push_back(UiMenuItem::Separator());

    // ---- Section 3.5: Deep Process Inspector (Modules / Threads / Handles / Network) ----
    menu.push_back(UiMenuItem::Action(CMD_INSPECT_MODULES, I18n::Tr(I18n::S::MenuInspectModules), MenuIcon::Layout, L"", targetPid > 4));
    menu.push_back(UiMenuItem::Action(CMD_INSPECT_THREADS, I18n::Tr(I18n::S::MenuInspectThreads), MenuIcon::Gauge,  L"", targetPid > 0));
    menu.push_back(UiMenuItem::Action(CMD_INSPECT_HANDLES, I18n::Tr(I18n::S::MenuInspectHandles), MenuIcon::Info,   L"", targetPid > 4));
    menu.push_back(UiMenuItem::Action(CMD_INSPECT_NETWORK, I18n::Tr(I18n::S::MenuInspectNetwork), MenuIcon::OverlayPip, L"", targetPid > 0));

    menu.push_back(UiMenuItem::Separator());

    // ---- Section 4: Expand, Open File Location, Copy Submenu, Properties ----
    if (!settings_.flatProcessView && totalProcCount > 1) {
        const bool expanded = grouper_.IsGroupExpanded(groupKey);
        menu.push_back(UiMenuItem::Action(
            CMD_TOGGLE_EXPAND,
            I18n::Tr(expanded ? I18n::S::MenuCollapseShort : I18n::S::MenuExpandShort),
            expanded ? MenuIcon::Collapse : MenuIcon::Expand));
    }

    const bool hasPath = IsSafeExistingFilePath(targetExePath);
    menu.push_back(UiMenuItem::Action(CMD_OPEN_LOCATION, I18n::Tr(I18n::S::MenuOpenFileLoc), MenuIcon::Folder, L"", hasPath));

    std::vector<UiMenuItem> copyItems = {
        UiMenuItem::Action(CMD_COPY_NAME,    I18n::Tr(I18n::S::MenuCopyName)),
        UiMenuItem::Action(CMD_COPY_PID,     I18n::Tr(I18n::S::MenuCopyPid),     MenuIcon::None, L"", targetPid > 0),
        UiMenuItem::Action(CMD_COPY_PATH,    I18n::Tr(I18n::S::MenuCopyPath),    MenuIcon::None, L"", !targetExePath.empty()),
        UiMenuItem::Action(CMD_COPY_CMDLINE, I18n::Tr(I18n::S::MenuCopyCmdLine), MenuIcon::None, L"", !targetCmdLine.empty()),
        UiMenuItem::Separator(),
        UiMenuItem::Action(CMD_COPY_INFO,    I18n::Tr(I18n::S::MenuCopyAllInfo))
    };
    menu.push_back(UiMenuItem::Submenu(I18n::Tr(I18n::S::MenuCopySub), MenuIcon::Copy, std::move(copyItems)));

    menu.push_back(UiMenuItem::Action(CMD_FILE_PROPERTIES, I18n::Tr(I18n::S::MenuFileProp), MenuIcon::Info, L"", hasPath));

    UINT cmd = UiContextMenu::Show(hInst_, hwnd_, d2dFactory_.Get(), dwriteFactory_.Get(), theme_, menu, screenX, screenY);

    auto applyToTargetOrGroupSafe = [&](auto fn, bool blockCritical, auto onPidSuccess) {
        int attempted = 0;
        int succeeded = 0;
        for (const auto& [pid, name] : actionTargets) {
            if (!blockCritical || !NtTelemetryCollector::IsCriticalSystemProcess(name, pid)) {
                ++attempted;
                if (fn(pid)) {
                    ++succeeded;
                    onPidSuccess(pid);
                }
            }
        }
        if (attempted == 0 && blockCritical) {
            MessageBoxW(hwnd_, I18n::Tr(I18n::S::MsgProtectedBody),
                        I18n::Tr(I18n::S::MsgProtectedTitle), MB_ICONINFORMATION);
        } else if (succeeded == 0) {
            MessageBoxW(hwnd_, I18n::Tr(I18n::S::MsgProcCtrlFail),
                        I18n::Tr(I18n::S::MsgProcCtrlTitle), MB_ICONINFORMATION);
        } else {
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
    };
    auto noopPid = [](uint32_t) {};

    switch (cmd) {
    case CMD_TOGGLE_WATCH:
        grouper_.ToggleWatchGroup(groupKey);
        grouper_.CollectWatchedSnapshots(watchedSnapshots_);
        overlay_.UpdateData(sysSnap_, watchedSnapshots_);
        RebuildRowsOnly();
        InvalidateRect(hwnd_, nullptr, FALSE);
        break;
    case CMD_OPEN_OVERLAY:
        if (!overlay_.IsVisible()) {
            grouper_.AddWatchGroup(groupKey);
            grouper_.CollectWatchedSnapshots(watchedSnapshots_);
            overlay_.UpdateData(sysSnap_, watchedSnapshots_);
            overlay_.Show();
        } else {
            overlay_.Hide();
        }
        RebuildRowsOnly();
        InvalidateRect(hwnd_, nullptr, FALSE);
        break;
    case CMD_CLEAR_WATCH:
        if (MessageBoxW(hwnd_, I18n::Tr(I18n::S::MsgClearPinsBody),
                        I18n::Tr(I18n::S::MsgClearPinsTitle), MB_ICONQUESTION | MB_YESNO | MB_DEFBUTTON2) == IDYES) {
            grouper_.ClearWatchedGroups();
            grouper_.CollectWatchedSnapshots(watchedSnapshots_);
            overlay_.UpdateData(sysSnap_, watchedSnapshots_);
            RebuildRowsOnly();
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        break;
    case CMD_TOGGLE_RECORD_TARGET:
        if (!recorder_.IsActive()) {
            recorder_.ToggleTarget(groupKey, groupDisplayName, targetExePath);
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        break;
    case CMD_QUICK_RECORD_APP:
        QuickRecordGroup(groupKey, groupDisplayName, targetExePath);
        break;
    case CMD_TOGGLE_EXPAND:
        grouper_.ToggleExpandGroup(groupKey);
        RebuildRowsOnly();
        InvalidateRect(hwnd_, nullptr, FALSE);
        break;
    case CMD_PRIO_REALTIME: applyToTargetOrGroupSafe([](uint32_t p) { return NtTelemetryCollector::SetProcessPriorityClassSafe(p, REALTIME_PRIORITY_CLASS); }, false, noopPid); break;
    case CMD_PRIO_HIGH:     applyToTargetOrGroupSafe([](uint32_t p) { return NtTelemetryCollector::SetProcessPriorityClassSafe(p, HIGH_PRIORITY_CLASS); }, false, noopPid); break;
    case CMD_PRIO_ABOVE:    applyToTargetOrGroupSafe([](uint32_t p) { return NtTelemetryCollector::SetProcessPriorityClassSafe(p, ABOVE_NORMAL_PRIORITY_CLASS); }, false, noopPid); break;
    case CMD_PRIO_NORMAL:   applyToTargetOrGroupSafe([](uint32_t p) { return NtTelemetryCollector::SetProcessPriorityClassSafe(p, NORMAL_PRIORITY_CLASS); }, false, noopPid); break;
    case CMD_PRIO_BELOW:    applyToTargetOrGroupSafe([](uint32_t p) { return NtTelemetryCollector::SetProcessPriorityClassSafe(p, BELOW_NORMAL_PRIORITY_CLASS); }, false, noopPid); break;
    case CMD_PRIO_IDLE:     applyToTargetOrGroupSafe([](uint32_t p) { return NtTelemetryCollector::SetProcessPriorityClassSafe(p, IDLE_PRIORITY_CLASS); }, false, noopPid); break;
    case CMD_ECO_ENABLE:    applyToTargetOrGroupSafe([](uint32_t p) { return NtTelemetryCollector::SetProcessEcoModeSafe(p, true); }, true, [&](uint32_t p) { ecoPids_.insert(p); }); break;
    case CMD_ECO_DISABLE:   applyToTargetOrGroupSafe([](uint32_t p) { return NtTelemetryCollector::SetProcessEcoModeSafe(p, false); }, false, [&](uint32_t p) { ecoPids_.erase(p); }); break;
    case CMD_SUSPEND_PROC:  applyToTargetOrGroupSafe([](uint32_t p) { return NtTelemetryCollector::SuspendOrResumeProcessSafe(p, true); }, true, [&](uint32_t p) { suspendedPids_.insert(p); }); break;
    case CMD_RESUME_PROC:   applyToTargetOrGroupSafe([](uint32_t p) { return NtTelemetryCollector::SuspendOrResumeProcessSafe(p, false); }, false, [&](uint32_t p) { suspendedPids_.erase(p); }); break;
    case CMD_OPEN_LOCATION: OpenFileLocationPath(targetExePath); break;
    case CMD_FILE_PROPERTIES: OpenFilePropertiesPath(targetExePath); break;
    case CMD_INSPECT_MODULES: OpenProcessInspectorForPid(targetPid, InspectorTab::Modules); break;
    case CMD_INSPECT_THREADS: OpenProcessInspectorForPid(targetPid, InspectorTab::Threads); break;
    case CMD_INSPECT_HANDLES: OpenProcessInspectorForPid(targetPid, InspectorTab::Handles); break;
    case CMD_INSPECT_NETWORK: OpenProcessInspectorForPid(targetPid, InspectorTab::Network); break;
    case CMD_COPY_INFO:     CopySelectedRowInfo(); break;
    case CMD_COPY_NAME:     CopyTextToClipboard(hwnd_, targetProcName.c_str()); break;
    case CMD_COPY_PID: {
        std::wstring pidStr = std::to_wstring(targetPid);
        CopyTextToClipboard(hwnd_, pidStr.c_str());
        break;
    }
    case CMD_COPY_PATH:     CopyTextToClipboard(hwnd_, targetExePath.c_str()); break;
    case CMD_COPY_CMDLINE:  CopyTextToClipboard(hwnd_, targetCmdLine.c_str()); break;
    case CMD_RUN_NEW_TASK:  RunNewTaskDialog(); break;
    case CMD_RESTART_PROC:
        if (isExplorerTarget && !explorerPids.empty()) {
            RestartExplorerAsync(std::move(explorerPids));
        } else if (!restartableServices.empty()) {
            RestartServicesAsync(std::move(restartableServices));
        }
        break;
    case CMD_KILL_SINGLE:
        if (!actionTargets.empty()) {
            TerminateTargetsWithConfirm(false, actionTargets[0].second, { actionTargets[0] });
        }
        break;
    case CMD_KILL_GROUP_TREE:
        TerminateTargetsWithConfirm(true, groupDisplayName, groupTargets);
        break;
    }
}

void MainWindow::ShowServiceContextMenu(int screenX, int screenY, int svcIdx) {
    if (svcIdx < 0 || static_cast<size_t>(svcIdx) >= filteredServiceIndices_.size()) return;
    const std::wstring svcName = services_[filteredServiceIndices_[svcIdx]].serviceName;
    const bool running = (services_[filteredServiceIndices_[svcIdx]].currentState == SERVICE_RUNNING);

    std::vector<UiMenuItem> menu = {
        UiMenuItem::Action(CMD_SVC_START,   I18n::Tr(I18n::S::SvcMenuStart),   MenuIcon::Play,       L"", !running),
        UiMenuItem::Action(CMD_SVC_STOP,    I18n::Tr(I18n::S::SvcMenuStop),    MenuIcon::KillCircle, L"", running, false, true),
        UiMenuItem::Action(CMD_SVC_RESTART, I18n::Tr(I18n::S::SvcMenuRestart), MenuIcon::Restart,    L"", running),
        UiMenuItem::Separator(),
        UiMenuItem::Action(CMD_SVC_COPY,    I18n::Tr(I18n::S::SvcMenuCopy),    MenuIcon::Copy),
        UiMenuItem::Action(CMD_SVC_REFRESH, I18n::Tr(I18n::S::SvcMenuRefresh), MenuIcon::Restart,    L"F5")
    };

    UINT cmd = UiContextMenu::Show(hInst_, hwnd_, d2dFactory_.Get(), dwriteFactory_.Get(), theme_, menu, screenX, screenY);

    if (cmd == CMD_SVC_START) {
        if (!NtTelemetryCollector::ControlWindowsService(svcName, true, false)) {
            MessageBoxW(hwnd_, I18n::Tr(I18n::S::MsgSvcStartFail), I18n::Tr(I18n::S::MsgSvcTitle), MB_ICONINFORMATION);
        }
        RefreshServicesData();
        InvalidateRect(hwnd_, nullptr, FALSE);
    } else if (cmd == CMD_SVC_STOP) {
        if (!NtTelemetryCollector::ControlWindowsService(svcName, false, false)) {
            MessageBoxW(hwnd_, I18n::Tr(I18n::S::MsgSvcStopFail), I18n::Tr(I18n::S::MsgSvcTitle), MB_ICONINFORMATION);
        }
        RefreshServicesData();
        InvalidateRect(hwnd_, nullptr, FALSE);
    } else if (cmd == CMD_SVC_RESTART) {
        RestartServicesAsync({ svcName });
    } else if (cmd == CMD_SVC_COPY) {
        CopyTextToClipboard(hwnd_, svcName.c_str());
    } else if (cmd == CMD_SVC_REFRESH) {
        RefreshServicesData();
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void MainWindow::ShowStartupContextMenu(int screenX, int screenY, int appIdx) {
    if (appIdx < 0 || static_cast<size_t>(appIdx) >= filteredStartupIndices_.size()) return;
    const StartupAppItem appCopy = startupApps_[filteredStartupIndices_[appIdx]];

    std::vector<UiMenuItem> menu = {
        UiMenuItem::Action(CMD_ST_TOGGLE,
                           I18n::Tr(appCopy.isEnabled ? I18n::S::StMenuDisable : I18n::S::StMenuEnable),
                           appCopy.isEnabled ? MenuIcon::Ban : MenuIcon::Play,
                           L"", true, false, appCopy.isEnabled),
        UiMenuItem::Separator(),
        UiMenuItem::Action(CMD_ST_OPEN_LOC, I18n::Tr(I18n::S::MenuOpenFileLoc), MenuIcon::Folder, L"", !appCopy.exePath.empty()),
        UiMenuItem::Action(CMD_ST_COPY,     I18n::Tr(I18n::S::StMenuCopy),      MenuIcon::Copy),
        UiMenuItem::Separator(),
        UiMenuItem::Action(CMD_ST_REFRESH,  I18n::Tr(I18n::S::StMenuRefresh),   MenuIcon::Restart, L"F5")
    };

    UINT cmd = UiContextMenu::Show(hInst_, hwnd_, d2dFactory_.Get(), dwriteFactory_.Get(), theme_, menu, screenX, screenY);

    if (cmd == CMD_ST_TOGGLE) {
        if (NtTelemetryCollector::SetStartupAppEnabled(appCopy, !appCopy.isEnabled)) {
            for (auto& a : startupApps_) {
                if (a.name == appCopy.name && a.isMachineScope == appCopy.isMachineScope) {
                    a.isEnabled = !appCopy.isEnabled;
                    break;
                }
            }
            InvalidateRect(hwnd_, nullptr, FALSE);
        } else {
            MessageBoxW(hwnd_, I18n::Tr(I18n::S::MsgStAdminNeed), I18n::Tr(I18n::S::MsgStTitle), MB_ICONINFORMATION);
        }
    } else if (cmd == CMD_ST_OPEN_LOC && IsSafeExistingFilePath(appCopy.exePath)) {
        std::wstring param = L"/select,\"" + appCopy.exePath + L"\"";
        ShellExecuteW(hwnd_, L"open", L"explorer.exe", param.c_str(), nullptr, SW_SHOWNORMAL);
    } else if (cmd == CMD_ST_COPY) {
        CopyTextToClipboard(hwnd_, appCopy.command.c_str());
    } else if (cmd == CMD_ST_REFRESH) {
        RefreshStartupData();
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void MainWindow::ToggleSelectedServiceRunning() {
    if (selectedRow_ < 0 || static_cast<size_t>(selectedRow_) >= filteredServiceIndices_.size()) return;
    const std::wstring svcName = services_[filteredServiceIndices_[selectedRow_]].serviceName;
    const bool running = (services_[filteredServiceIndices_[selectedRow_]].currentState == SERVICE_RUNNING);
    if (!NtTelemetryCollector::ControlWindowsService(svcName, !running, false)) {
        MessageBoxW(hwnd_, I18n::Tr(running ? I18n::S::MsgSvcStopFail : I18n::S::MsgSvcStartFail),
                    I18n::Tr(I18n::S::MsgSvcTitle), MB_ICONINFORMATION);
    }
    RefreshServicesData();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::ToggleSelectedStartupEnabled() {
    if (selectedRow_ < 0 || static_cast<size_t>(selectedRow_) >= filteredStartupIndices_.size()) return;
    auto& app = startupApps_[filteredStartupIndices_[selectedRow_]];
    if (NtTelemetryCollector::SetStartupAppEnabled(app, !app.isEnabled)) {
        app.isEnabled = !app.isEnabled;
        SortFilteredStartupApps();
        InvalidateRect(hwnd_, nullptr, FALSE);
    } else {
        MessageBoxW(hwnd_, I18n::Tr(I18n::S::MsgStAdminNeed),
                    I18n::Tr(I18n::S::MsgStTitle), MB_ICONINFORMATION);
    }
}

void MainWindow::OpenSelectedStartupLocation() {
    if (selectedRow_ < 0 || static_cast<size_t>(selectedRow_) >= filteredStartupIndices_.size()) return;
    const auto& app = startupApps_[filteredStartupIndices_[selectedRow_]];
    if (IsSafeExistingFilePath(app.exePath)) {
        std::wstring param = L"/select,\"" + app.exePath + L"\"";
        ShellExecuteW(hwnd_, L"open", L"explorer.exe", param.c_str(), nullptr, SW_SHOWNORMAL);
    }
}

void MainWindow::ShowTrayContextMenu() {
    HideTrayPopup();
    if (!EnsureDirect2D()) return;
    POINT pt{};
    GetCursorPos(&pt);

    std::vector<UiMenuItem> styleItems = {
        UiMenuItem::Action(CMD_TRAY_STYLE_DARK_GLASS,   I18n::Tr(I18n::S::StyleDarkGlass),   MenuIcon::None, L"", true, settings_.overlayStyle == OverlayStyle::DarkTranslucent),
        UiMenuItem::Action(CMD_TRAY_STYLE_ULTRA_CLEAR,  I18n::Tr(I18n::S::StyleUltraClear),  MenuIcon::None, L"", true, settings_.overlayStyle == OverlayStyle::UltraClearDark),
        UiMenuItem::Action(CMD_TRAY_STYLE_FOLLOW_THEME, I18n::Tr(I18n::S::StyleFollowTheme), MenuIcon::None, L"", true, settings_.overlayStyle == OverlayStyle::FollowTheme),
        UiMenuItem::Action(CMD_TRAY_STYLE_LIGHT_GLASS,  I18n::Tr(I18n::S::StyleLightGlass),  MenuIcon::None, L"", true, settings_.overlayStyle == OverlayStyle::LightTranslucent)
    };
    std::vector<UiMenuItem> layoutItems = {
        UiMenuItem::Action(CMD_TRAY_LAYOUT_STANDARD,    I18n::Tr(I18n::S::LayoutStandard),   MenuIcon::None, L"", true, settings_.overlayLayout == OverlayLayout::StandardCard),
        UiMenuItem::Action(CMD_TRAY_LAYOUT_COMPACT_BAR, I18n::Tr(I18n::S::LayoutCompactBar), MenuIcon::None, L"", true, settings_.overlayLayout == OverlayLayout::CompactBar),
        UiMenuItem::Action(CMD_TRAY_LAYOUT_MINI_CARD,   I18n::Tr(I18n::S::LayoutMiniCard),   MenuIcon::None, L"", true, settings_.overlayLayout == OverlayLayout::MiniCard)
    };

    std::vector<UiMenuItem> menu;
    menu.push_back(UiMenuItem::Action(CMD_TRAY_SHOW_MAIN, I18n::Tr(I18n::S::TrayShowMain), MenuIcon::OverlayPip));
    if (recorder_.IsActive()) {
        std::wstring elStr = ResourceRecorder::FormatElapsedShort(recorder_.GetActiveElapsedSec(GetTickCount64()));
        wchar_t stopBuf[128]{};
        std::swprintf(stopBuf, 128, I18n::Tr(I18n::S::RecTrayStopFmt), elStr.c_str());
        menu.push_back(UiMenuItem::Action(CMD_TRAY_STOP_RECORD, stopBuf, MenuIcon::StopSquare, L"", true, false, false, true));
    }
    menu.push_back(UiMenuItem::Action(CMD_TRAY_TOGGLE_OVERLAY,
                                      I18n::Tr(overlay_.IsVisible() ? I18n::S::TrayToggleOvHide : I18n::S::TrayToggleOvShow),
                                      MenuIcon::OverlayPip, L"Ctrl+Alt+O"));
    menu.push_back(UiMenuItem::Separator());
    menu.push_back(UiMenuItem::Submenu(I18n::Tr(I18n::S::OvMenuStyle),  MenuIcon::Style,  std::move(styleItems)));
    menu.push_back(UiMenuItem::Submenu(I18n::Tr(I18n::S::OvMenuLayout), MenuIcon::Layout, std::move(layoutItems)));
    if (overlay_.IsClickThrough()) {
        menu.push_back(UiMenuItem::Action(CMD_TRAY_UNLOCK_OVERLAY, I18n::Tr(I18n::S::TrayUnlockOvShort), MenuIcon::Unlock, L"Ctrl+Alt+U", true, false, false, true));
    } else if (overlay_.IsVisible()) {
        menu.push_back(UiMenuItem::Action(CMD_TRAY_LOCK_OVERLAY, I18n::Tr(I18n::S::TrayLockOvShort), MenuIcon::Lock, L"Ctrl+Alt+U"));
    }
    menu.push_back(UiMenuItem::Action(CMD_TRAY_SETTINGS, I18n::Tr(I18n::S::TraySettings), MenuIcon::Settings));
    menu.push_back(UiMenuItem::Separator());
    menu.push_back(UiMenuItem::Action(CMD_TRAY_EXIT, I18n::Tr(I18n::S::TrayExit), MenuIcon::Power, L"", true, false, true));

    UINT cmd = UiContextMenu::Show(hInst_, hwnd_, d2dFactory_.Get(), dwriteFactory_.Get(), theme_, menu, pt.x, pt.y);

    switch (cmd) {
    case CMD_TRAY_SHOW_MAIN:          RestoreFromTray(); break;
    case CMD_TRAY_TOGGLE_OVERLAY:     ToggleOverlayWithFreshData(); break;
    case CMD_TRAY_UNLOCK_OVERLAY:     overlay_.SetClickThrough(false); break;
    case CMD_TRAY_LOCK_OVERLAY:       overlay_.SetClickThrough(true); break;
    case CMD_TRAY_STYLE_DARK_GLASS:   settings_.overlayStyle = OverlayStyle::DarkTranslucent;  settings_.overlayUseCustomBg = false; ApplySettingsToAll(true); break;
    case CMD_TRAY_STYLE_ULTRA_CLEAR:  settings_.overlayStyle = OverlayStyle::UltraClearDark;   settings_.overlayUseCustomBg = false; ApplySettingsToAll(true); break;
    case CMD_TRAY_STYLE_FOLLOW_THEME: settings_.overlayStyle = OverlayStyle::FollowTheme;      settings_.overlayUseCustomBg = false; ApplySettingsToAll(true); break;
    case CMD_TRAY_STYLE_LIGHT_GLASS:  settings_.overlayStyle = OverlayStyle::LightTranslucent; settings_.overlayUseCustomBg = false; ApplySettingsToAll(true); break;
    case CMD_TRAY_LAYOUT_STANDARD:    settings_.overlayLayout = OverlayLayout::StandardCard;   ApplySettingsToAll(true); break;
    case CMD_TRAY_LAYOUT_COMPACT_BAR: settings_.overlayLayout = OverlayLayout::CompactBar;     ApplySettingsToAll(true); break;
    case CMD_TRAY_LAYOUT_MINI_CARD:   settings_.overlayLayout = OverlayLayout::MiniCard;       ApplySettingsToAll(true); break;
    case CMD_TRAY_SETTINGS:
        RestoreFromTray();
        OpenSettingsPage(-1, false);
        break;
    case CMD_TRAY_STOP_RECORD:
        StopRecordingFlow(false);
        RestoreFromTray();
        CloseSettingsPage();
        SwitchTab(MainTab::Recorder);
        break;
    case CMD_TRAY_EXIT:
        DestroyWindow(hwnd_);
        break;
    }
}

void MainWindow::OpenProcessInspectorForSelectedRow(InspectorTab tab) {
    if (activeTab_ == MainTab::Network) {
        if (selectedRow_ >= 0 && static_cast<size_t>(selectedRow_) < filteredConnIndices_.size()) {
            const uint32_t pid = connections_[filteredConnIndices_[selectedRow_]].pid;
            if (pid > 0) OpenProcessInspectorForPid(pid, tab);
        }
        return;
    }
    if (activeTab_ != MainTab::Processes || selectedRow_ < 0 || static_cast<size_t>(selectedRow_) >= flatRows_.size()) {
        return;
    }
    const auto& row = flatRows_[selectedRow_];
    const auto& groups = grouper_.GetFullGroups();
    if (row.groupIndex >= groups.size()) return;
    const auto& grp = groups[row.groupIndex];
    uint32_t pid = grp.representativePid;
    if ((!row.isGroupHeader || row.isFlatDetail) && row.memberIndex < grp.members.size()) {
        pid = grp.members[row.memberIndex].pid;
    }
    if (pid > 0) {
        OpenProcessInspectorForPid(pid, tab);
    }
}

void MainWindow::OpenProcessInspectorForPid(uint32_t pid, InspectorTab tab) {
    if (pid == 0) return;
    if (rawProcs_.empty()) {
        collector_.Collect(rawProcs_, sysSnap_);
        grouper_.UpdateFullTree(rawProcs_, collector_);
    }

    std::wstring dispName;
    std::wstring iconPath;
    std::vector<InspectorMemberOption> memberOpts;

    const auto& groups = grouper_.GetFullGroups();
    for (const auto& grp : groups) {
        bool foundInGrp = false;
        for (const auto& m : grp.members) {
            if (m.pid == pid) {
                foundInGrp = true;
                dispName = m.imageName;
                iconPath = !m.FullPath().empty() ? std::wstring(m.FullPath()) : grp.iconExePath;
                break;
            }
        }
        if (foundInGrp) {
            if (grp.members.size() > 1) {
                memberOpts.reserve(grp.members.size());
                for (const auto& m : grp.members) {
                    InspectorMemberOption opt{};
                    opt.pid       = m.pid;
                    opt.imageName = m.imageName;
                    opt.roleLabel = I18n::LocalizeRole(m.RoleLabel());
                    opt.exePath   = !m.FullPath().empty() ? std::wstring(m.FullPath()) : grp.iconExePath;
                    memberOpts.push_back(std::move(opt));
                }
            }
            break;
        }
    }

    if (dispName.empty()) {
        for (const auto& p : rawProcs_) {
            if (p.pid == pid) {
                dispName = p.imageName;
                if (const auto* meta = collector_.GetStaticMeta(p.pid, p.createTime)) {
                    iconPath = meta->fullPath;
                }
                break;
            }
        }
    }
    if (dispName.empty()) {
        dispName = L"PID " + std::to_wstring(pid);
    }

    if (!EnsureDirect2D()) return;
    inspectorDlg_.Show(hInst_, hwnd_, d2dFactory_.Get(), dwriteFactory_.Get(),
                       theme_, &collector_, pid, dispName, iconPath, memberOpts, rawProcs_, tab);
}

void MainWindow::LocateProcessByPid(uint32_t pid) {
    if (pid == 0) return;
    CloseSettingsPage();
    onlyWatchedFilter_ = false;
    if (!searchText_.empty()) {
        searchText_.clear();
        searchCaret_ = 0;
        searchSelAnchor_ = 0;
        searchScrollX_ = 0.0f;
    }
    SwitchTab(MainTab::Processes);
    if (rawProcs_.empty()) {
        RefreshTelemetry(true);
    }

    const auto& groups = grouper_.GetFullGroups();
    for (const auto& grp : groups) {
        for (const auto& m : grp.members) {
            if (m.pid == pid) {
                selectedGroupKey_ = grp.groupKey;
                if (!settings_.flatProcessView && grp.members.size() > 1) {
                    if (!grouper_.IsGroupExpanded(grp.groupKey)) {
                        grouper_.ToggleExpandGroup(grp.groupKey);
                    }
                    selectedMemberPid_ = pid;
                } else if (settings_.flatProcessView) {
                    selectedMemberPid_ = pid;
                } else {
                    selectedMemberPid_ = 0;
                }
                RebuildRowsOnly();
                EnsureSelectedRowVisible();
                if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
                return;
            }
        }
    }
}

void MainWindow::ShowNetworkContextMenu(int screenX, int screenY, int connIdx) {
    if (connIdx < 0 || static_cast<size_t>(connIdx) >= filteredConnIndices_.size()) return;
    const NetworkConnectionItem item = connections_[filteredConnIndices_[connIdx]];
    const bool hasPath = IsSafeExistingFilePath(item.iconPath);

    std::vector<UiMenuItem> menu = {
        UiMenuItem::Action(CMD_NET_LOCATE_PROC,  I18n::Tr(I18n::S::NetBtnLocateProc),   MenuIcon::Expand,     L"", item.pid > 0),
        UiMenuItem::Action(CMD_NET_INSPECT_PROC, I18n::Tr(I18n::S::MenuInspectModules), MenuIcon::Layout,     L"", item.pid > 4),
        UiMenuItem::Separator(),
        UiMenuItem::Action(CMD_NET_COPY_LOCAL,   I18n::Tr(I18n::S::NetMenuCopyLocal),   MenuIcon::Copy),
        UiMenuItem::Action(CMD_NET_COPY_REMOTE,  I18n::Tr(I18n::S::NetMenuCopyRemote),  MenuIcon::Copy,       L"", item.remoteEndpoint != L"*:*"),
        UiMenuItem::Action(CMD_NET_COPY_ROW,     I18n::Tr(I18n::S::MenuCopyAllInfo),    MenuIcon::Copy),
        UiMenuItem::Action(CMD_NET_OPEN_LOC,     I18n::Tr(I18n::S::MenuOpenFileLoc),    MenuIcon::Folder,     L"", hasPath),
        UiMenuItem::Separator(),
        UiMenuItem::Action(CMD_NET_KILL_PROC,    I18n::Tr(I18n::S::MenuEndProcess),     MenuIcon::KillCircle, L"", item.pid > 4, false, true),
        UiMenuItem::Action(CMD_NET_REFRESH,      I18n::Tr(I18n::S::SvcMenuRefresh),     MenuIcon::Restart,    L"F5")
    };

    const UINT cmd = UiContextMenu::Show(hInst_, hwnd_, d2dFactory_.Get(), dwriteFactory_.Get(), theme_, menu, screenX, screenY);
    switch (cmd) {
    case CMD_NET_LOCATE_PROC:
        LocateProcessByPid(item.pid);
        break;
    case CMD_NET_INSPECT_PROC:
        OpenProcessInspectorForPid(item.pid, InspectorTab::Modules);
        break;
    case CMD_NET_COPY_LOCAL:
        CopyTextToClipboard(hwnd_, item.localEndpoint.c_str());
        break;
    case CMD_NET_COPY_REMOTE:
        CopyTextToClipboard(hwnd_, item.remoteEndpoint.c_str());
        break;
    case CMD_NET_COPY_ROW: {
        const wchar_t* pStr = (item.protocol == NetProtocol::Tcp4) ? L"TCP" :
                              (item.protocol == NetProtocol::Tcp6) ? L"TCPv6" :
                              (item.protocol == NetProtocol::Udp4) ? L"UDP" : L"UDPv6";
        std::wstring line = item.processName + L" (PID " + std::to_wstring(item.pid) + L")  " +
                            pStr + L"  " + item.localEndpoint + L" -> " + item.remoteEndpoint;
        CopyTextToClipboard(hwnd_, line.c_str());
        break;
    }
    case CMD_NET_OPEN_LOC:
        OpenFileLocationPath(item.iconPath);
        break;
    case CMD_NET_KILL_PROC:
        TerminateTargetsWithConfirm(false, item.processName, { { item.pid, item.processName } });
        RefreshNetworkData();
        if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
        break;
    case CMD_NET_REFRESH:
        RefreshNetworkData();
        if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
        break;
    }
}

void MainWindow::ShowTableColumnHeaderMenu(int screenX, int screenY) {
    std::vector<UiMenuItem> menu;
    if (activeTab_ == MainTab::Processes) {
        menu.push_back(UiMenuItem::Action(CMD_COL_THREADS, I18n::Tr(I18n::S::ExtraThreads), MenuIcon::None, L"", true, settings_.extraColumn == ExtraColumnMode::Threads));
        menu.push_back(UiMenuItem::Action(CMD_COL_HANDLES, I18n::Tr(I18n::S::ExtraHandles), MenuIcon::None, L"", true, settings_.extraColumn == ExtraColumnMode::Handles));
        menu.push_back(UiMenuItem::Action(CMD_COL_COMMIT,  I18n::Tr(I18n::S::ExtraCommit),  MenuIcon::None, L"", true, settings_.extraColumn == ExtraColumnMode::Commit));
        menu.push_back(UiMenuItem::Separator());
    }
    menu.push_back(UiMenuItem::Action(CMD_COL_RESET_WIDTHS, I18n::Tr(I18n::S::MenuResetColWidths), MenuIcon::Restart));

    const UINT cmd = UiContextMenu::Show(hInst_, hwnd_, d2dFactory_.Get(), dwriteFactory_.Get(), theme_, menu, screenX, screenY);
    if (cmd == CMD_COL_THREADS) {
        settings_.extraColumn = ExtraColumnMode::Threads;
        ApplySettingsToAll(true);
    } else if (cmd == CMD_COL_HANDLES) {
        settings_.extraColumn = ExtraColumnMode::Handles;
        ApplySettingsToAll(true);
    } else if (cmd == CMD_COL_COMMIT) {
        settings_.extraColumn = ExtraColumnMode::Commit;
        ApplySettingsToAll(true);
    } else if (cmd == CMD_COL_RESET_WIDTHS) {
        ResetActiveTableColumnWidths();
    }
}

