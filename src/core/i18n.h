#pragma once

#include "core/common.h"

namespace I18n {

// Resolved active language index: 0=zh-CN, 1=zh-TW, 2=en-US, 3=ja-JP
inline uint8_t& ActiveLangIndex() noexcept {
    static uint8_t idx = 0;
    return idx;
}

inline uint8_t ResolveLanguageIndex(AppLanguage pref) noexcept {
    if (pref == AppLanguage::ZhCN) return 0;
    if (pref == AppLanguage::ZhTW) return 1;
    if (pref == AppLanguage::EnUS) return 2;
    if (pref == AppLanguage::JaJP) return 3;

    LANGID lid = GetUserDefaultUILanguage();
    WORD primary = PRIMARYLANGID(lid);
    WORD sub     = SUBLANGID(lid);
    if (primary == LANG_CHINESE) {
        if (sub == SUBLANG_CHINESE_TRADITIONAL ||
            sub == SUBLANG_CHINESE_HONGKONG ||
            sub == SUBLANG_CHINESE_MACAU) {
            return 1;
        }
        return 0;
    }
    if (primary == LANG_JAPANESE) return 3;
    return 2; // Default English for other locales
}

inline void SetLanguage(AppLanguage pref) noexcept {
    ActiveLangIndex() = ResolveLanguageIndex(pref);
}

inline const wchar_t* GetLocaleName() noexcept {
    static constexpr const wchar_t* kLocales[4] = { L"zh-CN", L"zh-TW", L"en-US", L"ja-JP" };
    return kLocales[ActiveLangIndex() % 4];
}

inline bool IsCjk() noexcept {
    return ActiveLangIndex() != 2;
}

enum class S : uint16_t {
    // Top Navigation Tabs
    TabProcesses = 0,
    TabPerformance,
    TabServices,
    TabStartup,
    TabRecorder,

    // Search Placeholders
    SearchProcesses,
    SearchServices,
    SearchStartup,
    SearchRecorder,

    // Top Toolbar Buttons
    BtnOverlay,
    BtnUnlockOverlay,
    BtnPinnedOnly,
    BtnPinnedOnlyFmt,
    BtnPaused,

    // Metric Titles (5)
    MetricCpu,
    MetricMem,
    MetricDisk,
    MetricNet,
    MetricGpu,

    // Top KPI Subtitles & Values
    CpuSubFmt,         // "%u 核 · 内核 %.1f%%"
    DiskSubMultiFmt,   // "%zu 块硬盘 · 读 %s · 写 %s"
    DiskSubSingleFmt,  // "%s · 读 %s · 写 %s"
    DiskSubPlainFmt,   // "读 %s · 写 %s"
    NetSubFmt,         // "下行 %s · 上行 %s"
    GpuUnavailable,    // "不可用"
    GpuVramSubFmt,     // "显存 %.1f / %.1f GB"
    GpuNoHardware,     // "未检测到硬件显卡"

    // Process Table Columns & Pills
    ColPin,
    ColGroupRole,
    ColProcRole,
    ColPrivWs,
    ColDiskIo,
    ColThreads,
    ColHandles,
    ColCommit,
    PillGroupView,
    PillFlatView,
    PillExpandAll,
    PillCollapseAll,
    BadgeFilterFmt,    // "显示 %u / 共 %u 项"
    EmptyPinnedHint,
    EmptySearchHint,

    // Performance View Panels
    PerfCpuTitle,
    PerfCpuFootFmt,    // "%s  ·  句柄 %u  ·  运行 %llu:%02llu:%02llu"
    PerfMemTitle,
    PerfMemFootFmt,    // "已提交 %s / %s  ·  缓存 %s  ·  分页/非分页 %s / %s"
    PerfDiskTitle,
    PerfDiskDriveFmt,  // "硬盘 %u (%s)"
    PerfDiskDriveNoLFmt, // "硬盘 %u"
    PerfDiskRateFmt,   // "读 %s · 写 %s"
    PerfDiskFootMultiFmt, // "● 总读取 %s    ● 总写入 %s    ·  共 %zu 块物理硬盘"
    PerfDiskFootPlainFmt, // "● 读取速率 %s    ● 写入速率 %s"
    PerfNetTitle,
    PerfNetFootFmt,    // "↓ 实时下行 %s    ↑ 实时上行 %s"
    PerfGpuTitle,
    PerfGpuFootVramFmt,// "%s  ·  显存 %.2f / %.1f GB"
    PerfGpuNoWddm,

