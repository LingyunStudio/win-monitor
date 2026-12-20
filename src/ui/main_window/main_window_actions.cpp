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
    // Snapshot values BEFORE TrackPopupMenu (modal loop lets WM_TIMER rebuild flatRows_/fullGroups_!)
    const std::wstring groupKey = grp.groupKey;
    const std::wstring groupDisplayName = grp.displayName;
    const bool isGroupHdr = row.isGroupHeader;
    const bool isWatched  = row.isWatched;
    const uint32_t totalProcCount = grp.totalProcessCount;
    const uint32_t targetPid = ((!isGroupHdr || row.isFlatDetail) && row.memberIndex < grp.members.size())
        ? grp.members[row.memberIndex].pid : grp.representativePid;
    std::wstring targetExePath = grp.iconExePath;
    if ((!isGroupHdr || row.isFlatDetail) && row.memberIndex < grp.members.size() &&
        !grp.members[row.memberIndex].FullPath().empty()) {
        targetExePath.assign(grp.members[row.memberIndex].FullPath());
    }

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

    HMENU hMenu = CreatePopupMenu();
    if (!hMenu) return;

    AppendMenuW(hMenu, MF_STRING, CMD_TOGGLE_WATCH,
                I18n::Tr(isWatched ? I18n::S::MenuUnpin : I18n::S::MenuPinGroup));
    AppendMenuW(hMenu, MF_STRING, CMD_OPEN_OVERLAY,
                I18n::Tr(overlay_.IsVisible() ? I18n::S::MenuHideOv : I18n::S::MenuPinOpenOv));
    if (grouper_.GetWatchedCount() > 0) {
        AppendMenuW(hMenu, MF_STRING, CMD_CLEAR_WATCH, I18n::Tr(I18n::S::MenuClearPins));
    }
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    const bool isRecTarget = recorder_.HasTarget(groupKey);
    AppendMenuW(hMenu, MF_STRING | (recorder_.IsActive() ? MF_GRAYED : 0), CMD_TOGGLE_RECORD_TARGET,
                I18n::Tr(isRecTarget ? I18n::S::RecMenuRemoveTarget : I18n::S::RecMenuAddTarget));
    AppendMenuW(hMenu, MF_STRING | (recorder_.IsActive() ? MF_GRAYED : 0), CMD_QUICK_RECORD_APP,
                I18n::Tr(I18n::S::RecMenuQuickRecord));
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);

    if (!settings_.flatProcessView && totalProcCount > 1) {
        AppendMenuW(hMenu, MF_STRING, CMD_TOGGLE_EXPAND,
                    I18n::Tr(grouper_.IsGroupExpanded(groupKey) ? I18n::S::MenuCollapseGrp : I18n::S::MenuExpandGrp));
    }

    // Task Manager Priority Submenu
    DWORD curPrio = NtTelemetryCollector::GetProcessPriorityClassSafe(targetPid);
    HMENU hPrio = CreatePopupMenu();
    AppendMenuW(hPrio, MF_STRING | (curPrio == REALTIME_PRIORITY_CLASS ? MF_CHECKED : 0), CMD_PRIO_REALTIME, I18n::Tr(I18n::S::MenuPrioRealtime));
    AppendMenuW(hPrio, MF_STRING | (curPrio == HIGH_PRIORITY_CLASS ? MF_CHECKED : 0), CMD_PRIO_HIGH, I18n::Tr(I18n::S::MenuPrioHigh));
    AppendMenuW(hPrio, MF_STRING | (curPrio == ABOVE_NORMAL_PRIORITY_CLASS ? MF_CHECKED : 0), CMD_PRIO_ABOVE, I18n::Tr(I18n::S::MenuPrioAbove));
    AppendMenuW(hPrio, MF_STRING | (curPrio == NORMAL_PRIORITY_CLASS ? MF_CHECKED : 0), CMD_PRIO_NORMAL, I18n::Tr(I18n::S::MenuPrioNormal));
    AppendMenuW(hPrio, MF_STRING | (curPrio == BELOW_NORMAL_PRIORITY_CLASS ? MF_CHECKED : 0), CMD_PRIO_BELOW, I18n::Tr(I18n::S::MenuPrioBelow));
    AppendMenuW(hPrio, MF_STRING | (curPrio == IDLE_PRIORITY_CLASS ? MF_CHECKED : 0), CMD_PRIO_IDLE, I18n::Tr(I18n::S::MenuPrioIdle));
    AppendMenuW(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hPrio), I18n::Tr(I18n::S::MenuSetPrio));

    // Task Manager Efficiency Mode (EcoQoS) & Suspend/Resume
    bool isEcoNow  = ecoPids_.contains(targetPid) || NtTelemetryCollector::GetProcessEcoModeSafe(targetPid);
    bool isSuspNow = suspendedPids_.contains(targetPid);
    HMENU hPower = CreatePopupMenu();
    AppendMenuW(hPower, MF_STRING | (isEcoNow ? MF_CHECKED : 0), CMD_ECO_ENABLE, I18n::Tr(I18n::S::MenuEcoOn));
    AppendMenuW(hPower, MF_STRING | (!isEcoNow ? MF_CHECKED : 0), CMD_ECO_DISABLE, I18n::Tr(I18n::S::MenuEcoOff));
    AppendMenuW(hPower, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hPower, MF_STRING | (isSuspNow ? MF_CHECKED : 0), CMD_SUSPEND_PROC, I18n::Tr(I18n::S::MenuSuspend));
    AppendMenuW(hPower, MF_STRING | (!isSuspNow ? MF_CHECKED : 0), CMD_RESUME_PROC, I18n::Tr(I18n::S::MenuResume));
    AppendMenuW(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hPower), I18n::Tr(I18n::S::MenuProcCtrl));

    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, CMD_OPEN_LOCATION, I18n::Tr(I18n::S::BtnOpenLoc));
    AppendMenuW(hMenu, MF_STRING, CMD_FILE_PROPERTIES, I18n::Tr(I18n::S::MenuFileProp));
    AppendMenuW(hMenu, MF_STRING, CMD_COPY_INFO, I18n::Tr(I18n::S::MenuCopyInfo));
    AppendMenuW(hMenu, MF_STRING, CMD_RUN_NEW_TASK, I18n::Tr(I18n::S::MenuRunTaskDots));
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    if (isExplorerTarget) {
        AppendMenuW(hMenu, MF_STRING, CMD_RESTART_PROC, I18n::Tr(I18n::S::MenuRestartProc));
    } else if (!restartableServices.empty()) {
        if (restartableServices.size() == 1) {
            wchar_t restartLabel[128];
            std::swprintf(restartLabel, 128, I18n::Tr(I18n::S::MenuRestartSvcFmt), restartableServices[0].c_str());
            AppendMenuW(hMenu, MF_STRING, CMD_RESTART_PROC, restartLabel);
        } else {
            AppendMenuW(hMenu, MF_STRING, CMD_RESTART_PROC, I18n::Tr(I18n::S::MenuRestartProc));
        }
    }
    if (!isGroupHdr || totalProcCount <= 1) {
        AppendMenuW(hMenu, MF_STRING, CMD_KILL_SINGLE, I18n::Tr(I18n::S::MenuKillSingle));
    }
    if (totalProcCount > 1) {
        wchar_t killTreeLabel[96];
        std::swprintf(killTreeLabel, 96, I18n::Tr(I18n::S::MenuKillTreeFmt), totalProcCount);
        AppendMenuW(hMenu, MF_STRING, CMD_KILL_GROUP_TREE, killTreeLabel);
    }

    UINT cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON, screenX, screenY, 0, hwnd_, nullptr);
    DestroyMenu(hMenu);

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
    case CMD_COPY_INFO:     CopySelectedRowInfo(); break;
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

    HMENU hMenu = CreatePopupMenu();
    if (!hMenu) return;
    AppendMenuW(hMenu, MF_STRING | (running ? MF_GRAYED : 0), CMD_SVC_START, I18n::Tr(I18n::S::SvcMenuStart));
    AppendMenuW(hMenu, MF_STRING | (!running ? MF_GRAYED : 0), CMD_SVC_STOP, I18n::Tr(I18n::S::SvcMenuStop));
    AppendMenuW(hMenu, MF_STRING | (!running ? MF_GRAYED : 0), CMD_SVC_RESTART, I18n::Tr(I18n::S::SvcMenuRestart));
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, CMD_SVC_COPY, I18n::Tr(I18n::S::SvcMenuCopy));
    AppendMenuW(hMenu, MF_STRING, CMD_SVC_REFRESH, I18n::Tr(I18n::S::SvcMenuRefresh));

    UINT cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON, screenX, screenY, 0, hwnd_, nullptr);
    DestroyMenu(hMenu);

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

    HMENU hMenu = CreatePopupMenu();
    if (!hMenu) return;
    AppendMenuW(hMenu, MF_STRING, CMD_ST_TOGGLE, I18n::Tr(appCopy.isEnabled ? I18n::S::StMenuDisable : I18n::S::StMenuEnable));
    AppendMenuW(hMenu, MF_STRING | (appCopy.exePath.empty() ? MF_GRAYED : 0), CMD_ST_OPEN_LOC, I18n::Tr(I18n::S::BtnOpenLoc));
    AppendMenuW(hMenu, MF_STRING, CMD_ST_COPY, I18n::Tr(I18n::S::StMenuCopy));
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, CMD_ST_REFRESH, I18n::Tr(I18n::S::StMenuRefresh));

    UINT cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON, screenX, screenY, 0, hwnd_, nullptr);
    DestroyMenu(hMenu);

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
    POINT pt{};
    GetCursorPos(&pt);
    HMENU hMenu = CreatePopupMenu();
    if (!hMenu) return;

    AppendMenuW(hMenu, MF_STRING, CMD_TRAY_SHOW_MAIN, I18n::Tr(I18n::S::TrayShowMain));
    if (recorder_.IsActive()) {
        std::wstring elStr = ResourceRecorder::FormatElapsedShort(recorder_.GetActiveElapsedSec(GetTickCount64()));
        wchar_t stopBuf[128]{};
        std::swprintf(stopBuf, 128, I18n::Tr(I18n::S::RecTrayStopFmt), elStr.c_str());
        AppendMenuW(hMenu, MF_STRING, CMD_TRAY_STOP_RECORD, stopBuf);
    }
    AppendMenuW(hMenu, MF_STRING, CMD_TRAY_TOGGLE_OVERLAY,
                I18n::Tr(overlay_.IsVisible() ? I18n::S::TrayHideOv : I18n::S::TrayShowOv));

    HMENU hStyle = CreatePopupMenu();
    AppendMenuW(hStyle, MF_STRING | (settings_.overlayStyle == OverlayStyle::DarkTranslucent ? MF_CHECKED : 0),
                CMD_TRAY_STYLE_DARK_GLASS, I18n::Tr(I18n::S::StyleDarkGlass));
    AppendMenuW(hStyle, MF_STRING | (settings_.overlayStyle == OverlayStyle::UltraClearDark ? MF_CHECKED : 0),
                CMD_TRAY_STYLE_ULTRA_CLEAR, I18n::Tr(I18n::S::StyleUltraClear));
    AppendMenuW(hStyle, MF_STRING | (settings_.overlayStyle == OverlayStyle::FollowTheme ? MF_CHECKED : 0),
                CMD_TRAY_STYLE_FOLLOW_THEME, I18n::Tr(I18n::S::StyleFollowTheme));
    AppendMenuW(hStyle, MF_STRING | (settings_.overlayStyle == OverlayStyle::LightTranslucent ? MF_CHECKED : 0),
                CMD_TRAY_STYLE_LIGHT_GLASS, I18n::Tr(I18n::S::StyleLightGlass));
    AppendMenuW(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hStyle), I18n::Tr(I18n::S::OvMenuStyle));

    HMENU hLayout = CreatePopupMenu();
    AppendMenuW(hLayout, MF_STRING | (settings_.overlayLayout == OverlayLayout::StandardCard ? MF_CHECKED : 0),
                CMD_TRAY_LAYOUT_STANDARD, I18n::Tr(I18n::S::LayoutStandard));
    AppendMenuW(hLayout, MF_STRING | (settings_.overlayLayout == OverlayLayout::CompactBar ? MF_CHECKED : 0),
                CMD_TRAY_LAYOUT_COMPACT_BAR, I18n::Tr(I18n::S::LayoutCompactBar));
    AppendMenuW(hLayout, MF_STRING | (settings_.overlayLayout == OverlayLayout::MiniCard ? MF_CHECKED : 0),
                CMD_TRAY_LAYOUT_MINI_CARD, I18n::Tr(I18n::S::LayoutMiniCard));
    AppendMenuW(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hLayout), I18n::Tr(I18n::S::OvMenuLayout));

    if (overlay_.IsClickThrough()) {
        AppendMenuW(hMenu, MF_STRING, CMD_TRAY_UNLOCK_OVERLAY, I18n::Tr(I18n::S::TrayUnlockOv));
    } else if (overlay_.IsVisible()) {
        AppendMenuW(hMenu, MF_STRING, CMD_TRAY_LOCK_OVERLAY, I18n::Tr(I18n::S::TrayLockOv));
    }
    AppendMenuW(hMenu, MF_STRING, CMD_TRAY_SETTINGS, I18n::Tr(I18n::S::TraySettings));
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, CMD_TRAY_EXIT, I18n::Tr(I18n::S::TrayExit));

    SetForegroundWindow(hwnd_);
    UINT cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd_, nullptr);
    PostMessageW(hwnd_, WM_NULL, 0, 0);
    DestroyMenu(hMenu);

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

