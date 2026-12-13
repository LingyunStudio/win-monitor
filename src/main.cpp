#include "ui/main_window/main_window.h"
#include "core/updater.h"
#include <objbase.h>
#include <shellapi.h>

namespace {

bool WriteUtf8File(const std::wstring& path, std::string_view content) noexcept {
    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    bool ok = content.empty() ||
              (WriteFile(hFile, content.data(), static_cast<DWORD>(content.size()), &written, nullptr) &&
               written == content.size());
    CloseHandle(hFile);
    return ok;
}

int RunVerificationReport(const std::wstring& outPath) {
    NtTelemetryCollector collector;
    ProcessGroupingEngine grouper;
    std::vector<RawProcessSample> raw;
    SystemSnapshot sys{};

    collector.Collect(raw, sys);
    Sleep(350);
    collector.Collect(raw, sys);
    grouper.UpdateFullTree(raw, collector);

    std::string out;
    out.reserve(8192);

    auto toUtf8 = [](std::wstring_view w) -> std::string {
        if (w.empty()) return {};
        int len = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
        std::string s(len, '\0');
        WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), len, nullptr, nullptr);
        return s;
    };

    char line[512];
    std::snprintf(line, sizeof(line),
                  "=== System Snapshot ===\nCPU: %.2f%% (Cores: %u, Kernel: %.2f%%)\n"
                  "Memory: %.2f%% (%llu / %llu MB)\n"
                  "Disks: %zu physical drives (Total R: %.1f KB/s, W: %.1f KB/s)\n"
                  "GPU: %s (Available=%d, Usage=%.2f%%, VRAM=%llu / %llu MB)\n"
                  "Processes: %u | Groups: %zu\n\n",
                  sys.totalCpuPercent, sys.logicalCoreCount, sys.kernelCpuPercent,
                  sys.memUsagePercent,
                  static_cast<unsigned long long>(sys.memUsedBytes / (1024 * 1024)),
                  static_cast<unsigned long long>(sys.memTotalBytes / (1024 * 1024)),
                  sys.disks.size(),
                  sys.diskReadBytesPerSec / 1024.0, sys.diskWriteBytesPerSec / 1024.0,
                  toUtf8(sys.gpuName).c_str(), sys.gpuAvailable ? 1 : 0, sys.gpuUsagePercent,
                  static_cast<unsigned long long>(sys.gpuVramUsedBytes / (1024 * 1024)),
                  static_cast<unsigned long long>(sys.gpuVramTotalBytes / (1024 * 1024)),
                  sys.totalProcesses, grouper.GetFullGroups().size());
    out += line;
    for (const auto& d : sys.disks) {
        std::snprintf(line, sizeof(line), "  - PhysicalDrive%u (%s) [%s]: R=%.1f KB/s W=%.1f KB/s Active=%.1f%%\n",
                      d.driveIndex, toUtf8(d.driveLetters).c_str(), toUtf8(d.modelName).c_str(),
                      d.readBytesPerSec / 1024.0, d.writeBytesPerSec / 1024.0, d.activePercent);
        out += line;
    }
    if (!sys.disks.empty()) out += "\n";

    // Count layer origins & verify blacklist isolation
    size_t layerCounts[5]{};
    size_t svchostGroups = 0;
    size_t multiProcGroups = 0;

    for (const auto& g : grouper.GetFullGroups()) {
        uint8_t idx = static_cast<uint8_t>(g.origin);
        if (idx <= 4) layerCounts[idx]++;
        if (g.totalProcessCount > 1) multiProcGroups++;
        if (ContainsIgnoreCase(g.displayName, L"svchost.exe")) svchostGroups++;
    }

    std::snprintf(line, sizeof(line),
                  "=== 4-Layer Grouping Summary ===\n"
                  "Layer 1 (Package/AUMID): %zu groups\n"
                  "Layer 2 (Process Tree):  %zu groups\n"
                  "Layer 3 (Host Isolated): %zu groups (svchost isolated groups: %zu)\n"
                  "Layer 4 (Same Exe Path): %zu groups\n"
                  "Multi-process groups:    %zu\n\n",
                  layerCounts[1], layerCounts[2], layerCounts[3], svchostGroups, layerCounts[4], multiProcGroups);
    out += line;

    // Print top 12 groups by Memory with role samples
    std::vector<FlatTableRow> rows;
    grouper.BuildPresentationRows(L"", false, SortColumn::Memory, true, rows);
    out += "=== Top 12 Groups by Private Working Set ===\n";
    for (size_t i = 0; i < std::min<size_t>(12, rows.size()); ++i) {
        const auto& g = grouper.GetFullGroups()[rows[i].groupIndex];
        std::snprintf(line, sizeof(line), "[L%u] %s | Procs: %u | CPU: %.1f%% | PrivWS: %.2f MB\n",
                      static_cast<unsigned>(g.origin),
                      toUtf8(g.displayName).c_str(),
                      g.totalProcessCount,
                      g.totalCpuPercent,
                      static_cast<double>(g.totalPrivateWorkingSet) / (1024.0 * 1024.0));
        out += line;
        for (size_t m = 0; m < std::min<size_t>(4, g.members.size()); ++m) {
            const auto& mem = g.members[m];
            std::wstring_view role = mem.RoleLabel();
            if (!role.empty() || g.members.size() > 1) {
                std::snprintf(line, sizeof(line), "    - [d=%u] %s (PID %u) Role=[%s] PrivWS=%.2f MB\n",
                              mem.treeDepth,
                              toUtf8(mem.imageName).c_str(),
                              mem.pid,
                              toUtf8(role).c_str(),
                              static_cast<double>(mem.privateWorkingSet) / (1024.0 * 1024.0));
                out += line;
            }
        }
    }

    // Verify Rule 2.2: Filter semantics ("显示 X / 共 Y 项" & full-group real total preservation)
    std::vector<FlatTableRow> filteredRows;
    grouper.BuildPresentationRows(L"GPU, svchost", false, SortColumn::Memory, true, filteredRows);
    out += "\n=== Filter Rule Verification (Query: 'GPU, svchost') ===\n";
    for (size_t i = 0; i < std::min<size_t>(8, filteredRows.size()); ++i) {
        const auto& r = filteredRows[i];
        if (!r.isGroupHeader) continue;
        const auto& g = grouper.GetFullGroups()[r.groupIndex];
        std::snprintf(line, sizeof(line), "%s -> [显示 %u / 共 %u 项] | FullGroupTotal PrivWS: %.2f MB\n",
                      toUtf8(g.displayName).c_str(),
                      r.visibleMatchCount,
                      r.totalMemberCount,
                      static_cast<double>(g.totalPrivateWorkingSet) / (1024.0 * 1024.0));
        out += line;
    }

    return WriteUtf8File(outPath, out) ? 0 : 2;
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    AppUpdater::CleanupPreviousUpdateArtifact();

    const wchar_t* rawCmd = GetCommandLineW();
    const bool isPostUpdate = (rawCmd && std::wcsstr(rawCmd, L"--updated") != nullptr);
    // Launched by the "Start with Windows" Run entry: stay in the tray, never pop up the main window
    const bool isAutostart  = (rawCmd && std::wcsstr(rawCmd, L"--autostart") != nullptr);
    if (rawCmd && (std::wcsstr(rawCmd, L"--verify") != nullptr ||
                   std::wcsstr(rawCmd, L"--preview") != nullptr ||
                   std::wcsstr(rawCmd, L"--check-update") != nullptr)) {
        int argc = 0;
        LPWSTR* argv = CommandLineToArgvW(rawCmd, &argc);
        if (argv) {
            if (argc >= 3 && std::wstring_view(argv[1]) == L"--verify") {
                std::wstring reportPath = argv[2];
                LocalFree(argv);
                return RunVerificationReport(reportPath);
            }
            if (argc >= 3 && std::wstring_view(argv[1]) == L"--preview") {
                std::wstring outDir = argv[2];
                LocalFree(argv);
                MainWindow previewApp;
                return previewApp.GeneratePreviewBitmaps(outDir) ? 0 : 1;
            }
            if (argc >= 3 && std::wstring_view(argv[1]) == L"--check-update") {
                std::wstring outPath = argv[2];
                LocalFree(argv);
                UpdateStatus st = AppUpdater::CheckForUpdatesSync();
                auto w2u8 = [](std::wstring_view w) {
                    if (w.empty()) return std::string{};
                    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
                    std::string s(static_cast<size_t>(n), '\0');
                    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
                    return s;
                };
                char buf[1024];
                int len = std::snprintf(
                    buf, sizeof(buf),
                    "phase=%d error=%d used_system_proxy=%s current=%s latest=%s url=%s size=%llu\n",
                    static_cast<int>(st.phase), static_cast<int>(st.error),
                    st.usedSystemProxy ? "true" : "false",
                    w2u8(st.currentVersion).c_str(), w2u8(st.latestTag).c_str(),
                    w2u8(st.downloadUrl).c_str(), static_cast<unsigned long long>(st.assetSizeBytes));
                if (len > 0) {
                    std::string report(buf, static_cast<size_t>(std::min<int>(len, static_cast<int>(sizeof(buf) - 1))));
                    if (!st.releaseNotes.empty()) {
                        report += "--- release notes ---\n";
                        report += w2u8(st.releaseNotes);
                        report += "\n";
                    }
                    WriteUtf8File(outPath, report);
                }
                return (st.phase == UpdatePhase::Failed) ? 1 : 0;
            }
            LocalFree(argv);
        }
    }

    HANDLE hMutex = nullptr;
    const int mutexAttempts = isPostUpdate ? 25 : 1;
    for (int attempt = 0; attempt < mutexAttempts; ++attempt) {
        hMutex = CreateMutexW(nullptr, TRUE, L"Local\\WinMonitor_SingleInstance_Mutex_v1");
        if (!hMutex || GetLastError() != ERROR_ALREADY_EXISTS) {
            break;
        }
        CloseHandle(hMutex);
        hMutex = nullptr;
        if (attempt + 1 < mutexAttempts) {
            Sleep(100);
        } else {
            HWND existing = FindWindowW(L"WinMonitor_MainWnd", nullptr);
            if (existing && isAutostart) {
                return 0; // Already running: an autostart launch must not pop the window up
            }
            if (existing) {
                DWORD pid = 0;
                GetWindowThreadProcessId(existing, &pid);
                if (pid != 0) AllowSetForegroundWindow(pid);
                UINT restoreMsg = RegisterWindowMessageW(L"WinMonitor_RestoreMain");
                if (restoreMsg != 0) {
                    PostMessageW(existing, restoreMsg, 0, 0);
                } else {
                    if (IsIconic(existing)) ShowWindow(existing, SW_RESTORE);
                    ShowWindow(existing, SW_SHOW);
                    SetForegroundWindow(existing);
                }
            }
            return 0;
        }
    }

    int exitCode = 0;
    {
        MainWindow app;
        if (app.Create(hInstance, nCmdShow, isAutostart)) {
            exitCode = app.RunMessageLoop();
        }
    }

    if (hMutex) {
        CloseHandle(hMutex);
    }
    return exitCode;
}