    // Services & Startup Views
    SvcColName,
    SvcColDesc,
    SvcColStatus,
    SvcRunning,
    SvcStopped,
    StColName,
    StColCmd,
    StColScope,
    StColStatus,
    StScopeMachine,
    StScopeUser,
    StEnabled,
    StDisabled,

    // Footer Status Bar & Actions
    StatusPathPrefix,
    StatusSettingsSaved,
    StatusSvcFmt,      // "服务 %zu 项  ·  筛选 %zu 项"
    StatusStFmt,       // "启动项 %zu 项  ·  点击右侧状态可启用或禁用"
    StatusProcFmt,     // "%u 进程  ·  %zu 分组  ·  已钉选 %zu 项"
    StatusSelfMemFmt,  // "自身内存 %.1f MB"
    BtnKillTask,
    BtnOpenLoc,
    BtnRunTask,

    // Settings Categories & Rail
    SetCatOverlay,
    SetCatDisplay,
    SetCatGeneral,
    SetResetDefaults,
    SetBackMain,

    // Settings Category 0: Overlay
    SetLivePreview,
    SetGrpOvAppear,
    SetOvStyle,
    StyleDarkGlass,
    StyleUltraClear,
    StyleFollowTheme,
    StyleLightGlass,
    SetOvLayout,
    LayoutStandard,
    LayoutCompactBar,
    LayoutMiniCard,
    SetOvOpacity,
    SetOvWidth,
    SetOvWidthSub,
    SetOvAutoHide,
    SetOvHideFullscreen,
    SetOvHideFullscreenSub,
    SetOvClickThrough,
    SetOvClickThroughSub,
    SetGrpOvContent,
    SetOvDiskRw,
    SetOvPinnedProcs,

    // Settings Category 1: Display & Format
    SetGrpDashboard,
    SetDashPick4,
    SetDashPicked4,
    SetDashPickMoreFmt, // "已选 %d / 4 · 请再选 %d 项"
    SetGrpFormat,
    SetNetUnit,
    NetUnitAuto,
    NetUnitFixedKB,
    SetOvMemMode,
    MemModePercent,
    MemModeUsedGB,
    MemModeBoth,
    SetShowDecimals,
    SetShowDecimalsSub,
    SetGrpTable,
    SetListMode,
    ListModeGroup,
    ListModeFlat,
    SetExtraCol,
    ExtraThreads,
    ExtraHandles,
    ExtraCommit,

    // Settings Category 2: General
    SetGrpAppearLang,
    SetLanguage,
    LangAuto,
    SetTheme,
    ThemeLight,
    ThemeDark,
    SetRefreshRate,
    RatePause,
    SetGrpWindowTray,
    SetCloseAction,
    CloseToTray,
    CloseExit,
    SetAlwaysOnTop,
    SetGrpTools,
    SetRunTaskLabel,
    SetRunTaskSub,
    SetRunTaskBtn,
    SetPinnedAppsLabel,
    SetPinnedAppsSub,
    SetPinnedAppsBtn,

    // Overlay Window Labels & Context Menu
    OvMemShort,
    OvDiskShort,
    OvDown,
    OvUp,
    OvDiskRead,
    OvDiskWrite,
    OvReadShort,
    OvWriteShort,
    OvGpuVramFmt,      // "GPU · 显存 %.1f/%.1fG"
    OvPinnedHdrFmt,    // "钉选监控 (%zu)"
    OvPinnedSumFmt,    // "钉选合计 (%u)"
    OvExitedTag,       // " (已退出)"
    OvClickThroughMini,
    OvClickThroughFull,
    OvMenuStyle,
    OvMenuLayout,
    OvMenuLock,
    OvMenuSettings,
    OvMenuMain,
    OvMenuHide,

    // Main / Tray Context Menus & Prompts
    TrayTip,
    MenuUnpin,
    MenuPinGroup,
    MenuHideOv,
    MenuPinOpenOv,
    MenuClearPins,
    MenuCollapseGrp,
    MenuExpandGrp,
    MenuPrioRealtime,
    MenuPrioHigh,
    MenuPrioAbove,
    MenuPrioNormal,
    MenuPrioBelow,
    MenuPrioIdle,
    MenuSetPrio,
    MenuEcoOn,
    MenuEcoOff,
    MenuSuspend,
    MenuResume,
    MenuProcCtrl,
    MenuFileProp,
    MenuCopyInfo,
    MenuRunTaskDots,
    MenuKillSingle,
    MenuKillTreeFmt,   // "结束整个应用分组树 (%u 个进程)"
    SvcMenuStart,
    SvcMenuStop,
    SvcMenuRestart,
    SvcMenuCopy,
    SvcMenuRefresh,
    StMenuDisable,
    StMenuEnable,
    StMenuCopy,
    StMenuRefresh,
    TrayShowMain,
    TrayHideOv,
    TrayShowOv,
    TrayUnlockOv,
    TraySettings,
    TrayExit,

    // Dialogs & Messages
    DlgRunTitle,
    DlgRunDesc,
    MsgProtectedTitle,
    MsgProtectedBody,
    MsgKillTreeTitle,
    MsgKillTreeFmt,
    MsgKillProcTitle,
    MsgKillProcFmt,
    MsgSvcTitle,
    MsgSvcStartFail,
    MsgSvcStopFail,
    MsgSvcRestartFail,
    MsgStTitle,
    MsgStAdminNeed,

    // Online Auto-Update
    SetGrpUpdate,
    SetAutoUpdateLabel,
    SetAutoUpdateSub,
    SetUpdateCheckLabel,
    UpdCurVerFmt,       // "当前版本 v%s"
    UpdChecking,
    UpdUpToDateFmt,     // "已是最新版本 (v%s · %s)"
    UpdAvailableFmt,    // "当前 v%s → 发现新版本 %s (%s)"
    UpdDownloadingFmt,  // "v%s → %s · 正在下载 %d%%"
    UpdRestarting,
    UpdFailNetwork,
    UpdFailInvalid,
    UpdFailWrite,
    UpdViaProxy,
    UpdViaDirect,
    UpdBtnCheck,
    UpdBtnDownload,
    UpdBtnChecking,
    UpdBtnRetry,
    UpdFooterBadgeFmt,  // "新版本 %s"
    SetUpdateReleasesLabel,
    UpdBtnOpenReleases,
    UpdBtnCopyLink,
    UpdBtnCopied,

    // UI Polish Additions
    EmptySvcHint,
    EmptyStHint,
    BtnSvcStart,
    BtnSvcStop,
    BtnStEnable,
    BtnStDisable,
    BtnClickConfirm,
    MsgClearPinsTitle,
    MsgClearPinsBody,
    MsgProcCtrlTitle,
    MsgProcCtrlFail,
    BadgeEco,
    BadgeSuspended,
    CopyGroupName,
    CopyProcCount,
    CopyGroupCpu,
    CopyGroupMem,
    CopyPath,
    CopyPkgId,
    CopyProcess,
    CopyRole,
    CopyPrivWs,
    CopyCmdLine,
    TipSettings,
    TipThemeToDark,
    TipThemeToLight,
    TipRefreshRate,
    TipOverlayBtn,
    TipPinnedOnly,
    TipOvStyle,
    TipOvSettings,
    TipOvLock,
    TipOvMain,
    TipOvClose,
    PerfLegendReadFmt,
    PerfLegendWriteFmt,
    PerfLegendDrivesFmt,
    PerfLegendDownFmt,
    PerfLegendUpFmt,
    PerfLegendUsed,
    PerfLegendCached,
    PerfPeakFmt,
    OvWindowTitle,
    TrayLockOv,
    OvScrollMoreFmt,

    // Rich Themes & Deep Customization
    SetCatTheme,
    ThemePresetPorcelain,
    ThemePresetWarmPaper,
    ThemePresetMistBlue,
    ThemePresetObsidian,
    ThemePresetMidnight,
    ThemePresetOled,
    SetGrpThemePresets,
    SetThemeAccent,
    SetThemeAccentSub,
    AccentAuto,
    AccentCustomPick,
    SetOvColorScheme,
    OvSchemeClassic,
    OvSchemeNordic,
    OvSchemeNeon,
    OvSchemeMono,
    SetOvCornerRadius,
    SetOvFontScale,
    SetOvShowBorder,
    SetOvCustomBg,
    SetOvCustomBgSub,
    SetOvCustomBgPick,
    SetOvCustomBgReset,
    SetGrpOvBehavior,
    SetTableDensity,
    DensityStandard,
    DensityCompact,

    // Process Restart (Windows Task Manager parity)
    MenuRestartProc,
    MenuRestartSvcFmt,
    BtnRestartTask,
    MsgRestartFailTitle,
    MsgRestartExplorerFail,

    // Autostart & Release Notes
    SetLaunchAtStartupLabel,
    SetLaunchAtStartupSub,
    UpdHeaderCurVerFmt,    // "当前版本 v%s"
    UpdFooterTipFmt,       // "当前 v%s → 新版本 %s · 点击查看更新日志并更新"
    UpdReleaseNotesHdrFmt, // "更新日志 (%s)"
    UpdBtnReleaseNotes,
    UpdDlgTitleFmt,        // "更新日志 · %s"
    UpdDlgNoNotes,
    UpdDlgOpenGitHub,
    UpdDlgClose,
    TipOverlayBtnSuppressed,
    BadgeHostFmt,          // "宿主: %s"
    CopyHostApp,           // "宿主应用: "

    // Resource Recorder & Auto-Chart Report
    RecStartBtn,
    RecStopBtn,
    RecPauseBtn,
    RecResumeBtn,
    RecDurationManual,
    RecDuration1m,
    RecDuration5m,
    RecDuration15m,
    RecDuration30m,
    RecDuration60m,
    RecAutoExportOn,
    RecAutoExportOff,
    RecBtnHtml,
    RecBtnPng,
    RecBtnCsv,
    RecBtnFolder,
    RecBtnHistoryFmt,      // "历史 (%zu)"
    RecBtnAddApp,
    RecBtnDonePick,
    RecBtnImportPinnedFmt, // "导入钉选 (%zu)"
    RecBtnClearTargets,
    RecViewGrid,
    RecViewCpu,
    RecViewMem,
    RecViewDisk,
    RecViewExtra,
    RecBaselineOn,
    RecBaselineOff,
    RecStatusRecFmt,       // "录制中 · %s · %zu 采样"
    RecStatusRecTimedFmt,  // "录制中 · %s / %s · %zu 采样"
    RecStatusPausedFmt,    // "已暂停 · %s · %zu 采样"
    RecStatusDoneFmt,      // "已完成 · 时长 %s · %zu 采样"
    RecStatusIdleFmt,      // "就绪 · 已选 %zu 个软件"
    RecStatusIdleEmpty,    // "请选择要监测记录的软件"
    RecChartCpuTitle,
    RecChartMemTitle,
    RecChartDiskTitle,
    RecChartCommitTitle,
    RecChartThreadsTitle,
    RecChartHandlesTitle,
    RecChartProcsTitle,
    RecSubCommit,
    RecSubThreads,
    RecSubHandles,
    RecSubProcs,
    RecColApp,
    RecColCpuAvgPeak,
    RecColMemAvgPeak,
    RecColMemDelta,
    RecColDiskAvgPeak,
    RecColPeakPth,
    RecPickerTitle,
    RecPickerHint,
    RecBannerSavedFmt,     // "已自动生成图表报告：%s"
    RecBannerOpenHtml,
    RecBannerOpenPng,
    RecBannerOpenDir,
    RecMenuAddTarget,
    RecMenuRemoveTarget,
    RecMenuQuickRecord,
    RecFooterBtn,
    RecFooterAdded,
    RecBadgeRecording,
    RecTrayStopFmt,        // "停止录制并生成图表 (%s)"
    RecBalloonTitle,
    RecBalloonBodyFmt,     // "已完成 %s 录制并自动生成图表报告"
    RecNeedTargetHint,
    RecSysTotalLabel,
    RecPeakFmt,            // "峰值 %s"
    RecTipStart,
    RecTipDuration,
    RecTipInterval,
    RecTipAutoExport,
    RecTipExportHtml,
    RecTipExportPng,
    RecTipExportCsv,
    RecTipOpenDir,
    RecStatusBarFmt,       // "软件监测录制 · 已选 %zu 项 · 历史记录 %zu 份"
    TipOvRecordStart,
    TipOvRecordStop,
    OvMenuRecordStart,
    OvMenuRecordStop,
    SearchCompact,

    // Redesigned Context Menu Strings (Issue #11)
    MenuEndGroupFmt,
    MenuEndProcess,
    MenuSuspendShort,
    MenuEcoMode,
    MenuPriority,
    MenuPinOverlay,
    MenuUnpinOverlay,
    MenuRecordSub,
    MenuExpandShort,
    MenuCollapseShort,
    MenuOpenFileLoc,
    MenuCopySub,
    MenuCopyName,
    MenuCopyPid,
    MenuCopyPath,
    MenuCopyCmdLine,
    MenuCopyAllInfo,
    TrayToggleOvHide,
    TrayToggleOvShow,
    TrayUnlockOvShort,
    TrayLockOvShort,
    ListCountFmt,

    // Sidebar Toggle & Network Tab
    TipSidebarCollapse,
    TipSidebarExpand,
    TabNetwork,
    SearchNetwork,

    // Win11 Task Manager Performance View
    PerfViewOverall,
    PerfViewCores,
    Perf60SecUtil,
    Perf60SecMem,
    Perf60SecActive,
    Perf60SecTransfer,
    Perf60SecThroughput,
    Perf60SecGpuVram,
    Perf60SecGpuShared,
    PerfMemComposition,
    PerfLblUtilization,
    PerfLblSpeed,
    PerfLblProcesses,
    PerfLblThreads,
    PerfLblHandles,
    PerfLblUptime,
    PerfSpecBaseSpeed,
    PerfSpecSockets,
    PerfSpecCores,
    PerfSpecLogical,
    PerfSpecVirt,
    PerfSpecL1,
    PerfSpecL2,
    PerfSpecL3,
    PerfLblInUse,
    PerfLblAvailable,
    PerfLblCommitted,
    PerfLblCached,
    PerfLblPagedPool,
    PerfLblNonPagedPool,
    PerfSpecSlotsUsed,
    PerfSpecFormFactor,
    PerfSpecHwReserved,
    PerfLblActiveTime,
    PerfLblRespTime,
    PerfLblReadSpeed,
    PerfLblWriteSpeed,
    PerfSpecCapacity,
    PerfSpecFormatted,
    PerfSpecSysDisk,
    PerfSpecPageFile,
    PerfSpecType,
    PerfValYes,
    PerfValNo,
    PerfLblSend,
    PerfLblReceive,
    PerfSpecAdapterName,
    PerfSpecConnType,
    PerfSpecLinkSpeed,
    PerfSpecIpv4,
    PerfSpecIpv6,
    PerfSpecMac,
    PerfLblDedicatedGpuMem,
    PerfLblSharedGpuMem,
    PerfLblTotalGpuMem,
    PerfSpecDriverVer,
    PerfSpecDirectX,
    PerfSpecEngines,
    PerfGpuDedicatedType,
    PerfGpuIntegratedType,
    PerfRailDiskFmt,
    PerfRailDiskNoLFmt,
    PerfNetEthernet,
    PerfNetWifi,
    PerfRailNetFmt,

    // Network Connections Tab
    NetColProcess,
    NetColProto,
    NetColLocal,
    NetColRemote,
    NetColState,
    NetFilterAll,
    NetFilterEstab,
    NetFilterListen,
    NetStateEstab,
    NetStateListen,
    NetStateTimeWait,
    NetStateCloseWait,
    NetStateSynSent,
    NetStateSynRcvd,
    NetStateFinWait,
    NetStateClosing,
    NetStateLastAck,
    NetStateClosed,
    NetStateUdp,
    NetBtnLocateProc,
    NetMenuCopyLocal,
    NetMenuCopyRemote,
    EmptyNetHint,
    StatusNetFmt,

    // Process Inspector Window (Modules / Threads / Handles / Network)
    BtnInspect,
    TipInspectBtn,
    MenuInspectModules,
    MenuInspectThreads,
    MenuInspectHandles,
    MenuInspectNetwork,
    MenuResetColWidths,
    InspTitleFmt,
    InspMetaFmt,
    ProcToolbarMetaFmt,
    InspTabModulesFmt,
    InspTabThreadsFmt,
    InspTabHandlesFmt,
    InspTabNetworkFmt,
    InspSearchHint,
    InspAutoRefresh,
    InspRefreshNow,
    InspColModName,
    InspColModBase,
    InspColModSize,
    InspColModPath,
    InspColThrTid,
    InspColThrCpu,
    InspColThrTime,
    InspColThrPrio,
    InspColThrState,
    InspColThrStart,
    InspColHndVal,
    InspColHndType,
    InspColHndAccess,
    InspColHndName,
    InspAccessDeniedHint,
    InspEmptyHint,
    InspProcExited,
    InspSwitchMember,

    Count
};

const wchar_t* Tr(S id) noexcept;
std::wstring_view LocalizeRoleView(std::wstring_view role, wchar_t* scratchBuf, size_t scratchCap) noexcept;
std::wstring LocalizeRole(std::wstring_view role);

} // namespace I18n
